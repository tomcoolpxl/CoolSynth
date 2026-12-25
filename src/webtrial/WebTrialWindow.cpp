#if COOLSYNTH_WEB_TRIAL

#include "webtrial/WebTrialWindow.h"

#include <array>
#include <atomic>
#include <cmath>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/LiveTap.h"
#include "webtrial/LinkBridge.h"

/*
    How it talks to the page, all JUCE's own bridge (juce_WebBrowserComponent.h, juce_WebControlRelays.h):
    - each control a WebSliderRelay, tied to its parameter by a WebSliderParameterAttachment (both ways, with gestures);
    - native functions the page calls: ready, stepSound, resetParam, pong, report;
    - events to the page (emitEventIfBrowserIsVisible): frame (meters and scope), param (a value's text as the panel
      prints it), strip (the chain and the sound's name), tables (each control's travel), ping.
    Nothing is sent before the page says ready (the lead's note 6: no event before the page and the backend are up);
    a reload stops it until the next ready.
    The link (LinkBridge.h) is there for every page beside these; a link page (--web-trial=link) gets only its events,
    and ping. /shared/ is served from src/webtrial/shared for every page.
*/
namespace coolsynth::webtrial
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace ids = coolsynth::parameters::ids;

        /** The page's folder: COOLSYNTH_WEB_TRIAL_DIR, else the checkout's src/webtrial/page baked in at build time, or
            its sibling page-<name> for --web-trial=<name> (page-kit, page-link) when that folder is there. */
        juce::File pageFolder(const juce::String& page)
        {
            const auto fromEnvironment = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WEB_TRIAL_DIR", {});
            if (fromEnvironment.isNotEmpty() && juce::File::isAbsolutePath(fromEnvironment))
                return juce::File(fromEnvironment);
            const juce::File first(COOLSYNTH_WEB_TRIAL_PAGE_DIR);
            if (page.isNotEmpty() && page.containsOnly("abcdefghijklmnopqrstuvwxyz0123456789-"))
                if (const auto named = first.getSiblingFile("page-" + page); named.isDirectory())
                    return named;
            return first;
        }

        /** The folder every page shares, served as /shared/ (src/webtrial/shared: link.js, the kit, JUCE's library):
            the page folder's sibling, else the checkout's. */
        juce::File sharedFolder(const juce::File& page)
        {
            if (const auto beside = page.getSiblingFile("shared"); beside.isDirectory())
                return beside;
            return juce::File(COOLSYNTH_WEB_TRIAL_PAGE_DIR).getSiblingFile("shared");
        }

        /** A page that talks through the link (src/webtrial/LinkBridge) rather than the first pages' relays. */
        bool isLinkPage(const juce::String& page) { return page == "link" || page == "play"; } // play: the Play view page

        double msSince(juce::int64 ticks)
        {
            return 1000.0 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - ticks);
        }

        /** The measurements, a line a second, in webtrial-log.txt beside the app. */
        class TrialLog
        {
        public:
            explicit TrialLog(const juce::File& folder)
                : file(juce::File::getSpecialLocation(juce::File::currentExecutableFile).getSiblingFile("webtrial-log.txt"))
            {
                file.replaceWithText({});
                write("web UI trial started; page folder " + folder.getFullPathName());
            }
            void write(const juce::String& line)
            {
                file.appendText(juce::Time::getCurrentTime().formatted("%H:%M:%S ") + line + "\n", false, false, "\n");
            }
            juce::File file;
        };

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
                                private juce::Timer,
                                private juce::AsyncUpdater,
                                private juce::AudioProcessorParameter::Listener
        {
        public:
            StripView(SynthAudioProcessor& s, const juce::File& pageDir, bool linkPage)
                : synth(s), log(pageDir), folder(pageDir), shared(sharedFolder(pageDir)), usesLink(linkPage), list(controls())
            {
                // the link (LinkBridge): any page may call it; a link page gets none of the first pages' events
                link = std::make_unique<LinkBridge>(synth, [this](const char* event, const juce::var& payload) { emit(event, payload); });
                if (usesLink)
                    log.write("a link page: the link's events only; shared folder " + shared.getFullPathName());
                // The relays first, then the browser, then (at ready) the attachments (the lead's note 5).
                for (const auto& c : list)
                {
                    relays.push_back(std::make_unique<juce::WebSliderRelay>(c.name));
                    parameters.push_back(synth.getValueTreeState().getParameter(c.id));
                }
                changedAt = std::vector<std::atomic<juce::int64>>(list.size());
                for (auto& t : changedAt)
                    t.store(0);

                auto options = juce::WebBrowserComponent::Options {}
                    .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
                    .withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2 {}
                        .withUserDataFolder(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth-webtrial"))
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
                    });
                for (auto& r : relays)
                    options = options.withOptionsFrom(*r);
                options = link->addTo(options);

                if (! juce::WebBrowserComponent::areOptionsSupported(options))
                {
                    // the lead's note 3: no silent fall back to the old Internet Explorer control
                    missing.setText("The WebView2 runtime was not found on this computer, so the web trial cannot show.\n"
                                    "Install Microsoft Edge WebView2 Runtime (it comes with Windows 11), then start again.",
                                    juce::dontSendNotification);
                    missing.setColour(juce::Label::textColourId, juce::Colours::white);
                    missing.setJustificationType(juce::Justification::centred);
                    addAndMakeVisible(missing);
                    log.write("WebView2 runtime NOT found: the trial shows a notice and nothing else");
                    return;
                }

                browser = std::make_unique<Browser>(options);
                browser->onPageLoad = [this] { pageGone(); };
                addAndMakeVisible(*browser);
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
                stopTimer();
                cancelPendingUpdate();
                for (auto* p : parameters)
                    if (p != nullptr)
                        p->removeListener(this);
                attachments.clear(); // before the browser and the relays
                link = nullptr;      // its open gestures ended, its held keys let go
                if (tapWanted)
                    synth.getLiveState().windowHidden();
            }

            void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff0d1114)); }
            void resized() override
            {
                if (browser != nullptr)
                    browser->setBounds(getLocalBounds());
                missing.setBounds(getLocalBounds());
            }

        private:
            // ---- the page's files ---------------------------------------------------------------------------------
            std::optional<juce::WebBrowserComponent::Resource> resource(const juce::String& url)
            {
                auto path = url.upToFirstOccurrenceOf("?", false, false).trimCharactersAtStart("/");
                if (path.isEmpty())
                    path = "index.html";
                // /shared/... from the shared folder (a page names it ../shared/, which is /shared/ here and works from a
                // file or a plain server too); everything else from the page's own folder
                const bool fromShared = path.startsWith("shared/");
                const auto& root = fromShared ? shared : folder;
                const auto file = root.getChildFile(fromShared ? path.fromFirstOccurrenceOf("shared/", false, false) : path);
                if (! file.isAChildOf(root) || ! file.existsAsFile())
                    return std::nullopt;
                juce::MemoryBlock bytes;
                if (! file.loadFileAsData(bytes))
                    return std::nullopt;
                const auto extension = file.getFileExtension().toLowerCase();
                const char* mime = extension == ".html" ? "text/html"
                                 : extension == ".css"  ? "text/css"
                                 : extension == ".js"   ? "text/javascript"
                                 : extension == ".json" ? "application/json"
                                 : extension == ".svg"  ? "image/svg+xml"
                                 : extension == ".png"  ? "image/png"
                                 : extension == ".woff2" ? "font/woff2"
                                 : extension == ".ttf"  ? "font/ttf"
                                                        : "application/octet-stream";
                const auto* begin = static_cast<const std::byte*>(bytes.getData());
                return juce::WebBrowserComponent::Resource { std::vector<std::byte>(begin, begin + bytes.getSize()), mime };
            }

            /** The newest change time of any file under the page's folder and the shared folder, and their count (a file
                added or gone). */
            juce::int64 pageStamp() const
            {
                juce::int64 newest = 0;
                int count = 0;
                for (const auto* dir : { &folder, &shared })
                    if (dir->isDirectory())
                        for (const auto& entry : juce::RangedDirectoryIterator(*dir, true, "*", juce::File::findFiles))
                        {
                            newest = std::max(newest, entry.getModificationTime().toMilliseconds());
                            ++count;
                        }
                return newest * 1000 + count;
            }

            void load()
            {
                pageGone();
                // a new query each time, so nothing the browser kept is used
                browser->goToURL(juce::WebBrowserComponent::getResourceProviderRoot() + "index.html?load=" + juce::String(++loads));
            }

            // ---- ready and gone -----------------------------------------------------------------------------------
            void pageGone()
            {
                ready = false;
                attachments.clear();
                if (link != nullptr)
                    link->pageGone();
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
                if (! synth.getLiveState().readFor(1, live))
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
                                  + changeToEvent.says("ms") + "; ping round trip: " + pingRoundTrip.says("ms"));
                        if (pingSentAt != 0)
                            log.write("the last ping had no answer");
                        pingSentAt = juce::Time::getHighResolutionTicks();
                        auto* p = new juce::DynamicObject();
                        p->setProperty("seq", ++pingSeq);
                        emit("ping", juce::var(p));
                    }
                    framesSent = 0;
                    changeToEvent = {};
                    pingRoundTrip = {};
                }
            }

            SynthAudioProcessor& synth;
            TrialLog log;
            juce::File folder, shared;
            bool usesLink = false;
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
        };

        class TrialWindow final : public juce::DocumentWindow
        {
        public:
            TrialWindow(SynthAudioProcessor& synth, const juce::String& page)
                : juce::DocumentWindow(page == "kit" ? "CoolSynth web trial (the strip from the prototyping kit)"
                                       : page == "play" ? "CoolSynth web trial (the Play view through the link)"
                                       : isLinkPage(page) ? "CoolSynth web trial (the strip through the link)"
                                                          : "CoolSynth web trial (the strip as a web page)",
                                       juce::Colour(0xff0d1114), juce::DocumentWindow::allButtons)
            {
                setUsingNativeTitleBar(true);
                setContentOwned(new StripView(synth, pageFolder(page), isLinkPage(page)), false);
                setResizable(true, false);
                centreWithSize(1280, page == "play" ? 900 : 300); // the Play view: the whole panel's height
                setVisible(true);
            }
            void closeButtonPressed() override { setVisible(false); }
        };
    }

    std::unique_ptr<juce::DocumentWindow> openWindow(SynthAudioProcessor& synth, const juce::String& page)
    {
        return std::make_unique<TrialWindow>(synth, page);
    }
}

#endif
