// The processor's live state (D375, WP02): the windows counted, the engine's tap wanted only while one shows, and a
// record read once per block. The processor lives on the heap (MSVC Debug stack frames).

#include <memory>

#include <juce_core/juce_core.h>

#include "plugin/SynthAudioProcessor.h"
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
    }
};

static LiveStateTests liveStateTests;
