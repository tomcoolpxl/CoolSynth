// 0.9.5's third bundle: the Pitch and Mod wheels following a hardware wheel (TODO 41). The test was run before its
// piece was built and seen failing. Group "Interface"; the processor on the heap (MSVC Debug frames).

#include <memory>

#include "plugin/SynthAudioProcessor.h"

class WheelStripsTests final : public juce::UnitTest
{
public:
    WheelStripsTests() : juce::UnitTest("Wheels (0.9.5): the Pitch and Mod strips follow a hardware wheel", "Interface") {}

    void runTest() override
    {
        beginTest("A keyboard's bend and mod wheel are heard; the editor's own wheel moves are not counted as theirs");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        juce::AudioBuffer<float> buffer(2, 128);
        const auto play = [&](const juce::MidiMessage& m)
        {
            juce::MidiBuffer midi;
            midi.addEvent(m, 0);
            buffer.clear();
            synth->processBlock(buffer, midi);
        };
        play(juce::MidiMessage::pitchWheel(1, 16383));
        expectEquals(synth->wheelsHeard().bend, 16383, "bent up all the way");
        play(juce::MidiMessage::controllerEvent(1, 1, 64));
        expectEquals(synth->wheelsHeard().mod, 64, "the mod wheel half way");
        play(juce::MidiMessage::pitchWheel(1, 8192));
        expectEquals(synth->wheelsHeard().bend, 8192, "back at rest");
        const auto before = synth->wheelsHeard();
        (void) synth->pushPanelMidi(juce::MidiMessage::controllerEvent(1, 1, 32)); // the editor's own move
        juce::MidiBuffer none;
        buffer.clear();
        synth->processBlock(buffer, none); // the editor's message played: not heard back as a wheel
        expectEquals(synth->wheelsHeard().mod, 64, "the editor's own move is not heard as the keyboard's");
        expectEquals(static_cast<int>(synth->wheelsHeard().mods), static_cast<int>(before.mods), "nor counted");
    }
};

static WheelStripsTests wheelStripsTests;
