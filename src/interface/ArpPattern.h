#pragma once

#include <vector>

namespace juce
{
    class AudioProcessorValueTreeState;
}

/*
    The arpeggiator's pattern as the pattern screen draws it (0.10.1): the pattern as set, one whole cycle; from 0.10.2
    also the step playing, placed from the engine's live record by playingSlot(). A pure model of coolsynth::synth::Arpeggiator (external/coolsynth-engine/src/synth/Arpeggiator.cpp),
    which ArpPatternTests checks against the engine itself.

    The screen's slots follow the step clock, one slot a step. A Euclidean rest takes a slot and plays nothing; it does
    not move the pattern on (the engine picks no note on a rest). A played step takes the pattern's next note.

    It draws from the start: the first played step is the pattern's first note, unswung, accented when Accent Every is
    on. The engine plays it so from the first key after loading; later the swing's and the Euclidean rhythm's phase
    can differ (ArpPattern.cpp's top comment says when).
*/
namespace coolsynth::ui::arppattern
{
    inline constexpr int slotsPerPage = 16;
    inline constexpr int maxPages = 64;    // a cycle longer than 64 pages of 16 is cut there
    inline constexpr int maxHeldNotes = 16;    // as the engine's maxArpHeldNotes
    inline constexpr int maxLatchedNotes = 64; // as the engine's maxArpLatchedNotes

    /** One arp's settings, as the engine plays them (its own clamps applied). */
    struct Settings
    {
        int pattern = 0;            // ArpPatternChoice as int, 0 Up .. 10 Chord
        int octaves = 1;            // 1..3
        float gate = 0.5f;          // a fraction of a step, 0.05..0.95 as the engine clamps it
        float swing = 0.0f;         // the engine's swingAmount, 0..0.75: an odd step starts swing * 0.5 of a step late
        int ratchet = 1;            // 1 (Off) .. 4
        float ratchetChance = 1.0f; // 0..1; the parameter's own default is 0, which never ratchets
        int accentEvery = 0;        // 0 (Off), 2, 3, 4
        bool euclidean = false;
        int pulses = 4, steps = 8, rotation = 0;
        bool latch = false;
        float chance = 1.0f;        // Chance, 0..1: a step that fails it plays nothing (the model draws every step)
        float accentAmount = 0.0f;  // Accent, 0..1: an accented step's velocity times 1 + this

        bool operator==(const Settings&) const = default;
    };

    struct Step
    {
        bool rest = false;          // a Euclidean rest: drawn empty
        bool range = false;         // Random or Random Walk: a span, not notes (notes stays empty)
        std::vector<int> notes;     // the notes it plays: one; all of them for the Chord pattern; empty for a range, and
                                    // empty on a played step whose notes all fall outside 0..127 (it plays nothing)
        int low = 0, high = 0;      // the lowest and highest note it can play
        bool accent = false;
        int ratchet = 1;            // splits drawn: the ratchet's count; 1 when Off or Ratchet Chance is 0
        bool ratchetMaybe = false;  // Ratchet Chance under 100 %: drawn paler
        float shift = 0.0f;         // swing: how far into the step it starts, as a fraction of a step
    };

    struct Pattern
    {
        std::vector<Step> steps;    // every slot of one whole cycle, rests included
        int cycle = 0;              // the notes' cycle in played steps (Random Walk: the steps until its range is open)
        int low = 0, high = 0;      // the lowest and highest note of all steps
        bool example = false;       // drawn from exampleNotes(): no notes known
        int firstPick = 0;          // the pick its first played slot holds (0.10.2): under a Euclidean rhythm the
                                    // engine's walk can start at any place of the rhythm (alignedFirstPick)
        int swingPhase = 0;         // 0.10.4: the swing's parity of its first played slot (1: swung); the engine swings
                                    // by its walk's step count, which the screen takes from swingPhaseAt
    };

    /** The settings the engine gets from the sound's arp (0.29.0: the only one), read as SynthAudioProcessor hands them
        on, then clamped as the engine clamps them. Ratchet and Accent stay at their off values (the engine has none
        since 0.29.0); Rotation is -Offset modulo the trigger loop's Length. */
    Settings fromParameters(juce::AudioProcessorValueTreeState& state);

    /** C E G, drawn while no notes are known (0.10.1 never knows them). */
    inline std::vector<int> exampleNotes() { return { 60, 64, 67 }; }

    /** The notes the engine walks over, in its order: As Played the line as pressed (under Latch every press, up to
        64; else each key once, its last press counting, 16 at most); every other pattern each note once, of the 16
        pressed last, low to high. Notes outside 0..127 are left out, as the engine ignores them. */
    std::vector<int> workingSet(const Settings& settings, const std::vector<int>& notes);

    /** The pattern over `notes`: held or latched keys in press order; empty draws exampleNotes(). `firstPick`: the
        pick its first played slot holds (0 the walk's start, as set; see alignedFirstPick). `swingPhase`: 1 when its
        first played slot is swung (swingPhaseAt); -1 takes firstPick's parity. */
    Pattern make(const Settings& settings, const std::vector<int>& notes, int firstPick = 0, int swingPhase = -1);

    /** The swingPhase (make()) that swings `slot` of `pattern` as the engine swings the step it holds (0.10.4): the
        engine swings by its walk's count, `steps` the picks since its walk last started (the live record's). A played
        slot holds pick steps - 1, a rest waits for pick steps; the phase is that pick less the played slots before
        it, mod 2. */
    int swingPhaseAt(const Pattern& pattern, int slot, int steps);

    /** Pages of 16 slots, at least 1. */
    int pages(const Pattern& pattern);

    /** The slot of `pattern` (made by make() with `settings` over the notes the arp walks now) holding the step the
        engine's arp just played, from its live record (0.10.2, D504; the engine's Arpeggiator::liveView): `steps` the
        picks since its walk last started (the first is 1), `euclidStep` the Euclidean rhythm's slot just played (-1
        straight, or none yet). -1 for none: no notes known (the example), or nothing played yet.

        Straight: pick p (steps - 1) is slot p, round the whole cycles that fit in the slots (a 6-step cycle in 16 slots
        runs over the first 12); Random Walk once its range is open loops over the open slots. Euclidean: the engine's
        rhythm runs on with every step, keys or none, so its slot need not be where the screen's pattern has the pick;
        the slot is at the rhythm's place, and of those the one with the same pick in the notes' cycle, else the same
        notes, else the first. A rest played lights a rest: the one before the next pick where it can. */
    int playingSlot(const Settings& settings, const Pattern& pattern, int steps, int euclidStep);

    /** Under a Euclidean rhythm, the firstPick (make()) that puts the step the engine just played at its place of the
        rhythm: the engine's rhythm runs on with every step, keys or none, so a walk starting on a new chord can meet the
        rhythm anywhere, and with a pulse count sharing a factor with the notes' cycle (4 of 8 over 6 notes) half the
        places hold no slot with that pick. The pattern's own when it already holds one, and when straight. */
    int alignedFirstPick(const Settings& settings, const Pattern& pattern, int steps, int euclidStep);
}

// The panel's own name for it while the panel is still built (it goes with the panel, remove-panel stage 6).
namespace coolsynth::panel { namespace arppattern = coolsynth::ui::arppattern; }
