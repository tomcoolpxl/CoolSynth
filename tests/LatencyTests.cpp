// From a key going down to the first sample of sound (docs/design/LATENCY.md, "The measurement to build"): each path a
// note takes into CoolSynth, measured as the first output sample above -80 dBFS after a note sent at a known sample.

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Part.h"
#include "synth/v3/Voice.h"

namespace
{
    constexpr float kHeard = 1.0e-4f; // -80 dBFS

    /** Waits `ms` by the high-resolution clock, yielding meanwhile (0.25.1): Thread::sleep(1) lasts a whole timer step on
        Windows, 15.6 ms by default, longer than a block, and JUCE's MIDI collector then squeezes a message's place. */
    void waitMs(double ms)
    {
        const double until = juce::Time::getMillisecondCounterHiRes() + ms;
        while (juce::Time::getMillisecondCounterHiRes() < until)
            juce::Thread::yield();
    }

    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** The common rig: a processor at a rate and a block, a plain saw (Basic Saw with its amplifier's attack at its
        least), its output kept as it is rendered. */
    struct Rig
    {
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        double rate;
        int block;
        juce::AudioBuffer<float> buffer;
        std::vector<float> out; // the larger magnitude of left and right, sample by sample
        juce::MidiBuffer midi;

        Rig(double sampleRate, int blockSize, const juce::String& sound = "Basic Saw", bool high = false)
            : rate(sampleRate), block(blockSize), buffer(2, blockSize)
        {
            synth->setHighQuality(high); // 0.27.0's Quality, before the prepare
            synth->setPlayConfigDetails(0, 2, rate, block);
            synth->prepareToPlay(rate, block);
            synth->ignoreLoadForTesting(true);
            synth->setCurrentProgram(presetNamed(sound));
            plainAttack();
        }

        void set(const juce::String& id, const juce::String& text)
        {
            auto* p = synth->getValueTreeState().getParameter(id);
            p->setValueNotifyingHost(p->getValueForText(text));
        }
        void setNormalised(const juce::String& id, float value) { synth->getValueTreeState().getParameter(id)->setValueNotifyingHost(value); }
        void plainAttack()
        {
            setNormalised("pA.env1.attack", 0.0f);
            setNormalised("pA.env1.delay", 0.0f);
        }

        void render(int blocks = 1)
        {
            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                synth->processBlock(buffer, midi);
                midi.clear();
                for (int i = 0; i < block; ++i)
                    out.push_back(std::max(std::abs(buffer.getSample(0, i)), std::abs(buffer.getSample(1, i))));
            }
        }

        /** Silence and a defined start: every voice and tail gone, the output kept so far forgotten. */
        void restart()
        {
            synth->reset();
            out.clear();
        }

        /** The first sample at or after `from` that is heard, or -1. */
        [[nodiscard]] long long onsetFrom(long long from) const
        {
            for (auto i = static_cast<std::size_t>(std::max(0ll, from)); i < out.size(); ++i)
                if (out[i] > kHeard)
                    return static_cast<long long>(i);
            return -1;
        }

        /** A note at `offset` of the next block, three silent blocks first; the delay from it to the sound, in samples. */
        long long delayOfNoteAt(int offset, int note = 60, int blocksAfter = 8, bool fromRest = true)
        {
            if (fromRest)
            {
                restart();
                render(3);
            }
            const long long sent = static_cast<long long>(out.size()) + offset;
            midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), offset);
            render(1 + blocksAfter);
            const auto onset = onsetFrom(fromRest ? 0 : sent);
            return onset < 0 ? 1000000 : onset - sent;
        }

        /** The first sample at or after `from` that is not silent at all, or -1. */
        [[nodiscard]] long long soundFrom(long long from) const
        {
            for (auto i = static_cast<std::size_t>(std::max(0ll, from)); i < out.size(); ++i)
                if (out[i] != 0.0f)
                    return static_cast<long long>(i);
            return -1;
        }

        [[nodiscard]] juce::String ms(long long samples) const { return juce::String(1000.0 * static_cast<double>(samples) / rate, 3) + " ms"; }
    };

    /** The delay a host hears from a key to the saw, in its samples, fractional (D423). At the host's own rate nothing
        filters the path: the first sample that is not silent. Below 70 kHz the voices render at twice the rate, as a
        host at that rate plays them, and the decimator shifts them: the shift that lines this rate's first 32 samples
        up with that render's, fitted to a hundredth of a voice sample. The -80 dB onset falls on the attack's rise
        and so moves with the rate. */
    double heardDelay(double rate, int block, bool high = false)
    {
        // 0.27.0: at Quality High the voices run at four times a rate under 70 kHz (twice under 140 kHz), two half-band
        // stages bringing them down; the render at that rate is at Standard, where it plays the voices at its own rate
        const int factor = coolsynth::synth::v3::Part::oversampleFor(rate, high);
        const long long sent = 4ll * block - 1; // the key at the last sample of the fourth block
        auto voices = std::make_unique<Rig>(factor * rate, block);
        voices->delayOfNoteAt(block - 1);
        const auto first = static_cast<double>(voices->soundFrom(sent) - sent);
        if (factor == 1)
            return first;
        auto rig = std::make_unique<Rig>(rate, block, "Basic Saw", high);
        rig->delayOfNoteAt(block - 1);
        const auto voice = [&](double t) // the voices' output, t voice samples after the key
        {
            if (t < 0.0)
                return 0.0;
            const auto i = static_cast<std::size_t>(sent + static_cast<long long>(t));
            const double f = t - std::floor(t);
            return (1.0 - f) * voices->out[i] + f * voices->out[i + 1];
        };
        double shift = 0.0, least = 1.0e30;
        for (int s = 0; s <= 400 * factor; ++s)
        {
            double error = 0.0;
            for (int k = 0; k < 32; ++k)
            {
                const double d = rig->out[static_cast<std::size_t>(sent + k)] - voice(static_cast<double>(factor * k) - 0.01 * s);
                error += d * d;
            }
            if (error < least)
            {
                least = error;
                shift = 0.01 * s;
            }
        }
        return (first + shift) / static_cast<double>(factor);
    }

    /** A host's play head at a tempo, playing or stopped, at a song position the test moves on. */
    struct Host final : juce::AudioPlayHead
    {
        double bpm = 120.0;
        bool playing = true;
        double ppq = 0.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo position;
            position.setBpm(bpm);
            position.setIsPlaying(playing);
            position.setPpqPosition(ppq);
            return position;
        }
    };

    /** The app's audio device, for JUCE's player: a rate, a block, two outputs. */
    struct FakeDevice final : juce::AudioIODevice
    {
        FakeDevice(double r, int n) : juce::AudioIODevice("Latency test", "Test"), rate(r), size(n) {}
        juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { rate }; }
        juce::Array<int> getAvailableBufferSizes() override { return { size }; }
        int getDefaultBufferSize() override { return size; }
        juce::String open(const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
        void close() override {}
        bool isOpen() override { return true; }
        void start(juce::AudioIODeviceCallback*) override {}
        void stop() override {}
        bool isPlaying() override { return true; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return size; }
        double getCurrentSampleRate() override { return rate; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override { return juce::BigInteger(3); }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
        double rate;
        int size;
    };
}

class LatencyTests final : public juce::UnitTest
{
public:
    LatencyTests() : juce::UnitTest("Latency", "Audio") {}

    void runTest() override
    {
        // 0.27.0: at both Quality steps, each with its own reported latency
        for (const bool high : { false, true })
        {
        beginTest(juce::String("the_hosts_path_is_sample_accurate_and_adds_only_the_reported_latency") + (high ? " (Quality High)" : ""));
        for (const double rate : { 44100.0, 48000.0, 88200.0, 96000.0 })
            for (const int block : { 64, 128, 256, 512 })
            {
                auto rig = std::make_unique<Rig>(rate, block, "Basic Saw", high);
                const int expected = rig->synth->getLatencySamples();
                if (block == 128)
                {
                    const double heard = heardDelay(rate, block, high);
                    logMessage(juce::String(rate, 0) + " Hz" + (high ? ", High" : "") + ": heard after " + juce::String(heard, 2) + " samples, reported "
                               + juce::String(expected));
                    expectEquals(expected, juce::roundToInt(heard), "the reported latency is the heard one to the nearest sample at " + juce::String(rate));
                }
                std::vector<long long> delays;
                for (const int offset : { 0, 1, block / 2, block - 1 })
                    delays.push_back(rig->delayOfNoteAt(offset));
                // 0.27.0: at High and 96 kHz (the voices at 192 kHz) the saw's first -80 dB sample is 4, two after the
                // reported 2, which the heard delay above confirms (2.23): the onset's own sample, not the latency
                const int slack = high ? 2 : 1;
                const auto [low, high] = std::minmax_element(delays.begin(), delays.end());
                juce::String text;
                for (const auto d : delays)
                    text << d << " ";
                logMessage(juce::String(rate, 0) + " Hz, " + juce::String(block) + " samples: -80 dB onsets at offsets 0, 1, n/2, n-1: " + text
                           + "(reported " + juce::String(expected) + ", " + rig->ms(*high) + ")");
                expect(*high - *low <= 1, "sample-accurate: the same delay at every offset");
                expect(*low >= 0 && *high <= expected + slack, "no more than the reported latency");
                expect(std::abs(*high - expected) <= slack, "the saw's measured delay within a sample of the reported one");

                if (rate == 48000.0)
                {
                    // A Drive at full mix: its 2x shaper's filters, not reported (LATENCY.md).
                    rig->set("pA.i1.type", "Drive");
                    rig->setNormalised("pA.i1.p2", 1.0f); // its Mix
                    const auto drive = rig->delayOfNoteAt(37);
                    logMessage("  with a Drive insert at full mix: " + juce::String(drive) + " samples");
                    expect(drive <= expected + 4, "a Drive adds at most four samples");
                }
            }
        }

        beginTest("every_generator_type_starts_within_its_limit");
        {
            namespace sv3 = coolsynth::synth::v3;
            auto rig = std::make_unique<Rig>(48000.0, 128);
            const int expected = rig->synth->getLatencySamples();
            auto& state = rig->synth->getValueTreeState();
            for (int type = 1; type < sv3::GeneratorSlot::typeCount; ++type)
            {
                if (coolsynth::parameters::v3::isRetiredSourceType(type))
                    continue; // the sources that left in 0.21.0 (D590) play nothing
                const auto& d = sv3::GeneratorSlot::descriptorFor(type);
                rig->restart();
                rig->set("pA.g1.type", d.name);
                for (int i = 1; i <= coolsynth::parameters::v3::genericParameterCount; ++i)
                    if (auto* p = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(state.getParameter("pA.g1.p" + juce::String(i))))
                        p->setValueNotifyingHost(p->currentTypeDefault());
                rig->set("pA.play.mode", "Poly");
                const int note = 60;
                const auto delay = rig->delayOfNoteAt(37, note, 40);
                // The time to a tenth of the first 50 ms's peak, from the note.
                const long long sent = 3 * 128 + 37;
                float peak = 0.0f;
                for (long long i = sent; i < std::min<long long>(sent + 2400, static_cast<long long>(rig->out.size())); ++i)
                    peak = std::max(peak, rig->out[static_cast<std::size_t>(i)]);
                long long tenth = -1;
                for (long long i = sent; tenth < 0 && i < static_cast<long long>(rig->out.size()); ++i)
                    if (rig->out[static_cast<std::size_t>(i)] >= 0.1f * peak && peak > 0.0f)
                        tenth = i - sent;
                // Grain: a note's cloud starts full, rising over 5 ms (0.9.4, TODO 58); its first grain alone took
                // 10.7 ms to a tenth (D423).
                const bool shaped = type == sv3::generatorType::string || type == sv3::generatorType::modal
                                    || type == sv3::generatorType::grain;
                logMessage(juce::String(d.name) + ": first sound after " + juce::String(delay) + " samples, a tenth of its first 50 ms's peak after "
                           + juce::String(tenth) + " (" + rig->ms(tenth) + ")");
                // Its first sample that is not silent (D423): the -80 dB onset falls on the attack's rise, a sample
                // either way of it.
                const auto first = rig->soundFrom(sent) - sent;
                logMessage("  its first sample that is not silent: " + juce::String(first));
                if (shaped)
                    expect(tenth >= 0 && tenth < 3 * 48, juce::String(d.name) + ": a tenth of its peak in under 3 ms");
                else
                    expect(first >= 0 && first <= expected + 1, juce::String(d.name) + ": sounds within the reported latency and a sample");
            }
        }

        beginTest("a_sampled_instrument_starts_within_a_millisecond_more");
        {
            // The test's stand-in library: this checks the code; the installed recordings' own leading silence would
            // need the same case with them (log only, LATENCY.md).
            auto rig = std::make_unique<Rig>(48000.0, 128, "Grand Piano");
            rig->plainAttack();
            const bool loaded = rig->synth->loadSampledInstrumentsNow();
            const int expected = rig->synth->getLatencySamples();
            const auto delay = rig->delayOfNoteAt(37, 60, 40);
            logMessage(juce::String("Grand Piano (") + (loaded ? "loaded" : "not in the stand-in library") + "): " + juce::String(delay) + " samples, "
                       + rig->ms(delay));
            expect(delay <= expected + 48, "within the reported latency and 1 ms");
        }

        beginTest("an_earlier_sound_fading_on_several_cores_or_one_changes_nothing");
        {
            std::vector<float> outputs[2];
            long long delays[2] {};
            for (const bool multiCore : { true, false })
            {
                auto rig = std::make_unique<Rig>(48000.0, 128);
                rig->synth->setMultiCore(multiCore);
                rig->set("pA.env1.release", "4000");
                rig->midi.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(100)), 0);
                rig->render(20);
                rig->synth->setCurrentProgram(presetNamed("Basic FM")); // the first fades out over 10 ms beside the new (0.10.4)
                rig->plainAttack();
                rig->render(1);
                const long long sent = static_cast<long long>(rig->out.size()) + 37;
                const auto before = rig->out.size();
                rig->midi.addEvent(juce::MidiMessage::noteOn(1, 72, static_cast<juce::uint8>(100)), 37);
                rig->render(1);
                expect(rig->synth->engineForTesting().earlierSoundsRinging() >= 1, "two units render");
                rig->render(19);
                // The new note's onset: the first sample after it that parts from the earlier sound ringing alone.
                auto alone = std::make_unique<Rig>(48000.0, 128);
                alone->synth->setMultiCore(multiCore);
                alone->set("pA.env1.release", "4000");
                alone->midi.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(100)), 0);
                alone->render(20);
                alone->synth->setCurrentProgram(presetNamed("Basic FM"));
                alone->plainAttack();
                alone->render(21);
                long long onset = -1;
                for (auto i = static_cast<std::size_t>(sent); onset < 0 && i < rig->out.size(); ++i)
                    if (std::abs(rig->out[i] - alone->out[i]) > kHeard)
                        onset = static_cast<long long>(i);
                delays[multiCore ? 1 : 0] = onset - sent;
                outputs[multiCore ? 1 : 0].assign(rig->out.begin() + static_cast<std::ptrdiff_t>(before), rig->out.end());
            }
            int differ = 0;
            for (std::size_t i = 0; i < std::min(outputs[0].size(), outputs[1].size()); ++i)
                differ += outputs[0][i] != outputs[1][i] ? 1 : 0;
            logMessage("an earlier sound fading: the new note after " + juce::String(delays[1]) + " samples on several cores, "
                       + juce::String(delays[0]) + " on one; " + juce::String(differ) + " samples differ");
            expectEquals(delays[0], delays[1], "the same onset");
            expect(delays[0] >= 0 && delays[0] <= 4, "within the reported latency and a sample");
            expectEquals(differ, 0, "bit for bit the same");
        }

        beginTest("the_apps_midi_input_sounds_in_the_first_block_after_it_arrives");
        {
            constexpr double rate = 48000.0;
            constexpr int block = 256;
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->ignoreLoadForTesting(true);
            synth->setCurrentProgram(presetNamed("Basic Saw"));
            synth->getValueTreeState().getParameter("pA.env1.attack")->setValueNotifyingHost(0.0f);
            juce::AudioProcessorPlayer player;
            player.setProcessor(synth.get());
            FakeDevice device(rate, block);
            player.audioDeviceAboutToStart(&device);
            const int expected = synth->getLatencySamples();
            juce::AudioBuffer<float> outputs(2, block);
            std::vector<float> out;
            std::vector<double> callbackStart, callbackEnd;
            const auto callback = [&]
            {
                outputs.clear();
                callbackStart.push_back(juce::Time::getMillisecondCounterHiRes());
                player.audioDeviceIOCallbackWithContext(nullptr, 0, outputs.getArrayOfWritePointers(), 2, block, {});
                callbackEnd.push_back(juce::Time::getMillisecondCounterHiRes());
                for (int i = 0; i < block; ++i)
                    out.push_back(std::max(std::abs(outputs.getSample(0, i)), std::abs(outputs.getSample(1, i))));
            };
            // waits of 1 ms by the clock, never a sleep (0.25.1): a sleep on Windows' 16 ms timer step left more than a
            // block between two callbacks, the collector squeezed the message's place and the check read "one block late"
            for (int b = 0; b < 4; ++b)
            {
                callback();
                waitMs(1.0);
            }
            const double queued = juce::Time::getMillisecondCounterHiRes();
            player.getMidiMessageCollector().addMessageToQueue(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)).withTimeStamp(queued * 0.001));
            waitMs(1.0);
            const auto next = callbackStart.size();
            for (int b = 0; b < 8; ++b)
                callback();
            player.audioDeviceStopped();
            player.setProcessor(nullptr);

            long long onset = -1;
            for (std::size_t i = 0; onset < 0 && i < out.size(); ++i)
                if (out[i] > kHeard)
                    onset = static_cast<long long>(i);
            const long long blockStart = static_cast<long long>(next) * block;
            // Its place in that block: the time from the message to the callback, back from the block's end (JUCE's
            // collector), give or take a sample for the clock read inside the callback.
            const auto since = [&](double ms) { return static_cast<long long>(std::floor(ms * rate / 1000.0)); };
            const long long lowest = std::max(0ll, block - since(callbackEnd[next] - queued) - 1);
            const long long highest = std::min<long long>(block - 1, block - since(callbackStart[next] - queued) + 1);
            logMessage("queued " + juce::String(callbackStart[next] - queued, 3) + " ms before its callback: onset at " + juce::String(onset - blockStart)
                       + " in that block, the collector's place " + juce::String(lowest) + " to " + juce::String(highest) + " plus " + juce::String(expected));
            expect(onset >= blockStart && onset < blockStart + block, "in the first block after it arrived");
            expect(onset - blockStart >= lowest && onset - blockStart <= highest + expected + 1, "at its place in the block, one block late");
        }

        beginTest("the_minilabs_queue_places_a_key_one_block_after_it_arrived");
        {
            auto rig = std::make_unique<Rig>(48000.0, 512);
            const int expected = rig->synth->getLatencySamples();
            rig->restart();
            rig->render(3);
            const double pushed = juce::Time::getMillisecondCounterHiRes();
            expect(rig->synth->pushLiveMidi(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100))));
            juce::Thread::sleep(2);
            const double before = juce::Time::getMillisecondCounterHiRes();
            const long long blockStart = static_cast<long long>(rig->out.size());
            rig->render(6);
            const auto onset = rig->onsetFrom(blockStart) - blockStart;
            const long long since = static_cast<long long>(std::lround((before - pushed) * 48.0));
            const long long place = std::max(0ll, 512 - since);
            logMessage("pushed " + juce::String(before - pushed, 3) + " ms before the block: onset at " + juce::String(onset) + ", its place "
                       + juce::String(place) + " plus " + juce::String(expected));
            expect(onset >= 0 && onset < 512, "in that block");
            expect(std::abs(onset - (place + expected)) <= 48, "at its distance from the block before, within 1 ms of the timer");
        }

        beginTest("the_on_screen_keys_sound_at_the_blocks_start");
        {
            auto rig = std::make_unique<Rig>(48000.0, 128);
            const int expected = rig->synth->getLatencySamples();
            rig->restart();
            rig->render(3);
            const long long blockStart = static_cast<long long>(rig->out.size());
            rig->synth->getKeyboardState().noteOn(1, 60, 1.0f);
            rig->render(4);
            const auto delay = rig->onsetFrom(blockStart) - blockStart;
            logMessage("on-screen key: " + juce::String(delay) + " samples after the block's start");
            expect(delay >= 0 && delay <= expected + 1, "at the block's start");
            rig->synth->getKeyboardState().noteOff(1, 60, 0.0f);
        }

        beginTest("a_stolen_voice_waits_for_the_steal_fade");
        {
            // One voice, a long release: a second key while the first still sounds takes its voice. Today the old note
            // fades over 5 ms first (LATENCY.md: left as it is). The saw starts at its own phase every note, so the new
            // note's sound is found by laying the same note played from silence over it.
            const auto steadySaw = [](Rig& r)
            {
                r.set("pA.play.voices", "1");
                r.set("pA.env1.release", "4000");
                r.setNormalised("pA.g1.p7", 0.0f); // no random start phase
            };
            auto rig = std::make_unique<Rig>(48000.0, 128);
            steadySaw(*rig);
            const int expected = rig->synth->getLatencySamples();
            rig->restart();
            rig->midi.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(100)), 0);
            rig->render(10);
            rig->midi.addEvent(juce::MidiMessage::noteOff(1, 48), 0);
            rig->render(3);
            const long long sent = static_cast<long long>(rig->out.size()) + 37;
            rig->midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 37);
            rig->render(10);

            auto alone = std::make_unique<Rig>(48000.0, 128);
            steadySaw(*alone);
            const auto aloneDelay = alone->delayOfNoteAt(37, 60, 9);
            const long long aloneSent = 3 * 128 + 37;
            long long best = -1;
            double bestError = 1.0e30;
            // The main output's DC blocker (D426) still holds a little of the first note, a difference falling by R a
            // sample. The rig keeps magnitudes, so the difference shows as that decay with the wave's sign: its size is
            // fitted and taken out, and the few samples where the wave is nearer zero than it (the magnitude folds
            // there) are left out.
            const double pole = 1.0 - 2.0 * juce::MathConstants<double>::pi * 5.0 / 48000.0;
            std::vector<double> difference(512);
            for (long long shift = 0; shift <= 400; ++shift)
            {
                double along = 0.0, norm = 0.0, decay = 1.0;
                for (long long k = 0; k < 512; ++k, decay *= pole)
                {
                    const auto d = static_cast<double>(rig->out[static_cast<std::size_t>(sent + shift + k)]) - alone->out[static_cast<std::size_t>(aloneSent + k)];
                    difference[static_cast<std::size_t>(k)] = d;
                    along += std::abs(d) * decay;
                    norm += decay * decay;
                }
                const double held = along / norm;
                double error = 0.0;
                int used = 0;
                decay = 1.0;
                for (long long k = 0; k < 512; ++k, decay *= pole)
                    if (alone->out[static_cast<std::size_t>(aloneSent + k)] > 2.0 * held * decay)
                    {
                        error += std::abs(std::abs(difference[static_cast<std::size_t>(k)]) - held * decay);
                        ++used;
                    }
                if (used < 480)
                    error = 1.0e30; // too much left out: not this place
                if (error < bestError)
                {
                    bestError = error;
                    best = shift;
                }
            }
            const auto delay = best + aloneDelay;
            logMessage("a stolen voice: " + juce::String(delay) + " samples (" + rig->ms(delay) + "), the fade " + juce::String(best)
                       + " of them; the match's error " + juce::String(bestError, 6));
            expect(bestError < 1.0e-3, "the new note found");
            expect(delay >= 0 && delay <= expected + 240 + 2, "no later than the steal fade and the reported latency");
        }

        beginTest("the_arps_first_step_sounds_with_the_key");
        {
            for (const bool latch : { false, true })
            {
                auto rig = std::make_unique<Rig>(48000.0, 128);
                rig->set("arpEnabled", "On");
                rig->set("arpRateDivision", "1/16");
                rig->set("arpInternalTempoBpm", "120");
                rig->set("arpLatch", latch ? "On" : "Off");
                const int expected = rig->synth->getLatencySamples();
                rig->restart();
                rig->render(375); // a second: the arp's own clock runs
                const auto delay = rig->delayOfNoteAt(77, 60, 20, false);
                juce::ignoreUnused(expected);
                logMessage(juce::String("the arp's first step on its own clock") + (latch ? ", Latch on: " : ": ") + juce::String(delay) + " samples ("
                           + rig->ms(delay) + ")");
                expect(delay >= 0 && delay <= 128, "within one block (D416: the first key starts the clock)");
            }

            // With a host playing at 120 BPM the steps stay on its sixteenths.
            auto rig = std::make_unique<Rig>(48000.0, 128);
            Host host;
            rig->synth->setPlayHead(&host);
            rig->set("arpEnabled", "On");
            rig->set("arpRateDivision", "1/16");
            const int expected = rig->synth->getLatencySamples();
            rig->restart();
            const auto blockAt = [&](bool key, int offset)
            {
                host.ppq = static_cast<double>(rig->out.size()) / 24000.0;
                if (key)
                    rig->midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), offset);
                rig->render(1);
            };
            for (int b = 0; b < 380; ++b) // the key mid-step, as LATENCY.md has it: no sixteenth in its block before it
                blockAt(false, 0);
            const long long sent = static_cast<long long>(rig->out.size()) + 77;
            blockAt(true, 77);
            for (int b = 0; b < 60; ++b)
                blockAt(false, 0);
            const auto onset = rig->onsetFrom(sent);
            const long long grid = (sent + 5999) / 6000 * 6000;
            logMessage("with a host at 120 BPM: key at " + juce::String(sent) + ", first sound at " + juce::String(onset) + ", the next sixteenth "
                       + juce::String(grid) + " plus " + juce::String(expected));
            expect(std::abs(onset - (grid + expected)) <= 1, "on the host's next sixteenth");
            rig->synth->setPlayHead(nullptr);
        }
    }
};

static LatencyTests latencyTests;
