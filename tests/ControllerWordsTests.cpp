// 0.9.8's controller words (WP26 pick 4 A and its repairs): a controller's knob on an empty place or an idle setting
// says so on the MiniLab's pop-up and, for 2 s, on the hint line, for any controller; a learned control on a setting
// the type does not use; the endless knob's pop-up from the first count; a free macro "Free" on the MiniLab; a profile
// with no browse press loads what a Sample knob shows; read_screen's CONTROLLER line; and two controllers fed at once
// in a plugin that drives the MiniLab, the other's CC 14 passing (C18). Group "CoolSynth"; the processors on the heap.

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/ControllerInput.h"
#include "interface/InterfaceModel.h"
#include "interface/MiniLab3Driver.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"

namespace
{
    namespace cm = coolsynth::midi;
    namespace ml = coolsynth::midi::minilab3;
    namespace ids = coolsynth::parameters::ids;

    cm::ControlId cc(int number, int channel = 1) { return { cm::ControlId::Kind::cc, channel, number }; }

    /** The model's slot of `section` (0 sources, 1 filters, 3 effects) at `place` on layer A set to `type`. */
    void setTypeOf(SynthAudioProcessor& synth, int section, int place, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, 0);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(place)].typeId)))
            model.setSlotType(0, section, place, choice->choices.indexOf(type));
    }
}

class ControllerWordsTests final : public juce::UnitTest
{
public:
    ControllerWordsTests() : juce::UnitTest("Controller (0.9.8): a knob that moves nothing says so (WP26 pick 4 A)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        setup.useForTesting({});
        beginTest("The MiniLab's knob 3 on a Phaser card: \"Knob 3\" over \"Nothing here\", the hint line's words for 2 s (C1)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        model.setHardwareConnected(true);
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(model, *synth, coolsynth::ui::MiniLab3Driver::ForTesting {});
        const auto knob = [&driver](int k, std::initializer_list<int> values)
        {
            for (const int v : values)
                driver->feedForTesting(juce::MidiMessage::controllerEvent(1, ml::knobControllers[static_cast<std::size_t>(k - 1)], v));
        };
        synth->getViewState().lidOpen = true;
        setTypeOf(*synth, 3, 0, "Phaser");
        model.openSlot(0, 3, 0);
        const auto page = model.controllerPage();
        logMessage("the knobs follow " + page.name + ": " + page.ids[0] + ", " + page.ids[1] + ", " + page.ids[2]);
        expect(model.controllerKnobParameter(3) == nullptr, "knob 3 holds nothing on the Phaser");
        knob(3, { 64, 65 });
        expectEquals(model.popup().name, juce::String("Knob 3"));
        expectEquals(model.popup().value, juce::String("Nothing here"));
        expect(model.noticeText().startsWith("Knob 3: nothing on Phaser, it has "), model.noticeText());
        expectEquals(model.noticeMilliseconds(), 2000, "said for 2 s");
        expect(model.noticeImportant(), "over what is being said, as a refusal");

        beginTest("An idle setting: the value followed by the reason, cut to 18; the hint line with the step (C8)");
        synth->getViewState().lidOpen = false;
        model.openSlot(0, 3, 0);
        // the macros' page: a Free macro is "Free" on the MiniLab as on the panel (C4)
        const auto macros = model.controllerPage();
        int free = -1;
        for (int m = 0; m < 4 && free < 0; ++m) // a free 5 to 8 shows its default (WP31)
            if (model.macroIsFree(m))
                free = m;
        expect(free >= 0, "a Free knob among 1 to 4");
        if (free >= 0)
        {
            expectEquals(macros.labels[static_cast<std::size_t>(free)], juce::String("Free"), "the MiniLab names it Free");
            knob(free + 1, { 64, 65 });
            // WP31: "Knob 3" over "Free", the hint line with the step that fills it
            expectEquals(model.popup().name, "Knob " + juce::String(free + 1));
            expectEquals(model.popup().value, juce::String("Free"));
            expect(model.noticeText().contains("idle: not assigned, right-click a setting, Pin to knob"), model.noticeText());
        }

        beginTest("An endless knob on a list: the pop-up from the first count, the step at 6 counts as before (C12)");
        synth->getViewState().lidOpen = true;
        model.openSlot(0, 0, 0); // G1 VA: Shape on knob 1, a list
        auto* shape = model.controllerKnobParameter(1);
        expect(shape != nullptr && shape->getParameterID() == "pA.g1.p1", shape != nullptr ? shape->getParameterID() : juce::String("none"));
        if (shape != nullptr)
        {
            knob(1, { 64 }); // the driver's first message only sets where the knob is
            const float before = shape->getValue();
            const int serial = model.popup().serial;
            knob(1, { 65 });
            expect(model.popup().serial > serial, "a pop-up at the first count");
            expectWithinAbsoluteError(shape->getValue(), before, 1.0e-6f, "no step yet");
        }

        beginTest("A learned control on a setting the slot's type does not use: no move, its pop-up and words (C3)");
        {
            cm::ControllerMap map;
            map.name = "Your controller";
            map.link("pA.p1.p12", cc(21), cm::Encoding::absolute); // the Ladder uses 8
            setup.useForTesting(map);
            auto* unused = state.getParameter("pA.p1.p12");
            const float before = unused != nullptr ? unused->getValue() : 0.0f;
            auto& input = synth->getControllerInput();
            input.handle({ cc(21), 30, false });
            input.handle({ cc(21), 90, false });
            expect(unused != nullptr && std::abs(unused->getValue() - before) < 1.0e-6f, "nothing moved");
            expectEquals(model.popup().value, juce::String("Nothing here"));
            expect(model.noticeText().startsWith("Learned control: nothing here, Ladder"), model.noticeText());
            setup.useForTesting({});
        }

        beginTest("A plain controller's knob 3 on the Phaser: the same words on the hint line (any controller)");
        {
            model.setHardwareConnected(false);
            cm::ControllerMap map;
            map.name = "Plain";
            map.link(cm::Place::knob3, cc(72), cm::Encoding::absolute);
            setup.useForTesting(map);
            model.openSlot(0, 3, 0);
            auto& input = synth->getControllerInput();
            input.handle({ cc(72), 40, false });
            input.handle({ cc(72), 50, false });
            expect(model.noticeText().startsWith("Knob 3: nothing on Phaser"), model.noticeText());
            setup.useForTesting({});
        }

        beginTest("read_screen's CONTROLLER line: an idle knob's reason; faders only where the controller has them (C19)");
        {
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel != nullptr)
            {
                synth->getViewState().lidOpen = false;
                model.openSlot(0, 3, 0);
                panel->frameNow();
                auto screen = panel->describeForMcp(true);
                const auto line = screen.fromFirstOccurrenceOf("CONTROLLER: ", false, false).upToFirstOccurrenceOf("\n", false, false);
                logMessage(line);
                expect(line.contains("(idle: not assigned, right-click a setting, Pin to knob"), "an idle knob's words");
                expect(line.contains("; no faders"), "no faders with none set up");
                model.setHardwareConnected(true);
                screen = panel->describeForMcp(true);
                const auto withMiniLab = screen.fromFirstOccurrenceOf("CONTROLLER: ", false, false).upToFirstOccurrenceOf("\n", false, false);
                expect(withMiniLab.contains("; faders Layer A, Layer B (idle: "), withMiniLab);
            }
        }
        driver.reset();
        setup.useForTesting({});
    }
};

static ControllerWordsTests controllerWordsTests;

/* WP26 C18: in a plugin that drives the MiniLab, the host's copy of a MiniLab message is dropped, another controller's
   same-shaped message passes: Komplete Kontrol's knob 1 is CC 14 on channel 1, the MiniLab's fader 1. */
class TwoControllersTests final : public juce::UnitTest
{
public:
    TwoControllersTests() : juce::UnitTest("Controller (0.9.8): two controllers at once, the other's CC 14 and 15 pass (WP26 C18)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        beginTest("Another controller's CC 14 and 15 reach a setting learned on them; the MiniLab's own copy is dropped");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setPlayConfigDetails(0, 2, 48000.0, 128);
        synth->prepareToPlay(48000.0, 128);
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        cm::ControllerMap map;
        map.name = "Komplete Kontrol";
        map.link(ids::brightness, cc(14), cm::Encoding::absolute);
        map.link(ids::space, cc(15), cm::Encoding::absolute);
        setup.useForTesting(map);
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(model, *synth, coolsynth::ui::MiniLab3Driver::ForTesting {});
        coolsynth::ui::MiniLab3Driver::setDrivenInPluginForTesting(true);
        auto* brightness = state.getParameter(ids::brightness);
        auto* space = state.getParameter(ids::space);
        brightness->setValueNotifyingHost(0.5f);
        space->setValueNotifyingHost(0.5f);
        juce::AudioBuffer<float> buffer(2, 128);
        const auto play = [&](std::initializer_list<juce::MidiMessage> messages)
        {
            juce::MidiBuffer midi;
            int at = 0;
            for (const auto& m : messages)
                midi.addEvent(m, at++);
            buffer.clear();
            synth->processBlock(buffer, midi);
            synth->flushMappedControllerEventsSync();
        };
        // the other controller's knobs, both at once, as the host merges them
        play({ juce::MidiMessage::controllerEvent(1, 14, 20), juce::MidiMessage::controllerEvent(1, 15, 20) });
        play({ juce::MidiMessage::controllerEvent(1, 14, 110), juce::MidiMessage::controllerEvent(1, 15, 110) });
        logMessage("Brightness " + juce::String(brightness->getValue(), 3) + ", Space " + juce::String(space->getValue(), 3));
        expect(std::abs(brightness->getValue() - 0.5f) > 0.05f, "CC 14 reached Brightness");
        expect(std::abs(space->getValue() - 0.5f) > 0.05f, "CC 15 reached Space");

        driver->feedForTesting(juce::MidiMessage::controllerEvent(1, 14, 64));
        expect(coolsynth::ui::MiniLab3Driver::heardFromPort(juce::MidiMessage::controllerEvent(1, 14, 64)), "heard from its port");
        expect(! coolsynth::ui::MiniLab3Driver::heardFromPort(juce::MidiMessage::controllerEvent(1, 14, 65)), "another value is another message");

        beginTest("A MiniLab pad: the host's copy of what its port brought plays nothing; another controller's pad note plays");
        const auto loudness = [&](std::initializer_list<juce::MidiMessage> messages)
        {
            float peak = 0.0f;
            play(messages);
            peak = juce::jmax(peak, buffer.getMagnitude(0, buffer.getNumSamples()));
            for (int b = 0; b < 20; ++b)
            {
                play({});
                peak = juce::jmax(peak, buffer.getMagnitude(0, buffer.getNumSamples()));
            }
            return peak;
        };
        const auto pad37 = juce::MidiMessage::noteOn(ml::padChannel, 37, static_cast<juce::uint8>(100));
        driver->feedForTesting(pad37);
        const float copied = loudness({ pad37 });
        expectEquals(copied, 0.0f, "the MiniLab's pad, through the host, plays nothing");
        const float other = loudness({ juce::MidiMessage::noteOn(ml::padChannel, 38, static_cast<juce::uint8>(100)) });
        logMessage("the MiniLab's pad " + juce::String(copied, 5) + ", the other controller's " + juce::String(other, 5));
        expect(other > 0.001f, "another controller's pad note on channel 10 plays");

        coolsynth::ui::MiniLab3Driver::setDrivenInPluginForTesting(false);
        driver.reset();
        setup.useForTesting({});
    }
};

static TwoControllersTests twoControllersTests;
