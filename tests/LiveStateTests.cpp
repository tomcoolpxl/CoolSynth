// The processor's live state (D375, WP02): the windows counted, the engine's tap wanted only while one shows, and a
// record read once per block. The processor lives on the heap (MSVC Debug stack frames).

#include <memory>

#include <juce_core/juce_core.h>

#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/LiveTap.h"

class LiveStateTests final : public juce::UnitTest
{
public:
    LiveStateTests() : juce::UnitTest("Live state", "Interface") {}

    void runTest() override
    {
        beginTest("wanted_follows_the_count_of_windows_and_a_read_is_new_once_per_block");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            constexpr int block = 256;
            synth->prepareToPlay(48000.0, block);
            auto& live = synth->getLiveState();
            auto frame = std::make_unique<coolsynth::synth::v3::LiveFrame>();
            juce::AudioBuffer<float> buffer(2, block);
            juce::MidiBuffer midi;
            const auto play = [&](bool key)
            {
                midi.clear();
                if (key)
                    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                buffer.clear();
                synth->processBlock(buffer, midi);
            };

            expect(! live.wanted(), "no window: not wanted");
            play(true);
            expect(! live.read(*frame), "not wanted: nothing published");

            live.windowShown();
            expect(live.wanted(), "one window");
            live.windowShown();
            live.windowHidden();
            expect(live.wanted(), "two shown, one hidden: still wanted");

            play(false);
            expect(live.read(*frame), "a block: a new record");
            expect(frame->layers[0].voices + frame->layers[1].voices > 0, "the key held sounds in the record");
            // The main output's peak, after the engine's sum and soft clip (D382), comes through too.
            expect(frame->outputPeakLeft > 0.0f && frame->outputPeakLeft <= 1.0f, "the output's peak");
            expect(! live.read(*frame), "no new block: none newer");
            expect(! live.read(*frame), "and again none newer");
            play(false);
            expect(live.read(*frame), "the next block: a new record");

            live.windowHidden();
            expect(! live.wanted(), "the last window hidden");
            live.windowHidden();
            expect(! live.wanted(), "hidden once more: the count stays at zero");
            live.windowShown();
            expect(live.wanted(), "and one shown is counted again");
            live.windowHidden();
            play(false);
            expect(! live.read(*frame), "not wanted: nothing new");
            synth->releaseResources();
        }

        beginTest("the_scope_shows_while_the_sound_is_heard_folded_dusks_tail");
        {
            // D563: the user, on Folded Dusk: the scope stops seconds before the echo of the last note. Per view, the time
            // the scope last showed a wave, against the time the output last rose above -60 dB.
            int program = -1;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == "Folded Dusk")
                    program = i;
            expect(program >= 0, "Folded Dusk is a factory sound");
            for (const int code : { -1, 48, 7, 8, 9, 10, 11, 12, 32, 33, 34, 35, 36, 37 })
            {
                auto synth = std::make_unique<SynthAudioProcessor>();
                constexpr int block = 256;
                constexpr double rate = 48000.0;
                synth->prepareToPlay(rate, block);
                synth->setCurrentProgram(program);
                auto& live = synth->getLiveState();
                live.windowShown();
                live.askScope(code, 0);
                auto frame = std::make_unique<coolsynth::synth::v3::LiveFrame>();
                juce::AudioBuffer<float> buffer(2, block);
                juce::MidiBuffer midi;
                double lastHeard = 0.0, lastShown = 0.0;
                const int blocks = static_cast<int>(12.0 * rate / block);
                for (int b = 0; b < blocks; ++b)
                {
                    midi.clear();
                    if (b == 0)
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                    if (b == static_cast<int>(rate / block))
                        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                    buffer.clear();
                    synth->processBlock(buffer, midi);
                    const double t = (b + 1) * block / rate;
                    if (buffer.getMagnitude(0, block) > 0.001f)
                        lastHeard = t;
                    if (live.read(*frame))
                    {
                        const auto& s = frame->scope;
                        bool any = false;
                        for (const auto v : s.minMax)
                            any = any || v != 0;
                        if (! (s.who == 0 || (s.note < 0 && ! any)))
                            lastShown = t;
                    }
                }
                logMessage("scope code " + juce::String(code) + ": sound heard until " + juce::String(lastHeard, 2)
                           + " s, the scope shows until " + juce::String(lastShown, 2) + " s");
                if (code == -1 || code == 48)
                    expect(lastShown >= lastHeard - 0.25, "the scope shows while the sound is heard, code " + juce::String(code));
                live.windowHidden();
                synth->releaseResources();
            }
        }
    }
};

static LiveStateTests liveStateTests;
