// Controllers (0.9.3, docs/design/interface-packages/WP15-ux-review-keeping-and-controllers.md): K5, a setting learned on
// a hardware knob takes it from the card only while the learn lasts, its number goes from the card and Remove MIDI
// mapping gives the knob back; K13, a learn that hears nothing says why after a moment, and a reserved control is named
// when it comes; K14, the guided setup does not take a key for a button; a learn and a forget are each one undo step.
// Every message enters where a device's do: the processor's MIDI input, or the MiniLab driver's (feedForTesting). Each
// test was run before its repair and seen failing. One UnitTest class each, the processors and editors on the heap.

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/MiniLab3Driver.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

namespace
{
    namespace cm = coolsynth::midi;

    /** The card knob (its name in the board's map, "card.A.P2.knob.1") that holds this setting; empty for none. */
    juce::String cardKnobFor(PanelEditor& panel, const juce::RangedAudioParameter* parameter)
    {
        if (parameter == nullptr)
            return {};
        for (const auto& e : panel.board().map().all())
            if (e.name.startsWith("card.") && e.name.contains(".knob.")
                && e.name.fromLastOccurrenceOf(".knob.", false, false).containsOnly("0123456789"))
                if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(e.component); k != nullptr && k->parameter() == parameter)
                    return e.name;
        return {};
    }

    juce::StringArray marksOf(PanelEditor& panel, const juce::String& name)
    {
        panel.frameNow();
        if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(panel.board().map().find(name)))
            return k->controllerMarksShown();
        return { "(no knob " + name + ")" };
    }

    juce::String valueOf(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(none)";
    }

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

    /** The board in both looks, as panel-<name>.png and panel-<name>-ice.png beside the test program. */
    void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-ice")) + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
    }

    void loadSupersaw(SynthAudioProcessor& synth)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth.setCurrentProgram(i);
    }

    /** What the board's card knobs hold, for a failure's message. */
    juce::String cardKnobsSaid(PanelEditor& panel)
    {
        juce::StringArray said;
        for (const auto& e : panel.board().map().all())
            if (e.name.startsWith("card.") && e.name.contains(".knob."))
                if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(e.component); k != nullptr && k->parameter() != nullptr)
                    said.add(e.name + "=" + k->parameter()->getParameterID());
        return said.joinIntoString(" ");
    }

    void openLidOnLayerA(PanelEditor& panel)
    {
        if (! panel.describeForMcp(false).contains("Editor shown")) // 0.25.0 (D604): the lid is the Editor view
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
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
        beginTest("K5: learning the card's knob 2 on hardware knob 1 leaves knob 1's place under it, its number off the card");
        expect(mpk != nullptr);
        if (mpk == nullptr)
            return;
        setup.useForTesting(mpk->map);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        loadSupersaw(*synth);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        openLidOnLayerA(*panel);
        synth->getInterfaceModel().openSlot(0, 1, 0); // the knobs follow the P1 card
        panel->frameNow();
        auto& model = synth->getInterfaceModel();
        auto* first = model.controllerKnobParameter(1);
        auto* second = model.controllerKnobParameter(2);
        const auto firstKnob = cardKnobFor(*panel, first);
        const auto secondKnob = cardKnobFor(*panel, second);
        logMessage("knob 1 " + firstKnob + ", knob 2 " + secondKnob);
        expect(firstKnob.isNotEmpty() && secondKnob.isNotEmpty(),
               "the card's knobs 1 and 2 on the board: " + (first != nullptr ? first->getParameterID() : juce::String("none")) + ", "
                   + (second != nullptr ? second->getParameterID() : juce::String("none")) + " among " + cardKnobsSaid(*panel));
        if (firstKnob.isEmpty() || secondKnob.isEmpty())
            return;
        expect(marksOf(*panel, firstKnob).contains("1"), "knob 1's number on the card: " + marksOf(*panel, firstKnob).joinIntoString(" "));

        expect(panel->clickForMcp(secondKnob + ".menu").startsWith("Clicked"));
        expect(panel->clickForMcp(secondKnob + ".menu.MIDI learn").startsWith("Clicked"), "MIDI learn picked");
        expect(setup.isLearning(), "listening");
        for (int v : { 60, 61, 62, 63, 62, 61, 60 })
            play(*synth, juce::MidiMessage::controllerEvent(1, 70, v));
        setup.finishLearningNow();
        panel->frameNow();
        const auto* learned = setup.map().linkOf(second->getParameterID());
        expect(learned != nullptr && learned->control.number == 70, "knob 2's setting learned on CC 70");
        expect(setup.map().linkOf(cm::Place::knob1) != nullptr, "knob 1's place kept under the learned setting");
        expect(! model.controllerHasKnob(1), "knob 1 holds no card knob while the setting has it");
        expect(! marksOf(*panel, firstKnob).contains("1"), "no 1 on the card's first knob: " + marksOf(*panel, firstKnob).joinIntoString(" "));
        expect(marksOf(*panel, secondKnob).contains("CC70"), "CC 70 on the learned knob: " + marksOf(*panel, secondKnob).joinIntoString(" "));
        expect(synth->getUndoLabel().startsWith("MIDI learn"), "the learn is an undo step: " + synth->getUndoLabel());

        first->setValueNotifyingHost(0.5f);
        play(*synth, juce::MidiMessage::controllerEvent(1, 70, 0));
        play(*synth, juce::MidiMessage::controllerEvent(1, 70, 127));
        expectWithinAbsoluteError(second->getValue(), 1.0f, 1.0e-3f, "hardware knob 1 moves the learned setting");
        expectWithinAbsoluteError(first->getValue(), 0.5f, 1.0e-6f, "and not the card's knob 1");

        beginTest("K5: Remove MIDI mapping gives hardware knob 1 back to the card");
        expect(panel->clickForMcp(secondKnob + ".menu").startsWith("Clicked"));
        expect(panel->clickForMcp(secondKnob + ".menu.Remove MIDI mapping").startsWith("Clicked"), "Remove picked");
        panel->frameNow();
        expect(setup.map().linkOf(second->getParameterID()) == nullptr, "the setting's mapping removed");
        expect(marksOf(*panel, firstKnob).contains("1"), "1 on the card's first knob again: " + marksOf(*panel, firstKnob).joinIntoString(" "));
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

        editor.reset();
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
        beginTest("K5: the MiniLab's knob 1 learned on the card's knob 2: no 1 on the card's knob 1, and Remove gives it back");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        loadSupersaw(*synth);
        auto& model = synth->getInterfaceModel();
        model.setHardwareConnected(true);
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(model, *synth, coolsynth::ui::MiniLab3Driver::ForTesting {});
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        openLidOnLayerA(*panel);
        synth->getInterfaceModel().openSlot(0, 1, 0); // the knobs follow the P1 card
        panel->frameNow();
        auto* second = model.controllerKnobParameter(2);
        const auto firstKnob = cardKnobFor(*panel, model.controllerKnobParameter(1));
        const auto secondKnob = cardKnobFor(*panel, second);
        expect(firstKnob.isNotEmpty() && secondKnob.isNotEmpty(), "the card's knobs 1 and 2 on the board: " + cardKnobsSaid(*panel));
        if (firstKnob.isEmpty() || secondKnob.isEmpty())
            return;
        expect(marksOf(*panel, firstKnob).contains("1"), "knob 1's number: " + marksOf(*panel, firstKnob).joinIntoString(" "));
        expect(panel->clickForMcp(secondKnob + ".menu").startsWith("Clicked"));
        expect(panel->clickForMcp(secondKnob + ".menu.MIDI learn").startsWith("Clicked"));
        for (int v : { 64, 65, 66, 67, 68, 67, 66, 65 })
            driver->feedForTesting(juce::MidiMessage::controllerEvent(1, ml::knobControllers[0], v));
        setup.finishLearningNow();
        expect(setup.map().linkOf(second->getParameterID()) != nullptr, "learned through the driver");
        expect(! marksOf(*panel, firstKnob).contains("1"), "no 1 on the card's first knob: " + marksOf(*panel, firstKnob).joinIntoString(" "));
        expect(marksOf(*panel, secondKnob).contains("CC86"), "CC 86 on the learned knob: " + marksOf(*panel, secondKnob).joinIntoString(" "));
        expect(panel->clickForMcp(secondKnob + ".menu").startsWith("Clicked"));
        expect(panel->clickForMcp(secondKnob + ".menu.Remove MIDI mapping").startsWith("Clicked"));
        expect(marksOf(*panel, firstKnob).contains("1"), "1 again: " + marksOf(*panel, firstKnob).joinIntoString(" "));
        editor.reset();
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
        beginTest("K13: the app with no MIDI input on: after 5 s the hint line says so, where to turn one on and Esc");
        auto& setup = cm::ControllerSetup::instance();
        setup.useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& hint = panel->board().hintLine();
        const auto learn = [&]
        {
            expect(panel->clickForMcp("macro.1.menu").startsWith("Clicked"));
            expect(panel->clickForMcp("macro.1.menu.MIDI learn").startsWith("Clicked"));
            expect(setup.isLearning(), "listening");
        };

        setup.setOpenInputs({});
        learn();
        setup.finishLearningNow();
        expect(! hint.says().contains("Nothing received"), "not at once: " + hint.says());
        setup.learnStartedAgoForTesting(5100.0);
        setup.finishLearningNow();
        auto words = hint.says();
        logMessage(words);
        expect(words.contains("Nothing received") && words.contains("no MIDI input") && words.contains("Audio and MIDI settings") && words.contains("Esc"), words);
        expect(setup.isLearning(), "still listening");

        beginTest("K13: an input on, and in a plugin: the likeliest reason each");
        setup.setOpenInputs({ "MPK mini 3" });
        learn();
        setup.learnStartedAgoForTesting(5100.0);
        setup.finishLearningNow();
        words = hint.says();
        logMessage(words);
        expect(words.contains("Nothing received") && words.contains("MPK mini 3"), words);
        shootBothLooks(*panel, "learn-nothing"); // the longest of the three, on the hint line
        setup.forgetOpenInputsForTesting();
        learn();
        setup.learnStartedAgoForTesting(5100.0);
        setup.finishLearningNow();
        words = hint.says();
        logMessage(words);
        expect(words.contains("Nothing received") && words.contains("track"), words);

        beginTest("K13: the mod wheel turned during a learn is named, and still reaches the sound");
        play(*synth, juce::MidiMessage::controllerEvent(1, 1, 40));
        words = hint.says();
        logMessage(words);
        expect(words.contains("CC 1") && words.contains("mod wheel"), words);
        expect(setup.isLearning(), "still listening for another knob");
        expect(! cm::ControllerSetup::takesFromSound(juce::MidiMessage::controllerEvent(1, 1, 40)), "the mod wheel stays the sound's");
        play(*synth, juce::MidiMessage::controllerEvent(1, 64, 127));
        expect(hint.says().contains("CC 64") && hint.says().contains("sustain"), hint.says());
        play(*synth, juce::MidiMessage::controllerEvent(1, 64, 0));
        expect(panel->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Esc cancels");
        expect(! setup.isLearning());

        editor.reset();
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
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;

        play(*synth, juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)));
        play(*synth, juce::MidiMessage::noteOff(1, 60));
        panel->showControllerSetup();
        expect(panel->clickForMcp("controller.guided").startsWith("Clicked"));
        for (int i = 0; i < 9; ++i) // past the eight knobs and the browse knob (K14, 0.9.6: Knob 1 first)
            expect(panel->clickForMcp("controller.step.skip").startsWith("Clicked"));
        panel->frameNow();
        expectEquals(panel->board().controllerCard().stepWords()[0], juce::String("Step 10 of 17"));
        expectEquals(panel->board().controllerCard().stepWords()[1], juce::String("Browse knob press"));
        play(*synth, juce::MidiMessage::noteOn(1, 62, static_cast<juce::uint8>(100)));
        play(*synth, juce::MidiMessage::noteOff(1, 62));
        panel->frameNow();
        expect(setup.map().linkOf(cm::Place::mainPress) == nullptr, "the key is not the browse knob's press");
        const auto heard = valueOf(*panel, "controller.step.heard");
        logMessage(heard);
        expect(heard.contains("That was a key"), "and it says so: " + heard);
        shootBothLooks(*panel, "setup-key");
        expectEquals(panel->board().controllerCard().stepWords()[0], juce::String("Step 10 of 17"), "still at the step");
        play(*synth, juce::MidiMessage::noteOn(10, 36, static_cast<juce::uint8>(100)));
        play(*synth, juce::MidiMessage::noteOff(10, 36));
        const auto* press = setup.map().linkOf(cm::Place::mainPress);
        expect(press != nullptr && press->control.channel == 10 && press->control.number == 36, "a pad on channel 10 is taken");
        (void) panel->clickForMcp("controller.step.done");
        editor.reset();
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
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& card = panel->board().controllerCard();

        panel->showControllerSetup();
        panel->frameNow();
        expect(panel->clickForMcp("controller.guided").startsWith("Clicked"));
        expectEquals(card.stepWords()[0], juce::String("Step 1 of 17"));
        expectEquals(card.stepWords()[1], juce::String("Knob 1"));
        auto changed = setup.map(); // a learn writes the map as the setup's own steps do
        changed.forget(cm::Place::knob1);
        changed.forget(cm::Place::knob2);
        setup.setMap(changed);
        const auto learnt = text();
        expect(learnt != before, "the steps changed the mapping");
        shootBothLooks(*panel, "setup-cancel");
        expect(panel->clickForMcp("controller.step.cancel").startsWith("Clicked"));
        panel->frameNow();
        expect(! card.stepping() && card.showing(), "Cancel: back to the card");
        expectEquals(text(), before, "the mapping as it was at Start");
        expect(setup.origin() == cm::ControllerSetup::Origin::saved, "the player's own, as before");

        beginTest("Done keeps what the steps learnt; Cancel with nothing before leaves nothing");
        expect(panel->clickForMcp("controller.guided").startsWith("Clicked"));
        setup.setMap(changed);
        expect(panel->clickForMcp("controller.step.done").startsWith("Clicked"));
        expectEquals(text(), learnt, "Done: kept");
        setup.useForTesting({});
        panel->frameNow();
        expect(panel->clickForMcp("controller.guided").startsWith("Clicked"));
        setup.setMap(changed);
        expect(panel->clickForMcp("controller.step.cancel").startsWith("Clicked"));
        expect(setup.map().empty() && setup.origin() == cm::ControllerSetup::Origin::none, "nothing, as before");

        beginTest("putBack: a ready profile found stays found, not saved as the player's own");
        setup.putBack({ mpk->map, cm::ControllerSetup::Origin::found, mpk->name });
        expect(setup.origin() == cm::ControllerSetup::Origin::found, "found");
        expectEquals(text(), before);

        card.hide();
        editor.reset();
        setup.useForTesting({});
    }
};

static GuidedSetupCancelTests guidedSetupCancelTests;
