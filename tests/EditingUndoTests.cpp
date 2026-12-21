// The editing review's bundle 3 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md): undo is seen. Each
// undo and redo is named on the hint line with its layer and slot; Undo and Redo buttons on the top bar (TODO 53); a
// learned chord is a step of its own. With them three polish points: a held drag is one step whatever arrives during
// it and is never left open; an amount drag is one host gesture; an undone file comes back with its own levelling.
// Group "Interface". The processors and the editor live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/UserFileLevel.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/UserLibrary.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define UNDO_TEST_APART __declspec(noinline)
#else
 #define UNDO_TEST_APART
#endif

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::controls::Knob;

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        return synth.getValueTreeState().getParameter(id);
    }

    int typeIndexOf(SynthAudioProcessor& synth, const juce::String& typeId, const juce::String& name)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameterOf(synth, typeId)))
            return choice->choices.indexOf(name, true);
        return -1;
    }

    void gestured(juce::RangedAudioParameter& p, float value)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost(value);
        p.endChangeGesture();
    }

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::MouseEvent mouseOn(juce::Component& target, juce::Point<float> at, juce::ModifierKeys mods, bool dragged = false)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, 1, dragged);
    }

    const juce::KeyPress ctrlZ('z', juce::ModifierKeys::commandModifier, 0), ctrlY('y', juce::ModifierKeys::commandModifier, 0),
                         ctrlV('v', juce::ModifierKeys::commandModifier, 0), ctrlTab(juce::KeyPress::tabKey, juce::ModifierKeys::commandModifier, 0);

    /** Counts the host gestures on one parameter: how many began, and how many were open at once at most. */
    struct GestureCount final : juce::AudioProcessorParameter::Listener
    {
        int begun = 0, open = 0, most = 0;
        void parameterValueChanged(int, float) override {}
        void parameterGestureChanged(int, bool starting) override
        {
            if (starting)
            {
                ++begun;
                most = std::max(most, ++open);
            }
            else
                --open;
        }
    };

    /** A mono 24-bit WAV of a 997 Hz sine at `amplitude`, one second. */
    void writeSine(const juce::File& file, double amplitude)
    {
        file.deleteFile();
        file.getParentDirectory().createDirectory();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(48000.0).withNumChannels(1).withBitsPerSample(24));
        juce::AudioBuffer<float> buffer(1, 48000);
        for (int i = 0; i < 48000; ++i)
            buffer.setSample(0, i, static_cast<float>(amplitude * std::sin(2.0 * juce::MathConstants<double>::pi * 997.0 * i / 48000.0)));
        writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
    }
}

class EditingUndoTests final : public juce::UnitTest
{
public:
    EditingUndoTests() : juce::UnitTest("Editing (WP15 bundle 3): undo named on the hint line, Undo and Redo buttons, the learned chord", "Interface") {}

    UNDO_TEST_APART void undoIsSeen()
    {
        beginTest("E9: Ctrl+Z and Ctrl+Y name the step on the hint line, its layer and slot, also with the other layer in view");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& model = synth->getInterfaceModel();
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view; read_screen no longer says "the lid open"
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();
        const int ladder = typeIndexOf(*synth, "pB.p1.type", "Ladder");
        model.setSlotType(1, 1, 0, ladder);
        auto* cutoff = parameterOf(*synth, "pB.p1.p1");
        gestured(*cutoff, cutoff->getValue() > 0.5f ? 0.2f : 0.8f);
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // 0.11.0 (WP34 bundle 3): the slot by its name, "B · Ladder · Cutoff", not "B · P1 Ladder · Cutoff"
        expectEquals(synth->getUndoLabel(), "B" + dot + "Ladder" + dot + "Cutoff", "E9: the step's own name, as the screen reader hears it");
        expect(panel->keyPressed(ctrlZ), "Ctrl+Z taken");
        panel->frameNow();
        const auto said = board.hintLine().says();
        expect(said.contains("Undo: B" + dot + "Ladder" + dot + "Cutoff"), "E9: the hint line names the step: " + said);
        expect(said.contains("layer B"), "E9: and says it is in layer B, out of view: " + said);
        expect(board.announcer().lines().size() > 0 && board.announcer().lines().back().text == said, "and the screen reader hears the same");
        expect(panel->keyPressed(ctrlY), "Ctrl+Y taken");
        panel->frameNow();
        expect(board.hintLine().says().contains("Redo: B" + dot + "Ladder" + dot + "Cutoff"), "E9: and the redo: " + board.hintLine().says());
        (void) panel->clickForMcp("tab.layerB");
        expect(panel->keyPressed(ctrlZ), "Ctrl+Z taken");
        expect(! board.hintLine().says().contains("in layer B"), "with layer B in view, no 'in layer B': " + board.hintLine().says());
        expect(panel->keyPressed(ctrlY));
        (void) panel->clickForMcp("tab.layerA");

        beginTest("TODO 53: Undo and Redo buttons on the top bar, dim with nothing to undo or redo");
        auto* undoButton = board.map().find("undo");
        auto* redoButton = board.map().find("redo");
        expect(undoButton != nullptr && redoButton != nullptr, "the two buttons, by name");
        if (undoButton == nullptr || redoButton == nullptr)
            return;
        auto* panic = board.map().find("play.panic");
        auto* tempo = board.map().find("tempo");
        auto* arp = board.map().find("play.arp");
        expect(panic != nullptr && tempo != nullptr && arp != nullptr, "Panic, the tempo and the Arp button, by name");
        if (panic != nullptr && tempo != nullptr && arp != nullptr)
        {
            // 0.25.0 (D604, the designer's header): on the bar's line and height, a joined pair of 28 square icon caps
            // 1 apart, the bar's 10 after the tempo, the Arp button the bar's 10 after Redo (the owner's pick)
            expectEquals(undoButton->getY(), panic->getY(), "on the bar's line");
            expectEquals(undoButton->getHeight(), panic->getHeight(), "the bar's height");
            expectEquals(redoButton->getY(), panic->getY());
            expectEquals(undoButton->getWidth(), redoButton->getWidth());
            expectEquals(undoButton->getWidth(), undoButton->getHeight(), "square (28)");
            expectEquals(redoButton->getX() - undoButton->getRight(), 1, "joined, 1 apart");
            expectEquals(undoButton->getX() - tempo->getRight(), 10, "the bar's gap after the tempo");
            expectEquals(arp->getX() - redoButton->getRight(), 10, "and before the Arp button");
            logMessage("Undo " + undoButton->getBounds().toString() + ", Redo " + redoButton->getBounds().toString() + ", tempo "
                       + tempo->getBounds().toString() + ", Arp " + arp->getBounds().toString());
        }
        expect(undoButton->getHelpText().contains("Undo: B" + dot + "Ladder" + dot + "Cutoff"), "Undo names its step on hover: " + undoButton->getHelpText());
        const float before = cutoff->getValue();
        expect(panel->clickForMcp("undo").startsWith("Clicked"), "a click on Undo");
        panel->frameNow();
        expect(std::abs(cutoff->getValue() - before) > 1.0e-4f, "Undo undid the Cutoff");
        expect(board.hintLine().says().contains("Undo: "), "the button names its step too: " + board.hintLine().says());
        expect(redoButton->getHelpText().contains("Redo: B" + dot + "Ladder" + dot + "Cutoff"), "Redo names its step on hover: " + redoButton->getHelpText());
        expect(panel->clickForMcp("redo").startsWith("Clicked"), "a click on Redo");
        panel->frameNow();
        expectWithinAbsoluteError(cutoff->getValue(), before, 1.0e-5f, "Redo did it again");
        while (synth->canUndo())
            (void) synth->undo();
        panel->frameNow();
        expect(! undoButton->isEnabled(), "Undo dim with nothing to undo");
        expect(redoButton->isEnabled(), "Redo lit with steps to redo");
        expect(undoButton->isVisible(), "dim, not hidden");
        expect(panel->clickForMcp("undo").startsWith("Clicked"));
        expect(board.hintLine().says().contains("Nothing to undo"), "a click on it says so: " + board.hintLine().says());
        const auto screen = panel->describeForMcp(true);
        expect(screen.contains("undo: ") && screen.contains("redo: "), "read_screen has the buttons");
        expect(panel->keyPressed(ctrlY));
        panel->frameNow();

        // their picture in both looks: Undo lit, Redo dim
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        while (synth->canRedo())
            (void) synth->redo();
        panel->frameNow();
        expect(undoButton->isEnabled() && ! redoButton->isEnabled(), "Undo lit, Redo dim");
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel->frameNow();
            auto image = board.createComponentSnapshot({ 0, 0, 1280, 47 }, true, 2.0f);
            const auto file = folder.getChildFile(juce::String("panel-undo-redo") + (t == 1 ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            expect(juce::PNGImageFormat().writeImageToStream(image, out));
        }
        board.setSkin(0, true);
        editor.reset();
    }

    UNDO_TEST_APART void learnedChordIsAStep()
    {
        beginTest("E9: a learned chord is an undo step of its own: Ctrl+Z after it leaves the knob turned before it alone");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        juce::AudioBuffer<float> buffer(2, 128);
        auto play = [&](const juce::MidiBuffer& midi)
        {
            buffer.clear();
            auto copy = midi;
            synth->processBlock(buffer, copy);
            synth->flushMappedControllerEventsSync();
        };
        auto* learn = parameterOf(*synth, pv::soundChordParameterId("learn"));
        auto* type = parameterOf(*synth, pv::soundChordParameterId("type"));
        auto* macro = parameterOf(*synth, pv::macroParameterId(2));
        auto* n1 = parameterOf(*synth, pv::soundChordParameterId("n1"));
        expect(learn != nullptr && type != nullptr && macro != nullptr && n1 != nullptr);
        if (learn == nullptr || type == nullptr || macro == nullptr || n1 == nullptr)
            return;
        // 0.29.0: Learn listens on a custom chord only, and writes into it; 0.31.0: with the Chord switched on
        if (auto* chordOn = parameterOf(*synth, pv::soundChordParameterId("on")))
            gestured(*chordOn, 1.0f);
        gestured(*type, type->convertTo0to1(static_cast<float>(coolsynth::synth::v3::chordType::custom1)));
        const auto typeBefore = type->getCurrentValueAsText();
        const float n1Before = n1->getValue();
        gestured(*learn, 1.0f);
        const float macroBefore = macro->getValue();
        gestured(*macro, macroBefore > 0.5f ? 0.1f : 0.9f);
        const float macroTurned = macro->getValue();
        juce::MidiBuffer on, off;
        for (int note : { 60, 64, 67 })
        {
            on.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
            off.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        }
        play(on);
        play(off);
        play({});
        expect(std::abs(n1->getValue() - n1Before) > 1.0e-6f && learn->getValue() < 0.5f, "the chord learned: " + n1->getCurrentValueAsText());
        expectEquals(type->getCurrentValueAsText(), typeBefore, "still Custom 1");
        logMessage("the learned chord's step: " + synth->getUndoLabel());
        expect(synth->undo(), "an undo step");
        expectWithinAbsoluteError(macro->getValue(), macroTurned, 1.0e-5f, "E9: Ctrl+Z after the chord takes the chord back, not the knob");
        expect(learn->getValue() > 0.5f && std::abs(n1->getValue() - n1Before) < 1.0e-6f, "Learn on again, the chord as before");
        expect(synth->undo(), "another");
        expectWithinAbsoluteError(macro->getValue(), macroBefore, 1.0e-5f, "then the knob");
        synth->releaseResources();
    }

    UNDO_TEST_APART void heldDragIsOneStep()
    {
        beginTest("Polish: Ctrl+Z, Ctrl+Y and Ctrl+V while a knob is held wait for the mouse; the drag is one step");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view; read_screen no longer says "the lid open"
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();
        auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob.3"));
        expect(knob != nullptr && knob->parameter() != nullptr, "G1's third knob");
        if (knob == nullptr || knob->parameter() == nullptr)
            return;
        auto* p = knob->parameter();
        auto* other = parameterOf(*synth, pv::macroParameterId(3));
        gestured(*other, other->getValue() > 0.5f ? 0.2f : 0.8f); // a step before the drag, for Ctrl+Z to find
        const auto stepBefore = synth->getUndoLabel();
        const float before = p->getValue();
        const auto at = knob->centre();
        int y = 0;
        auto drag = [&](int moves)
        {
            for (int i = 0; i < moves; ++i)
            {
                y -= 2;
                knob->mouseDrag(mouseOn(*knob, at.translated(0.0f, static_cast<float>(y)), juce::ModifierKeys::leftButtonModifier, true));
            }
        };
        knob->mouseDown(mouseOn(*knob, at, juce::ModifierKeys::leftButtonModifier));
        drag(5);
        expect(synth->gestureHeld(), "the drag holds its gesture");
        const float midway = p->getValue();
        expect(panel->keyPressed(ctrlZ), "Ctrl+Z taken");
        expectWithinAbsoluteError(p->getValue(), midway, 1.0e-6f, "not undone in the middle of the drag");
        expectEquals(synth->getUndoLabel(), stepBefore, "the step before the drag still there");
        expect(board.hintLine().says().contains("Let go of the mouse first"), "the hint line says why: " + board.hintLine().says());
        drag(5);
        expect(panel->keyPressed(ctrlY), "Ctrl+Y taken");
        expect(panel->keyPressed(ctrlV), "Ctrl+V taken, refused too");
        drag(5);
        knob->mouseUp(mouseOn(*knob, at.translated(0.0f, static_cast<float>(y)), {}, true));
        expect(! synth->gestureHeld(), "let go: no gesture open");
        expect(std::abs(p->getValue() - before) > 0.01f, "the knob moved");
        expect(synth->undo(), "one undo");
        expectWithinAbsoluteError(p->getValue(), before, 1.0e-6f, "the whole drag undone in one step");
        expectEquals(synth->getUndoLabel(), stepBefore, "and the step before it is next");
        expect(synth->redo());

        beginTest("Polish: a sound loaded by the host in the middle of a drag keeps every move in a step, none open after");
        knob->mouseDown(mouseOn(*knob, at, juce::ModifierKeys::leftButtonModifier));
        y = 0;
        drag(4);
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Glass Bell")));
        const float loaded = p->getValue();
        drag(4);
        const float dragged = p->getValue();
        knob->mouseUp(mouseOn(*knob, at.translated(0.0f, static_cast<float>(y)), {}, true));
        expect(! synth->gestureHeld(), "no gesture open after the drag");
        expect(std::abs(dragged - loaded) > 1.0e-4f, "the drag went on after the load");
        expect(synth->undo(), "the drag's rest is a step");
        expectWithinAbsoluteError(p->getValue(), loaded, 1.0e-6f, "back to the sound as loaded");
        expect(synth->getUndoLabel().startsWith("Load "), "then the load: " + synth->getUndoLabel());
        expect(synth->redo());

        beginTest("Polish: Ctrl+Tab in the middle of a drag onto an empty layer leaves no gesture open");
        synth->clearLayer(1);
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();
        knob = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob.3"));
        expect(knob != nullptr && knob->parameter() != nullptr);
        if (knob == nullptr || knob->parameter() == nullptr)
            return;
        p = knob->parameter();
        GestureCount count;
        p->addListener(&count);
        const float start = p->getValue();
        knob->mouseDown(mouseOn(*knob, knob->centre(), juce::ModifierKeys::leftButtonModifier));
        y = 0;
        drag(4);
        expect(panel->keyPressed(ctrlTab), "Ctrl+Tab taken");
        panel->frameNow();
        drag(4);
        knob->mouseUp(mouseOn(*knob, knob->centre().translated(0.0f, static_cast<float>(y)), {}, true));
        panel->frameNow();
        expectEquals(count.open, 0, "the host's gesture on the setting is closed");
        expect(! synth->gestureHeld() && ! synth->gestureOpenOn(*p), "and the processor's");
        expect(std::abs(p->getValue() - start) > 1.0e-4f, "the setting moved");
        expect(synth->undo(), "one undo");
        expectWithinAbsoluteError(p->getValue(), start, 1.0e-6f, "the drag undone");
        p->removeListener(&count);
        editor.reset();
    }

    UNDO_TEST_APART void amountDragIsOneGesture()
    {
        beginTest("Polish: an amount drag on a ring, a bar or the Matrix is one host gesture, never one inside another");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& routings = synth->getModRoutings();
        auto& model = synth->getInterfaceModel();
        const int row = routings.add(0, static_cast<int>(sv3::ModSource::lfo1), "pA.p1.p1", 0.25f);
        expect(row >= 0, "a routing on A P1's first setting");
        if (row < 0)
            return;
        auto* amount = parameterOf(*synth, pv::matrixParameterId(pv::Part::a, row + 1, "amount"));
        std::optional<coolsynth::ui::RoutingRow> found;
        for (const auto& r : routings.rows())
            if (r.kind == coolsynth::ui::RoutingRow::Kind::matrix && r.layer == 0 && r.index == row)
                found = r;
        expect(amount != nullptr && found.has_value());
        if (amount == nullptr || ! found.has_value())
            return;
        GestureCount count;
        amount->addListener(&count);
        // the panel's ring, box bar and Matrix bar: beginDrag, setAmount on each move, endDrag
        model.beginDrag(*amount);
        for (float a : { 0.3f, 0.35f, 0.4f })
            routings.setAmount(*found, a);
        model.endDrag(*amount);
        expectEquals(count.begun, 1, "one gesture for the drag");
        expectEquals(count.most, 1, "never one inside another");
        expectEquals(count.open, 0, "closed at the end");
        expect(synth->undo(), "one step");
        expectWithinAbsoluteError(amount->convertFrom0to1(amount->getValue()), 0.25f, 1.0e-4f, "back to where the drag began");
        count = {};
        routings.setAmount(*found, 0.5f); // alone: a gesture of its own
        expectEquals(count.begun, 1, "alone, its own gesture");

        beginTest("Polish: the Matrix's bar dragged with the mouse, one gesture");
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view; read_screen no longer says "the lid open"
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.matrix");
        (void) panel->clickForMcp("matrix.list");
        panel->frameNow();
        juce::Component* bar = nullptr;
        auto& matrix = panel->board().matrix();
        for (int n = 1; n <= 48 && bar == nullptr; ++n)
            if (auto* c = panel->board().map().find("matrix.row." + juce::String(n) + ".amount"); c != nullptr && c->isVisible() && c->getWidth() > 0)
                if (const int line = matrix.lineAt(n - 1); line >= 0 && line < static_cast<int>(matrix.lines().size()))
                    if (const auto& r = matrix.lines()[static_cast<std::size_t>(line)].row;
                        r.kind == coolsynth::ui::RoutingRow::Kind::matrix && r.layer == 0 && r.index == row)
                        bar = c;
        expect(bar != nullptr, "a row's amount bar on the Matrix");
        if (bar != nullptr)
        {
            count = {};
            const juce::Point<float> middle { bar->getWidth() * 0.5f, bar->getHeight() * 0.5f };
            bar->mouseDown(mouseOn(*bar, middle, juce::ModifierKeys::leftButtonModifier));
            for (int i = 1; i <= 4; ++i)
                bar->mouseDrag(mouseOn(*bar, middle.translated(3.0f * static_cast<float>(i), 0.0f), juce::ModifierKeys::leftButtonModifier, true));
            bar->mouseUp(mouseOn(*bar, middle.translated(12.0f, 0.0f), {}, true));
            logMessage("the Matrix bar's drag: " + juce::String(count.begun) + " gestures begun, at most " + juce::String(count.most) + " open");
            expectEquals(count.begun, 1, "one gesture for the drag");
            expect(count.most <= 1, "never one inside another on the dragged row's amount");
            expectEquals(count.open, 0, "closed at the end");
        }
        amount->removeListener(&count);
        editor.reset();
    }

    UNDO_TEST_APART void undoneFileKeepsItsLevelling()
    {
        beginTest("Polish: a second file chosen while the first is measured, then Ctrl+Z: the first comes back levelled");
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth undo levelling test");
        (void) root.deleteRecursively();
        const auto user = root.getChildFile("User");
        user.createDirectory();
        coolsynth::synth::v3::UserLibrary::instance().setFolder(user);
        coolsynth::samples::Leveller::forgetKeptForTesting();
        writeSine(user.getChildFile("Quiet.wav"), 0.05);
        writeSine(user.getChildFile("Loud.wav"), 0.4);
        const auto quietGain = coolsynth::samples::Leveller::measureKept(user.getChildFile("Quiet.wav"), coolsynth::samples::Form::sample).gainDb;
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->getInterfaceModel().setSlotType(0, 0, 0, typeIndexOf(*synth, "pA.g1.type", "Sample"));
            synth->performUndoableEdit("Sample A G1", [&] { synth->setUserFile(0, 1, "Quiet.wav"); });
            expectEquals(synth->getUserFileGain(0, 1), 0.0f, "measured in the background: no gain yet");
            synth->performUndoableEdit("Sample A G1", [&] { synth->setUserFile(0, 1, "Loud.wav"); });
            synth->levelUserFilesNow();
            expect(synth->getUserFileGain(0, 1) != 0.0f, "the second file levelled");
            expect(synth->undo(), "Ctrl+Z");
            expectEquals(synth->getUserFile(0, 1), juce::String("Quiet.wav"), "the first file back");
            synth->levelUserFilesNow();
            expectWithinAbsoluteError(synth->getUserFileGain(0, 1), quietGain, 0.01f, "with its own levelling");
        }
        coolsynth::synth::v3::UserLibrary::instance().setFolder(juce::File());
        coolsynth::samples::Leveller::forgetKeptForTesting();
        (void) root.deleteRecursively();
    }

    void runTest() override
    {
        undoIsSeen();
        learnedChordIsAStep();
        heldDragIsOneStep();
        amountDragIsOneGesture();
        undoneFileKeepsItsLevelling();
    }
};

static EditingUndoTests editingUndoTests;
