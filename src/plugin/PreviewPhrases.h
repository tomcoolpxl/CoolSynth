#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

/*
    The browser's preview phrases (WP10 chunk 10; D390, D392, D415; docs/design/interface-packages/WP10-proposals.md):
    one phrase for each of the bank's ten kinds, two bars of 4/4, written in beats from the phrase's start; middle C is
    C4 (MIDI 60); a velocity of 100 where the page gives none. A sound with no kind, or a kind the bank does not have,
    gets the Keys phrase (D415). The tempo is the host's while a host plays, 120 otherwise (D415).

    PhrasePlayer plays one on the audio thread: the message thread asks for a phrase or for silence through a counter
    and the phrase wanted, lock-free (the last ask wins); the audio thread reads them at the top of a block and writes
    the phrase's notes into that block's MIDI at their own samples, and every note it started ends when the phrase is
    stopped or replaced.

    A phrase after a pick (Preview in the sound browser, D716) belongs to one sound, by its count: it waits until the
    engine plays that sound and its recordings are in memory, and gives way for good to the player's own keys, to a later
    sound and to whatever else PickGate says. The audition's ▶ asks for none of that.
*/
namespace coolsynth::preview
{
    struct PhraseNote
    {
        int note = 60;       // MIDI note, C4 = 60
        int velocity = 100;  // 1 to 127
        double start = 0.0;  // in beats from the phrase's start
        double end = 0.0;    // in beats; a note ends before another starts at the same beat
    };

    /** Two bars of 4/4. */
    inline constexpr double phraseBeats = 8.0;
    /** The tempo when no host plays (D415). */
    inline constexpr double defaultTempo = 120.0;

    /** The phrases in the order of soundKinds() (BankFile.h): Bass, Lead, Pad, Keys, Pluck & Bell, Strings,
        Brass & Winds, Drums & Hits, Arp & Sequence, Texture & FX. */
    [[nodiscard]] const std::vector<PhraseNote>& phrase(int index);
    [[nodiscard]] int phraseCount() noexcept;
    /** The phrase for a sound's kind: its place in soundKinds(), or the Keys phrase's for none (D415). */
    [[nodiscard]] int phraseIndexFor(const juce::String& kind);
    /** The tempo a preview plays at: the host's while it plays, 120 otherwise (D415). */
    [[nodiscard]] double previewTempo(bool hostPlaying, double hostBpm) noexcept;

    /** What the audio thread knows in a block, for a phrase after a pick. */
    struct PickGate
    {
        std::uint32_t sound = 0;     // the count of the sound this block's settings are of
        bool taken = false;          // the engine plays that sound (it takes a new one up to 10 ms after quick loads)
        bool loading = false;        // a recorded instrument of it is still being read in: keys are dropped
        bool filesLoading = false;   // a file of the player's own is not in memory: being read in, or not there
        bool arpHolds = false;       // its arp and Hold are on, or a latched line plays on in it: the notes would never end
        bool refused = false;        // no phrase now, whatever the sound: the player plays, a bounce, a bypass
        std::uint32_t milliseconds = 0; // the clock playAfterPick was given
    };

    class PhrasePlayer final
    {
    public:
        // ---- Message thread ----
        /** The phrase `index` from its start, in the next block; one sounding is stopped first. */
        void play(int index) noexcept;
        /** One note, velocity 100, held `seconds` then released, whatever the tempo (a sample's preview on the
            Samples tab, WP10 chunk 11: C3, MIDI 48, for a second); one sounding is stopped first. */
        void playNote(int note, double seconds) noexcept;
        /** The phrase `index` once sound number `sound` plays and is ready (PickGate); one sounding is stopped first.
            `milliseconds`: the clock now. */
        void playAfterPick(int index, std::uint32_t sound, std::uint32_t milliseconds) noexcept;
        /** True while the phrase asked for last is one after a pick, waiting or sounding. Any thread. */
        [[nodiscard]] bool pickPlaying() const noexcept { return askedAfterPick && playing(); }
        /** Silence: the notes sounding end in the next block. */
        void stop() noexcept;
        /** True from play() until the phrase's last note has ended or stop() is called. Any thread. */
        [[nodiscard]] bool playing() const noexcept { return sounding.load(std::memory_order_acquire); }

        // ---- Audio thread ----
        /** Writes this block's part of the phrase into `midi` (channel 1), at `bpm` (previewTempo's). True when a phrase
            after a pick gave way in this block with notes sounding: `midi` then holds their releases alone, all at the
            block's start, to go before whatever it gave way to. */
        bool render(juce::MidiBuffer& midi, int numSamples, double sampleRate, double bpm, const PickGate& gate = {}) noexcept;
        /** Whether the phrase played in the block just rendered, its rests included (not while it waits). */
        [[nodiscard]] bool inThisBlock() const noexcept { return played; }
        /** The audio thread was reset (prepareToPlay): nothing sounds. */
        void reset() noexcept;

    private:
        bool allOff(juce::MidiBuffer& midi, int sample) noexcept;
        void over() noexcept;

        static constexpr int noteAsked = 1000; // `wanted` for playNote's one note
        static constexpr int pickAsked = 2000; // `wanted` for a phrase after a pick: this plus its index
        // A phrase after a pick waits this long for a recorded instrument, as a latched arp line does (EngineV3::
        // arpLineWaitSeconds: one that finds no room in memory is asked for for ever); for a file of the player's own,
        // which may not be there, less, and then the phrase plays without it.
        static constexpr double pickWaitSeconds = 20.0, fileWaitSeconds = 2.0;
        // Asked for longer ago than this when the audio first hears of it (a host that had stopped the plugin): dropped.
        static constexpr std::int32_t pickLateMilliseconds = 2000;
        std::atomic<std::uint32_t> asked { 0 };
        std::atomic<int> wanted { -1 };   // the phrase asked for, -1 silence, noteAsked one note
        std::atomic<int> noteNumber { 48 };
        std::atomic<double> noteSeconds { 1.0 };
        std::atomic<std::uint32_t> pickSound { 0 }, pickAskedAt { 0 };
        std::atomic<bool> askedAfterPick { false }; // the last ask was playAfterPick
        PhraseNote single;       // the audio thread's: playNote's note
        std::atomic<bool> sounding { false };
        // the audio thread's own
        std::uint32_t seen = 0;
        int current = -1;        // the phrase playing, -1 none
        double position = 0.0;   // beats from its start
        bool afterPick = false, waiting = false; // `current` is a pick's, and has not started
        bool played = false;     // inThisBlock
        std::uint32_t soundOfPick = 0;
        double waited = 0.0;     // seconds
        std::array<bool, 128> on {};
    };
}
