// 0.9.5's third bundle: Save in the top bar and Ctrl+S (K12), the Pitch and Mod strips following a hardware wheel
// (TODO 41). Each test was run before its piece was built and seen failing. Group "Interface"; one UnitTest class
// each, the processors and editors on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

namespace
{
    int soundNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }
}

class SaveCapTests final : public juce::UnitTest
{
public:
    SaveCapTests() : juce::UnitTest("Save (0.9.5): a Save cap in the top bar and Ctrl+S open Save sound (K12)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Ctrl+S in the app opens the same box; in a host the host keeps Ctrl+S (its project's save)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        synth->loadSound(soundNamed("Quill Tines"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        panel->frameNow();
        auto* save = board.map().find("play.save");
        expect(save != nullptr);
        if (save == nullptr)
            return;
        for (auto* any : synth->getParameters()) // a layer A setting moved: the sound reads (edited)
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(any); p != nullptr && p->getParameterID().startsWith("pA.g1."))
            {
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.2f : 0.8f);
                break;
            }
        panel->frameNow();
        expect(editor->keyPressed(juce::KeyPress('s', juce::ModifierKeys::commandModifier, 0)), "Ctrl+S taken");
        expect(board.saveSound().showing(), "the box open");
        board.saveSound().hide();
        panel->inHostForTesting = true;
        expect(! editor->keyPressed(juce::KeyPress('s', juce::ModifierKeys::commandModifier, 0)), "a host's Ctrl+S left to it");
        expect(! board.saveSound().showing());
        expect(save->isVisible(), "SAVE shown in a host too");
        panel->inHostForTesting = false;
    }
};

static SaveCapTests saveCapTests;

class WheelStripsTests final : public juce::UnitTest
{
public:
    WheelStripsTests() : juce::UnitTest("Wheels (0.9.5): the Pitch and Mod strips follow a hardware wheel", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A keyboard's bend and mod wheel move the strips; the strips' own moves are not sent back to them");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& keys = panel->board().keysRow();
        juce::AudioBuffer<float> buffer(2, 128);
        const auto play = [&](const juce::MidiMessage& m)
        {
            juce::MidiBuffer midi;
            midi.addEvent(m, 0);
            buffer.clear();
            synth->processBlock(buffer, midi);
            panel->frameNow();
        };
        play(juce::MidiMessage::pitchWheel(1, 16383));
        expectWithinAbsoluteError(keys.pitchStrip().value(), 1.0f, 0.001f, "bent up all the way");
        play(juce::MidiMessage::controllerEvent(1, 1, 64));
        expectWithinAbsoluteError(keys.modStrip().value(), 64.0f / 127.0f, 0.005f, "the mod wheel half way");
        play(juce::MidiMessage::pitchWheel(1, 8192));
        expectWithinAbsoluteError(keys.pitchStrip().value(), 0.0f, 0.001f, "back at rest");
        juce::String said;
        (void) keys.modStrip().setFromOutside(0.25f, said); // the panel's own move
        juce::AudioBuffer<float> empty(2, 128);
        juce::MidiBuffer none;
        synth->processBlock(empty, none); // the panel's message played: not heard back as a wheel
        panel->frameNow();
        expectWithinAbsoluteError(keys.modStrip().value(), 0.25f, 0.001f, "the strip's own move stays");
    }
};

static WheelStripsTests wheelStripsTests;
