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

    class PhrasePlayer final
    {
    public:
        // ---- Message thread ----
        /** The phrase `index` from its start, in the next block; one sounding is stopped first. */
        void play(int index) noexcept;
        /** One note, velocity 100, held `seconds` then released, whatever the tempo (a sample's preview on the
            Samples tab, WP10 chunk 11: C3, MIDI 48, for a second); one sounding is stopped first. */
        void playNote(int note, double seconds) noexcept;
        /** Silence: the notes sounding end in the next block. */
        void stop() noexcept;
        /** True from play() until the phrase's last note has ended or stop() is called. Any thread. */
        [[nodiscard]] bool playing() const noexcept { return sounding.load(std::memory_order_acquire); }

        // ---- Audio thread ----
        /** Writes this block's part of the phrase into `midi` (channel 1), at `bpm` (previewTempo's). */
        void render(juce::MidiBuffer& midi, int numSamples, double sampleRate, double bpm) noexcept;
        /** The audio thread was reset (prepareToPlay): nothing sounds. */
        void reset() noexcept;

    private:
        void allOff(juce::MidiBuffer& midi, int sample) noexcept;

        static constexpr int noteAsked = 1000; // `wanted` for playNote's one note
        std::atomic<std::uint32_t> asked { 0 };
        std::atomic<int> wanted { -1 };   // the phrase asked for, -1 silence, noteAsked one note
        std::atomic<int> noteNumber { 48 };
        std::atomic<double> noteSeconds { 1.0 };
        PhraseNote single;       // the audio thread's: playNote's note
        std::atomic<bool> sounding { false };
        // the audio thread's own
        std::uint32_t seen = 0;
        int current = -1;        // the phrase playing, -1 none
        double position = 0.0;   // beats from its start
        std::array<bool, 128> on {};
    };
}
