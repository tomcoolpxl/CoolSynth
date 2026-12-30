#include "screen/ScreenView.h"

#include <array>
#include <atomic>
#include <cmath>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#if defined(_WIN32)
 #include <process.h> // _getpid
#else
 #include <unistd.h> // getpid
 #include <cerrno>
 #include <csignal>
 #include <ctime>
 #include <pthread.h> // pthread_sigmask (PipeHold)
#endif

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "BuildInfo.h"
#include "diagnostics/FlightRecorder.h"
#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "interface/ComputerKeys.h"
#include "synth/v3/LiveTap.h"
#include "screen/HostKeys.h"
#include "screen/LinkBridge.h"
#include "screen/NativeDrop.h"

#include <CoolSynthPages.h>

/*
    How it talks to the page, all JUCE's own bridge (juce_WebBrowserComponent.h, juce_WebControlRelays.h):
    - each control a WebSliderRelay, tied to its parameter by a WebSliderParameterAttachment (both ways, with gestures);
    - native functions the page calls: ready, stepSound, resetParam, pong, report;
    - events to the page (emitEventIfBrowserIsVisible): frame (meters and scope), param (a value's text as the
      parameter prints it), strip (the chain and the sound's name), tables (each control's travel), ping.
    Nothing is sent before the page says ready (the lead's note 6: no event before the page and the backend are up);
    a reload stops it until the next ready.
    The link (LinkBridge.h) is there for every page beside these; a link page (isLinkPage) gets only its events,
    and ping. /shared/ is served from src/screen/shared for every page; the pages come from the zip built into the
    program, or a developer's checkout (Pages).
    The keys (docs/design/screen.md, "The web editor in the plugin"): the page sends the keys it does not use
    itself (shared/editor.js, editorKey). In the app the computer keys play from them as the old panel's did (ComputerKeys,
    the same keyboard state); in a host they are posted to the host's window, as JUCE posts the keys a C++ editor
    leaves (HostKeys.h).
*/
namespace coolsynth::screen
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace ids = coolsynth::parameters::ids;

        /** Linux: JUCE 9.0.5's web view writes to its helper process down a pipe, so a write after the helper died
            raises SIGPIPE, which ends the host (pluginval at Editor Automation, a WebKitGTK helper gone under Xvfb).
            JUCE writes to it from the message thread, ours and its own (the start, the pages' files, a page's
            navigation), so while any view lives SIGPIPE is held on the message thread alone: a write to a dead helper
            fails with EPIPE instead, and taken() takes the held SIGPIPE off and says so. The last view to go takes off
            what is left and lets SIGPIPE through again. A host that holds SIGPIPE itself is left as it is; the other
            threads and the signal's handler are not touched. JUCE's develop sends on a socket with MSG_NOSIGNAL
            instead (bb6afc09, 2026-12-22); the other systems' web views use no pipes. Message thread only. */
        class PipeHold
        {
        public:
           #if JUCE_LINUX || JUCE_BSD
            PipeHold()
            {
                auto& s = state();
                if (s.views++ > 0)
                    return;
                sigset_t before;
                pthread_sigmask(SIG_BLOCK, &pipeOnly(), &before);
                s.hostHolds = sigismember(&before, SIGPIPE) == 1;
            }
            ~PipeHold()
            {
                auto& s = state();
                if (--s.views > 0 || s.hostHolds)
                    return;
                takeOff();
                pthread_sigmask(SIG_UNBLOCK, &pipeOnly(), nullptr);
            }
            /** Whether a write since the last ask found a helper gone; the held SIGPIPE is taken off. */
            static bool taken()
            {
                if (state().views == 0 || state().hostHolds)
                    return false;
                return takeOff();
            }

        private:
            static bool takeOff()
            {
                sigset_t pending;
                sigpending(&pending);
                if (sigismember(&pending, SIGPIPE) != 1)
                    return false;
                const timespec none { 0, 0 };
                while (sigtimedwait(&pipeOnly(), nullptr, &none) == -1 && errno == EINTR) {}
                return true;
            }

            struct State { int views = 0; bool hostHolds = false; };
            static State& state() { static State s; return s; }
            static const sigset_t& pipeOnly()
            {
                static const sigset_t set = [] { sigset_t s; sigemptyset(&s); sigaddset(&s, SIGPIPE); return s; }();
                return set;
            }
           #else
            PipeHold() = default;
            static bool taken() { return false; }
           #endif
            JUCE_DECLARE_NON_COPYABLE(PipeHold)
        };

        /** The pages, under their paths in the checkout ("src/screen/page-play/index.html"): from the zip built into
            the program (Screen.cmake, as JUCE's WebViewPluginDemo serves its own), or from the checkout that
            COOLSYNTH_WEB_PAGES names, an absolute folder, for a developer's edits without a build. Message thread. */
        class Pages
        {
        public:
            Pages()
            {
                const auto named = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WEB_PAGES", {});
                if (named.isNotEmpty() && juce::File::isAbsolutePath(named) && juce::File(named).isDirectory())
                    disk = juce::File(named);
            }

            [[nodiscard]] bool fromDisk() const { return disk.has_value(); }
            [[nodiscard]] juce::String where() const { return disk.has_value() ? disk->getFullPathName() : juce::String("the program's own"); }

            /** A file's bytes by its path under `folder`, a folder of the checkout; none outside that folder. */
            [[nodiscard]] std::optional<juce::MemoryBlock> read(const juce::String& folder, const juce::String& path) const
            {
                juce::MemoryBlock bytes;
                if (disk.has_value())
                {
                    const auto within = disk->getChildFile(folder);
                    const auto file = within.getChildFile(path);
                    if (! file.isAChildOf(within) || ! file.existsAsFile() || ! file.loadFileAsData(bytes))
                        return std::nullopt;
                    return bytes;
                }
                // the program's own: each file unzipped once for the process and kept, shared by every view and load
                // (the zip never changes while the program runs); a name not in the zip is kept as none
                static juce::CriticalSection lock;
                static std::map<juce::String, std::optional<juce::MemoryBlock>> unzipped;
                const auto name = folder + "/" + path;
                const juce::ScopedLock held(lock);
                if (const auto kept = unzipped.find(name); kept != unzipped.end())
                    return kept->second;
                auto& made = unzipped[name];
                auto* zip = builtIn();
                const auto* entry = zip != nullptr && ! path.contains("..") ? zip->getEntry(name) : nullptr;
                if (entry == nullptr)
                    return std::nullopt;
                const std::unique_ptr<juce::InputStream> stream(zip->createStreamForEntry(*entry));
                if (stream == nullptr)
                    return std::nullopt;
                stream->readIntoMemoryBlock(bytes);
                made = bytes;
                return bytes;
            }

            /** The pages' key in the page's address (v=, which the page puts on each of its files: page-play/index.html):
                the program's own the version and a sum of the zip's names, sizes and times, so another build, and
                certainly another version, never reads a file the browser kept from an older one; a developer's pages
                on disk a new key per load, so an edit is read anew. */
            [[nodiscard]] juce::String key(int load) const
            {
                if (disk.has_value())
                    return "disk-" + juce::String(load);
                static const juce::String own = [] {
                    juce::uint64 sum = 14695981039346656037ull; // FNV-1a over every entry's name, size and time
                    const auto add = [&sum](const void* data, size_t size) {
                        for (size_t i = 0; i < size; ++i)
                            sum = (sum ^ static_cast<const juce::uint8*>(data)[i]) * 1099511628211ull;
                    };
                    if (auto* zip = builtIn())
                        for (int i = 0; i < zip->getNumEntries(); ++i)
                            if (const auto* e = zip->getEntry(i))
                            {
                                const auto name = e->filename.toStdString();
                                const juce::int64 size = e->uncompressedSize, time = e->fileTime.toMilliseconds();
                                add(name.data(), name.size());
                                add(&size, sizeof(size));
                                add(&time, sizeof(time));
                            }
                    return coolsynth::build::getVersion() + "-" + juce::String::toHexString(static_cast<juce::int64>(sum));
                }();
                return own;
            }

            /** A developer's pages on disk: the newest change time of any file under the folders, and their count (a
                file added or gone); 0 for the program's own, which never change. */
            [[nodiscard]] juce::int64 stamp(std::initializer_list<juce::String> folders) const
            {
                if (! disk.has_value())
                    return 0;
                juce::int64 newest = 0;
                int count = 0;
                for (const auto& folder : folders)
                    if (const auto dir = disk->getChildFile(folder); dir.isDirectory())
                        for (const auto& entry : juce::RangedDirectoryIterator(dir, true, "*", juce::File::findFiles))
                        {
                            newest = std::max(newest, entry.getModificationTime().toMilliseconds());
                            ++count;
                        }
                return newest * 1000 + count;
            }

        private:
            static juce::ZipFile* builtIn()
            {
                static juce::MemoryInputStream stream(CoolSynthPages::CoolSynthPages_zip, CoolSynthPages::CoolSynthPages_zipSize, false);
                static juce::ZipFile zip(stream);
                return &zip;
            }

            std::optional<juce::File> disk;
        };

        constexpr const char* sharedFolder = "src/screen/shared"; // served as /shared/ to every page
        constexpr const char* kitPictures = "docs/design/prototyping/kit"; // the looks' pictures, where the page names them

        /** The page's folder: src/screen/page for the first page, src/screen/page-<name> for a page named <name>
            (page-kit, page-link: a developer's, on disk) when it is there, else the Play view page. */
        juce::String pageFolder(const Pages& pages, const juce::String& page)
        {
            const juce::String named = page.isEmpty() ? juce::String("src/screen/page")
                                     : page.containsOnly("abcdefghijklmnopqrstuvwxyz0123456789-") ? "src/screen/page-" + page
                                                                                                  : juce::String();
            if (named.isNotEmpty() && pages.read(named, "index.html").has_value())
                return named;
            return "src/screen/page-play";
        }

        /** A page that talks through the link (src/screen/LinkBridge) rather than the first pages' relays. */
        bool isLinkPage(const juce::String& page) { return page == "link" || page == "play"; } // play: the Play view page

        double msSince(juce::int64 ticks)
        {
            return 1000.0 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - ticks);
        }

        /** The measurements, a line a second, in the file the settings name (the web editor's in the temp folder,
            WebEditor.h); each line after the view's tag. Only on a developer's word (logWanted); else nothing is
            written. */
        class ScreenLog
        {
        public:
            ScreenLog(const ViewSettings& s, const juce::String& folder) : file(s.logFile), tag(s.logTag), on(logWanted())
            {
                if (on && s.freshLog)
                    file.replaceWithText({});
                write("web page view made; page folder " + folder);
            }
            void write(const juce::String& line)
            {
                if (on)
                    writeAlways(line);
            }
            /** A line written whether or not the developer asked for the log: a page that did not start. */
            void writeAlways(const juce::String& line)
            {
                if (file == juce::File())
                    return;
                (void) file.getParentDirectory().createDirectory();
                const auto now = juce::Time::getCurrentTime();
                file.appendText(now.formatted("%H:%M:%S.") + juce::String(now.getMilliseconds()).paddedLeft('0', 3)
                                    + (tag.isNotEmpty() ? " " + tag : juce::String()) + " " + line + "\n", false, false, "\n");
            }
            juce::File file;
            juce::String tag;
            bool on = false;
        };

        /** A key's place among the computer keys (ComputerKeys' scan codes) from the page's KeyboardEvent.code, which
            names where the key sits on a US keyboard whatever the layout: "KeyA", "Semicolon", "Quote", "Space". */
        int placeOfCode(const juce::String& code)
        {
            using coolsynth::ui::ComputerKeys;
            if (code.length() == 4 && code.startsWith("Key"))
                return ComputerKeys::placeNamed(code.substring(3));
            if (code == "Semicolon")
                return ComputerKeys::placeNamed(";");
            if (code == "Quote")
                return ComputerKeys::placeNamed("'");
            if (code == "Space")
                return ComputerKeys::placeNamed("Space");
            return 0;
        }

        /** A running count: how many, the mean and the largest, taken and cleared once a second. */
        struct Stat
        {
            int count = 0;
            double sum = 0.0, largest = 0.0;
            void add(double v) { ++count; sum += v; largest = std::max(largest, v); }
            juce::String says(const char* unit) const
            {
                if (count == 0)
                    return "none";
                return juce::String(count) + " x, mean " + juce::String(sum / count, 2) + " " + unit + ", max " + juce::String(largest, 2) + " " + unit;
            }
        };

        /** One control on the page and its parameter. */
        struct Control
        {
            const char* name;   // the relay's name, the page's
            juce::String id;    // the parameter
        };

        std::vector<Control> controls()
        {
            return {
                { "faderA", ids::layerVolumeA },
                { "faderB", ids::layerVolumeB },
                { "faderFx", ids::volumeFx },
                { "volume", ids::volumeMaster },
                { "brightness", ids::brightness },
                { "space", ids::space },
                { "glide", pv::voiceParameterId(pv::Part::a, "glide") },
                { "pan", pv::mixParameterId(pv::Part::a, "pan") },
            };
        }

        class Browser final : public juce::WebBrowserComponent
        {
        public:
            using juce::WebBrowserComponent::WebBrowserComponent;
            std::function<void()> onPageLoad;
            /** Only our own pages (the lead's note 7): the resource provider's root and what lies under it. */
            bool pageAboutToLoad(const juce::String& url) override
            {
                const bool ours = url.startsWith(getResourceProviderRoot());
                if (ours && onPageLoad)
                    onPageLoad();
                return ours;
            }
        };

        /** The notice a view shows instead of a page that did not start: plain words drawn by JUCE in the window, in a
            read-only text box so the address and the log's path can be selected and copied. Nothing modal. */
        class StartNotice final : public juce::Component
        {
        public:
            StartNotice()
            {
                text.setMultiLine(true, true);
                text.setReadOnly(true);
                text.setCaretVisible(false);
                text.setScrollbarsShown(true);
                text.setPopupMenuEnabled(true); // Copy
                text.setJustification(juce::Justification::centredLeft);
                text.setFont(juce::Font(juce::FontOptions(bodyHeight)));
                text.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
                text.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
                text.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
                text.setColour(juce::TextEditor::textColourId, juce::Colours::white);
                addAndMakeVisible(text);
            }

            void say(const juce::String& words) { text.setText(words, false); resized(); }
            [[nodiscard]] juce::String words() const { return text.getText(); }

            void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff0d1114)); }
            void resized() override
            {
                // the words in a column of a readable width, in the middle of the window
                const auto area = getLocalBounds().reduced(margin);
                const int width = std::min(area.getWidth(), columnWidth);
                text.setBounds(area.withSizeKeepingCentre(width, area.getHeight())); // the width first: the lines wrap to it
                const int height = std::min(area.getHeight(), text.getTextHeight() + 2 * margin);
                text.setBounds(area.withSizeKeepingCentre(width, height));
            }

        private:
            static constexpr float bodyHeight = 16.0f; // the page's body text size
            static constexpr int columnWidth = 640;    // about 70 characters a line at that size
            static constexpr int margin = 24;
            juce::TextEditor text;
        };

        class StripView final : public juce::Component,
                                public PageAccess,
                                public juce::FileDragAndDropTarget,
                                private juce::Timer,
                                private juce::AsyncUpdater,
                                private juce::AudioProcessorParameter::Listener
        {
        public:
            StripView(SynthAudioProcessor& s, const ViewSettings& settings)
                : synth(s), folder(pageFolder(pages, settings.page)), log(settings, pages.where() + "/" + folder),
                  usesLink(isLinkPage(settings.page)), fit(settings.fit), reader(settings.liveReader), list(controls()),
                  typing(s.getKeyboardState(), s.getInterfaceModel()), onPageHeight(settings.onPageHeight)
            {
                // the link (LinkBridge): any page may call it; a link page gets none of the first pages' events
                link = std::make_unique<LinkBridge>(synth, [this](const char* event, const juce::var& payload) { emit(event, payload); }, reader);
                link->log = [this](const juce::String& line) { log.write(line); };
                link->setComputerKeys(&typing);
                if (usesLink)
                    log.write("a link page: the link's events only");
                // The relays first, then the browser, then (at ready) the attachments (the lead's note 5).
                for (const auto& c : list)
                {
                    relays.push_back(std::make_unique<juce::WebSliderRelay>(c.name));
                    parameters.push_back(synth.getValueTreeState().getParameter(c.id));
                }
                changedAt = std::vector<std::atomic<juce::int64>>(list.size());
                for (auto& t : changedAt)
                    t.store(0);

                // One user data folder for every view in every program: JUCE makes each view's WebView2 environment
                // with the same (default) options, and WebView2 lets environments of the same options share a folder
                // and its browser process (learn.microsoft.com, "Process model for WebView2 apps"). Never the host's
                // own folder, which WebView2 takes by default and may not be writable. A process whose environment
                // sets other WebView2 options (a host's own WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS) gets its own
                // folder, as WebView2 refuses it on a folder whose browser process runs with other options.
                const auto optionsKey = webViewOptionsKey();
                const auto userData = webViewDataFolder(optionsKey);
                notice.setVisible(false);
                addChildComponent(notice);
                if (settings.withoutWebView)
                {
                    log.write("made without a web view (a test)");
                    return;
                }
               #if defined(_WIN32)
                if (optionsKey.isNotEmpty())
                    log.write("WebView2 options from the environment: " + optionsKey);
                log.write("WebView2 user data folder " + userData.getFullPathName());
                constexpr auto backend = juce::WebBrowserComponent::Options::Backend::webview2;
               #else
                constexpr auto backend = juce::WebBrowserComponent::Options::Backend::defaultBackend; // the system's web view
               #endif
                auto options = juce::WebBrowserComponent::Options {}
                    .withBackend(backend)
                    .withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2 {}
                        .withUserDataFolder(userData)
                        .withStatusBarDisabled()
                        .withBackgroundColour(juce::Colour(0xff0d1114)))
                    .withNativeIntegrationEnabled()
                    .withKeepPageLoadedWhenBrowserIsHidden()
                    .withResourceProvider([this](const juce::String& url) { return resource(url); })
                    .withNativeFunction("ready", [this](const juce::Array<juce::var>&, auto done) { pageReady(); done({}); })
                    .withNativeFunction("stepSound", [this](const juce::Array<juce::var>& a, auto done)
                    {
                        synth.getInterfaceModel().stepSound(a.isEmpty() ? 1 : static_cast<int>(a[0]) < 0 ? -1 : 1);
                        sendStrip(true);
                        done({});
                    })
                    .withNativeFunction("resetParam", [this](const juce::Array<juce::var>& a, auto done)
                    {
                        // a double-click resets as the old panel's knob did: its default, one gesture
                        if (auto* p = parameterNamed(a.isEmpty() ? juce::String() : a[0].toString()))
                        {
                            p->beginChangeGesture();
                            p->setValueNotifyingHost(p->getDefaultValue());
                            p->endChangeGesture();
                        }
                        done({});
                    })
                    .withNativeFunction("pong", [this](const juce::Array<juce::var>& a, auto done)
                    {
                        if (! a.isEmpty() && static_cast<int>(a[0]) == pingSeq && pingSentAt != 0)
                        {
                            pingRoundTrip.add(msSince(pingSentAt));
                            pingSentAt = 0;
                        }
                        done({});
                    })
                    .withNativeFunction("report", [this](const juce::Array<juce::var>& a, auto done)
                    {
                        if (! a.isEmpty())
                        {
                            log.write("page says: " + juce::JSON::toString(a[0], true));
                            // a view switch's, a layer switch's or a sound load's time from the click to the settled
                            // frame and the native calls in it (page.js, sent only with log=1): in the flight log too,
                            // where the MCP server's read_log shows it, as "web view play: ms, native calls (140, 3)"
                            if (const auto timing = a[0]["timing"]; log.on && timing.isString())
                                coolsynth::diag::record(coolsynth::diag::Event::message, static_cast<int>(a[0]["ms"]),
                                                        static_cast<int>(a[0]["calls"]), 0.0f, 0.0f,
                                                        ("web " + timing.toString() + ": ms, native calls").toRawUTF8());
                        }
                        done({});
                    })
                    .withNativeFunction("editorKey", [this](const juce::Array<juce::var>& a, auto done)
                    {
                        if (! a.isEmpty())
                            pageKey(a[0]);
                        done({});
                    })
                    .withNativeFunction("editorFit", [this](const juce::Array<juce::var>& a, auto done)
                    {
                        if (! a.isEmpty())
                            pageFit(a[0]);
                        done({});
                    });
                for (auto& r : relays)
                    options = options.withOptionsFrom(*r);
                options = link->addTo(options);

                if (! juce::WebBrowserComponent::areOptionsSupported(options))
                {
                    // the lead's note 3: no silent fall back to the old Internet Explorer control
                    showNotice(StartFailure::notFound, "the system's web view was not found (areOptionsSupported): the view "
                                                       "shows a notice and nothing else");
                    return;
                }

                browser = std::make_unique<Browser>(options);
                sent(); // a helper that died at its start
                browser->onPageLoad = [this] { pageGone(); };
                addAndMakeVisible(*browser);
                link->setMenuPlace(browser.get()); // a setting's menu opens over the web view (menu.show)
                for (auto* p : parameters)
                    if (p != nullptr)
                        p->addListener(this);
                synth.getLiveState().windowShown();
                tapWanted = true;
                lastPageStamp = pageStamp();
                load();
                startTimerHz(60);
                showWatch = std::make_unique<ShowWatch>(*this); // a hide, a minimise, a move to another window: at once
            }

            ~StripView() override
            {
                // nothing more to the page: the timer, the hop from the audio thread and the listeners stop first
                showWatch = nullptr;
                stopTimer();
                startWait.stopTimer();
                cancelPendingUpdate();
                for (auto* p : parameters)
                    if (p != nullptr)
                        p->removeListener(this);
                ready = false;       // emit() sends nothing from here
                attachments.clear(); // before the browser and the relays
                link->setMenuPlace(nullptr);
                browser = nullptr;   // the web view goes before what its native functions call (this, the link); its
                                     // quit to a helper already gone is held (pipeHold, taken off as the last view goes)
                link = nullptr;      // its open gestures ended, the page's held keys let go
                typing.releaseAll(); // the computer keys' notes
                if (tapWanted)
                    synth.getLiveState().windowHidden();
                log.write("view gone");
            }

            void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff0d1114)); }
            void resized() override
            {
                if (browser != nullptr)
                    browser->setBounds(getLocalBounds());
                notice.setBounds(getLocalBounds());
            }

            // ---- a page that does not start (stepPageStart for tests) ---------------------------------------------
            bool step(StartStep s)
            {
                if (s == StartStep::waitEnds)
                    pageLate();
                else if (s == StartStep::pageReady)
                    pageReady();
                return notice.isVisible();
            }
            [[nodiscard]] juce::String noticeWords() const { return notice.isVisible() ? notice.words() : juce::String(); }

            // ---- the MCP server's way in (PageAccess) ------------------------------------------------------------
            void evaluate(const juce::String& script, std::function<void(const juce::var&, const juce::String&)> done) override
            {
                if (browser == nullptr || ! ready)
                    return done({}, browser == nullptr ? "the web view is missing on this computer" : "the page is not ready");
                browser->evaluateJavascript(script, [done](juce::WebBrowserComponent::EvaluationResult r)
                {
                    if (const auto* error = r.getError())
                        return done({}, error->message);
                    done(r.getResult() != nullptr ? *r.getResult() : juce::var(), {});
                });
                sent();
            }
            juce::Component& pageArea() override { return *this; }
            coolsynth::ui::ComputerKeys& computerKeys() override { return typing; }

            // ---- a file from the system's file manager (NativeDrop.h): the view takes the drop, the page names the
            // card under the pointer (page-play/drop.js), the link loads it (LinkBridge::dropOver, dropFiles) ----------
            bool isInterestedInFileDrag(const juce::StringArray&) override { return browser != nullptr; }
            void fileDragEnter(const juce::StringArray& files, int x, int y) override
            {
                log.write("file drag entered the view (JUCE's window): " + juce::String(files.size()) + " item(s)");
                fileDragMove(files, x, y);
            }
            void fileDragMove(const juce::StringArray& files, int x, int y) override { dragFiles(files, { static_cast<float>(x), static_cast<float>(y) }, false, {}); }
            void fileDragExit(const juce::StringArray&) override { dragFilesGone(); }
            void filesDropped(const juce::StringArray& files, int x, int y) override
            {
                log.write("file drop: " + juce::String(files.size()) + " item(s) at " + juce::String(x) + ", " + juce::String(y));
                dragFiles(files, { static_cast<float>(x), static_cast<float>(y) }, true, {});
            }

            void dragFiles(const juce::StringArray& files, juce::Point<float> at, bool drop,
                           std::function<void(const juce::String&, const juce::String&)> done) override
            {
                if (browser == nullptr || ! ready)
                {
                    if (done)
                        done(browser == nullptr ? "the web view is missing on this computer" : "the page is not ready", {});
                    return;
                }
                if (! drop && cardAsked)
                {
                    // one question to the page at a time while the pointer moves: the newest place is asked next
                    dragWaiting = DragWaiting { files, at };
                    return;
                }
                if (drop)
                {
                    ++dragSerial; // a hover's answer still on its way is stale now
                    dragWaiting.reset();
                }
                cardAsked = ! drop;
                const int serial = dragSerial;
                const auto share = [](float v, int size) { return juce::String(v / static_cast<float>(std::max(1, size)), 4); };
                juce::Component::SafePointer<StripView> safe(this);
                browser->evaluateJavascript("(window.CS_DROP ? CS_DROP.at(" + share(at.x, getWidth()) + ", " + share(at.y, getHeight()) + ") : '')",
                                            [safe, files, drop, done, serial](juce::WebBrowserComponent::EvaluationResult r)
                {
                    auto* self = safe.getComponent();
                    if (self == nullptr || self->link == nullptr)
                        return;
                    const auto card = r.getResult() != nullptr ? r.getResult()->toString() : juce::String();
                    if (drop)
                    {
                        self->log.write("file drop on " + (card.isNotEmpty() ? card : juce::String("no card")));
                        self->link->dropFiles(card, files, false, [done, card](const juce::String& words)
                        {
                            if (done)
                                done(words, card);
                        });
                        return;
                    }
                    self->cardAsked = false;
                    if (serial == self->dragSerial) // else the drag left or was dropped meanwhile
                    {
                        const auto words = self->link->dropOver(card, files);
                        if (done)
                            done(words, card);
                    }
                    else if (done)
                        done("the drag left", {});
                    if (auto next = std::exchange(self->dragWaiting, std::nullopt))
                        self->dragFiles(next->files, next->at, false, {});
                });
                sent();
            }

            void dragFilesGone() override
            {
                ++dragSerial;
                dragWaiting.reset();
                if (link != nullptr)
                    (void) link->dropOver({}, {});
            }

        private:
            /** How long after the page's ready the web view's windows are taken over again (NativeDrop.h). */
            static constexpr int takeDropsAgainMs = 2000;

            /** The web view's drop handling taken over (NativeDrop.h), what was done in the log. Our drop target's drag
                comes here in the screen's physical pixels and goes the way JUCE's own drag goes. */
            void takeDrops(const juce::String& when)
            {
                auto* peer = getPeer();
                if (peer == nullptr || browser == nullptr)
                    return;
                juce::Component::SafePointer<StripView> safe(this);
                const auto said = nativedrop::takeFromWebView(peer->getNativeHandle(),
                    [safe](nativedrop::Phase phase, const std::vector<std::string>& paths, int x, int y)
                    {
                        auto* self = safe.getComponent();
                        if (self == nullptr)
                            return;
                        juce::StringArray files;
                        for (const auto& p : paths)
                            files.add(juce::String::fromUTF8(p.c_str()));
                        const auto logical = juce::Desktop::getInstance().getDisplays().physicalToLogical(juce::Point<float> { static_cast<float>(x), static_cast<float>(y) });
                        const auto at = self->getLocalPoint(nullptr, logical);
                        switch (phase)
                        {
                            case nativedrop::Phase::enter:
                                self->log.write("file drag entered the web view (our drop target): " + juce::String(files.size()) + " item(s)");
                                self->dragFiles(files, at, false, {});
                                break;
                            case nativedrop::Phase::move: self->dragFiles(files, at, false, {}); break;
                            case nativedrop::Phase::leave: self->dragFilesGone(); break;
                            case nativedrop::Phase::drop:
                                self->log.write("file drop: " + juce::String(files.size()) + " item(s) at " + juce::String(at.x) + ", " + juce::String(at.y));
                                self->dragFiles(files, at, true, {});
                                break;
                        }
                    });
                log.write(juce::String(said).replaceFirstOccurrenceOf("file drops:", "file drops (" + when + "):"));
            }

            // a file drag over the view: a question about the card under the pointer out, the newest place waiting
            // for its answer, and the drag's count (moved on when it leaves or is dropped)
            struct DragWaiting
            {
                juce::StringArray files;
                juce::Point<float> at;
            };
            bool cardAsked = false;
            std::optional<DragWaiting> dragWaiting;
            int dragSerial = 0;

            // ---- the page's files ---------------------------------------------------------------------------------
            std::optional<juce::WebBrowserComponent::Resource> resource(const juce::String& url)
            {
                auto path = url.upToFirstOccurrenceOf("?", false, false).trimCharactersAtStart("/");
                if (path.isEmpty())
                    path = "index.html";
                // /shared/... from the shared folder (a page names it ../shared/, which is /shared/ here and works from a
                // file or a plain server too); the kit's pictures (the looks' title and lane pattern) from
                // docs/design/prototyping/kit/, where the page's looks name them (page-play/index.html), so the app and a
                // plain server over the checkout read the same files; everything else from the page's own folder
                const juce::String kit = juce::String(kitPictures) + "/";
                const bool fromShared = path.startsWith("shared/"), fromKit = path.startsWith(kit);
                const auto bytes = pages.read(fromShared ? juce::String(sharedFolder) : fromKit ? juce::String(kitPictures) : folder,
                                              fromShared ? path.fromFirstOccurrenceOf("shared/", false, false) : fromKit ? path.substring(kit.length()) : path);
                if (! bytes.has_value())
                    return std::nullopt;
                const auto extension = path.fromLastOccurrenceOf(".", true, false).toLowerCase();
                const char* mime = extension == ".html" ? "text/html"
                                 : extension == ".css"  ? "text/css"
                                 : extension == ".js"   ? "text/javascript"
                                 : extension == ".json" ? "application/json"
                                 : extension == ".svg"  ? "image/svg+xml"
                                 : extension == ".png"  ? "image/png"
                                 : extension == ".woff2" ? "font/woff2"
                                 : extension == ".ttf"  ? "font/ttf"
                                                        : "application/octet-stream";
                const auto* begin = static_cast<const std::byte*>(bytes->getData());
                return juce::WebBrowserComponent::Resource { std::vector<std::byte>(begin, begin + bytes->getSize()), mime };
            }

            /** A developer's pages on disk changed (Pages::stamp); the program's own never do. */
            juce::int64 pageStamp() const { return pages.stamp({ folder, sharedFolder }); }

            void load()
            {
                pageGone();
                startWait.stopTimer();
                startWaitArmed = false; // a new load waits anew, from when the view shows (timerCallback)
                if (startRefused())
                {
                    log.writeAlways("COOLSYNTH_WEB_NO_START=1: the page is not loaded, so it never says ready (a check of the notice)");
                    return;
                }
                // v= the pages' key (Pages::key: the version and build, or per load for a developer's pages on disk),
                // which the page puts on each of its files, so nothing an older build's page left in the browser is
                // used; fit=1 fits the page's tallest state to the view and tall= is what pages measured before, the
                // floor of its own measuring (shared/editor.js)
                const int tall = knownPageHeight();
                ++loads;
                browser->goToURL(juce::WebBrowserComponent::getResourceProviderRoot() + "index.html?v=" + pages.key(loads)
                                 + (fit ? "&fit=1" : "&fit=0") + (fit && tall > 0 ? "&tall=" + juce::String(tall) : juce::String())
                                 + (log.on ? "&log=1" : "")); // log=1: the page times its switches (page.js)
                sent();
            }

            /** The page measured its tallest state anew (shared/editor.js): { tallest, measured, floor, zoom, width,
                height }, CSS px at zoom 1 and the window's own. */
            void pageFit(const juce::var& f)
            {
                const int tallest = static_cast<int>(f["tallest"]), measured = static_cast<int>(f["measured"]);
                log.write("page fit: tallest state " + juce::String(tallest) + " px high at 1280 wide (measured on this page "
                          + juce::String(measured) + ", floor " + f["floor"].toString() + "), window " + f["width"].toString() + " x "
                          + f["height"].toString() + ", zoom " + juce::String(static_cast<double>(f["zoom"]), 4));
                rememberPageHeight(measured);
                if (onPageHeight && tallest > 0)
                    onPageHeight(tallest, measured);
            }

            // ---- ready and gone -----------------------------------------------------------------------------------
            void pageGone()
            {
                ready = false;
                attachments.clear();
                if (link != nullptr)
                    link->pageGone();
                typing.releaseAll(); // a reload: the keys it was playing never see their key go up
                swallowed.clear();
               #if ! defined(_WIN32)
                pageHeld.clear();
                typing.holdFromOutside(pageHeld);
               #endif
            }

            // ---- the keys the page sends (shared/editor.js) -------------------------------------------------------
            /** A key the page did not use itself: { type: "down" | "up" | "blur", code, key, keyCode, repeat, ctrl, alt,
                shift, meta }. Message thread. */
            void pageKey(const juce::var& k)
            {
                using coolsynth::ui::ComputerKeys;
                const auto type = k["type"].toString();
                if (type == "blur")
                {
                   #if ! defined(_WIN32)
                    pageHeld.clear();
                    typing.holdFromOutside(pageHeld);
                   #endif
                    typing.releaseAll();
                    log.write("keys: the page lost the focus; every computer key let go");
                    return;
                }
                const bool down = type == "down", repeat = static_cast<bool>(k["repeat"]);
                const bool ctrl = k["ctrl"], alt = k["alt"], shift = k["shift"], meta = k["meta"];
                const auto code = k["code"].toString();
                const int keyCode = static_cast<int>(k["keyCode"]);
                const bool inHost = ! synth.isApp() || synth.inDaw();
                const auto said = [&](const juce::String& what)
                {
                    if (repeat)
                        ++repeatsThisSecond;
                    else
                        log.write("key " + type + " " + code + " (" + k["key"].toString() + ", key code " + juce::String(keyCode)
                                  + (ctrl ? ", Ctrl" : "") + (alt ? ", Alt" : "") + (shift ? ", Shift" : "") + (meta ? ", Win" : "") + "): " + what);
                };

                // Ctrl+Z and Ctrl+Y, the old panel's rule: the synth's undo; in a host, with
                // nothing to undo or redo, the host's
                const bool undoKey = ctrl && ! alt && ! shift && ! meta && (code == "KeyZ" || code == "KeyY");
                if (undoKey && down)
                {
                    const bool redo = code == "KeyY";
                    if (! (inHost && ! synth.gestureHeld() && ! (redo ? synth.canRedo() : synth.canUndo())))
                    {
                        swallowed.insert(keyCode);
                        if (synth.gestureHeld())
                            return said("a drag is held: no undo until it ends");
                        return said(juce::String(redo ? "redo" : "undo") + (((redo ? synth.redo() : synth.undo())) ? " done" : ": nothing to do"));
                    }
                }
                if (! down && swallowed.erase(keyCode) > 0)
                    return said("its press was the synth's");

                if (! inHost)
                {
                    // The app: the computer keys, as the old panel's (the app and switched
                    // on). Like the old panel's keyStateChanged, any key of theirs going down or up reads which of their
                    // places are down from the keyboard itself; Space newly down is Hold.
                    const int place = placeOfCode(code);
                   #if ! defined(_WIN32)
                    // Off Windows the web view keeps its keys from JUCE's key state, which never sees them go down:
                    // the page's own down and up say which places are held (ComputerKeys::holdFromOutside).
                    if (place != 0 && down)
                        pageHeld.insert(place);
                    else if (place != 0)
                        pageHeld.erase(place);
                    typing.holdFromOutside(pageHeld);
                   #endif
                    if (! synth.computerKeysOn() || place == 0)
                        return said(synth.computerKeysOn() ? "not a computer key; the app has no host to give it to" : "the computer keys are off");
                    (void) typing.readKeys(! ctrl && ! alt && ! meta);
                    if (down && place == ComputerKeys::placeSpace && typing.takeSpace())
                    {
                        synth.getInterfaceModel().toggleHold();
                        return said(juce::String("Hold ") + (synth.getInterfaceModel().holdOn() ? "on" : "off"));
                    }
                    juce::StringArray notes;
                    for (const int n : typing.notesSounding())
                        notes.add(juce::MidiMessage::getMidiNoteName(n, true, true, 4));
                    ++playedThisSecond;
                    return said("computer keys, sounding " + (notes.isEmpty() ? juce::String("none") : notes.joinIntoString(" ")));
                }

                // A host: posted to the host's window, as JUCE's own window does with a key a C++ editor leaves
                // (HWNDComponentPeer::forwardMessageToParent); the host's own keyboard, transport and shortcuts take it.
                auto* peer = getPeer();
                const auto sent = hostkeys::post(peer != nullptr ? peer->getNativeHandle() : nullptr, keyCode, down, repeat, alt);
                juce::String where;
                if (sent == hostkeys::Sent::posted)
                {
                    ++forwardedThisSecond;
                    if (! parentNamed) // once a view: which window of the host gets them
                        where = " " + juce::String(hostkeys::describeParent(peer->getNativeHandle()));
                    parentNamed = true;
                }
                said(sent == hostkeys::Sent::posted ? juce::String("posted to the host's window") + where
                     : sent == hostkeys::Sent::noParent ? juce::String("not sent: the editor's window has no parent window")
                                                        : juce::String("not sent: no Windows key code"));
            }

            /** The view showed for pageStartLimitMs and its page never said ready: the web view did not start (on
                Windows JUCE drops WebView2's own failure, juce_WebBrowserComponent_windows.cpp's environment and
                controller callbacks, and paints white; on Linux a missing WebKitGTK is silent). The notice instead of
                the browser, whose window would cover it; the page may still come (pageReady takes the notice away). */
            void pageLate()
            {
                startWait.stopTimer();
                if (ready || notice.isVisible())
                    return;
                showNotice(StartFailure::noReady, "the page did not say ready within " + juce::String(pageStartLimitMs / 1000.0, 1)
                                                      + " s of the view showing (load " + juce::String(loads) + ", page folder "
                                                      + folder + ", WebView2 user data folder " + webViewDataFolder(webViewOptionsKey()).getFullPathName()
                                                      + "): the notice shows; the page may still come");
            }

            void showNotice(StartFailure why, const juce::String& logLine)
            {
                const auto logFile = log.file != juce::File() ? log.file : programLogFile();
                if (log.file == juce::File())
                    log.file = logFile;
                log.writeAlways(logLine);
                notice.say(startNoticeWords(thisSystemsWebView(), why, logFile));
                if (browser != nullptr)
                    browser->setVisible(false);
                notice.setVisible(true);
                notice.toFront(false);
            }

            void pageReady()
            {
                startWait.stopTimer();
                if (notice.isVisible())
                {
                    notice.setVisible(false);
                    if (browser != nullptr)
                        browser->setVisible(true);
                    log.writeAlways("the page said ready after all (load " + juce::String(loads) + "): the notice is gone");
                }
                attachments.clear();
                ready = ! helperGone;
                log.write("page ready (load " + juce::String(loads) + ")");
                // the web view has made its windows by now: a file dropped on it reaches this view (NativeDrop.h); once
                // more a little later, for a window WebView2 makes after the page's ready
                takeDrops("at the page's ready");
                juce::Component::SafePointer<StripView> later(this);
                juce::Timer::callAfterDelay(takeDropsAgainMs, [later] { if (later != nullptr) later->takeDrops("again after the ready"); });
                link->pageReady();
                if (usesLink)
                    return; // a link page asks for what it shows itself
                sendTables();
                for (std::size_t i = 0; i < list.size(); ++i)
                    if (parameters[i] != nullptr)
                        attachments.push_back(std::make_unique<juce::WebSliderParameterAttachment>(*parameters[i], *relays[i], nullptr));
                for (std::size_t i = 0; i < list.size(); ++i)
                    sendParam(i);
                sendStrip(true);
            }

            juce::RangedAudioParameter* parameterNamed(const juce::String& name) const
            {
                for (std::size_t i = 0; i < list.size(); ++i)
                    if (name == list[i].name)
                        return parameters[i];
                return nullptr;
            }

            void emit(const char* event, const juce::var& payload)
            {
                if (ready && browser != nullptr)
                {
                    browser->emitEventIfBrowserIsVisible(event, payload);
                    sent();
                }
            }

            /** After a send, and each tick: a helper process found gone (PipeHold) gets nothing more; the log says so
                once. */
            void sent()
            {
                if (! PipeHold::taken() || helperGone)
                    return;
                helperGone = true;
                ready = false;
                log.writeAlways("the web view's helper process is gone (a write to it failed): nothing more is sent to the page");
            }

            // ---- values: the relays move them; their texts come from here -----------------------------------------
            /** Each control's travel: 129 of its values from 0 to 1, so the page turns its 0-to-1 drag into the
                parameter's own value whatever its range's curve, and its default. */
            void sendTables()
            {
                auto* all = new juce::DynamicObject();
                for (std::size_t i = 0; i < list.size(); ++i)
                    if (auto* p = parameters[i])
                    {
                        juce::Array<juce::var> values;
                        for (int k = 0; k <= 128; ++k)
                            values.add(p->convertFrom0to1(static_cast<float>(k) / 128.0f));
                        auto* one = new juce::DynamicObject();
                        one->setProperty("scaled", values);
                        one->setProperty("def", p->getDefaultValue());
                        one->setProperty("label", p->getName(40));
                        all->setProperty(list[i].name, juce::var(one));
                    }
                emit("tables", juce::var(all));
            }

            void sendParam(std::size_t i)
            {
                auto* p = parameters[i];
                if (p == nullptr)
                    return;
                auto* o = new juce::DynamicObject();
                o->setProperty("name", list[i].name);
                o->setProperty("norm", p->getValue());
                o->setProperty("text", p->getCurrentValueAsText());
                emit("param", juce::var(o));
            }

            void parameterValueChanged(int index, float) override
            {
                for (std::size_t i = 0; i < parameters.size(); ++i)
                    if (parameters[i] != nullptr && parameters[i]->getParameterIndex() == index)
                    {
                        juce::int64 none = 0;
                        changedAt[i].compare_exchange_strong(none, juce::Time::getHighResolutionTicks());
                    }
                if (juce::MessageManager::existsAndIsCurrentThread())
                    handleAsyncUpdate(); // the page, the MCP: at once, in the same call
                else
                    triggerAsyncUpdate(); // the audio thread (a DAW, MIDI): on the message thread, as JUCE's attachments do
            }
            void parameterGestureChanged(int, bool) override {}

            void handleAsyncUpdate() override
            {
                for (std::size_t i = 0; i < changedAt.size(); ++i)
                    if (const auto at = changedAt[i].exchange(0); at != 0)
                    {
                        sendParam(i);
                        if (ready)
                            changeToEvent.add(msSince(at));
                    }
            }

            // ---- the chain and the name ---------------------------------------------------------------------------
            void sendStrip(bool always)
            {
                auto& model = synth.getInterfaceModel();
                auto& state = synth.getValueTreeState();
                const auto playing = [&state](const auto& slot)
                {
                    const auto* on = state.getRawParameterValue(slot.typeId.upToLastOccurrenceOf(".", false, false) + ".on");
                    return on == nullptr || on->load() >= 0.5f;
                };
                const auto chip = [](const juce::String& name, const char* group, bool on)
                {
                    auto* c = new juce::DynamicObject();
                    c->setProperty("name", name);
                    c->setProperty("group", group);
                    c->setProperty("on", on);
                    return juce::var(c);
                };
                juce::Array<juce::var> rows;
                for (int layer = 0; layer < 2; ++layer)
                {
                    if (model.layerEmpty(layer))
                        continue;
                    juce::Array<juce::var> chips;
                    static const char* const groups[] { "source", "filter" };
                    for (int section = 0; section < 2; ++section)
                        for (const auto& slot : model.slotsOf(section, layer))
                            if (! slot.empty)
                                chips.add(chip(slot.typeName, groups[section], playing(slot)));
                    chips.add(chip("Amp", "amp", true));
                    const auto inserts = model.slotsOf(3, layer);
                    for (std::size_t i = 0; i < inserts.size() && i < static_cast<std::size_t>(pv::partInsertSlots); ++i)
                        if (! inserts[i].empty)
                            chips.add(chip(inserts[i].typeName, "effect", playing(inserts[i])));
                    auto* row = new juce::DynamicObject();
                    row->setProperty("letter", layer == 0 ? "A" : "B");
                    row->setProperty("chips", chips);
                    rows.add(juce::var(row));
                }
                juce::Array<juce::var> master;
                const auto effects = model.slotsOf(3, 0);
                for (std::size_t i = static_cast<std::size_t>(pv::partInsertSlots); i < effects.size(); ++i)
                    if (! effects[i].empty)
                        master.add(chip(effects[i].typeName, "effect", playing(effects[i])));
                auto* o = new juce::DynamicObject();
                o->setProperty("name", synth.nameInWork());
                o->setProperty("edited", synth.dirtyInWork());
                o->setProperty("rows", rows);
                o->setProperty("master", master);
                const juce::var strip(o);
                const auto text = juce::JSON::toString(strip, true);
                if (! always && text == stripSent)
                    return;
                stripSent = text;
                emit("strip", strip);
            }

            // ---- the live pass ------------------------------------------------------------------------------------
            static juce::var pair(float left, float right)
            {
                juce::Array<juce::var> a;
                a.add(left);
                a.add(right);
                return a;
            }

            void sendFrame()
            {
                if (! synth.getLiveState().readFor(reader, live))
                    return;
                const auto& m = live.meters;
                auto* o = new juce::DynamicObject();
                o->setProperty("a", pair(m.layerFader[0][0], m.layerFader[0][1]));
                o->setProperty("b", pair(m.layerFader[1][0], m.layerFader[1][1]));
                o->setProperty("fx", pair(m.effects[0], m.effects[1]));
                o->setProperty("out", pair(live.outputPeakLeft, live.outputPeakRight));
                o->setProperty("clip", live.outputClipped != 0);
                // the scope as the record holds it (the stage the scope asked for): 192 columns, low then
                // high, -127..127 of its own peak
                const auto& s = live.scope;
                juce::Array<juce::var> low, high;
                for (int c = 0; c < coolsynth::synth::v3::liveScopeColumns; ++c)
                {
                    low.add(static_cast<int>(s.minMax[static_cast<std::size_t>(2 * c)]));
                    high.add(static_cast<int>(s.minMax[static_cast<std::size_t>(2 * c + 1)]));
                }
                o->setProperty("low", low);
                o->setProperty("high", high);
                o->setProperty("who", s.who);
                o->setProperty("stage", s.stage);
                o->setProperty("hz", s.hz);
                emit("frame", juce::var(o));
                ++framesSent;
            }

            /** Showing or not (JUCE's isShowing: visible up to its window, the window not minimised). Not showing, nothing goes
                to the page: the timer slows to four a second (the page's files still watched, a held key still let go), the
                engine stops filling its live records (LiveState's count), and JUCE's web view is told it is hidden (its own
                watcher, the same visibility; Windows: the WebView2 controller's IsVisible). Showing again, the link sends the
                whole state with the next tick (LinkBridge::resume). A window covered by another cannot be told apart here. */
            void showingChanged()
            {
                const bool showing = isShowing();
                if (showing == shownNow)
                    return;
                shownNow = showing;
                if (! showing)
                {
                    if (tapWanted)
                        synth.getLiveState().windowHidden();
                    tapWanted = false;
                    startTimerHz(4);
                    log.write("the view is not showing: no ticks, no live records");
                    return;
                }
                if (! tapWanted)
                    synth.getLiveState().windowShown();
                tapWanted = true;
                if (ready && usesLink)
                    link->resume();
                else if (ready)
                    sendStrip(true);
                startTimerHz(60);
                log.write("the view shows again: the whole state with the next tick");
            }
            struct ShowWatch final : juce::ComponentMovementWatcher
            {
                explicit ShowWatch(StripView& v) : juce::ComponentMovementWatcher(&v), view(v) {}
                void componentMovedOrResized(bool, bool) override {}
                void componentPeerChanged() override { view.showingChanged(); }
                void componentVisibilityChanged() override { view.showingChanged(); }
                using juce::ComponentMovementWatcher::componentMovedOrResized;
                using juce::ComponentMovementWatcher::componentVisibilityChanged;
                StripView& view;
            };

            void timerCallback() override
            {
                const auto now = juce::Time::getMillisecondCounterHiRes();
                showingChanged(); // the watcher's backstop (a minimise reaches only the window's own component)
                sent();           // JUCE's own writes to the helper (the pages' files, a navigation) found it gone
                // the wait for the page's first ready starts when the view first shows on screen (JUCE makes the web
                // view only then), once a load: a one-shot timer, stopped at ready
                if (! ready && ! startWaitArmed && isShowing())
                {
                    startWaitArmed = true;
                    startWait.startTimer(pageStartLimitMs);
                }
                // the computer keys, as the old panel's frame did: the program in the back lets every key go (a key let go
                // elsewhere never reaches the page); else a key let go with no event from the page still ends
                if (! typing.placesDown().empty())
                {
                    if (! juce::Process::isForegroundProcess())
                        typing.releaseAll();
                    else
                        (void) typing.readKeys(false, true);
                }
                if (ready && usesLink && shownNow)
                {
                    // timed only for the developer's log: a second's average and worst, below
                    const auto t0 = log.on ? juce::Time::getHighResolutionTicks() : 0;
                    link->tick();
                    if (log.on)
                    {
                        const double us = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - t0) * 1.0e6;
                        tickSum += us;
                        tickWorst = std::max(tickWorst, us);
                        ++tickCount;
                    }
                }
                else if (ready && shownNow)
                    sendFrame();
                if (now - lastSlow >= 250.0)
                {
                    lastSlow = now;
                    if (ready && ! usesLink && shownNow)
                        sendStrip(false);
                    if (const auto stamp = pageStamp(); stamp != lastPageStamp)
                    {
                        lastPageStamp = stamp;
                        log.write("a page file changed: loading the page again");
                        load();
                    }
                }
                if (now - lastSecond >= 1000.0)
                {
                    const double seconds = (now - lastSecond) / 1000.0;
                    lastSecond = now;
                    if (usesLink)
                        framesSent = link->takeTicksSent(); // a link page's frames are its link.tick events
                    if (tickCount > 0)
                    {
                        // the bridge's ticks of the second: "web link tick, avg and worst us (440, 1200)"
                        const int average = juce::roundToInt(tickSum / tickCount), worst = juce::roundToInt(tickWorst);
                        log.write("link ticks: " + juce::String(tickCount) + ", average " + juce::String(average) + " us, worst "
                                  + juce::String(worst) + " us");
                        coolsynth::diag::record(coolsynth::diag::Event::message, average, worst, 0.0f, 0.0f,
                                                "web link tick, avg and worst us");
                        tickSum = tickWorst = 0.0;
                        tickCount = 0;
                    }
                    if (ready && shownNow)
                    {
                        log.write("C++ sent " + juce::String(framesSent / seconds, 1) + (usesLink ? " link.tick" : " frame") + " events/s; param change -> event sent: "
                                  + changeToEvent.says("ms") + "; ping round trip: " + pingRoundTrip.says("ms")
                                  + (forwardedThisSecond + playedThisSecond + repeatsThisSecond > 0
                                         ? "; keys: " + juce::String(forwardedThisSecond) + " posted to the host, " + juce::String(playedThisSecond)
                                               + " computer keys read, " + juce::String(repeatsThisSecond) + " repeats"
                                         : juce::String()));
                        if (pingSentAt != 0)
                            log.write("the last ping had no answer");
                        pingSentAt = juce::Time::getHighResolutionTicks();
                        auto* p = new juce::DynamicObject();
                        p->setProperty("seq", ++pingSeq);
                        emit("ping", juce::var(p));
                    }
                    framesSent = 0;
                    forwardedThisSecond = playedThisSecond = repeatsThisSecond = 0;
                    changeToEvent = {};
                    pingRoundTrip = {};
                }
            }

            SynthAudioProcessor& synth;
            Pages pages;
            juce::String folder; // before the log, which names the folder
            ScreenLog log;
            bool usesLink = false, fit = false;
            int reader = 1;            // LiveState::readFor's: 0 the web editor's, 1 the other (the second window is gone)
            std::unique_ptr<LinkBridge> link; // before the browser: its native functions go into the browser's options
            std::vector<Control> list;
            std::vector<juce::RangedAudioParameter*> parameters;
            std::vector<std::unique_ptr<juce::WebSliderRelay>> relays;         // first: they outlive the browser
            PipeHold pipeHold; // before the browser: held from its start to after its end
            std::unique_ptr<Browser> browser;
            std::vector<std::unique_ptr<juce::WebSliderParameterAttachment>> attachments; // last: made at ready
            StartNotice notice;                       // instead of a page that did not start
            juce::TimedCallback startWait { [this] { pageLate(); } }; // one shot: pageLate stops it
            bool startWaitArmed = false;

            /** COOLSYNTH_WEB_NO_START=1: the view never loads its page, so the notice shows after the wait (a check
                of the notice in a test copy; docs/design/screen.md). */
            static bool startRefused()
            {
                static const bool refused = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WEB_NO_START", {}).trim() == "1";
                return refused;
            }
            std::vector<std::atomic<juce::int64>> changedAt; // per control: when it changed and is not yet sent, else 0
            coolsynth::synth::v3::LiveFrame live {};
            bool ready = false, tapWanted = false;
            bool helperGone = false; // Linux: the web view's helper process died (sent)
            bool shownNow = true;                      // as showingChanged last saw it (the tap is wanted from the start)
            std::unique_ptr<ShowWatch> showWatch;
            int loads = 0, framesSent = 0, pingSeq = 0;
            juce::int64 pingSentAt = 0, lastPageStamp = 0;
            double lastSlow = 0.0, lastSecond = juce::Time::getMillisecondCounterHiRes();
            double tickSum = 0.0, tickWorst = 0.0; // the link's ticks this second, in microseconds (log on only)
            int tickCount = 0;
            Stat changeToEvent, pingRoundTrip;
            juce::String stripSent;
            coolsynth::ui::ComputerKeys typing; // the computer keys, on the synth's keyboard state
           #if ! defined(_WIN32)
            std::set<int> pageHeld;                // off Windows: the computer keys' places the page says are down
           #endif
            std::set<int> swallowed;               // key codes whose press the synth took (undo): their release too
            bool parentNamed = false;
            int forwardedThisSecond = 0, playedThisSecond = 0, repeatsThisSecond = 0;
            std::function<void(int, int)> onPageHeight;
        };
    }

    // ---- the page's tallest state, as pages measured it ------------------------------------------------------------
    namespace
    {
        int& heightThisProgram()
        {
            static int largest = 0; // message thread
            return largest;
        }

        juce::File heightFile()
        {
            return juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth-webeditor").getChildFile("play-page-height.txt");
        }

        bool sensible(int h) { return h >= 300 && h <= 4000; }
    }

    int knownPageHeight()
    {
        if (heightThisProgram() > 0)
            return heightThisProgram();
        const int last = heightFile().loadFileAsString().trim().getIntValue();
        return sensible(last) ? last : 0;
    }

    void rememberPageHeight(int measured)
    {
        // the largest of this program only: a page made shorter since the last program counts from its first view on
        if (! sensible(measured) || measured <= heightThisProgram())
            return;
        heightThisProgram() = measured;
        (void) heightFile().getParentDirectory().createDirectory();
        (void) heightFile().replaceWithText(juce::String(measured) + "\n");
    }

    bool logWanted()
    {
        static const bool wanted = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WEB_LOG", {}).trim() == "1";
        return wanted;
    }

    std::unique_ptr<juce::Component> makeView(SynthAudioProcessor& synth, ViewSettings settings)
    {
        return std::make_unique<StripView>(synth, settings);
    }

    // ---- a page that does not start ------------------------------------------------------------------------------
    WebViewKind thisSystemsWebView()
    {
       #if defined(_WIN32)
        return WebViewKind::webView2;
       #elif defined(__APPLE__)
        return WebViewKind::wkWebView;
       #else
        return WebViewKind::webKitGtk;
       #endif
    }

    juce::String startNoticeWords(WebViewKind kind, StartFailure why, const juce::File& logFile)
    {
        // the package names as README.md and docs/install.md give them; Microsoft's address for the Evergreen runtime
        // (learn.microsoft.com, "Distribute your app and the WebView2 Runtime")
        juce::String said;
        if (why == StartFailure::notFound)
            said = kind == WebViewKind::webView2 ? "CoolSynth's screen cannot start: the Microsoft Edge WebView2 Runtime is not on this computer."
                 : kind == WebViewKind::webKitGtk ? "CoolSynth's screen cannot start: WebKitGTK 4.1 was not found on this computer."
                                                  : "CoolSynth's screen cannot start: this system's web view was not found.";
        else
            said = "CoolSynth's screen did not start.";
        said << " The synth still plays.\n\n";
        if (kind == WebViewKind::webView2)
            said << "Install or repair the Microsoft Edge WebView2 Runtime:\n"
                    "https://developer.microsoft.com/microsoft-edge/webview2/consumer/\n"
                    "(to repair it: Windows Settings, Apps, Microsoft Edge WebView2 Runtime, Modify)\n\n";
        else if (kind == WebViewKind::webKitGtk)
            said << "Install WebKitGTK 4.1: libwebkit2gtk-4.1-0 on Ubuntu and Debian, webkit2gtk4.1 on Fedora, "
                    "webkit2gtk-4.1 on Arch.\n\n";
        if (why == StartFailure::noReady)
            said << "If other programs use CoolSynth (a DAW with the plugin, the app), close them, then open CoolSynth again.\n\n";
        else
            said << "Then open CoolSynth again.\n\n";
        said << "Log: " << logFile.getFullPathName();
        return said;
    }

    juce::File programLogFile()
    {
       #if defined(_WIN32)
        const auto id = static_cast<juce::int64>(_getpid());
       #else
        const auto id = static_cast<juce::int64>(getpid());
       #endif
        const auto program = juce::File::getSpecialLocation(juce::File::hostApplicationPath).getFileNameWithoutExtension();
        return juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth-webeditor")
            .getChildFile((program.isNotEmpty() ? program : juce::String("program")) + "-" + juce::String(id) + ".txt");
    }

    juce::File webViewDataFolder(const juce::String& optionsKey)
    {
        const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory);
        // The old name stays: an installed app and plugin of an older version share this folder with this one.
        if (optionsKey.isEmpty())
            return temp.getChildFile("CoolSynth-webtrial");
        return temp.getChildFile("CoolSynth-webtrial-" + juce::String::toHexString(optionsKey.hashCode64()));
    }

    juce::String webViewOptionsKey()
    {
        juce::StringArray set;
        for (const char* name : { "WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", "WEBVIEW2_BROWSER_EXECUTABLE_FOLDER",
                                  "WEBVIEW2_CHANNEL_SEARCH_KIND", "WEBVIEW2_RELEASE_CHANNELS" })
            if (const auto value = juce::SystemStats::getEnvironmentVariable(name, {}); value.isNotEmpty())
                set.add(juce::String(name) + "=" + value);
        return set.joinIntoString("; ");
    }

    bool stepPageStart(juce::Component& view, StartStep s)
    {
        auto* strip = dynamic_cast<StripView*>(&view);
        return strip != nullptr && strip->step(s);
    }

    juce::String startNoticeShown(juce::Component& view)
    {
        auto* strip = dynamic_cast<StripView*>(&view);
        return strip != nullptr ? strip->noticeWords() : juce::String();
    }
}
