#include "plugin/panel/PictureEdit.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "plugin/panel/Menu.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"

namespace coolsynth::panel::pictureEdit
{
    namespace
    {
        juce::String plus(float v, int places)
        {
            return (v > 0.0f ? "+" : v < 0.0f ? juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) : juce::String()) + juce::String(std::abs(v), places);
        }

        float levelY(float level, juce::Rectangle<float> box) { return box.getBottom() - level * box.getHeight(); }
    }

    float minGap(const std::vector<Handle>& handles)
    {
        float least = std::numeric_limits<float>::max();
        for (std::size_t a = 0; a < handles.size(); ++a)
            for (std::size_t b = a + 1; b < handles.size(); ++b)
                least = std::min(least, handles[a].at.getDistanceFrom(handles[b].at));
        return least;
    }

    int nearest(const std::vector<Handle>& handles, juce::Point<float> at, float within)
    {
        int best = -1;
        float bestDistance = within;
        for (std::size_t i = 0; i < handles.size(); ++i)
        {
            const float d = handles[i].at.getDistanceFrom(at);
            const bool better = d < bestDistance - 1.0e-4f
                                || (best >= 0 && std::abs(d - bestDistance) <= 1.0e-4f && handles[i].kind == Handle::Kind::point
                                    && handles[static_cast<std::size_t>(best)].kind == Handle::Kind::bend);
            if (d <= within && (best < 0 || better))
            {
                best = static_cast<int>(i);
                bestDistance = d;
            }
        }
        return best;
    }

    float shareAtMiddle(float bend) { return static_cast<float>(sv3::drawnShare(0.5, bend)); }
    float bendThrough(float share) { return sv3::drawnBendThrough(static_cast<double>(share)); }

    // ---- The envelope ---------------------------------------------------------------------------------------------------

    EnvelopeFrame fitEnvelope(const screens::Envelope& e, juce::Rectangle<float> box)
    {
        EnvelopeFrame f;
        f.box = box;
        const double stages = std::max(0.0f, e.delay) + std::max(0.0f, e.attack) + std::max(0.0f, e.hold) + std::max(0.0f, e.decay) + std::max(0.0f, e.release);
        f.pixelsPerSecond = 0.8 * static_cast<double>(box.getWidth()) / std::max(0.05, stages);
        f.sustainWidth = 0.2f * box.getWidth();
        return f;
    }

    EnvelopeLayout layOutEnvelope(const screens::Envelope& e, const EnvelopeFrame& f)
    {
        EnvelopeLayout l;
        const auto& b = f.box;
        const auto px = [&f](float seconds) { return static_cast<float>(static_cast<double>(std::max(0.0f, seconds)) * f.pixelsPerSecond); };
        const float sus = juce::jlimit(0.0f, 1.0f, e.sustain);
        l.delayEnd = b.getX() + px(e.delay);
        l.attackEnd = l.delayEnd + px(e.attack);
        l.holdEnd = l.attackEnd + px(e.hold);
        l.decayEnd = l.holdEnd + px(e.decay);
        l.noteOff = l.decayEnd + f.sustainWidth;
        l.releaseEnd = l.noteOff + px(e.release);
        l.sustainY = levelY(sus, b);
        l.points = { juce::Point<float> { l.attackEnd, b.getY() }, juce::Point<float> { l.decayEnd, l.sustainY }, juce::Point<float> { l.releaseEnd, b.getBottom() } };
        l.bends = { juce::Point<float> { (l.delayEnd + l.attackEnd) * 0.5f, levelY(shareAtMiddle(e.attackCurve), b) },
                    juce::Point<float> { (l.holdEnd + l.decayEnd) * 0.5f, levelY(1.0f + (sus - 1.0f) * shareAtMiddle(e.decayCurve), b) },
                    juce::Point<float> { (l.noteOff + l.releaseEnd) * 0.5f, levelY(sus * (1.0f - shareAtMiddle(e.releaseCurve)), b) } };
        auto& p = l.line;
        p.startNewSubPath(b.getX(), b.getBottom());
        p.lineTo(l.delayEnd, b.getBottom());
        const auto stage = [&](float x0, float x1, float from, float to, float curve)
        {
            for (int i = 1; i <= 48; ++i)
            {
                const float t = static_cast<float>(i) / 48.0f;
                p.lineTo(x0 + (x1 - x0) * t, levelY(from + (to - from) * static_cast<float>(sv3::drawnShare(t, curve)), b));
            }
        };
        stage(l.delayEnd, l.attackEnd, 0.0f, 1.0f, e.attackCurve);
        p.lineTo(l.holdEnd, b.getY());
        stage(l.holdEnd, l.decayEnd, 1.0f, sus, e.decayCurve);
        p.lineTo(l.noteOff, l.sustainY);
        stage(l.noteOff, l.releaseEnd, sus, 0.0f, e.releaseCurve);
        return l;
    }

    std::vector<Handle> envelopeHandles(const EnvelopeLayout& l)
    {
        std::vector<Handle> out;
        for (int i = 0; i < 3; ++i)
            out.push_back({ Handle::Kind::point, i, l.points[static_cast<std::size_t>(i)] });
        const std::array<float, 3> widths { l.attackEnd - l.delayEnd, l.decayEnd - l.holdEnd, l.releaseEnd - l.noteOff };
        for (int i = 0; i < 3; ++i)
            if (widths[static_cast<std::size_t>(i)] >= 16.0f)
                out.push_back({ Handle::Kind::bend, i, l.bends[static_cast<std::size_t>(i)] });
        return out;
    }

    float attackAt(float x, const screens::Envelope& e, const EnvelopeFrame& f)
    {
        const auto l = layOutEnvelope(e, f);
        return std::max(0.0f, static_cast<float>(static_cast<double>(x - l.delayEnd) / f.pixelsPerSecond));
    }

    float decayAt(float x, const screens::Envelope& e, const EnvelopeFrame& f)
    {
        const auto l = layOutEnvelope(e, f);
        return std::max(0.0f, static_cast<float>(static_cast<double>(x - l.holdEnd) / f.pixelsPerSecond));
    }

    float sustainAt(float y, const EnvelopeFrame& f)
    {
        return juce::jlimit(0.0f, 1.0f, (f.box.getBottom() - y) / std::max(1.0f, f.box.getHeight()));
    }

    float releaseAt(float x, const screens::Envelope& e, const EnvelopeFrame& f)
    {
        const auto l = layOutEnvelope(e, f);
        return std::max(0.0f, static_cast<float>(static_cast<double>(x - l.noteOff) / f.pixelsPerSecond));
    }

    float curveAt(int stage, float y, const screens::Envelope& e, const EnvelopeFrame& f)
    {
        const float level = sustainAt(y, f), sus = juce::jlimit(0.0f, 1.0f, e.sustain);
        switch (stage)
        {
            case 0: return bendThrough(level);
            case 1: return sus > 0.999f ? e.decayCurve : bendThrough((1.0f - level) / (1.0f - sus));
            default: return sus < 0.001f ? e.releaseCurve : bendThrough(1.0f - level / sus);
        }
    }

    double rulerStep(double seconds)
    {
        const double target = std::max(1.0e-4, seconds / 8.0);
        const double power = std::pow(10.0, std::floor(std::log10(target)));
        for (const double m : { 1.0, 2.0, 5.0 })
            if (m * power >= target)
                return m * power;
        return 10.0 * power;
    }

    // ---- The filter -----------------------------------------------------------------------------------------------------

    namespace
    {
        constexpr float boxPerPlace = (67.0f - 34.0f) / (screens::example::ladderCutoff - screens::example::svfCutoff); // box x a knob's whole travel
        constexpr float perDb = 0.45f;
        float boxXOfPlace(float place) { return 34.0f + (place - screens::example::svfCutoff) * boxPerPlace; }
    }

    juce::AffineTransform filterBoxOnRulers(juce::Rectangle<float> box)
    {
        // across: place = svf + (xb - 34) / boxPerPlace, x = left + width place; down: dB = (30 - yb) / 0.45, y = top + (18 - dB) / 60 height
        const float sx = box.getWidth() / boxPerPlace;
        const float tx = box.getX() + box.getWidth() * (screens::example::svfCutoff - 34.0f / boxPerPlace);
        const float sy = box.getHeight() / (60.0f * perDb);
        const float ty = box.getY() + box.getHeight() / 60.0f * (18.0f - 30.0f / perDb);
        return { sx, 0.0f, tx, 0.0f, sy, ty };
    }

    juce::AffineTransform filterBoxOnCard(juce::Rectangle<float> picture)
    {
        return juce::AffineTransform::scale(picture.getWidth() / screens::boxWidth, picture.getHeight() / screens::boxHeight).translated(picture.getX(), picture.getY());
    }

    float cutoffX(float place, const juce::AffineTransform& boxTo)
    {
        float x = boxXOfPlace(place), y = 0.0f;
        boxTo.transformPoint(x, y);
        return x;
    }

    float cutoffPlaceAt(float x, const juce::AffineTransform& boxTo)
    {
        float bx = x, by = 0.0f;
        boxTo.inverted().transformPoint(bx, by);
        return juce::jlimit(0.0f, 1.0f, screens::example::svfCutoff + (bx - 34.0f) / boxPerPlace);
    }

    std::optional<float> lineYAt(const juce::Path& line, float x)
    {
        juce::PathFlatteningIterator it(line, {}, 0.05f);
        while (it.next())
        {
            const float x1 = it.x1, x2 = it.x2;
            if ((x1 <= x && x <= x2) || (x2 <= x && x <= x1))
            {
                if (std::abs(x2 - x1) < 1.0e-5f)
                    return std::min(it.y1, it.y2);
                return it.y1 + (it.y2 - it.y1) * (x - x1) / (x2 - x1);
            }
        }
        return std::nullopt;
    }

    float resonanceFor(float startResonance, float up, float height)
    {
        return juce::jlimit(0.0f, 1.0f, startResonance + up / std::max(1.0f, height));
    }

    float hzX(double hz, juce::Rectangle<float> box)
    {
        return box.getX() + box.getWidth() * static_cast<float>(std::log(std::max(1.0, hz) / 20.0) / std::log(1000.0));
    }

    // ---- The drawn LFO --------------------------------------------------------------------------------------------------

    Drawn drawnOf(const sv3::LfoDrawnShape& s)
    {
        auto d = s;
        sv3::prepareDrawn(d);
        Drawn out;
        for (int i = 0; i < d.points; ++i)
        {
            out.x.push_back(d.x[static_cast<std::size_t>(i)]);
            out.level.push_back(d.level[static_cast<std::size_t>(i)]);
            if (i + 1 < d.points)
            {
                out.bend.push_back(d.bend[static_cast<std::size_t>(i)]);
                out.step.push_back(d.step[static_cast<std::size_t>(i)]);
            }
        }
        return out;
    }

    sv3::LfoDrawnShape shapeOf(const Drawn& d, float smooth)
    {
        sv3::LfoDrawnShape s;
        s.points = juce::jlimit(2, sv3::LfoDrawnShape::mostPoints, d.points());
        for (std::size_t i = 0; i < s.x.size(); ++i)
        {
            s.x[i] = i < d.x.size() ? d.x[i] : 1.0f;
            s.level[i] = i < d.level.size() ? d.level[i] : 0.5f;
        }
        for (std::size_t i = 0; i < s.bend.size(); ++i)
        {
            s.bend[i] = i < d.bend.size() ? d.bend[i] : 0.0f;
            s.step[i] = i < d.step.size() && d.step[i];
        }
        s.smooth = smooth;
        sv3::prepareDrawn(s);
        return s;
    }

    juce::Point<float> lfoPointAt(float x, float level, juce::Rectangle<float> box)
    {
        return { box.getX() + x * box.getWidth(), levelY(level, box) };
    }

    juce::Point<float> lfoValueAt(juce::Point<float> at, juce::Rectangle<float> box)
    {
        return { juce::jlimit(0.0f, 1.0f, (at.x - box.getX()) / std::max(1.0f, box.getWidth())),
                 juce::jlimit(0.0f, 1.0f, (box.getBottom() - at.y) / std::max(1.0f, box.getHeight())) };
    }

    std::vector<Handle> lfoHandles(const Drawn& d, juce::Rectangle<float> box)
    {
        std::vector<Handle> out;
        for (int i = 0; i < d.points(); ++i)
            out.push_back({ Handle::Kind::point, i, lfoPointAt(d.x[static_cast<std::size_t>(i)], d.level[static_cast<std::size_t>(i)], box) });
        for (int i = 0; i + 1 < d.points(); ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const float l0 = d.level[at], l1 = d.level[at + 1], wide = (d.x[at + 1] - d.x[at]) * box.getWidth();
            if (d.step[at] || std::abs(l1 - l0) < 0.02f || wide < 4.0f)
                continue;
            const float mid = l0 + (l1 - l0) * shareAtMiddle(d.bend[at]);
            out.push_back({ Handle::Kind::bend, i, lfoPointAt((d.x[at] + d.x[at + 1]) * 0.5f, mid, box) });
        }
        return out;
    }

    juce::Path lfoLine(const sv3::LfoDrawnShape& s, juce::Rectangle<float> box, bool smoothed)
    {
        juce::Path p;
        if (smoothed && s.smooth > 0.0f && s.prepared)
        {
            for (int i = 0; i <= 256; ++i)
            {
                const double phase = static_cast<double>(i) / 256.0;
                const float level = 0.5f * (sv3::drawnValueAt(s, phase) + 1.0f);
                const auto at = lfoPointAt(static_cast<float>(phase), level, box);
                if (i == 0)
                    p.startNewSubPath(at);
                else
                    p.lineTo(at);
            }
            return p;
        }
        const int n = juce::jlimit(2, sv3::LfoDrawnShape::mostPoints, s.points);
        p.startNewSubPath(lfoPointAt(s.x[0], s.level[0], box));
        for (int i = 0; i + 1 < n; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const float x0 = s.x[at], x1 = s.x[at + 1], l0 = s.level[at], l1 = s.level[at + 1];
            if (s.step[at])
            {
                p.lineTo(lfoPointAt(x1, l0, box));
                p.lineTo(lfoPointAt(x1, l1, box));
                continue;
            }
            const int pieces = std::abs(s.bend[at]) < 1.0e-3f ? 1 : 32;
            for (int k = 1; k <= pieces; ++k)
            {
                const float t = static_cast<float>(k) / static_cast<float>(pieces);
                p.lineTo(lfoPointAt(x0 + (x1 - x0) * t, l0 + (l1 - l0) * static_cast<float>(sv3::drawnShare(t, s.bend[at])), box));
            }
        }
        return p;
    }

    int lineAt(const Drawn& d, float x)
    {
        int i = 0;
        while (i + 2 < d.points() && d.x[static_cast<std::size_t>(i + 1)] <= x)
            ++i;
        return i;
    }

    int addPoint(Drawn& d, float x, float level)
    {
        if (d.points() >= sv3::LfoDrawnShape::mostPoints || x <= 0.0f || x >= 1.0f)
            return -1;
        const int line = lineAt(d, x);
        const auto at = static_cast<std::size_t>(line);
        const auto where = static_cast<std::ptrdiff_t>(line + 1);
        d.x.insert(d.x.begin() + where, juce::jlimit(d.x[at], d.x[at + 1], x));
        d.level.insert(d.level.begin() + where, juce::jlimit(0.0f, 1.0f, level));
        d.bend.insert(d.bend.begin() + where, d.bend[at]);
        d.step.insert(d.step.begin() + where, d.step[at]);
        return line + 1;
    }

    bool removePoint(Drawn& d, int index)
    {
        if (index <= 0 || index >= d.points() - 1 || d.points() <= 2)
            return false;
        const auto where = static_cast<std::ptrdiff_t>(index);
        d.x.erase(d.x.begin() + where);
        d.level.erase(d.level.begin() + where);
        d.bend.erase(d.bend.begin() + where); // the line before it reaches on to the next point, as it was
        d.step.erase(d.step.begin() + where);
        return true;
    }

    void movePoint(Drawn& d, int index, float x, float level)
    {
        if (index < 0 || index >= d.points())
            return;
        const auto at = static_cast<std::size_t>(index);
        d.level[at] = juce::jlimit(0.0f, 1.0f, level);
        if (index == 0)
            d.x[at] = 0.0f;
        else if (index == d.points() - 1)
            d.x[at] = 1.0f;
        else
            d.x[at] = juce::jlimit(d.x[at - 1], d.x[at + 1], x);
    }

    void bendLine(Drawn& d, int line, float level)
    {
        if (line < 0 || line + 1 >= d.points())
            return;
        const auto at = static_cast<std::size_t>(line);
        const float l0 = d.level[at], l1 = d.level[at + 1];
        if (std::abs(l1 - l0) < 1.0e-3f)
            return;
        d.bend[at] = bendThrough(juce::jlimit(0.02f, 0.98f, (level - l0) / (l1 - l0)));
        d.step[at] = false;
    }

    bool stepCell(Drawn& d, int grid, int cell, float level)
    {
        grid = juce::jlimit(1, mostGrid, grid);
        if (cell < 0 || cell >= grid)
            return false;
        const float a = static_cast<float>(cell) / static_cast<float>(grid), b = static_cast<float>(cell + 1) / static_cast<float>(grid);
        constexpr float same = 1.0e-4f;
        const auto old = shapeOf(d, 0.0f);
        Drawn out;
        // the points before the cell, and its start
        int i = 0;
        for (; i < d.points() && d.x[static_cast<std::size_t>(i)] < a - same; ++i)
        {
            out.x.push_back(d.x[static_cast<std::size_t>(i)]);
            out.level.push_back(d.level[static_cast<std::size_t>(i)]);
            if (i + 1 < d.points())
            {
                out.bend.push_back(d.bend[static_cast<std::size_t>(i)]);
                out.step.push_back(d.step[static_cast<std::size_t>(i)]);
            }
        }
        // a point already at the cell's start takes the level (the last of several there); else one is added
        int startAt = -1;
        for (int k = i; k < d.points() && d.x[static_cast<std::size_t>(k)] <= a + same; ++k)
            startAt = k;
        if (startAt >= 0)
            for (int k = i; k < startAt; ++k) // the upright ones before it stay
            {
                out.x.push_back(d.x[static_cast<std::size_t>(k)]);
                out.level.push_back(d.level[static_cast<std::size_t>(k)]);
                out.bend.push_back(d.bend[static_cast<std::size_t>(k)]);
                out.step.push_back(d.step[static_cast<std::size_t>(k)]);
            }
        // the line into the cell keeps its way there: unless it is a step (which holds, then jumps), an upright pair at
        // the cell's start, the old level, then the step's
        if (a > same && ! out.x.empty() && ! out.step.back())
        {
            const float arriving = startAt >= 0 ? d.level[static_cast<std::size_t>(startAt)] : sv3::drawnLevelAt(old, static_cast<double>(a));
            if (std::abs(arriving - juce::jlimit(0.0f, 1.0f, level)) > same)
            {
                out.x.push_back(a);
                out.level.push_back(arriving);
                out.bend.push_back(0.0f);
                out.step.push_back(false);
            }
        }
        out.x.push_back(a);
        out.level.push_back(juce::jlimit(0.0f, 1.0f, level));
        out.bend.push_back(0.0f);
        out.step.push_back(true);
        // the cell's end: a point there stays with everything after it; else one at the old shape's level, its line the
        // old line's
        int endAt = -1;
        for (int k = 0; k < d.points(); ++k)
            if (std::abs(d.x[static_cast<std::size_t>(k)] - b) <= same)
            {
                endAt = k;
                break;
            }
        int rest = endAt;
        if (endAt < 0)
        {
            const int line = lineAt(d, b);
            out.x.push_back(b);
            out.level.push_back(sv3::drawnLevelAt(old, static_cast<double>(b)));
            out.bend.push_back(d.bend[static_cast<std::size_t>(line)]);
            out.step.push_back(d.step[static_cast<std::size_t>(line)]);
            rest = line + 1;
        }
        for (int k = rest; k < d.points(); ++k)
        {
            out.x.push_back(d.x[static_cast<std::size_t>(k)]);
            out.level.push_back(d.level[static_cast<std::size_t>(k)]);
            if (k + 1 < d.points())
            {
                out.bend.push_back(d.bend[static_cast<std::size_t>(k)]);
                out.step.push_back(d.step[static_cast<std::size_t>(k)]);
            }
        }
        // the last point's line, which leads nowhere, goes
        while (out.bend.size() + 1 > out.x.size())
        {
            out.bend.pop_back();
            out.step.pop_back();
        }
        if (out.points() > sv3::LfoDrawnShape::mostPoints || out.points() < 2)
            return false;
        out.x.front() = 0.0f;
        out.x.back() = 1.0f;
        d = std::move(out);
        return true;
    }

    float snapToGrid(float x, int grid, float snap)
    {
        const float g = static_cast<float>(juce::jlimit(1, mostGrid, grid));
        const float line = std::round(x * g) / g;
        return std::abs(x - line) <= snap ? line : x;
    }

    const juce::StringArray& startingShapes()
    {
        static const juce::StringArray names { "Sine", "Triangle", "Saw", "Square", "Random steps" };
        return names;
    }

    Drawn startingShape(const juce::String& name, std::uint32_t seed)
    {
        Drawn d;
        const auto line = [&](float bend, bool step)
        {
            d.bend.push_back(bend);
            d.step.push_back(step);
        };
        const auto point = [&](float x, float level)
        {
            d.x.push_back(x);
            d.level.push_back(level);
        };
        if (name == "Sine")
        {
            // four quarters, each bent so its middle lies where the sine's is (0.5 + 0.5 sin 45 degrees)
            const float fast = bendThrough(0.70710678f), slow = bendThrough(1.0f - 0.70710678f);
            point(0.0f, 0.5f); point(0.25f, 1.0f); point(0.5f, 0.5f); point(0.75f, 0.0f); point(1.0f, 0.5f);
            line(fast, false); line(slow, false); line(fast, false); line(slow, false);
        }
        else if (name == "Saw")
        {
            point(0.0f, 0.0f); point(1.0f, 1.0f);
            line(0.0f, false);
        }
        else if (name == "Square")
        {
            point(0.0f, 1.0f); point(0.5f, 0.0f); point(1.0f, 0.0f);
            line(0.0f, true); line(0.0f, true);
        }
        else if (name == "Random steps")
        {
            std::uint32_t r = seed * 2654435761u + 0x9E3779B9u;
            if (r == 0)
                r = 1;
            std::array<float, 16> levels {};
            for (auto& v : levels)
            {
                r ^= r << 13;
                r ^= r >> 17;
                r ^= r << 5;
                v = static_cast<float>(r >> 8) / 16777216.0f;
            }
            for (int i = 0; i < 16; ++i)
            {
                point(static_cast<float>(i) / 16.0f, levels[static_cast<std::size_t>(i)]);
                line(0.0f, true);
            }
            point(1.0f, levels[0]);
        }
        else // Triangle: the engine's own, from the middle up
        {
            point(0.0f, 0.5f); point(0.25f, 1.0f); point(0.75f, 0.0f); point(1.0f, 0.5f);
            line(0.0f, false); line(0.0f, false); line(0.0f, false);
        }
        return d;
    }

    // ---- The knobs' rings ---------------------------------------------------------------------------------------------

    FollowRings::FollowRings()
    {
        setInterceptsMouseClicks(false, false);
        setVisible(false);
    }

    void FollowRings::show(std::vector<juce::Rectangle<float>> now, juce::Colour hue)
    {
        if (now == dials && hue == colour)
            return;
        dials = std::move(now);
        colour = hue;
        setVisible(! dials.empty());
        if (auto* parent = getParentComponent())
            setBounds(parent->getLocalBounds());
        toFront(false);
        repaint();
    }

    void FollowRings::paint(juce::Graphics& g)
    {
        g.setColour(colour);
        for (const auto& d : dials)
        {
            g.drawEllipse(d.expanded(2.0f), 2.0f); // 2 px, 1 off the dial
            coolsynth::kit::noteDrawn("following", d.expanded(3.0f));
        }
    }

    // ---- The common editor ----------------------------------------------------------------------------------------------

    std::unique_ptr<juce::AccessibilityHandler> Editor::createAccessibilityHandler()
    {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group, juce::AccessibilityActions());
    }

    Editor::Editor(Context c, bool isBig) : context(std::move(c)), big(isBig)
    {
        setMouseClickGrabsKeyboardFocus(false);
        setWantsKeyboardFocus(false);
        setRepaintsOnMouseActivity(false);
    }

    Editor::~Editor()
    {
        stopTimer();
        endTouches();
    }

    void Editor::setPicture(juce::Rectangle<int> pictureInParent)
    {
        // a card's editor reaches the read-out's room over its picture
        const int over = big ? 0 : static_cast<int>(readoutRoom);
        setBounds(pictureInParent.withTop(pictureInParent.getY() - over));
        area = pictureInParent.toFloat().withPosition(0.0f, static_cast<float>(over));
        readValues();
        repaint();
    }

    bool Editor::editable() const { return true; }

    bool Editor::handlesShown() const { return editable() && (big || pointerOn || held >= 0); }

    bool Editor::hitTest(int x, int y) { return area.contains(static_cast<float>(x), static_cast<float>(y)); }

    void Editor::changed()
    {
        repaint();
    }

    void Editor::setHover(bool on, juce::Point<float> at)
    {
        pointerOn = on;
        pointer = at;
        const auto hs = handles();
        hover = on && editable() ? nearest(hs, at, big ? 10.0f : 6.0f) : -1;
        repaint();
    }

    void Editor::mouseEnter(const juce::MouseEvent& e) { setHover(true, e.position); }
    void Editor::mouseMove(const juce::MouseEvent& e) { setHover(true, e.position); }
    void Editor::mouseExit(const juce::MouseEvent&)
    {
        if (held < 0)
            setHover(false);
    }

    juce::Point<float> Editor::slowed(juce::Point<float> at, bool fine)
    {
        if (fine != fineNow) // Ctrl pressed or let go mid-drag: the slowing starts again from here
        {
            handleAt = slowed(at, fineNow);
            pressAt = at;
            fineNow = fine;
        }
        return handleAt + (at - pressAt) * (fine ? fineFactor : 1.0f);
    }

    void Editor::mouseDown(const juce::MouseEvent& e)
    {
        moved = false;
        offDrag = false;
        const auto hs = handles();
        const int hit = editable() ? nearest(hs, e.position, big ? 10.0f : 6.0f) : -1;
        if (e.mods.isPopupMenu())
        {
            if (hit >= 0)
                menuOn(hit);
            else if (auto* parent = getParentComponent())
                parent->mouseDown(e.getEventRelativeTo(parent));
            return;
        }
        if (hit >= 0)
        {
            stopTimer();
            held = hit;
            heldHandle = hs[static_cast<std::size_t>(hit)];
            pressAt = e.position;
            handleAt = heldHandle.at;
            fineNow = e.mods.isCtrlDown();
            readoutWords = readoutOf(heldHandle);
            dragStarted(heldHandle);
            if (context.follow)
                context.follow(settingsOf(heldHandle));
            repaint();
            return;
        }
        if (editable() && pressOff(e.position, e.mods))
        {
            offDrag = true;
            return;
        }
        if (! context.open) // a card's own click (a filter card's picture folds it)
            if (auto* parent = getParentComponent())
                parent->mouseDown(e.getEventRelativeTo(parent));
    }

    void Editor::mouseDrag(const juce::MouseEvent& e)
    {
        pointer = e.position;
        if (e.getDistanceFromDragStart() > 2)
            moved = true;
        if (held >= 0)
        {
            dragTo(heldHandle, slowed(e.position, e.mods.isCtrlDown()));
            readoutWords = readoutOf(heldHandle);
            if (context.follow)
                context.follow(settingsOf(heldHandle));
            repaint();
            return;
        }
        if (offDrag)
            dragOff(e.position);
    }

    void Editor::mouseUp(const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu())
        {
            if (held < 0 && hover < 0)
                if (auto* parent = getParentComponent())
                    parent->mouseUp(e.getEventRelativeTo(parent));
            return;
        }
        if (held >= 0 || offDrag)
        {
            endTouches();
            held = -1;
            offDrag = false;
            readoutWords.clear();
            dragEnded();
            if (context.follow)
                context.follow({});
            setHover(getLocalBounds().contains(e.getPosition()) && area.contains(e.position), e.position);
            return;
        }
        if (context.open)
        {
            if (moved || ! area.contains(e.position))
                return;
            if (! editable())
                context.open(); // the picture only: a click opens the big screen
            else
                startTimer(juce::MouseEvent::getDoubleClickTimeout() + 20); // unless the click was a double-click's first
            return;
        }
        if (auto* parent = getParentComponent())
            parent->mouseUp(e.getEventRelativeTo(parent));
    }

    void Editor::timerCallback()
    {
        stopTimer();
        if (context.open)
            context.open();
    }

    void Editor::mouseDoubleClick(const juce::MouseEvent& e)
    {
        stopTimer();
        if (! editable())
            return;
        doubleClickAt(e.position);
    }

    void Editor::doubleClickAt(juce::Point<float> at)
    {
        const auto hs = handles();
        doubleClicked(at, nearest(hs, at, big ? 10.0f : 6.0f));
        endTouches();
        held = -1;
        repaint();
    }

    void Editor::dragHandle(int handle, juce::Point<float> to, bool fine)
    {
        const auto hs = handles();
        if (handle < 0 || handle >= static_cast<int>(hs.size()))
            return;
        held = handle;
        heldHandle = hs[static_cast<std::size_t>(handle)];
        pressAt = heldHandle.at;
        handleAt = heldHandle.at;
        fineNow = fine;
        dragStarted(heldHandle);
        // as the mouse's drag: the pointer from the handle to `to`, Ctrl slowing it
        dragTo(heldHandle, handleAt + (to - pressAt) * (fine ? fineFactor : 1.0f));
        endTouches();
        held = -1;
        readoutWords.clear();
        dragEnded();
        repaint();
    }

    void Editor::touch(const juce::String& id, float value)
    {
        auto* p = context.parameter ? context.parameter(id) : nullptr;
        if (p == nullptr)
            return;
        const float normalised = p->convertTo0to1(value);
        if (std::abs(p->getValue() - normalised) < 1.0e-7f && touched.count(p) == 0)
            return;
        if (touched.insert(p).second)
            p->beginChangeGesture();
        if (p->getValue() != normalised)
            p->setValueNotifyingHost(normalised);
    }

    void Editor::endTouches()
    {
        for (auto* p : touched)
            p->endChangeGesture();
        touched.clear();
    }

    float Editor::valueOf(const juce::String& id) const
    {
        auto* p = context.parameter ? context.parameter(id) : nullptr;
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f;
    }

    juce::String Editor::textOf(const juce::String& id) const
    {
        auto* p = context.parameter ? context.parameter(id) : nullptr;
        return p != nullptr ? p->getCurrentValueAsText() : juce::String();
    }

    void Editor::paint(juce::Graphics& g)
    {
        paintPicture(g);
        paintReadout(g);
    }

    void Editor::paintHandles(juce::Graphics& g, juce::Colour hue, juce::Colour ink) const
    {
        if (! handlesShown())
            return;
        const auto hs = handles();
        const float k = big ? 1.9f : 1.0f; // the drawing's big screens: points 5, bends 4, the one in hand 7
        for (std::size_t i = 0; i < hs.size(); ++i)
        {
            const auto& h = hs[i];
            const bool hot = static_cast<int>(i) == hotHandle();
            if (h.kind == Handle::Kind::point)
            {
                const float r = (hot ? 3.2f : 2.3f) * k;
                const auto dot = juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(h.at);
                g.setColour(hot ? ink : hue);
                g.fillEllipse(dot);
                g.setColour(hot ? hue : ink);
                g.drawEllipse(dot, big ? 1.4f : (hot ? 1.2f : 0.8f));
            }
            else
            {
                const float r = (hot ? 2.8f : 1.8f) * k;
                const auto dot = juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(h.at);
                g.setColour(hot ? hue : juce::Colour(0xff0b1014));
                g.fillEllipse(dot);
                g.setColour(hue);
                g.drawEllipse(dot, big ? 1.4f : (hot ? 1.2f : 0.9f));
            }
        }
    }

    void Editor::paintReadout(juce::Graphics& g) const
    {
        if (readoutWords.isEmpty() || held < 0)
            return;
        // the drawing's read-out: a light plate, dark mono 10 semibold, over the handle in hand (a card's over its picture)
        const auto font = coolsynth::kit::fontOf(coolsynth::kit::Face::monoBold, 13.0f);
        const float w = std::ceil(juce::GlyphArrangement::getStringWidth(font, readoutWords)) + 12.0f, h = 17.0f;
        const auto hs = handles();
        const auto at = held < static_cast<int>(hs.size()) ? hs[static_cast<std::size_t>(held)].at : pointer;
        juce::Rectangle<float> plate;
        if (big)
            plate = { at.x - w * 0.5f, at.y - h - 12.0f, w, h };
        else
            plate = { area.getX(), 0.0f, w, h };
        plate.setX(juce::jlimit(0.0f, std::max(0.0f, static_cast<float>(getWidth()) - w), plate.getX()));
        plate.setY(juce::jlimit(0.0f, std::max(0.0f, static_cast<float>(getHeight()) - h), plate.getY()));
        g.setColour(juce::Colours::black.withAlpha(0.35f));
        g.fillRoundedRectangle(plate.translated(0.0f, 1.0f), 4.0f);
        g.setColour(juce::Colour(0xfff4f8fa));
        g.fillRoundedRectangle(plate, 4.0f);
        g.setColour(juce::Colour(0xff10171c).withAlpha(0.35f));
        g.drawRoundedRectangle(plate.reduced(0.5f), 4.0f, 1.0f);
        g.setColour(juce::Colour(0xff10171c));
        g.setFont(font);
        g.drawText(readoutWords, plate, juce::Justification::centred, false);
        coolsynth::kit::noteDrawn("readout", plate, readoutWords);
    }

    // ---- The envelope's big screen --------------------------------------------------------------------------------------

    namespace
    {
        juce::String partPrefix(int layer) { return layer == 1 ? "pB" : "pA"; }
    }

    EnvelopeEditor::EnvelopeEditor(Context c, int l, int e) : Editor(std::move(c), true), layer(l), index(e)
    {
        setTitle((index == 2 ? juce::String("Filter Env") : juce::String("Amp Env")) + " picture"); // 0.34.0 (D664)
        setHelpText(context.where + " \xc2\xb7 drag a point: Attack, Decay and Sustain, Release; the handle in a curve's middle: its curve; Ctrl: fine");
    }

    juce::String EnvelopeEditor::idOf(const char* field) const
    {
        return partPrefix(layer) + ".env" + juce::String(index) + "." + field;
    }

    juce::Rectangle<float> EnvelopeEditor::box() const
    {
        // the drawing's: 52 in from the left (the level ruler), 16 from the right and the top, 30 over the foot (the
        // time ruler)
        return { area.getX() + 52.0f, area.getY() + 16.0f, area.getWidth() - 68.0f, area.getHeight() - 46.0f };
    }

    bool EnvelopeEditor::readValues()
    {
        screens::Envelope e;
        e.delay = valueOf(idOf("delay")) / 1000.0f;
        e.attack = valueOf(idOf("attack")) / 1000.0f;
        e.hold = valueOf(idOf("hold")) / 1000.0f;
        e.decay = valueOf(idOf("decay")) / 1000.0f;
        e.sustain = valueOf(idOf("sustain"));
        e.release = valueOf(idOf("release")) / 1000.0f;
        e.attackCurve = valueOf(idOf("attackCurve"));
        e.decayCurve = valueOf(idOf("decayCurve"));
        e.releaseCurve = valueOf(idOf("releaseCurve"));
        const auto frameNow = frameHeld ? shownFrame : fitEnvelope(e, box());
        if (e == values && frameNow == shownFrame)
            return false;
        values = e;
        shownFrame = frameNow;
        repaint();
        return true;
    }

    std::vector<Handle> EnvelopeEditor::handles() const { return envelopeHandles(layOutEnvelope(values, shownFrame)); }

    juce::StringArray EnvelopeEditor::settingsOf(const Handle& h) const
    {
        if (h.kind == Handle::Kind::bend)
            return { idOf(h.index == 0 ? "attackCurve" : h.index == 1 ? "decayCurve" : "releaseCurve") };
        if (h.index == 1)
            return { idOf("decay"), idOf("sustain") };
        return { idOf(h.index == 0 ? "attack" : "release") };
    }

    void EnvelopeEditor::dragTo(const Handle& h, juce::Point<float> to)
    {
        frameHeld = true; // the scale held while a drag is on: the point stays under the pointer
        const auto b = shownFrame.box;
        to.y = juce::jlimit(b.getY(), b.getBottom(), to.y);
        to.x = juce::jlimit(b.getX(), b.getRight() + 0.25f * b.getWidth(), to.x);
        if (h.kind == Handle::Kind::bend)
            touch(settingsOf(h)[0], curveAt(h.index, to.y, values, shownFrame));
        else if (h.index == 0)
            touch(idOf("attack"), 1000.0f * attackAt(to.x, values, shownFrame));
        else if (h.index == 1)
        {
            touch(idOf("decay"), 1000.0f * decayAt(to.x, values, shownFrame));
            touch(idOf("sustain"), sustainAt(to.y, shownFrame));
        }
        else
            touch(idOf("release"), 1000.0f * releaseAt(to.x, values, shownFrame));
        readValues();
    }

    void EnvelopeEditor::dragEnded()
    {
        frameHeld = false;
        readValues(); // fitted to the new times
    }

    juce::String EnvelopeEditor::readoutOf(const Handle& h) const
    {
        if (h.kind == Handle::Kind::bend)
        {
            const char* names[] { "Atk Curve", "Dec Curve", "Rel Curve" };
            const float c = h.index == 0 ? values.attackCurve : h.index == 1 ? values.decayCurve : values.releaseCurve;
            return juce::String(names[h.index]) + " " + plus(c, 2);
        }
        if (h.index == 0)
            return "Attack " + textOf(idOf("attack"));
        if (h.index == 1)
            return "Decay " + textOf(idOf("decay")) + " \xc2\xb7 Sustain " + textOf(idOf("sustain"));
        return "Release " + textOf(idOf("release"));
    }

    void EnvelopeEditor::paintPicture(juce::Graphics& g)
    {
        const auto& skin = context.skin();
        const auto& p = skin.colours;
        coolsynth::kit::drawScreen(g, skin, area);
        juce::Graphics::ScopedSaveState keep(g);
        g.reduceClipRegion(area.reduced(1.0f).toNearestInt());
        const auto hue = p.envelopeArc, ink = p.screenInk;
        const auto b = shownFrame.box;
        const auto l = layOutEnvelope(values, shownFrame);
        const auto labelFont = coolsynth::kit::fontOf(coolsynth::kit::Face::mono, 11.0f);
        g.setFont(labelFont);
        // the time ruler: a line every step, its time under the foot
        const double seconds = static_cast<double>(b.getWidth()) / shownFrame.pixelsPerSecond;
        const double step = rulerStep(seconds * 1.25);
        for (int i = 0; ; ++i)
        {
            const double t = step * i;
            const float x = b.getX() + static_cast<float>(t * shownFrame.pixelsPerSecond);
            if (x > area.getRight() - 4.0f)
                break;
            g.setColour(ink.withAlpha(0.08f));
            g.fillRect(x - 0.5f, b.getY(), 1.0f, b.getHeight());
            const juce::String words = i == 0 ? juce::String("0") : t >= 1.0 ? juce::String(t, t >= 10.0 ? 0 : 1) + " s" : juce::String(juce::roundToInt(t * 1000.0)) + " ms";
            g.setColour(ink.withAlpha(0.62f));
            g.drawText(words, juce::Rectangle<float>(i == 0 ? x : x - 30.0f, area.getBottom() - 22.0f, 60.0f, 14.0f),
                       i == 0 ? juce::Justification::centredLeft : juce::Justification::centred, false);
        }
        // the level ruler: 0, 50 and 100 %
        for (const float level : { 0.0f, 0.5f, 1.0f })
        {
            const float y = levelY(level, b);
            g.setColour(ink.withAlpha(0.08f));
            g.fillRect(b.getX(), y - 0.5f, b.getWidth(), 1.0f);
            g.setColour(ink.withAlpha(0.62f));
            g.drawText(juce::String(juce::roundToInt(level * 100.0f)) + " %", juce::Rectangle<float>(area.getX() + 8.0f, y - 7.0f, 42.0f, 14.0f), juce::Justification::centredLeft, false);
        }
        // the note-off line, dashed
        {
            juce::Path off, dashes;
            off.startNewSubPath(l.noteOff, b.getY());
            off.lineTo(l.noteOff, b.getBottom());
            const float pattern[] { 4.0f, 4.0f };
            juce::PathStrokeType(1.0f).createDashedStroke(dashes, off, pattern, 2);
            g.setColour(ink.withAlpha(0.4f));
            g.fillPath(dashes);
            g.setColour(ink.withAlpha(0.62f));
            g.drawText("Note off", juce::Rectangle<float>(l.noteOff + 5.0f, b.getY() + 1.0f, 70.0f, 13.0f), juce::Justification::centredLeft, false);
        }
        // the stages' letters on the foot
        g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::monoBold, 11.0f));
        g.setColour(hue.withAlpha(0.9f));
        const std::array<std::pair<const char*, float>, 4> letters { std::pair { "A", (l.delayEnd + l.attackEnd) * 0.5f }, std::pair { "D", (l.holdEnd + l.decayEnd) * 0.5f },
                                                                      std::pair { "S", (l.decayEnd + l.noteOff) * 0.5f }, std::pair { "R", juce::jmin((l.noteOff + l.releaseEnd) * 0.5f, l.noteOff + 14.0f) } }; // R near the note-off line: a release that hugs the foot leaves its start free
        for (const auto& [letter, x] : letters)
            if (x < area.getRight() - 6.0f)
                g.drawText(letter, juce::Rectangle<float>(x - 8.0f, b.getBottom() - 15.0f, 16.0f, 13.0f), juce::Justification::centred, false);
        // the line and its fill
        juce::Path fill(l.line);
        fill.lineTo(l.releaseEnd, b.getBottom());
        fill.closeSubPath();
        g.setColour(hue.withAlpha(0.12f));
        g.fillPath(fill);
        g.setColour(hue);
        g.strokePath(l.line, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        coolsynth::kit::noteDrawn("envelope", l.line.getBounds(), "big screen");
        paintHandles(g, hue, ink);
    }

    juce::String EnvelopeEditor::says() const
    {
        const auto l = layOutEnvelope(values, shownFrame);
        const auto at = [](juce::Point<float> q) { return juce::String(juce::roundToInt(q.x)) + "," + juce::String(juce::roundToInt(q.y)); };
        return "picture, the envelope " + juce::String(juce::roundToInt(area.getWidth())) + " by " + juce::String(juce::roundToInt(area.getHeight()))
               + " on a time ruler and a level ruler, the note-off line at x " + juce::String(juce::roundToInt(l.noteOff))
               + "; points: attack at " + at(l.points[0]) + " (Attack " + textOf(idOf("attack")) + "), decay at " + at(l.points[1]) + " (Decay "
               + textOf(idOf("decay")) + ", Sustain " + textOf(idOf("sustain")) + "), release at " + at(l.points[2]) + " (Release " + textOf(idOf("release"))
               + "); bends: Atk Curve " + plus(values.attackCurve, 2) + ", Dec Curve " + plus(values.decayCurve, 2) + ", Rel Curve " + plus(values.releaseCurve, 2)
               + (readoutWords.isNotEmpty() ? "; dragging: " + readoutWords : juce::String())
               + " (.point.attack, .point.decay, .point.release, .bend.attack, .bend.decay, .bend.release take a value 0 to 1 across or a choice 'x y' in 0 to 1 of the picture)";
    }

    // ---- The filter's handle ----------------------------------------------------------------------------------------------

    FilterEditor::FilterEditor(Context c, bool isBig, juce::String cutoff, juce::String res, std::function<juce::Path()> line)
        : Editor(std::move(c), isBig), cutoffId(std::move(cutoff)), resonanceId(std::move(res)), lineOf(std::move(line))
    {
        setTitle("Filter picture");
        setHelpText(context.where + " \xc2\xb7 drag the handle: sideways Cutoff, up and down Resonance; Ctrl: fine");
    }

    juce::AffineTransform FilterEditor::boxTransform() const
    {
        if (! big)
            return filterBoxOnCard(area);
        return filterBoxOnRulers({ area.getX() + 52.0f, area.getY() + 16.0f, area.getWidth() - 68.0f, area.getHeight() - 46.0f });
    }

    bool FilterEditor::readValues()
    {
        auto* c = context.parameter ? context.parameter(cutoffId) : nullptr;
        auto* r = context.parameter ? context.parameter(resonanceId) : nullptr;
        const float place = c != nullptr ? c->getValue() : 0.0f, res = r != nullptr ? r->getValue() : 0.0f;
        auto line = lineOf ? lineOf() : juce::Path();
        if (place == cutoffPlace && res == resonance && line == boxLine)
            return false;
        cutoffPlace = place;
        resonance = res;
        boxLine = std::move(line);
        repaint();
        return true;
    }

    std::vector<Handle> FilterEditor::handles() const
    {
        const auto t = boxTransform();
        const float x = cutoffX(cutoffPlace, t);
        juce::Path line(boxLine);
        line.applyTransform(t);
        const auto bounds = big ? juce::Rectangle<float>(area.getX() + 52.0f, area.getY() + 16.0f, area.getWidth() - 68.0f, area.getHeight() - 46.0f) : area.reduced(3.0f);
        const float y = juce::jlimit(bounds.getY(), bounds.getBottom(), lineYAt(line, x).value_or(bounds.getCentreY()));
        return { Handle { Handle::Kind::point, 0, { juce::jlimit(bounds.getX(), bounds.getRight(), x), y } } };
    }

    juce::StringArray FilterEditor::settingsOf(const Handle&) const { return { cutoffId, resonanceId }; }

    void FilterEditor::dragTo(const Handle&, juce::Point<float> to)
    {
        auto* c = context.parameter ? context.parameter(cutoffId) : nullptr;
        auto* r = context.parameter ? context.parameter(resonanceId) : nullptr;
        if (c != nullptr)
            touch(cutoffId, c->convertFrom0to1(cutoffPlaceAt(to.x, boxTransform())));
        if (r != nullptr)
            touch(resonanceId, r->convertFrom0to1(resonanceFor(startResonance, startY - to.y, area.getHeight())));
        readValues();
    }

    void FilterEditor::dragStarted(const Handle& h)
    {
        startResonance = resonance; // Resonance moves from where it is, by the height dragged
        startY = h.at.y;
    }

    juce::String FilterEditor::readoutOf(const Handle&) const
    {
        return "Cutoff " + textOf(cutoffId) + " \xc2\xb7 Res " + textOf(resonanceId);
    }

    void FilterEditor::paintPicture(juce::Graphics& g)
    {
        const auto& skin = context.skin();
        const auto& p = skin.colours;
        const auto hue = p.filter, ink = p.screenInk;
        if (big)
        {
            coolsynth::kit::drawScreen(g, skin, area);
            juce::Graphics::ScopedSaveState keep(g);
            g.reduceClipRegion(area.reduced(1.0f).toNearestInt());
            const juce::Rectangle<float> b { area.getX() + 52.0f, area.getY() + 16.0f, area.getWidth() - 68.0f, area.getHeight() - 46.0f };
            g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::mono, 11.0f));
            const std::array<std::pair<double, const char*>, 5> marks { std::pair { 20.0, "20 Hz" }, std::pair { 100.0, "100" }, std::pair { 1000.0, "1 kHz" },
                                                                         std::pair { 10000.0, "10k" }, std::pair { 20000.0, "20k" } };
            for (const auto& [hz, words] : marks)
            {
                const float x = hzX(hz, b);
                g.setColour(ink.withAlpha(0.08f));
                g.fillRect(x - 0.5f, b.getY(), 1.0f, b.getHeight());
                g.setColour(ink.withAlpha(0.62f));
                const auto j = hz == 20.0 ? juce::Justification::centredLeft : hz == 20000.0 ? juce::Justification::centredRight : juce::Justification::centred;
                g.drawText(words, juce::Rectangle<float>(hz == 20.0 ? x : hz == 20000.0 ? x - 60.0f : x - 30.0f, area.getBottom() - 22.0f, 60.0f, 14.0f), j, false);
            }
            for (const int db : { 12, 0, -12, -24, -36 })
            {
                const float y = b.getY() + (18.0f - static_cast<float>(db)) / 60.0f * b.getHeight();
                g.setColour(ink.withAlpha(db == 0 ? 0.16f : 0.08f));
                g.fillRect(b.getX(), y - 0.5f, b.getWidth(), 1.0f);
                g.setColour(ink.withAlpha(0.62f));
                g.drawText((db > 0 ? "+" : "") + juce::String(db) + " dB", juce::Rectangle<float>(area.getX() + 6.0f, y - 7.0f, 46.0f, 14.0f), juce::Justification::centredLeft, false);
            }
            juce::Path line(boxLine);
            line.applyTransform(boxTransform());
            {
                juce::Graphics::ScopedSaveState inside(g);
                g.reduceClipRegion(b.toNearestInt());
                juce::Path fill(screens::filled(boxLine));
                fill.applyTransform(boxTransform());
                g.setColour(hue.withAlpha(0.12f));
                g.fillPath(fill);
                g.setColour(hue);
                g.strokePath(line, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            coolsynth::kit::noteDrawn("filter", line.getBounds().getIntersection(b), "big screen");
        }
        paintHandles(g, hue, ink);
        if (handlesShown())
        {
            // its two ways: small triangles either side of the handle
            const auto h = handles().front().at;
            const float k = big ? 3.2f : 1.0f, gap = 4.2f * k;
            g.setColour(hue);
            for (const auto& [dx, dy, a] : { std::tuple { gap, 0.0f, juce::MathConstants<float>::halfPi }, std::tuple { -gap, 0.0f, -juce::MathConstants<float>::halfPi },
                                             std::tuple { 0.0f, -gap, 0.0f }, std::tuple { 0.0f, gap, juce::MathConstants<float>::pi } })
            {
                juce::Path tri;
                tri.addTriangle(0.0f, -k, 0.9f * k, 0.7f * k, -0.9f * k, 0.7f * k);
                tri.applyTransform(juce::AffineTransform::rotation(a).translated(h.x + dx, h.y + dy));
                g.fillPath(tri);
            }
        }
    }

    juce::String FilterEditor::says() const
    {
        const auto h = handles().front().at;
        return juce::String(big ? "picture, the response on frequency and level rulers, " : "picture, ") + "its handle at "
               + juce::String(juce::roundToInt(h.x)) + "," + juce::String(juce::roundToInt(h.y)) + ": Cutoff " + textOf(cutoffId) + ", Res " + textOf(resonanceId)
               + (handlesShown() ? ", the handle shown" : ", the handle shows with the pointer on the picture")
               + (readoutWords.isNotEmpty() ? "; dragging: " + readoutWords : juce::String())
               + " (.handle takes a choice 'x y', 0 to 1 of the picture: sideways Cutoff, up and down Resonance)";
    }

    // ---- The drawn LFO ----------------------------------------------------------------------------------------------------

    LfoEditor::LfoEditor(Context c, bool isBig, juce::String p, std::function<int()> grid)
        : Editor(std::move(c), isBig), prefix(std::move(p)), gridOf(std::move(grid))
    {
        setTitle("LFO shape");
        setHelpText(context.where + (big ? " \xc2\xb7 drag a point; the handle in a line's middle bends it; double-click adds or removes a point; Shift-drag draws steps; right click: Delete, Type a value; Ctrl: fine"
                                          : " \xc2\xb7 the drawn shape: drag a point or a line's middle; double-click adds or removes a point; a click opens the big screen"));
    }

    juce::Rectangle<float> LfoEditor::box() const
    {
        if (big) // the drawing's: 14 in, 28 over the foot for the steps' numbers
            return { area.getX() + 14.0f, area.getY() + 14.0f, area.getWidth() - 28.0f, area.getHeight() - 42.0f };
        // the card's picture: its 40 high box stretched, the line from x 4 to its width less 4, between 6 and 34 of 40
        const float k = area.getHeight() / 40.0f;
        return { area.getX() + 4.0f, area.getY() + 6.0f * k, area.getWidth() - 8.0f, 28.0f * k };
    }

    bool LfoEditor::readValues()
    {
        sv3::LfoDrawnShape s;
        s.points = juce::roundToInt(valueOf(prefix + "points"));
        for (int i = 0; i < sv3::LfoDrawnShape::mostPoints; ++i)
        {
            const juce::String k(i + 1);
            s.x[static_cast<std::size_t>(i)] = valueOf(prefix + "point" + k + "X");
            s.level[static_cast<std::size_t>(i)] = valueOf(prefix + "point" + k + "Level");
            if (i + 1 < sv3::LfoDrawnShape::mostPoints)
            {
                s.bend[static_cast<std::size_t>(i)] = valueOf(prefix + "line" + k + "Bend");
                s.step[static_cast<std::size_t>(i)] = valueOf(prefix + "line" + k + "Step") >= 0.5f;
            }
        }
        s.smooth = valueOf(prefix + "smooth");
        sv3::prepareDrawn(s);
        const bool drawnShape = juce::roundToInt(valueOf(prefix + "shape")) == static_cast<int>(sv3::LfoShape::drawn);
        if (s == played && drawnShape == drawnNow)
            return false;
        played = s;
        shape = drawnOf(s);
        drawnNow = drawnShape;
        repaint();
        return true;
    }

    std::vector<Handle> LfoEditor::handles() const
    {
        if (! drawnNow || (! big && cycleShown && ! cycleShown()))
            return {};
        return lfoHandles(shape, box());
    }

    bool LfoEditor::editable() const
    {
        if (big)
            return true;
        // the card's picture edits a drawn shape while its handles are 8 px or more apart; else it only opens the big screen
        return drawnNow && (! cycleShown || cycleShown()) && minGap(handles()) >= handleGap;
    }

    juce::StringArray LfoEditor::settingsOf(const Handle&) const { return {}; } // no knob stands for a point

    void LfoEditor::writeShape(const Drawn& d)
    {
        touch(prefix + "shape", static_cast<float>(static_cast<int>(sv3::LfoShape::drawn)));
        const auto s = shapeOf(d, played.smooth);
        touch(prefix + "points", static_cast<float>(s.points));
        for (int i = 0; i < sv3::LfoDrawnShape::mostPoints; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const juce::String k(i + 1);
            const bool used = i < s.points;
            touch(prefix + "point" + k + "X", used ? s.x[at] : 1.0f);
            touch(prefix + "point" + k + "Level", used ? s.level[at] : 0.5f);
            if (i + 1 < sv3::LfoDrawnShape::mostPoints)
            {
                const bool line = i + 1 < s.points;
                touch(prefix + "line" + k + "Bend", line ? s.bend[at] : 0.0f);
                touch(prefix + "line" + k + "Step", line && s.step[at] ? 1.0f : 0.0f);
            }
        }
        readValues();
    }

    void LfoEditor::write(const Drawn& d, const juce::String&)
    {
        writeShape(d);
        endTouches();
    }

    void LfoEditor::dragTo(const Handle& h, juce::Point<float> to)
    {
        auto d = shape;
        const auto b = box();
        const auto v = lfoValueAt(to, b);
        if (h.kind == Handle::Kind::point)
        {
            // on the big screen a point near a grid line takes it (4 px), Ctrl's fine drag excepted
            const float x = big && ! juce::ModifierKeys::currentModifiers.isCtrlDown() ? snapToGrid(v.x, gridOf ? gridOf() : 8, 4.0f / std::max(1.0f, b.getWidth())) : v.x;
            movePoint(d, h.index, x, v.y);
        }
        else
            bendLine(d, h.index, v.y);
        if (! (d == shape))
            writeShape(d);
    }

    juce::String LfoEditor::readoutOf(const Handle& h) const
    {
        if (h.kind == Handle::Kind::bend)
        {
            const auto at = static_cast<std::size_t>(juce::jlimit(0, std::max(0, shape.points() - 2), h.index));
            return "Line " + juce::String(h.index + 1) + " curve " + plus(at < shape.bend.size() ? shape.bend[at] : 0.0f, 2);
        }
        const int grid = gridOf ? gridOf() : 8;
        const auto at = static_cast<std::size_t>(juce::jlimit(0, shape.points() - 1, h.index));
        const float steps = shape.x[at] * static_cast<float>(grid);
        const bool whole = std::abs(steps - std::round(steps)) < 0.01f;
        return "Step " + (whole ? juce::String(juce::roundToInt(steps)) : juce::String(steps, 1)) + " of " + juce::String(grid) + " \xc2\xb7 "
               + juce::String(juce::roundToInt(shape.level[at] * 100.0f)) + " %";
    }

    void LfoEditor::doubleClicked(juce::Point<float> at, int handle)
    {
        auto d = shape;
        const auto hs = handles();
        if (handle >= 0 && hs[static_cast<std::size_t>(handle)].kind == Handle::Kind::point)
        {
            if (! removePoint(d, hs[static_cast<std::size_t>(handle)].index))
                return;
        }
        else
        {
            const auto v = lfoValueAt(at, box());
            if (! area.contains(at) || addPoint(d, v.x, v.y) < 0)
                return;
        }
        write(d);
    }

    bool LfoEditor::pressOff(juce::Point<float> at, const juce::ModifierKeys& mods)
    {
        if (! mods.isShiftDown() || ! area.contains(at))
            return false;
        stepLevelCell = -1;
        dragOff(at);
        return true;
    }

    void LfoEditor::dragOff(juce::Point<float> at)
    {
        // Shift's steps: each cell of the grid the pointer passes held at its height
        const int grid = juce::jlimit(1, mostGrid, gridOf ? gridOf() : 8);
        const auto v = lfoValueAt(at, box());
        const int cell = juce::jlimit(0, grid - 1, static_cast<int>(v.x * static_cast<float>(grid)));
        auto d = shape;
        const int from = stepLevelCell < 0 ? cell : stepLevelCell;
        bool any = false;
        for (int c = std::min(from, cell); c <= std::max(from, cell); ++c)
            if (c == cell || c != stepLevelCell)
                any = stepCell(d, grid, c, v.y) || any;
        stepLevelCell = cell;
        if (any && ! (d == shape))
            writeShape(d);
        stepWords = "Steps on a grid of " + juce::String(grid);
    }

    void LfoEditor::menuOn(int handle)
    {
        const auto hs = handles();
        if (handle < 0 || handle >= static_cast<int>(hs.size()) || hs[static_cast<std::size_t>(handle)].kind != Handle::Kind::point)
            return;
        const int point = hs[static_cast<std::size_t>(handle)].index;
        Menu::Spec spec;
        spec.mapName = "lfo.point." + juce::String(point + 1) + ".menu";
        Menu::Column column;
        Menu::Item del;
        del.text = "Delete";
        del.id = 1;
        del.enabled = point > 0 && point < shape.points() - 1;
        Menu::Item type;
        type.text = juce::String(juce::CharPointer_UTF8("Type a value\xe2\x80\xa6"));
        type.id = 2;
        column.items = { del, type };
        spec.columns.push_back(column);
        juce::Component::SafePointer<LfoEditor> self(this);
        Menu::showFor(*this, spec, [self, point](int id)
        {
            if (self == nullptr)
                return;
            if (id == 1)
                (void) self->deletePoint(point);
            else if (id == 2)
            {
                // a small field at the point: its level typed, Return sets it, Escape leaves it
                auto field = std::make_shared<juce::TextEditor>();
                auto* f = field.get();
                const auto hs = self->handles();
                juce::Point<float> at;
                for (const auto& h : hs)
                    if (h.kind == Handle::Kind::point && h.index == point)
                        at = h.at;
                f->setBounds(juce::Rectangle<int>(64, 20).withCentre(at.toInt() + juce::Point<int>(0, -22)).constrainedWithin(self->getLocalBounds()));
                f->setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::mono, 13.0f));
                f->setText(juce::String(juce::roundToInt(self->shape.level[static_cast<std::size_t>(point)] * 100.0f)) + " %", false);
                f->selectAll();
                self->addAndMakeVisible(f);
                f->grabKeyboardFocus();
                auto close = [self, field] { if (self != nullptr) self->removeChildComponent(field.get()); };
                f->onReturnKey = [self, f, point, close] { if (self != nullptr) (void) self->typePoint(point, f->getText()); juce::MessageManager::callAsync(close); };
                f->onEscapeKey = [close] { juce::MessageManager::callAsync(close); };
                f->onFocusLost = [close] { juce::MessageManager::callAsync(close); };
            }
        });
    }

    bool LfoEditor::deletePoint(int point)
    {
        auto d = shape;
        if (! removePoint(d, point))
            return false;
        write(d);
        return true;
    }

    bool LfoEditor::typePoint(int point, const juce::String& text, bool level)
    {
        if (point < 0 || point >= shape.points())
            return false;
        const auto bare = text.trim().removeCharacters("% ");
        if (bare.isEmpty() || ! bare.containsOnly("+-.0123456789"))
            return false;
        float v = bare.getFloatValue();
        if (text.contains("%") || v > 1.0f)
            v /= 100.0f;
        auto d = shape;
        const auto at = static_cast<std::size_t>(point);
        movePoint(d, point, level ? d.x[at] : v, level ? v : d.level[at]);
        write(d);
        return true;
    }

    void LfoEditor::paintPicture(juce::Graphics& g)
    {
        const auto& skin = context.skin();
        const auto& p = skin.colours;
        const auto hue = p.lfo, ink = p.screenInk;
        const auto b = box();
        if (big)
        {
            coolsynth::kit::drawScreen(g, skin, area);
            juce::Graphics::ScopedSaveState keep(g);
            g.reduceClipRegion(area.reduced(1.0f).toNearestInt());
            // the grid: a line each step, its number under the foot; four levels
            const int grid = juce::jlimit(1, mostGrid, gridOf ? gridOf() : 8);
            g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::mono, 11.0f));
            for (int i = 0; i <= grid; ++i)
            {
                const float x = b.getX() + b.getWidth() * static_cast<float>(i) / static_cast<float>(grid);
                g.setColour(ink.withAlpha(i % grid == 0 ? 0.3f : 0.14f));
                g.fillRect(x - 0.5f, b.getY(), 1.0f, b.getHeight());
                if (i < grid)
                {
                    g.setColour(ink.withAlpha(0.62f));
                    g.drawText(juce::String(i + 1), juce::Rectangle<float>(x, area.getBottom() - 22.0f, b.getWidth() / static_cast<float>(grid), 14.0f), juce::Justification::centred, false);
                }
            }
            for (int j = 0; j <= 4; ++j)
            {
                const float y = b.getY() + b.getHeight() * static_cast<float>(j) / 4.0f;
                g.setColour(ink.withAlpha(j % 4 == 0 ? 0.24f : 0.1f));
                g.fillRect(b.getX(), y - 0.5f, b.getWidth(), 1.0f);
            }
            if (drawnNow)
            {
                const auto line = lfoLine(played, b, false);
                juce::Path fill(line);
                fill.lineTo(b.getRight(), b.getBottom());
                fill.lineTo(b.getX(), b.getBottom());
                fill.closeSubPath();
                g.setColour(hue.withAlpha(0.12f));
                g.fillPath(fill);
                if (played.smooth > 0.0f) // what plays with Smooth: a thin line beside the drawn one
                {
                    g.setColour(hue.withAlpha(0.55f));
                    g.strokePath(lfoLine(played, b, true), juce::PathStrokeType(1.0f));
                }
                g.setColour(hue);
                g.strokePath(line, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                coolsynth::kit::noteDrawn("lfo", line.getBounds(), "big screen");
                if (held >= 0)
                    if (const auto hs = handles(); held < static_cast<int>(hs.size()) && hs[static_cast<std::size_t>(held)].kind == Handle::Kind::point)
                    {
                        // the point in hand: a dotted line down its place
                        juce::Path down, dots;
                        down.startNewSubPath(hs[static_cast<std::size_t>(held)].at.x, b.getY());
                        down.lineTo(hs[static_cast<std::size_t>(held)].at.x, b.getBottom());
                        const float pattern[] { 2.0f, 3.0f };
                        juce::PathStrokeType(1.0f).createDashedStroke(dots, down, pattern, 2);
                        g.setColour(hue.withAlpha(0.5f));
                        g.fillPath(dots);
                    }
            }
            else
            {
                g.setColour(ink.withAlpha(0.62f));
                g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::label, 13.0f));
                g.drawText("Choose a shape to start from, or double-click to draw", b, juce::Justification::centred, false);
            }
        }
        paintHandles(g, hue, ink);
    }

    juce::String LfoEditor::says() const
    {
        if (! drawnNow)
            return juce::String(big ? "picture, the LFO's editor: its Shape is not Drawn (a starting shape or a double-click draws one)"
                                    : "picture, the LFO's shape (not Drawn; a click opens the big screen)");
        juce::StringArray points;
        for (int i = 0; i < shape.points(); ++i)
            points.add(juce::String(i + 1) + " at " + juce::String(shape.x[static_cast<std::size_t>(i)], 3) + " " + juce::String(juce::roundToInt(shape.level[static_cast<std::size_t>(i)] * 100.0f)) + " %");
        juce::StringArray lines;
        for (int i = 0; i + 1 < shape.points(); ++i)
            lines.add(shape.step[static_cast<std::size_t>(i)] ? juce::String("step") : plus(shape.bend[static_cast<std::size_t>(i)], 2));
        const auto gap = minGap(handles());
        return juce::String(big ? "picture, the drawn LFO on a grid of " + juce::String(gridOf ? gridOf() : 8) : juce::String("picture, the drawn LFO"))
               + ", " + juce::String(shape.points()) + " points: " + points.joinIntoString(", ") + "; lines: " + lines.joinIntoString(", ")
               + "; Smooth " + juce::String(juce::roundToInt(played.smooth * 100.0f)) + " %"
               + (big ? juce::String() : editable() ? ", edited on the card (its handles " + juce::String(gap, 1) + " px apart at least)"
                                                    : ", too close to edit on the card (" + juce::String(gap, 1) + " px; a click opens the big screen)")
               + (readoutWords.isNotEmpty() ? "; dragging: " + readoutWords : juce::String())
               + " (.point.N takes a choice 'x y' in 0 to 1 or a typed level '30 %'; .bend.N a value 0 to 1 for its middle's level; .add takes 'x y'; .point.N.delete)";
    }

    // ---- The MCP's clicks -------------------------------------------------------------------------------------------------

    namespace
    {
        /** A choice "x y" (two numbers 0 to 1), or none. */
        std::optional<juce::Point<float>> pairOf(const juce::String& choice)
        {
            juce::StringArray parts;
            parts.addTokens(choice.replace(",", " "), " ", "");
            parts.removeEmptyStrings();
            if (parts.size() != 2 || ! parts[0].containsOnly("+-.0123456789") || ! parts[1].containsOnly("+-.0123456789"))
                return std::nullopt;
            return juce::Point<float>(juce::jlimit(0.0f, 1.0f, parts[0].getFloatValue()), juce::jlimit(0.0f, 1.0f, parts[1].getFloatValue()));
        }
    }

    juce::String Editor::actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice)
    {
        if (part.isEmpty())
        {
            if (context.open)
            {
                context.open();
                return "its big screen opened";
            }
            return says();
        }
        if (part == "hover")
        {
            setHover(! value.has_value() || *value >= 0.5, area.getCentre());
            return handlesShown() ? "the handles show" : "the handles hidden";
        }
        if (part == "handle")
        {
            const auto hs = handles();
            if (hs.empty() || ! editable())
                return "no handle to drag";
            const auto pair = pairOf(choice);
            auto to = hs.front().at;
            if (pair.has_value())
                to = atShare(pair->x, pair->y);
            else if (value.has_value())
                to.x = atShare(static_cast<float>(*value), 0.0f).x;
            else
                return "give a choice 'x y' (0 to 1 of the picture) or a value across";
            dragHandle(0, to);
            return "dragged (one undo step); " + says();
        }
        return "no part '" + part + "' on this picture";
    }

    juce::String EnvelopeEditor::actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice)
    {
        const bool point = part.startsWith("point."), bend = part.startsWith("bend.");
        if (! point && ! bend)
            return Editor::actForMcp(part, value, choice);
        const auto stageName = part.fromFirstOccurrenceOf(".", false, false);
        const int stage = stageName == "attack" ? 0 : stageName == "decay" ? 1 : stageName == "release" ? 2 : -1;
        if (stage < 0)
            return "no part '" + part + "': its stages are attack, decay and release";
        const auto hs = handles();
        int found = -1;
        for (std::size_t i = 0; i < hs.size(); ++i)
            if (hs[i].index == stage && (hs[i].kind == Handle::Kind::bend) == bend)
                found = static_cast<int>(i);
        if (found < 0)
            return "the " + stageName + "'s bend handle is not shown (its curve is under 16 px wide)";
        auto to = hs[static_cast<std::size_t>(found)].at;
        const auto b = shownFrame.box;
        if (const auto pair = pairOf(choice); pair.has_value())
            to = atShare(pair->x, pair->y);
        else if (value.has_value() && point)
            to.x = atShare(static_cast<float>(*value), 0.0f).x;
        else if (value.has_value())
            to.y = b.getBottom() - static_cast<float>(*value) * b.getHeight();
        else
            return "give a choice 'x y' (0 to 1 of the picture), or a value: across for a point, the level 0 to 1 for a bend";
        dragHandle(found, to);
        return "dragged (one undo step): " + readoutOf(hs[static_cast<std::size_t>(found)]).upToFirstOccurrenceOf(" \xc2\xb7", false, false) + "; " + says();
    }

    juce::String LfoEditor::actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice)
    {
        if (part == "add")
        {
            const auto pair = pairOf(choice);
            if (! pair.has_value())
                return "give a choice 'phase level', each 0 to 1";
            auto d = drawnNow ? shape : startingShape("Triangle", 0u);
            if (addPoint(d, pair->x, pair->y) < 0)
                return "no point added (17 at most, and not at either end)";
            write(d);
            return "a point added (one undo step); " + says();
        }
        if (part == "step")
        {
            const auto pair = pairOf(choice);
            if (! pair.has_value())
                return "give a choice 'phase level', each 0 to 1: that cell of the grid held at the level";
            const int grid = juce::jlimit(1, mostGrid, gridOf ? gridOf() : 8);
            auto d = drawnNow ? shape : startingShape("Triangle", 0u);
            if (! stepCell(d, grid, juce::jlimit(0, grid - 1, static_cast<int>(pair->x * static_cast<float>(grid))), pair->y))
                return "no step: the points would pass 17";
            write(d);
            return "a step drawn (one undo step); " + says();
        }
        const bool point = part.startsWith("point."), bend = part.startsWith("bend.");
        if (! point && ! bend)
            return Editor::actForMcp(part, value, choice);
        if (! drawnNow)
            return "the Shape is not Drawn: a starting shape or .add draws one";
        const auto rest = part.fromFirstOccurrenceOf(".", false, false);
        const int n = rest.upToFirstOccurrenceOf(".", false, false).getIntValue() - 1;
        if (point && rest.endsWith(".delete"))
            return deletePoint(n) ? "deleted (one undo step); " + says() : juce::String("that point cannot go (the first and the last stay)");
        if (point)
        {
            if (n < 0 || n >= shape.points())
                return "no point " + juce::String(n + 1) + " (it has " + juce::String(shape.points()) + ")";
            if (const auto pair = pairOf(choice); pair.has_value())
            {
                auto d = shape;
                movePoint(d, n, pair->x, pair->y);
                write(d);
                return "moved (one undo step); " + says();
            }
            const auto typed = choice.isNotEmpty() ? choice : value.has_value() ? juce::String(*value) : juce::String();
            if (typed.isEmpty() || ! typePoint(n, typed))
                return "give a choice 'phase level' (0 to 1 each) or a typed level ('30 %', or a value 0 to 1)";
            return "set (one undo step); " + says();
        }
        if (n < 0 || n + 1 >= shape.points())
            return "no line " + juce::String(n + 1);
        if (! value.has_value())
            return "give a value 0 to 1: the level its middle passes";
        auto d = shape;
        bendLine(d, n, static_cast<float>(*value));
        write(d);
        return "bent (one undo step); " + says();
    }
}
