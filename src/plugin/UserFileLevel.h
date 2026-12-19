#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>

#include "synth/v3/PitchFinder.h"

/*
    The levelling of the player's own files (D235, D425; WP10 chunk 11): when a Sample or Grain slot takes one of the
    player's files, the file is measured as that slot plays it, and the slot's levelling gain (the "_gainDb" beside the
    file in the state, which the engine plays) set so the file's loudest 400 ms sits at -11.5 LUFS, where one loud note
    of the library's instruments sits (D445: the median of its 76 styles, middle C at full velocity held three seconds,
    -11.52 LUFS by this same measure; the quietest -21.09, the loudest -1.42): BS.1770's K-weighting designed at the
    file's own rate (libebur128's two filters), 400 ms blocks every
    100 ms, the loudest block's momentary loudness. The file itself is never changed.

        a Sample slot   the whole file as it is recorded, at its own rate: a mono file plays on both sides, so it is
                        measured on both; a kit (a folder) by its loudest file
        a Grain slot    the first minute in mono, half of left plus right, on both sides, as the grains play it;
                        a kit has no grains

    A sound shorter than 400 ms is measured with silence after it, as it plays. A sound quieter than -70 LUFS
    (BS.1770's silence), or one that cannot be read, gets 0 dB. The gain stays within 48 dB either way.
*/
namespace coolsynth::samples
{
    inline constexpr double targetLufs = -11.5;     // D445: the library's median loud note, so a file sits among them
    inline constexpr double silentBelowLufs = -70.0; // BS.1770's absolute gate
    inline constexpr float maxGainDb = 48.0f;
    inline constexpr double longestSampleSeconds = 300.0; // as the engine reads a file: five minutes at most
    inline constexpr double grainSeconds = 60.0;          // the grains' first minute (UserGrainSource::maxSeconds)

    /** How a slot plays a file: the Sample generator's whole recording or the Grain generator's mono minute. */
    enum class Form { sample, grain };

    /** One second-order section, direct form 2 transposed, in double precision. */
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        double process(double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    /** BS.1770's K-weighting at a sample rate: the high shelf, then the high-pass (libebur128's design, which meets the
        standard's 48 kHz coefficients and holds at any rate). */
    [[nodiscard]] std::pair<Biquad, Biquad> kWeighting(double rate);

    /** Measures as audio comes: its K-weighted energy per 100 ms, every channel summed with weight 1. */
    class LoudnessMeter final
    {
    public:
        LoudnessMeter(double rate, int channels);

        /** The next frames of every channel. */
        void add(const float* const* channels, int frames);
        /** The loudest 400 ms block so far, in LUFS (silence after a sound shorter than one block); -200 for none. */
        [[nodiscard]] double loudestLufs() const;

    private:
        int hop = 4800;
        std::vector<std::pair<Biquad, Biquad>> filters;
        std::vector<double> energyPerHop; // complete and partial hops, oldest first
        int inHop = 0;
    };

    /** The gain that puts a sound of this loudness at targetLufs, within maxGainDb; 0 for silence. */
    [[nodiscard]] float gainForLoudness(double lufs) noexcept;

    struct Measure
    {
        bool read = false;   // false: no audio could be read (and the gain is 0)
        double lufs = -200.0;
        float gainDb = 0.0f;
        juce::String problem;
        // The note one file sounds (0.26.0), for the slot's Tune: what the pitch finder found in its first 20 seconds,
        // else the note its name names (FileNoteNames.h), else none. A kit has none.
        double note = -1.0;      // fractional MIDI note, 69 = A4; -1 for none
        bool noteByName = false; // from the file's name: its sound has no clear pitch
        coolsynth::synth::v3::FoundPitch pitch; // the finder's answer, for the hint
    };

    /** Measures a file, or a folder as a kit, as a slot of the form plays it. Any thread; reads the whole file. */
    [[nodiscard]] Measure measure(const juce::File& fileOrKit, Form form);

    /** The loudest 400 ms of audio in memory, every channel as the slot plays it, in LUFS; -200 for silence. */
    [[nodiscard]] double loudestLufs(const juce::AudioBuffer<float>& audio, double rate);

    /**
        Measures in the background, one file at a time, so a slot can take a long file without the panel waiting. A
        file measured before, unchanged since (its size and time), answers from what was measured. `done` runs on the
        message thread, never after the Leveller is gone or after forget().
    */
    class Leveller final
    {
    public:
        Leveller();
        ~Leveller();

        using Done = std::function<void(const Measure&)>;
        /** Message thread. */
        void measure(const juce::File& fileOrKit, Form form, Done done);
        /** Answers no measure asked so far. Message thread. */
        void forget();

        /** What measure() runs in the background, here and now: the kept measure when the file is unchanged since,
            else a new one, kept. Any thread. */
        [[nodiscard]] static Measure measureKept(const juce::File& fileOrKit, Form form);
        /** How many files were read for a measure since the program started (tests). */
        [[nodiscard]] static int filesMeasured() noexcept;
        /** Forgets every measure kept (tests). */
        static void forgetKeptForTesting();

    private:
        juce::ThreadPool pool;
        std::shared_ptr<std::atomic<int>> generation;
    };
}
