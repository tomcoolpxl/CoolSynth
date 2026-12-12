// The arp's pattern screen (0.10.1): the model in plugin/panel/ArpPattern against the engine's own Arpeggiator, on its
// own clock at 120 BPM in sixteenths (a step 6000 samples at 48 kHz), the keys down at the first block's start, blocks
// of 480. Each note-on goes to the slot of the step it belongs to (no case here lets swing and ratchet push a hit past
// its step). Group "Interface". The arp and the processor live on the heap (MSVC Debug frames).
//
// The engine and the block size: generateEventsForBlock clamps a swung step's start to its block's last sample, and
// writes a ratchet's later hits at offsets past the block's end, which Part::renderChunk never plays (it stops at the
// chunk's end). So swing's starts are compared with one block a step (as StabilityAndDisconnectTests does), and at 480
// the ratchet hits past their block are counted and logged, not failed: the screen draws what the engine means to play.
//
// Doubts the code cannot settle, so the cases start the engine fresh, where screen and engine agree:
// - patternStepCounter (swing's count) resets only in prepare(): in play, after earlier steps, the first step of a
//   new chord can be the swung one; the screen draws its first step straight.
// - The Euclidean position runs on with every step while the arp is on, with no keys too, and follows the bar with a
//   host playing: a key does not restart the rhythm, so in play the first key can land on any step of it.
// - emittedStepCounter (accent's count) counts only steps that sounded: with Chance under 100 % the accents move.
// - The processor latches while the screen's Hold is on (D184); fromParameters cannot see that.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpPattern.h"
#include "synth/Arpeggiator.h"

#if JUCE_MSVC
 #define ARP_PATTERN_APART __declspec(noinline)
#else
 #define ARP_PATTERN_APART
#endif

namespace
{
    namespace ap = coolsynth::panel::arppattern;
    using Choice = coolsynth::parameters::ArpPatternChoice;

    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 480;
    constexpr int stepLength = 6000; // 48000 * 60 / 120 / 4
    constexpr float keyVelocity = 0.5f;

    struct Hit
    {
        int note = 0;
        float velocity = 0.0f;
        int offset = 0; // samples from its step's start
    };
    using Slots = std::vector<std::vector<Hit>>;

    struct Heard
    {
        Slots slots;
        int pastBlock = 0; // note-ons written past their block's end
    };

    /** The model's settings as the engine's. */
    coolsynth::synth::ArpParametersV2 engineSettings(const ap::Settings& s)
    {
        using namespace coolsynth::parameters;
        coolsynth::synth::ArpParametersV2 p;
        p.enabled = true;
        p.internalTempoBpm = 120.0f;
        p.rate = ArpRateChoice::sixteenth;
        p.pattern = static_cast<ArpPatternChoice>(s.pattern);
        p.octaveRange = s.octaves;
        p.gateLength = s.gate;
        p.swingAmount = s.swing;
        p.chance = s.chance;
        p.ratchetCount = static_cast<ArpRatchetChoice>(juce::jlimit(1, 4, s.ratchet) - 1);
        p.ratchetChance = s.ratchetChance;
        p.accentEvery = s.accentEvery == 0 ? ArpAccentEveryChoice::off : static_cast<ArpAccentEveryChoice>(s.accentEvery - 1);
        p.accentAmount = s.accentAmount;
        p.rhythm = s.euclidean ? ArpRhythmChoice::euclidean : ArpRhythmChoice::straight;
        p.euclideanPulses = s.pulses;
        p.euclideanSteps = s.steps;
        p.euclideanRotation = s.rotation;
        p.latch = s.latch;
        p.newPatterns = false;
        return p;
    }

    /** The engine's note-ons over `slotCount` steps from the keys going down, by step, in blocks of `block`. A
        note-on written past its block's end is kept at the time it was written for, and counted. */
    Heard play(const ap::Settings& s, const std::vector<int>& notes, int slotCount, std::uint64_t seed, int block = blockSize)
    {
        using namespace coolsynth::synth;
        auto arp = std::make_unique<Arpeggiator>();
        arp->prepare(sampleRate);
        arp->setParameters(engineSettings(s));
        arp->setSeedForTesting(seed);
        for (const int note : notes)
            arp->onNoteOn(note, keyVelocity, 0);

        Heard heard;
        heard.slots.resize(static_cast<std::size_t>(slotCount));
        std::vector<EngineMidiEvent> events(static_cast<std::size_t>(maxArpEventsPerBlock));
        const std::int64_t end = static_cast<std::int64_t>(slotCount) * stepLength;
        for (std::int64_t start = 0; start < end; start += block)
        {
            const int written = arp->generateEventsForBlock(block, sampleRate, events.data(), static_cast<int>(events.size()));
            for (int i = 0; i < written; ++i)
            {
                const auto& event = events[static_cast<std::size_t>(i)];
                if (event.type != EngineMidiEventType::noteOn)
                    continue;
                heard.pastBlock += event.sampleOffset >= block ? 1 : 0;
                const std::int64_t at = start + event.sampleOffset;
                const auto slot = static_cast<int>(at / stepLength);
                if (slot < slotCount)
                    heard.slots[static_cast<std::size_t>(slot)].push_back({ static_cast<int>(event.noteNumber), event.value,
                                                                            static_cast<int>(at - static_cast<std::int64_t>(slot) * stepLength) });
            }
        }
        return heard;
    }

    std::set<int> notesOf(const std::vector<Hit>& hits)
    {
        std::set<int> notes;
        for (const auto& hit : hits)
            notes.insert(hit.note);
        return notes;
    }

    juce::String at(int slot) { return "slot " + juce::String(slot); }
}

class ArpPatternTests final : public juce::UnitTest
{
public:
    ArpPatternTests() : juce::UnitTest("Arp pattern screen", "Interface") {}

    void runTest() override
    {
        upOverTwoOctaves();
        upDownOverSixteenNotes();
        randomUnderEuclid();
        randomWalk();
        chordOverTwoOctaves();
        settingsFromParameters();
    }

    ARP_PATTERN_APART void upOverTwoOctaves()
    {
        beginTest("Up over C E G and 2 octaves, swing 50 %: a 6-note cycle over 16 slots, each slot's note and start the engine's");
        ap::Settings s;
        s.pattern = static_cast<int>(Choice::up);
        s.octaves = 2;
        s.swing = 0.5f;
        const std::vector<int> notes { 60, 64, 67 };
        const auto model = ap::make(s, notes);
        expectEquals(static_cast<int>(model.steps.size()), 16);
        expectEquals(model.cycle, 6);
        expectEquals(ap::pages(model), 1);
        expectEquals(model.low, 60);
        expectEquals(model.high, 79);
        expect(! model.example);

        const auto example = ap::make(s, {});
        expect(example.example, "no notes: the example");
        expectEquals(static_cast<int>(example.steps.size()), 16);
        for (std::size_t i = 0; i < example.steps.size() && i < model.steps.size(); ++i)
            expect(example.steps[i].notes == model.steps[i].notes, "the example is C E G");

        // Blocks of 480 for the notes; one block a step for swing's starts (at 480 the engine cuts them at the block's end).
        const auto heard = play(s, notes, 16, 1);
        const auto whole = play(s, notes, 16, 1, stepLength);
        int same = 0, startsSame = 0, startsCut = 0;
        for (int slot = 0; slot < 16; ++slot)
        {
            const auto& step = model.steps[static_cast<std::size_t>(slot)];
            const auto& hits = heard.slots[static_cast<std::size_t>(slot)];
            const auto& wholeHits = whole.slots[static_cast<std::size_t>(slot)];
            expect(! step.rest && ! step.range && step.notes.size() == 1, at(slot));
            expectEquals(static_cast<int>(hits.size()), 1, at(slot));
            expectEquals(static_cast<int>(wholeHits.size()), 1, at(slot) + ", one block a step");
            if (hits.size() != 1 || wholeHits.size() != 1 || step.notes.size() != 1)
                continue;
            expectEquals(hits[0].note, step.notes[0], at(slot));
            expectEquals(wholeHits[0].note, step.notes[0], at(slot) + ", one block a step");
            same += hits[0].note == step.notes[0] ? 1 : 0;

            const float drawn = step.shift * static_cast<float>(stepLength);
            const bool starts = std::abs(static_cast<float>(wholeHits[0].offset) - drawn) <= 1.0f;
            expect(starts, at(slot) + ": starts " + juce::String(wholeHits[0].offset) + " samples in, the model " + juce::String(drawn));
            startsSame += starts ? 1 : 0;
            startsCut += std::abs(static_cast<float>(hits[0].offset) - drawn) > 1.0f ? 1 : 0;
        }
        logMessage("Up, C E G, 2 octaves, swing 50 %: " + juce::String(same) + " of 16 slots the same note; " + juce::String(startsSame)
                   + " of 16 starts the same with one block a step; at 480 the engine cut " + juce::String(startsCut) + " swung starts");
    }

    ARP_PATTERN_APART void upDownOverSixteenNotes()
    {
        beginTest("Up/Down over 16 notes and 3 octaves: 94 slots, 6 pages, each slot's note the engine's; ratchet and accent where it plays them");
        ap::Settings s;
        s.pattern = static_cast<int>(Choice::upDown);
        s.octaves = 3;
        s.ratchet = 2;
        s.ratchetChance = 0.5f;
        s.accentEvery = 4;
        s.accentAmount = 0.5f;
        const std::vector<int> notes { 48, 50, 51, 53, 55, 56, 58, 60, 62, 63, 65, 67, 68, 70, 72, 74 };
        const auto model = ap::make(s, notes);
        expectEquals(static_cast<int>(model.steps.size()), 94);
        expectEquals(model.cycle, 94);
        expectEquals(ap::pages(model), 6);
        expectEquals(model.low, 48);
        expectEquals(model.high, 98);

        const int slots = static_cast<int>(model.steps.size());
        const auto heard = play(s, notes, slots, 7);
        int same = 0, accents = 0, accentsSame = 0, single = 0, split = 0;
        for (int slot = 0; slot < slots; ++slot)
        {
            const auto& step = model.steps[static_cast<std::size_t>(slot)];
            const auto& hits = heard.slots[static_cast<std::size_t>(slot)];
            expect(step.notes.size() == 1 && step.ratchet == 2 && step.ratchetMaybe, at(slot));
            expect(! hits.empty(), at(slot) + ": the engine played nothing");
            if (hits.empty() || step.notes.size() != 1)
                continue;
            const auto played = notesOf(hits);
            expect(played == std::set<int> { step.notes[0] }, at(slot) + ": the engine played " + juce::String(hits[0].note)
                                                                + ", the model " + juce::String(step.notes[0]));
            same += played == std::set<int> { step.notes[0] } ? 1 : 0;

            const int count = static_cast<int>(hits.size());
            expect(count == 1 || count == step.ratchet, at(slot) + ": " + juce::String(count) + " hits");
            single += count == 1 ? 1 : 0;
            split += count == step.ratchet ? 1 : 0;

            const bool accented = hits[0].velocity > keyVelocity * 1.2f;
            expect(accented == step.accent, at(slot) + ": accent");
            accents += step.accent ? 1 : 0;
            accentsSame += accented == step.accent ? 1 : 0;
        }
        expect(single > 0 && split > 0, "Ratchet Chance 50 %: some steps split, some not");
        logMessage("Up/Down, 16 notes, 3 octaves: " + juce::String(same) + " of " + juce::String(slots) + " slots the same note; "
                   + juce::String(accentsSame) + " of " + juce::String(slots) + " accents alike (" + juce::String(accents)
                   + " accented); " + juce::String(split) + " split, " + juce::String(single) + " single; "
                   + juce::String(heard.pastBlock) + " ratchet hits written past their 480-sample block (a Part drops those)");
    }

    ARP_PATTERN_APART void randomUnderEuclid()
    {
        beginTest("Random under Euclid 5 of 8 rotated 1 over A C E G and 2 octaves: the rests the engine's, each note inside its step's range");
        ap::Settings s;
        s.pattern = static_cast<int>(Choice::random);
        s.octaves = 2;
        s.euclidean = true;
        s.pulses = 5;
        s.steps = 8;
        s.rotation = 1;
        const std::vector<int> notes { 57, 60, 64, 67 };
        const auto model = ap::make(s, notes);
        expectEquals(static_cast<int>(model.steps.size()), 16);
        expectEquals(model.cycle, 1);

        int rests = 0;
        for (const auto& step : model.steps)
        {
            rests += step.rest ? 1 : 0;
            if (! step.rest)
            {
                expect(step.range && step.notes.empty());
                expectEquals(step.low, 57);
                expectEquals(step.high, 79);
            }
        }
        expectEquals(rests, 6, "3 rests in each 8");

        const std::set<int> possible { 57, 60, 64, 67, 69, 72, 76, 79 };
        std::set<int> all;
        int compared = 0;
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            const auto heard = play(s, notes, 16, seed);
            for (int slot = 0; slot < 16; ++slot)
            {
                const auto& step = model.steps[static_cast<std::size_t>(slot)];
                const auto& hits = heard.slots[static_cast<std::size_t>(slot)];
                ++compared;
                if (step.rest)
                {
                    expect(hits.empty(), at(slot) + ": a rest, the engine played");
                    continue;
                }
                expectEquals(static_cast<int>(hits.size()), 1, at(slot) + ", seed " + juce::String(static_cast<juce::int64>(seed)));
                for (const auto& hit : hits)
                {
                    expect(hit.note >= step.low && hit.note <= step.high, at(slot) + ": " + juce::String(hit.note) + " outside the range");
                    expect(possible.count(hit.note) == 1, at(slot) + ": " + juce::String(hit.note) + " is not a held note");
                    all.insert(hit.note);
                }
            }
        }
        expect(all == possible, "over 20 seeds every note of the range is heard: " + juce::String(static_cast<int>(all.size())) + " of 8");
        logMessage("Random, Euclid 5/8 rotated 1: " + juce::String(compared) + " slots compared over 20 seeds, "
                   + juce::String(static_cast<int>(all.size())) + " of 8 notes heard");
    }

    ARP_PATTERN_APART void randomWalk()
    {
        beginTest("Random Walk over C E G and 3 octaves: each note inside its step's range, and the range's ends reached");
        ap::Settings s;
        s.pattern = static_cast<int>(Choice::randomWalk);
        s.octaves = 3;
        const std::vector<int> notes { 60, 64, 67 };
        const auto model = ap::make(s, notes);
        expectEquals(static_cast<int>(model.steps.size()), 16);
        expectEquals(model.cycle, 8);
        // The sweep 60 64 67 72 76 79 84 88 91: step k reaches index k + 1, so the first step already spans 60..64.
        const int sweep[] { 60, 64, 67, 72, 76, 79, 84, 88, 91 };
        for (int k = 0; k < 16; ++k)
        {
            const auto& step = model.steps[static_cast<std::size_t>(k)];
            expect(step.range, at(k));
            expectEquals(step.low, 60, at(k));
            expectEquals(step.high, sweep[std::min(k + 1, 8)], at(k));
        }

        int compared = 0;
        for (std::uint64_t seed = 1; seed <= 30; ++seed)
        {
            const auto heard = play(s, notes, 16, seed);
            for (int slot = 0; slot < 16; ++slot)
            {
                const auto& step = model.steps[static_cast<std::size_t>(slot)];
                const auto& hits = heard.slots[static_cast<std::size_t>(slot)];
                expectEquals(static_cast<int>(hits.size()), 1, at(slot));
                for (const auto& hit : hits)
                    expect(hit.note >= step.low && hit.note <= step.high,
                           at(slot) + ", seed " + juce::String(static_cast<juce::int64>(seed)) + ": " + juce::String(hit.note)
                               + " outside " + juce::String(step.low) + ".." + juce::String(step.high));
                ++compared;
            }
        }

        // Step k's top needs k + 1 steps up in a row (one chance in 2^(k + 1)): 4000 seeds reach step 7's (1 in 256).
        constexpr int fanSteps = 8;
        std::vector<int> lowest(fanSteps, 1000), highest(fanSteps, -1);
        for (std::uint64_t seed = 1; seed <= 4000; ++seed)
        {
            // seeds spread over the whole range: JUCE's Random gives near seeds near first draws, and 1 to 4000 never
            // draw a first "stay" (index 0)
            const auto heard = play(s, notes, fanSteps, seed * 0x9E3779B97F4A7C15ull);
            for (int k = 0; k < fanSteps; ++k)
                for (const auto& hit : heard.slots[static_cast<std::size_t>(k)])
                {
                    lowest[static_cast<std::size_t>(k)] = std::min(lowest[static_cast<std::size_t>(k)], hit.note);
                    highest[static_cast<std::size_t>(k)] = std::max(highest[static_cast<std::size_t>(k)], hit.note);
                }
        }
        int reached = 0;
        for (int k = 0; k < fanSteps; ++k)
        {
            const auto& step = model.steps[static_cast<std::size_t>(k)];
            expectEquals(highest[static_cast<std::size_t>(k)], step.high, at(k) + ": the range's top heard");
            expectEquals(lowest[static_cast<std::size_t>(k)], step.low, at(k) + ": the range's bottom heard");
            reached += highest[static_cast<std::size_t>(k)] == step.high && lowest[static_cast<std::size_t>(k)] == step.low ? 1 : 0;
        }
        logMessage("Random Walk, C E G, 3 octaves: " + juce::String(compared) + " slots inside their range over 30 seeds; "
                   + juce::String(reached) + " of " + juce::String(fanSteps) + " first steps reach both ends over 4000 seeds");
    }

    ARP_PATTERN_APART void chordOverTwoOctaves()
    {
        beginTest("Chord over C E G and 2 octaves: each slot's notes the engine's, an octave up every other step");
        ap::Settings s;
        s.pattern = static_cast<int>(Choice::chord);
        s.octaves = 2;
        const std::vector<int> notes { 60, 64, 67 };
        const auto model = ap::make(s, notes);
        expectEquals(static_cast<int>(model.steps.size()), 16);
        expectEquals(model.cycle, 2);
        expectEquals(model.low, 60);
        expectEquals(model.high, 79);

        const auto heard = play(s, notes, 16, 1);
        int same = 0;
        for (int slot = 0; slot < 16; ++slot)
        {
            const auto& step = model.steps[static_cast<std::size_t>(slot)];
            const auto& hits = heard.slots[static_cast<std::size_t>(slot)];
            const std::set<int> drawn(step.notes.begin(), step.notes.end());
            expectEquals(static_cast<int>(step.notes.size()), 3, at(slot));
            expect(notesOf(hits) == drawn, at(slot));
            expectEquals(static_cast<int>(hits.size()), static_cast<int>(step.notes.size()), at(slot));
            same += notesOf(hits) == drawn ? 1 : 0;
        }
        logMessage("Chord, C E G, 2 octaves: " + juce::String(same) + " of 16 slots the same notes");
    }

    ARP_PATTERN_APART void settingsFromParameters()
    {
        beginTest("fromParameters: the sound's arp and a layer's, in the engine's units");
        namespace ids = coolsynth::parameters::ids;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& state = synth->getValueTreeState();
        const auto set = [this, &state](const char* layerAId, float value)
        {
            auto* p = state.getParameter(ids::arpOfLayer(ids::soundArp, layerAId));
            expect(p != nullptr, layerAId);
            if (p != nullptr)
                p->setValueNotifyingHost(p->convertTo0to1(value));
        };
        set(ids::arpPattern, 9.0f);        // Random Walk
        set(ids::arpOctaveRange, 3.0f);
        set(ids::arpGate, 0.98f);          // the engine plays 0.95
        set(ids::arpSwing, 0.3f);
        set(ids::arpChance, 0.8f);
        set(ids::arpRatchetCount, 2.0f);   // x3
        set(ids::arpRatchetChance, 0.4f);
        set(ids::arpAccentEvery, 2.0f);    // /3
        set(ids::arpAccentAmount, 0.25f);
        set(ids::arpRhythm, 1.0f);         // Euclidean
        set(ids::arpEuclideanPulses, 5.0f);
        set(ids::arpEuclideanSteps, 12.0f);
        set(ids::arpEuclideanRotation, 3.0f);
        set(ids::arpLatch, 1.0f);

        const auto sound = ap::fromParameters(state, ids::soundArp);
        expectEquals(sound.pattern, 9);
        expectEquals(sound.octaves, 3);
        expectWithinAbsoluteError(sound.gate, 0.95f, 1.0e-4f);
        expectWithinAbsoluteError(sound.swing, 0.3f, 1.0e-4f);
        expectWithinAbsoluteError(sound.chance, 0.8f, 1.0e-4f);
        expectEquals(sound.ratchet, 3);
        expectWithinAbsoluteError(sound.ratchetChance, 0.4f, 1.0e-4f);
        expectEquals(sound.accentEvery, 3);
        expectWithinAbsoluteError(sound.accentAmount, 0.25f, 1.0e-4f);
        expect(sound.euclidean);
        expectEquals(sound.pulses, 5);
        expectEquals(sound.steps, 12);
        expectEquals(sound.rotation, 3);
        expect(sound.latch);

        const auto layerB = ap::fromParameters(state, 1); // untouched: the defaults
        expectEquals(layerB.pattern, 0);
        expectEquals(layerB.octaves, 1);
        expectWithinAbsoluteError(layerB.gate, 0.5f, 1.0e-4f);
        expectWithinAbsoluteError(layerB.swing, 0.0f, 1.0e-4f);
        expectEquals(layerB.ratchet, 1);
        expectWithinAbsoluteError(layerB.ratchetChance, 0.0f, 1.0e-4f);
        expectEquals(layerB.accentEvery, 0);
        expect(! layerB.euclidean);
        expectEquals(layerB.pulses, 4);
        expectEquals(layerB.steps, 8);
        expect(! layerB.latch);
        logMessage("fromParameters: 14 settings of the sound's arp and 11 of layer B's compared");
    }
};

static ArpPatternTests arpPatternTests;
