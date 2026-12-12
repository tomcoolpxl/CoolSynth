#include "plugin/panel/Screens.h"

#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#include <juce_gui_basics/juce_gui_basics.h>

#include "synth/Compressor.h"
#include "synth/ModernFx.h"
#include "synth/SynthParameters.h"
#include "synth/v3/ChipGenerator.h"
#include "synth/v3/Envelope.h"
#include "synth/v3/Fm4Generator.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/LadderProcessor.h"
#include "synth/v3/ResonatorProcessors.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/Samples.h"
#include "synth/v3/ShaperProcessors.h"
#include "synth/v3/SvfProcessor.h"
#include "synth/v3/Tb303Generator.h"
#include "synth/v3/VaGenerator.h"
#include "synth/v3/WavetableGenerator.h"
#include "synth/v3/UserLibrary.h"
#include "synth/v3/Wavetables.h"

namespace coolsynth::panel::screens
{
    namespace
    {
        /** The rate the voices play at, their sources and the filters' row (Part::oversampleFor: twice a 48 kHz host's);
            the effects play at the host's 48 kHz (0.9.7). */
        constexpr double voiceRate = 96000.0;

        /** The VA's wave at `phase` (0 to 1), as VaGenerator's makeShape and Shape::value make it (private there: held by
            "Screens (0.9.7): the sources against the engine"): every wave starts at zero rising, the weights of the two
            neighbouring waves Shape lies between, the pulse without its offset (2 (1 - width) high, -2 width low). */
        float vaValue(float shape, float width, float p)
        {
            const float x = juce::jlimit(0.0f, 3.0f, shape);
            const int lower = std::min(2, static_cast<int>(x));
            std::array<float, 4> w {};
            w[static_cast<std::size_t>(lower)] = 1.0f - (x - static_cast<float>(lower));
            w[static_cast<std::size_t>(lower + 1)] = x - static_cast<float>(lower);
            float v = 0.0f;
            if (w[0] != 0.0f)
                v += w[0] * std::sin(p * juce::MathConstants<float>::twoPi);
            if (w[1] != 0.0f)
                v += w[1] * (p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f));
            if (w[2] != 0.0f)
                v += w[2] * (p < 0.5f ? 2.0f * p : 2.0f * p - 2.0f);
            if (w[3] != 0.0f)
                v += w[3] * (p < width ? 2.0f * (1.0f - width) : -2.0f * width);
            return v;
        }

        /** The corner of the drawing's filters: x 34 for the high-pass at 120 Hz, the low-pass's peak at x 67 for 12 kHz;
            in a straight line between and beyond, by the cutoff's place on its knob. */
        float cornerOf(float cutoff)
        {
            return 34.0f + (cutoff - example::svfCutoff) * (67.0f - 34.0f) / (example::ladderCutoff - example::svfCutoff);
        }

        /** The cutoff's place on its knob at x: cornerOf turned round (16.5 to a decade). */
        float placeAt(float x)
        {
            return example::svfCutoff + (x - 34.0f) * (example::ladderCutoff - example::svfCutoff) / (67.0f - 34.0f);
        }

        /** A filter's real response (D381; every mode since 0.9.7, WP23): x as cornerOf has it, y the level, its pass
            band at 30 and 0.45 a dB, from 4 to the foot at 64. `h` is the analog prototype, s at the cutoff 1; the
            filters are trapezoidal (a bilinear transform at the cutoff), so a frequency f plays as s = j tan(pi f / fs) /
            tan(pi fc / fs), at 48 kHz and with the cutoff held where the processors hold it (10 Hz to 21.6 kHz). Above
            half the rate nothing plays: the line keeps its level there. */
        juce::Path response(float cutoff, const std::function<std::complex<float>(std::complex<float>)>& h)
        {
            constexpr float perDb = 0.45f;
            constexpr double rate = voiceRate, pi = juce::MathConstants<double>::pi;
            const double fc = juce::jlimit(10.0, 0.45 * rate, 20.0 * std::pow(1000.0, static_cast<double>(cutoff))); // the knob's 20 Hz to 20 kHz
            const double warpedCutoff = std::tan(pi * fc / rate);
            const auto yAt = [&](float x)
            {
                const double f = std::min(20.0 * std::pow(1000.0, static_cast<double>(placeAt(x))), 0.4999 * rate);
                const float w = static_cast<float>(std::tan(pi * f / rate) / warpedCutoff);
                const float level = std::abs(h({ 0.0f, w }));
                return juce::jlimit(4.0f, 64.0f, 30.0f - perDb * 20.0f * std::log10(std::max(level, 1.0e-6f)));
            };
            const float corner = cornerOf(cutoff);
            juce::Path p;
            p.startNewSubPath(2.0f, yAt(2.0f));
            for (float x = 2.5f; x <= 94.0f; x += 0.5f)
            {
                if (corner > x - 0.5f && corner < x) // a notch's floor or a peak's top lies on the corner itself
                    p.lineTo(corner, yAt(corner));
                p.lineTo(x, yAt(x));
            }
            return p;
        }
    }

    juce::Path wave(float shape, float pulseWidth)
    {
        // four cycles 22 wide from x 2, as the drawing's teeth, 16 a unit about 34 (0.9.7, WP23: the engine's own wave)
        const float s = juce::jlimit(0.0f, 3.0f, shape), width = juce::jlimit(0.05f, 0.95f, pulseWidth);
        constexpr float justBefore = 1.0e-5f;
        // the phases drawn: 44 a cycle, and either side of every jump (the saw's at a half, the pulse's at its width)
        std::vector<float> phases;
        for (int i = 0; i < 44; ++i)
            phases.push_back(static_cast<float>(i) / 44.0f);
        for (const float jump : { 0.5f, width })
        {
            phases.push_back(jump - justBefore);
            phases.push_back(jump);
        }
        phases.push_back(0.25f);
        phases.push_back(0.75f);
        phases.push_back(1.0f - justBefore); // the cycle's end; the next begins at the same x
        std::sort(phases.begin(), phases.end());
        juce::Path p;
        for (int cycle = 0; cycle < 4; ++cycle)
            for (const float phase : phases)
            {
                const juce::Point<float> q { 2.0f + 22.0f * (static_cast<float>(cycle) + phase), 34.0f - 16.0f * vaValue(s, width, phase) };
                if (cycle == 0 && phase == phases.front())
                    p.startNewSubPath(q);
                else
                    p.lineTo(q);
            }
        return p;
    }

    juce::Path filter(const juce::String& mode, float cutoff, float resonance, float morph, bool ladder, int character, float curve, float bass)
    {
        float place = juce::jlimit(0.0f, 1.0f, cutoff);
        const float r = juce::jlimit(0.0f, 1.0f, resonance);
        // the SVF's Character (D233): a chip's cutoff and its 16 resonance steps, as SvfProcessor reads them
        using Svf = coolsynth::synth::v3::SvfProcessor;
        const bool chip = ! ladder && character > 0;
        const auto sid = character == 1 ? Svf::Character::sid6581 : Svf::Character::sid8580;
        if (chip)
        {
            const float bright = juce::jlimit(0.0f, 1.0f, curve) - 0.5f;
            const float hz = 20.0f * std::pow(1000.0f, place); // the knob's 20 Hz to 20 kHz
            const float chipHz = sid == Svf::Character::sid8580 ? juce::jlimit(30.0f, 12500.0f, hz * std::exp2(0.5f * bright))
                                                                : static_cast<float>(Svf::sid6581Hz(Svf::sid8580Register(static_cast<double>(hz)))) * std::exp2(bright);
            place = std::log(juce::jmax(1.0f, chipHz) / 20.0f) / std::log(1000.0f);
        }
        using Complex = std::complex<float>;
        // Every mode is its filter's real response (D381; the Ladder's low- and high-pass and the SVF's high-pass since
        // 0.9.7, WP23, before the drawing's hand curves): the SVF's taps (its band-pass at a peak of 1, damping 1 / Q,
        // Q 0.5 to 40) and the ladder's four stages in their loop.
        if (ladder)
        {
            // its loop's feedback as LadderProcessor sets it, held under 4 where the ladder starts to sing on its own (a
            // sine at the cutoff, not a response); Bass puts back the low end the feedback takes, on the low-pass taps
            const float k = std::min(3.95f, coolsynth::synth::v3::LadderProcessor::feedbackFor(r));
            const float lift = 1.0f + juce::jlimit(0.0f, 1.0f, bass) * k;
            const auto loop = [k](Complex g) { return 1.0f + k * g * g * g * g; };
            if (mode == "BP")
                return response(place, [&](Complex s)
                {
                    const Complex g = 1.0f / (1.0f + s);
                    return 2.0f * (g - g * g) / loop(g) / (1.0f + 0.66f * k);
                });
            if (mode.startsWith("HP"))
                return response(place, [&](Complex s)
                {
                    const Complex g = 1.0f / (1.0f + s);
                    return (1.0f - g) * (1.0f - g) / loop(g) / (1.0f + 0.28f * k);
                });
            if (mode == "LP12")
                return response(place, [&](Complex s)
                {
                    const Complex g = 1.0f / (1.0f + s);
                    return lift * g * g / loop(g);
                });
            return response(place, [&](Complex s) // LP24
            {
                const Complex g = 1.0f / (1.0f + s);
                return lift * g * g * g * g / loop(g);
            });
        }
        const float k = chip ? Svf::sidDamping(sid, r) : Svf::dampingFor(r);
        // the 6581 lets a little of the dry sound round its filter
        const float leak = character == 1 ? Svf::sid6581Leak : 0.0f;
        const auto svf = [k, leak](Complex s, float low, float band, float high) { return (low + band * k * s + high * s * s) / (s * s + k * s + 1.0f) + leak; };
        if (mode == "BP")
            return response(place, [&](Complex s) { return svf(s, 0.0f, 1.0f, 0.0f); });
        if (mode == "Notch")
            return response(place, [&](Complex s) { return svf(s, 1.0f, 0.0f, 1.0f); });
        if (mode == "LP>HP") // the SEM's knob: the low-pass into the high-pass, the notch at the middle
        {
            const float m = juce::jlimit(0.0f, 1.0f, morph);
            return response(place, [&](Complex s) { return svf(s, 1.0f - m, 0.0f, m) / std::max(m, 1.0f - m); });
        }
        if (mode == "LP+BP")
            return response(place, [&](Complex s) { return svf(s, 1.0f, 1.0f, 0.0f); });
        if (mode == "BP+HP")
            return response(place, [&](Complex s) { return svf(s, 0.0f, 1.0f, 1.0f); });
        if (mode.startsWith("HP"))
            return response(place, [&](Complex s) { return svf(s, 0.0f, 0.0f, 1.0f); });
        return response(place, [&](Complex s) { return svf(s, 1.0f, 0.0f, 0.0f); }); // LP: 12 dB an octave (0.9.6, TODO 45)
    }

    juce::Path taps(float feedback, float timeMs)
    {
        // a synced delay's time is its Division at the tempo, as the engine plays it (the caller's, D381)
        const float spacing = 16.0f * juce::jmax(0.0f, timeMs) / example::delayTimeMs;
        const float fall = std::sqrt(juce::jlimit(0.0f, 1.0f, feedback));
        juce::Path p;
        float height = 50.0f;
        for (int i = 0; i < 5; ++i, height *= fall)
        {
            const float x = 10.0f + spacing * static_cast<float>(i);
            if (x > 94.0f || height < 0.5f)
                break;
            p.startNewSubPath(x, 64.0f);
            p.lineTo(x, 64.0f - height);
        }
        return p;
    }

    namespace
    {
        /** A tail's length on the glass by the logarithm of its seconds (0.9.7, WP23): its page's length at its page's
            setting, none at the floor of 50 ms, the same step for every doubling. */
        float tailScale(double seconds, double pageSeconds)
        {
            constexpr double floor = 0.05;
            return static_cast<float>(std::log(std::max(seconds, floor) / floor) / std::log(pageSeconds / floor));
        }

        /** The page's tail, a cubic from `a` through `b` and `c` to `d`, stretched across from a.x by `scale`; cut at the
            glass's right edge (94) when longer, run on flat to it when shorter. */
        void addTail(juce::Path& p, juce::Point<float> a, juce::Point<float> b, juce::Point<float> c, juce::Point<float> d, float scale)
        {
            const auto at = [&](float t)
            {
                const float u = 1.0f - t;
                const auto q = a * (u * u * u) + b * (3.0f * u * u * t) + c * (3.0f * u * t * t) + d * (t * t * t);
                return juce::Point<float>(a.x + (q.x - a.x) * scale, q.y);
            };
            p.startNewSubPath(a);
            auto last = a;
            for (int i = 1; i <= 64; ++i)
            {
                const auto q = at(static_cast<float>(i) / 64.0f);
                if (q.x > 94.0f)
                {
                    p.lineTo(94.0f, last.y + (q.y - last.y) * (94.0f - last.x) / std::max(1.0e-4f, q.x - last.x));
                    return;
                }
                p.lineTo(q);
                last = q;
            }
            if (last.x < 94.0f)
                p.lineTo(94.0f, last.y);
        }
    }

    juce::Path decay(float size)
    {
        // the Plate's tail (1.6 s at Size 0, 8.6 s at the page's 0.75, 43 s at 1), its length by the logarithm
        namespace sv3 = coolsynth::synth::v3;
        const float scale = tailScale(sv3::plateTailSeconds(juce::jlimit(0.0f, 1.0f, size)), sv3::plateTailSeconds(example::reverbSize));
        juce::Path p;
        addTail(p, { 2.0f, 12.0f }, { 30.0f, 40.0f }, { 60.0f, 58.0f }, { 94.0f, 63.0f }, scale);
        return p;
    }

    namespace
    {
        /** The share of a segment travelled at t (0 to 1) for a curve setting (-1 to 1): the engine's law (Envelope.h,
            whose segmentStep keeps it private), (e^(c t) - 1) / (e^c - 1) with c = 8 curve, a straight line near 0. A
            negative curve moves fast first, in every stage alike (0.9.7, WP23; the mock-up's bend() turned decay and
            release the other way). */
        float bend(float t, float curve)
        {
            t = juce::jlimit(0.0f, 1.0f, t);
            const double c = static_cast<double>(juce::jlimit(-1.0f, 1.0f, curve)) * coolsynth::synth::v3::Envelope::curveRange;
            if (std::abs(c) < 1.0e-3)
                return t;
            return static_cast<float>(std::expm1(c * t) / std::expm1(c));
        }

        /** The t at which bend(t, curve) is v. */
        float unbend(float v, float curve)
        {
            v = juce::jlimit(0.0f, 1.0f, v);
            const double c = static_cast<double>(juce::jlimit(-1.0f, 1.0f, curve)) * coolsynth::synth::v3::Envelope::curveRange;
            if (std::abs(c) < 1.0e-3)
                return v;
            return juce::jlimit(0.0f, 1.0f, static_cast<float>(std::log1p(v * std::expm1(c)) / c));
        }

        /** The stages' widths and starts across: the page's envelope(), the sustain a fifth of the width. */
        struct Stages { float k, x[7]; };
        Stages stagesOf(const Envelope& e, float x0, float x1)
        {
            const float plateau = (x1 - x0) * 0.2f;
            const float total = std::max(0.0f, e.delay) + std::max(0.0f, e.attack) + std::max(0.0f, e.hold) + std::max(0.0f, e.decay) + std::max(0.0f, e.release);
            Stages s {};
            s.k = total > 0.0f ? (x1 - x0 - plateau) / total : 0.0f;
            const float widths[6] { std::max(0.0f, e.delay) * s.k, std::max(0.0f, e.attack) * s.k, std::max(0.0f, e.hold) * s.k, std::max(0.0f, e.decay) * s.k,
                                    plateau, std::max(0.0f, e.release) * s.k };
            s.x[0] = x0;
            for (int i = 0; i < 6; ++i)
                s.x[i + 1] = s.x[i] + widths[i];
            return s;
        }
    }

    juce::Path envelope(const Envelope& e, float x0, float x1, float top, float foot)
    {
        const auto s = stagesOf(e, x0, x1);
        const float sus = juce::jlimit(0.0f, 1.0f, e.sustain);
        const auto y = [&](float v) { return foot - v * (foot - top); };
        // each segment as the engine runs it: from where it starts towards where it goes, the share travelled by bend()
        const std::function<float(float)> level[6] {
            [](float) { return 0.0f; },
            [&](float t) { return bend(t, e.attackCurve); },
            [](float) { return 1.0f; },
            [&](float t) { return 1.0f + (sus - 1.0f) * bend(t, e.decayCurve); },
            [&](float) { return sus; },
            [&](float t) { return sus * (1.0f - bend(t, e.releaseCurve)); },
        };
        // 32 pieces a stage: at the steepest curve the line keeps within 1 % of the height of the law between its points
        constexpr int pieces = 32;
        juce::Path p;
        const bool marked = e.loop || e.oneShot; // the sustain's fifth is the marks' (0.9.7)
        for (int stage = 0; stage < 6; ++stage)
        {
            if (marked && stage == 4)
                continue;
            for (int i = 0; i <= pieces; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(pieces);
                const juce::Point<float> at { s.x[stage] + (s.x[stage + 1] - s.x[stage]) * t, y(level[stage](t)) };
                if ((stage == 0 || (marked && stage == 5)) && i == 0)
                    p.startNewSubPath(at);
                else
                    p.lineTo(at);
            }
        }
        return p;
    }

    EnvelopeMarks envelopeMarks(const Envelope& e, float x0, float x1, float top, float foot)
    {
        EnvelopeMarks out;
        if (! e.loop && ! e.oneShot)
            return out;
        const auto s = stagesOf(e, x0, x1);
        const float sus = juce::jlimit(0.0f, 1.0f, e.sustain);
        const auto y = [&](float v) { return foot - v * (foot - top); };
        const float xa = s.x[4], xb = s.x[5];
        if (e.oneShot)
        {
            out.dashed.startNewSubPath(xa, y(sus));
            out.dashed.lineTo(xb, y(sus));
            return out;
        }
        // Loop (Envelope.h endDecay, startAttack): the attack from the sustain level, the hold, the decay, squeezed into the fifth
        const float aw = s.x[2] - s.x[1], hw = s.x[3] - s.x[2], dw = s.x[4] - s.x[3];
        out.thin.startNewSubPath(xa, y(sus));
        if (aw + hw + dw <= 0.0f)
        {
            out.thin.lineTo(xb, y(sus));
            return out;
        }
        const float k = (xb - xa) / (aw + hw + dw);
        for (int i = 1; i <= 24; ++i)
        {
            const float u = static_cast<float>(i) / 24.0f;
            out.thin.lineTo(xa + aw * k * u, y(sus + (1.0f - sus) * bend(u, e.attackCurve)));
        }
        out.thin.lineTo(xa + (aw + hw) * k, y(1.0f));
        for (int i = 1; i <= 24; ++i)
        {
            const float u = static_cast<float>(i) / 24.0f;
            out.thin.lineTo(xa + (aw + hw + dw * u) * k, y(1.0f + (sus - 1.0f) * bend(u, e.decayCurve)));
        }
        return out;
    }

    std::optional<juce::Point<float>> envelopeMark(const Envelope& e, int stage, float level, float progress, float x0, float x1, float top, float foot)
    {
        const auto s = stagesOf(e, x0, x1);
        const float sus = juce::jlimit(0.0f, 1.0f, e.sustain), v = juce::jlimit(0.0f, 1.0f, level);
        const auto y = [&](float l) { return foot - l * (foot - top); };
        const auto at = [&](int i, float t, float l) { return juce::Point<float>(s.x[i] + (s.x[i + 1] - s.x[i]) * juce::jlimit(0.0f, 1.0f, t), y(l)); };
        switch (stage)
        {
            case 1: return at(0, progress, 0.0f);
            case 2: return at(1, unbend(v, e.attackCurve), v);
            case 3: return at(2, progress, 1.0f);
            case 4: return at(3, sus < 1.0f ? unbend((1.0f - v) / (1.0f - sus), e.decayCurve) : 0.0f, v);
            case 5: return at(4, 0.5f, sus);
            case 6: return at(5, sus > 0.0f ? unbend(1.0f - v / sus, e.releaseCurve) : 1.0f, v);
            default: return std::nullopt;
        }
    }

    juce::Path dashes(int voices)
    {
        // The drawing's columns; four rows 14 apart from 14, so 16 voices fit (D381: a true picture of the default sound's 16)
        juce::Path p;
        for (int i = 0; i < juce::jlimit(0, mostDashes, voices); ++i)
        {
            const float x = 14.0f + 22.0f * static_cast<float>(i % 4), y = 14.0f + 14.0f * static_cast<float>(i / 4);
            p.startNewSubPath(x, y);
            p.lineTo(x + 4.0f, y);
        }
        return p;
    }

    juce::Path filled(const juce::Path& line)
    {
        // the drawing's `${d} V70 H2 Z`
        juce::Path p(line);
        const auto end = p.getCurrentPosition();
        p.lineTo(end.x, boxHeight);
        p.lineTo(2.0f, boxHeight);
        p.closeSubPath();
        return p;
    }

    // ---- The other 31 (D379, D381) --------------------------------------------------------------------------------

    namespace
    {
        /** The approved page's paths (docs/design/mockups/coolsynth-etched-screens.html, D379), as it writes them. */
        struct Page
        {
            int kind;
            const char* type;
            const char* path;
            bool fill;
        };
        const std::array<Page, 31> pages { {
            { 0, "Noise", "M2 38 L8 22 L13 46 L19 28 L24 52 L30 18 L36 42 L41 30 L47 56 L53 24 L58 44 L64 16 L70 40 L75 30 L81 50 L87 26 L94 38", false },
            { 0, "FM2", "M2 35 C6 8 12 8 16 35 C20 62 26 62 30 35 C33 10 37 10 40 35 C43 60 47 60 50 35 C55 6 63 6 68 35 C73 64 81 64 86 35 C88 22 91 22 94 35", false },
            { 0, "FM4", "M6 44 h14 v-16 h-14 z M20 36 h9 M29 44 h14 v-16 h-14 z M43 36 h9 M52 44 h14 v-16 h-14 z M66 36 h9 M75 44 h14 v-16 h-14 z", false },
            { 0, "Wavetable", "M2 56 C10 42 20 42 28 56 S48 70 58 56 M14 42 C22 28 32 28 40 42 S60 56 70 42 M26 28 C34 14 44 14 52 28 S72 42 82 28", false },
            { 0, "String", "M4 36 L28 12 L92 36 M4 36 H92", false },
            { 0, "Modal", "M2 35 C5 4 11 4 14 35 C17 60 23 60 26 35 C29 14 35 14 38 35 C41 52 47 52 50 35 C53 22 59 22 62 35 C65 44 71 44 74 35 C77 30 83 30 86 35 H94", false },
            { 0, "Sample", "M2 35 L7 26 L11 46 L15 14 L19 54 L23 10 L27 58 L31 18 L35 50 L39 24 L43 44 L49 29 L55 41 L61 31 L69 39 L79 33 L94 35", false },
            { 0, "Grain", "M4 52 q6 -34 12 0 M24 52 q6 -22 12 0 M44 52 q6 -38 12 0 M62 52 q6 -18 12 0 M78 52 q6 -28 12 0", false },
            { 0, "Chip", "M2 50 H12 V20 H24 V50 H36 V20 H42 V50 H54 V20 H72 V50 H84 V20 H94", false },
            { 0, "Kick", "M2 35 C4 6 7 6 9 35 C11 62 15 62 18 35 C22 12 28 12 33 35 C39 54 49 54 56 35 C64 22 80 24 94 34", false },
            { 0, "TB-303", "M2 50 L20 20 L20 58 L24 44 L28 50 L46 20 L46 58 L50 44 L54 50 L72 20 L72 58 L76 44 L80 50 L94 27", false },
            { 0, "808 Drums", "M8 62 V14 M30 62 V44 M52 62 V14 M66 62 V32 M80 62 V44", false },
            { 0, "808 Metal", "M6 62 V46 M17 62 V46 M28 62 V46 M39 62 V30 M50 62 V46 M61 62 V46 M72 62 V46 M85 62 V12", false },
            { 0, "808 Snare & Clap", "M8 62 V54 M26 62 V16 M48 62 V54 M68 62 V26 M73 62 V18 M78 62 V26", false },
            { 1, "Crusher", "M2 35 H10 V22 H20 V12 H32 V22 H42 V35 H52 V48 H62 V58 H74 V48 H84 V35 H94", false },
            { 1, "Folder", "M2 35 C8 14 12 10 16 16 C19 22 21 22 24 16 C28 10 32 14 38 35 C44 56 48 60 52 54 C55 48 57 48 60 54 C64 60 68 56 74 35 C80 14 84 10 88 16 L94 22", false },
            { 1, "Drive", "M2 60 C30 60 38 46 48 35 C58 24 66 10 94 10", false },
            { 1, "Formant", "M2 62 C10 62 14 18 20 18 C26 18 28 52 36 52 C44 52 46 28 52 28 C58 28 62 56 70 56 C78 56 80 42 84 42 C88 42 91 58 94 62", true },
            { 1, "Comb", "M2 20 C8 20 10 58 14 58 C18 58 20 20 26 20 C32 20 34 58 38 58 C42 58 44 20 50 20 C56 20 58 58 62 58 C66 58 68 20 74 20 C80 20 82 58 86 58 C90 58 92 30 94 22", true },
            { 2, "Drive", "M2 60 H24 L72 10 H94", false },
            { 2, "LoFi", "M2 30 C10 22 18 40 26 32 C34 24 40 36 46 30 H52 M60 34 C66 26 74 44 82 34 C88 28 92 36 94 32", false },
            { 2, "Phaser", "M2 24 H22 C26 24 27 58 30 58 C33 58 34 24 38 24 H58 C62 24 63 58 66 58 C69 58 70 24 74 24 H94", true },
            { 2, "Flanger", "M2 22 C6 22 7 56 10 56 C13 56 14 22 19 22 C24 22 26 56 30 56 C34 56 36 22 43 22 C50 22 53 56 58 56 C63 56 66 22 76 22 C86 22 90 56 94 56", false },
            { 2, "Chorus", "M2 35 C14 9 34 9 48 35 C62 61 82 61 94 35 M2 40 C16 14 36 16 50 40 C63 61 82 59 94 30 M2 30 C12 8 32 4 46 30 C61 61 82 66 94 40", false },
            { 2, "Compressor", "M2 64 L48 30 C54 26 60 24 94 16", false },
            { 2, "EQ", "M2 26 C18 26 22 38 34 38 H60 C72 38 76 24 94 24", true },
            { 2, "Pump", "M2 16 V58 C10 30 18 18 24 16 V58 C32 30 40 18 46 16 V58 C54 30 62 18 68 16 V58 C76 30 84 18 90 16", true },
            { 2, "Grain", "M6 56 q5 -16 10 0 M22 36 q5 -16 10 0 M38 60 q5 -16 10 0 M52 28 q5 -16 10 0 M66 48 q5 -16 10 0 M80 34 q5 -16 10 0", false },
            { 2, "Room", "M6 64 V16 M16 64 V34 M24 64 V28 M32 46 C50 56 70 62 94 64", false },
            { 2, "Pitch", "M2 48 C14 28 34 28 48 48 C62 68 82 68 94 48 M2 22 C8 10 18 10 25 22 C32 34 42 34 48 22 C55 10 65 10 71 22 C78 34 88 34 94 22", false },
            { 2, "Stutter", "M4 58 L18 20 V58 M26 58 L40 20 V58 M48 58 L62 20 V58 M70 58 L84 20 V58", false },
        } };

        const Page* pageOf(int kind, const juce::String& type)
        {
            for (const auto& p : pages)
                if (p.kind == kind && type == p.type)
                    return &p;
            return nullptr;
        }

        /** A page's path as points to move: each segment's points in absolute numbers (H, V, S and the small letters
            written out), each with the subpath it lies in. */
        struct Segment
        {
            char kind = 'M'; // M, L, C, Q, Z
            std::array<juce::Point<float>, 3> p {};
            int count = 1;   // points used: M and L 1, Q 2, C 3, Z 0
            int sub = 0;
        };

        std::vector<Segment> parse(const char* d)
        {
            std::vector<Segment> out;
            juce::String text(d);
            int at = 0;
            char command = 'M';
            juce::Point<float> current, start, lastControl;
            int sub = -1;
            const auto number = [&]
            {
                while (at < text.length() && (text[at] == ' ' || text[at] == ','))
                    ++at;
                int end = at;
                if (end < text.length() && (text[end] == '-' || text[end] == '+'))
                    ++end;
                while (end < text.length() && (juce::CharacterFunctions::isDigit(text[end]) || text[end] == '.'))
                    ++end;
                const float v = text.substring(at, end).getFloatValue();
                at = end;
                return v;
            };
            while (at < text.length())
            {
                while (at < text.length() && text[at] == ' ')
                    ++at;
                if (at >= text.length())
                    break;
                if (juce::CharacterFunctions::isLetter(text[at]))
                    command = static_cast<char>(text[at++]);
                const bool rel = juce::CharacterFunctions::isLowerCase(static_cast<juce::juce_wchar>(command));
                const auto base = rel ? current : juce::Point<float>();
                Segment s;
                switch (juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(command)))
                {
                    case 'M': { const float x = number(), y = number(); current = base + juce::Point<float>(x, y); start = current; s.kind = 'M'; s.p[0] = current; ++sub; command = rel ? 'l' : 'L'; break; }
                    case 'L': { const float x = number(), y = number(); current = base + juce::Point<float>(x, y); s.kind = 'L'; s.p[0] = current; break; }
                    case 'H': { const float x = number(); current = { rel ? current.x + x : x, current.y }; s.kind = 'L'; s.p[0] = current; break; }
                    case 'V': { const float y = number(); current = { current.x, rel ? current.y + y : y }; s.kind = 'L'; s.p[0] = current; break; }
                    case 'C':
                    {
                        const float a = number(), b = number(), c = number(), e = number(), f = number(), g = number();
                        s.kind = 'C';
                        s.p = { base + juce::Point<float>(a, b), base + juce::Point<float>(c, e), base + juce::Point<float>(f, g) };
                        s.count = 3;
                        lastControl = s.p[1];
                        current = s.p[2];
                        break;
                    }
                    case 'S':
                    {
                        const float c = number(), e = number(), f = number(), g = number();
                        s.kind = 'C';
                        s.p = { current * 2.0f - lastControl, base + juce::Point<float>(c, e), base + juce::Point<float>(f, g) };
                        s.count = 3;
                        lastControl = s.p[1];
                        current = s.p[2];
                        break;
                    }
                    case 'Q':
                    {
                        const float a = number(), b = number(), c = number(), e = number();
                        s.kind = 'Q';
                        s.p[0] = base + juce::Point<float>(a, b);
                        s.p[1] = base + juce::Point<float>(c, e);
                        s.count = 2;
                        current = s.p[1];
                        break;
                    }
                    default: s.kind = 'Z'; s.count = 0; current = start; break;
                }
                s.sub = juce::jmax(0, sub);
                out.push_back(s);
            }
            return out;
        }

        juce::Path build(const std::vector<Segment>& segments)
        {
            juce::Path p;
            for (const auto& s : segments)
                switch (s.kind)
                {
                    case 'M': p.startNewSubPath(s.p[0]); break;
                    case 'L': p.lineTo(s.p[0]); break;
                    case 'C': p.cubicTo(s.p[0], s.p[1], s.p[2]); break;
                    case 'Q': p.quadraticTo(s.p[0], s.p[1]); break;
                    default: p.closeSubPath(); break;
                }
            return p;
        }

        /** Every point of a page's path moved by `move(point, subpath)`. */
        template <class Move>
        juce::Path moved(const char* d, Move&& move)
        {
            auto segments = parse(d);
            for (auto& s : segments)
                for (int i = 0; i < s.count; ++i)
                    s.p[static_cast<std::size_t>(i)] = move(s.p[static_cast<std::size_t>(i)], s.sub);
            return build(segments);
        }

        /** A ratio of a setting to its starting value, kept within reason. */
        float ratio(float value, float start, float most = 4.0f) { return juce::jlimit(0.0f, most, start != 0.0f ? value / start : 0.0f); }

        /** y moved away from or toward a line `centre` by `k`, kept on the glass (2 to 68). */
        float about(float y, float centre, float k) { return juce::jlimit(2.0f, 68.0f, centre + (y - centre) * k); }

        /** A source's ring dying away: the drawing's decay, `tau` wide, made `k` times as long. */
        float ringing(juce::Point<float> q, float tau, float k)
        {
            const float grow = std::exp((q.x - 2.0f) / tau * (1.0f - 1.0f / juce::jmax(0.05f, k)));
            return about(q.y, 35.0f, grow);
        }


        /** A recording's outline (Sample, Grain): a line between its peaks, up and down, from x 2 to 94. */
        juce::Path outlineOf(const Outline& peaks)
        {
            juce::Path p;
            const int n = static_cast<int>(peaks.size());
            for (int i = 0; i < n; ++i)
            {
                const float x = 2.0f + 92.0f * static_cast<float>(i) / static_cast<float>(juce::jmax(1, n - 1));
                // as high as the page's (10 to 60), the marks' ends above and below it clear of it
                const float y = 35.0f + (i % 2 == 0 ? -1.0f : 1.0f) * 25.0f * juce::jlimit(0.0f, 1.0f, peaks[static_cast<std::size_t>(i)]);
                if (i == 0)
                    p.startNewSubPath(x, y);
                else
                    p.lineTo(x, y);
            }
            return p;
        }

        /** A line through n + 1 values from x 2 to 94, `y(i)` the i-th. */
        template <class Y>
        juce::Path across(int n, Y&& y)
        {
            juce::Path p;
            for (int i = 0; i <= n; ++i)
            {
                const juce::Point<float> q { 2.0f + 92.0f * static_cast<float>(i) / static_cast<float>(n), y(i) };
                if (i == 0)
                    p.startNewSubPath(q);
                else
                    p.lineTo(q);
            }
            return p;
        }

        /** A wave's level -1 to 1 on the glass, as high as the FM2 page's (35, 26 either way). */
        float waveY(double v) { return juce::jlimit(2.0f, 68.0f, 35.0f - 26.0f * static_cast<float>(v)); }

        /** FM4: the first cycle of a note (C4 at the voices' 96 kHz, 367 samples) from its start, as the generator makes it: its
            algorithm, ratios, levels, feedback and waves; the carriers summed and normalised, each one's average off. */
        juce::Path fm4Cycle(const std::function<float(const char*)>& units)
        {
            namespace sv3 = coolsynth::synth::v3;
            using Fm4 = sv3::Fm4Generator;
            constexpr double note = 261.6256, rate = voiceRate;
            const int steps = juce::roundToInt(rate / note); // 367 at the voices' rate
            const auto route = Fm4::routing(juce::roundToInt(units("Algorithm")));
            const std::array<const char*, 3> ratios { "Op 2 Ratio", "Op 3 Ratio", "Op 4 Ratio" }, levels { "Op 2 Level", "Op 3 Level", "Op 4 Level" };
            const std::array<const char*, 4> waveNames { "Op 1 Wave", "Op 2 Wave", "Op 3 Wave", "Op 4 Wave" };
            std::array<double, 4> hz {}, index {}, level {}, average {};
            std::array<int, 4> waves {};
            hz[0] = note;
            level[0] = 1.0;
            for (std::size_t i = 0; i < 4; ++i)
            {
                waves[i] = juce::jlimit(0, Fm4::waveCount - 1, juce::roundToInt(units(waveNames[i])));
                average[i] = Fm4::waveAverage(waves[i]);
            }
            for (std::size_t i = 1; i < 4; ++i)
                hz[i] = note * juce::jlimit(0.25, 16.0, static_cast<double>(units(ratios[i - 1])));
            for (std::size_t i = 1; i < 4; ++i)
            {
                const double setting = juce::jlimit(0.0, 1.0, static_cast<double>(units(levels[i - 1])));
                if (route.carrier[i])
                    level[i] = setting;
                double limit = sv3::FmGenerator::maxIndex;
                bool modulates = false;
                for (std::size_t to = 0; to < 4; ++to)
                    if (route.modulatedBy[to][i])
                    {
                        modulates = true;
                        limit = std::min(limit, sv3::FmGenerator::indexLimit(hz[to], hz[i] * (waves[i] == 0 ? 1.0 : 3.0), rate));
                    }
                if (modulates)
                    index[i] = std::min(Fm4::levelRadians * setting, limit);
            }
            const double feedback = Fm4::maxFeedbackRadians * juce::jlimit(0.0, 1.0, static_cast<double>(units("Feedback")))
                                    * juce::jlimit(0.0, 1.0, (0.45 * rate / hz[3] - 1.0) / 20.0);
            double feedback1 = 0.0, feedback2 = 0.0, weight = 0.0;
            for (std::size_t i = 0; i < 4; ++i)
                weight += route.carrier[i] ? level[i] : 0.0;
            std::vector<double> cycle;
            for (int s = 0; s <= steps; ++s)
            {
                std::array<double, 4> out {};
                for (int i = 3; i >= 0; --i)
                {
                    const auto ui = static_cast<std::size_t>(i);
                    double phase = juce::MathConstants<double>::twoPi * hz[ui] / rate * static_cast<double>(s);
                    for (std::size_t from = 0; from < 4; ++from)
                        if (route.modulatedBy[ui][from])
                            phase += index[from] * out[from];
                    if (i == 3)
                        phase += feedback * 0.5 * (feedback1 + feedback2);
                    out[ui] = Fm4::operatorWave(waves[ui], phase);
                }
                feedback2 = feedback1;
                feedback1 = out[3];
                double sum = 0.0;
                for (std::size_t i = 0; i < 4; ++i)
                    if (route.carrier[i])
                        sum += level[i] * (out[i] - average[i]);
                cycle.push_back(sum / std::max(1.0, weight));
            }
            return across(steps, [&](int i) { return waveY(cycle[static_cast<std::size_t>(i)]); });
        }

        /** A source's sound as the engine plays it (0.9.7, WP23): the generator itself, at the voices' rate, a C4 struck
            at `velocity`, every setting the card's; one cycle from the start of cycle `cycle` (0: the note's first), its
            two samples' delay taken off, the left and right averaged. */
        template <typename Generator>
        std::vector<double> playedCycle(const std::function<float(const char*)>& units, int cycle, float velocity)
        {
            namespace sv3 = coolsynth::synth::v3;
            constexpr double note = 261.6256;
            constexpr int block = 64;
            const auto& d = Generator::descriptor();
            sv3::SlotParams params;
            for (int i = 0; i < d.usedParams; ++i)
                params.p[static_cast<std::size_t>(i)] = units(d.params[static_cast<std::size_t>(i)].name);
            params.frequencyHz = static_cast<float>(note);
            sv3::SlotMemory memory;
            memory.allocate(Generator::memoryFloats(voiceRate, block) + 16);
            auto generator = std::make_unique<Generator>();
            generator->prepare(voiceRate, block, memory);
            sv3::NoteContext struck;
            struck.velocity = velocity;
            generator->noteOn(struck);
            const double period = voiceRate / note;
            const int start = static_cast<int>(std::lround(cycle * period)) + sv3::generatorLatencySamples;
            const int count = juce::roundToInt(period);
            std::vector<float> left(static_cast<std::size_t>(start + count + block)), right(left.size());
            for (int at = 0; at < start + count; at += block)
                generator->process(left.data() + at, right.data() + at, block, params);
            std::vector<double> out;
            for (int i = 0; i <= count; ++i)
                out.push_back(0.5 * (static_cast<double>(left[static_cast<std::size_t>(start + i)]) + right[static_cast<std::size_t>(start + i)]));
            return out;
        }

        /** One source slot played for a picture: its generator, its settings, its pitch (Octave, Semitone, Fine from C4,
            as the voice gives it with or without Key Track at C4), its Combine with the slot before. */
        struct Player
        {
            virtual ~Player() = default;
            virtual void play(float* left, float* right, int samples) = 0;
            virtual void linkTo(const coolsynth::synth::v3::GeneratorLink&) = 0;
            [[nodiscard]] virtual coolsynth::synth::v3::GeneratorLink link() const = 0;
        };

        template <typename Generator>
        struct PlayerOf final : Player
        {
            PlayerOf(const std::function<float(const char*)>& units, int block, float velocity)
            {
                namespace sv3 = coolsynth::synth::v3;
                const auto& d = Generator::descriptor();
                for (int i = 0; i < d.usedParams; ++i)
                    params.p[static_cast<std::size_t>(i)] = units(d.params[static_cast<std::size_t>(i)].name);
                params.pitchSemitones = 12.0f * units("Octave") + units("Semitone") + units("Fine") / 100.0f;
                params.frequencyHz = static_cast<float>(261.6256 * std::exp2(params.pitchSemitones / 12.0f));
                const int combine = juce::roundToInt(units("Combine"));
                params.combine = combine >= 1 && combine <= 4 ? static_cast<sv3::Combine>(combine) : sv3::Combine::off;
                params.combineAmount = juce::jlimit(0.0f, 1.0f, units("Amount"));
                memory.allocate(Generator::memoryFloats(voiceRate, block) + 16);
                generator = std::make_unique<Generator>();
                generator->prepare(voiceRate, block, memory);
                sv3::NoteContext struck;
                struck.velocity = velocity;
                generator->noteOn(struck);
            }
            void play(float* left, float* right, int samples) override { generator->process(left, right, samples, params); }
            void linkTo(const coolsynth::synth::v3::GeneratorLink& in) override
            {
                if (params.combine != coolsynth::synth::v3::Combine::off)
                    generator->setLink(in);
            }
            [[nodiscard]] coolsynth::synth::v3::GeneratorLink link() const override { return generator->link(); }

            coolsynth::synth::v3::SlotParams params;
            coolsynth::synth::v3::SlotMemory memory;
            std::unique_ptr<Generator> generator;
        };

        /** The sources with one cycle to draw, as their generators play it; null for the others. */
        std::unique_ptr<Player> playerFor(const juce::String& type, const std::function<float(const char*)>& units, int block)
        {
            namespace sv3 = coolsynth::synth::v3;
            if (type == "VA")
                return std::make_unique<PlayerOf<sv3::VaGenerator>>(units, block, 1.0f);
            if (type == "Wavetable")
                return std::make_unique<PlayerOf<sv3::WavetableGenerator>>(units, block, 1.0f);
            if (type == "FM2")
                return std::make_unique<PlayerOf<sv3::FmGenerator>>(units, block, 1.0f);
            if (type == "FM4")
                return std::make_unique<PlayerOf<sv3::Fm4Generator>>(units, block, 1.0f);
            if (type == "Chip")
                return std::make_unique<PlayerOf<sv3::ChipGenerator>>(units, block, 1.0f);
            if (type == "TB-303")
                return std::make_unique<PlayerOf<sv3::Tb303Generator>>(units, block, 0.5f); // unaccented
            return nullptr;
        }

        /** A played cycle across the glass, as high as the FM2 page's waves; `scaled`: its largest swing to the page's. */
        juce::Path cyclePath(std::vector<double> cycle, bool scaled)
        {
            double peak = 0.0;
            for (const double v : cycle)
                peak = std::max(peak, std::abs(v));
            const double k = scaled && peak > 1.0e-9 ? 1.0 / peak : 1.0;
            return across(static_cast<int>(cycle.size()) - 1, [&](int i) { return waveY(k * cycle[static_cast<std::size_t>(i)]); });
        }

        /** Wavetable: one cycle of the frame at its Position (two neighbours blended, as the generator reads them). */
        juce::Path wavetableFrame(int table, float position)
        {
            namespace sv3 = coolsynth::synth::v3;
            const auto& bank = sv3::WavetableBank::instance();
            const float at = juce::jlimit(0.0f, 1.0f, position) * static_cast<float>(sv3::WavetableBank::frames - 1);
            const int a = std::max(0, std::min(sv3::WavetableBank::frames - 2, static_cast<int>(at)));
            const float blend = at - static_cast<float>(a);
            const float* first = bank.frame(table, a, 0);
            const float* second = bank.frame(table, a + 1, 0);
            constexpr int n = 184;
            return across(n, [&](int i)
            {
                const int k = juce::jlimit(0, sv3::WavetableBank::tableSize - 1, i * sv3::WavetableBank::tableSize / n);
                return waveY(first[k] + (second[k] - first[k]) * blend);
            });
        }

        /** A user's own table (0.9.6, TODO 45): the frame at its Position, two neighbours blended as the generator reads
            them, from the screens' read (Read::frames, 185 points a cycle, both ends). */
        juce::Path userFrame(const std::vector<std::vector<float>>& frames, float position)
        {
            const int count = static_cast<int>(frames.size());
            const float at = juce::jlimit(0.0f, 1.0f, position) * static_cast<float>(std::max(0, count - 1));
            const int a = std::max(0, std::min(count - 1, static_cast<int>(at)));
            const int b = std::min(count - 1, a + 1);
            const float blend = at - static_cast<float>(a);
            const auto& first = frames[static_cast<std::size_t>(a)];
            const auto& second = frames[static_cast<std::size_t>(b)];
            const int n = static_cast<int>(first.size()) - 1; // across() draws n + 1 points, both ends of the cycle
            if (n < 1 || second.size() != first.size())
                return {};
            return across(n, [&](int i)
            {
                const auto k = static_cast<std::size_t>(i);
                return waveY(first[k] + (second[k] - first[k]) * blend);
            });
        }

        /** Folder: its transfer curve, the input -1 to 1 across the glass, out as the processor folds it (its Drive,
            Symmetry and Mix; the blocker that takes the bias's offset off over time is left out). */
        juce::Path folderCurve(float driveDb, float symmetry, float mix)
        {
            const double gain = std::pow(10.0, juce::jlimit(0.0, 30.0, static_cast<double>(driveDb)) / 20.0);
            const double bias = juce::jlimit(-1.0, 1.0, static_cast<double>(symmetry)), wet = juce::jlimit(0.0, 1.0, static_cast<double>(mix));
            constexpr int n = 184;
            return across(n, [&](int i)
            {
                const double x = -1.0 + 2.0 * static_cast<double>(i) / n;
                return waveY(x + (coolsynth::synth::v3::FolderProcessor::fold(gain * x + bias) - x) * wet);
            });
        }

        /** EQ: its response from 20 Hz to 20 kHz across the glass (logarithmic), the four shelves as the effect makes them
            at 48 kHz (RBJ's cookbook, slope 1): 150 Hz Low, the tilt's pair at 1 kHz, 6 kHz High. 0 dB at 35, 15 dB (the
            most Low or High and the tilt reach) 25 above or below it. */
        juce::Path eqResponse(float lowDb, float tiltDb, float highDb)
        {
            constexpr double rate = 48000.0;
            struct Shelf { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
            const auto shelf = [](bool high, double hz, double gainDb)
            {
                Shelf c;
                if (std::abs(gainDb) < 1.0e-3)
                    return c;
                const double a = std::pow(10.0, gainDb / 40.0), w0 = juce::MathConstants<double>::twoPi * hz / rate;
                const double cw = std::cos(w0), sq = 2.0 * std::sqrt(a) * std::sin(w0) / 2.0 * std::sqrt(2.0);
                double b0, b1, b2, a0, a1, a2;
                if (! high)
                {
                    b0 = a * ((a + 1) - (a - 1) * cw + sq); b1 = 2 * a * ((a - 1) - (a + 1) * cw); b2 = a * ((a + 1) - (a - 1) * cw - sq);
                    a0 = (a + 1) + (a - 1) * cw + sq; a1 = -2 * ((a - 1) + (a + 1) * cw); a2 = (a + 1) + (a - 1) * cw - sq;
                }
                else
                {
                    b0 = a * ((a + 1) + (a - 1) * cw + sq); b1 = -2 * a * ((a - 1) + (a + 1) * cw); b2 = a * ((a + 1) + (a - 1) * cw - sq);
                    a0 = (a + 1) - (a - 1) * cw + sq; a1 = 2 * ((a - 1) - (a + 1) * cw); a2 = (a + 1) - (a - 1) * cw - sq;
                }
                return Shelf { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
            };
            const double tilt = juce::jlimit(-6.0, 6.0, static_cast<double>(tiltDb));
            const std::array<Shelf, 4> stages { shelf(false, 150.0, juce::jlimit(-12.0, 12.0, static_cast<double>(lowDb))), shelf(false, 1000.0, -0.5 * tilt),
                                                shelf(true, 1000.0, 0.5 * tilt), shelf(true, 6000.0, juce::jlimit(-12.0, 12.0, static_cast<double>(highDb))) };
            constexpr int n = 184;
            return across(n, [&](int i)
            {
                const double hz = 20.0 * std::pow(1000.0, static_cast<double>(i) / n), w = juce::MathConstants<double>::twoPi * hz / rate;
                const std::complex<double> z1 = std::polar(1.0, -w), z2 = z1 * z1;
                double db = 0.0;
                for (const auto& c : stages)
                    db += 20.0 * std::log10(std::abs((c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2)));
                return juce::jlimit(2.0f, 68.0f, 35.0f - 25.0f / 15.0f * static_cast<float>(db));
            });
        }

        /** The Drive effect (a layer's and the master's): its transfer curve, the input -1 to 1 across, out as
            GlobalFxRack shapes it, tanh(g x) / tanh(g) with g = 1 + 15 Amount (its computeDrivePreGain, kept private
            there: held by "Screens (0.9.7): the transfer curves" against the real rack), Mix between (0.9.7, WP23). */
        juce::Path driveEffectCurve(float amount, float mix)
        {
            const double g = 1.0 + 15.0 * juce::jlimit(0.0, 1.0, static_cast<double>(amount)), wet = juce::jlimit(0.0, 1.0, static_cast<double>(mix));
            constexpr int n = 184;
            return across(n, [&](int i)
            {
                const double x = -1.0 + 2.0 * static_cast<double>(i) / n;
                return waveY(x + (std::tanh(g * x) / std::tanh(g) - x) * wet);
            });
        }

        /** The Drive shaper: its transfer curve by DriveProcessor::shape at its gain (0.25 x 10^(dB / 20)), normalised to
            its larger peak as the processor does, the curve chosen, Mix between (0.9.7, WP23). Tube's offset, which its
            blocker takes off as the sound plays, is left in: the curve passes through the middle. */
        juce::Path driveShaperCurve(float driveDb, int curve, float mix)
        {
            using Drive = coolsynth::synth::v3::DriveProcessor;
            const auto c = static_cast<Drive::Curve>(juce::jlimit(0, 2, curve));
            const double gain = Drive::kHeadroom * std::pow(10.0, juce::jlimit(0.0, 36.0, static_cast<double>(driveDb)) / 20.0);
            const double normalise = 1.0 / std::max(1.0e-6, std::max(std::abs(Drive::shape(c, gain)), std::abs(Drive::shape(c, -gain))));
            const double wet = juce::jlimit(0.0, 1.0, static_cast<double>(mix));
            constexpr int n = 184;
            return across(n, [&](int i)
            {
                const double x = -1.0 + 2.0 * static_cast<double>(i) / n;
                return waveY(x + (Drive::shape(c, gain * x) * normalise - x) * wet);
            });
        }

        /** The Crusher: one cycle of a full-scale C4 sine at 48 kHz (183.5 samples across), as CrusherProcessor plays
            it: below 47.9 kHz each sample held until its Rate takes the next (the first at the start), rounded to the grid
            of 2 / 2^Bits, Mix between (0.9.7, WP23: the page's steps drew silence at 1 and 2 bits). */
        juce::Path crusherCycle(float bits, float rate, float mix)
        {
            constexpr double sampleRate = voiceRate, note = 261.6256;
            constexpr double samples = sampleRate / note;
            const double step = 2.0 / std::exp2(juce::jlimit(1.0, 16.0, static_cast<double>(bits)));
            const bool holding = rate < 47900.0f;
            const double holdStep = juce::jlimit(1000.0, sampleRate, static_cast<double>(rate)) / sampleRate;
            const double wet = juce::jlimit(0.0, 1.0, static_cast<double>(mix));
            const auto input = [&](int n) { return std::sin(juce::MathConstants<double>::twoPi * static_cast<double>(n) / samples); };
            juce::Path p;
            double phase = 1.0, held = 0.0;
            const int count = static_cast<int>(std::ceil(samples));
            for (int n = 0; n < count; ++n)
            {
                if (holding)
                {
                    phase += holdStep;
                    if (phase >= 1.0)
                    {
                        phase -= std::floor(phase);
                        held = input(n);
                    }
                }
                else
                    held = input(n);
                const double crushed = std::round(held / step) * step, x = input(n);
                const float y = waveY(x + (crushed - x) * wet);
                const float a = 2.0f + 92.0f * static_cast<float>(n / samples), b = 2.0f + 92.0f * static_cast<float>(std::min(samples, n + 1.0) / samples);
                if (n == 0)
                    p.startNewSubPath(a, y);
                else
                    p.lineTo(a, y);
                p.lineTo(b, y);
            }
            return p;
        }

        /** The Compressor's static curve (its peak detector held at a level): the input from -48 to 0 dB across, out
            on the same scale up the glass (the mock-up's, 0 dB at the top right), the soft knee as Compressor.cpp's
            computeGainReductionDb (private there; held against the real compressor): the threshold Amount x -24 dB, the
            ratio 1 + 5 Amount, the knee 6 dB; before the make-up gain, Mix between (0.9.7, WP23). */
        juce::Path compressorCurve(float amount, float mix)
        {
            using C = coolsynth::synth::Compressor;
            const double a = juce::jlimit(0.0, 1.0, static_cast<double>(amount)), wet = juce::jlimit(0.0, 1.0, static_cast<double>(mix));
            const double threshold = a * C::minThresholdDb, ratio = 1.0 + a * (C::maxRatio - 1.0), knee = C::kneeWidthDb;
            constexpr int n = 184;
            return across(n, [&](int i)
            {
                const double in = -48.0 + 48.0 * static_cast<double>(i) / n;
                const double over = in - threshold, half = 0.5 * knee, factor = 1.0 - 1.0 / std::max(1.0, ratio);
                const double reduction = over <= -half ? 0.0 : over >= half ? over * factor : (over + half) * (over + half) / (2.0 * knee) * factor;
                const double gain = 1.0 + (std::pow(10.0, -reduction / 20.0) - 1.0) * wet;
                const double out = in + 20.0 * std::log10(gain);
                return juce::jlimit(2.0f, 68.0f, 64.0f - static_cast<float>((out + 48.0) / 48.0 * 60.0));
            });
        }

        /** The Pump: its gain through four of its divisions across (22 a division, the page's), Pump::gainAt itself (the
            designed curve: down by Depth within 2 ms, back along a square over Release's share), at 120 BPM for the
            attack's width; gain 1 at y 16, 0 at 58 (0.9.7, WP23: the page's dip stopped at 72 % and ignored Release). */
        juce::Path pumpCurve(float depth, float release, int division)
        {
            const double period = 48.0 * coolsynth::synth::delayDivisionMs(division, 120.0), attack = 0.002 * 48000.0;
            juce::Path p;
            constexpr int perDivision = 88;
            for (int i = 0; i <= 4 * perDivision + 16; ++i)
            {
                const double phase = static_cast<double>(i) / perDivision;
                const float x = 2.0f + 22.0f * static_cast<float>(phase);
                if (x > 94.0f)
                    break;
                const auto yOf = [&](double at) { return 16.0f + 42.0f * (1.0f - juce::jlimit(0.0f, 1.0f, coolsynth::synth::Pump::gainAt(at, depth, release, period, attack))); };
                if (i == 0)
                    p.startNewSubPath(x, yOf(phase));
                else
                    p.lineTo(x, yOf(phase));
                if (i % perDivision == 0) // the 2 ms drop at a division's start, to its foot
                {
                    const double foot = phase + attack / period;
                    p.lineTo(2.0f + 22.0f * static_cast<float>(foot), yOf(foot));
                }
            }
            return p;
        }

        /** Formant: its response, 100 Hz to 8 kHz across (logarithmic), 0 dB at 30 and 0.45 a dB as the filters': the
            three band-passes in parallel at vowelAt's formants over Size, Q 3 to 25 by Resonance, their levels and the
            make-up FormantProcessor gives them, Mix with the dry sound; trapezoidal, at 48 kHz (0.9.7, WP23: Vowel and
            Resonance did not move the page's picture). */
        juce::Path formantResponse(float vowel, float size, float resonance, float mix)
        {
            using F = coolsynth::synth::v3::FormantProcessor;
            constexpr double rate = voiceRate, pi = juce::MathConstants<double>::pi;
            std::array<float, F::formants> hz {}, level {};
            F::vowelAt(vowel, hz, level);
            const double scale = juce::jlimit(0.5, 2.0, static_cast<double>(size));
            const double q = 3.0 * std::pow(25.0 / 3.0, juce::jlimit(0.0, 1.0, static_cast<double>(resonance))), k = 1.0 / q;
            const double makeup = 1.2 * std::sqrt(q / 3.0), wet = juce::jlimit(0.0, 1.0, static_cast<double>(mix));
            constexpr int n = 184;
            return across(n, [&](int i)
            {
                const double f = 100.0 * std::pow(80.0, static_cast<double>(i) / n), wf = std::tan(pi * f / rate);
                std::complex<double> sum = 0.0;
                for (std::size_t b = 0; b < hz.size(); ++b)
                {
                    const double fc = juce::jlimit(50.0, 0.45 * rate, static_cast<double>(hz[b]) / scale);
                    const std::complex<double> s(0.0, wf / std::tan(pi * fc / rate));
                    sum += static_cast<double>(level[b]) * k * s / (s * s + k * s + 1.0);
                }
                const double gain = std::abs((1.0 - wet) + wet * makeup * sum);
                return juce::jlimit(4.0f, 64.0f, 30.0f - 0.45f * 20.0f * static_cast<float>(std::log10(std::max(gain, 1.0e-6))));
            });
        }

        /** Comb: its response at C4 (Key Track neutral there), the line tuned by Tune, 0 to 3.8 times its C4 across
            (linear, the page's teeth 24 apart at C4), 0 dB at 44 and 2 a dB: x + Mix (y - x), y = x / (1 - fb D z^-N),
            the feedback's sign by Polarity and D the loop's damping low-pass, as CombProcessor; at 48 kHz (0.9.7, WP23:
            Tune and Polarity did not move the page's picture). */
        juce::Path combResponse(float tune, float feedback, float damping, bool negative, float mix)
        {
            using C = coolsynth::synth::v3::CombProcessor;
            constexpr double rate = voiceRate, c4 = C::keyReferenceHz;
            const double hz = juce::jlimit(static_cast<double>(C::lowestHz), 0.25 * rate, c4 * std::exp2(juce::jlimit(-24.0, 24.0, static_cast<double>(tune)) / 12.0));
            const double delay = std::max(2.0, rate / hz);
            const double fb = (negative ? -1.0 : 1.0) * juce::jlimit(0.0, static_cast<double>(C::maxFeedback), static_cast<double>(feedback));
            const double coefficient = 1.0 - 0.95 * juce::jlimit(0.0, 1.0, static_cast<double>(damping));
            const double wet = juce::jlimit(0.0, 1.0, static_cast<double>(mix));
            constexpr int n = 368;
            return across(n, [&](int i)
            {
                const double f = c4 * 92.0 / 24.0 * static_cast<double>(i) / n, w = juce::MathConstants<double>::twoPi * f / rate;
                const std::complex<double> z1 = std::polar(1.0, -w), zn = std::polar(1.0, -w * delay);
                const std::complex<double> d = coefficient / (1.0 - (1.0 - coefficient) * z1);
                const double gain = std::abs((1.0 - wet) + wet / (1.0 - fb * d * zn));
                return juce::jlimit(4.0f, 66.0f, 44.0f - 2.0f * 20.0f * static_cast<float>(std::log10(std::max(gain, 1.0e-6))));
            });
        }

        /** A mark on a recording: a short line at the top and the foot of the glass at a place 0 to 1 of it. */
        void mark(juce::Path& p, float place)
        {
            const float x = 2.0f + 92.0f * juce::jlimit(0.0f, 1.0f, place);
            p.startNewSubPath(x, 2.0f);
            p.lineTo(x, 10.0f);
            p.startNewSubPath(x, 60.0f);
            p.lineTo(x, 68.0f);
        }
    }

    const Outline& factoryOutline(int sample)
    {
        namespace sv3 = coolsynth::synth::v3;
        static std::array<Outline, sv3::SampleBank::sampleCount> kept;
        static const Outline none;
        if (sample < 0 || sample >= sv3::SampleBank::sampleCount)
            return none;
        auto& peaks = kept[static_cast<std::size_t>(sample)];
        if (peaks.empty())
        {
            constexpr int columns = 24; // about 4 of the box's units apart: a line as the page's, not a block
            const float* data = sv3::SampleBank::instance().data(sample, 0);
            if (data == nullptr)
                return none;
            const int per = sv3::SampleBank::length / columns;
            float loudest = 1.0e-6f;
            for (int c = 0; c < columns; ++c)
            {
                float most = 0.0f;
                for (int f = c * per; f < (c + 1) * per; ++f)
                    most = std::max(most, std::abs(data[f]));
                peaks.push_back(most);
                loudest = std::max(loudest, most);
            }
            for (auto& peak : peaks)
                peak /= loudest;
        }
        return peaks;
    }

    const char* pagePath(int kind, const juce::String& type)
    {
        const auto* p = pageOf(kind, type);
        return p != nullptr ? p->path : nullptr;
    }

    namespace
    {
        constexpr int tablePoints = 184; // a frame's cycle across the glass, as wavetableFrame draws it

        /** Peaks in 24 columns, the loudest 1: as factoryOutline, a long recording read at a stride. */
        Outline peaksOf(const std::function<float(int)>& sampleAt, int frames)
        {
            constexpr int columns = 24;
            Outline peaks;
            if (frames <= 0)
                return peaks;
            const int per = std::max(1, frames / columns), stride = std::max(1, per / 2000);
            float loudest = 1.0e-6f;
            for (int c = 0; c < columns; ++c)
            {
                float most = 0.0f;
                for (int f = c * per; f < std::min(frames, (c + 1) * per); f += stride)
                    most = std::max(most, std::abs(sampleAt(f)));
                peaks.push_back(most);
                loudest = std::max(loudest, most);
            }
            for (auto& peak : peaks)
                peak /= loudest;
            return peaks;
        }

        /** The recording a screen shows of a style: the zone nearest middle C, its loudest velocity, its first take. */
        Outline styleOutline(const coolsynth::synth::v3::LoadedStyle& style)
        {
            const coolsynth::synth::v3::SampleZone* best = nullptr;
            const auto off = [](const coolsynth::synth::v3::SampleZone& z) { return std::abs(z.root - 60); };
            for (const auto& z : style.zones)
                if (best == nullptr || off(z) < off(*best) || (off(z) == off(*best) && (z.highVelocity > best->highVelocity
                                                                                        || (z.highVelocity == best->highVelocity && z.take < best->take))))
                    best = &z;
            return best != nullptr ? peaksOf([best](int f) { return best->at(f, 0); }, best->frames) : Outline();
        }

        /** One worker for the screens' reads, its results kept by key ("user:<name>:<modified>", "style:<i>:<s>").
            Shared while a card holds it (keepReads): it ends with the last panel, never at a plugin's unloading, where
            joining a thread could wait on the loader. */
        class Reader
        {
        public:
            using Job = std::function<std::shared_ptr<const Read>()>;

            ~Reader()
            {
                {
                    const std::lock_guard<std::mutex> hold(lock);
                    quitting = true;
                }
                wake.notify_all();
                if (worker.joinable())
                    worker.join();
            }

            /** The kept result, else null and the job queued once; `again`: a null result is tried again for 30 s. */
            std::shared_ptr<const Read> get(const juce::String& key, Job job, bool again)
            {
                const std::lock_guard<std::mutex> hold(lock);
                if (const auto it = kept.find(key); it != kept.end())
                    return it->second;
                if (asked.insert(key).second)
                {
                    queue.push_back({ key, std::move(job), again, 0 });
                    if (! worker.joinable())
                        worker = std::thread([this] { run(); });
                    wake.notify_all();
                }
                return nullptr;
            }

            [[nodiscard]] int done() const noexcept { return finished.load(std::memory_order_acquire); }

            bool waitIdle(int milliseconds)
            {
                std::unique_lock<std::mutex> hold(lock);
                return idle.wait_for(hold, std::chrono::milliseconds(milliseconds), [this] { return queue.empty() && ! busy; });
            }

        private:
            struct Task
            {
                juce::String key;
                Job job;
                bool again = false;
                int tries = 0;
            };

            void run()
            {
                std::unique_lock<std::mutex> hold(lock);
                for (;;)
                {
                    wake.wait(hold, [this] { return quitting || ! queue.empty(); });
                    if (quitting)
                        return;
                    auto task = std::move(queue.front());
                    queue.pop_front();
                    busy = true;
                    hold.unlock();
                    auto result = task.job();
                    hold.lock();
                    busy = false;
                    if (result != nullptr)
                    {
                        kept[task.key] = std::move(result);
                        finished.fetch_add(1, std::memory_order_release);
                    }
                    else if (task.again && ++task.tries < 150)
                    {
                        // a style still loading: again in 200 ms, after what else waits
                        queue.push_back(std::move(task));
                        wake.wait_for(hold, std::chrono::milliseconds(200), [this] { return quitting; });
                    }
                    else
                        asked.erase(task.key); // asked again the next time a card reads it
                    if (queue.empty())
                        idle.notify_all();
                }
            }

            std::mutex lock;
            std::condition_variable wake, idle;
            std::deque<Task> queue;
            std::map<juce::String, std::shared_ptr<const Read>> kept;
            std::set<juce::String> asked;
            std::atomic<int> finished { 0 };
            bool busy = false, quitting = false;
            std::thread worker;
        };
    }

    std::shared_ptr<void> keepReads()
    {
        return std::make_shared<juce::SharedResourcePointer<Reader>>();
    }

    std::shared_ptr<const Read> userFileRead(const juce::String& name)
    {
        if (name.isEmpty())
            return nullptr;
        // the file's time in the key: a file put back or written over is read again (K15)
        const auto file = coolsynth::synth::v3::UserLibrary::instance().folder().getChildFile(name);
        const auto key = "user:" + name + ":" + juce::String(file.getLastModificationTime().toMilliseconds());
        return juce::SharedResourcePointer<Reader>()->get(key, [file]
        {
            namespace sv3 = coolsynth::synth::v3;
            auto out = std::make_shared<Read>();
            if (! file.exists())
                return std::shared_ptr<const Read>(out); // nothing to show: the page's picture, the card says Missing (K15)
            const auto loaded = sv3::UserLibrary::load(file);
            if (loaded.sample != nullptr)
                out->outline = styleOutline(*loaded.sample);
            if (const auto* table = loaded.wavetable.get())
                for (int f = 0; f < table->frameCount; ++f)
                {
                    const float* cycle = table->frame(f, 0);
                    std::vector<float> points(static_cast<std::size_t>(tablePoints) + 1); // both ends, as across() draws them
                    for (int i = 0; i <= tablePoints; ++i)
                        points[static_cast<std::size_t>(i)] = cycle[juce::jlimit(0, sv3::WavetableBank::tableSize - 1, i * sv3::WavetableBank::tableSize / tablePoints)];
                    out->frames.push_back(std::move(points));
                }
            return std::shared_ptr<const Read>(out);
        }, false);
    }

    std::shared_ptr<const Read> instrumentRead(int instrument, int style)
    {
        if (instrument < 0 || style < 0)
            return nullptr;
        return juce::SharedResourcePointer<Reader>()->get("style:" + juce::String(instrument) + ":" + juce::String(style), [instrument, style]() -> std::shared_ptr<const Read>
        {
            namespace sv3 = coolsynth::synth::v3;
            auto& library = sv3::SampleLibrary::instance();
            if (! library.installed(instrument, style))
                return std::make_shared<Read>(); // not here: the page's picture, the row greyed (WP14)
            // its memory is not reused while this scope stands (as a block that plays it)
            const sv3::SampleLibrary::ReadScope scope;
            const auto* loaded = library.request(instrument, style); // the slot asks every block: in memory once loaded
            if (loaded == nullptr)
                return nullptr; // still loading: tried again
            auto out = std::make_shared<Read>();
            out->outline = styleOutline(*loaded);
            return out;
        }, true);
    }

    std::optional<juce::Path> combined(const juce::String& type, const Reading& self, const juce::String& beforeType, const Reading& before)
    {
        const auto unitsOf = [](const Reading& r) { return [&r](const char* name) { return r.units ? r.units(name) : 0.0f; }; };
        const int mode = juce::roundToInt(unitsOf(self)("Combine"));
        if (mode < 1 || mode > 4)
            return std::nullopt;
        constexpr int block = 64;
        auto first = playerFor(beforeType, unitsOf(before), block), second = playerFor(type, unitsOf(self), block);
        if (first == nullptr || second == nullptr)
            return std::nullopt;
        // both play together, block by block, as a voice plays them; a cycle 31 ms in, its two samples' delay taken off
        const double period = voiceRate / 261.6256;
        const int start = static_cast<int>(std::lround(8.0 * period)) + coolsynth::synth::v3::generatorLatencySamples;
        const int count = juce::roundToInt(period);
        std::array<float, block> l1 {}, r1 {};
        std::vector<float> left(static_cast<std::size_t>(start + count + block)), right(left.size());
        for (int at = 0; at < start + count; at += block)
        {
            first->play(l1.data(), r1.data(), block);
            second->linkTo(first->link());
            second->play(left.data() + at, right.data() + at, block);
        }
        std::vector<double> cycle;
        for (int i = 0; i <= count; ++i)
            cycle.push_back(0.5 * (static_cast<double>(left[static_cast<std::size_t>(start + i)]) + right[static_cast<std::size_t>(start + i)]));
        return cyclePath(std::move(cycle), true);
    }

    int readsDone() noexcept { return juce::SharedResourcePointer<Reader>()->done(); }

    bool waitForReads(int milliseconds) { return juce::SharedResourcePointer<Reader>()->waitIdle(milliseconds); }

    Picture pictureOf(int kind, const juce::String& type, const Reading& r, const Outline& outline, const std::vector<std::vector<float>>* frames)
    {
        Picture out;
        const auto* page = pageOf(kind, type);
        if (page == nullptr)
            return out;
        out.drawn = true;
        out.fill = page->fill;
        const auto units = [&r](const char* name) { return r.units ? r.units(name) : 0.0f; };
        const auto place = [&r](const char* name) { return r.place ? r.place(name) : 0.0f; };
        const auto text = [&r](const char* name) { return r.text ? r.text(name) : juce::String(); };
        const auto still = [&]
        {
            out.line = juce::Drawable::parseSVGPath(page->path);
            out.still = true;
        };
        const juce::String t(type);
        if (kind == 0)
        {
            if (t == "Noise")
            {
                // Tone: the noise's brightness; darker, each point pulled toward its neighbours' mean
                auto s = parse(page->path);
                const float tone = juce::jlimit(0.0f, 1.0f, units("Tone"));
                auto ys = std::vector<float>();
                for (const auto& seg : s)
                    ys.push_back(seg.p[0].y);
                for (std::size_t i = 0; i < s.size(); ++i)
                {
                    const float mean = (ys[i == 0 ? 0 : i - 1] + ys[i] + ys[i + 1 < ys.size() ? i + 1 : i]) / 3.0f;
                    s[i].p[0].y = mean + (ys[i] - mean) * tone;
                }
                out.line = build(s);
            }
            else if (t == "FM2") // the note's first cycle at C4, as the generator plays it (0.9.7, WP23: FM4's way)
                out.line = cyclePath(playedCycle<coolsynth::synth::v3::FmGenerator>(units, 0, 1.0f), false);
            else if (t == "String")
            {
                // where the string is picked (its ends true: 0 and 1 of it), how hard (Pick)
                const float pos = units("Pick Position");
                const float f = pos <= 0.2f ? 0.02f + (pos - 0.02f) * (24.0f / 88.0f - 0.02f) / 0.18f
                                            : 24.0f / 88.0f + (pos - 0.2f) * (0.5f - 24.0f / 88.0f) / 0.3f;
                const float y = juce::jlimit(2.0f, 36.0f, 36.0f - 24.0f * ratio(units("Pick"), 0.7f, 1.5f));
                out.line = moved(page->path, [&](juce::Point<float> q, int) { return q == juce::Point<float>(28.0f, 12.0f) ? juce::Point<float>(4.0f + 88.0f * f, y) : q; });
            }
            else if (t == "Modal")
                out.line = moved(page->path, [&](juce::Point<float> q, int) { return juce::Point<float>(q.x, ringing(q, 39.5f, ratio(units("Decay"), 1.0f, 10.0f))); });
            else if (t == "Kick")
                out.line = moved(page->path, [&](juce::Point<float> q, int) { return juce::Point<float>(q.x, ringing(q, 72.0f, ratio(units("Decay"), 600.0f, 16.0f))); });
            else if (t == "TB-303") // a cycle 31 ms into an unaccented C4, its filter and envelope as played (0.9.7, WP23)
                out.line = cyclePath(playedCycle<coolsynth::synth::v3::Tb303Generator>(units, 8, 0.5f), true);
            else if (t == "Chip") // a cycle 31 ms into a C4: its chip's wave, width, steps and output (0.9.7, WP23)
                out.line = cyclePath(playedCycle<coolsynth::synth::v3::ChipGenerator>(units, 8, 1.0f), true);
            else if (t == "808 Drums" || t == "808 Metal" || t == "808 Snare & Clap")
            {
                // each hit as high as its instrument's level (the page's at 80 %)
                std::vector<const char*> who;
                if (t == "808 Drums")
                    who = { "BD Level", "LT/LC Level", "BD Level", "MT/MC Level", "HT/HC Level" };
                else if (t == "808 Metal")
                    who = { "CH Level", "CH Level", "CH Level", "OH Level", "CH Level", "CH Level", "CH Level", "CY Level" };
                else
                    who = { "SD Level", "SD Level", "SD Level", "CP/MA Level", "CP/MA Level", "CP/MA Level" };
                out.line = moved(page->path, [&](juce::Point<float> q, int sub)
                {
                    const float k = ratio(units(who[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(who.size()) - 1, sub))]), 0.8f, 1.25f);
                    return juce::Point<float>(q.x, about(q.y, 62.0f, k));
                });
            }
            else if (t == "Sample" || t == "Grain")
            {
                // the recording the slot plays, with its marks; the page's picture until its outline is there
                if (outline.empty())
                    still();
                else
                {
                    out.line = outlineOf(outline);
                    if (t == "Sample")
                    {
                        mark(out.line, units("Start"));
                        if (text("Loop") == "On")
                        {
                            mark(out.line, units("Loop Start"));
                            mark(out.line, units("Loop End"));
                        }
                    }
                    else
                    {
                        // Position, and the grain's Size against the recording's 4 seconds
                        const float at = units("Position");
                        mark(out.line, at);
                        mark(out.line, at + units("Size") / 4000.0f);
                    }
                }
            }
            else if (t == "FM4") // drawn from its settings, not the page's operators (D381)
                out.line = fm4Cycle(units);
            else if (t == "Wavetable") // the frame at its Position (D381); the user's own table's when it plays one (0.9.6)
                out.line = frames != nullptr && ! frames->empty() ? userFrame(*frames, units("Position"))
                                                                 : wavetableFrame(juce::roundToInt(units("Table")), units("Position"));
            else
                still();
        }
        else if (kind == 1)
        {
            if (t == "Crusher") // a C4 cycle as it plays it (0.9.7, WP23)
                out.line = crusherCycle(units("Bits"), units("Rate"), units("Mix"));
            else if (t == "Drive") // its transfer curve, the curve chosen (0.9.7, WP23)
            {
                const auto curve = text("Curve");
                out.line = driveShaperCurve(units("Drive"), curve == "Hard" ? 1 : curve == "Tube" ? 2 : 0, units("Mix"));
            }
            else if (t == "Formant") // its three formants' response (0.9.7, WP23)
                out.line = formantResponse(units("Vowel"), units("Size"), units("Resonance"), units("Mix"));
            else if (t == "Comb") // its response at C4 (0.9.7, WP23)
                out.line = combResponse(units("Tune"), units("Feedback"), units("Damping"), units("Polarity") >= 0.5f, units("Mix"));
            else if (t == "Folder") // its transfer curve (D381)
                out.line = folderCurve(units("Drive"), units("Symmetry"), units("Mix"));
            else
                still();
        }
        else
        {
            if (t == "Drive") // its transfer curve (0.9.7, WP23)
                out.line = driveEffectCurve(units("Amount"), units("Mix"));
            else if (t == "LoFi")
                out.line = moved(page->path, [&](juce::Point<float> q, int) { return juce::Point<float>(q.x, about(q.y, 32.0f, ratio(units("Wow"), 0.2f, 5.0f))); });
            else if (t == "Phaser")
                out.line = moved(page->path, [&](juce::Point<float> q, int) { return juce::Point<float>(q.x, about(q.y, 24.0f, ratio(units("Depth"), 0.6f, 1.7f))); });
            else if (t == "Flanger")
                out.line = moved(page->path, [&](juce::Point<float> q, int) { return juce::Point<float>(q.x, about(q.y, 22.0f, ratio(units("Mix"), 0.5f, 2.0f))); });
            else if (t == "Chorus")
            {
                // Depth: how far the two copies stray from the wave
                auto s = parse(page->path);
                std::vector<Segment> main;
                for (const auto& seg : s)
                    if (seg.sub == 0)
                        main.push_back(seg);
                const float k = ratio(units("Depth"), 0.5f, 2.0f);
                for (std::size_t i = 0; i < s.size() && ! main.empty(); ++i)
                    if (s[i].sub > 0)
                    {
                        const auto& m = main[i % main.size()];
                        for (int j = 0; j < s[i].count; ++j)
                            s[i].p[static_cast<std::size_t>(j)].y = about(s[i].p[static_cast<std::size_t>(j)].y, m.p[static_cast<std::size_t>(j)].y, k);
                    }
                out.line = build(s);
            }
            else if (t == "Compressor") // its static curve (0.9.7, WP23)
                out.line = compressorCurve(units("Amount"), units("Mix"));
            else if (t == "Pump") // Pump::gainAt, the designed curve (0.9.7, WP23)
                out.line = pumpCurve(units("Depth"), units("Release"), juce::roundToInt(units("Division")));
            else if (t == "Grain")
            {
                // Spray: how far the grains stray from their middle line
                const float k = ratio(units("Spray"), 0.2f, 5.0f);
                const std::array<float, 6> base { 56, 36, 60, 28, 48, 34 };
                const float middle = 43.67f;
                out.line = moved(page->path, [&](juce::Point<float> q, int sub)
                {
                    const float from = base[static_cast<std::size_t>(juce::jlimit(0, 5, sub))];
                    return juce::Point<float>(q.x, q.y + (middle + (from - middle) * k - from));
                });
            }
            else if (t == "Room")
            {
                // Size: the tail by the logarithm of the room's seconds (0.1 s at 0, the page's 0.27 at 0.4, 1.2 at 1:
                // 0.9.7, WP23), the early reflections the page's
                namespace sv3 = coolsynth::synth::v3;
                auto s = parse(page->path);
                std::vector<Segment> early;
                for (const auto& seg : s)
                    if (seg.sub < 3)
                        early.push_back(seg);
                out.line = build(early);
                addTail(out.line, { 32.0f, 46.0f }, { 50.0f, 56.0f }, { 70.0f, 62.0f }, { 94.0f, 64.0f },
                        tailScale(sv3::roomTailSeconds(juce::jlimit(0.0f, 1.0f, units("Size"))), sv3::roomTailSeconds(0.4f)));
            }
            else if (t == "Pitch")
            {
                // the copy as many times as fast as the Pitch makes it (two cycles at an octave up, as the page)
                const float cycles = std::pow(2.0f, juce::jlimit(-24.0f, 24.0f, units("Pitch")) / 12.0f);
                auto s = parse(page->path);
                std::vector<Segment> wave;
                for (const auto& seg : s)
                    if (seg.sub == 0)
                        wave.push_back(seg);
                juce::Path p = build(wave);
                for (int i = 0; i <= 184; ++i)
                {
                    const float x = 2.0f + 0.5f * static_cast<float>(i);
                    const float y = 22.0f - 9.0f * std::sin(juce::MathConstants<float>::twoPi * cycles * (x - 2.0f) / 92.0f);
                    if (i == 0)
                        p.startNewSubPath(x, y);
                    else
                        p.lineTo(x, y);
                }
                out.line = p;
            }
            else if (t == "Stutter")
            {
                // Grid: the slice's length (1/16 the page's), played again and again
                static const std::array<float, 9> sixteenths { 4.0f, 8.0f / 3.0f, 2.0f, 4.0f / 3.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f };
                const juce::StringArray grids { "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" };
                const int g = grids.indexOf(text("Grid"));
                const float len = sixteenths[static_cast<std::size_t>(g < 0 ? 4 : g)];
                juce::Path p;
                for (float x = 4.0f; x + 14.0f * len <= 94.0f + 0.01f; x += 22.0f * len)
                {
                    p.startNewSubPath(x, 58.0f);
                    p.lineTo(x + 14.0f * len, 20.0f);
                    p.lineTo(x + 14.0f * len, 58.0f);
                }
                if (p.isEmpty()) // a slice longer than the glass: the first, cut at its edge
                {
                    p.startNewSubPath(4.0f, 58.0f);
                    p.lineTo(94.0f, 58.0f - 38.0f * 90.0f / (14.0f * len));
                }
                out.line = p;
            }
            else if (t == "EQ") // its response from Low, Tilt and High (D381)
                out.line = eqResponse(units("Low"), units("Tilt"), units("High"));
            else
                still();
        }
        return out;
    }
}
