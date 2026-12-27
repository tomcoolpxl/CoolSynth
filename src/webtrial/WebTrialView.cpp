#include "webtrial/WebTrialView.h"

#include <array>
#include <atomic>
#include <cmath>
#include <optional>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "interface/ComputerKeys.h"
#include "synth/v3/LiveTap.h"
#include "webtrial/HostKeys.h"
#include "webtrial/LinkBridge.h"

#include <CoolSynthPages.h>

/*
    How it talks to the page, all JUCE's own bridge (juce_WebBrowserComponent.h, juce_WebControlRelays.h):
    - each control a WebSliderRelay, tied to its parameter by a WebSliderParameterAttachment (both ways, with gestures);
    - native functions the page calls: ready, stepSound, resetParam, pong, report;
    - events to the page (emitEventIfBrowserIsVisible): frame (meters and scope), param (a value's text as the panel
      prints it), strip (the chain and the sound's name), tables (each control's travel), ping.
    Nothing is sent before the page says ready (the lead's note 6: no event before the page and the backend are up);
    a reload stops it until the next ready.
    The link (LinkBridge.h) is there for every page beside these; a link page (--web-trial=link) gets only its events,
    and ping. /shared/ is served from src/webtrial/shared for every page; the pages come from the zip built into the
    program, or a developer's checkout (Pages).
    The keys (docs/design/web-ui-trial.md, "The web editor in the plugin"): the page sends the keys it does not use
    itself (shared/editor.js, editorKey). In the app the computer keys play from them as the panel's do (ComputerKeys,
    the same keyboard state); in a host they are posted to the host's window, as JUCE posts the keys a C++ editor
    leaves (HostKeys.h).
*/
namespace coolsynth::webtrial
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace ids = coolsynth::parameters::ids;

        /** The pages, under their paths in the checkout ("src/webtrial/page-play/index.html"): from the zip built into
            the program (WebTrial.cmake, as JUCE's WebViewPluginDemo serves its own), or from the checkout that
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
                auto* zip = builtIn();
                const auto* entry = zip != nullptr && ! path.contains("..") ? zip->getEntry(folder + "/" + path) : nullptr;
                if (entry == nullptr)
                    return std::nullopt;
                const std::unique_ptr<juce::InputStream> stream(zip->createStreamForEntry(*entry));
                if (stream == nullptr)
                    return std::nullopt;
                stream->readIntoMemoryBlock(bytes);
                return bytes;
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

        constexpr const char* sharedFolder = "src/webtrial/shared"; // served as /shared/ to every page
        constexpr const char* kitPictures = "docs/design/prototyping/kit"; // the looks' pictures, where the page names them

        /** The page's folder: src/webtrial/page for the first page, src/webtrial/page-<name> for --web-trial=<name>
            (page-kit, page-link: a developer's, on disk) when it is there, else the Play view page. */
        juce::String pageFolder(const Pages& pages, const juce::String& page)
        {
            const juce::String named = page.isEmpty() ? juce::String("src/webtrial/page")
                                     : page.containsOnly("abcdefghijklmnopqrstuvwxyz0123456789-") ? "src/webtrial/page-" + page
                                                                                                  : juce::String();
            if (named.isNotEmpty() && pages.read(named, "index.html").has_value())
                return named;
            return "src/webtrial/page-play";
        }

        /** A page that talks through the link (src/webtrial/LinkBridge) rather than the first pages' relays. */
        bool isLinkPage(const juce::String& page) { return page == "link" || page == "play"; } // play: the Play view page

        double msSince(juce::int64 ticks)
        {
            return 1000.0 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - ticks);
        }

        /** The measurements, a line a second, in the file the settings name (the window's webtrial-log.txt beside the
            app, the web editor's in the temp folder, WebEditor.h); each line after the view's tag. Only on a developer's
            word (logWanted); else nothing is written. */
        class TrialLog
        {
        public:
            TrialLog(const ViewSettings& s, const juce::String& folder) : file(s.logFile), tag(s.logTag), on(logWanted())
            {
                if (on && s.freshLog)
                    file.replaceWithText({});
                write("web UI trial view made; page folder " + folder);
            }
            void write(const juce::String& line)
            {
                if (! on)
                    return;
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

        class StripView final : public juce::Component,
                                public PageAccess,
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
                // own folder, which WebView2 takes by default and may not be writable.
                const auto userData = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth-webtrial");
               #if defined(_WIN32)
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
                        // a double-click resets as the panel's knob does: its default, one gesture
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
                            log.write("page says: " + juce::JSON::toString(a[0], true));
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
                   #if ! defined(_WIN32)
                    missing.setText("This system's web view was not found, so the web trial cannot show.",
                                    juce::dontSendNotification);
                    log.write("the system's web view NOT found: the trial shows a notice and nothing else");
                   #else
                    missing.setText("The WebView2 runtime was not found on this computer, so the web trial cannot show.\n"
                                    "Install Microsoft Edge WebView2 Runtime (it comes with Windows 11), then start again.",
                                    juce::dontSendNotification);
                    log.write("WebView2 runtime NOT found: the trial shows a notice and nothing else");
                   #endif
                    missing.setColour(juce::Label::textColourId, juce::Colours::white);
                    missing.setJustificationType(juce::Justification::centred);
                    addAndMakeVisible(missing);
                    return;
                }

                browser = std::make_unique<Browser>(options);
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
            }

            ~StripView() override
            {
                // nothing more to the page: the timer, the hop from the audio thread and the listeners stop first
                stopTimer();
                cancelPendingUpdate();
                for (auto* p : parameters)
                    if (p != nullptr)
                        p->removeListener(this);
                ready = false;       // emit() sends nothing from here
                attachments.clear(); // before the browser and the relays
                link->setMenuPlace(nullptr);
                browser = nullptr;   // the web view goes before what its native functions call (this, the link)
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
                missing.setBounds(getLocalBounds());
            }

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
            }
            juce::Component& pageArea() override { return *this; }
            coolsynth::ui::ComputerKeys& computerKeys() override { return typing; }

        private:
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
                // a new query each time, so nothing the browser kept is used; fit=1 fits the page's tallest state to
                // the view and tall= is what pages measured before, the floor of its own measuring (shared/editor.js)
                const int tall = knownPageHeight();
                browser->goToURL(juce::WebBrowserComponent::getResourceProviderRoot() + "index.html?load=" + juce::String(++loads)
                                 + (fit ? "&fit=1" : "&fit=0") + (fit && tall > 0 ? "&tall=" + juce::String(tall) : juce::String()));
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

                // Ctrl+Z and Ctrl+Y, the panel's rule (PanelEditor::keyPressed): the synth's undo; in a host, with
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
                    // The app: the computer keys, as the panel's (PanelEditor::computerKeysPlay: the app and switched
                    // on). Like the panel's keyStateChanged, any key of theirs going down or up reads which of their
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

            void pageReady()
            {
                attachments.clear();
                ready = true;
                log.write("page ready (load " + juce::String(loads) + ")");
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
                    browser->emitEventIfBrowserIsVisible(event, payload);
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
                    handleAsyncUpdate(); // the panel, the page, the MCP: at once, in the same call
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
                // the scope as the record holds it (the stage the panel's scope asked for): 192 columns, low then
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

            void timerCallback() override
            {
                const auto now = juce::Time::getMillisecondCounterHiRes();
                // the computer keys, as the panel's frame: the program in the back lets every key go (a key let go
                // elsewhere never reaches the page); else a key let go with no event from the page still ends
                if (! typing.placesDown().empty())
                {
                    if (! juce::Process::isForegroundProcess())
                        typing.releaseAll();
                    else
                        (void) typing.readKeys(false, true);
                }
                if (ready && usesLink)
                    link->tick();
                else if (ready)
                    sendFrame();
                if (now - lastSlow >= 250.0)
                {
                    lastSlow = now;
                    if (ready && ! usesLink)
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
                    if (ready)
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
            TrialLog log;
            bool usesLink = false, fit = false;
            int reader = 1;            // LiveState::readFor's: 0 the panel's place, 1 the second window's
            std::unique_ptr<LinkBridge> link; // before the browser: its native functions go into the browser's options
            std::vector<Control> list;
            std::vector<juce::RangedAudioParameter*> parameters;
            std::vector<std::unique_ptr<juce::WebSliderRelay>> relays;         // first: they outlive the browser
            std::unique_ptr<Browser> browser;
            std::vector<std::unique_ptr<juce::WebSliderParameterAttachment>> attachments; // last: made at ready
            juce::Label missing;
            std::vector<std::atomic<juce::int64>> changedAt; // per control: when it changed and is not yet sent, else 0
            coolsynth::synth::v3::LiveFrame live {};
            bool ready = false, tapWanted = false;
            int loads = 0, framesSent = 0, pingSeq = 0;
            juce::int64 pingSentAt = 0, lastPageStamp = 0;
            double lastSlow = 0.0, lastSecond = juce::Time::getMillisecondCounterHiRes();
            Stat changeToEvent, pingRoundTrip;
            juce::String stripSent;
            coolsynth::ui::ComputerKeys typing; // the computer keys, on the same keyboard state as the panel's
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
}
