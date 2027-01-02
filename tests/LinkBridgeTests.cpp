// The web page's link (docs/design/screen.md, "The link"): what the Play view's picture needs from the bridge,
// The topic pinned after a pin and a macro, view.set's keys (an old page's controls ignored), scope.show's lock
// served back with the stage lens's fields; for the Synth view the Mods lane's tiles and add menu, a route made and
// reached, a source the engine does not feed offered nowhere, the mix block, a card's fold, the slot menu and a card's move; every view step with no panel open; the pages built into the program; Preferences, the app's devices, the computer keys, a layer's menu, Clear layer and the Samples tab; the arp's Euclid loops and an envelope modulator's fill; the larger Arp view's steps; editing on the pictures; Volume's fader over its whole travel; the Chord's Learn by clicked keys. Group "Link". One UnitTest class each, the processors on the heap (MSVC
// Debug frames).

#include <algorithm>
#include <functional>
#include <memory>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/Cards.h"
#include "interface/CombineModes.h"
#include "interface/ComputerKeys.h"
#include "interface/SampleTab.h"
#include "midi/ControllerSetup.h"
#include "interface/InterfaceModel.h"
#include "interface/SlotClipboard.h"
#include "interface/Modulators.h"
#include "interface/RouteLines.h"
#include "interface/SettingMenu.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/SampleGenerator.h"
#include "synth/v3/Samples.h"
#include "synth/v3/UserLibrary.h"
#include "screen/LinkBridge.h"
#include "screen/ScreenView.h"
#include "standalone/SettingsStore.h"

#include "StandInAudioDevice.h"

#include <CoolSynthPages.h>

namespace
{
    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return 0;
    }

    juce::var args(std::initializer_list<std::pair<const char*, juce::var>> properties)
    {
        auto* o = new juce::DynamicObject();
        for (const auto& [key, value] : properties)
            o->setProperty(key, value);
        return juce::var(o);
    }

    std::unique_ptr<coolsynth::screen::LinkBridge> bridgeOf(SynthAudioProcessor& synth)
    {
        return std::make_unique<coolsynth::screen::LinkBridge>(synth, [](const char*, const juce::var&) {});
    }

    juce::var topic(coolsynth::screen::LinkBridge& bridge, const char* name) { return bridge.subscribe(juce::var(name))[name]; }
}

class LinkPinnedTests final : public juce::UnitTest
{
public:
    LinkPinnedTests() : juce::UnitTest("Link: the pinned knobs", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);
        const juce::String cutoff = "pA.p1.p1";

        beginTest("A pin and a macro as the panel's knobs: kind, the setting moved, name and tag");
        synth->pinToKnob(cutoff, 0);
        synth->renameMacro(2, "Swell");
        const auto knobs = topic(*bridge, "pinned")["knobs"];
        expectEquals(knobs.size(), 8);
        expectEquals(knobs[0]["kind"].toString(), juce::String("pin"));
        expectEquals(knobs[0]["id"].toString(), cutoff, "a pin moves its setting");
        expectEquals(knobs[0]["name"].toString(), synth->getInterfaceModel().knobName(1));
        expect(knobs[0]["tag"].toString().isNotEmpty(), "a pin's tag says where");
        expectEquals(knobs[0]["text"].toString(), synth->getValueTreeState().getParameter(cutoff)->getCurrentValueAsText());
        expectEquals(knobs[2]["kind"].toString(), juce::String("macro"));
        expectEquals(knobs[2]["id"].toString(), juce::String("macro3"), "a macro moves its own");
        expectEquals(knobs[2]["name"].toString(), juce::String("Swell"));
        expect(knobs[2]["tag"].toString().startsWith("Macro"), knobs[2]["tag"].toString());
        for (int i = 0; i < knobs.size(); ++i)
        {
            expectEquals(static_cast<int>(knobs[i]["number"]), i + 1);
            expect((knobs[i]["kind"].toString() == "free") == knobs[i]["id"].toString().isEmpty(), "a free knob alone moves nothing");
        }

        beginTest("Unpinned, knob 1 is no pin any more");
        synth->unpinKnob(0);
        expect(topic(*bridge, "pinned")["knobs"][0]["kind"].toString() != "pin");

        beginTest("A macro the sound marks unused (\"names=-,...\") and nothing reads is a free knob, not a dash");
        synth->setCurrentProgram(presetNamed("Tubular Bells"));
        const auto bells = topic(*bridge, "pinned")["knobs"];
        expectEquals(bells[0]["kind"].toString(), juce::String("free"), bells[0]["name"].toString());
        expectEquals(bells[0]["name"].toString(), juce::String("Free"));
        expectEquals(bells[1]["name"].toString(), juce::String("Detune"), "its named macros keep their names");

        beginTest("A load from outside the page (MCP's load_preset, the host) goes out in the next tick, not a quarter second on");
        synth->renameMacro(0, "Swell"); // knob 1 a named macro, as a state saved before names=- read as no name
        juce::var sent;
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&sent](const char* event, const juce::var& payload)
        {
            if (juce::String(event) == "link.tick" && payload["topics"].hasProperty("pinned"))
                sent = payload["topics"]["pinned"];
        });
        link->pageReady();
        expectEquals(topic(*link, "pinned")["knobs"][0]["name"].toString(), juce::String("Swell"));
        link->tickTaken();
        link->tick(); // a slow tick: the next is due a quarter second on
        synth->setCurrentProgram(presetNamed("Tubular Bells"));
        link->tickTaken();
        link->tick();
        expectEquals(sent["knobs"][0]["kind"].toString(), juce::String("free"), juce::JSON::toString(sent, true).substring(0, 300));
    }
};

class LinkViewTests final : public juce::UnitTest
{
public:
    LinkViewTests() : juce::UnitTest("Link: view.set keys, an old page's controls ignored", "Link") {}

    void runTest() override
    {
        // remove-panel stage 2: every view step with no editor open, as the web editor in the panel's place
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto bridge = bridgeOf(*synth);
        auto& view = synth->getViewState();

        beginTest("keys hides and shows the keys, as the bar's Keys");
        expect(synth->getActiveEditor() == nullptr, "no editor");
        expect(static_cast<bool>(bridge->act("view.set", args({ { "keys", false } }))["ok"]));
        expect(view.keysFolded, "hidden");
        expect(! static_cast<bool>(topic(*bridge, "view")["keys"]));
        expect(static_cast<bool>(bridge->act("view.set", args({ { "keys", true } }))["ok"]));
        expect(! view.keysFolded, "shown");

        beginTest("controls, an older page's switch for the pinned row, is ignored: the row is always shown");
        const int remembered = synth->viewStateRemembered();
        expect(static_cast<bool>(bridge->act("view.set", args({ { "controls", false } }))["ok"]), "answered");
        expectEquals(synth->viewStateRemembered(), remembered, "nothing kept");
        expect(! topic(*bridge, "view").hasProperty("controls"), "the view topic has no controls");

        beginTest("view: Play and Synth a pair; the Matrix opens the Synth view on its tab");
        bridge->act("view.set", args({ { "view", "play" } }));
        expect(view.playOpen && ! view.lidOpen, "Play");
        bridge->act("view.set", args({ { "view", "synth" } }));
        expect(view.lidOpen && ! view.playOpen, "Synth");
        bridge->act("view.set", args({ { "view", "play" } }));
        bridge->act("view.set", args({ { "view", "matrix" } }));
        expect(view.lidOpen && ! view.playOpen && view.tab == 2, "the Matrix");
        expectEquals(topic(*bridge, "view")["tab"].toString(), juce::String("matrix"));
        bridge->act("view.set", args({ { "view", "synth" }, { "layer", "A" } }));
        expectEquals(view.tab, 0);

        beginTest("layer B refused while it is empty; layer.add puts Init in it and its tab in view");
        bridge->act("view.set", args({ { "layer", "B" } }));
        expectEquals(view.tab, 0, "no layer B yet");
        expect(! static_cast<bool>(topic(*bridge, "view")["twoLayers"]), "one layer");
        bridge->act("view.set", args({ { "view", "play" } }));
        const auto added = bridge->act("layer.add", args({}));
        expect(static_cast<bool>(added["ok"]) && static_cast<bool>(added["added"]), juce::JSON::toString(added));
        expect(! synth->getInterfaceModel().layerEmpty(1), "layer B has a sound");
        expect(view.lidOpen && view.tab == 1 && view.layerInView() == 1, "layer B's tab, the Synth view shown");
        expect(static_cast<bool>(topic(*bridge, "view")["twoLayers"]), "two layers");
        expect(! static_cast<bool>(bridge->act("layer.add", args({}))["added"]), "only once");

        beginTest("layer follows the picked layer: the model's layer in view with it");
        bridge->act("view.set", args({ { "layer", "A" } }));
        expect(view.tab == 0 && view.layerInView() == 0, "A");
        bridge->act("view.set", args({ { "layer", "B" } }));
        expect(view.tab == 1 && view.lastLayerTab == 1, "B");
        expectEquals(topic(*bridge, "view")["layer"].toString(), juce::String("B"));

        beginTest("A card's fold is kept per computer at once (fault: a fold from the page was gone after a restart)");
        const int before = synth->viewStateRemembered();
        expect(static_cast<bool>(bridge->act("view.set", args({ { "card", "pA.g1" }, { "folded", true } }))["ok"]));
        expectEquals(synth->viewStateRemembered(), before + 1, "kept");
        {
            // what is kept comes back: the view state stored and read again from options of this test's own
            auto file = juce::File::createTempFile(".options");
            juce::PropertiesFile::Options o;
            juce::PropertiesFile options(file, o);
            coolsynth::ui::storeViewState(view, options);
            coolsynth::ui::ViewState again;
            coolsynth::ui::restoreViewState(again, options);
            expectEquals(again.cardSizes["A.G1"], 2, "the fold read back");
            (void) file.deleteFile();
        }
        bridge->act("view.set", args({ { "card", "pA.g1" }, { "folded", false } }));
        expectEquals(synth->viewStateRemembered(), before + 2, "opened, kept too");

        beginTest("popupHints: the title bar's ? turns the pop-up hints off and on, kept per computer");
        expect(view.popupHints && static_cast<bool>(topic(*bridge, "view")["popupHints"]), "on at first");
        bridge->act("view.set", args({ { "popupHints", false } }));
        expect(! view.popupHints && ! static_cast<bool>(topic(*bridge, "view")["popupHints"]), "off");
        expectEquals(synth->viewStateRemembered(), before + 3, "kept");
        bridge->act("view.set", args({ { "popupHints", true } }));
        expect(view.popupHints, "on again");

        beginTest("hint.card: the card's words from the hint line's, Ctrl-click: type where a knob takes a typed value");
        const auto card = bridge->act("hint.card", args({ { "text", "Cutoff: 1.20 kHz \u00B7 drag: change \u00B7 double-click: reset" },
                                                          { "id", "pA.p1.p1" }, { "canType", true } }));
        expect(static_cast<bool>(card["ok"]) && card["title"].toString().isNotEmpty(), juce::JSON::toString(card));
        expect(card["gestures"].toString().contains("double-click"), card["gestures"].toString());
        expect(card["gestures"].toString().contains("-click: type"), "typing named: " + card["gestures"].toString());
        const auto plain = bridge->act("hint.card", args({ { "text", "Undo \u00B7 click" } }));
        expectEquals(plain["title"].toString(), juce::String("Undo"), "a control that is no setting");
        expect(bridge->act("hint.card", args({ { "text", "" } }))["title"].isVoid(), "no words, no card");
    }
};

class LinkOutsideAddressTests final : public juce::UnitTest
{
public:
    LinkOutsideAddressTests() : juce::UnitTest("Link: outside addresses", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto bridge = bridgeOf(*synth);
        juce::StringArray asked;
        bridge->openOutside = [&asked](const juce::String& address) { asked.add(address); return true; }; // no browser

        beginTest("outside.open: About's link reaches the opener with the project's page");
        {
            const auto answer = bridge->act("outside.open", args({ { "address", "https://github.com/tomcoolpxl/CoolSynth" } }));
            expect(static_cast<bool>(answer["ok"]) && static_cast<bool>(answer["opened"]), juce::JSON::toString(answer, true));
            expectEquals(asked.joinIntoString(" "), juce::String("https://github.com/tomcoolpxl/CoolSynth"));
        }

        beginTest("outside.open: an address off the app's own list is refused and never opened");
        {
            asked.clear();
            for (const auto* address : { "https://example.com/", "https://github.com/tomcoolpxl/CoolSynth/../evil",
                                         "HTTPS://GITHUB.COM/TOMCOOLPXL/COOLSYNTH", "file:///C:/Windows/System32/calc.exe", "" })
            {
                const auto answer = bridge->act("outside.open", args({ { "address", juce::String(address) } }));
                expect(! static_cast<bool>(answer["ok"]), juce::String("not refused: ") + address);
            }
            expect(asked.isEmpty(), "opened: " + asked.joinIntoString(" "));
        }
    }
};

static LinkOutsideAddressTests linkOutsideAddressTests;

class LinkControllerTests final : public juce::UnitTest
{
public:
    LinkControllerTests() : juce::UnitTest("Link: the controller setup's learned rows", "Link") {}

    static void play(SynthAudioProcessor& synth, const juce::MidiMessage& message)
    {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        midi.addEvent(message, 0);
        buffer.clear();
        synth.processBlock(buffer, midi);
        synth.flushMappedControllerEventsSync();
    }

    void runTest() override
    {
        namespace cm = coolsynth::midi;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        const juce::String id = "pA.p1.p1";
        cm::ControllerMap map;
        map.link(id, { cm::ControlId::Kind::cc, 1, 74 }, cm::Encoding::absolute);
        setup.useForTesting(map); // never the player's own setup file
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        auto bridge = bridgeOf(*synth);

        beginTest("controller.learned.range: a preview only says the ends; the release writes them, one undo step");
        expect(static_cast<bool>(bridge->act("controller.open", args({}))["ok"]));
        const auto preview = bridge->act("controller.learned.range", args({ { "id", id }, { "low", 0.25 }, { "high", 0.75 }, { "preview", true } }));
        expect(static_cast<bool>(preview["ok"]) && preview["low"].toString().isNotEmpty(), juce::JSON::toString(preview));
        expect(std::abs(setup.map().linkOf(id)->low) < 1.0e-6f, "nothing written by a preview");
        bridge->act("controller.learned.range", args({ { "id", id }, { "low", 0.25 }, { "high", 0.75 } }));
        expect(std::abs(setup.map().linkOf(id)->low - 0.25f) < 1.0e-4f && std::abs(setup.map().linkOf(id)->high - 0.75f) < 1.0e-4f, "written");
        expect(synth->getUndoLabel().startsWith("MIDI range"), synth->getUndoLabel());
        const auto row = topic(*bridge, "controller")["learned"][0];
        expect(std::abs(static_cast<float>(row["lowNorm"]) - 0.25f) < 1.0e-4f, "served back: " + juce::JSON::toString(row));
        expect(! static_cast<bool>(bridge->act("controller.learned.range", args({ { "id", "nothing" }, { "low", 0 }, { "high", 1 } }))["ok"]));

        beginTest("controller.learned.range: an end typed (Ctrl-click) is read in the setting's words, the other kept");
        {
            auto* cutoff = synth->getValueTreeState().getParameter(id);
            expect(cutoff != nullptr, "the setting");
            const float wanted = cutoff != nullptr ? cutoff->getValueForText("2 kHz") : 0.0f;
            const auto typed = bridge->act("controller.learned.range", args({ { "id", id }, { "low", 0.25 }, { "high", 0.75 }, { "highText", "2 kHz" } }));
            expect(static_cast<bool>(typed["ok"]), juce::JSON::toString(typed));
            expect(std::abs(setup.map().linkOf(id)->high - wanted) < 1.0e-4f, "the typed end written: " + juce::JSON::toString(typed));
            expect(std::abs(setup.map().linkOf(id)->low - 0.25f) < 1.0e-4f, "the other end kept");
            expect(std::abs(static_cast<float>(typed["highNorm"]) - wanted) < 1.0e-4f, "its number in the reply");
            expectEquals(typed["high"].toString(), cutoff != nullptr ? cutoff->getText(wanted, 32).trim() : juce::String(), "its words in the reply");
            expect(synth->getUndoLabel().startsWith("MIDI range"), synth->getUndoLabel());
            bridge->act("controller.learned.range", args({ { "id", id }, { "low", 0.25 }, { "high", 0.75 } }));
        }

        beginTest("controller.learned.learn: the next control moved takes the row, its range kept; again cancels");
        expect(static_cast<bool>(bridge->act("controller.learned.learn", args({ { "id", id } }))["listening"]));
        expectEquals(topic(*bridge, "controller")["listening"]["id"].toString(), id);
        bridge->act("controller.learned.learn", args({ { "id", id } }));
        expect(! setup.isLearning() && topic(*bridge, "controller")["listening"].isVoid(), "cancelled");
        bridge->act("controller.learned.learn", args({ { "id", id } }));
        for (int v : { 60, 61, 62, 63, 62, 61, 60 })
            play(*synth, juce::MidiMessage::controllerEvent(1, 70, v));
        setup.finishLearningNow();
        const auto* link = setup.map().linkOf(id);
        expect(link != nullptr && link->control.number == 70, "the row on CC 70");
        expect(link != nullptr && std::abs(link->low - 0.25f) < 1.0e-4f, "its range kept");
        expect(synth->getUndoLabel().startsWith("MIDI learn"), synth->getUndoLabel());
        expect(topic(*bridge, "controller")["listening"].isVoid(), "the row a row again");

        beginTest("a row's Learn stops when the box closes");
        bridge->act("controller.learned.learn", args({ { "id", id } }));
        bridge->act("controller.close", args({}));
        expect(! setup.isLearning(), "no learn left listening");
        setup.useForTesting({});
    }
};

class LinkChordLearnTests final : public juce::UnitTest
{
public:
    LinkChordLearnTests() : juce::UnitTest("Link: the Chord's Learn by clicked keys", "Link") {}

    void runTest() override
    {
        namespace pv3 = coolsynth::parameters::v3;
        namespace ct = coolsynth::synth::v3::chordType;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 512);
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto link = bridgeOf(*synth);
        const auto id = [](const char* field) { return pv3::soundChordParameterId(field); };
        const auto put = [&](const char* field, float plain)
        {
            auto* p = synth->getValueTreeState().getParameter(id(field));
            p->setValueNotifyingHost(p->convertTo0to1(plain));
        };
        const auto plain = [&](const char* field) { return juce::roundToInt(synth->getValueTreeState().getRawParameterValue(id(field))->load()); };
        // blocks played, with what a keyboard sends in the first, then the message thread's tick
        const auto play = [&](std::initializer_list<juce::MidiMessage> events = {}, int blocks = 2)
        {
            juce::AudioBuffer<float> buffer(2, 512);
            juce::MidiBuffer midi;
            for (const auto& e : events)
                midi.addEvent(e, 0);
            for (int i = 0; i < blocks; ++i)
            {
                synth->processBlock(buffer, midi);
                midi.clear();
            }
            synth->flushMappedControllerEventsSync();
        };
        const auto on = [](int n) { return juce::MidiMessage::noteOn(1, n, static_cast<juce::uint8>(100)); };
        const auto off = [](int n) { return juce::MidiMessage::noteOff(1, n); };
        const auto click = [&](int n)
        {
            const bool taken = static_cast<bool>(link->act("chord.learnKey", args({ { "note", n }, { "velocity", 100 } }))["ok"]);
            play();
            return taken;
        };
        const auto listen = [&]
        {
            put("on", 1.0f);
            put("type", static_cast<float>(ct::custom1));
            put("learn", 1.0f);
            play();
        };
        const auto held = [&]
        {
            juce::StringArray notes;
            const auto list = topic(*link, "keys")["held"];
            for (int i = 0; i < list.size(); ++i)
                notes.add(list[i].toString());
            return notes.joinIntoString(" ");
        };
        const auto chord = [&]
        {
            juce::StringArray notes;
            for (int i = 1; i <= 5; ++i)
                notes.add(juce::String(plain(pv3::customChordNoteField(1, i).toRawUTF8())));
            return notes.joinIntoString(" ");
        };
        const auto silent = [&](const juce::String& when)
        {
            play({}, 1200); // the releases and tails played out
            expectEquals(held(), juce::String(), when + ": no key held");
            expect(synth->learnKeysDown().empty(), when + ": no clicked key kept");
            expectEquals(synth->engineForTesting().activeVoiceCount(), 0, when + ": nothing sounds");
        };

        beginTest("Learn off: a click on a key is no part of a chord");
        put("on", 1.0f);
        put("type", static_cast<float>(ct::custom1));
        play();
        expect(! click(60), "refused");
        expect(! static_cast<bool>(topic(*link, "keys")["learn"]));

        beginTest("Clicks put keys in and take them out, held and sounding, and Learn clicked again stores them");
        listen();
        expect(static_cast<bool>(topic(*link, "keys")["learn"]), "the page is told");
        for (const int n : { 60, 64, 65, 67 })
            expect(click(n));
        expectEquals(held(), juce::String("60 64 65 67"));
        expect(synth->engineForTesting().activeVoiceCount() > 0, "heard");
        expect(click(65), "the same key again");
        expectEquals(held(), juce::String("60 64 67"), "taken out");
        expectEquals(plain("learn"), 1, "nothing stored before Learn");
        link->set(id("learn"), 0.0f);
        play();
        expectEquals(chord(), juce::String("4 7 0 0 0"), "without the key taken out");
        expectEquals(plain("learn"), 0);
        silent("stored");
        expectEquals(chord(), juce::String("4 7 0 0 0"), "the releases stored nothing else");

        beginTest("One Undo step takes the chord back, Learn on again with no key in it");
        expect(synth->undo(), "a step");
        play();
        expectEquals(chord(), juce::String("0 0 0 0 0"));
        expectEquals(plain("learn"), 1);
        expectEquals(held(), juce::String());

        beginTest("Every key taken out again, or none clicked: nothing stored, the slot keeps its chord");
        put("n1", 5.0f);
        listen();
        click(60);
        click(64);
        click(60);
        click(64);
        play();
        expectEquals(plain("learn"), 1, "Learn still listens");
        link->set(id("learn"), 0.0f);
        play();
        expectEquals(chord(), juce::String("5 0 0 0 0"));
        silent("none clicked");

        beginTest("A chord played after clicks taken out is stored at its last release, as ever, without the clicked keys");
        listen();
        click(61);
        click(61);
        play({ on(60), on(63), on(67) });
        expectEquals(plain("learn"), 1);
        play({ off(60), off(63), off(67) });
        expectEquals(plain("learn"), 0);
        expectEquals(chord(), juce::String("3 7 0 0 0"));

        beginTest("Keys played while clicked ones are down join them, stored by Learn");
        listen();
        click(60);
        play({ on(64) });
        play({ off(64) });
        expectEquals(plain("learn"), 1, "a clicked key is still down");
        click(70);
        link->set(id("learn"), 0.0f);
        play();
        expectEquals(chord(), juce::String("4 10 0 0 0"));
        silent("mixed");

        beginTest("The engine's limit: the lowest and five more within three octaves");
        listen();
        for (const int n : { 48, 50, 52, 53, 55, 57, 59, 90 })
            click(n);
        link->set(id("learn"), 0.0f);
        play();
        expectEquals(chord(), juce::String("2 4 5 7 9"));
        listen();
        for (const int n : { 40, 44, 90 })
            click(n);
        link->set(id("learn"), 0.0f);
        play();
        expectEquals(chord(), juce::String("4 0 0 0 0"), "past three octaves left out");
        silent("limit");

        beginTest("Learn ended otherwise lets the clicked keys go and stores nothing");
        const auto ends = [&](const juce::String& how, const std::function<void()>& end, bool sameSound = true)
        {
            listen();
            click(60);
            click(62);
            expectEquals(held(), juce::String("60 62"), how);
            end();
            play();
            if (sameSound)
                expectEquals(chord(), juce::String("4 0 0 0 0"), how);
            silent(how);
        };
        ends("a built-in chord", [&] { put("type", static_cast<float>(ct::major)); });
        expectEquals(plain("learn"), 0, "Learn off on a built-in chord");
        ends("Chord off", [&] { put("on", 0.0f); });
        ends("Learn off by the host", [&] { put("learn", 0.0f); });
        ends("Stop", [&] { link->act("panic", args({})); });
        ends("the page closed", [&] { link->pageGone(); });
        ends("another sound", [&] { synth->setCurrentProgram(presetNamed("Tubular Bells")); }, false);

        beginTest("The hint says both ways while Learn listens");
        listen();
        const auto says = [&] { return link->watch(juce::Array<juce::var> { juce::var(id("learn")) })[juce::Identifier(id("learn"))]["hint"].toString(); };
        expect(says().contains("click its keys on the screen"), says());
        put("learn", 0.0f);
        play();
        expect(! says().contains("click its keys on the screen"), says());
    }
};

class LinkNoPanelTests final : public juce::UnitTest
{
public:
    LinkNoPanelTests() : juce::UnitTest("Link: no panel, a route to the sound's effects and the kept tiles", "Link") {}

    void runTest() override
    {
        namespace src = coolsynth::ui::sources;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);
        bridge->act("layer.add", args({}));
        bridge->act("view.set", args({ { "layer", "A" } }));

        beginTest("route.add's layer (fault: a tile dropped on a knob routed nothing): a layer B tile on a sound-wide setting routes in B");
        expectEquals(synth->getViewState().layerInView(), 0, "layer A in view");
        juce::String id;
        int source = 0;
        for (const auto* key : { "lfo1", "glfo1", "env3", "velocity" })
            if (id.isEmpty() && src::find(key) != nullptr)
            {
                const auto reach = bridge->act("route.reach", args({ { "layer", "B" }, { "source", src::find(key)->id } }))["ids"];
                for (int i = 0; i < reach.size() && id.isEmpty(); ++i)
                    if (! reach[i].toString().startsWith("pA.") && ! reach[i].toString().startsWith("pB."))
                    {
                        id = reach[i].toString();
                        source = src::find(key)->id;
                    }
            }
        expect(id.isNotEmpty(), "a sound-wide setting a layer B source reaches");
        const auto made = bridge->act("route.add", args({ { "source", source }, { "id", id }, { "layer", "B" } }));
        expect(static_cast<bool>(made["ok"]), juce::JSON::toString(made));
        bool inB = false;
        for (const auto& r : synth->getModRoutings().rows())
            inB = inB || (r.layer == 1 && r.source == source && r.targetId == id);
        expect(inB, id + " routed in layer B, not the layer in view");

        beginTest("modulator.show keeps its tile in the view state's one record, every editor's");
        const auto key = juce::String("lfo2");
        expect(static_cast<bool>(bridge->act("modulator.show", args({ { "layer", "B" }, { "key", key } }))["ok"]));
        expect(synth->getViewState().keptTiles.keys[1].count(key) > 0, "kept in the view state");
        auto second = bridgeOf(*synth);
        bool shown = false;
        const auto list = topic(*second, "modulators")["layers"][1]["list"];
        for (int i = 0; i < list.size(); ++i)
            shown = shown || list[i]["key"].toString() == key;
        expect(shown, "a second link sees it");

        beginTest("slot.do with no panel: Copy says its notice");
        coolsynth::ui::clip::keepInProgramForTesting();
        const auto copied = bridge->act("slot.do", args({ { "slot", "pA.g1" }, { "key", "copy" } }));
        expect(static_cast<bool>(copied["ok"]) && copied["words"].toString().startsWith("Copied"), copied["words"].toString());
        expect(synth->getActiveEditor() == nullptr, "no editor all along");
    }
};

class LinkScopeTests final : public juce::UnitTest
{
public:
    LinkScopeTests() : juce::UnitTest("Link: the scope's stage lens and its lock", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);

        beginTest("scope.show's locked comes back in the topic");
        bridge->act("scope.show", args({ { "code", -1 }, { "layer", "A" }, { "locked", true } }));
        expect(static_cast<bool>(topic(*bridge, "scope")["locked"]));
        bridge->act("scope.show", args({ { "code", -1 }, { "layer", "A" }, { "locked", false } }));
        const auto s = topic(*bridge, "scope");
        expect(! static_cast<bool>(s["locked"]));

        beginTest("The lens's fields at rest: the layer's stages to the output, the Amp chosen, no note");
        const auto stages = s["stages"];
        expect(stages.size() >= 3, "a source, the Amp and the output at least");
        expectEquals(stages[stages.size() - 1]["kind"].toString(), juce::String("out"));
        bool amp = false;
        for (int i = 0; i < stages.size(); ++i)
            amp = amp || (stages[i]["kind"].toString() == "amp" && stages[i]["card"] == s["chosen"]);
        expect(amp, "the default shows the Amp: " + s["chosen"].toString());
        expect(! static_cast<bool>(s["sounding"]));
        expectEquals(s["trace"]["high"].size(), coolsynth::synth::v3::liveScopeColumns, "the trace at the engine's columns (served once: no low and high beside it)");
        expect(! s.hasProperty("low"), "the columns once");
        expectEquals(s["env"]["stage"].toString(), juce::String("idle"));
        expect(static_cast<double>(s["env"]["release"]) > 0.0, "the Amp Env's release in seconds");
        expect(s["before"].isObject(), "the Amp's stage before");

        beginTest("A held note: the trace and the peak at their true level, 1.0 the full scale, the trace within the peak");
        {
            auto clav = std::make_unique<SynthAudioProcessor>();
            clav->setCurrentProgram(presetNamed("Comb Clav"));
            auto link = bridgeOf(*clav);
            link->pageReady();
            constexpr int block = 512;
            clav->prepareToPlay(48000.0, block);
            clav->getLiveState().windowShown();
            juce::AudioBuffer<float> audio(2, block);
            juce::MidiBuffer midi;
            link->act("note.on", args({ { "note", 48 }, { "velocity", 115 } }));
            for (const int code : { -1, coolsynth::synth::v3::liveScopeOutput })
            {
                link->act("scope.show", args({ { "code", code }, { "layer", "A" }, { "locked", false } }));
                juce::var shown;
                double outPeak = 0.0;
                for (int b = 0; b < 12; ++b) // about 130 ms
                {
                    clav->processBlock(audio, midi);
                    link->tick();
                    const auto m = topic(*link, "meters")["out"];
                    outPeak = std::max({ outPeak, static_cast<double>(m[0]), static_cast<double>(m[1]) });
                    shown = topic(*link, "scope");
                }
                const double peak = shown["peak"];
                double most = 0.0;
                for (int c = 0; c < shown["trace"]["high"].size(); ++c)
                    most = std::max({ most, std::abs(static_cast<double>(shown["trace"]["high"][c])), std::abs(static_cast<double>(shown["trace"]["low"][c])) });
                logMessage(juce::String(code < 0 ? "Amp" : "Out") + ": peak " + juce::String(peak, 5) + " (" + juce::String(juce::Decibels::gainToDecibels(peak, -200.0), 1)
                           + " dB), the trace's largest " + juce::String(most, 5) + ", the Out meter's " + juce::String(juce::Decibels::gainToDecibels(outPeak, -200.0), 1) + " dB");
                expect(static_cast<bool>(shown["sounding"]), "sounding");
                expect(peak > 0.0 && peak <= 1.5, "a level the lens draws, 1.0 its full scale: " + juce::String(peak, 5));
                expect(most > 0.0 && std::abs(most - peak) <= peak * 0.02 + 1.0e-5, "the trace reaches the peak, no further");
            }
            clav->getLiveState().windowHidden();
            clav->releaseResources();
        }

        beginTest("The output limiter on the meters: its dB while it works, the words and hint for Volume's value line, 0 at rest (D696)");
        {
            auto clav = std::make_unique<SynthAudioProcessor>();
            clav->setCurrentProgram(presetNamed("Comb Clav"));
            auto link = bridgeOf(*clav);
            link->pageReady();
            constexpr int block = 512;
            clav->prepareToPlay(48000.0, block);
            clav->getLiveState().windowShown();
            juce::AudioBuffer<float> audio(2, block);
            juce::MidiBuffer midi;
            const auto set = [this, &clav](const juce::String& id, float value)
            {
                auto* p = dynamic_cast<juce::RangedAudioParameter*>(clav->getValueTreeState().getParameter(id));
                expect(p != nullptr, id);
                if (p != nullptr)
                    p->setValueNotifyingHost(p->convertTo0to1(value));
            };
            const auto run = [&](int blocks)
            {
                double most = 0.0;
                bool clipped = false;
                for (int b = 0; b < blocks; ++b)
                {
                    audio.clear();
                    clav->processBlock(audio, midi);
                    link->tick();
                    const auto m = topic(*link, "meters");
                    most = std::max(most, static_cast<double>(m["limit"]));
                    clipped = clipped || static_cast<bool>(m["clip"]);
                }
                return std::pair { most, clipped };
            };
            const auto rules = topic(*link, "meters")["levels"];
            expectEquals(rules["limitWords"].toString(), juce::String("Limit"));
            expect(rules["limitHint"].toString().contains("lower Boost"), "the hint says what to do: " + rules["limitHint"].toString());
            const auto chord = [&](bool on)
            {
                for (const int key : { 48, 52, 55, 59 })
                    link->act(on ? "note.on" : "note.off", args({ { "note", key }, { "velocity", 127 } }));
            };
            // as shipped, a chord: the limiter rests
            chord(true);
            const auto [plain, plainClip] = run(20);
            chord(false);
            run(100);
            // Boost +12 dB and the layer at +6, the chord again: the limiter holds it at the knee
            set(coolsynth::parameters::ids::masterBoost, 12.0f);
            set("pA.mix.level", 6.0f);
            run(2);
            chord(true);
            const auto [loud, loudClip] = run(20);
            chord(false);
            // let go: within 12 s it comes back to 0, and the topic says so
            run(static_cast<int>(12.0 * 48000.0 / block));
            const double rest = topic(*link, "meters")["limit"];
            logMessage("the limiter's most: as shipped " + juce::String(plain, 1) + " dB, turned up " + juce::String(loud, 1) + " dB (the clip "
                       + juce::String(loudClip ? "worked" : "did not work") + "), at rest " + juce::String(rest, 1) + " dB");
            expectEquals(plain, 0.0, "as shipped: nothing taken off");
            expect(! plainClip, "as shipped: no clip");
            expect(loud >= 6.0, "turned up 18 dB: several dB taken off");
            expectEquals(rest, 0.0, "at rest: 0, so silence sends nothing");
            clav->getLiveState().windowHidden();
            clav->releaseResources();
        }
    }
};

class LinkModsTests final : public juce::UnitTest
{
public:
    LinkModsTests() : juce::UnitTest("Link: the Mods lane, its routes and the mix block", "Link") {}

    void runTest() override
    {
        namespace src = coolsynth::ui::sources;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);
        const auto layerA = [&] { return topic(*bridge, "modulators")["layers"][0]; };
        const auto keysOf = [](const juce::var& list)
        {
            juce::StringArray keys;
            for (int i = 0; i < list.size(); ++i)
                keys.add(list[i]["key"].toString());
            return keys;
        };
        const auto addableOf = [](const juce::var& layer)
        {
            juce::StringArray keys;
            for (int g = 0; g < layer["addable"].size(); ++g)
                for (int i = 0; i < layer["addable"][g]["items"].size(); ++i)
                    keys.add(layer["addable"][g]["items"][i]["key"].toString());
            return keys;
        };

        beginTest("Each tile's source and idle words; the add menu holds the others, never Env 1 and Env 2");
        auto a = layerA();
        for (int i = 0; i < a["list"].size(); ++i)
        {
            const auto& m = a["list"][i];
            expectEquals(static_cast<int>(m["source"]), src::find(m["key"].toString())->id, m["key"].toString());
            expect(m["idleWords"].size() == (m["key"].toString() == "bend" ? 0 : 2), m["key"].toString());
        }
        auto addable = addableOf(a);
        expect(! addable.isEmpty());
        expect(! addable.contains("env1") && ! addable.contains("env2"));
        for (const auto& key : keysOf(a["list"]))
            expect(! addable.contains(key), key + " has a tile");

        beginTest("modulator.show: its tile until the next load, no route made");
        const auto added = addable[0];
        const auto routesBefore = juce::JSON::toString(topic(*bridge, "routes"));
        expect(static_cast<bool>(bridge->act("modulator.show", args({ { "layer", "A" }, { "key", added } }))["ok"]));
        a = layerA();
        expect(keysOf(a["list"]).contains(added), added);
        expect(! addableOf(a).contains(added));
        expectEquals(juce::JSON::toString(topic(*bridge, "routes")), routesBefore, "no route");
        expect(! static_cast<bool>(bridge->act("modulator.show", args({ { "layer", "A" }, { "key", "env1" } }))["ok"]), "Env 1 has its card");
        const int loadsBefore = static_cast<int>(topic(*bridge, "modulators")["loads"]);
        synth->setCurrentProgram(presetNamed("Supersaw"));
        expect(! keysOf(layerA()["list"]).contains(added), "gone with the load");
        // the page opens a fresh row of modulator cards for each load (mods.js)
        expect(static_cast<int>(topic(*bridge, "modulators")["loads"]) > loadsBefore, "the load counted");

        beginTest("route.reach marks what a source can move; route.add makes it, and it is reached no more");
        const int lfo = src::find("lfo1")->id;
        auto reach = bridge->act("route.reach", args({ { "layer", "A" }, { "source", lfo } }))["ids"];
        expect(reach.size() > 0);
        const auto id = reach[0].toString();
        const auto made = bridge->act("route.add", args({ { "source", lfo }, { "id", id } }));
        expect(static_cast<bool>(made["ok"]) && made["key"].toString().isNotEmpty(), id);
        reach = bridge->act("route.reach", args({ { "layer", "A" }, { "source", lfo } }))["ids"];
        bool still = false;
        for (int i = 0; i < reach.size(); ++i)
            still = still || reach[i].toString() == id;
        expect(! still, "already made");
        expect(! static_cast<bool>(bridge->act("route.add", args({ { "source", lfo }, { "id", id } }))["ok"]), "no second");

        beginTest("The Matrix's + Add route (D720): every source in its groups named by the choices of a row's Source, every target by its place and name");
        const auto described = [&bridge](const juce::String& setting) { return bridge->watch(juce::Array<juce::var> { juce::var(setting) })[juce::Identifier(setting)]; };
        const auto names = described("pA.mod1.src")["choices"];
        const auto groups = topic(*bridge, "routes")["sourceGroups"];
        expect(groups.size() > 0 && names.size() > 0);
        for (int g = 0; g < groups.size(); ++g)
            for (int i = 0; i < groups[g]["sources"].size(); ++i)
            {
                const int source = groups[g]["sources"][i];
                const auto choice = names[source].toString();
                expect(choice.isNotEmpty(), "source " + juce::String(source));
                if (! choice.startsWith("Macro "))
                    expectEquals(choice, synth->getModRoutings().sourceName(0, source));
            }
        juce::StringArray targets;
        for (int i = 0; i < reach.size(); ++i)
        {
            const auto d = described(reach[i].toString());
            expect(d["name"].toString().isNotEmpty() && d["where"].toString().isNotEmpty(), reach[i].toString());
            const auto words = d["where"].toString() + " / " + d["name"].toString();
            expect(! targets.contains(words), "two targets of one name: " + words);
            targets.add(words);
        }
        logMessage("the targets: " + targets.joinIntoString(", "));

        beginTest("A Step Seq step's value rounded as a route's amount (D720), a typed value read as before");
        auto* step = synth->getValueTreeState().getParameter("pA.step.s3");
        expect(step != nullptr);
        if (step != nullptr)
        {
            step->setValueNotifyingHost(step->convertTo0to1(0.2534567f));
            expectEquals(described("pA.step.s3")["text"].toString(), juce::String("25 %"));
            step->setValueNotifyingHost(step->convertTo0to1(-0.4f));
            expectEquals(described("pA.step.s3")["text"].toString(), juce::String("-40 %"));
            expectWithinAbsoluteError(step->convertFrom0to1(step->getValueForText("-40 %")), -0.4f, 1.0e-4f);
        }

        beginTest("The mix block before a source whose slot right before holds one: its settings and its type's modes");
        bridge->act("slot.setType", args({ { "slot", "pA.g2" }, { "type", "Noise" } }));
        const auto sources = topic(*bridge, "chain")["layers"][0]["sources"];
        expect(! sources[0].hasProperty("combine"), "none before the first");
        const auto combine = sources[1]["combine"];
        expectEquals(combine["setting"].toString(), juce::String("pA.g2.combine"));
        expectEquals(combine["amount"].toString(), juce::String("pA.g2.amount"));
        expectEquals(combine["modes"].size(), coolsynth::ui::combine::modesOf("Noise").size());

        beginTest("view.set card: the player's fold kept in the view state and served back");
        expect(static_cast<bool>(bridge->act("view.set", args({ { "card", "pA.g1" }, { "folded", true } }))["ok"]), "no panel needed");
        expectEquals(synth->getViewState().cardSizes["A.G1"], 2);
        expectEquals(topic(*bridge, "view")["folded"][0].toString(), juce::String("pA.g1"));
        bridge->act("view.set", args({ { "card", "pA.g1" }, { "folded", false } }));
        expectEquals(topic(*bridge, "view")["folded"].size(), 0);
    }
};

class LinkUnfedSourcesTests final : public juce::UnitTest
{
public:
    LinkUnfedSourcesTests() : juce::UnitTest("Link: a source the engine does not feed is offered nowhere (D722)", "Link") {}

    void runTest() override
    {
        namespace pv = coolsynth::parameters::v3;
        namespace routes = coolsynth::ui::routes;
        using S = coolsynth::synth::v3::ModSource;
        using RowKind = coolsynth::ui::RoutingRow::Kind;
        const juce::ScopedJuceInitialiser_GUI gui;
        const int pressure = static_cast<int>(S::mpePressure), slide = static_cast<int>(S::mpeSlide), lfo = static_cast<int>(S::lfo1);
        const auto soundsFolder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth tests unfed sources");
        (void) soundsFolder.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(soundsFolder);

        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);
        const auto set = [&synth](const juce::String& id, float plain)
        {
            auto* p = synth->getValueTreeState().getParameter(id);
            p->setValueNotifyingHost(p->convertTo0to1(plain));
        };
        const auto rowOf = [&synth](RowKind kind) -> coolsynth::ui::RoutingRow
        {
            for (const auto& r : synth->getModRoutings().rows())
                if (r.kind == kind && r.layer == 0 && r.index == 0)
                    return r;
            return {};
        };
        // the ids of a menu's rows (the source plus 1), and the one ticked
        const auto idsOf = [&synth](const coolsynth::ui::RoutingRow& row, routes::Field field, int& ticked)
        {
            juce::Array<int> ids;
            ticked = -1;
            const auto spec = routes::menuOf(synth->getModRoutings(), row, field);
            for (const auto& column : spec.columns)
                for (const auto& item : column.items)
                {
                    ids.add(item.id);
                    if (item.ticked)
                        ticked = item.id;
                }
            return ids;
        };
        const auto mod = [](const char* field) { return pv::matrixParameterId(pv::Part::a, 1, field); };
        const auto fx = [](const char* field) { return pv::effectRouteParameterId(pv::Part::a, 1, field); };
        set(fx("src"), static_cast<float>(S::macro1));
        set(fx("dst"), 1.0f);
        set(fx("amount"), 0.3f);

        beginTest("No menu offers MPE Pressure or MPE Slide: a row's Source and Scaled by, + Add route, Modulate with; every other source once");
        int ticked = 0;
        for (const auto kind : { RowKind::matrix, RowKind::effectRoute })
            for (const auto field : { routes::Field::source, routes::Field::via })
            {
                const auto row = rowOf(kind);
                expect(row.source > 0, "a row to open the menu of");
                const auto ids = idsOf(row, field, ticked);
                expect(! ids.contains(pressure + 1) && ! ids.contains(slide + 1), "a row's menu");
                for (int s = 1; s < coolsynth::synth::v3::ModSources::count; ++s)
                    if (s != pressure && s != slide)
                        expectEquals(static_cast<int>(std::count(ids.begin(), ids.end(), s + 1)), 1, "source " + juce::String(s) + " once");
            }
        const auto groups = topic(*bridge, "routes")["sourceGroups"];
        expect(groups.size() > 0);
        for (int g = 0; g < groups.size(); ++g)
            for (int i = 0; i < groups[g]["sources"].size(); ++i)
                expect(static_cast<int>(groups[g]["sources"][i]) != pressure && static_cast<int>(groups[g]["sources"][i]) != slide, "+ Add route");
        {
            namespace sm = coolsynth::ui::settingMenu;
            sm::Opener opener;
            opener.parameter = synth->getValueTreeState().getParameter("pA.p1.p1");
            opener.head = opener.label = "Cutoff";
            opener.modLayer = 0;
            opener.modulateWith = [](int) {};
            const auto built = sm::build(*synth, opener);
            int sources = 0;
            for (const auto& column : built.spec.columns)
                for (const auto& item : column.items)
                    if (item.id == sm::Row::modulate)
                        for (const auto& child : item.children)
                        {
                            sources += child.id > sm::Row::modFirst ? 1 : 0;
                            expect(child.id != sm::Row::modFirst + pressure && child.id != sm::Row::modFirst + slide, "Modulate with");
                        }
            expect(sources > 10, "Modulate with's sources: " + juce::String(sources));
        }

        beginTest("route.reach and route.add refuse a new route from one, as any that can't be made");
        const auto targets = bridge->act("route.reach", args({ { "layer", "A" }, { "source", static_cast<int>(S::aftertouch) } }))["ids"];
        expect(targets.size() > 0);
        const auto target = targets[0].toString();
        const auto routesBefore = juce::JSON::toString(topic(*bridge, "routes"));
        for (const int source : { pressure, slide })
        {
            for (const auto* layer : { "A", "B" })
                expectEquals(bridge->act("route.reach", args({ { "layer", layer }, { "source", source } }))["ids"].size(), 0);
            const auto refused = bridge->act("route.add", args({ { "source", source }, { "id", target } }));
            expect(! static_cast<bool>(refused["ok"]), "refused");
            expectEquals(refused["error"].toString(), "source " + juce::String(source) + " can't modulate " + target);
        }
        expectEquals(juce::JSON::toString(topic(*bridge, "routes")), routesBefore, "no route made");

        beginTest("A row that uses one names it, on the row and as its own menu's current choice, until it is changed");
        set(mod("src"), static_cast<float>(pressure));
        set(mod("via"), static_cast<float>(slide));
        const auto shown = [&]
        {
            const auto list = topic(*bridge, "routes")["routes"];
            for (int i = 0; i < list.size(); ++i)
                if (list[i]["key"].toString() == "pA.mod1")
                    return list[i];
            return juce::var();
        };
        expectEquals(shown()["sourceName"].toString(), juce::String("MPE Pressure"));
        expectEquals(shown()["viaName"].toString(), juce::String("MPE Slide"));
        auto ids = idsOf(rowOf(RowKind::matrix), routes::Field::source, ticked);
        expect(ticked == pressure + 1 && ! ids.contains(slide + 1), "Source: MPE Pressure ticked, MPE Slide not there");
        ids = idsOf(rowOf(RowKind::matrix), routes::Field::via, ticked);
        expect(ticked == slide + 1 && ! ids.contains(pressure + 1), "Scaled by: MPE Slide ticked, MPE Pressure not there");

        beginTest("A sound and a project with such a route load and save unchanged; its amount is edited as any");
        const auto stateOf = [](SynthAudioProcessor& of)
        {
            juce::MemoryBlock block;
            of.getStateInformation(block);
            return block;
        };
        expect(static_cast<bool>(bridge->act("route.set", args({ { "key", "pA.mod1" }, { "field", "curve" }, { "value", 1 } }))["ok"]), "its curve set");
        set(mod("amount"), -0.4f);
        const auto sameRoute = [&](SynthAudioProcessor& other)
        {
            for (const auto* field : { "src", "dst", "amount", "via", "curve", "bypass" })
                expectEquals(other.getValueTreeState().getParameter(mod(field))->getValue(), synth->getValueTreeState().getParameter(mod(field))->getValue(), field);
        };
        // a first save rounds some envelope times, whatever the routes: the bytes compared are those of a sound loaded once
        const auto loadedFrom = [](const juce::MemoryBlock& state)
        {
            auto loaded = std::make_unique<SynthAudioProcessor>();
            loaded->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            return loaded;
        };
        const auto once = loadedFrom(stateOf(*synth));
        sameRoute(*once);
        const auto project = stateOf(*once);
        expect(stateOf(*loadedFrom(project)) == project, "the project's bytes");
        const auto file = coolsynth::presets::MySounds::fileFor("Unfed");
        expect(once->saveMySound("Unfed", true) == SynthAudioProcessor::SaveResult::saved, "saved");
        const auto written = file.loadFileAsString();
        expect(written.isNotEmpty());
        {
            auto again = std::make_unique<SynthAudioProcessor>();
            expect(again->loadMySound(file), "loads");
            sameRoute(*again);
            expect(again->saveMySound("Unfed", true) == SynthAudioProcessor::SaveResult::saved, "saved again");
            expect(file.loadFileAsString() == written, "the saved sound's text");
        }

        beginTest("Changed to another source it is offered no more");
        routes::choose(synth->getModRoutings(), rowOf(RowKind::matrix), routes::Field::source, lfo);
        routes::choose(synth->getModRoutings(), rowOf(RowKind::matrix), routes::Field::via, 0);
        expect(! idsOf(rowOf(RowKind::matrix), routes::Field::source, ticked).contains(pressure + 1) && ticked == lfo + 1, "Source");
        expect(! idsOf(rowOf(RowKind::matrix), routes::Field::via, ticked).contains(slide + 1), "Scaled by");

        coolsynth::presets::MySounds::setFolderForTesting({});
        (void) soundsFolder.deleteRecursively();
    }
};

class LinkSlotMenuTests final : public juce::UnitTest
{
public:
    LinkSlotMenuTests() : juce::UnitTest("Link: the slot menu and a card's move", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        coolsynth::ui::clip::keepInProgramForTesting();
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto bridge = bridgeOf(*synth);
        bridge->act("slot.setType", args({ { "slot", "pA.g3" }, { "type", "Off" } }));
        const auto rowOf = [](const juce::var& menu, const juce::String& key)
        {
            for (int i = 0; i < menu["rows"].size(); ++i)
                if (menu["rows"][i]["key"].toString() == key)
                    return menu["rows"][i];
            return juce::var();
        };

        beginTest("With no panel (the web editor in its place), the menu in the shape the page's menu takes");
        {
            const auto menu = bridge->act("slot.menu", args({ { "slot", "pA.g1" } }));
            expect(static_cast<bool>(menu["ok"]), juce::JSON::toString(menu, true));
            expect(menu["head"].isString() && menu["rows"].isArray());
            // every row a rule, or { key, name, dim, note, ticked, more, rows } with rows exactly where more says
            std::function<void(const juce::var&, int)> check = [&](const juce::var& rows, int depth)
            {
                for (int i = 0; i < rows.size(); ++i)
                {
                    const auto& r = rows[i];
                    if (static_cast<bool>(r["rule"]))
                        continue;
                    expect(r["key"].isString() && r["key"].toString().isNotEmpty() && r["name"].isString() && r["note"].isString(), juce::JSON::toString(r, true));
                    expect(r["dim"].isBool() && r["ticked"].isBool() && r["more"].isBool() && r["rows"].isArray(), r["key"].toString());
                    expect(static_cast<bool>(r["more"]) == (r["rows"].size() > 0), r["key"].toString() + ": more where rows are");
                    for (int k = 0; k < r["rows"].size(); ++k)
                        expect(r["rows"][k]["key"].toString().startsWith(r["key"].toString() + ":"), r["rows"][k]["key"].toString());
                    if (depth == 0)
                        check(r["rows"], 1);
                }
            };
            check(menu["rows"], 0);
            expect(static_cast<bool>(rowOf(menu, "type")["more"]), "Change type's types, keyed type:<index>");
            const auto copied = bridge->act("slot.do", args({ { "slot", "pA.g1" }, { "key", "copy" } }));
            expect(static_cast<bool>(copied["ok"]), "a pick with no panel: " + juce::JSON::toString(copied, true));
            expect(! static_cast<bool>(bridge->act("slot.menu", args({ { "slot", "pA.x9" } }))["ok"]), "no such slot: an error");
        }
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());

        beginTest("The panel's rows: Cut first, Swap with's slots, an empty slot's Copy dim, no Keep this size on a source");
        const auto menu = bridge->act("slot.menu", args({ { "slot", "pA.g1" } }));
        expect(static_cast<bool>(menu["ok"]));
        expect(menu["head"].toString().isNotEmpty());
        expectEquals(menu["rows"][0]["key"].toString(), juce::String("cut"));
        const auto swap = rowOf(menu, "swap");
        expect(static_cast<bool>(swap["more"]) && swap["rows"].size() > 0);
        expect(swap["rows"][0]["key"].toString().startsWith("swap:p"), swap["rows"][0]["key"].toString());
        expect(rowOf(menu, "keep").isVoid());
        const auto empty = bridge->act("slot.menu", args({ { "slot", "pA.g3" } }));
        expect(static_cast<bool>(rowOf(empty, "copy")["dim"]), "nothing to copy");

        beginTest("slot.do: Copy says its notice; a dim row and an unknown one are refused");
        const auto copied = bridge->act("slot.do", args({ { "slot", "pA.g1" }, { "key", "copy" } }));
        expect(static_cast<bool>(copied["ok"]) && copied["words"].toString().startsWith("Copied"), copied["words"].toString());
        expect(! static_cast<bool>(bridge->act("slot.do", args({ { "slot", "pA.g3" }, { "key", "cut" } }))["ok"]));
        expect(! static_cast<bool>(bridge->act("slot.do", args({ { "slot", "pA.g1" }, { "key", "keep" } }))["ok"]));
        const auto pasted = bridge->act("slot.do", args({ { "slot", "pA.g3" }, { "key", "paste" } }));
        expect(static_cast<bool>(pasted["ok"]), pasted.toString());
        expect(topic(*bridge, "chain")["layers"][0]["sources"][2]["type"].toString().isNotEmpty(), "pasted into the empty slot");

        beginTest("Keep this size on a filled effect's card: ticked while kept, the view topic's kept, picked again let go");
        {
            bridge->act("slot.setType", args({ { "slot", "pA.i2" }, { "type", "EQ" } }));
            const auto keptNow = [&]
            {
                const auto kept = topic(*bridge, "view")["kept"];
                for (int i = 0; i < kept.size(); ++i)
                    if (kept[i].toString() == "pA.i2")
                        return true;
                return false;
            };
            const bool before = keptNow();
            expect(! rowOf(bridge->act("slot.menu", args({ { "slot", "pA.i2" } })), "keep").isVoid(), "the row on an effect");
            expect(static_cast<bool>(bridge->act("slot.do", args({ { "slot", "pA.i2" }, { "key", "keep" } }))["ok"]));
            expect(keptNow() != before, "kept");
            expect(static_cast<bool>(rowOf(bridge->act("slot.menu", args({ { "slot", "pA.i2" } })), "keep")["ticked"]) != before, "ticked");
            expect(static_cast<bool>(bridge->act("slot.do", args({ { "slot", "pA.i2" }, { "key", "keep" } }))["ok"]));
            expect(keptNow() == before, "let go");
        }

        beginTest("slot.move: the card to another place among its kind's, the slots between one along");
        const auto first = topic(*bridge, "chain")["layers"][0]["sources"][0]["type"].toString();
        const auto moved = bridge->act("slot.move", args({ { "slot", "pA.g1" }, { "to", 1 } }));
        expect(static_cast<bool>(moved["moved"]), moved["words"].toString());
        expectEquals(topic(*bridge, "chain")["layers"][0]["sources"][1]["type"].toString(), first);
        expect(! static_cast<bool>(bridge->act("slot.move", args({ { "slot", "pA.g2" }, { "to", 1 } }))["moved"]), "its own place");
        editor.reset();
    }
};

class LinkPagesTests final : public juce::UnitTest
{
public:
    LinkPagesTests() : juce::UnitTest("Link: the pages built into the program", "Link") {}

    void runTest() override
    {
        // remove-panel stage 3: the web editor's pages are the zip Screen.cmake builds in, under their checkout paths
        beginTest("The Play view page, what its index.html names, the shared folder and the looks' pictures");
        juce::MemoryInputStream stream(CoolSynthPages::CoolSynthPages_zip, CoolSynthPages::CoolSynthPages_zipSize, false);
        juce::ZipFile zip(stream);
        const auto has = [&](const juce::String& path) { return zip.getEntry(path) != nullptr; };
        const juce::String page = "src/screen/page-play/";
        expect(has(page + "index.html"), "index.html");
        for (const auto* name : { "style.css", "page.js", "mods.js", "prefs.js" })
            expect(has(page + name), name);
        for (const auto* name : { "link.js", "editor.js", "box.js", "designer.css", "kit/kit.js", "kit/facts.js", "kit/panel-looks.js", "juce/index.js" })
            expect(has(juce::String("src/screen/shared/") + name), name);
        for (const auto* name : { "panel-title.png", "panel-pattern-ice.png", "panel-pattern-fresh.png" })
            expect(has(juce::String("docs/design/prototyping/kit/") + name), name);
        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            const auto name = zip.getEntry(i)->filename;
            expect(name.startsWith(page) || name.startsWith("src/screen/shared/") || name.startsWith("docs/design/prototyping/kit/"), name);
            expect(! name.endsWith(".py") && ! name.endsWith(".md"), "no tools or notes: " + name);
        }
    }
};

class LinkPrefsTests final : public juce::UnitTest
{
public:
    LinkPrefsTests() : juce::UnitTest("Link: Preferences, Reset sound and the app's Audio and MIDI", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto bridge = bridgeOf(*synth);

        beginTest("The topic prefs in a host: no audio, clock or MCP; the panel's words, CPU lines and version");
        auto p = topic(*bridge, "prefs");
        expect(! static_cast<bool>(p["app"]) && p["audio"].isVoid() && p["clock"].isVoid() && p["mcp"].isVoid(), juce::JSON::toString(p));
        expectEquals(p["theme"].toString(), juce::String(SynthAudioProcessor::panelThemeNames[static_cast<size_t>(synth->panelTheme())]));
        expectEquals(p["quality"].toString(), juce::String(synth->highQuality() ? "high" : "standard"));
        expectEquals(p["cpu"].size(), 2);
        expect(p["version"].toString().startsWith("Version "), p["version"].toString());
        expect(p["keyboardSays"].toString().isNotEmpty() && p["controller"].toString().isNotEmpty());

        beginTest("prefs.set: Quality and Theme as the panel's choices; a wrong value, an unknown row and the app's rows refused");
        const bool high = synth->highQuality();
        const int theme = synth->panelTheme();
        expect(static_cast<bool>(bridge->act("prefs.set", args({ { "key", "quality" }, { "value", high ? "standard" : "high" } }))["ok"]));
        expect(synth->highQuality() == ! high);
        expect(static_cast<bool>(bridge->act("prefs.set", args({ { "key", "theme" }, { "value", theme == 1 ? "fresh" : "ice" } }))["ok"]));
        expectEquals(synth->panelTheme(), theme == 1 ? 0 : 1);
        expectEquals(topic(*bridge, "prefs")["theme"].toString(), juce::String(theme == 1 ? "fresh" : "ice"));
        for (const auto* name : SynthAudioProcessor::panelThemeNames) // every look by its name, back and forth
        {
            expect(static_cast<bool>(bridge->act("prefs.set", args({ { "key", "theme" }, { "value", name } }))["ok"]), name);
            expectEquals(topic(*bridge, "prefs")["theme"].toString(), juce::String(name));
        }
        expect(! static_cast<bool>(bridge->act("prefs.set", args({ { "key", "theme" }, { "value", "night" } }))["ok"]));
        synth->setHighQuality(high);
        synth->choosePanelTheme(theme);
        expect(! static_cast<bool>(bridge->act("prefs.set", args({ { "key", "velocity" }, { "value", 3 } }))["ok"]));
        expect(! static_cast<bool>(bridge->act("prefs.set", args({ { "key", "keyboard" }, { "value", 50 } }))["ok"]));
        expect(! static_cast<bool>(bridge->act("prefs.set", args({ { "key", "window" }, { "value", 1 } }))["ok"]));
        expectEquals(bridge->act("prefs.set", args({ { "key", "clock" }, { "value", 1 } }))["error"].toString(), juce::String("the app's only"));

        beginTest("prefs.set: Window size keeps the scale new windows open at; Knob value arcs on and off; others refused");
        const double scale = synth->keptEditorScale();
        expect(static_cast<bool>(bridge->act("prefs.set", args({ { "key", "windowSize" }, { "value", 150 } }))["ok"]));
        expectEquals(synth->windowSize(), 150);
        expectWithinAbsoluteError(synth->keptEditorScale(), 1.5, 1.0e-9);
        p = topic(*bridge, "prefs");
        expectEquals(static_cast<int>(p["windowSize"]), 150);
        expect(p["windowSizes"].size() == 5 && p["windowSizeSays"].toString().startsWith("In per cent."), juce::JSON::toString(p));
        expect(! static_cast<bool>(bridge->act("prefs.set", args({ { "key", "windowSize" }, { "value", 110 } }))["ok"]));
        synth->keepEditorScale(1.1); // a corner drag: no size lit
        expect(topic(*bridge, "prefs")["windowSize"].isVoid());
        synth->keepEditorScale(scale);
        const bool arcs = synth->panelValueMarks();
        expect(static_cast<bool>(bridge->act("prefs.set", args({ { "key", "valueArcs" }, { "value", ! arcs } }))["ok"]));
        expect(synth->panelValueMarks() == ! arcs);
        expect(static_cast<bool>(topic(*bridge, "prefs")["valueArcs"]) == ! arcs);
        synth->choosePanelValueMarks(arcs);
        expect(! static_cast<bool>(bridge->act("prefs.set", args({ { "key", "valueArcs" }, { "value", 1 } }))["ok"]));

        beginTest("sound.reset: the default sound, layer B cleared, layer A in view");
        bridge->act("layer.add", args({}));
        expect(! synth->getInterfaceModel().layerEmpty(1) && synth->getViewState().layerInView() == 1);
        expect(static_cast<bool>(bridge->act("sound.reset", args({}))["ok"]));
        expect(synth->getInterfaceModel().layerEmpty(1), "layer B cleared");
        expectEquals(synth->getViewState().layerInView(), 0);

        beginTest("The topic audio: absent in a host; the app's devices, refusals by its lists");
        expect(static_cast<bool>(topic(*bridge, "audio")["absent"]));
        expectEquals(bridge->act("audio.set", args({ { "rate", 48000 } }))["error"].toString(), juce::String("the host's"));
        juce::AudioDeviceManager devices; // never opened: the lists, no device
        synth->audioDevices = [&devices] { return &devices; };
        auto second = bridgeOf(*synth);
        const auto audio = topic(*second, "audio");
        expect(! static_cast<bool>(audio["absent"]) && audio["types"].size() > 0 && audio["midiInputs"].isArray(), juce::JSON::toString(audio));
        expect(! static_cast<bool>(second->act("audio.set", args({ { "type", "No such type" } }))["ok"]));
        expect(! static_cast<bool>(second->act("audio.set", args({ { "rate", 12345 } }))["ok"]), "no device: no rate");
        expect(! static_cast<bool>(second->act("audio.midi", args({ { "id", "no such input" }, { "on", true } }))["ok"]));
        synth->audioDevices = nullptr;
    }
};

class LinkOutputAndChannelTests final : public juce::UnitTest
{
public:
    LinkOutputAndChannelTests() : juce::UnitTest("Link: the app's output channels and MIDI channel", "Link") {}

    void runTest() override
    {
        using coolsynth::tests::StandInType;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto bridge = bridgeOf(*synth);
        const auto set = [&bridge](const char* key, const juce::var& value) { return static_cast<bool>(bridge->act("audio.set", args({ { key, value } }))["ok"]); };
        const auto audio = [&bridge] { return topic(*bridge, "audio"); };

        beginTest("In a host neither: no topic, both messages refused");
        expect(static_cast<bool>(topic(*bridge, "audio")["absent"]));
        expect(! set("outputChannels", 3));
        expectEquals(bridge->act("audio.midi", args({ { "channel", 5 } }))["error"].toString(), juce::String("the host's"));
        expectEquals(synth->midiChannel(), 0);

        juce::AudioDeviceManager devices; // stand-ins alone: no real device
        devices.addAudioDeviceType(std::make_unique<StandInType>("CoreAudio", true, std::vector<StandInType::Made> {
            { "Speakers", { "Left", "Right" } }, { "XR18", coolsynth::tests::numberedOutputs(18) }, { "Dock", coolsynth::tests::numberedOutputs(4) } }));
        devices.addAudioDeviceType(std::make_unique<StandInType>("Other", true, std::vector<StandInType::Made> { { "XR18", coolsynth::tests::numberedOutputs(18) } }));
        (void) devices.initialise(0, 2, nullptr, true);
        int kept = 0;
        synth->audioDevices = [&devices] { return &devices; };
        synth->rememberAudioDevices = [&kept] { ++kept; };
        bridge = bridgeOf(*synth);

        beginTest("Two outputs: no pairs, and none to choose");
        expect(audio()["outputPairs"].size() == 0 && static_cast<int>(audio()["outputChannels"]) == 1, juce::JSON::toString(audio()));
        expect(! set("outputChannels", 3) && ! set("outputChannels", 1));

        beginTest("18 outputs: nine pairs; 15/16 chosen, remembered and kept by the sample rate; what is no pair refused");
        expect(set("output", "XR18"));
        expect(audio()["outputPairs"].size() == 9 && audio()["outputPairs"][7]["name"].toString() == "15/16" && static_cast<int>(audio()["outputPairs"][7]["first"]) == 15,
               juce::JSON::toString(audio()));
        const int before = kept;
        expect(set("outputChannels", 15));
        expectEquals(kept, before + 1);
        expectEquals(static_cast<int>(audio()["outputChannels"]), 15);
        expect(set("rate", 44100) && set("output", "XR18"));
        expectEquals(static_cast<int>(audio()["outputChannels"]), 15);
        for (const auto& wrong : { juce::var(2), juce::var(0), juce::var(19), juce::var(-1), juce::var("x"), juce::var(1.5) })
            expect(! set("outputChannels", wrong), wrong.toString());
        expectEquals(static_cast<int>(audio()["outputChannels"]), 15);

        beginTest("A rate or a buffer keeps the outputs in use, no pair among them: one alone, four, an uneven two");
        for (const auto& channels : { std::vector<int> { 4 }, std::vector<int> { 0, 1, 2, 3 }, std::vector<int> { 1, 2 }, std::vector<int> { 14, 15 } })
        {
            auto setup = devices.getAudioDeviceSetup();
            setup.useDefaultOutputChannels = false;
            setup.outputChannels.clear();
            for (const int c : channels)
                setup.outputChannels.setBit(c);
            const auto chosen = setup.outputChannels;
            expect(devices.setAudioDeviceSetup(setup, true).isEmpty());
            expect(set("rate", 48000) && set("buffer", 128) && set("rate", 44100) && set("buffer", 256));
            auto* device = devices.getCurrentAudioDevice();
            expect(device->getActiveOutputChannels() == chosen, chosen.toString(2) + " became " + device->getActiveOutputChannels().toString(2));
            expect(device->getCurrentBufferSizeSamples() == 256 && juce::exactlyEqual(device->getCurrentSampleRate(), 44100.0));
        }

        beginTest("Another device or another type starts on its first pair, and so does the same one chosen again after it");
        expect(set("output", "Dock"));
        expectEquals(static_cast<int>(audio()["outputChannels"]), 1);
        expect(devices.getCurrentAudioDevice()->getActiveOutputChannels().countNumberOfSetBits() == 2);
        expect(set("output", "XR18"));
        expectEquals(static_cast<int>(audio()["outputChannels"]), 1);
        expect(set("outputChannels", 15) && set("type", "Other"));
        expectEquals(static_cast<int>(audio()["outputChannels"]), 1);
        expect(set("type", "CoreAudio")); // its last setup, JUCE's own memory of it, was on 15/16
        expectEquals(static_cast<int>(audio()["outputChannels"]), 1);

        beginTest("The MIDI channel: Omni at first; 1 to 16 and Omni taken and remembered, the rest refused");
        int remembered = -1;
        synth->rememberMidiChannel = [&remembered](int channel) { remembered = channel; };
        expectEquals(static_cast<int>(audio()["midiChannel"]), 0);
        for (const int channel : { 5, 16, 1, 0 })
        {
            expect(static_cast<bool>(bridge->act("audio.midi", args({ { "channel", channel } }))["ok"]));
            expect(remembered == channel && synth->midiChannel() == channel && static_cast<int>(audio()["midiChannel"]) == channel);
        }
        for (const auto& wrong : { juce::var(17), juce::var(-1), juce::var(2.5), juce::var("5"), juce::var(true) })
            expect(! static_cast<bool>(bridge->act("audio.midi", args({ { "channel", wrong } }))["ok"]), wrong.toString());
        expectEquals(synth->midiChannel(), 0);

        beginTest("The app's settings keep the channel, Omni when never chosen");
        juce::PropertySet settings;
        coolsynth::standalone::StandaloneSettingsStore store(settings);
        expectEquals(store.getMidiChannel(), 0);
        store.setMidiChannel(5);
        expectEquals(coolsynth::standalone::StandaloneSettingsStore(settings).getMidiChannel(), 5);

        synth->audioDevices = nullptr;
    }
};

class LinkComputerKeysTests final : public juce::UnitTest
{
public:
    LinkComputerKeysTests() : juce::UnitTest("Link: the computer keys, a layer's menu and Clear layer", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->loadInit(); // one layer
        auto bridge = bridgeOf(*synth);
        auto& model = synth->getInterfaceModel();

        beginTest("In a host the keys topic has no computer keys, and keys.computer is refused");
        expect(topic(*bridge, "keys")["computer"].isVoid());
        expect(! static_cast<bool>(bridge->act("keys.computer", args({ { "on", false } }))["ok"]));

        beginTest("The app: computer { on, hold }; keys.computer off and on, keys.hold as HOLD, refused while the keys are off");
        synth->actAsAppForTesting(true);
        const auto computer = topic(*bridge, "keys")["computer"];
        expect(computer.isObject() && static_cast<bool>(computer["on"]) == synth->computerKeysOn(), juce::JSON::toString(computer));
        expect(static_cast<bool>(bridge->act("keys.computer", args({ { "on", true } }))["ok"]) && synth->computerKeysOn());
        const bool held = model.holdOn();
        expect(static_cast<bool>(bridge->act("keys.hold", args({ { "on", ! held } }))["ok"]));
        expect(model.holdOn() == ! held);
        expect(static_cast<bool>(topic(*bridge, "keys")["computer"]["hold"]) == ! held);
        bridge->act("keys.hold", args({ { "on", held } }));
        bridge->act("keys.computer", args({ { "on", false } }));
        expect(! synth->computerKeysOn());
        expect(! static_cast<bool>(bridge->act("keys.hold", args({ { "on", true } }))["ok"]), "Hold needs the keys");
        bridge->act("keys.computer", args({ { "on", true } }));

        beginTest("One Hold (0.43.0): with the arp on keys.hold switches the arp's Hold and both read the same");
        {
            namespace ids = coolsynth::parameters::ids;
            auto* arp = synth->getValueTreeState().getParameter(ids::arpEnabled);
            auto* latch = synth->getValueTreeState().getParameter(ids::arpLatch);
            arp->setValueNotifyingHost(0.0f);
            latch->setValueNotifyingHost(0.0f);
            model.followArp();
            expect(! static_cast<bool>(topic(*bridge, "keys")["computer"]["arp"]));
            // sustaining, then the arp on: the topic shows the arp's Hold, on
            bridge->act("keys.hold", args({ { "on", true } }));
            expect(static_cast<bool>(topic(*bridge, "keys")["computer"]["hold"]) && latch->getValue() < 0.5f, "a sustain, the arp off");
            arp->setValueNotifyingHost(1.0f);
            model.followArp();
            auto computerNow = topic(*bridge, "keys")["computer"];
            expect(static_cast<bool>(computerNow["arp"]) && static_cast<bool>(computerNow["hold"]) && latch->getValue() >= 0.5f,
                   juce::JSON::toString(computerNow));
            // keys.hold off: the arp's Hold off, as its card reads it
            expect(static_cast<bool>(bridge->act("keys.hold", args({ { "on", false } }))["ok"]));
            expect(latch->getValue() < 0.5f && ! static_cast<bool>(topic(*bridge, "keys")["computer"]["hold"]));
            const auto card = [&bridge] { return bridge->watch(juce::Array<juce::var> { juce::var(ids::arpLatch) })[ids::arpLatch]; };
            expect(static_cast<float>(card()["norm"]) < 0.5f, "the arp card's Hold reads off");
            // the arp card's Hold on: the keys' Hold lit
            latch->setValueNotifyingHost(1.0f);
            expect(static_cast<bool>(topic(*bridge, "keys")["computer"]["hold"]));
            expect(card()["hint"].toString().contains("Hold under the keys is the same switch"), card()["hint"].toString());
            // the arp off with its Hold on: the keys' Hold off
            arp->setValueNotifyingHost(0.0f);
            model.followArp();
            expect(! static_cast<bool>(topic(*bridge, "keys")["computer"]["hold"]) && latch->getValue() >= 0.5f);
            latch->setValueNotifyingHost(0.0f);
        }

        beginTest("The computer keys' letters: from their lowest note, the letter each plays; none while they are off");
        coolsynth::ui::ComputerKeys typing(synth->getKeyboardState(), model);
        bridge->setComputerKeys(&typing);
        auto letters = topic(*bridge, "keys")["computer"]["letters"];
        expectEquals(static_cast<int>(letters["low"]), typing.lowNote());
        expectEquals(letters["each"].size(), 18);
        expectEquals(letters["each"][0].toString(), typing.letterForNote(typing.lowNote()));
        bridge->act("keys.computer", args({ { "on", false } }));
        expect(topic(*bridge, "keys")["computer"]["letters"].isVoid());
        bridge->act("keys.computer", args({ { "on", true } }));
        bridge->setComputerKeys(nullptr);
        synth->actAsAppForTesting(false);

        beginTest("The player's keyboard over the keys: its notes and words while Keyboard size has one, none without");
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        setup.useForTesting({}); // nothing written to this computer's setup
        setup.setKeyboardKeys(25);
        const auto keyboard = topic(*bridge, "keys")["keyboard"];
        expect(keyboard.isObject(), juce::JSON::toString(keyboard));
        expectEquals(static_cast<int>(keyboard["high"]) - static_cast<int>(keyboard["low"]), 24);
        expect(keyboard["says"].toString().startsWith("Your keyboard's 25 keys: "), keyboard["says"].toString());
        setup.setKeyboardKeys(0);
        expect(topic(*bridge, "keys")["keyboard"].isVoid() || model.hardwareConnected());

        beginTest("layer.menu: the panel's rows with their column's head; one layer: Delete dim, its card rows");
        const auto menu = bridge->act("layer.menu", args({ { "layer", "A" } }));
        expect(static_cast<bool>(menu["ok"]) && menu["head"].toString() == "Layer A", juce::JSON::toString(menu));
        bool deleteDim = false, card = false;
        for (int i = 0; i < menu["rows"].size(); ++i)
        {
            const auto row = menu["rows"][i];
            deleteDim = deleteDim || (row["key"].toString() == "delete" && static_cast<bool>(row["dim"]));
            card = card || (row["key"].toString().startsWith("card:pA.") && row["head"].toString() == "Copy one card to Layer B");
        }
        expect(deleteDim, "Delete layer dim with one layer");
        expect(card, "a card row under its own head");
        expect(! static_cast<bool>(bridge->act("layer.do", args({ { "layer", "A" }, { "key", "delete" } }))["ok"]));
        expect(! static_cast<bool>(bridge->act("layer.menu", args({ { "layer", "C" } }))["ok"]));

        beginTest("layer.do: Copy to Layer B fills B and says it; layer.clear clears it, refused on an empty layer");
        const auto copied = bridge->act("layer.do", args({ { "layer", "A" }, { "key", "copyAcross" } }));
        expect(static_cast<bool>(copied["ok"]) && copied["words"].toString().isNotEmpty(), juce::JSON::toString(copied));
        expect(! model.layerEmpty(1), "layer B has the copy");
        expect(static_cast<bool>(bridge->act("layer.clear", args({ { "layer", "B" } }))["ok"]));
        expect(model.layerEmpty(1), "layer B cleared");
        expect(! static_cast<bool>(bridge->act("layer.clear", args({ { "layer", "B" } }))["ok"]), "an empty layer refused");

        beginTest("layer.do on B: Delete layer, layer A in view again");
        bridge->act("layer.do", args({ { "layer", "A" }, { "key", "copyAcross" } }));
        bridge->act("view.set", args({ { "layer", "B" } }));
        const auto deleted = bridge->act("layer.do", args({ { "layer", "B" }, { "key", "delete" } }));
        expect(static_cast<bool>(deleted["ok"]), juce::JSON::toString(deleted));
        expect(model.layerEmpty(1));
        expectEquals(synth->getViewState().layerInView(), 0);
    }
};

class LinkSamplesTabTests final : public juce::UnitTest
{
public:
    LinkSamplesTabTests() : juce::UnitTest("Link: the browser's Samples tab and Clear layer's layer", "Link") {}

    void runTest() override
    {
        using coolsynth::presets::Ratings;
        const juce::ScopedJuceInitialiser_GUI gui;
        const juce::TemporaryFile temp;
        const auto folder = temp.getFile();
        (void) folder.createDirectory();
        Ratings::setFileForTesting(folder.getChildFile("ratings.json")); // Recent beside it, not the player's
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->loadInit();
        auto bridge = bridgeOf(*synth);
        bridge->act("browser.open", args({}));

        beginTest("clearLayer on every tab; the Samples tab's filters, rows, For words and Add files");
        expectEquals(topic(*bridge, "browser")["clearLayer"].toString(), juce::String("A"));
        expect(static_cast<bool>(bridge->act("browser.tab", args({ { "tab", "samples" } }))["ok"]));
        auto b = topic(*bridge, "browser");
        expectEquals(b["tab"].toString(), juce::String("samples"));
        expectEquals(b["into"].toString(), juce::String("A"));
        expectEquals(b["filters"].size(), 2);
        expect(b["filters"][0]["all"].isVoid() && b["filters"][0]["chosen"].toString() == "Instruments", juce::JSON::toString(b["filters"]));
        expect(b["rows"].size() > 0, "the made samples at least");
        expect(b["for"].toString().startsWith("For A"), b["for"].toString());
        expect(b["forHint"].toString().isNotEmpty() && ! static_cast<bool>(b["addFiles"]));
        expect(! static_cast<bool>(bridge->act("browser.filter", args({ { "key", "source" }, { "value", "" } }))["ok"]), "Source has no All");
        expect(static_cast<bool>(bridge->act("browser.filter", args({ { "key", "source" }, { "value", "Your files" } }))["ok"]));
        expect(static_cast<bool>(topic(*bridge, "browser")["addFiles"]), "Add files on Your files");
        bridge->act("browser.filter", args({ { "key", "source" }, { "value", "Instruments" } }));

        beginTest("sound.load of a sample: into the slot the For words named, its row marked and loaded");
        const int id = b["rows"][0]["id"];
        const auto loaded = bridge->act("sound.load", args({ { "id", id } }));
        expect(static_cast<bool>(loaded["ok"]) && static_cast<bool>(loaded["loaded"]), juce::JSON::toString(loaded));
        b = topic(*bridge, "browser");
        expectEquals(static_cast<int>(b["loaded"]), id);
        expectEquals(b["rows"][0]["marks"].toString(), juce::String("A"));
        expect(static_cast<bool>(bridge->act("sound.rate", args({ { "id", id }, { "stars", 3 } }))["ok"]));
        expectEquals(static_cast<int>(topic(*bridge, "browser")["rows"][0]["stars"]), 3);

        beginTest("A sample's load from the sound's name: the browser becomes that card's (no Clear), its slot empty before: no Undo");
        b = topic(*bridge, "browser");
        const auto code = b["card"].toString(); // "A G2": the slot the sample went into
        expect(code.startsWith("A G") && b["clearLayer"].isVoid() && b["undo"].isVoid(), code + " " + b["undo"].toString());
        const coolsynth::samples::SlotRef card { 0, code.getTrailingIntValue() };

        beginTest("browser.open from the card's sample: its browser on Samples; another sample, and Undo puts the first back");
        juce::String sampleId;
        for (auto* p : synth->getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p); r != nullptr && sampleId.isEmpty())
                if (const auto slot = coolsynth::samples::slotOfSampleSetting(*synth, r->getParameterID()); slot.has_value() && slot->layer == 0 && slot->slot == card.slot)
                    sampleId = r->getParameterID();
        expect(sampleId.isNotEmpty(), "the card's sample setting");
        expect(! static_cast<bool>(bridge->act("browser.open", args({ { "id", "no.such.setting" } }))["ok"]));
        expect(static_cast<bool>(bridge->act("browser.open", args({ { "id", sampleId } }))["ok"]));
        const auto first = coolsynth::samples::playing(*synth, card);
        expect(first.has_value());
        b = topic(*bridge, "browser");
        expect(b["tab"].toString() == "samples" && b["card"].toString() == code, juce::JSON::toString(b["tab"]));
        expect(b["for"].toString().startsWith("For A"), b["for"].toString());
        expect(b["undo"].isVoid(), "nothing picked yet: no Undo naming the sample that plays (" + b["undo"].toString() + ")");
        const int other = b["rows"][1]["id"];
        expect(static_cast<bool>(bridge->act("sound.load", args({ { "id", other } }))["ok"]));
        expect(! coolsynth::samples::playing(*synth, card)->sameAs(*first), "the second sample plays");
        expectEquals(topic(*bridge, "browser")["undo"].toString(), "Undo: back to " + first->title());
        expect(static_cast<bool>(bridge->act("browser.undo", args({}))["ok"]));
        expect(coolsynth::samples::playing(*synth, card)->sameAs(*first), "Undo: the first sample again");

        beginTest("Cancel: the card's sample as the browser became the card's back, one undo step, the browser closed");
        expect(static_cast<bool>(bridge->act("sound.load", args({ { "id", other } }))["ok"]));
        expect(! coolsynth::samples::playing(*synth, card)->sameAs(*first), "the second sample plays");
        expect(static_cast<bool>(bridge->act("browser.cancel", args({}))["ok"]));
        expect(coolsynth::samples::playing(*synth, card)->sameAs(*first), "Cancel: the first sample again");
        expect(! static_cast<bool>(topic(*bridge, "browser")["open"]), "Cancel closes");
        expect(synth->getUndoLabel().startsWith("Cancel: back to "), synth->getUndoLabel());
        bridge->act("browser.open", args({ { "id", sampleId } }));
        const auto revision = synth->undoRevision();
        bridge->act("browser.cancel", args({}));
        expectEquals(static_cast<int>(synth->undoRevision()), static_cast<int>(revision), "nothing changed: no step");

        beginTest("The sound's browser: Undo back to the edit a Revert replaced; the locks a load keeps");
        bridge->act("browser.open", args({}));
        expect(topic(*bridge, "browser")["card"].isVoid());
        synth->revertToLoaded(); // the samples were an edit: kept for the foot's Undo
        expect(synth->hasEditRecall());
        expect(topic(*bridge, "browser")["undo"].toString().startsWith("Undo: back to "));
        expect(static_cast<bool>(bridge->act("browser.undo", args({}))["ok"]));
        expect(! synth->hasEditRecall() && coolsynth::samples::playing(*synth, card).has_value(), "the edit back");
        expect(! static_cast<bool>(bridge->act("browser.undo", args({}))["ok"]), "nothing more to undo");
        expect(topic(*bridge, "browser")["locks"].isVoid());
        synth->setLocked(sampleId, true);
        expect(topic(*bridge, "browser")["locks"].toString().startsWith("Locked: "), topic(*bridge, "browser")["locks"].toString());
        synth->clearLocks();

        beginTest("A sample row's menu: Load into layer A puts it into A's slot; Show in folder for own files only");
        {
            namespace st = coolsynth::ui::sampleTab;
            const auto rows = st::rowsOf(coolsynth::samples::Card::sample, coolsynth::samples::sources[0]);
            expect(rows.size() > 2);
            const auto& pick = rows[2];
            const auto m = st::rowMenu(*synth, pick, coolsynth::samples::Card::sample);
            const auto& items = m.columns[0].items;
            expect(items[0].enabled && items[0].right == code, items[0].right);
            expect(! items.back().enabled, "a built-in sample has no file to show");
            expect(st::doRowPick(*synth, pick, coolsynth::samples::Card::sample, items[0].id));
            expect(coolsynth::samples::playing(*synth, card)->sameAs(pick));
        }

        beginTest("sample.menu and sample.do: the page's menu of a sample row, Show in folder for the player's own file only");
        {
            // the player's files in this test's own folder, never Documents/CoolSynth/My Samples
            using coolsynth::synth::v3::UserLibrary;
            const auto mine = folder.getChildFile("My Samples");
            (void) mine.createDirectory();
            UserLibrary::instance().setFolder(mine);
            {
                juce::WavAudioFormat format;
                std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(mine.getChildFile("Mine.wav"));
                auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(48000.0).withNumChannels(1).withBitsPerSample(24));
                juce::AudioBuffer<float> buffer(1, 4800);
                buffer.clear();
                expect(writer != nullptr && writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples()));
            }
            const auto rowsOf = [&](const juce::var& menu)
            {
                juce::StringArray said;
                if (const auto* rows = menu["rows"].getArray())
                    for (const auto& r : *rows)
                        said.add(static_cast<bool>(r["rule"]) ? juce::String("-")
                                                          : r["key"].toString() + (static_cast<bool>(r["dim"]) ? " dim " : " ") + r["note"].toString());
                return said.joinIntoString(", ");
            };
            bridge->act("browser.tab", args({ { "tab", "samples" } }));
            bridge->act("browser.filter", args({ { "key", "source" }, { "value", "Instruments" } }));
            const int built = topic(*bridge, "browser")["rows"][1]["id"];
            const auto menu = bridge->act("sample.menu", args({ { "id", built } }));
            expect(static_cast<bool>(menu["ok"]) && menu["head"].toString().isNotEmpty(), juce::JSON::toString(menu));
            // B: the slot a load fills (an empty one, made a Sample), else why none
            const auto inB = coolsynth::samples::targetFor(*synth, 1);
            const juce::String rowB = inB.has_value() ? "loadB " + inB->slot.code() : juce::String("loadB dim no slot free");
            expectEquals(rowsOf(menu), "loadA " + code + ", " + rowB + ", -, show dim built in");
            const auto refused = bridge->act("sample.do", args({ { "id", built }, { "key", "show" } }));
            expect(! static_cast<bool>(refused["ok"]) && refused["error"].toString() == "Show in folder: built in", juce::JSON::toString(refused));
            expect(! static_cast<bool>(bridge->act("sample.do", args({ { "id", built }, { "key", "nothing" } }))["ok"]));
            expect(! static_cast<bool>(bridge->act("sample.menu", args({ { "id", 12 } }))["ok"]), "a sound's id is no sample");
            const auto revision = synth->undoRevision();
            const auto loadedA = bridge->act("sample.do", args({ { "id", built }, { "key", "loadA" } }));
            expect(static_cast<bool>(loadedA["ok"]) && static_cast<bool>(loadedA["done"]), juce::JSON::toString(loadedA));
            expect(synth->undoRevision() != revision, "one undo step");
            expectEquals(coolsynth::samples::playing(*synth, card)->title(), menu["head"].toString(), "into A's slot");

            bridge->act("browser.filter", args({ { "key", "source" }, { "value", "Your files" } }));
            const auto own = topic(*bridge, "browser")["rows"];
            expect(own.size() == 1 && own[0]["name"].toString() == "Mine", juce::JSON::toString(own));
            const auto ownMenu = bridge->act("sample.menu", args({ { "id", static_cast<int>(own[0]["id"]) } }));
            expectEquals(rowsOf(ownMenu), "loadA " + code + ", " + rowB + ", -, show "); // not picked: it opens a file window
            (void) mine.getChildFile("Mine.wav").deleteFile();
            expect(rowsOf(bridge->act("sample.menu", args({ { "id", static_cast<int>(own[0]["id"]) } }))).endsWith("show dim file missing"), "its file gone");
            bridge->act("browser.filter", args({ { "key", "source" }, { "value", "Instruments" } }));
            UserLibrary::instance().setFolder(juce::File());
        }

        beginTest("Back on Sounds: its own rows and filters again");
        bridge->act("browser.tab", args({ { "tab", "sounds" } }));
        b = topic(*bridge, "browser");
        expectEquals(b["tab"].toString(), juce::String("sounds"));
        expect(b["for"].isVoid() && b["clearLayer"].toString() == "A");
        Ratings::setFileForTesting({});
        (void) folder.deleteRecursively();
    }
};

class LinkArpLoopsTests final : public juce::UnitTest
{
public:
    LinkArpLoopsTests() : juce::UnitTest("Link: the arp's Euclid loops and an envelope modulator's fill", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto link = bridgeOf(*synth);
        link->pageReady();
        const auto set = [&](const char* id, float plain)
        {
            auto* p = synth->getValueTreeState().getParameter(id);
            p->setValueNotifyingHost(p->convertTo0to1(plain));
        };

        beginTest("The arp topic carries the two loops as the engine built them, the slot playing walking");
        set(coolsynth::parameters::ids::arpEnabled, 1.0f);
        set(coolsynth::parameters::ids::arpRhythm, 1.0f);
        set(coolsynth::parameters::ids::arpEuclideanSteps, 8.0f);
        set(coolsynth::parameters::ids::arpEuclideanPulses, 3.0f);
        constexpr int block = 512;
        synth->prepareToPlay(48000.0, block);
        synth->getLiveState().windowShown();
        juce::AudioBuffer<float> audio(2, block);
        juce::MidiBuffer midi;
        link->act("note.on", args({ { "note", 60 }, { "velocity", 100 } }));
        juce::Array<int> slots;
        juce::var loops;
        for (int b = 0; b < 200; ++b)
        {
            synth->processBlock(audio, midi);
            link->tick();
            loops = topic(*link, "arp")["loops"];
            const int now = loops["trigger"]["now"];
            if (slots.isEmpty() || slots.getLast() != now)
                slots.add(now);
        }
        expect(static_cast<bool>(loops["on"]), juce::JSON::toString(loops, true));
        expectEquals(static_cast<int>(loops["trigger"]["length"]), 8);
        const auto hits = loops["trigger"]["hits"];
        expectEquals(hits.size(), 8);
        int count = 0;
        for (int i = 0; i < hits.size(); ++i)
            count += static_cast<bool>(hits[i]) ? 1 : 0;
        expectEquals(count, 3, "three triggers in eight");
        expect(static_cast<bool>(hits[0]), "the first slot a hit");
        expect(slots.size() >= 4, "the trigger loop's slot moves: " + juce::String(slots.size()) + " slots seen");
        expectEquals(loops["note"]["hits"].size(), static_cast<int>(loops["note"]["length"]));
        expect(static_cast<int>(loops["note"]["now"]) >= 0, "the note loop's slot just played");
        synth->getLiveState().windowHidden();
        synth->releaseResources();

        beginTest("An envelope modulator's picture is served with its fill, an LFO's without");
        link->act("modulator.show", args({ { "layer", "A" }, { "key", "env3" } })); // its tile, if the sound has none
        link->act("modulator.show", args({ { "layer", "A" }, { "key", "lfo2" } }));
        const auto cards = topic(*link, "pictures")["cards"];
        expect(cards["pA.mod.env3"]["lines"].size() > 0 && static_cast<bool>(cards["pA.mod.env3"]["fill"]), juce::JSON::toString(cards["pA.mod.env3"], true));
        expect(! static_cast<bool>(cards["pA.mod.lfo2"]["fill"]), "an LFO's line alone");
    }
};

class LinkArpStepsTests final : public juce::UnitTest
{
public:
    LinkArpStepsTests() : juce::UnitTest("Link: the larger Arp view's steps", "Link") {}

    void runTest() override
    {
        namespace ids = coolsynth::parameters::ids;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto link = bridgeOf(*synth);
        link->pageReady();
        auto* velocity = synth->getValueTreeState().getParameter(ids::arpStepVelocityIds[2]);
        auto* on = synth->getValueTreeState().getParameter(ids::arpStepOnIds[2]);

        beginTest("A step's velocity dragged through the link: the parameter moved, one undo step");
        const float before = velocity->getValue();
        link->begin(ids::arpStepVelocityIds[2]);
        link->set(ids::arpStepVelocityIds[2], 0.3f);
        link->set(ids::arpStepVelocityIds[2], 0.5f);
        link->end(ids::arpStepVelocityIds[2]);
        expectWithinAbsoluteError(velocity->getValue(), 0.5f, 1.0e-4f);
        expect(synth->undo(), "one undo step");
        expectWithinAbsoluteError(velocity->getValue(), before, 1.0e-4f, "the whole drag undone at once");

        beginTest("A step's key clicked: one undo step");
        link->set(ids::arpStepOnIds[2], 0.0f);
        expect(on->getValue() < 0.5f);
        expect(synth->undo());
        expect(on->getValue() >= 0.5f);

        beginTest("The synth's words for a step's bars and key, and the arp topic's steps");
        synth->getValueTreeState().getParameter(ids::arpGate)->setValueNotifyingHost(0.6f);
        synth->getValueTreeState().getParameter(ids::arpStepLengthIds[2])->setValueNotifyingHost(0.5f);
        const auto watched = link->watch(juce::Array<juce::var> { ids::arpStepLengthIds[2], ids::arpStepVelocityIds[2], ids::arpStepOnIds[2] });
        expectEquals(watched[ids::arpStepLengthIds[2]]["says"].toString(), juce::String("Length, step 3  50 % of Gate 60 % = 30 %"));
        expect(watched[ids::arpStepVelocityIds[2]]["says"].toString().endsWith("of the key's velocity"), watched[ids::arpStepVelocityIds[2]]["says"].toString());
        expectEquals(watched[ids::arpStepOnIds[2]]["says"].toString(), juce::String("Step 3: on"));
        link->act("arp.setNote", args({ { "step", 3 }, { "note", 1 }, { "octave", 1 } }));
        const auto steps = topic(*link, "arp")["stepNotes"];
        expectEquals(steps.size(), ids::arpStepCount);
        expectEquals(static_cast<int>(steps[2]["note"]), 1);
        expectEquals(static_cast<int>(steps[2]["octave"]), 1);
    }
};

class LinkPictureEditTests final : public juce::UnitTest
{
public:
    LinkPictureEditTests() : juce::UnitTest("Link: editing on the pictures", "Link") {}

    void runTest() override
    {
        namespace pv = coolsynth::parameters::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        juce::var lastTick;
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&lastTick](const char* event, const juce::var& payload)
        {
            if (juce::String(event) == "link.tick")
                lastTick = payload;
        });
        link->pageReady();
        auto& state = synth->getValueTreeState();
        const auto value = [&state](const juce::String& id) { return state.getParameter(id)->getValue(); };
        const auto drag = [&link](const juce::String& key, const juce::String& handle, const juce::String& phase, double x, double y)
        {
            return static_cast<bool>(link->act("picture.drag", args({ { "key", key }, { "handle", handle }, { "x", x }, { "y", y }, { "phase", phase } }))["ok"]);
        };
        const auto handleOf = [](const juce::var& entry, const juce::String& wanted)
        {
            for (const auto& h : *entry["handles"].getArray())
                if (h["name"].toString() == wanted)
                    return h;
            return juce::var();
        };

        beginTest("The topic carries the handles: a filter's on its card, the Amp Env's large picture and the card that opens it");
        link->act("modulator.show", args({ { "layer", "A" }, { "key", "step" } }));
        auto cards = topic(*link, "pictures")["cards"];
        juce::String filter;
        for (const auto& c : cards.getDynamicObject()->getProperties())
            if (c.value["handles"].isArray() && ! handleOf(c.value, "cutoff").isVoid())
                filter = c.name.toString();
        expect(filter.isNotEmpty(), "a filter card with its handle");
        expectEquals(cards["pA.amp"]["opens"].toString(), juce::String("pA.amp.large"));
        const auto large = cards["pA.amp.large"];
        expectEquals(large["name"].toString(), juce::String("Amp Env"));
        expectEquals(large["handles"].size(), 6, "three points, three bends");
        expect(large["rulers"]["x"].size() > 1 && large["rulers"]["y"].size() == 3, juce::JSON::toString(large["rulers"], true));
        expect(handleOf(large, "decay")["says"].toString().contains("Sustain"), handleOf(large, "decay")["says"].toString());

        beginTest("A drag on the filter's handle moves Cutoff and Resonance as one undo step");
        {
            const auto cutoff = filter + ".p1", resonance = filter + ".p2";
            const float cutoffBefore = value(cutoff), resonanceBefore = value(resonance);
            const auto h = handleOf(cards[juce::Identifier(filter)], "cutoff");
            const double x = h["x"], y = h["y"];
            expect(drag(filter, "cutoff", "begin", x, y));
            expect(drag(filter, "cutoff", "move", x + 0.1, y - 0.1));
            expect(drag(filter, "cutoff", "end", x + 0.15, y - 0.2));
            expect(value(cutoff) > cutoffBefore + 0.01f && value(resonance) > resonanceBefore + 0.01f, "both moved");
            expect(synth->undo(), "one undo step");
            expectWithinAbsoluteError(value(cutoff), cutoffBefore, 1.0e-4f);
            expectWithinAbsoluteError(value(resonance), resonanceBefore, 1.0e-4f, "the whole drag undone at once");
        }

        beginTest("The envelope's Decay point: Decay and Sustain in one drag, one undo step");
        {
            const auto plan = coolsynth::ui::cardScreen::planOf(coolsynth::ui::envelopeCardView(0, true));
            const auto decay = plan.ids[3], sustain = plan.ids[4];
            const float decayBefore = value(decay), sustainBefore = value(sustain);
            const auto h = handleOf(large, "decay");
            const double x = h["x"], y = h["y"];
            expect(drag("pA.amp.large", "decay", "begin", x, y));
            expect(drag("pA.amp.large", "decay", "end", x + 0.05, std::min(1.0, y + 0.2)));
            expect(value(decay) > decayBefore && value(sustain) < sustainBefore, "longer and lower");
            expect(synth->undo());
            expectWithinAbsoluteError(value(decay), decayBefore, 1.0e-4f);
            expectWithinAbsoluteError(value(sustain), sustainBefore, 1.0e-4f);
        }

        beginTest("A stroke over the step bars, one skipped, is one undo step; its tick sends the step picture alone");
        {
            const auto step = cards["pA.mod.step"];
            expect(step["handles"].size() >= 4, juce::JSON::toString(step, true));
            juce::StringArray ids;
            std::vector<float> before;
            for (int i = 1; i <= 4; ++i)
            {
                ids.add(pv::stepParameterId(pv::Part::a, "s" + juce::String(i)));
                before.push_back(value(ids[i - 1]));
            }
            const auto barX = [&step](int i) { return static_cast<double>(step["handles"][i]["x"]); };
            link->tickTaken();
            link->tick(); // the pictures as they are
            expect(drag("pA.mod.step", "s1", "begin", barX(0), 0.2));
            expect(drag("pA.mod.step", "s2", "move", barX(1), 0.2));
            expect(drag("pA.mod.step", "s4", "end", barX(3), 0.2));
            for (int i = 0; i < 4; ++i)
                expect(state.getRawParameterValue(ids[i])->load() > 0.5f, ids[i] + " drawn up, s3 between included");
            link->tickTaken();
            link->tick();
            const auto sent = lastTick["topics"]["pictures"];
            expect(static_cast<bool>(sent["patch"]) && sent["cards"].hasProperty("pA.mod.step") && ! sent["cards"].hasProperty("pA.amp"),
                   juce::JSON::toString(sent, true).substring(0, 400));
            expect(synth->undo(), "one undo step");
            for (int i = 0; i < 4; ++i)
                expectWithinAbsoluteError(value(ids[i]), before[static_cast<std::size_t>(i)], 1.0e-4f);
        }

        beginTest("The EQ's large picture: a band dragged moves Freq and Gain as one undo step; the wheel its Width");
        {
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.i1.type"));
            expect(type != nullptr);
            (void) synth->getInterfaceModel().changeType("pA.i1.type", type->choices.indexOf("EQ"), "Type");
            // the card's picture (the drawing edit-eq-step's rule): its bands as handles, its large view and the least
            // gap, for the page to edit it in place while they lie that far apart as it draws it
            cards = topic(*link, "pictures")["cards"];
            expectEquals(cards["pA.i1"]["opens"].toString(), juce::String("pA.i1.large"));
            expectEquals(static_cast<double>(cards["pA.i1"]["gap"]), 8.0, "the least gap");
            expectEquals(cards["pA.i1"]["handles"].size(), 4, "the bands on the card");
            if (cards["pA.i1"]["handles"].size() == 4)
            {
                const auto h = handleOf(cards["pA.i1"], "band1");
                const float before = value("pA.i1.p1");
                expect(drag("pA.i1", "band1", "begin", h["x"], h["y"]));
                expect(drag("pA.i1", "band1", "end", static_cast<double>(h["x"]) + 0.05, h["y"]));
                expect(value("pA.i1.p1") > before, "dragged right on the card: a higher frequency");
                expect(synth->undo(), "one undo step");
                expectWithinAbsoluteError(value("pA.i1.p1"), before, 1.0e-4f);
            }
            const auto eq = cards["pA.i1.large"];
            expectEquals(eq["handles"].size(), 4, juce::JSON::toString(eq, true).substring(0, 400));
            juce::String bell;
            for (const auto& h : *eq["handles"].getArray())
                if (h["axes"].toString() == "xy" && bell.isEmpty())
                    bell = h["name"].toString();
            expect(bell.isNotEmpty(), "a band with a gain");
            const int b = bell.getTrailingIntValue() - 1;
            const auto freq = "pA.i1.p" + juce::String(3 * b + 1), gain = "pA.i1.p" + juce::String(3 * b + 2), width = "pA.i1.p" + juce::String(3 * b + 3);
            const float freqBefore = value(freq), gainBefore = value(gain), widthBefore = value(width);
            const auto h = handleOf(eq, bell);
            const double x = h["x"], y = h["y"];
            expect(drag("pA.i1.large", bell, "begin", x, y));
            expect(drag("pA.i1.large", bell, "end", x - 0.1, y - 0.1));
            expect(value(freq) < freqBefore && value(gain) > gainBefore, "lower and up");
            expect(synth->undo(), "one undo step");
            expectWithinAbsoluteError(value(freq), freqBefore, 1.0e-4f);
            expectWithinAbsoluteError(value(gain), gainBefore, 1.0e-4f);
            expect(static_cast<bool>(link->act("picture.wheel", args({ { "key", "pA.i1.large" }, { "handle", bell }, { "steps", 2 } }))["ok"]));
            expect(value(width) > widthBefore, "up narrower");
        }

        beginTest("The Layer lane's pictures: each card's key in its description, its values served for the page to draw");
        {
            const auto lane = topic(*link, "layerLane")["layers"][0]["cards"];
            expect(lane.size() > 0);
            const auto all = topic(*link, "pictures")["cards"];
            for (int i = 0; i < lane.size(); ++i)
            {
                const auto key = lane[i]["picture"].toString();
                if (lane[i]["code"].toString() == "VOICES")
                {
                    expect(key.isEmpty() && ! all.hasProperty("pA.layer.voices"), "Voices has no picture");
                    continue;
                }
                const auto l = all[juce::Identifier(key.isEmpty() ? juce::String("none") : key)]["layer"];
                expect(l.isObject(), key + " served");
                expect(l["values"].size() >= 4 && l["says"].toString().isNotEmpty(), key + ": " + juce::JSON::toString(l));
            }
            const double level = all["pA.layer.output"]["layer"]["values"][0];
            expectWithinAbsoluteError(level, static_cast<double>(value("pA.mix.level")), 1.0e-3, "Output's bar the level's place");

            // its dot dragged: sideways the pan, up the level, one undo step; a double-click both back to their defaults
            const auto output = all["pA.layer.output"];
            expectEquals(output["handles"].size(), 1, "Output's dot a handle");
            if (output["handles"].size() != 1)
                return;
            const auto h = handleOf(output, "dot");
            const float panBefore = value("pA.mix.pan"), levelBefore = value("pA.mix.level");
            expect(drag("pA.layer.output", "dot", "begin", h["x"], h["y"]));
            expect(drag("pA.layer.output", "dot", "end", static_cast<double>(h["x"]) + 0.1, static_cast<double>(h["y"]) - 0.1));
            expect(value("pA.mix.pan") > panBefore, "dragged right: panned right");
            expect(value("pA.mix.level") > levelBefore || levelBefore >= 1.0f, "dragged up: louder");
            expect(synth->undo(), "one undo step");
            expectWithinAbsoluteError(value("pA.mix.pan"), panBefore, 1.0e-4f);
            expectWithinAbsoluteError(value("pA.mix.level"), levelBefore, 1.0e-4f);
            expect(static_cast<bool>(link->act("picture.reset", args({ { "key", "pA.layer.output" }, { "handle", "dot" } }))["ok"]));
        }
    }
};

// 0.39.0: the drawn LFO's large picture and a Sample's flags, through the same actions (a class of its own: the test
// runner's frames)
class LinkLfoSampleEditTests final : public juce::UnitTest
{
public:
    LinkLfoSampleEditTests() : juce::UnitTest("Link: the drawn LFO and the Sample's flags", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        juce::var lastTick;
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&lastTick](const char* event, const juce::var& payload)
        {
            if (juce::String(event) == "link.tick")
                lastTick = payload;
        });
        link->pageReady();
        auto& state = synth->getValueTreeState();
        const auto units = [&state](const juce::String& id) { return coolsynth::ui::cardScreen::unitsOf(*dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(id))); };
        const auto act = [&link](const char* action, std::initializer_list<std::pair<const char*, juce::var>> a) { return static_cast<bool>(link->act(action, args(a))["ok"]); };
        const auto drag = [&act](const juce::String& key, const juce::String& handle, const char* phase, double x, double y, bool free = false)
        {
            return act("picture.drag", { { "key", key }, { "handle", handle }, { "x", x }, { "y", y }, { "phase", phase }, { "free", free } });
        };
        const auto handleOf = [](const juce::var& entry, const juce::String& wanted)
        {
            if (entry["handles"].isArray())
                for (const auto& h : *entry["handles"].getArray())
                    if (h["name"].toString() == wanted)
                        return h;
            return juce::var();
        };
        const juce::String lfo = "pA.mod.lfo1.large";
        const auto id = [](const juce::String& field) { return "pA.lfo1." + field; };
        constexpr int drawnShape = 8;

        beginTest("An LFO's card opens its large picture; a starting shape is one undo step and sets Shape to Drawn");
        link->act("modulator.show", args({ { "layer", "A" }, { "key", "lfo1" } }));
        auto cards = topic(*link, "pictures")["cards"];
        expectEquals(cards["pA.mod.lfo1"]["opens"].toString(), lfo);
        expect(cards[juce::Identifier(lfo)]["words"].toString().isNotEmpty() && cards[juce::Identifier(lfo)]["handles"].size() == 0, "not drawn: its words, no handles");
        expect(cards[juce::Identifier(lfo)]["buttons"].size() == 7, juce::JSON::toString(cards[juce::Identifier(lfo)]["buttons"], true));
        const int shapeBefore = juce::roundToInt(units(id("shape")));
        expect(act("picture.press", { { "key", lfo }, { "button", "triangle" } }));
        expectEquals(juce::roundToInt(units(id("shape"))), drawnShape);
        expectEquals(juce::roundToInt(units(id("points"))), 4);
        expect(synth->undo(), "one undo step");
        expectEquals(juce::roundToInt(units(id("shape"))), shapeBefore, "the shape and its points undone at once");
        expect(act("picture.press", { { "key", lfo }, { "button", "triangle" } }));

        beginTest("A point dragged lands on the grid (Alt frees it); a point added and removed, each one undo step");
        auto large = topic(*link, "pictures")["cards"][juce::Identifier(lfo)];
        expect(! handleOf(large, "p2").isVoid() && ! handleOf(large, "l1").isVoid(), juce::JSON::toString(large["handles"], true).substring(0, 300));
        expect(drag(lfo, "p2", "begin", 0.25, 0.0));
        expect(drag(lfo, "p2", "end", 0.6, 0.0));
        expectWithinAbsoluteError(units(id("point2X")), 0.625f, 1.0e-4f, "on the eighth's line");
        expect(synth->undo());
        expectWithinAbsoluteError(units(id("point2X")), 0.25f, 1.0e-4f);
        expect(drag(lfo, "p2", "begin", 0.25, 0.0, true));
        expect(drag(lfo, "p2", "end", 0.6, 0.0, true));
        expectWithinAbsoluteError(units(id("point2X")), 0.6f, 1.0e-3f, "Alt: off the grid");
        expect(synth->undo());
        expect(act("picture.add", { { "key", lfo }, { "x", 0.5 }, { "y", 0.5 } }));
        expectEquals(juce::roundToInt(units(id("points"))), 5);
        expect(act("picture.reset", { { "key", lfo }, { "handle", "p3" } }));
        expectEquals(juce::roundToInt(units(id("points"))), 4, "the point removed");
        expect(! act("picture.reset", { { "key", lfo }, { "handle", "p1" } }), "the first point stays");
        expect(synth->undo() && juce::roundToInt(units(id("points"))) == 5, "the removal one undo step");

        beginTest("The grid's count is kept with the sound, not as a setting; Steps draws across the cells in one undo step");
        expect(act("picture.press", { { "key", lfo }, { "button", "grid" }, { "value", 16 } }));
        expectEquals(synth->lfoGrid("pA.lfo1"), 16);
        large = topic(*link, "pictures")["cards"][juce::Identifier(lfo)];
        expectEquals(large["rulers"]["x"].size(), 17);
        {
            juce::MemoryBlock saved;
            synth->getStateInformation(saved);
            auto again = std::make_unique<SynthAudioProcessor>();
            again->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
            expectEquals(again->lfoGrid("pA.lfo1"), 16, "saved and loaded with the sound");
        }
        expect(act("picture.press", { { "key", lfo }, { "button", "steps" } }));
        large = topic(*link, "pictures")["cards"][juce::Identifier(lfo)];
        expect(! handleOf(large, "c16").isVoid() && handleOf(large, "p1").isVoid(), "a bar a cell");
        const int pointsBefore = juce::roundToInt(units(id("points")));
        expect(drag(lfo, "c1", "begin", 0.5 / 16.0, 0.1));
        expect(drag(lfo, "c4", "end", 3.5 / 16.0, 0.1));
        expect(units(id("line1Step")) >= 0.5f && units(id("point1Level")) > 0.8f, "the first cell a step, high");
        expect(synth->undo());
        expectEquals(juce::roundToInt(units(id("points"))), pointsBefore, "the stroke one undo step");

        beginTest("A Sample's large picture: its flags once shown, their rules, its peaks served for the span shown");
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.g1.type"));
        expect(type != nullptr);
        (void) synth->getInterfaceModel().changeType("pA.g1.type", type->choices.indexOf("Sample"), "Type");
        const juce::String key = "pA.g1.large";
        cards = topic(*link, "pictures")["cards"];
        expectEquals(cards["pA.g1"]["opens"].toString(), key);
        expect(cards[juce::Identifier(key)]["zoom"].isObject() && cards[juce::Identifier(key)]["handles"].size() == 0, "closed: nothing read");
        link->tickTaken();
        link->tick();
        expect(act("picture.view", { { "key", key }, { "from", 0.0 }, { "to", 1.0 }, { "columns", 400 } }));
        auto pictures = topic(*link, "pictures");
        large = pictures["cards"][juce::Identifier(key)];
        for (const auto* flag : { "start", "end", "loopstart", "loopend", "fade" })
            expect(! handleOf(large, flag).isVoid(), flag);
        expectEquals(pictures["waves"][juce::Identifier(key)]["low"].size(), 400);
        expectEquals(pictures["overviews"][juce::Identifier(key)]["high"].size(), 400);
        expect(drag(key, "start", "begin", 0.0, 0.0));
        expect(drag(key, "start", "end", 0.3, 0.0));
        {
            const float at = units("pA.g1.p2");
            const int frame = juce::roundToInt(at * static_cast<float>(coolsynth::synth::v3::SampleBank::length));
            const float* data = coolsynth::synth::v3::SampleBank::instance().data(0, 0);
            expect(std::abs(at - 0.3f) < 0.01f && ((data[frame - 1] < 0.0f) != (data[frame] < 0.0f) || (data[frame] < 0.0f) != (data[frame + 1] < 0.0f)),
                   "Start on a zero crossing near 0.3: " + juce::String(at, 5));
        }
        expect(synth->undo(), "one undo step");
        expect(drag(key, "end", "begin", 1.0, 0.0));
        expect(drag(key, "end", "end", 0.0, 0.0));
        expect(units("pA.g1.end") > units("pA.g1.p2"), "End stays after Start");
        expect(drag(key, "loopend", "begin", 1.0, 1.0));
        expect(drag(key, "loopend", "end", 0.0, 1.0, true));
        expectWithinAbsoluteError(static_cast<double>(units("pA.g1.p5") - units("pA.g1.p4")), coolsynth::synth::v3::SampleGenerator::shortestLoopFrames / coolsynth::synth::v3::SampleBank::length,
                                  1.0e-5, "the loop at least the engine's shortest");

        beginTest("A Sample's loop band: dragged sideways it moves the loop whole, its length kept, one undo step");
        expect(drag(key, "loopend", "begin", 0.0, 1.0));
        expect(drag(key, "loopend", "end", 0.5, 1.0, true));
        expect(drag(key, "loopstart", "begin", 0.0, 1.0));
        expect(drag(key, "loopstart", "end", 0.2, 1.0, true));
        {
            const float a = units("pA.g1.p4"), b = units("pA.g1.p5");
            const auto band = handleOf(topic(*link, "pictures")["cards"][juce::Identifier(key)], "loop");
            expect(! band.isVoid() && std::abs(static_cast<float>(band["w"]) - (b - a)) < 1.0e-3f, juce::JSON::toString(band));
            const float x = band.isVoid() ? 0.35f : static_cast<float>(band["x"]);
            expect(drag(key, "loop", "begin", x, 1.0));
            expect(drag(key, "loop", "end", x + 0.1f, 1.0, true));
            expectWithinAbsoluteError(units("pA.g1.p4"), a + 0.1f, 1.0e-4f, "the start moved by the way dragged");
            expectWithinAbsoluteError(units("pA.g1.p5") - units("pA.g1.p4"), b - a, 1.0e-4f, "its length kept");
            expect(drag(key, "loop", "begin", x + 0.1f, 1.0));
            expect(drag(key, "loop", "end", 1.0f, 1.0, true));
            expectWithinAbsoluteError(units("pA.g1.p5"), 1.0f, 1.0e-4f, "held inside the recording");
            expect(synth->undo() && synth->undo());
            expectWithinAbsoluteError(units("pA.g1.p4"), a, 1.0e-4f, "each drag one undo step");
        }

        beginTest("The peaks are not sent again for a flag's move; a new span sends the span's alone");
        link->tickTaken();
        link->tick();
        expect(drag(key, "start", "begin", 0.0, 0.0));
        expect(drag(key, "start", "end", 0.1, 0.0));
        link->tickTaken();
        link->tick();
        auto sent = lastTick["topics"]["pictures"];
        expect(sent["cards"].hasProperty(juce::Identifier(key)) && ! sent.hasProperty("waves") && ! sent.hasProperty("overviews"),
               juce::JSON::toString(sent, true).substring(0, 300));
        expect(act("picture.view", { { "key", key }, { "from", 0.25 }, { "to", 0.5 }, { "columns", 400 } }));
        link->tickTaken();
        link->tick();
        sent = lastTick["topics"]["pictures"];
        expect(sent["waves"].hasProperty(juce::Identifier(key)) && ! sent.hasProperty("overviews"), juce::JSON::toString(sent, true).substring(0, 300));
        expect(act("picture.view", { { "key", key }, { "columns", 0 } }));
        expect(! topic(*link, "pictures")["waves"].hasProperty(juce::Identifier(key)), "closed: no peaks");
    }
};

// A web view that does not start (docs/design/screen.md, "A page that does not start"): the view's notice, reached
// without a window through the test hook (ViewSettings::withoutWebView, stepPageStart).
class LinkPageStartTests final : public juce::UnitTest
{
public:
    LinkPageStartTests() : juce::UnitTest("Link: a page that does not start shows the notice, and a late ready takes it away", "Link") {}

    void runTest() override
    {
        namespace web = coolsynth::screen;
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto log = juce::File::createTempFile(".txt");
        web::ViewSettings settings;
        settings.page = "play";
        settings.logFile = log;
        settings.freshLog = false;
        settings.withoutWebView = true;
        auto view = web::makeView(*synth, std::move(settings));
        view->setSize(1280, 900);

        beginTest("No notice before the wait ends");
        expect(! web::stepPageStart(*view, web::StartStep::none));
        expect(web::startNoticeShown(*view).isEmpty());

        beginTest("The wait ends with no ready: the notice, what to do, the log's path; the line in the log, asked for or not");
        expect(web::stepPageStart(*view, web::StartStep::waitEnds));
        const auto words = web::startNoticeShown(*view);
        expect(words.startsWith("CoolSynth's screen did not start. The synth still plays."), words);
        expect(words.contains("close them, then open CoolSynth again"), words);
        expect(words.contains(log.getFullPathName()), words);
        expect(log.loadFileAsString().contains("did not say ready"), log.loadFileAsString());

        beginTest("A late ready takes the notice away");
        expect(! web::stepPageStart(*view, web::StartStep::pageReady));
        expect(web::startNoticeShown(*view).isEmpty());
        expect(log.loadFileAsString().contains("ready after all"));

        beginTest("Each system's words: the WebView2 runtime's address, the WebKitGTK packages, a missing web view");
        const auto windows = web::startNoticeWords(web::WebViewKind::webView2, web::StartFailure::noReady, log);
        expect(windows.contains("https://developer.microsoft.com/microsoft-edge/webview2/consumer/"), windows);
        const auto gtk = web::startNoticeWords(web::WebViewKind::webKitGtk, web::StartFailure::notFound, log);
        expect(gtk.contains("libwebkit2gtk-4.1-0") && gtk.contains("webkit2gtk4.1") && gtk.contains("webkit2gtk-4.1 on Arch"), gtk);
        expect(gtk.startsWith("CoolSynth's screen cannot start: WebKitGTK 4.1"), gtk);
        const auto mac = web::startNoticeWords(web::WebViewKind::wkWebView, web::StartFailure::noReady, log);
        expect(! mac.contains("WebView2") && ! mac.contains("WebKitGTK") && mac.contains(log.getFullPathName()), mac);

        beginTest("WebView2's user data folder: the shared one with no options set, another for other options");
        expect(web::webViewDataFolder({}).getFileName() == "CoolSynth-webtrial");
        const auto other = web::webViewDataFolder("WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--remote-debugging-port=9222");
        expect(other.getFileName().startsWith("CoolSynth-webtrial-") && other != web::webViewDataFolder({}));
        expect(other == web::webViewDataFolder("WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--remote-debugging-port=9222"), "the same options, the same folder");

        view = nullptr;
        synth = nullptr;
        (void) log.deleteFile();
    }
};

class LinkVolumeTravelTests final : public juce::UnitTest
{
public:
    LinkVolumeTravelTests() : juce::UnitTest("Link: Volume's fader over its whole travel, the boost past 0 dB", "Link") {}

    void runTest() override
    {
        namespace ids = coolsynth::parameters::ids;
        using Model = coolsynth::ui::InterfaceModel;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        juce::var lastTick;
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&lastTick](const char* event, const juce::var& payload)
        {
            if (juce::String(event) == "link.tick")
                lastTick = payload;
        });
        link->pageReady();
        auto& model = synth->getInterfaceModel();
        auto* master = synth->getValueTreeState().getParameter(ids::volumeMaster);
        auto* boost = synth->getValueTreeState().getParameter(ids::masterBoost);
        const auto travel = [&link](std::initializer_list<std::pair<const char*, juce::var>> a)
        {
            return static_cast<bool>(link->act("volume.travel", args(a))["ok"]);
        };
        const auto described = [&link](const char* id) { return link->watch(juce::Array<juce::var> { juce::var(id) })[id]; };

        beginTest("The setting serves its fader's travel: the boost past its top, the synth's share, the action that moves both");
        const auto volume = described(ids::volumeMaster);
        expectEquals(volume["over"]["setting"].toString(), juce::String(ids::masterBoost));
        expectWithinAbsoluteError(static_cast<float>(volume["over"]["share"]), Model::masterBoostTravel, 1.0e-6f, "InterfaceModel::masterBoostTravel");
        expectEquals(volume["moves"].toString(), juce::String("volume.travel"));
        expect(described(ids::volumeFx)["over"].isVoid() && described(ids::volumeFx)["moves"].isVoid(), "FX Mix has none");

        beginTest("A drag from below 0 dB to +6 dB moves the Master Volume and the boost, one undo step");
        master->setValueNotifyingHost(0.6f);
        boost->setValueNotifyingHost(0.0f);
        const float masterBefore = master->getValue();
        expect(travel({ { "phase", "begin" } }));
        expect(travel({ { "norm", 0.4 } }));
        expectWithinAbsoluteError(master->getValue(), 0.5f, 1.0e-4f, "below 0 dB the Master Volume's own travel");
        expectEquals(model.masterBoostDb(), 0.0f, "no boost there");
        expect(travel({ { "norm", 0.9 } }));
        expect(travel({ { "phase", "end" } }));
        expectWithinAbsoluteError(master->getValue(), 1.0f, 1.0e-4f, "past 0 dB the Master at its top");
        expectWithinAbsoluteError(model.masterBoostDb(), 6.0f, 0.01f, "half the boost's travel: +6 dB");
        expectEquals(described(ids::volumeMaster)["text"].toString(), juce::String("+6.0 dB"), "the value as it plays");
        expect(described(ids::volumeMaster)["hint"].toString().contains("Volume: +6.0 dB"), described(ids::volumeMaster)["hint"].toString());
        expect(synth->undo(), "one undo step");
        expectWithinAbsoluteError(master->getValue(), masterBefore, 1.0e-4f, "the Master Volume back");
        expectEquals(model.masterBoostDb(), 0.0f, "and the boost, in the same step");

        beginTest("A double-click: 0 dB with no boost, one undo step");
        boost->setValueNotifyingHost(boost->convertTo0to1(9.0f));
        master->setValueNotifyingHost(1.0f);
        expect(travel({ { "phase", "reset" } }));
        expectWithinAbsoluteError(master->getValue(), 1.0f, 1.0e-4f);
        expectEquals(model.masterBoostDb(), 0.0f);
        expectEquals(described(ids::volumeMaster)["text"].toString(), master->getCurrentValueAsText(), "the Master Volume's own text again");
        expect(synth->undo());
        expectWithinAbsoluteError(model.masterBoostDb(), 9.0f, 0.01f, "the boost back");

        beginTest("Typed words over the whole travel: \"+6 dB\" the boost, \"-3 dB\" the Master Volume with no boost");
        expectEquals(link->setText(ids::volumeMaster, "+6 dB")["text"].toString(), juce::String("+6.0 dB"));
        expectWithinAbsoluteError(model.masterBoostDb(), 6.0f, 0.01f);
        expectWithinAbsoluteError(master->getValue(), 1.0f, 1.0e-4f);
        expect(synth->undo(), "one undo step");
        expectWithinAbsoluteError(model.masterBoostDb(), 9.0f, 0.01f, "both back at once");
        const auto minus3 = link->setText(ids::volumeMaster, "-3 dB")["text"].toString();
        expectEquals(model.masterBoostDb(), 0.0f, "no boost below 0 dB");
        expect(minus3.startsWith("-3"), minus3);
        expect(synth->undo());

        beginTest("A boost set elsewhere (a load, the DAW, undo): Volume's text in the same tick as the boost's value");
        boost->setValueNotifyingHost(0.0f);
        master->setValueNotifyingHost(1.0f);
        (void) described(ids::masterBoost);
        (void) described(ids::volumeMaster);
        link->tickTaken();
        link->tick();
        boost->setValueNotifyingHost(boost->convertTo0to1(3.0f));
        link->tickTaken();
        link->tick();
        expectEquals(lastTick["values"][ids::volumeMaster]["text"].toString(), juce::String("+3.0 dB"));
        expect(lastTick["values"][ids::masterBoost].isObject(), "the boost's own value with it");

        beginTest("The Master's travel from InterfaceModel: 0 dB at 1 / (1 + share), +12 dB at the top");
        const auto top = model.masterPlacesAt(1.0f), zero = model.masterPlacesAt(Model::masterResetPlace), low = model.masterPlacesAt(0.4f);
        expectWithinAbsoluteError(top.master, 1.0f, 1.0e-5f);
        expectWithinAbsoluteError(boost->convertFrom0to1(top.boost), Model::masterBoostMaxDb, 0.01f);
        expectWithinAbsoluteError(zero.master, 1.0f, 1.0e-5f);
        expectWithinAbsoluteError(zero.boost, 0.0f, 1.0e-5f);
        expectWithinAbsoluteError(low.master, 0.5f, 1.0e-5f);
        expectWithinAbsoluteError(model.masterPlaceOfText("+12 dB").value_or(-1.0f), 1.0f, 1.0e-5f);
        expect(! model.masterPlaceOfText("loud").has_value(), "no number, no place");
    }
};

// 0.40.0: a Grain card's picture and its large view, and a file dropped from the file manager onto a card (the view
// takes the drop and the page names the card; here the link's part of it, LinkBridge::dropOver and dropFiles)
class LinkGrainAndDropTests final : public juce::UnitTest
{
public:
    LinkGrainAndDropTests() : juce::UnitTest("Link: the Grain's picture and a file dropped on a card", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        juce::Array<juce::var> drops;
        juce::String noticeSaid;
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&drops, &noticeSaid](const char* event, const juce::var& payload)
        {
            if (juce::String(event) == "link.drop")
                drops.add(payload["card"]);
            if (juce::String(event) == "link.notice")
                noticeSaid = payload["words"].toString();
        });
        link->pageReady();
        auto& state = synth->getValueTreeState();
        const auto units = [&state](const juce::String& id) { return coolsynth::ui::cardScreen::unitsOf(*dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(id))); };
        const auto act = [&link](const char* action, std::initializer_list<std::pair<const char*, juce::var>> a) { return static_cast<bool>(link->act(action, args(a))["ok"]); };
        const auto drag = [&act](const juce::String& key, const juce::String& handle, const char* phase, double x)
        {
            return act("picture.drag", { { "key", key }, { "handle", handle }, { "x", x }, { "y", 0.0 }, { "phase", phase } });
        };
        const auto handleOf = [](const juce::var& entry, const juce::String& wanted)
        {
            if (entry["handles"].isArray())
                for (const auto& h : *entry["handles"].getArray())
                    if (h["name"].toString() == wanted)
                        return h;
            return juce::var();
        };
        const auto makeType = [&state, &synth](const juce::String& slot, const juce::String& type)
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slot + ".type"));
            if (choice != nullptr)
                (void) synth->getInterfaceModel().changeType(slot + ".type", choice->choices.indexOf(type), "Type");
        };

        beginTest("Every source type set on a slot gives a card: its description, and its picture where it names one");
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.g2.type"));
            expect(choice != nullptr);
            for (int i = 1; choice != nullptr && i < choice->choices.size(); ++i)
            {
                const auto type = choice->choices[i];
                makeType("pA.g2", type);
                if (choice->getIndex() != i || ! coolsynth::parameters::v3::offersType(*choice, i))
                    continue; // a type the slot does not offer (the removed ones: named since 0.43.0, "Off" before)
                const auto desc = link->act("slot.describe", args({ { "slot", "pA.g2" } }));
                expect(static_cast<bool>(desc["ok"]) && desc["settings"].size() > 0, type + ": " + juce::JSON::toString(desc, true).substring(0, 200));
                if (! desc["picture"].isVoid())
                {
                    const auto entry = topic(*link, "pictures")["cards"]["pA.g2"];
                    expect(entry.isObject() && entry["lines"].isArray(), type + ": no picture served");
                }
            }
        }

        beginTest("A Grain card's picture: the recording it plays with its marks, opening a large view that zooms");
        makeType("pA.g2", "Grain");
        const juce::String key = "pA.g2.large", position = "pA.g2.p2", size = "pA.g2.p4";
        auto cards = topic(*link, "pictures")["cards"];
        expectEquals(cards["pA.g2"]["opens"].toString(), key);
        expect(cards["pA.g2"]["lines"].size() > 0, "the card's line");
        expect(cards[juce::Identifier(key)]["zoom"].isObject() && cards[juce::Identifier(key)]["handles"].size() == 0, "closed: nothing read");
        expect(cards[juce::Identifier(key)]["buttons"].isVoid(), "no Snap to zero on a Grain");

        beginTest("Shown, its flags: Position, and the grain's end, which is Size");
        expect(act("picture.view", { { "key", key }, { "from", 0.0 }, { "to", 1.0 }, { "columns", 400 } }));
        auto large = topic(*link, "pictures")["cards"][juce::Identifier(key)];
        const auto flag = handleOf(large, "position"), end = handleOf(large, "size");
        expect(! flag.isVoid() && ! end.isVoid(), juce::JSON::toString(large["handles"], true).substring(0, 400));
        expectWithinAbsoluteError(static_cast<double>(flag["x"]), static_cast<double>(units(position)), 1.0e-3);
        expect(static_cast<double>(end["x"]) > static_cast<double>(flag["x"]), "the grain's end after its start");
        expectEquals(topic(*link, "pictures")["waves"][juce::Identifier(key)]["low"].size(), 400);

        beginTest("Position dragged: one undo step; Size from the grain's end; a double-click puts Size back");
        const float positionBefore = units(position), sizeBefore = units(size);
        expect(drag(key, "position", "begin", flag["x"]));
        expect(drag(key, "position", "end", 0.5));
        expectWithinAbsoluteError(units(position), 0.5f, 1.0e-3f);
        expect(synth->undo(), "one undo step");
        expectWithinAbsoluteError(units(position), positionBefore, 1.0e-4f);
        large = topic(*link, "pictures")["cards"][juce::Identifier(key)];
        expect(drag(key, "size", "begin", handleOf(large, "size")["x"]));
        expect(drag(key, "size", "end", static_cast<double>(positionBefore) + 0.05));
        expect(units(size) > sizeBefore + 50.0f, "a longer grain: " + juce::String(units(size)));
        expect(act("picture.reset", { { "key", key }, { "handle", "size" } }));
        expectWithinAbsoluteError(units(size), sizeBefore, 0.5f, "Size's default");
        expect(act("picture.view", { { "key", key }, { "columns", 0 } }));

        beginTest("A file over a Sample or Grain card: that card lit and the hint line's words; elsewhere none lit");
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth link drop test");
        (void) root.deleteRecursively();
        const auto mine = root.getChildFile("My Samples"), outside = root.getChildFile("Outside");
        (void) outside.createDirectory();
        coolsynth::synth::v3::UserLibrary::instance().setFolder(mine);
        const auto wav = outside.getChildFile("Take.wav");
        {
            juce::WavAudioFormat format;
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(wav);
            auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(48000.0).withNumChannels(1).withBitsPerSample(24));
            juce::AudioBuffer<float> buffer(1, 48000);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample(0, i, 0.3f * std::sin(2.0f * juce::MathConstants<float>::pi * 220.0f * static_cast<float>(i) / 48000.0f));
            expect(writer != nullptr && writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples()));
        }
        const juce::StringArray files { wav.getFullPathName() };
        auto said = link->dropOver("pA.g2", files);
        expect(said.startsWith("Drop to load Take.wav into"), said);
        expect(drops.size() == 1 && drops[0].toString() == "pA.g2", "lit");
        said = link->dropOver("pA.i1", files);
        expectEquals(said, juce::String("A Sample or Grain card takes a file"));
        expect(drops.size() == 2 && drops[1].toString().isEmpty(), "none lit");
        (void) link->dropOver("pA.g2", files);
        (void) link->dropOver({}, {});
        expect(drops.getLast().toString().isEmpty(), "the drag gone: none lit");

        beginTest("Dropped: copied into your files, set on the card, one undo step");
        const auto before = synth->getUserFile(0, 2);
        juce::String done;
        link->dropFiles("pA.g2", files, true, [&done](const juce::String& w) { done = w; });
        expectEquals(done, juce::String("Loaded Take.wav into A G2"));
        expectEquals(noticeSaid, done, "on the hint line");
        expectEquals(synth->getUserFile(0, 2), juce::String("Take.wav"));
        expect(mine.getChildFile("Take.wav").existsAsFile(), "copied into your files");
        expect(synth->undo(), "one undo step");
        expectEquals(synth->getUserFile(0, 2), before, "undo puts the card back");

        beginTest("A wrong file is refused with its words; a card that takes no file too");
        const auto text = outside.getChildFile("Notes.txt");
        expect(text.replaceWithText("not a sound"));
        done.clear();
        link->dropFiles("pA.g2", { text.getFullPathName() }, true, [&done](const juce::String& w) { done = w; });
        expectEquals(done, juce::String("Not a sound file CoolSynth reads: WAV, AIFF or FLAC"));
        expectEquals(synth->getUserFile(0, 2), before, "nothing set");
        link->dropFiles("pA.g3", files, true, [&done](const juce::String& w) { done = w; });
        expectEquals(done, juce::String("A Sample or Grain card takes a file"));

        link = nullptr;
        synth = nullptr;
        coolsynth::synth::v3::UserLibrary::instance().setFolder(juce::File());
        (void) root.deleteRecursively();
    }
};

// 0.40.0: a Sample's selection on its large picture, v0.35.1's SampleScreen: a drag across the wave selects a piece,
// its three buttons set Start and End or the loop to its ends (Snap to zero), or zoom the view to it; one undo step each
class LinkSampleSelectionTests final : public juce::UnitTest
{
public:
    LinkSampleSelectionTests() : juce::UnitTest("Link: a Sample's selection and its three buttons", "Link") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [](const char*, const juce::var&) {});
        link->pageReady();
        auto& state = synth->getValueTreeState();
        const auto units = [&state](const juce::String& id) { return coolsynth::ui::cardScreen::unitsOf(*dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(id))); };
        const auto act = [&link](const char* action, std::initializer_list<std::pair<const char*, juce::var>> a) { return static_cast<bool>(link->act(action, args(a))["ok"]); };
        const juce::String key = "pA.g1.large";
        const auto large = [&link, &key] { return topic(*link, "pictures")["cards"][juce::Identifier(key)]; };
        const auto select = [&act, &key](const char* phase, double x, double y = 0.5) { return act("picture.select", { { "key", key }, { "phase", phase }, { "x", x }, { "y", y } }); };
        const auto across = [&select](double x0, double x1) { return select("begin", x0) && select("move", x1) && select("end", x1); };
        const auto press = [&act, &key](const char* button) { return act("picture.press", { { "key", key }, { "button", button } }); };
        const auto button = [](const juce::var& entry, const juce::String& wanted)
        {
            if (entry["buttons"].isArray())
                for (const auto& b : *entry["buttons"].getArray())
                    if (b["name"].toString() == wanted)
                        return b;
            return juce::var();
        };
        const auto onCrossing = [](double place)
        {
            const int frame = juce::roundToInt(place * sv3::SampleBank::length);
            const float* data = sv3::SampleBank::instance().data(0, 0);
            return (data[frame - 1] < 0.0f) != (data[frame] < 0.0f) || (data[frame] < 0.0f) != (data[frame + 1] < 0.0f) || data[frame] == 0.0f;
        };
        constexpr int columns = 400;

        beginTest("Without a selection the three buttons are dim, with the old words, and press nothing");
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.g1.type"));
        expect(type != nullptr);
        (void) synth->getInterfaceModel().changeType("pA.g1.type", type->choices.indexOf("Sample"), "Type");
        expect(act("picture.view", { { "key", key }, { "from", 0.0 }, { "to", 1.0 }, { "columns", columns } }));
        auto entry = large();
        expect(static_cast<bool>(entry["selects"]), "a drag off the handles selects");
        expect(entry["selection"].isVoid(), "none yet");
        for (const auto& [which, words] : { std::pair { "setStartEnd", "Set start and end" }, std::pair { "setLoop", "Set loop" }, std::pair { "zoomToSelection", "Zoom to selection" } })
        {
            const auto b = button(entry, which);
            expectEquals(b["words"].toString(), juce::String(words));
            expect(static_cast<bool>(b["dim"]), juce::String(which) + " dim");
            expect(! press(which), juce::String(which) + " refused without a selection");
        }

        beginTest("A drag across the wave selects, served across the span with its words; the buttons light");
        const float startBefore = units("pA.g1.p2"), endBefore = units("pA.g1.end");
        expect(across(0.2, 0.5));
        entry = large();
        expectWithinAbsoluteError(static_cast<double>(entry["selection"]["from"]), 0.2, 2.0e-3);
        expectWithinAbsoluteError(static_cast<double>(entry["selection"]["to"]), 0.5, 2.0e-3);
        expect(entry["selection"]["words"].toString().startsWith("Selection "), entry["selection"]["words"].toString());
        expect(! static_cast<bool>(button(entry, "setStartEnd")["dim"]) && ! static_cast<bool>(button(entry, "zoomToSelection")["dim"]), "lit");
        expectWithinAbsoluteError(units("pA.g1.p2"), startBefore, 1.0e-6f, "a selection changes no setting");
        expect(across(0.5, 0.2), "dragged leftwards");
        expectWithinAbsoluteError(static_cast<double>(large()["selection"]["from"]), 0.2, 2.0e-3, "its ends in order");

        beginTest("Set start and end: Start and End on zero crossings at the selection's ends, one undo step");
        expect(press("setStartEnd"));
        expect(std::abs(units("pA.g1.p2") - 0.2f) < 0.01f && onCrossing(units("pA.g1.p2")), "Start " + juce::String(units("pA.g1.p2"), 5));
        expect(std::abs(units("pA.g1.end") - 0.5f) < 0.01f && onCrossing(units("pA.g1.end")), "End " + juce::String(units("pA.g1.end"), 5));
        expect(synth->undo(), "one undo step");
        expectWithinAbsoluteError(units("pA.g1.p2"), startBefore, 1.0e-4f, "Start and End undone at once");
        expectWithinAbsoluteError(units("pA.g1.end"), endBefore, 1.0e-4f);

        beginTest("Snap to zero off: the selection's ends as they are");
        expect(press("snap"));
        expect(press("setStartEnd"));
        expectWithinAbsoluteError(units("pA.g1.p2"), 0.2f, 2.0e-3f);
        expectWithinAbsoluteError(units("pA.g1.end"), 0.5f, 2.0e-3f);
        expect(synth->undo());
        expect(press("snap"));

        beginTest("Set loop: Loop Start and Loop End to the selection's ends, Loop turns on, one undo step");
        expect(act("picture.drag", { { "key", key }, { "handle", "start" }, { "x", 0.0 }, { "y", 0.0 }, { "phase", "begin" } }));
        expect(act("picture.drag", { { "key", key }, { "handle", "start" }, { "x", 0.0 }, { "y", 0.0 }, { "phase", "end" } }));
        expect(large()["selection"].isVoid(), "a flag taken lets the selection go");
        auto* loop = state.getParameter("pA.g1.p3");
        loop->setValueNotifyingHost(0.0f);
        const float loopStartBefore = units("pA.g1.p4"), loopEndBefore = units("pA.g1.p5");
        expect(across(0.3, 0.6));
        expect(press("setLoop"));
        expect(units("pA.g1.p3") >= 0.5f, "Loop on");
        expect(std::abs(units("pA.g1.p4") - 0.3f) < 0.01f && onCrossing(units("pA.g1.p4")), "Loop Start " + juce::String(units("pA.g1.p4"), 5));
        expect(std::abs(units("pA.g1.p5") - 0.6f) < 0.01f && onCrossing(units("pA.g1.p5")), "Loop End " + juce::String(units("pA.g1.p5"), 5));
        expect(synth->undo(), "one undo step");
        expect(units("pA.g1.p3") < 0.5f, "Loop off again");
        expectWithinAbsoluteError(units("pA.g1.p4"), loopStartBefore, 1.0e-4f, "the loop undone at once");
        expectWithinAbsoluteError(units("pA.g1.p5"), loopEndBefore, 1.0e-4f);

        beginTest("Zoom to selection: the view only, asked of the page; the selection keeps its place in the recording");
        const float startNow = units("pA.g1.p2");
        expect(press("zoomToSelection"));
        entry = large();
        expect(entry["zoom"]["ask"].size() == 3, juce::JSON::toString(entry["zoom"], true));
        expectWithinAbsoluteError(static_cast<double>(entry["zoom"]["ask"][0]), 0.3, 2.0e-3);
        expectWithinAbsoluteError(static_cast<double>(entry["zoom"]["ask"][1]), 0.6, 2.0e-3);
        expectWithinAbsoluteError(static_cast<double>(entry["selection"]["from"]), 0.0, 2.0e-3, "across the whole picture now");
        expectWithinAbsoluteError(static_cast<double>(entry["selection"]["to"]), 1.0, 2.0e-3);
        expectWithinAbsoluteError(units("pA.g1.p2"), startNow, 1.0e-6f, "no setting moved");
        const int firstAsk = static_cast<int>(entry["zoom"]["ask"][2]);
        expect(act("picture.view", { { "key", key }, { "from", 0.15 }, { "to", 0.75 }, { "columns", columns } }));
        entry = large();
        expectWithinAbsoluteError(static_cast<double>(entry["selection"]["from"]), 0.25, 2.0e-3, "the page's own zoom out: the same place");
        expectWithinAbsoluteError(static_cast<double>(entry["selection"]["to"]), 0.75, 2.0e-3);
        expect(press("zoomToSelection"));
        expect(static_cast<int>(large()["zoom"]["ask"][2]) > firstAsk, "a new ask each time");

        beginTest("What lets it go: a click, a press off the wave, the overview's clear, the view closed");
        expect(across(0.4, 0.4 + 1.0 / columns), "a pixel's drag");
        expect(large()["selection"].isVoid(), "too narrow: none");
        expect(across(0.2, 0.6));
        expect(select("begin", 0.5, 1.2) && large()["selection"].isVoid(), "a press under the box");
        expect(across(0.2, 0.6));
        expect(act("picture.select", { { "key", key }, { "phase", "clear" } }) && large()["selection"].isVoid(), "clear");
        expect(across(0.2, 0.6));
        expect(act("picture.view", { { "key", key }, { "columns", 0 } }));
        expect(act("picture.view", { { "key", key }, { "from", 0.0 }, { "to", 1.0 }, { "columns", columns } }));
        entry = large();
        expect(entry["selection"].isVoid() && entry["zoom"]["ask"].isVoid(), "closed: gone");
        expect(! act("picture.select", { { "key", "pA.amp.large" }, { "phase", "begin" }, { "x", 0.5 }, { "y", 0.5 } }), "no selection on an envelope");
        expect(act("picture.view", { { "key", key }, { "columns", 0 } }));
    }
};

class LinkStructureTests final : public juce::UnitTest
{
public:
    LinkStructureTests() : juce::UnitTest("Link: the structure event", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        juce::Array<juce::var> events;
        auto link = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&events](const char* event, const juce::var& payload)
        {
            if (juce::String(event) == "link.structure")
                events.add(payload);
        });
        link->pageReady();
        (void) link->watch(juce::Array<juce::var> { "pA.g1.p1", "pA.g1.p2", "pA.env1.attack", "pA.p1.p1" });
        const auto slowTick = [&link]
        {
            juce::Thread::sleep(260); // past the slow tick's quarter second
            link->tickTaken();
            link->tick();
        };

        beginTest("A type change: its slot named, the changed descriptions alone sent, the rest not");
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g1.type"));
        expect(type != nullptr);
        (void) synth->getInterfaceModel().changeType("pA.g1.type", type->choices.indexOf("Sample"), "Type");
        slowTick();
        expectEquals(events.size(), 1);
        const auto e = events.getLast();
        expectEquals(juce::JSON::toString(e["slots"], true), juce::String("[\"pA.g1\"]"));
        expect(e["described"].hasProperty("pA.g1.p1"), juce::JSON::toString(e["described"], true).substring(0, 300));
        expect(! e["described"].hasProperty("pA.env1.attack") && ! e["described"].hasProperty("pA.p1.p1"), "the envelope's and the filter's stand");

        beginTest("Nothing changed: no event");
        slowTick();
        expectEquals(events.size(), 1);
    }
};

class LinkLiveTopicsTests final : public juce::UnitTest
{
public:
    LinkLiveTopicsTests() : juce::UnitTest("Link: the live topics in silence and a view shown again", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        constexpr int block = 800;
        synth->prepareToPlay(48000.0, block);
        synth->getLiveState().windowShown();
        juce::Array<juce::var> sent; // the scope topic as each tick sent it
        auto bridge = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&](const char* n, const juce::var& v)
        {
            if (juce::String(n) == "link.tick" && v["topics"].hasProperty("scope"))
                sent.add(v["topics"]["scope"]);
        });
        bridge->pageReady();
        bridge->subscribe(juce::var(juce::Array<juce::var> { "scope", "meters" }));
        juce::AudioBuffer<float> audio(2, block);
        juce::MidiBuffer midi;
        const auto ticks = [&](int n)
        {
            for (int i = 0; i < n; ++i)
            {
                audio.clear();
                synth->processBlock(audio, midi);
                midi.clear();
                bridge->tick();
                bridge->tickTaken();
            }
        };
        beginTest("a note's records go as patches, silence as one record and then nothing");
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        ticks(30);
        expect(sent.size() > 10, "a held note's records go");
        expect(static_cast<bool>(sent.getLast()["patch"]), "as patches");
        expect(! sent.getLast().hasProperty("stages"), "the stages only when they change");
        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
        ticks(900); // the release and the effects' tails ring out under what is drawn
        sent.clear();
        ticks(120);
        expect(sent.size() <= 1, "in silence nothing after one silent record: " + juce::String(sent.size()));

        beginTest("shown again, the topics go whole");
        sent.clear();
        bridge->resume();
        ticks(1);
        expectEquals(sent.size(), 1);
        expect(! sent[0].hasProperty("patch") && sent[0].hasProperty("stages") && sent[0].hasProperty("trace"), "whole");

        beginTest("The live dots: a watched knob an LFO moves has its value in use while a note sounds, none in silence");
        {
            auto lfoSynth = std::make_unique<SynthAudioProcessor>();
            lfoSynth->setCurrentProgram(presetNamed("Supersaw"));
            lfoSynth->prepareToPlay(48000.0, block);
            lfoSynth->getLiveState().windowShown();
            int liveSent = 0; // the ticks that carried the topic live
            auto link = std::make_unique<coolsynth::screen::LinkBridge>(*lfoSynth, [&](const char* n, const juce::var& v)
            {
                if (juce::String(n) == "link.tick" && v["topics"].hasProperty("live"))
                    ++liveSent;
            });
            link->pageReady();
            namespace src = coolsynth::ui::sources;
            const juce::String id = "pA.mix.pan";
            const auto made = link->act("route.add", args({ { "source", src::find("lfo1")->id }, { "id", id } }));
            expect(static_cast<bool>(made["ok"]), juce::JSON::toString(made));
            const auto routes = topic(*link, "routes")["routes"];
            for (int i = 0; i < routes.size(); ++i)
                if (routes[i]["targetId"].toString() == id && routes[i]["amount"].toString().isNotEmpty())
                    if (auto* amount = lfoSynth->getValueTreeState().getParameter(routes[i]["amount"].toString()))
                        amount->setValueNotifyingHost(1.0f); // the whole swing
            (void) link->watch(juce::Array<juce::var> { juce::var(id) });
            link->subscribe(juce::var(juce::Array<juce::var> { "live" }));
            const auto run = [&](int n, bool& seen, double& furthest)
            {
                for (int i = 0; i < n; ++i)
                {
                    audio.clear();
                    lfoSynth->processBlock(audio, midi);
                    midi.clear();
                    link->tick();
                    link->tickTaken();
                    const auto dots = topic(*link, "live")["dots"];
                    if (dots.hasProperty(id))
                    {
                        seen = true;
                        const double shown = dots[juce::Identifier(id)], set = lfoSynth->getValueTreeState().getParameter(id)->getValue();
                        furthest = std::max(furthest, std::abs(shown - set));
                    }
                }
            };
            bool seen = false;
            double furthest = 0.0;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
            run(60, seen, furthest);
            expect(seen && furthest > 0.01, "the pan's dot moved off the pan set: " + juce::String(furthest, 3));
            midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
            run(900, seen, furthest);
            expect(! topic(*link, "live")["dots"].hasProperty(id), "no dot in silence");
            liveSent = 0;
            seen = false;
            run(120, seen, furthest);
            expectEquals(liveSent, 0, "nothing sent in silence");
            lfoSynth->getLiveState().windowHidden();
            lfoSynth->releaseResources();
        }
    }
};

class LinkChainQuietTests final : public juce::UnitTest
{
public:
    LinkChainQuietTests() : juce::UnitTest("Link: a chain chip quiet while its part is silent", "Link") {}

    void runTest() override
    {
        // v0.35.1's silent chip (PlayStrip::followBars, LevelBar): a stage under -60 dB for half a second while its
        // notes play; nothing quiet with no note
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        constexpr int block = 800;
        synth->prepareToPlay(48000.0, block);
        synth->getLiveState().windowShown();
        auto bridge = bridgeOf(*synth);
        bridge->pageReady();
        bridge->act("slot.setType", args({ { "slot", "pA.g1" }, { "type", "VA" } }));
        bridge->act("slot.setType", args({ { "slot", "pA.g2" }, { "type", "VA" } }));
        if (auto* level = synth->getValueTreeState().getParameter("pA.g2.level"))
            level->setValueNotifyingHost(0.0f); // VA 2 silent: its stage reads nothing
        juce::AudioBuffer<float> audio(2, block);
        juce::MidiBuffer midi;
        const auto ticks = [&](int n)
        {
            for (int i = 0; i < n; ++i)
            {
                audio.clear();
                synth->processBlock(audio, midi);
                midi.clear();
                bridge->tick();
                bridge->tickTaken();
            }
        };
        const auto quiet = [&](const juce::String& card)
        {
            const auto chips = topic(*bridge, "chain")["layers"][0]["chips"];
            for (int i = 0; i < chips.size(); ++i)
                if (chips[i]["card"].toString() == card)
                    return chips[i].hasProperty("quiet") && static_cast<bool>(chips[i]["quiet"]);
            expect(false, card + ": no such chip in " + juce::JSON::toString(chips, true));
            return false;
        };

        beginTest("no note: nothing quiet");
        ticks(4);
        expect(! quiet("A.G1") && ! quiet("A.G2"), "no note");

        beginTest("a held note: the silent VA quiet after half a second, the sounding one not");
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        ticks(6);
        expect(! quiet("A.G2"), "quiet only after half a second");
        juce::Thread::sleep(600);
        ticks(1);
        expect(quiet("A.G2"), "VA 2 quiet while the note plays");
        expect(! quiet("A.G1") && ! quiet("A.AMP"), "VA 1 and the Amp sound");

        beginTest("the note rung out: nothing quiet");
        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
        ticks(900);
        expect(! quiet("A.G2"), "no note");
        synth->getLiveState().windowHidden();
        synth->releaseResources();
    }
};

/** 0.43.0: a sound naming a file of the player's that is not there (K15), and Clear layer one undo step on the page. */
class LinkMissingFileTests final : public juce::UnitTest
{
public:
    LinkMissingFileTests() : juce::UnitTest("Link: a missing file says so; Clear layer undone (0.43.0)", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        namespace st = coolsynth::ui::sampleTab;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Reese"));
        auto link = bridgeOf(*synth);
        link->pageReady();
        auto& model = synth->getInterfaceModel();
        const auto act = [&link](const char* action, std::initializer_list<std::pair<const char*, juce::var>> a) { return static_cast<bool>(link->act(action, args(a))["ok"]); };

        beginTest("A Sample naming a file that is not there: its name with \"missing\", dim with the path, no picture, the browser says so");
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g1.type"));
        expect(type != nullptr);
        (void) model.changeType("pA.g1.type", type->choices.indexOf("Sample"), "Type");
        // the test program's own My Samples (MidiLearnTests.cpp), never the player's: a file of a folder nobody made
        const juce::String name = "missing-0430/kick-gone.wav";
        const auto onDisk = coolsynth::synth::v3::UserLibrary::instance().fileFor(name);
        (void) onDisk.getParentDirectory().deleteRecursively();
        expect(! onDisk.getFullPathName().contains("Documents"), "not the player's folder: " + onDisk.getFullPathName());
        synth->setUserFile(0, 1, name);
        expectEquals(synth->missingUserFile(0, 1), onDisk.getFullPathName());
        expectEquals(model.ownFileText("pA.g1.p1"), juce::String(juce::CharPointer_UTF8("kick-gone \xc2\xb7 missing")));
        const auto idle = model.idleOf("pA.g1.p1");
        expect(idle.idle() && idle.reason == "missing file: " + onDisk.getFullPathName(), idle.reason);
        const auto entry = topic(*link, "pictures")["cards"]["pA.g1"];
        expect(entry.isObject() && entry["lines"].size() == 0, "no picture: " + juce::JSON::toString(entry, true).substring(0, 200));
        const coolsynth::samples::SlotRef slot { 0, 1 };
        expect(st::forTitle(*synth, slot).endsWith("kick-gone missing"), st::forTitle(*synth, slot));
        expect(st::clickWords(*synth, slot).startsWith("Missing file: " + onDisk.getFullPathName()), st::clickWords(*synth, slot));

        beginTest("The file put back: its name alone, nothing idle, the browser's words as before");
        expect(onDisk.create().wasOk());
        expectEquals(model.ownFileText("pA.g1.p1"), juce::String("kick-gone"));
        expect(model.idleOf("pA.g1.p1").reason.isEmpty(), model.idleOf("pA.g1.p1").reason);
        expect(! st::forTitle(*synth, slot).contains("missing") && ! st::clickWords(*synth, slot).contains("Missing"));
        synth->setUserFile(0, 1, {});
        (void) onDisk.getParentDirectory().deleteRecursively();
        expect(model.ownFileText("pA.g1.p1").isEmpty(), "an instrument: no file's words");

        beginTest("Clear layer from the page's foot, B and then A: one step each, Undo brings the layer back");
        synth->setCurrentProgram(presetNamed("Reese"));
        model.loadSoundInto(presetNamed("Glass Bell"), 1);
        const auto both = synth->getPatchName();
        expect(! model.layerEmpty(1), both);
        expect(act("layer.clear", { { "layer", "B" } }), "Clear layer B");
        expect(model.layerEmpty(1), "B empty");
        expect(act("undo", {}) && ! model.layerEmpty(1), "Undo: B back");
        expectEquals(synth->getPatchName(), both);
        expect(act("layer.clear", { { "layer", "A" } }) && model.layerEmpty(0), "Clear layer A");
        expect(act("undo", {}) && ! model.layerEmpty(0) && ! model.layerEmpty(1), "Undo: A back beside B");
        expectEquals(synth->getPatchName(), both);
    }
};

/** A choice knob dragged on the page while notes play (the owner's Voice LFO 1 Shape, 0.43.0), as the page drags it:
    one gesture, a place a frame at a stop of its own (link.js: each of the offered entries an equal share of the
    travel), up over every shape and down again, the values coming back between the moves. */
class LinkChoiceDragTests final : public juce::UnitTest
{
public:
    LinkChoiceDragTests() : juce::UnitTest("Link: a choice dragged while notes play", "Link") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Basic Sine"));
        constexpr int block = 800;
        synth->prepareToPlay(48000.0, block);
        synth->getLiveState().windowShown();
        namespace pv = coolsynth::parameters::v3;
        const auto id = pv::lfoParameterId(pv::Part::a, "lfo1", "shape");
        juce::String sent; // the shape's text in the newest link.tick, empty where it sent none
        bool pictureWent = false;
        auto bridge = std::make_unique<coolsynth::screen::LinkBridge>(*synth, [&](const char* event, const juce::var& payload)
        {
            if (juce::String(event) != "link.tick")
                return;
            if (payload["values"].hasProperty(id))
                sent = payload["values"][juce::Identifier(id)]["text"].toString();
            if (auto* layers = payload["topics"]["modulators"]["layers"].getArray(); layers != nullptr && ! layers->isEmpty())
                if (auto* list = layers->getReference(0)["list"].getArray())
                    for (const auto& m : *list)
                        if (m["key"].toString() == "lfo1" && m["picture"].isVoid())
                            pictureWent = true;
        });
        bridge->pageReady();
        const auto d = bridge->watch(juce::var(juce::Array<juce::var> { id }))[juce::Identifier(id)];
        (void) bridge->subscribe(juce::var(juce::Array<juce::var> { "modulators", "pictures", "live" }));
        beginTest("the shapes offered");
        juce::StringArray choices;
        for (const auto& c : *d["choices"].getArray())
            choices.add(c.toString());
        expectEquals(choices.size(), 9, "the offered shapes, no spare among them");
        juce::AudioBuffer<float> audio(2, block);
        juce::MidiBuffer midi;
        const auto frame = [&]
        {
            audio.clear();
            synth->processBlock(audio, midi);
            midi.clear();
            bridge->tick();
            bridge->tickTaken();
        };
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        for (int i = 0; i < 20; ++i)
            frame();

        beginTest("up over every shape and down again: each stop's value comes back as its own, none a spare");
        const int n = choices.size(), places = 60;
        juce::StringArray shown;
        bridge->begin(id);
        for (int step = 0; step <= 2 * places; ++step)
        {
            // the page's place (the press's own, up then down) and the stop it stands for (link.js stopOf)
            const float place = static_cast<float>(step <= places ? step : 2 * places - step) / static_cast<float>(places);
            const int stop = juce::jmin(n - 1, static_cast<int>(place * static_cast<float>(n)));
            sent.clear();
            bridge->set(id, static_cast<float>(stop) / static_cast<float>(n - 1));
            frame();
            juce::Thread::sleep(16); // a frame's time: the slow topics (modulators) come every 250 ms
            if (sent.isNotEmpty())
            {
                expectEquals(sent, choices[stop], "the value sent back is the stop the page holds");
                if (shown.isEmpty() || shown[shown.size() - 1] != sent)
                    shown.add(sent);
            }
        }
        bridge->end(id);
        // from Sine, which it holds already (nothing need come for it at the start), to Drawn and back
        juce::StringArray want;
        for (int k = 1; k < n; ++k)
            want.add(choices[k]);
        for (int k = n - 2; k >= 0; --k)
            want.add(choices[k]);
        if (shown.size() > 0 && shown[0] == choices[0])
            shown.remove(0);
        expectEquals(shown.joinIntoString(" > "), want.joinIntoString(" > "));
        expect(pictureWent, "the card's picture goes at S&H and Smooth Random while the drag holds the knob: the page keeps the card until it is let go (link.js held)");

        beginTest("the drag one undo step; the top of the travel the last shape, never a spare");
        expect(static_cast<bool>(bridge->act("undo", args({}))["ok"]), "Undo");
        for (int i = 0; i < 4; ++i)
            frame();
        expectEquals(synth->getValueTreeState().getParameter(id)->getCurrentValueAsText(), choices[0]);
        bridge->set(id, 1.0f);
        frame();
        expectEquals(synth->getValueTreeState().getParameter(id)->getCurrentValueAsText(), choices[n - 1]);
        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
        frame();
        synth->getLiveState().windowHidden();
        synth->releaseResources();
    }
};

static LinkChoiceDragTests linkChoiceDragTests;
static LinkMissingFileTests linkMissingFileTests;
static LinkChainQuietTests linkChainQuietTests;
static LinkStructureTests linkStructureTests;
static LinkLiveTopicsTests linkLiveTopicsTests;
static LinkSampleSelectionTests linkSampleSelectionTests;
static LinkGrainAndDropTests linkGrainAndDropTests;
static LinkVolumeTravelTests linkVolumeTravelTests;
static LinkPageStartTests linkPageStartTests;
static LinkLfoSampleEditTests linkLfoSampleEditTests;
static LinkPictureEditTests linkPictureEditTests;
static LinkArpStepsTests linkArpStepsTests;
static LinkArpLoopsTests linkArpLoopsTests;
static LinkPinnedTests linkPinnedTests;
static LinkViewTests linkViewTests;
static LinkNoPanelTests linkNoPanelTests;
static LinkChordLearnTests linkChordLearnTests;
static LinkScopeTests linkScopeTests;
static LinkModsTests linkModsTests;
static LinkUnfedSourcesTests linkUnfedSourcesTests;
static LinkSlotMenuTests linkSlotMenuTests;
static LinkPagesTests linkPagesTests;
static LinkPrefsTests linkPrefsTests;
static LinkOutputAndChannelTests linkOutputAndChannelTests;
static LinkComputerKeysTests linkComputerKeysTests;
static LinkSamplesTabTests linkSamplesTabTests;
static LinkControllerTests linkControllerTests;
