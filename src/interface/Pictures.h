#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <optional>

#include <juce_graphics/juce_graphics.h>

/*
    The seven little screens the mock-ups draw (D375, WP06, the user's pick of 2026-11-29): in the approved drawing's
    shapes (`W` in docs/design/mockups/coolsynth-etched-window.html, and its Notes dashes), moved by the settings in the
    plainest true way. Each path is in the drawing's own box, 96 by 70 (its .disp viewBox, stretched to 68 by 70 on a
    card); with the drawing's example settings it is the drawing's path. At rest nothing moves: movement with the note
    comes with WP08's live pass. Pure functions, so tests can lay them beside the drawing's.
*/
namespace coolsynth::synth::v3
{
    struct LoadedStyle;
}

namespace coolsynth::ui::screens
{
    inline constexpr float boxWidth = 96.0f, boxHeight = 70.0f;

    /** The EQ's card picture (eqResponse): a frequency 20 Hz to 20 kHz across x 2 to 94 (logarithmic), a gain at y
        0 dB 35, 18 dB 25 above or below, kept inside 2 to 68; in the box's units. Its band points' places, which the
        card's handles take (PictureEdit). */
    [[nodiscard]] float eqCardX(double hz);
    [[nodiscard]] float eqCardY(double db);
    /** The way back: the frequency at x, and the gain one unit of y moves. */
    [[nodiscard]] double eqCardHzAt(float x);
    inline constexpr float eqCardDbPerUnit = 18.0f / 25.0f;

    /** VA: four cycles from x 2 to 90 between y 18 and 50. `shape` 0 Sine, 1 Triangle, 2 Saw, 3 Pulse, the morphs
        between; `pulseWidth` 0.05 to 0.95 moves a pulse's edge. Saw (2) is the drawing's four teeth. */
    [[nodiscard]] juce::Path wave(float shape, float pulseWidth);

    /** SVF and Ladder: every mode its filter's real response (D381; all of them since 0.9.7, WP23), on the drawing's
        scale: the pass band at y 30, 0.45 a dB, the foot at 64, frequency across as the drawing's (x 34 at 120 Hz, 67
        at 12 kHz on the cutoff's knob), the trapezoidal filters' bilinear warp at 48 kHz. `cutoff` is the setting's place
        on its knob (0 to 1); `resonance` 0 to 1; `morph` 0 to 1 for LP>HP. The SVF's `character` (0 Clean, 1 SID 6581,
        2 SID 8580) and `curve` (0 to 1) move its cutoff and step its resonance as the processor does (0.9.6, TODO 45).
        `ladder`: the Ladder's LP24, LP12, BP and HP12 taps, its feedback held under its own oscillation, `bass` (0 to 1)
        putting back the low end the feedback takes on the low-pass taps. Drive is not drawn: it adds level, not shape. */
    [[nodiscard]] juce::Path filter(const juce::String& mode, float cutoff, float resonance, float morph = 0.0f, bool ladder = false,
                                    int character = 0, float curve = 0.5f, float bass = 0.5f);

    /** Diode (0.20.0, D588): the diode ladder's own response, DiodeProcessor::linearMagnitude, on the same scale as
        filter(): `cutoff` its knob's place (0 to 1), `resonance` 0 to 1. The peak sits on the cutoff; the low end thins
        as the resonance rises. Drive is not drawn. 0.23.0: `mode` 0 LP, 1 BP, 2 HP (DiodeProcessor::modeMagnitude). */
    [[nodiscard]] juce::Path diode(float cutoff, float resonance, int mode = 0);

    /** The corner of the drawing's filters across the box: x 34 for the high-pass at 120 Hz, the low-pass's peak at x 67
        for 12 kHz; in a straight line between and beyond, by the cutoff's place on its knob (0 to 1). placeAt is it
        turned round (16.5 to a decade): the cutoff's place at x. Where filter() and diode() put the cutoff, and where a
        filter card's handle drags it (PictureEdit.h). */
    [[nodiscard]] float cornerOf(float cutoff);
    [[nodiscard]] float placeAt(float x);

    /** Delay: the drawing's five taps, `timeMs` apart in the drawing's 16 per 375 ms, each echo's height the square root
        of its level (the feedback to its power): the drawing's halves at a feedback of 0.25. */
    [[nodiscard]] juce::Path taps(float feedback, float timeMs);

    /** Reverb: the drawing's decay curve, as long as `size` (0 to 1) against the drawing's 0.75. */
    [[nodiscard]] juce::Path decay(float size);

    /** An envelope's settings in their units: times in seconds, sustain 0 to 1, curves -1 to 1. */
    struct Envelope
    {
        float delay = 0.0f, attack = 0.0f, hold = 0.0f, decay = 0.0f, sustain = 0.0f, release = 0.0f;
        float attackCurve = 0.0f, decayCurve = 0.0f, releaseCurve = 0.0f;
        bool loop = false, oneShot = false; // drawn by envelopeMarks; the line leaves the sustain's fifth to them (0.9.7)
        bool operator==(const Envelope&) const = default;
    };

    /** An envelope's picture, one rule for its chip, its modulator row's picture and the Amp card's little screen
        (D397), as coolsynth-etched-chips.html's envelope() and bend() draw it: from `x0` to `x1`, its peak at `top` and
        its foot at `foot`; each stage as long as its real time, the sustain a fifth of the width, the curves bent by
        its curve settings. */
    [[nodiscard]] juce::Path envelope(const Envelope&, float x0, float x1, float top, float foot);
    /** An envelope's Loop and One Shot on that picture (0.9.7, WP24's marks): with Loop, attack, hold and decay again in
        the sustain's fifth, from the sustain level, as a 1 px line (thin); with One Shot, the sustain skipped, drawn
        dashed 3 and 3 (dashed). Both empty when neither is on. */
    struct EnvelopeMarks { juce::Path thin, dashed; };
    [[nodiscard]] EnvelopeMarks envelopeMarks(const Envelope&, float x0, float x1, float top, float foot);
    /** Where on that picture an envelope is now, from its stage (the engine's: 1 delay, 2 attack, 3 hold, 4 decay, 5
        sustain, 6 release), its level and its progress through the stage (0 to 1, the live record's); none when idle.
        Attack, decay and release follow the level along their curves; delay and hold move with the progress; while a
        note is held the mark stands at the middle of the sustain (package 10, D397). `peak`: the note's own peak, the
        level the picture's top stands for (the live record's envelopePeak; below 1 where Velocity scales the envelope):
        the level is read over it (0.31.0: under a soft key the Amp EG's mark stopped a fifth up the attack, fell under
        the line through the decay and jumped back at the sustain). */
    [[nodiscard]] std::optional<juce::Point<float>> envelopeMark(const Envelope&, int stage, float level, float progress, float x0, float x1, float top, float foot,
                                                                 float peak = 1.0f);

    /** Notes: a dash a voice, four in a row 22 apart from x 14 (the drawing's), rows 14 apart from y 14; at most the four
        rows that fit (16 voices, D381). */
    [[nodiscard]] juce::Path dashes(int voices);
    inline constexpr int mostDashes = 16;

    /** The line closed down to the screen's foot, for the screens the drawing fills (.fillp). */
    [[nodiscard]] juce::Path filled(const juce::Path& line);

    // ---- The other 26 slot types (D379, D381): docs/design/mockups/coolsynth-etched-screens.html is their picture at
    //      the type's starting settings; each moves with the one or two settings it is about.

    /** A slot's setting, by the name its type gives it: its place on its knob (0 to 1), its value in its own units,
        its text. A setting the type does not have reads 0 and empty. */
    struct Reading
    {
        std::function<float(const juce::String&)> place, units;
        std::function<juce::String(const juce::String&)> text;
    };

    /** A recording's outline for Sample and Grain: its peaks from start to end, 0 to 1 (empty while not there). */
    using Outline = std::vector<float>;

    /** A factory sample's outline (Sample sources 0 to 4, Grain's samples): its peaks in 24 columns, the loudest 1.
        Worked out once per sample and kept (about 192 000 frames read, under a millisecond). Only once the engine was
        prepared: the samples are made then (Part::prepare), not here. */
    [[nodiscard]] const Outline& factoryOutline(int sample);

    /** What a screen reads off the threads that play (0.9.6, TODO 45, D381's open part), on a worker of its own: a
        user's own file read as the player reads it (UserLibrary::load, a copy of its own), or a library instrument's
        style once it is in memory (read under SampleLibrary::ReadScope, so its memory is not reused meanwhile). */
    struct Read
    {
        Outline outline;                        // the recording's peaks in 24 columns, the loudest 1; empty for none
        std::vector<std::vector<float>> frames; // a table's frames, one cycle each in 185 points (both ends); empty for none
        double grainSeconds = 0.0;              // a Grain's file: the seconds a grain at C4 takes through all of it; 0 for none
        double grainLength = 0.0;               // a Grain's file: the seconds of it the grains read (its first minute); 0 for none
        // 0.39.0: the recording's frames as the outline's (its C4 zone), both sides as one, and their rate; for a
        // Sample's large picture (PictureEdit.h), its peaks at the width shown and its zero crossings; empty for none
        std::vector<float> wave;
        double rate = 0.0;
    };
    /** The outline a screen shows of a library style or a user's file: the recording the engine plays for a C4 struck at
        full velocity, its first take (LoadedStyle::pick; 0.9.7); a kit's the zone nearest C4. */
    [[nodiscard]] Outline styleOutline(const coolsynth::synth::v3::LoadedStyle& style);
    /** The seconds a Grain at C4 takes through a recording of `frames` at `rate` sounding `rootHz` at its own speed
        (GrainGenerator: a grain reads rate * C4 / rootHz frames a second); the factory's 192 000 at 48 kHz, C4, are 4. */
    [[nodiscard]] double grainSecondsOf(double frames, double rate, double rootHz);
    /** The read of the user's file (a name inside the User folder), null until it is read; asks the worker the first
        time. Message thread. */
    /** Keeps the screens' worker and its reads while held (each card holds one); the last one let go ends it. */
    [[nodiscard]] std::shared_ptr<void> keepReads();
    [[nodiscard]] std::shared_ptr<const Read> userFileRead(const juce::String& name);
    /** The read of a library instrument's style (0-based, as the catalogue counts), null until it is in memory and
        read; asks the worker, which tries again while the style loads. Message thread. */
    [[nodiscard]] std::shared_ptr<const Read> instrumentRead(int instrument, int style);
    /** Counts the reads finished: the board reads the cards' values again when it moves. Any thread. */
    [[nodiscard]] int readsDone() noexcept;
    /** For tests: waits until the worker has nothing left, at most `milliseconds`; true when it has none. */
    bool waitForReads(int milliseconds);

    /** A screen's picture: the line in the 96 by 70 box, filled to the foot or not. `still`: no true picture can be
        made for the type yet (D381); the approved page's picture is shown as it is and moves with nothing. */
    struct Picture
    {
        juce::Path line;
        bool fill = false, still = false, drawn = false;
    };

    /** The picture of a slot type ("Noise", "Crusher", "Room"...) of a kind (0 a source, 1 a filter or shaper, 2 an
        effect) for its settings; `drawn` false for a type with no screen of its own here. `outline` for Sample and
        Grain, empty until the recording is there (the page's picture until then). */
    [[nodiscard]] Picture pictureOf(int kind, const juce::String& type, const Reading&, const Outline& outline = {},
                                    const std::vector<std::vector<float>>* frames = nullptr, double grainSeconds = 0.0);

    /** A source combined with the slot before it (Sync, Ring, FM or AM; 0.9.7, WP23): one C4 cycle of what it plays, both
        generators playing together, each at its own settings and pitch (`self` and `before` read every setting of the
        two cards, Combine, Amount, Octave, Semitone and Fine among them), scaled to the glass. None when Combine is Off
        or Live, or either slot has no single cycle (only VA, Wavetable, FM2, FM4 and Chip have). */
    [[nodiscard]] std::optional<juce::Path> combined(const juce::String& type, const Reading& self, const juce::String& beforeType, const Reading& before);

    /** The Compressor's static curve, one law for its screen's line and its dot (0.9.7 WP23, 0.10.2 WP32): a held input
        level `inDb` out, before the make-up gain, Mix between; the soft knee is the engine's own
        Compressor::staticGainReductionDb (0.10.4, TODO 66: a copy of the law was kept here before): the threshold
        Amount x -24 dB, the ratio 1 + 5 Amount, the knee 6 dB. */
    [[nodiscard]] double compressorOutDb(double inDb, float amount, float mix);
    /** Where a level in dB (-48 to 0) lies on the Compressor's screen, in the 96 by 70 box: across from x 2 to 94, up
        from y 64 to 4 (kept within 2 and 68). */
    [[nodiscard]] float compressorX(double inDb);
    [[nodiscard]] float compressorY(double db);

    /** The approved page's path of a type (`kind` as above), or null: the measure at its starting settings. */
    [[nodiscard]] const char* pagePath(int kind, const juce::String& type);

    /** The drawing's own paths, as it writes them (for the tests). */
    namespace drawn
    {
        inline constexpr const char* saw = "M2 50 L24 18 L24 50 L46 18 L46 50 L68 18 L68 50 L90 18";
        inline constexpr const char* hp = "M2 62 C20 62 22 30 34 30 H94";
        inline constexpr const char* lp = "M2 30 H54 C62 30 62 20 67 20 C74 20 76 58 94 64";
        inline constexpr const char* env = "M4 64 L16 8 L40 22 L70 22 L92 64";
        inline constexpr const char* delay = "M10 64 V14 M26 64 V40 M42 64 V52 M58 64 V58 M74 64 V61";
        inline constexpr const char* verb = "M2 12 C30 40 60 58 94 63";
    }

    /** The drawing's example settings, as its knobs show them. */
    namespace example
    {
        inline constexpr float svfCutoff = 0.25938f;   // 120 Hz of 20 Hz to 20 kHz, on its knob
        inline constexpr float ladderCutoff = 0.92605f; // 12 kHz
        inline constexpr float svfResonance = 0.1f, ladderResonance = 0.05f;
        inline constexpr float delayFeedback = 0.25f, delayTimeMs = 375.0f;
        inline constexpr float reverbSize = 0.75f;
        inline constexpr float attack = 0.3f, decay = 0.6f, sustain = 0.75f, release = 0.55f;
        inline constexpr int voices = 8;
    }
}
