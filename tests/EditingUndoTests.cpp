// The editing review's bundle 3 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md): undo steps. Each
// step is named by its layer and slot; a learned chord is a step of its own. With them three polish points: a held
// drag is one step whatever arrives during it and is never left open; an amount drag is one host gesture; an undone
// file comes back with its own levelling.
// Group "Interface". The processors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/UserFileLevel.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/UserLibrary.h"

#if JUCE_MSVC
 #define UNDO_TEST_APART __declspec(noinline)
#else
 #define UNDO_TEST_APART
#endif

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;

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
    EditingUndoTests() : juce::UnitTest("Editing (WP15 bundle 3): undo steps named, the learned chord, held drags", "Interface") {}

    UNDO_TEST_APART void undoIsNamed()
    {
        beginTest("E9: an undo step is named by its layer, its slot and its setting; undo and redo do it");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& model = synth->getInterfaceModel();
        const int ladder = typeIndexOf(*synth, "pB.p1.type", "Ladder");
        model.setSlotType(1, 1, 0, ladder);
        auto* cutoff = parameterOf(*synth, "pB.p1.p1");
        expect(cutoff != nullptr);
        if (cutoff == nullptr)
            return;
        const float before = cutoff->getValue();
        gestured(*cutoff, before > 0.5f ? 0.2f : 0.8f);
        const float turned = cutoff->getValue();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // 0.11.0 (WP34 bundle 3): the slot by its name, "B · Ladder · Cutoff", not "B · P1 Ladder · Cutoff"
        expectEquals(synth->getUndoLabel(), "B" + dot + "Ladder" + dot + "Cutoff", "E9: the step's own name");
        expect(synth->undo(), "an undo");
        expectWithinAbsoluteError(cutoff->getValue(), before, 1.0e-5f, "undo undid the Cutoff");
        expect(synth->redo(), "a redo");
        expectWithinAbsoluteError(cutoff->getValue(), turned, 1.0e-5f, "redo did it again");
        while (synth->canUndo())
            (void) synth->undo();
        expect(! synth->undo(), "nothing left to undo");
        expect(synth->canRedo(), "steps to redo");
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
        beginTest("Polish: undo and redo while a setting is held wait for the drag's end; the drag is one step");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& model = synth->getInterfaceModel();
        auto* p = parameterOf(*synth, "pA.g1.p3");
        expect(p != nullptr, "G1's third setting");
        if (p == nullptr)
            return;
        auto* other = parameterOf(*synth, pv::macroParameterId(3));
        gestured(*other, other->getValue() > 0.5f ? 0.2f : 0.8f); // a step before the drag, for Ctrl+Z to find
        const auto stepBefore = synth->getUndoLabel();
        const float before = p->getValue();
        float sign = before > 0.5f ? -1.0f : 1.0f;
        float at = before;
        auto drag = [&](int moves)
        {
            for (int i = 0; i < moves; ++i)
            {
                at += sign * 0.03f;
                model.dragTo(*p, at);
            }
        };
        model.beginDrag(*p);
        drag(5);
        expect(synth->gestureHeld(), "the drag holds its gesture");
        const float midway = p->getValue();
        expect(! synth->undo(), "undo refused");
        expectWithinAbsoluteError(p->getValue(), midway, 1.0e-6f, "not undone in the middle of the drag");
        expectEquals(synth->getUndoLabel(), stepBefore, "the step before the drag still there");
        drag(5);
        expect(! synth->redo(), "redo refused too");
        drag(5);
        model.endDrag(*p);
        expect(! synth->gestureHeld(), "let go: no gesture open");
        expect(std::abs(p->getValue() - before) > 0.01f, "the setting moved");
        expect(synth->undo(), "one undo");
        expectWithinAbsoluteError(p->getValue(), before, 1.0e-6f, "the whole drag undone in one step");
        expectEquals(synth->getUndoLabel(), stepBefore, "and the step before it is next");
        expect(synth->redo());

        beginTest("Polish: a sound loaded by the host in the middle of a drag keeps every move in a step, none open after");
        model.beginDrag(*p);
        at = p->getValue();
        sign = at > 0.5f ? -1.0f : 1.0f;
        drag(4);
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Glass Bell")));
        const float loaded = p->getValue();
        at = loaded;
        sign = loaded > 0.5f ? -1.0f : 1.0f;
        drag(4);
        const float dragged = p->getValue();
        model.endDrag(*p);
        expect(! synth->gestureHeld(), "no gesture open after the drag");
        expect(std::abs(dragged - loaded) > 1.0e-4f, "the drag went on after the load");
        expect(synth->undo(), "the drag's rest is a step");
        expectWithinAbsoluteError(p->getValue(), loaded, 1.0e-6f, "back to the sound as loaded");
        expect(synth->getUndoLabel().startsWith("Load "), "then the load: " + synth->getUndoLabel());
        expect(synth->redo());
    }

    UNDO_TEST_APART void amountDragIsOneGesture()
    {
        beginTest("Polish: an amount drag is one host gesture, never one inside another");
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
        // an editor's amount drag: beginDrag, setAmount on each move, endDrag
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
        amount->removeListener(&count);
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
        undoIsNamed();
        learnedChordIsAStep();
        heldDragIsOneStep();
        amountDragIsOneGesture();
        undoneFileKeepsItsLevelling();
    }
};

static EditingUndoTests editingUndoTests;
