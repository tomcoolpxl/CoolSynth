#include "plugin/panel/Screens.h"

#include <cmath>

namespace coolsynth::panel::screens
{
    namespace
    {
        /** The four shapes, one cycle, phase 0 to 1, -1 to 1; `left`: the value just before `phase` where it jumps. */
        float shapeAt(int shape, float phase, float pulseWidth, bool left)
        {
            switch (shape)
            {
                case 0: return std::sin(phase * juce::MathConstants<float>::twoPi);
                case 1: return phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;
                case 2: return 2.0f * phase - 1.0f;
                default: return (left ? phase <= pulseWidth : phase < pulseWidth) ? 1.0f : -1.0f;
            }
        }

        /** The corner of the drawing's filters: x 34 for the high-pass at 120 Hz, the low-pass's peak at x 67 for 12 kHz;
            in a straight line between and beyond, by the cutoff's place on its knob. */
        float cornerOf(float cutoff)
        {
            return 34.0f + (cutoff - example::svfCutoff) * (67.0f - 34.0f) / (example::ladderCutoff - example::svfCutoff);
        }
    }

    juce::Path wave(float shape, float pulseWidth)
    {
        // the drawing's saw: four teeth 22 wide from x 2, between y 50 and 18 (34 and 16 either way)
        const float s = juce::jlimit(0.0f, 3.0f, shape), width = juce::jlimit(0.05f, 0.95f, pulseWidth);
        const int from = juce::jmin(2, static_cast<int>(std::floor(s)));
        const float t = s - static_cast<float>(from);
        const auto at = [&](float phase, bool left)
        {
            const float a = shapeAt(from, phase, width, left), b = shapeAt(from + 1, phase, width, left);
            return a + (b - a) * t;
        };
        juce::Path p;
        bool started = false;
        for (int cycle = 0; cycle < 4; ++cycle)
        {
            const float x0 = 2.0f + 22.0f * static_cast<float>(cycle);
            const auto point = [&](float phase, bool left)
            {
                const juce::Point<float> q { x0 + 22.0f * phase, 34.0f - 16.0f * at(phase, left) };
                if (! started)
                    p.startNewSubPath(q);
                else
                    p.lineTo(q);
                started = true;
            };
            constexpr int steps = 44;
            const bool pulse = from + (t > 0.0f ? 1 : 0) >= 3;
            for (int i = 0; i < steps; ++i)
            {
                const float phase = static_cast<float>(i) / static_cast<float>(steps), next = static_cast<float>(i + 1) / static_cast<float>(steps);
                point(phase, false);
                if (pulse && width > phase && width < next) // a pulse's edge, straight up or down
                {
                    point(width, true);
                    point(width, false);
                }
            }
            point(1.0f, true); // the cycle's end; the next begins at the same x
        }
        return p;
    }

    juce::Path filter(const juce::String& mode, float cutoff, float resonance)
    {
        const float c = cornerOf(juce::jlimit(0.0f, 1.0f, cutoff));
        juce::Path p;
        // GAP (WP06 question): the drawing has a high-pass and a low-pass; band-pass and notch here as their plain
        // curves, the morphs (LP>HP, LP+BP, BP+HP) by their first part, and the high-pass without a peak, as drawn
        if (mode.startsWith("HP"))
        {
            const float start = c - 32.0f;
            p.startNewSubPath(juce::jmin(2.0f, start), 62.0f);
            if (start > 2.0f)
                p.lineTo(start, 62.0f);
            p.cubicTo(c - 14.0f, 62.0f, c - 12.0f, 30.0f, c, 30.0f);
            p.lineTo(juce::jmax(94.0f, c), 30.0f);
        }
        else if (mode.startsWith("BP"))
        {
            p.startNewSubPath(juce::jmin(2.0f, c - 24.0f), 64.0f);
            p.lineTo(c - 24.0f, 64.0f);
            p.cubicTo(c - 12.0f, 64.0f, c - 8.0f, 30.0f, c, 30.0f);
            p.cubicTo(c + 8.0f, 30.0f, c + 12.0f, 64.0f, c + 24.0f, 64.0f);
            p.lineTo(juce::jmax(94.0f, c + 24.0f), 64.0f);
        }
        else if (mode == "Notch")
        {
            p.startNewSubPath(juce::jmin(2.0f, c - 16.0f), 30.0f);
            p.lineTo(c - 16.0f, 30.0f);
            p.cubicTo(c - 6.0f, 30.0f, c - 4.0f, 64.0f, c, 64.0f);
            p.cubicTo(c + 4.0f, 64.0f, c + 6.0f, 30.0f, c + 16.0f, 30.0f);
            p.lineTo(juce::jmax(94.0f, c + 16.0f), 30.0f);
        }
        else
        {
            // the drawing's low-pass: flat at y 30, its peak 10 high at a resonance of 0.05, then down to y 64;
            // the peak grows with the resonance, 26 high (near the glass's top) at 1
            const float peak = 30.0f - (10.0f + (juce::jlimit(0.0f, 1.0f, resonance) - example::ladderResonance) * 16.0f / 0.95f);
            p.startNewSubPath(juce::jmin(2.0f, c - 13.0f), 30.0f);
            p.lineTo(c - 13.0f, 30.0f);
            p.cubicTo(c - 5.0f, 30.0f, c - 5.0f, peak, c, peak);
            p.cubicTo(c + 7.0f, peak, c + 9.0f, 58.0f, c + 27.0f, 64.0f);
            if (c + 27.0f < 94.0f)
                p.lineTo(94.0f, 64.0f);
        }
        return p;
    }

    juce::Path taps(float feedback, float timeMs)
    {
        // GAP (WP06 question): a synced delay's time (its Division) is not drawn; the time in ms is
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

    juce::Path decay(float size)
    {
        const float s = juce::jmax(0.02f, size) / example::reverbSize;
        juce::Path p;
        p.startNewSubPath(2.0f, 12.0f);
        p.cubicTo(2.0f + 28.0f * s, 40.0f, 2.0f + 58.0f * s, 58.0f, 2.0f + 92.0f * s, 63.0f);
        if (2.0f + 92.0f * s < 94.0f)
            p.lineTo(94.0f, 63.0f);
        return p;
    }

    juce::Path envelope(float attack, float decayTime, float sustain, float release)
    {
        float a = 40.0f * juce::jlimit(0.0f, 1.0f, attack), d = 40.0f * juce::jlimit(0.0f, 1.0f, decayTime), r = 40.0f * juce::jlimit(0.0f, 1.0f, release);
        constexpr float hold = 30.0f, room = 92.0f - 4.0f - hold;
        if (const float total = a + d + r; total > room)
        {
            a *= room / total;
            d *= room / total;
            r *= room / total;
        }
        const float level = 64.0f - 56.0f * juce::jlimit(0.0f, 1.0f, sustain);
        juce::Path p;
        p.startNewSubPath(4.0f, 64.0f);
        p.lineTo(4.0f + a, 8.0f);
        p.lineTo(4.0f + a + d, level);
        p.lineTo(4.0f + a + d + hold, level);
        p.lineTo(4.0f + a + d + hold + r, 64.0f);
        return p;
    }

    juce::Path dashes(int voices)
    {
        // GAP (WP06 question): past 12 voices (three rows) the screen has no room; the first 12 are drawn
        juce::Path p;
        for (int i = 0; i < juce::jlimit(0, mostDashes, voices); ++i)
        {
            const float x = 14.0f + 22.0f * static_cast<float>(i % 4), y = 18.0f + 18.0f * static_cast<float>(i / 4);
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
}
