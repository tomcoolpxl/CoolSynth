// Controllers (0.9.3, docs/design/interface-packages/WP15-ux-review-keeping-and-controllers.md): K5, a setting learned on
// a hardware knob takes it from the card only while the learn lasts and Remove MIDI mapping gives the knob back; K13, a
// learn that hears nothing says why after a moment, and a reserved control is named when it comes; K14, the guided setup
// does not take a key for a button; a learn and a forget are each one undo step. Every message enters where a device's
// do: the processor's MIDI input, or the MiniLab driver's (feedForTesting). The learn, its words and the guided setup
// are the interface's own (settingMenu, controllerCard), as the page's link calls them. Each test was run before its
// repair and seen failing. One UnitTest class each, the processors on the heap.

#include <memory>
#include <utility>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/ControllerSetupCard.h"
#include "interface/InterfaceModel.h"
#include "interface/MiniLab3Driver.h"
#include "interface/SettingMenu.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
    namespace cm = coolsynth::midi;
    namespace sm = coolsynth::ui::settingMenu;

    /** The processor's MIDI input, as a host or the app's MIDI inputs feed it, and the controller's events handled. */
    void play(SynthAudioProcessor& synth, const juce::MidiMessage& message)
    {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        midi.addEvent(message, 0);
        buffer.clear();
        synth.processBlock(buffer, midi);
        synth.flushMappedControllerEventsSync();
    }

    void loadSupersaw(SynthAudioProcessor& synth)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth.setCurrentProgram(i);
    }

    /** A setting's MIDI learn, as its menu's row starts it. */
    int learnSetting(SynthAudioProcessor& synth, const juce::String& id, sm::Notice notice = {})
    {
        return sm::midiLearn(synth, static_cast<int>(cm::Place::knob1), id, {}, std::move(notice), {});
    }

    /** A setting's Remove MIDI mapping, its menu's row. */
    void forgetSetting(SynthAudioProcessor& synth, juce::RangedAudioParameter& parameter)
    {
        sm::Opener opener;
        opener.parameter = &parameter;
        opener.label = parameter.getName(64);
        const auto built = sm::build(synth, opener);
        if (built.picked)
            built.picked(sm::Row::forget);
    }
}

/* K5 with a ready profile (the MPK mini mk3's knobs, CC 70 to 77 on any channel), and the undo steps. */
class LearnOnAProfileKnobTests final : public juce::UnitTest
{
public:
    LearnOnAProfileKnobTests() : juce::UnitTest("Controller (0.9.3): a setting learned on a profile's knob 1, Remove, undo (K5)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        const auto* mpk = cm::readyProfile("akai.mpkmini3");
        beginTest("K5: learning the card's knob 2 on hardware knob 1 leaves knob 1's place under it, knob 1 off the card");
        expect(mpk != nullptr);
        if (mpk == nullptr)
            return;
        setup.useForTesting(mpk->map);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        loadSupersaw(*synth);
        auto& model = synth->getInterfaceModel();
        model.openSlot(0, 1, 0); // the knobs follow the P1 card
        auto* first = model.controllerKnobParameter(1);
        auto* second = model.controllerKnobParameter(2);
        expect(first != nullptr && second != nullptr, "the card's knobs 1 and 2");
        if (first == nullptr || second == nullptr)
        {
            setup.useForTesting({});
            return;
        }
        expect(model.controllerHasKnob(1), "knob 1 on the card");

        (void) learnSetting(*synth, second->getParameterID());
        expect(setup.isLearning(), "listening");
        for (int v : { 60, 61, 62, 63, 62, 61, 60 })
            play(*synth, juce::MidiMessage::controllerEvent(1, 70, v));
        setup.finishLearningNow();
        const auto* learned = setup.map().linkOf(second->getParameterID());
        expect(learned != nullptr && learned->control.number == 70, "knob 2's setting learned on CC 70");
        expect(setup.map().linkOf(cm::Place::knob1) != nullptr, "knob 1's place kept under the learned setting");
        expect(! model.controllerHasKnob(1), "knob 1 holds no card knob while the setting has it");
        expect(synth->getUndoLabel().startsWith("MIDI learn"), "the learn is an undo step: " + synth->getUndoLabel());

        first->setValueNotifyingHost(0.5f);
        play(*synth, juce::MidiMessage::controllerEvent(1, 70, 0));
        play(*synth, juce::MidiMessage::controllerEvent(1, 70, 127));
        expectWithinAbsoluteError(second->getValue(), 1.0f, 1.0e-3f, "hardware knob 1 moves the learned setting");
        expectWithinAbsoluteError(first->getValue(), 0.5f, 1.0e-6f, "and not the card's knob 1");

        beginTest("K5: Remove MIDI mapping gives hardware knob 1 back to the card");
        forgetSetting(*synth, *second);
        expect(setup.map().linkOf(second->getParameterID()) == nullptr, "the setting's mapping removed");
        expect(model.controllerHasKnob(1), "knob 1 on the card again");
        expect(synth->getUndoLabel().startsWith("Remove MIDI mapping"), "the forget is an undo step: " + synth->getUndoLabel());
        play(*synth, juce::MidiMessage::controllerEvent(1, 70, 0));
        play(*synth, juce::MidiMessage::controllerEvent(1, 70, 127));
        expect(first->getValue() > 0.9f, "hardware knob 1 moves the card's knob 1 again: " + juce::String(first->getValue()));

        beginTest("A learn and a forget are each one undo step, and redo gives them again");
        // the knobs' moves by the controller between them are steps of their own: undone first, the mapping untouched
        const auto undoThrough = [&](const juce::String& label)
        {
            for (int i = 0; i < 4 && synth->canUndo(); ++i)
            {
                const bool it = synth->getUndoLabel().startsWith(label);
                if (! it)
                    logMessage("undone on the way: " + synth->getUndoLabel());
                (void) synth->undo();
                if (it)
                    return true;
            }
            return false;
        };
        expect(undoThrough("Remove MIDI mapping"), "undo the forget");
        expect(setup.map().linkOf(second->getParameterID()) != nullptr, "the mapping back");
        expect(undoThrough("MIDI learn"), "undo the learn");
        expect(setup.map().linkOf(second->getParameterID()) == nullptr, "no mapping before the learn");
        expect(setup.map().linkOf(cm::Place::knob1) != nullptr, "knob 1 as before the learn");
        expect(synth->redo() && setup.map().linkOf(second->getParameterID()) != nullptr, "redo: learned again");
        for (int i = 0; i < 4 && synth->canRedo() && ! synth->getRedoLabel().startsWith("Remove MIDI mapping"); ++i)
            (void) synth->redo();
        expect(synth->redo() && setup.map().linkOf(second->getParameterID()) == nullptr, "redo: removed again");

        beginTest("An undo of a knob's move leaves the controller's setup as it is");
        synth->performUndoableEdit("a move", [first] { first->setValueNotifyingHost(0.25f); });
        auto map = setup.map();
        map.link(cm::Place::fader1, { cm::ControlId::Kind::cc, 1, 20 }, cm::Encoding::absolute);
        setup.setMap(map); // the guided setup's way: no step
        expect(synth->undo(), "the move undone");
        expect(setup.map().linkOf(cm::Place::fader1) != nullptr, "the guided setup's link stays");

        setup.useForTesting({});
    }
};

static LearnOnAProfileKnobTests learnOnAProfileKnobTests;

/* K5 with the MiniLab 3 driven by its driver: its knob 1 (CC 86) learned on a setting through the driver. */
class LearnOnTheMiniLabKnobTests final : public juce::UnitTest
{
public:
    LearnOnTheMiniLabKnobTests() : juce::UnitTest("Controller (0.9.3): a setting learned on the MiniLab's knob 1 (K5)", "CoolSynth") {}

    void runTest() override
    {
        namespace ml = coolsynth::midi::minilab3;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        setup.useForTesting({});
        beginTest("K5: the MiniLab's knob 1 learned on the card's knob 2: knob 1 off the card, and Remove gives it back");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        loadSupersaw(*synth);
        auto& model = synth->getInterfaceModel();
        model.setHardwareConnected(true);
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(model, *synth, coolsynth::ui::MiniLab3Driver::ForTesting {});
        model.openSlot(0, 1, 0); // the knobs follow the P1 card
        auto* second = model.controllerKnobParameter(2);
        expect(model.controllerKnobParameter(1) != nullptr && second != nullptr, "the card's knobs 1 and 2");
        if (second == nullptr)
        {
            driver.reset();
            return;
        }
        expect(model.controllerHasKnob(1), "knob 1 on the card");
        (void) learnSetting(*synth, second->getParameterID());
        for (int v : { 64, 65, 66, 67, 68, 67, 66, 65 })
            driver->feedForTesting(juce::MidiMessage::controllerEvent(1, ml::knobControllers[0], v));
        setup.finishLearningNow();
        const auto* learned = setup.map().linkOf(second->getParameterID());
        expect(learned != nullptr && learned->control.number == ml::knobControllers[0], "learned through the driver, on CC 86");
        expect(! model.controllerHasKnob(1), "knob 1 off the card");
        forgetSetting(*synth, *second);
        expect(model.controllerHasKnob(1), "knob 1 on the card again");
        driver.reset();
        setup.useForTesting({});
    }
};

static LearnOnTheMiniLabKnobTests learnOnTheMiniLabKnobTests;

/* K13: a learn that hears nothing says why after 5 s; a reserved control says what it is. */
class LearnHearsNothingTests final : public juce::UnitTest
{
public:
    LearnHearsNothingTests() : juce::UnitTest("Controller (0.9.3): a learn that hears nothing says why (K13)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("K13: the app with no MIDI input on: after 5 s the learn's words say so, where to turn one on and Esc");
        auto& setup = cm::ControllerSetup::instance();
        setup.useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        juce::String words;
        int token = 0;
        const auto learn = [&]
        {
            token = learnSetting(*synth, "macro1", [&words](const juce::String& said, int) { words = said; });
            expect(setup.isLearning(), "listening");
        };

        setup.setOpenInputs({});
        learn();
        setup.finishLearningNow();
        expect(! words.contains("Nothing received"), "not at once: " + words);
        setup.learnStartedAgoForTesting(5100.0);
        setup.finishLearningNow();
        logMessage(words);
        expect(words.contains("Nothing received") && words.contains("no MIDI input") && words.contains("Audio and MIDI settings") && words.contains("Esc"), words);
        expect(setup.isLearning(), "still listening");

        beginTest("K13: an input on, and in a plugin: the likeliest reason each");
        setup.setOpenInputs({ "MPK mini 3" });
        learn();
        setup.learnStartedAgoForTesting(5100.0);
        setup.finishLearningNow();
        logMessage(words);
        expect(words.contains("Nothing received") && words.contains("MPK mini 3"), words);
        setup.forgetOpenInputsForTesting();
        learn();
        setup.learnStartedAgoForTesting(5100.0);
        setup.finishLearningNow();
        logMessage(words);
        expect(words.contains("Nothing received") && words.contains("track"), words);

        beginTest("K13: the mod wheel turned during a learn is named, and still reaches the sound");
        play(*synth, juce::MidiMessage::controllerEvent(1, 1, 40));
        logMessage(words);
        expect(words.contains("CC 1") && words.contains("mod wheel"), words);
        expect(setup.isLearning(), "still listening for another knob");
        expect(! cm::ControllerSetup::takesFromSound(juce::MidiMessage::controllerEvent(1, 1, 40)), "the mod wheel stays the sound's");
        play(*synth, juce::MidiMessage::controllerEvent(1, 64, 127));
        expect(words.contains("CC 64") && words.contains("sustain"), words);
        play(*synth, juce::MidiMessage::controllerEvent(1, 64, 0));
        sm::stopLearning(*synth, token); // Esc
        expect(! setup.isLearning(), "Esc cancels");

        setup.useForTesting({});
    }
};

static LearnHearsNothingTests learnHearsNothingTests;

/* K14: at a button's step the guided setup refuses a key of the keyboard. */
class GuidedSetupRefusesKeysTests final : public juce::UnitTest
{
public:
    GuidedSetupRefusesKeysTests() : juce::UnitTest("Controller (0.9.3): the guided setup takes no key for a button (K14)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("K14: at Browse knob press, a key on the keys' channel is refused with 'That was a key'; a pad is taken");
        auto& setup = cm::ControllerSetup::instance();
        setup.useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);

        play(*synth, juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)));
        play(*synth, juce::MidiMessage::noteOff(1, 60));
        auto guided = std::make_unique<coolsynth::ui::controllerCard::GuidedSetup>(*synth);
        guided->start();
        for (int i = 0; i < 9; ++i) // past the eight knobs and the browse knob (K14, 0.9.6: Knob 1 first)
            guided->skip();
        expectEquals(guided->texts()[0], juce::String("Step 10 of 17"));
        expectEquals(guided->texts()[1], juce::String("Browse knob press"));
        play(*synth, juce::MidiMessage::noteOn(1, 62, static_cast<juce::uint8>(100)));
        play(*synth, juce::MidiMessage::noteOff(1, 62));
        expect(setup.map().linkOf(cm::Place::mainPress) == nullptr, "the key is not the browse knob's press");
        logMessage(guided->heard());
        expect(guided->heard().contains("That was a key"), "and it says so: " + guided->heard());
        expectEquals(guided->texts()[0], juce::String("Step 10 of 17"), "still at the step");
        play(*synth, juce::MidiMessage::noteOn(10, 36, static_cast<juce::uint8>(100)));
        play(*synth, juce::MidiMessage::noteOff(10, 36));
        const auto* press = setup.map().linkOf(cm::Place::mainPress);
        expect(press != nullptr && press->control.channel == 10 && press->control.number == 36, "a pad on channel 10 is taken");
        guided->done();
        guided.reset();
        setup.useForTesting({});
    }
};

static GuidedSetupRefusesKeysTests guidedSetupRefusesKeysTests;

/* K14 (0.9.6, WP21 settled): the guided setup starts at Knob 1, the browse knob after the knobs; Cancel puts back the
   setup as it was at Start, a ready profile found still found; Done keeps what was learnt. */
class GuidedSetupCancelTests final : public juce::UnitTest
{
public:
    GuidedSetupCancelTests() : juce::UnitTest("Controller (0.9.6): the guided setup starts at Knob 1; Cancel puts the mapping back (K14)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Start: Knob 1 first; Cancel puts the mapping back as it was and ends the setup");
        auto& setup = cm::ControllerSetup::instance();
        const auto* mpk = cm::readyProfile("akai.mpkmini3");
        expect(mpk != nullptr);
        if (mpk == nullptr)
            return;
        setup.useForTesting(mpk->map);
        const auto text = [&setup] { return juce::JSON::toString(setup.map().toVar(), true); };
        const auto before = text();
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto guided = std::make_unique<coolsynth::ui::controllerCard::GuidedSetup>(*synth);

        guided->start();
        expectEquals(guided->texts()[0], juce::String("Step 1 of 17"));
        expectEquals(guided->texts()[1], juce::String("Knob 1"));
        auto changed = setup.map(); // a learn writes the map as the setup's own steps do
        changed.forget(cm::Place::knob1);
        changed.forget(cm::Place::knob2);
        setup.setMap(changed);
        const auto learnt = text();
        expect(learnt != before, "the steps changed the mapping");
        guided->cancel();
        expect(! guided->active(), "Cancel: the steps end");
        expectEquals(text(), before, "the mapping as it was at Start");
        expect(setup.origin() == cm::ControllerSetup::Origin::saved, "the player's own, as before");

        beginTest("Done keeps what the steps learnt; Cancel with nothing before leaves nothing");
        guided->start();
        setup.setMap(changed);
        guided->done();
        expectEquals(text(), learnt, "Done: kept");
        setup.useForTesting({});
        guided->start();
        setup.setMap(changed);
        guided->cancel();
        expect(setup.map().empty() && setup.origin() == cm::ControllerSetup::Origin::none, "nothing, as before");

        beginTest("putBack: a ready profile found stays found, not saved as the player's own");
        setup.putBack({ mpk->map, cm::ControllerSetup::Origin::found, mpk->name });
        expect(setup.origin() == cm::ControllerSetup::Origin::found, "found");
        expectEquals(text(), before);

        guided.reset();
        setup.useForTesting({});
    }
};

static GuidedSetupCancelTests guidedSetupCancelTests;
