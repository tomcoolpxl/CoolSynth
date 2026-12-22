#include "plugin/panel/ArpPattern.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>

#include <juce_audio_processors/juce_audio_processors.h>

#include "parameters/ParameterIDs.h"
#include "synth/ArpChoices.h"
#include "synth/EuclideanRhythm.h"

/*
    What the engine does, read from Arpeggiator.cpp, and what the model takes from it:

    The sweep: index i is working-set note i % n, i / n octaves up (n notes, `total` = n * octaves). Up, As Played,
    Down, Up/Down, Converge, Diverge, Inside and Outside pick a sweep index from melodicStepIndex, which counts the
    picks. The sweep is not low to high when the notes span more than an octave (48..74 over 3 octaves goes 48..74,
    60..86, 72..98); the model follows the sweep, never a sorted list.

    A Euclidean rest picks nothing: the pattern, the swing's count and the accent's count stay where they were.

    Swing (engine 2a4f53f, CoolSynth 0.10.4): melodicStepIndex, the walk's count of picks (a pick whose note falls
    outside 0..127 too); an odd count starts swing * half a step late. The screen takes the phase from the live
    record's count (swingPhaseAt). Accent: emittedStepCounter counts the steps that sounded; a step whose count % N is 0
    is accented. Ratchet: the gate split into `ratchet` equal hits when Ratchet Chance lets it.

    Chord: every working-set note, (melodicStepIndex % octaves) octaves up; out-of-range notes left out of the chord.

    Random: an octave and a note drawn each step, so any note of the sweep. Random Walk: randomWalkIndex starts at 0
    and each pick first moves it (half up, a quarter down, a quarter stays; below 0 it bounces to 1, past the top to
    total - 2), then plays it. So the first pick already lands on 0 or 1, and pick k (from 0) can reach the indices
    0..min(k + 1, total - 1), every one of them (staying fills the gaps). Its range is the lowest and highest note of
    those indices; it opens fully at pick total - 2.

    Where the engine's phase can differ from the screen's start (the screen draws the pattern as set, from its start):
    - The Euclidean position runs on with every step while the arp is on, keys or none, and with a host playing it
      follows the bar; a key does not restart it.
    - melodicStepIndex restarts when a key goes down with nothing held, on a pattern change and when the arp switches
      on; a key added to a held chord keeps the walk where it was.
    - emittedStepCounter restarts with every key change; a step failing Chance does not count, so with Chance under
      100 % the accents move (the model assumes every step passes).
*/
namespace coolsynth::panel::arppattern
{
    namespace
    {
        using Choice = coolsynth::parameters::ArpPatternChoice;
        namespace ids = coolsynth::parameters::ids;

        constexpr int maxSlots = slotsPerPage * maxPages; // 1024: e.g. Up/Down over 16 notes and 3 octaves under a
                                                          // 3 of 16 Euclid would need 1504

        bool inMidi(int note) noexcept { return note >= 0 && note <= 127; }

        /** The engine's convergeIndex: 0, last, 1, last - 1 ... */
        int convergeIndex(int stepIndex, int length) noexcept
        {
            if (length <= 1)
                return 0;
            const int pair = stepIndex / 2;
            return (stepIndex & 1) != 0 ? (length - 1 - pair) : pair;
        }

        /** The engine's divergeIndex: from the middle outwards. */
        int divergeIndex(int stepIndex, int length) noexcept
        {
            if (length <= 1)
                return 0;
            const int mid = length / 2;
            const int pair = stepIndex / 2;
            const int index = (stepIndex & 1) != 0 ? (mid - 1 - pair) : (mid + pair);
            return juce::jlimit(0, length - 1, index);
        }

        /** The engine's clamps, where it applies them. */
        Settings clamped(Settings s) noexcept
        {
            s.pattern = juce::jlimit(0, coolsynth::parameters::arpPatternChoiceCount - 1, s.pattern);
            s.octaves = juce::jlimit(1, 3, s.octaves);
            s.gate = juce::jlimit(0.05f, 0.95f, s.gate);
            s.swing = juce::jlimit(0.0f, 0.75f, s.swing);
            s.ratchet = juce::jlimit(1, 4, s.ratchet);
            s.ratchetChance = juce::jlimit(0.0f, 1.0f, s.ratchetChance);
            if (s.accentEvery != 2 && s.accentEvery != 3 && s.accentEvery != 4)
                s.accentEvery = 0;
            s.steps = juce::jlimit(1, coolsynth::synth::maxEuclideanSteps, s.steps);
            s.pulses = juce::jlimit(0, s.steps, s.pulses);
            s.chance = juce::jlimit(0.0f, 1.0f, s.chance);
            s.accentAmount = juce::jlimit(0.0f, 1.0f, s.accentAmount);
            return s;
        }

        /** Sweep index `index`: working-set note index % n, index / n octaves up (may fall outside 0..127). */
        int sweepNote(const std::vector<int>& held, int index) noexcept
        {
            const int n = static_cast<int>(held.size());
            return held[static_cast<std::size_t>(index % n)] + 12 * (index / n);
        }

        /** The sweep index pick `pick` plays, for the patterns with one fixed note a step. */
        int sweepIndex(Choice pattern, int pick, int n, int octaves) noexcept
        {
            const int total = n * octaves;
            const int step = pick % total;
            switch (pattern)
            {
                case Choice::down:
                    return ((octaves - 1) - step / n) * n + (n - 1) - step % n;
                case Choice::upDown:
                {
                    const int length = total > 1 ? 2 * total - 2 : 1;
                    const int reflected = pick % length;
                    return reflected >= total ? (2 * total - 2) - reflected : reflected;
                }
                case Choice::converge:
                    return convergeIndex(step, total);
                case Choice::diverge:
                    return divergeIndex(step, total);
                case Choice::inside:
                    return (step / n) * n + convergeIndex(step % n, n);
                case Choice::outside:
                    return (step / n) * n + (n - 1) - convergeIndex(step % n, n);
                case Choice::up:
                case Choice::asPlayed:
                default:
                    // 0.35.0's orders: the engine's own walk (ArpChoices.h)
                    return coolsynth::parameters::isArpOrder0350(pattern) ? coolsynth::parameters::arpOrderIndex(pattern, pick, total) : step;
            }
        }

        /** The notes' cycle in played steps; Random Walk's: the picks until its range is fully open. */
        int cycleOf(Choice pattern, int n, int octaves) noexcept
        {
            const int total = n * octaves;
            switch (pattern)
            {
                case Choice::upDown:     return total > 1 ? 2 * total - 2 : 1;
                case Choice::chord:      return octaves;
                case Choice::random:     return 1;
                case Choice::randomWalk: return juce::jmax(1, total - 1);
                default:                 return coolsynth::parameters::isArpOrder0350(pattern) ? coolsynth::parameters::arpOrderCycle(pattern, total) : total;
            }
        }

        /** The slots of one whole run: the rhythm and the notes both back at their start (Random Walk: its range
            open, on a whole rhythm cycle); 16 at least, the rest filled by going on; 64 pages at most. */
        int slotCount(const Settings& s, Choice pattern, int cycle, const std::array<bool, coolsynth::synth::maxEuclideanSteps>& rhythm) noexcept
        {
            std::int64_t run = cycle;
            if (s.euclidean)
            {
                int pulses = 0;
                for (int i = 0; i < s.steps; ++i)
                    pulses += rhythm[static_cast<std::size_t>(i)] ? 1 : 0;

                if (pulses == 0)
                    run = s.steps; // nothing plays
                else if (pattern == Choice::randomWalk)
                    run = static_cast<std::int64_t>((cycle + pulses - 1) / pulses) * s.steps;
                else
                    run = static_cast<std::int64_t>(s.steps) * cycle / std::gcd(pulses, cycle);
            }
            return static_cast<int>(std::clamp<std::int64_t>(run, slotsPerPage, maxSlots));
        }
    }

    Settings fromParameters(juce::AudioProcessorValueTreeState& state)
    {
        // As SynthAudioProcessor hands them to the engine: the raw values, choices rounded to their index. 0.29.0: one
        // arp for the sound; no ratchet and no accent any more, so their own settings stay at their off values here
        // (Ratchet 1, Accent Every 0), and the drawing code keeps them for its own tests
        const auto value = [&state](const char* id, float fallback)
        {
            const auto* raw = state.getRawParameterValue(id);
            return raw != nullptr ? raw->load() : fallback;
        };
        const auto index = [&value](const char* id, int fallback)
        {
            return static_cast<int>(std::lround(value(id, static_cast<float>(fallback))));
        };

        Settings s;
        s.pattern = index(ids::arpPattern, 0);
        s.octaves = index(ids::arpOctaveRange, 1);
        s.gate = value(ids::arpGate, 0.5f);
        s.swing = value(ids::arpSwing, 0.0f);
        s.chance = value(ids::arpChance, 1.0f);
        s.ratchet = 1;
        s.ratchetChance = 0.0f;
        s.accentEvery = 0;
        s.accentAmount = 0.0f;
        s.euclidean = index(ids::arpRhythm, 0) == static_cast<int>(coolsynth::parameters::ArpRhythmChoice::euclidean);
        s.pulses = index(ids::arpEuclideanPulses, 4);
        s.steps = index(ids::arpEuclideanSteps, 8);
        // Offset (-8 to +8) is the old Rotation turned round: Rotation = -Offset, modulo the trigger loop's Length
        // (prep-0290-settled.md); the note loop is not drawn
        const int length = juce::jlimit(1, coolsynth::synth::maxEuclideanSteps, s.steps);
        s.rotation = ((-index(ids::arpOffset, 0)) % length + length) % length;
        // The processor also latches while the screen's Hold is on (D184); that is not a parameter and not read here.
        s.latch = value(ids::arpLatch, 0.0f) >= 0.5f;
        return clamped(s);
    }

    std::vector<int> workingSet(const Settings& settings, const std::vector<int>& notes)
    {
        std::vector<int> line;
        line.reserve(notes.size());
        for (const int note : notes)
            if (inMidi(note))
                line.push_back(note);

        if (settings.latch)
        {
            // Every press a step, a key again too; the line drops its oldest past 64.
            if (static_cast<int>(line.size()) > maxLatchedNotes)
                line.erase(line.begin(), line.end() - maxLatchedNotes);
        }
        else
        {
            // Held keys: each once, its last press counting; past 16 the oldest goes.
            std::vector<int> keys;
            keys.reserve(line.size());
            for (const int note : line)
            {
                keys.erase(std::remove(keys.begin(), keys.end(), note), keys.end());
                keys.push_back(note);
            }
            if (static_cast<int>(keys.size()) > maxHeldNotes)
                keys.erase(keys.begin(), keys.end() - maxHeldNotes);
            line = std::move(keys);
        }

        if (settings.pattern == static_cast<int>(Choice::asPlayed))
            return line;

        // The other patterns: each note once, of the 16 pressed last, low to high (buildOrderedWorkingSet).
        std::vector<int> once;
        once.reserve(maxHeldNotes);
        for (auto it = line.rbegin(); it != line.rend() && static_cast<int>(once.size()) < maxHeldNotes; ++it)
            if (std::find(once.begin(), once.end(), *it) == once.end())
                once.push_back(*it);
        std::sort(once.begin(), once.end());
        return once;
    }

    Pattern make(const Settings& settingsIn, const std::vector<int>& notes, int firstPick, int swingPhase)
    {
        const Settings s = clamped(settingsIn);
        const auto kind = static_cast<Choice>(s.pattern);

        Pattern pattern;
        pattern.example = notes.empty();
        pattern.firstPick = pattern.example ? 0 : std::max(0, firstPick);
        pattern.swingPhase = pattern.example ? 0 : swingPhase < 0 ? (pattern.firstPick & 1) : (swingPhase & 1);
        const auto held = workingSet(s, pattern.example ? exampleNotes() : notes);
        const int n = static_cast<int>(held.size());
        const int total = n * s.octaves;
        const auto rhythm = coolsynth::synth::makeEuclideanCycle(s.pulses, s.steps, s.rotation);

        pattern.cycle = n > 0 ? cycleOf(kind, n, s.octaves) : 0;
        const int slots = n > 0 ? slotCount(s, kind, pattern.cycle, rhythm) : slotsPerPage;
        pattern.steps.reserve(static_cast<std::size_t>(slots));

        int picks = 0;   // the engine's picks from the start: melodicStepIndex and patternStepCounter
        int sounded = 0; // the steps that sounded: emittedStepCounter
        bool anySounds = false;

        for (int slot = 0; slot < slots; ++slot)
        {
            Step step;
            if (s.euclidean && ! rhythm[static_cast<std::size_t>(slot % s.steps)])
            {
                step.rest = true;
                pattern.steps.push_back(std::move(step));
                continue;
            }
            if (n == 0) // every key outside 0..127: the engine picks nothing
            {
                pattern.steps.push_back(std::move(step));
                continue;
            }

            step.shift = ((pattern.swingPhase + picks) & 1) != 0 ? s.swing * 0.5f : 0.0f; // the engine's walk count's parity
            const int pick = pattern.firstPick + picks++;

            if (kind == Choice::chord)
            {
                const int shift = 12 * (pick % s.octaves);
                for (const int note : held)
                    if (inMidi(note + shift))
                        step.notes.push_back(note + shift);
            }
            else if (kind == Choice::random || kind == Choice::randomWalk)
            {
                const int last = kind == Choice::random ? total - 1 : juce::jmin(pick + 1, total - 1);
                for (int i = 0; i <= last; ++i)
                {
                    const int note = sweepNote(held, i);
                    if (! inMidi(note))
                        continue;
                    step.low = step.range ? juce::jmin(step.low, note) : note;
                    step.high = step.range ? juce::jmax(step.high, note) : note;
                    step.range = true;
                }
            }
            else
            {
                const int note = sweepNote(held, sweepIndex(kind, pick, n, s.octaves));
                if (inMidi(note))
                    step.notes.push_back(note);
            }

            if (! step.notes.empty())
            {
                step.low = *std::min_element(step.notes.begin(), step.notes.end());
                step.high = *std::max_element(step.notes.begin(), step.notes.end());
            }

            if (step.range || ! step.notes.empty())
            {
                step.accent = s.accentEvery > 0 && sounded % s.accentEvery == 0;
                ++sounded;
                if (s.ratchet > 1 && s.ratchetChance > 0.0f)
                {
                    step.ratchet = s.ratchet;
                    step.ratchetMaybe = s.ratchetChance < 1.0f;
                }
                pattern.low = anySounds ? juce::jmin(pattern.low, step.low) : step.low;
                pattern.high = anySounds ? juce::jmax(pattern.high, step.high) : step.high;
                anySounds = true;
            }
            pattern.steps.push_back(std::move(step));
        }
        return pattern;
    }

    int swingPhaseAt(const Pattern& pattern, int slot, int steps)
    {
        const int slots = static_cast<int>(pattern.steps.size());
        if (pattern.example || slot < 0 || slot >= slots)
            return pattern.swingPhase;
        int before = 0; // the played slots before it
        for (int k = 0; k < slot; ++k)
            before += pattern.steps[static_cast<std::size_t>(k)].rest ? 0 : 1;
        const int pick = pattern.steps[static_cast<std::size_t>(slot)].rest ? steps : steps - 1;
        return ((pick - before) % 2 + 2) % 2;
    }

    int pages(const Pattern& pattern)
    {
        const int slots = static_cast<int>(pattern.steps.size());
        return juce::jmax(1, (slots + slotsPerPage - 1) / slotsPerPage);
    }

    namespace
    {
        /** Where the engine's step lies in a pattern: its slot, whether the slot holds that very step of the notes'
            cycle, and the firstPick that would make it hold it. */
        struct Found
        {
            int slot = -1;
            bool exact = true;
            int firstPick = 0;
        };

        Found locate(const Settings& s, const Pattern& pattern, int picked, int euclidStep)
        {
            Found found;
            found.firstPick = pattern.firstPick;
            const int slots = static_cast<int>(pattern.steps.size());
            const int cycle = pattern.cycle;
            if (pattern.example || slots == 0 || cycle <= 0)
                return found;
            const auto kind = static_cast<Choice>(s.pattern);

            // The pick each slot holds (the engine's melodicStepIndex from the walk's start), -1 on a rest; and its
            // place among the slots' picks, from 0.
            std::vector<int> pickAt(static_cast<std::size_t>(slots), -1), indexAt(static_cast<std::size_t>(slots), -1);
            int picks = 0;
            for (int k = 0; k < slots; ++k)
                if (! pattern.steps[static_cast<std::size_t>(k)].rest)
                {
                    indexAt[static_cast<std::size_t>(k)] = picks;
                    pickAt[static_cast<std::size_t>(k)] = pattern.firstPick + picks++;
                }

            // Two picks play the same step of the notes' cycle; Random Walk's are the same once its range is open (from
            // pick cycle - 1 on), else only the same pick (its range still opening).
            const auto same = [&](int a, int b)
            {
                if (kind == Choice::randomWalk)
                    return a == b || (a >= cycle - 1 && b >= cycle - 1);
                return a % cycle == b % cycle;
            };
            // the firstPick that puts pick `p` at the slot whose place among the picks is `index`
            const auto aligning = [&](int p, int index)
            {
                const int first = p - index;
                return kind == Choice::randomWalk ? juce::jmax(0, first) : ((first % cycle) + cycle) % cycle;
            };

            if (! s.euclidean)
            {
                if (picked <= 0)
                    return found;
                const int p = juce::jmax(0, picked - 1 - pattern.firstPick);
                if (kind == Choice::randomWalk)
                {
                    const int open = juce::jlimit(0, slots - 1, cycle - 1);
                    found.slot = p < slots ? p : open + (p - open) % (slots - open);
                    return found;
                }
                const int whole = slots - slots % cycle; // the whole cycles that fit in the slots
                found.slot = p % (whole > 0 ? whole : slots);
                return found;
            }

            if (euclidStep < 0 || euclidStep >= s.steps)
                return found;
            const auto rhythm = coolsynth::synth::makeEuclideanCycle(s.pulses, s.steps, s.rotation);
            int first = -1;
            if (rhythm[static_cast<std::size_t>(euclidStep)])
            {
                // a pulse: pick picked - 1 played there
                const int p = picked - 1;
                const Step* played = nullptr;
                if (p >= 0)
                    for (int k = 0; k < slots && played == nullptr; ++k)
                        if (const int q = pickAt[static_cast<std::size_t>(k)]; q >= 0 && same(q, p))
                            played = &pattern.steps[static_cast<std::size_t>(k)];
                int sameNotes = -1;
                for (int k = euclidStep; k < slots; k += s.steps)
                {
                    const int q = pickAt[static_cast<std::size_t>(k)];
                    if (q < 0)
                        continue;
                    if (first < 0)
                        first = k;
                    if (p >= 0 && same(q, p))
                    {
                        found.slot = k;
                        return found;
                    }
                    const auto& step = pattern.steps[static_cast<std::size_t>(k)];
                    if (sameNotes < 0 && played != nullptr && step.range == played->range && step.notes == played->notes && step.low == played->low
                        && step.high == played->high)
                        sameNotes = k;
                }
                found.slot = sameNotes >= 0 ? sameNotes : first;
                found.exact = p < 0 || first < 0;
                if (! found.exact)
                    found.firstPick = aligning(p, indexAt[static_cast<std::size_t>(first)]);
                return found;
            }
            // a rest: the next pick is `picked` (from 0), the rest lit is the one before it where the screen has one
            const int next = juce::jmax(0, picked);
            int firstNextIndex = -1;
            for (int k = euclidStep; k < slots; k += s.steps)
            {
                int at = (k + 1) % slots;
                while (pickAt[static_cast<std::size_t>(at)] < 0 && at != k)
                    at = (at + 1) % slots;
                const int q = pickAt[static_cast<std::size_t>(at)];
                if (first < 0)
                {
                    first = k;
                    firstNextIndex = q >= 0 ? indexAt[static_cast<std::size_t>(at)] : -1;
                }
                if (q >= 0 && same(q, next))
                {
                    found.slot = k;
                    return found;
                }
            }
            found.slot = first;
            found.exact = first < 0 || firstNextIndex < 0;
            if (! found.exact)
                found.firstPick = aligning(next, firstNextIndex);
            return found;
        }
    }

    int playingSlot(const Settings& settings, const Pattern& pattern, int picked, int euclidStep)
    {
        return locate(clamped(settings), pattern, picked, euclidStep).slot;
    }

    int alignedFirstPick(const Settings& settings, const Pattern& pattern, int picked, int euclidStep)
    {
        return locate(clamped(settings), pattern, picked, euclidStep).firstPick;
    }
}
