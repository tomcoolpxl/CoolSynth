#pragma once

#include <vector>

namespace juce
{
    class AudioProcessorValueTreeState;
}

/*
    The arpeggiator's pattern as the pattern screen draws it (0.10.1): the pattern as set, one whole cycle, not the
    step playing. A pure model of coolsynth::synth::Arpeggiator (external/coolsynth-engine/src/synth/Arpeggiator.cpp),
    which ArpPatternTests checks against the engine itself.

    The screen's slots follow the step clock, one slot a step. A Euclidean rest takes a slot and plays nothing; it does
    not move the pattern on (the engine picks no note on a rest). A played step takes the pattern's next note.

    It draws from the start: the first played step is the pattern's first note, unswung, accented when Accent Every is
    on. The engine plays it so from the first key after loading; later the swing's and the Euclidean rhythm's phase
    can differ (ArpPattern.cpp's top comment says when).
*/
namespace coolsynth::panel::arppattern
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
    };

    /** The settings the engine gets from the sound's arp (arp ids::soundArp) or a layer's own (0 A, 1 B), read as
        SynthAudioProcessor hands them on, then clamped as the engine clamps them. The layer's Own arp switch decides
        which arp a layer plays; that is the caller's to read. */
    Settings fromParameters(juce::AudioProcessorValueTreeState& state, int arp);

    /** C E G, drawn while no notes are known (0.10.1 never knows them). */
    inline std::vector<int> exampleNotes() { return { 60, 64, 67 }; }

    /** The notes the engine walks over, in its order: As Played the line as pressed (under Latch every press, up to
        64; else each key once, its last press counting, 16 at most); every other pattern each note once, of the 16
        pressed last, low to high. Notes outside 0..127 are left out, as the engine ignores them. */
    std::vector<int> workingSet(const Settings& settings, const std::vector<int>& notes);

    /** The pattern over `notes`: held or latched keys in press order; empty draws exampleNotes(). */
    Pattern make(const Settings& settings, const std::vector<int>& notes);

    /** Pages of 16 slots, at least 1. */
    int pages(const Pattern& pattern);
}
