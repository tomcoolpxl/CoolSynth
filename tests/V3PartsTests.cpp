#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <set>
#include <vector>

#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "synth/ArpChoices.h"
#include "synth/v3/ChordMemory.h"
#include "synth/v3/EngineV3.h"

namespace
{
    using namespace coolsynth::synth::v3;
    using Type = coolsynth::synth::EngineMidiEventType;

    constexpr double kRate = 48000.0;
    constexpr int kBlock = 256;

    EngineMidiEvent event(Type type, int note = 0, float value = 1.0f, int offset = 0)
    {
        EngineMidiEvent e;
        e.type = type;
        e.sampleOffset = offset;
        e.noteNumber = static_cast<uint8_t>(note);
        e.value = value;
        return e;
    }

    EngineMidiEvent on(int note, float velocity = 1.0f) { return event(Type::noteOn, note, velocity); }
    EngineMidiEvent off(int note) { return event(Type::noteOff, note, 0.0f); }

    PartSettings sinePatch()
    {
        PartSettings s;
        auto& g = s.voice.generators[0];
        g.type = generatorType::va;
        const auto& d = VaGenerator::descriptor();
        for (int i = 0; i < d.usedParams; ++i)
            g.p[static_cast<std::size_t>(i)] = unitsToNormalised(d.params[static_cast<std::size_t>(i)], d.params[static_cast<std::size_t>(i)].def);
        g.p[VaGenerator::shape] = unitsToNormalised(d.params[VaGenerator::shape], static_cast<float>(VaGenerator::Wave::sine));
        g.level = 1.0f;
        Envelope::Parameters held;
        held.attack = 0.002f;
        held.decay = 0.1f;
        held.sustain = 1.0f;
        held.release = 0.01f;
        s.voice.envelopes = { held, held, held };
        return s;
    }

    EngineSettings twoSines(PartMode mode)
    {
        EngineSettings s;
        s.parts = { sinePatch(), sinePatch() };
        s.partMode = mode;
        return s;
    }

    /** Empties a layer: every generator and processor slot Off, so it is left out (D190). */
    void empty(PartSettings& layer)
    {
        for (auto& g : layer.voice.generators)
            g.type = generatorType::off;
        for (auto& p : layer.voice.processors)
            p.type = processorType::off;
    }

    /** One layer playing, the other empty: what the modes A and B were before D190. */
    EngineSettings onlyLayer(int layer)
    {
        auto s = twoSines(PartMode::stack);
        empty(s.parts[static_cast<std::size_t>(1 - layer)]);
        return s;
    }

    std::unique_ptr<EngineV3> makeEngine()
    {
        auto engine = std::make_unique<EngineV3>();
        engine->prepare(kRate, kBlock, 2);
        return engine;
    }

    struct Rendered
    {
        std::vector<float> left, right;
    };

    /** Renders `samples`, with `events` in the first block. */
    Rendered render(EngineV3& engine, const EngineSettings& settings, int samples, std::vector<EngineMidiEvent> events = {})
    {
        Rendered out;
        juce::AudioBuffer<float> buffer(2, kBlock);
        for (int start = 0; start < samples; start += kBlock)
        {
            const int n = std::min(kBlock, samples - start);
            juce::AudioBuffer<float> block(buffer.getArrayOfWritePointers(), 2, n);
            engine.render(block, start == 0 ? std::span<const EngineMidiEvent>(events) : std::span<const EngineMidiEvent>(), settings);
            out.left.insert(out.left.end(), block.getReadPointer(0), block.getReadPointer(0) + n);
            out.right.insert(out.right.end(), block.getReadPointer(1), block.getReadPointer(1) + n);
        }
        return out;
    }

    /** The notes of the voices a part holds with a key down. */
    std::set<int> heldNotes(EngineV3& engine, int part)
    {
        std::set<int> notes;
        const auto& p = engine.partForTesting(part);
        for (int i = 0; i < Part::maxVoices; ++i)
            if (p.voiceForTesting(i).isActive() && p.voiceKeyDownForTesting(i))
                notes.insert(p.voiceForTesting(i).currentNote());
        return notes;
    }

    double rms(const std::vector<float>& x, std::size_t from, std::size_t to)
    {
        double sum = 0.0;
        for (std::size_t i = from; i < to; ++i)
            sum += static_cast<double>(x[i]) * x[i];
        return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(1, to - from)));
    }

    double frequencyOf(const std::vector<float>& x, std::size_t from)
    {
        std::vector<double> crossings;
        for (std::size_t i = std::max<std::size_t>(from, 1); i < x.size(); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
                crossings.push_back(static_cast<double>(i - 1) + static_cast<double>(-x[i - 1]) / static_cast<double>(x[i] - x[i - 1]));
        if (crossings.size() < 3)
            return 0.0;
        return kRate * static_cast<double>(crossings.size() - 1) / (crossings.back() - crossings.front());
    }

    juce::String entryText(const coolsynth::presets::BankPreset& preset, const juce::String& id)
    {
        for (const auto& entry : preset.entries)
            if (entry.parameterId == id)
                return entry.text;
        return "<none>";
    }
}

class V3PartsTests final : public juce::UnitTest
{
public:
    V3PartsTests() : juce::UnitTest("V3 parts", "V3") {}

    void runTest() override
    {
        beginTest("stack_plays_both_layers_and_an_empty_layer_is_left_out");
        {
            for (const int alone : { -1, 0, 1 }) // both, A alone, B alone
            {
                auto engine = makeEngine();
                const auto settings = alone < 0 ? twoSines(PartMode::stack) : onlyLayer(alone);
                render(*engine, settings, 2400, { on(60), on(64) });
                const std::set<int> both { 60, 64 }, none;
                expect(heldNotes(*engine, 0) == (alone == 1 ? none : both), "layer A");
                expect(heldNotes(*engine, 1) == (alone == 0 ? none : both), "layer B");
                render(*engine, settings, 2400, { off(60), off(64) });
                expect(heldNotes(*engine, 0).empty() && heldNotes(*engine, 1).empty());
            }

            PartSettings layer;
            expect(coolsynth::synth::v3::layerEmpty(layer), "a layer with every slot Off is empty");
            layer.voice.processors[2].type = processorType::svf;
            expect(! coolsynth::synth::v3::layerEmpty(layer), "one slot in use is enough");
        }

        beginTest("velocity_mode_gives_soft_notes_to_a_and_hard_ones_to_b");
        {
            auto engine = makeEngine();
            auto settings = twoSines(PartMode::velocity);
            settings.velocitySplit = 64;
            settings.velocityFade = 0;
            render(*engine, settings, 2400, { on(60, 25.0f / 127.0f), on(72, 120.0f / 127.0f) });
            expect(heldNotes(*engine, 0) == std::set<int> { 60 });
            expect(heldNotes(*engine, 1) == std::set<int> { 72 });

            // The crossfade: equal power, soft A, hard B, each alone outside the fade.
            for (int velocity = 1; velocity <= 127; ++velocity)
            {
                const float a = SoundUnit::velocityShare(0, velocity, 64, 16), b = SoundUnit::velocityShare(1, velocity, 64, 16);
                expectWithinAbsoluteError(a * a + b * b, 1.0f, 1.0e-5f);
            }
            expectEquals(SoundUnit::velocityShare(0, 50, 64, 16), 1.0f);
            expectEquals(SoundUnit::velocityShare(1, 50, 64, 16), 0.0f);
            expectEquals(SoundUnit::velocityShare(1, 80, 64, 16), 1.0f);
            expectWithinAbsoluteError(SoundUnit::velocityShare(0, 64, 64, 16), 0.7071f, 1.0e-4f);

            // In the fade both layers play, each at its share: A hard left, B hard right, so each channel is one layer.
            auto levels = [](PartMode mode)
            {
                auto e = makeEngine();
                auto s = twoSines(mode);
                s.velocitySplit = 64;
                s.velocityFade = 16;
                s.mix[0].pan = -1.0f;
                s.mix[1].pan = 1.0f;
                const auto out = render(*e, s, 9600, { on(69, 64.0f / 127.0f) });
                return std::pair<double, double> { rms(out.left, 4800, 9600), rms(out.right, 4800, 9600) };
            };
            const auto stacked = levels(PartMode::stack), faded = levels(PartMode::velocity);
            expectGreaterThan(stacked.first, 0.01);
            expectWithinAbsoluteError(faded.first / stacked.first, 0.7071, 0.002);
            expectWithinAbsoluteError(faded.second / stacked.second, 0.7071, 0.002);
        }

        beginTest("split_sends_each_key_to_the_parts_whose_range_holds_it");
        {
            auto engine = makeEngine();
            auto settings = twoSines(PartMode::split);
            settings.mix[0].keyLow = 0;
            settings.mix[0].keyHigh = 64;
            settings.mix[1].keyLow = 60;
            settings.mix[1].keyHigh = 127;
            render(*engine, settings, 2400, { on(48), on(62), on(72) });
            expect(heldNotes(*engine, 0) == std::set<int> { 48, 62 });
            expect(heldNotes(*engine, 1) == std::set<int> { 62, 72 });

            // Stack plays every key on both, whatever the key ranges say.
            auto layered = makeEngine();
            settings.partMode = PartMode::stack;
            render(*layered, settings, 2400, { on(48), on(72) });
            expect(heldNotes(*layered, 0) == std::set<int> { 48, 72 });
            expect(heldNotes(*layered, 1) == std::set<int> { 48, 72 });
        }

        beginTest("velocity_ranges_choose_the_part_when_both_play");
        {
            auto engine = makeEngine();
            auto settings = twoSines(PartMode::stack);
            settings.mix[0].velocityHigh = 80;
            settings.mix[1].velocityLow = 81;
            render(*engine, settings, 2400, { on(60, 0.5f), on(72, 1.0f) });
            expect(heldNotes(*engine, 0) == std::set<int> { 60 });
            expect(heldNotes(*engine, 1) == std::set<int> { 72 });

            // One layer alone plays everything.
            auto alone = makeEngine();
            empty(settings.parts[1]);
            render(*alone, settings, 2400, { on(60, 0.5f), on(72, 1.0f) });
            expect(heldNotes(*alone, 0) == std::set<int> { 60, 72 });
        }

        beginTest("transpose_moves_the_keys_a_part_is_sent_and_a_release_still_finds_its_note");
        {
            auto engine = makeEngine();
            auto settings = twoSines(PartMode::stack);
            settings.mix[1].transpose = -12;
            render(*engine, settings, 2400, { on(60), on(5) });
            expect(heldNotes(*engine, 0) == std::set<int> { 60, 5 });
            expect(heldNotes(*engine, 1) == std::set<int> { 48 }, "key 5 an octave down is below the keyboard");

            settings.mix[1].transpose = 7; // changed while the key is down
            render(*engine, settings, 2400, { off(60), off(5) });
            expect(heldNotes(*engine, 0).empty());
            expect(heldNotes(*engine, 1).empty());
        }

        beginTest("fine_detunes_the_whole_part");
        {
            auto engine = makeEngine();
            auto settings = onlyLayer(1);
            settings.mix[1].fineCents = 50.0f;
            const auto out = render(*engine, settings, 48000, { on(69) });
            expectWithinAbsoluteError(frequencyOf(out.left, 4800), 440.0 * std::exp2(50.0 / 1200.0), 0.2);
        }

        beginTest("a_layer_emptied_lets_go_and_does_not_come_back_on_held_keys");
        {
            auto engine = makeEngine();
            auto settings = twoSines(PartMode::stack);
            render(*engine, settings, 2400, { on(60) });
            expect(heldNotes(*engine, 1) == std::set<int> { 60 });

            empty(settings.parts[1]);
            render(*engine, settings, 4800);
            expect(heldNotes(*engine, 0) == std::set<int> { 60 });
            expect(heldNotes(*engine, 1).empty());
            expect(! engine->partForTesting(1).isSounding(), "layer B rang out");

            settings.parts[1] = sinePatch();
            render(*engine, settings, 2400);
            expect(heldNotes(*engine, 1).empty(), "a key held across the change does not start part B");
            render(*engine, settings, 2400, { on(67) });
            expect(heldNotes(*engine, 1) == std::set<int> { 67 });
            render(*engine, settings, 2400, { off(60), off(67) });
            expect(heldNotes(*engine, 0).empty() && heldNotes(*engine, 1).empty());
        }

        beginTest("both_parts_share_sixteen_voices_and_each_is_sure_of_eight");
        {
            using Limits = std::array<int, partCount>;
            expect(EngineV3::voiceLimits({ 16, 16 }) == Limits { 8, 8 });
            expect(EngineV3::voiceLimits({ 16, 1 }) == Limits { 15, 1 });
            expect(EngineV3::voiceLimits({ 4, 16 }) == Limits { 4, 12 });
            expect(EngineV3::voiceLimits({ 12, 10 }) == Limits { 8, 8 });
            expect(EngineV3::voiceLimits({ 3, 5 }) == Limits { 3, 5 });

            PartSettings patch;
            patch.polyphony = 12;
            expectEquals(EngineV3::voicesWanted(patch), 12);
            patch.playMode = PlayMode::mono;
            expectEquals(EngineV3::voicesWanted(patch), 1);
            patch.playMode = PlayMode::legato;
            expectEquals(EngineV3::voicesWanted(patch), 1);
            patch.playMode = PlayMode::unison;
            patch.unisonVoices = 6;
            expectEquals(EngineV3::voicesWanted(patch), 6);

            auto count = [](EngineV3& engine, int part)
            {
                int active = 0;
                for (int i = 0; i < Part::maxVoices; ++i)
                    active += engine.partForTesting(part).voiceForTesting(i).isActive() ? 1 : 0;
                return active;
            };
            std::vector<EngineMidiEvent> twelve;
            for (int i = 0; i < 12; ++i)
                twelve.push_back(on(48 + i));

            auto layered = makeEngine();
            render(*layered, twoSines(PartMode::stack), 9600, twelve);
            expectEquals(count(*layered, 0), 8);
            expectEquals(count(*layered, 1), 8);

            // A mono part under a poly one leaves the poly part fifteen voices.
            auto under = makeEngine();
            auto settings = twoSines(PartMode::stack);
            settings.parts[1].playMode = PlayMode::mono;
            render(*under, settings, 9600, twelve);
            expectEquals(count(*under, 0), 12);
            expectEquals(count(*under, 1), 1);

            auto alone = makeEngine();
            render(*alone, onlyLayer(0), 9600, twelve);
            expectEquals(count(*alone, 0), 12);
            expectEquals(count(*alone, 1), 0);
        }

        beginTest("level_and_pan_place_a_part_in_the_mix");
        {
            auto level = [](float db, float pan)
            {
                auto engine = makeEngine();
                auto settings = onlyLayer(1);
                settings.mix[1].levelDb = db;
                settings.mix[1].pan = pan;
                const auto out = render(*engine, settings, 9600, { on(69, 0.5f) });
                return std::pair<double, double> { rms(out.left, 4800, 9600), rms(out.right, 4800, 9600) };
            };
            const auto unity = level(0.0f, 0.0f);
            expectGreaterThan(unity.first, 0.01);
            expectWithinAbsoluteError(level(-6.0f, 0.0f).first / unity.first, 0.501, 0.005);
            expectEquals(level(-60.0f, 0.0f).first, 0.0);
            const auto right = level(0.0f, 1.0f);
            expectEquals(right.first, 0.0);
            expectWithinAbsoluteError(right.second / unity.second, 1.0, 0.001);
            const auto halfLeft = level(0.0f, -0.5f);
            expectWithinAbsoluteError(halfLeft.first / unity.first, 1.0, 0.001);
            expectWithinAbsoluteError(halfLeft.second / unity.second, 0.5, 0.005);

            // A level change moves over 20 ms instead of stepping (the click fixes' "Layer mix", C5: it moved across
            // one block before), still on its way after a block, there after 20 ms.
            auto engine = makeEngine();
            auto settings = onlyLayer(0);
            render(*engine, settings, 9600, { on(69, 0.5f) });
            settings.mix[0].levelDb = -60.0f;
            const auto fading = render(*engine, settings, 1200);
            expectGreaterThan(rms(fading.left, 0, 64), 4.0 * rms(fading.left, 1000, 1100));
            expectGreaterThan(rms(fading.left, 192, 256), 2.0 * rms(fading.left, 1000, 1100));
            expectGreaterThan(rms(fading.left, 1000, 1100), 0.0);
        }

        beginTest("the_effects_share_keeps_a_part_out_of_the_master_effects");
        {
            auto echo = [](float fx, bool delayOn)
            {
                auto engine = makeEngine();
                auto settings = onlyLayer(0);
                settings.mix[0].fx = fx;
                if (delayOn)
                    settings.master[2] = coolsynth::synth::v3::InsertSettings::of(coolsynth::synth::v3::insertType::delay,
                                                                                    { { 0, 100.0f }, { 1, 0.0f }, { 2, 0.5f } });
                auto out = render(*engine, settings, 4800, { on(69, 0.5f) });
                const auto tail = render(*engine, settings, 9600, { off(69) });
                out.left.insert(out.left.end(), tail.left.begin(), tail.left.end());
                return out.left;
            };
            const auto plain = echo(1.0f, false), through = echo(1.0f, true), past = echo(0.0f, true), half = echo(0.5f, true);
            // 80 to 180 ms after the key went up the note is over; only an echo can sound.
            const double echoOfThrough = rms(through, 4800 + 3840, 4800 + 8640);
            expectGreaterThan(echoOfThrough, 0.01);
            expectLessThan(rms(plain, 4800 + 3840, 4800 + 8640), 1.0e-4);
            expectLessThan(rms(past, 4800 + 3840, 4800 + 8640), 1.0e-4, "a part at 0 does not reach the delay");
            expectWithinAbsoluteError(rms(half, 4800 + 3840, 4800 + 8640) / echoOfThrough, 0.5, 0.02);

            // Past the master effects the part is what it is without effects.
            double difference = 0.0;
            for (std::size_t i = 0; i < plain.size(); ++i)
                difference = std::max(difference, static_cast<double>(std::abs(plain[i] - past[i])));
            expectLessThan(difference, 1.0e-5);
        }

        beginTest("the_arp_drives_only_the_parts_that_follow_it");
        {
            auto engine = makeEngine();
            auto settings = twoSines(PartMode::stack);
            settings.parts[0].arp.enabled = true;
            settings.parts[1].arp = settings.parts[0].arp;
            settings.parts[1].arp.enabled = false; // each layer's own arp (D194)
            render(*engine, settings, 9600, { on(60), on(64) });
            expectEquals(engine->partForTesting(0).arpHeldNoteCountForTesting(), 2);
            expectEquals(engine->partForTesting(1).arpHeldNoteCountForTesting(), 0);
            expect(heldNotes(*engine, 1) == std::set<int> { 60, 64 }, "part B holds the keys as played");
        }

        beginTest("a_bank_preset_writes_part_b_with_a_prefix");
        {
            const auto parsed = coolsynth::presets::parseBankFile(R"(
[Stack]
room = Main Stage
parts = layer
g1 = VA shape=saw level=0.7
mix = level=-2 fx=1
b.g1 = Wavetable table=classic pos=0.3 level=0.9
b.p1 = SVF mode=lp cutoff=900
b.env1 = attack=3 release=200
b.lfo1 = shape=sine rate=2
b.mod = src=lfo1 dst=g1.pos amount=0.2
b.play = mode=mono priority=low
chord = type=fifth
b.mix = level=-3 transpose=-12 fx=0 keyLow=0 keyHigh=59
arp = layers=a
master = -3
)", "test.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            expectEquals(static_cast<int>(parsed.presets.size()), 1);
            if (parsed.presets.size() == 1)
            {
                const auto& preset = parsed.presets.front();
                expect(entryText(preset, "part.mode") == "Layer"); // Layer A and B stacked (D189); "Stack" before 0.34.0 (D664)
                expect(entryText(preset, "pA.g1.type") == "VA");
                expect(entryText(preset, "pA.mix.level") == "-2");
                expect(entryText(preset, "pB.g1.type") == "Wavetable");
                expect(entryText(preset, "pB.p1.type") == "SVF");
                expect(entryText(preset, "pB.env1.attack") == "3");
                expect(entryText(preset, "pB.lfo1.rate") == "2");
                expect(entryText(preset, "pB.mod1.src") == "Voice LFO 1"); // the panel's words (0.31.0; was "LFO 1")
                // The destination is named by part B's own generator: a wavetable's position.
                expect(entryText(preset, "pB.mod1.dst") != "<none>");
                expect(entryText(preset, "pA.mod1.dst") == "<none>");
                expect(entryText(preset, "pB.play.mode") == "mono");
                expect(entryText(preset, "chord.type") == "fifth", "the sound's chord (0.29.0: no layer's own)");
                expect(entryText(preset, "pB.mix.transpose") == "-12");
                expect(entryText(preset, "pB.mix.fx") == "0");
                expect(entryText(preset, "arpLayers") == "a", "layers=a: the layers the sound's arp plays (0.31.0; b.arp before)");
                expect(entryText(preset, "arpEnabled") == "<none>", "the sound's arp untouched");
            }

            const auto wrong = coolsynth::presets::parseBankFile("[X]\nb.master = -3\nb.f1 = Reverb\nparts = both\nb.mix = wide=1\n", "bad.csbank");
            expectEquals(wrong.errors.size(), 4);
            // 0.29.0: a layer has no chord and no arp settings of its own
            const auto layerOwn = coolsynth::presets::parseBankFile("[Y]\nb.chord = type=fifth\nb.arp = off rate=1/8\n", "bad.csbank");
            expectEquals(layerOwn.errors.size(), 2, layerOwn.errors.joinIntoString("\n"));
        }
    }
};

static V3PartsTests v3PartsTests;

/** Its own class and heap processors: the test runner's stack frame is small in Debug. */
class V3PartsProcessorTests final : public juce::UnitTest
{
public:
    V3PartsProcessorTests() : juce::UnitTest("V3 parts in the processor", "V3") {}

    void runTest() override
    {
        namespace pv3 = coolsynth::parameters::v3;

        beginTest("a_layered_bank_preset_plays_both_parts_and_survives_a_state_round_trip");
        {
            const auto parsed = coolsynth::presets::parseBankFile(R"(
[Under]
room = Workshop
parts = layer
g1 = VA shape=saw level=0.7
b.g1 = VA shape=sine level=0.9
b.play = mode=mono priority=low
b.mix = transpose=-12 fx=0 level=-4
)", "test.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            if (parsed.presets.empty())
                return;

            auto processor = std::make_unique<SynthAudioProcessor>();
            processor->prepareToPlay(48000.0, 256);
            const auto problems = coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), parsed.presets.front());
            expect(problems.isEmpty(), problems.joinIntoString("\n"));

            auto plain = [](SynthAudioProcessor& p, const juce::String& id) { return p.getValueTreeState().getRawParameterValue(id)->load(); };
            expectEquals(static_cast<int>(plain(*processor, pv3::partModeParameterId)), 0); // "layer" reads as Stack (D190)
            expectEquals(plain(*processor, "pB.mix.transpose"), -12.0f);
            expectEquals(plain(*processor, "pB.mix.fx"), 0.0f);
            // Within a last bit: Clang fuses the range's multiply and add on the Mac (D234).
            expectWithinAbsoluteError(plain(*processor, "pB.mix.level"), -4.0f, 1.0e-5f);
            expectEquals(static_cast<int>(plain(*processor, "pB.play.mode")), 1);

            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
            processor->processBlock(buffer, midi);
            float peak = 0.0f;
            for (int block = 0; block < 20; ++block)
            {
                juce::MidiBuffer none;
                processor->processBlock(buffer, none);
                peak = std::max(peak, buffer.getMagnitude(0, 256));
            }
            expectGreaterThan(peak, 0.01f);

            juce::MemoryBlock state;
            processor->getStateInformation(state);
            auto restored = std::make_unique<SynthAudioProcessor>();
            restored->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expectEquals(static_cast<int>(plain(*restored, pv3::partModeParameterId)), 0);
            expectEquals(plain(*restored, "pB.mix.transpose"), -12.0f);
            expectEquals(plain(*restored, "pB.mix.fx"), 0.0f);
            expectEquals(static_cast<int>(plain(*restored, "pB.play.mode")), 1);
            expectEquals(plain(*restored, "pB.g1.level"), plain(*processor, "pB.g1.level"));
        }

        beginTest("a_processor_starts_and_loads_in_reasonable_time");
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            auto processor = std::make_unique<SynthAudioProcessor>();
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            processor->prepareToPlay(48000.0, 256);
            const auto t2 = juce::Time::getMillisecondCounterHiRes();
            coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), coolsynth::presets::getFactoryPreset(0));
            const auto t3 = juce::Time::getMillisecondCounterHiRes();
            juce::MemoryBlock state;
            processor->getStateInformation(state);
            const auto t4 = juce::Time::getMillisecondCounterHiRes();
            processor->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            const auto t5 = juce::Time::getMillisecondCounterHiRes();
            logMessage("construct " + juce::String(t1 - t0, 1) + " ms, prepare " + juce::String(t2 - t1, 1) + " ms, preset "
                       + juce::String(t3 - t2, 1) + " ms, save " + juce::String(t4 - t3, 1) + " ms, load " + juce::String(t5 - t4, 1) + " ms");
            expectLessThan(t5 - t0, 5000.0);
        }
    }
};

static V3PartsProcessorTests v3PartsProcessorTests;

namespace
{
    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    void setText(SynthAudioProcessor& p, const juce::String& id, const juce::String& text)
    {
        auto* parameter = p.getValueTreeState().getParameter(id);
        parameter->setValueNotifyingHost(parameter->getValueForText(text));
    }

    void setNormalised(SynthAudioProcessor& p, const juce::String& id, float value)
    {
        p.getValueTreeState().getParameter(id)->setValueNotifyingHost(value);
    }

    juce::String textOf(SynthAudioProcessor& p, const juce::String& id)
    {
        return p.getValueTreeState().getParameter(id)->getCurrentValueAsText();
    }

    /** A processor set up by `setUp`, then half a second of a chord at middle C, its left channel. The same on every
        computer: no block lets a sound go for being late, and one core. */
    std::vector<float> chordOf(const std::function<void(SynthAudioProcessor&)>& setUp)
    {
        auto p = std::make_unique<SynthAudioProcessor>();
        p->ignoreLoadForTesting(true);
        p->setMultiCore(false);
        setUp(*p);
        p->setPlayConfigDetails(0, 2, 48000.0, 256);
        p->prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buffer(2, 256);
        std::vector<float> out;
        for (int b = 0; b < 94; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                for (const int note : { 48, 60, 64, 67 })
                    midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
            buffer.clear();
            p->processBlock(buffer, midi);
            out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + 256);
        }
        return out;
    }

    float loudest(const std::vector<float>& x)
    {
        float peak = 0.0f;
        for (const float s : x)
            peak = std::max(peak, std::abs(s));
        return peak;
    }
}

/*
    The sound's 8 macros (D375, D380): whose are which when two sounds share the panel. Layer A's sound has 1 to 4, a
    sound loaded into layer B brings its four onto 5 to 8, a two-layer sound is one sound whose knobs move both layers,
    and a kept layer B that read 1 to 4 moves to 5 to 8 first. A load into a layer is one undo step. Heap processors.
*/
class EightMacrosProcessorTests final : public juce::UnitTest
{
public:
    EightMacrosProcessorTests() : juce::UnitTest("Eight macros in the processor", "V3") {}

    void runTest() override
    {
        const int supersaw = presetNamed("Supersaw"), keys = presetNamed("Cassette Keys"), bass = presetNamed("Moog Bass");

        beginTest("Supersaw's macro 2 moves layer A's detune and layer B's shape, one knob for both");
        expect(supersaw >= 0 && keys >= 0 && bass >= 0);
        if (supersaw < 0 || keys < 0 || bass < 0)
            return;
        {
            auto p = std::make_unique<SynthAudioProcessor>();
            p->setCurrentProgram(supersaw);
            expectEquals(textOf(*p, "pA.mod2.src"), juce::String("Macro 2"));
            expectEquals(textOf(*p, "pB.mod1.src"), juce::String("Macro 2"));
            setNormalised(*p, "macro2", 0.75f);
            const auto& settings = p->engineSettingsForTesting();
            expectEquals(settings.parts[0].macros[1], 0.75f, "both parts are given the sound's macro 2");
            expectEquals(settings.parts[1].macros[1], 0.75f);
            for (const int empty : { 0, 1 })
            {
                const auto at = [&](float macro)
                {
                    return chordOf([&](SynthAudioProcessor& s)
                    {
                        s.setCurrentProgram(supersaw);
                        setNormalised(s, "macro2", macro);
                        s.emptyLayer(empty);
                    });
                };
                const auto rest = at(0.0f), turned = at(1.0f);
                expect(loudest(rest) > 0.01f, "it plays");
                expect(rest != turned, juce::String(empty == 1 ? "layer A's detune" : "layer B's shape") + " moves with macro 2");
            }
        }

        beginTest("A sound loaded into layer B brings its routings, names and values onto knobs 5 to 8");
        {
            auto p = std::make_unique<SynthAudioProcessor>();
            p->loadSoundIntoLayer(keys, 0);
            p->loadSoundIntoLayer(bass, 1);
            const auto& bassPreset = coolsynth::presets::getFactoryPreset(bass);
            const auto& keysPreset = coolsynth::presets::getFactoryPreset(keys);
            for (std::size_t m = 0; m < 4; ++m)
            {
                expectEquals(p->macroNames()[m], keysPreset.macroNames[m], "1 to 4 are the keys'");
                expectEquals(p->macroNames()[m + 4], bassPreset.macroNames[m], "5 to 8 the bass's");
            }
            // every routing source of the bass, now in layer B, moved from 1 to 4 to 5 to 8
            auto alone = std::make_unique<SynthAudioProcessor>();
            alone->loadSoundIntoLayer(bass, 0);
            int moved = 0;
            for (auto* base : alone->getParameters())
                if (auto* source = dynamic_cast<juce::RangedAudioParameter*>(base); source != nullptr && source->paramID.startsWith("pA.")
                    && (source->paramID.endsWith(".src") || source->paramID.endsWith(".via")) && (source->paramID.contains(".mod") || source->paramID.contains(".fx")))
                {
                    const auto was = source->getCurrentValueAsText();
                    const auto now = textOf(*p, "pB." + source->paramID.substring(3));
                    if (was.startsWith("Macro "))
                    {
                        expectEquals(now, "Macro " + juce::String(was.getTrailingIntValue() + 4), source->paramID);
                        ++moved;
                    }
                    else
                        expectEquals(now, was, source->paramID);
                }
            logMessage(juce::String(moved) + " of the bass's routings moved onto 5 to 8");
            expectGreaterThan(moved, 0);

            // Layer A's knobs move nothing in it, its own 5 to 8 do (layer A emptied, so only B plays)
            const auto render = [&](float first, float second)
            {
                return chordOf([&](SynthAudioProcessor& s)
                {
                    s.loadSoundIntoLayer(keys, 0);
                    s.loadSoundIntoLayer(bass, 1);
                    s.emptyLayer(0);
                    for (int m = 1; m <= 4; ++m)
                    {
                        setNormalised(s, "macro" + juce::String(m), first);
                        setNormalised(s, "macro" + juce::String(m + 4), second);
                    }
                });
            };
            const auto rest = render(0.0f, 0.0f);
            expect(loudest(rest) > 0.01f, "the bass plays");
            expect(render(1.0f, 0.0f) == rest, "knobs 1 to 4 move nothing in layer B");
            expect(render(0.0f, 1.0f) != rest, "knobs 5 to 8 move it");
        }

        beginTest("A sound loaded into layer A beside the other half of a two-layer sound leaves that half as it was, on 5 to 8");
        {
            const auto halfB = [&](bool loadIntoA)
            {
                return chordOf([&](SynthAudioProcessor& s)
                {
                    s.setCurrentProgram(supersaw);
                    setNormalised(s, "macro2", 0.7f);
                    setNormalised(s, "macro3", 0.4f);
                    if (loadIntoA)
                        s.loadSoundIntoLayer(keys, 0);
                    s.emptyLayer(0);
                });
            };
            const auto before = halfB(false), after = halfB(true);
            expect(loudest(before) > 0.01f, "Supersaw's layer B plays");
            if (before != after) // where the two differ, by the values the engine reads
            {
                const auto made = [&](bool loadIntoA)
                {
                    auto s = std::make_unique<SynthAudioProcessor>();
                    s->setCurrentProgram(supersaw);
                    setNormalised(*s, "macro2", 0.7f);
                    setNormalised(*s, "macro3", 0.4f);
                    if (loadIntoA)
                        s->loadSoundIntoLayer(keys, 0);
                    s->emptyLayer(0);
                    s->mirrorPinsForTesting();
                    return s;
                };
                auto a = made(false), b = made(true);
                juce::StringArray differ;
                for (auto* base : a->getParameters())
                    if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(base))
                        if (auto* x = a->getValueTreeState().getRawParameterValue(withId->paramID))
                            if (auto* y = b->getValueTreeState().getRawParameterValue(withId->paramID); y != nullptr && x->load() != y->load())
                                differ.add(withId->paramID + " " + juce::String(x->load()) + " / " + juce::String(y->load()));
                logMessage("differ: " + differ.joinIntoString(", "));
            }
            expect(before == after, "bit for bit, its turned macros on 5 to 8 now");

            auto p = std::make_unique<SynthAudioProcessor>();
            p->setCurrentProgram(supersaw);
            setNormalised(*p, "macro2", 0.7f);
            p->loadSoundIntoLayer(keys, 0);
            expectEquals(textOf(*p, "pB.mod1.src"), juce::String("Macro 6"), "B's Thickness on knob 6");
            expectEquals(textOf(*p, "pB.mod2.src"), juce::String("Macro 7"));
            expectWithinAbsoluteError(p->getValueTreeState().getParameter("macro6")->getValue(), 0.7f, 1.0e-6f, "with its value");
            expectEquals(p->macroNames()[5], juce::String("Thickness"), "and its name");
            expectEquals(p->macroNames()[1], coolsynth::presets::getFactoryPreset(keys).macroNames[1], "1 to 4 the new sound's");
        }

        beginTest("Undo puts a load into a layer back whole, its names too");
        {
            auto p = std::make_unique<SynthAudioProcessor>();
            p->setCurrentProgram(supersaw);
            setNormalised(*p, "macro2", 0.7f);
            std::vector<float> values;
            for (auto* parameter : p->getParameters())
                values.push_back(parameter->getValue());
            const auto names = p->macroNames();
            p->loadSoundIntoLayer(keys, 0);
            expect(p->macroNames() != names);
            expect(p->canUndo(), "one undo step");
            expect(p->undo());
            juce::StringArray differ;
            for (int i = 0; i < p->getParameters().size(); ++i)
                if (std::abs(p->getParameters()[i]->getValue() - values[static_cast<std::size_t>(i)]) > 1.0e-6f)
                    if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p->getParameters()[i]))
                        differ.add(withId->paramID + " " + juce::String(values[static_cast<std::size_t>(i)]) + " -> " + juce::String(p->getParameters()[i]->getValue()));
            expect(differ.isEmpty(), "every value back: " + differ.joinIntoString(", "));
            expect(p->macroNames() == names, "the names back");
            expectEquals(p->getPatchName(), juce::String("Supersaw"));
            expect(p->layerSound(0).combination && p->layerSound(1).combination, "a two-layer sound again");
            expect(p->redo());
            expectEquals(textOf(*p, "pB.mod1.src"), juce::String("Macro 6"), "and redo loads it again");
            expectEquals(p->macroNames()[5], juce::String("Thickness"));
        }

        beginTest("A layer emptied gives its knobs' names back");
        {
            auto p = std::make_unique<SynthAudioProcessor>();
            p->loadSoundIntoLayer(keys, 0);
            p->loadSoundIntoLayer(bass, 1);
            p->emptyLayer(1);
            for (std::size_t m = 4; m < 8; ++m)
                expect(p->macroNames()[m].isEmpty(), "knob " + juce::String(static_cast<int>(m) + 1) + " free again");
            expect(p->macroNames()[0].isNotEmpty(), "layer A keeps its own");
        }
    }
};

static EightMacrosProcessorTests eightMacrosProcessorTests;

/*
    The sound's arp and chord (D380; since 0.29.0 the only ones): both layers play its chord, and its arp on the layers
    its Layers choice names (0.31.0, D640: A, B or A+B); another layer plays its keys as held. The engine is handed one arp and
    one chord per part as before. Heap processors.
*/
class SoundArpProcessorTests final : public juce::UnitTest
{
public:
    SoundArpProcessorTests() : juce::UnitTest("The sound's arp in the processor", "V3") {}

    void runTest() override
    {
        bothLayersPlayIt();
        seaPad();
        loadedBesideAKeptLayer();
    }

private:
    void bothLayersPlayIt()
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("Both layers play the sound's arp and chord; Layers A leaves layer B's keys as played");
        auto p = std::make_unique<SynthAudioProcessor>();
        setText(*p, ids::arpEnabled, "On");
        setText(*p, ids::arpRateDivision, "1/8T");
        setText(*p, "chord.on", "On");
        setText(*p, "chord.type", "Minor 7");
        {
            const auto& s = p->engineSettingsForTesting();
            for (int layer = 0; layer < 2; ++layer)
            {
                const auto& part = s.parts[static_cast<std::size_t>(layer)];
                expect(part.arp.enabled, "layer " + juce::String(layer) + ": the sound's arp");
                expect(part.arp.rate == coolsynth::parameters::ArpRateChoice::eighthTriplet);
                expectEquals(part.chord.type, static_cast<int>(coolsynth::synth::v3::chordType::minor7), "and the sound's chord");
            }
        }
        setText(*p, ids::arpLayers, "A");
        {
            const auto& s = p->engineSettingsForTesting();
            expect(s.parts[0].arp.enabled, "layer A still on the arp");
            expect(! s.parts[1].arp.enabled, "Layers A: no arp on B");
            expectEquals(s.parts[1].chord.type, static_cast<int>(coolsynth::synth::v3::chordType::minor7), "the chord still B's");
        }
        setText(*p, ids::arpEnabled, "Off");
        expect(! p->engineSettingsForTesting().parts[0].arp.enabled, "the arp off: off on A too");
    }

    void seaPad()
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("Sea Pad: the sound's arp plays layer B only; sixteen factory sounds have the arp on");
        auto p = std::make_unique<SynthAudioProcessor>();
        p->setCurrentProgram(presetNamed("Sea Pad"));
        expectEquals(textOf(*p, ids::arpEnabled), juce::String("On"), "the sound's arp");
        expectEquals(textOf(*p, ids::arpLayers), juce::String("B"), "layers=b (0.31.0; a.arp = off before)");
        const auto& s = p->engineSettingsForTesting();
        expect(! s.parts[0].arp.enabled && s.parts[1].arp.enabled, "the engine: B arpeggiates, A plays as held");
        int arps = 0;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            for (const auto& e : coolsynth::presets::getFactoryPreset(i).entries)
                arps += e.parameterId == juce::String(ids::arpEnabled) && e.text == "on" ? 1 : 0;
        expectEquals(arps, 16, "the sixteen bank entries with \"arp = on\" (six of them the Atelier's)");
    }

    void loadedBesideAKeptLayer()
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("A one-layer sound with the arp, loaded beside a kept layer, brings the arp for its layer only");
        int withArp = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && withArp < 0; ++i)
        {
            bool on = false, offOnA = false;
            for (const auto& e : coolsynth::presets::getFactoryPreset(i).entries)
            {
                on = on || (e.parameterId == juce::String(ids::arpEnabled) && e.text == "on");
                offOnA = offOnA || (e.parameterId == juce::String(ids::arpLayers) && e.text == "b");
            }
            if (on && ! offOnA && ! SynthAudioProcessor::isCombination(i))
                withArp = i;
        }
        expect(withArp >= 0);
        if (withArp < 0)
            return;
        auto p = std::make_unique<SynthAudioProcessor>();
        p->loadSoundIntoLayer(presetNamed("Moog Bass"), 0);
        p->loadSoundIntoLayer(withArp, 1);
        expectEquals(textOf(*p, ids::arpEnabled), juce::String("On"), "its arp, the sound's");
        expectEquals(textOf(*p, ids::arpLayers), juce::String("B"), "playing its layer alone; the kept layer plays its keys as they are");

        auto q = std::make_unique<SynthAudioProcessor>();
        q->emptyLayer(0);
        q->loadSoundIntoLayer(withArp, 0);
        expectEquals(textOf(*q, ids::arpEnabled), juce::String("On"), "into an empty sound: its arp is the sound's");
        expectEquals(textOf(*q, ids::arpLayers), juce::String("A"));

        // 0.31.0: a sound without the arp into layer B; the arp on both layers before: the kept layer A alone; the arp on
        // layer B alone before: Arp off, the choice kept (the arp never left naming no layer)
        auto both = std::make_unique<SynthAudioProcessor>();
        both->loadSoundIntoLayer(presetNamed("Moog Bass"), 0);
        setText(*both, ids::arpEnabled, "On");
        setText(*both, ids::arpLayers, "A+B");
        both->loadSoundIntoLayer(presetNamed("Basic Saw"), 1);
        expectEquals(textOf(*both, ids::arpEnabled), juce::String("On"), "the kept layer's arp plays on");
        expectEquals(textOf(*both, ids::arpLayers), juce::String("A"), "A+B: the kept layer A alone");
        auto onB = std::make_unique<SynthAudioProcessor>();
        onB->loadSoundIntoLayer(presetNamed("Moog Bass"), 0);
        setText(*onB, ids::arpEnabled, "On");
        setText(*onB, ids::arpLayers, "B");
        onB->loadSoundIntoLayer(presetNamed("Basic Saw"), 1);
        expectEquals(textOf(*onB, ids::arpEnabled), juce::String("Off"), "the arp on the loaded layer alone: off");
        expectEquals(textOf(*onB, ids::arpLayers), juce::String("B"), "its choice kept");
    }
};

static SoundArpProcessorTests soundArpProcessorTests;
