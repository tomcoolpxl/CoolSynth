#include "interface/PictureEdit.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "interface/Cards.h"
#include "interface/Modulators.h"
#include "interface/PartNames.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/EqInsert.h"
#include "synth/v3/GrainGenerator.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/Lfo.h"
#include "synth/v3/SampleGenerator.h"
#include "synth/v3/Samples.h"

namespace coolsynth::ui::pictureEdit
{
    namespace
    {
        namespace sv3 = coolsynth::synth::v3;
        namespace pv = coolsynth::parameters::v3;
        using Eq = sv3::EqInsert;

        float levelY(float level) { return 1.0f - level; }

        /** A number with up to `places` decimals, its trailing zeros left off ("2", "2.5"). */
        juce::String trimmed(double v, int places)
        {
            auto s = juce::String(v, places);
            if (s.containsChar('.'))
                s = s.trimCharactersAtEnd("0").trimCharactersAtEnd(".");
            return s;
        }

        // the envelope's stages in this share of the width at their real times, the rest the sustain's; at least this
        // many seconds across; a time dragged past the picture's right edge by this share of its width at most
        constexpr float stagesShare = 0.8f, beyondRight = 0.25f;
        constexpr double leastSeconds = 0.05;
        // the envelope's handles by name, and the fields of its card's plan (Cards.cpp planOf: delay, attack, hold,
        // decay, sustain, release, attackCurve, decayCurve, releaseCurve, loop, oneShot) each moves
        enum Field { delayField, attackField, holdField, decayField, sustainField, releaseField, attackCurveField, decayCurveField, releaseCurveField };
        const std::array<const char*, 3> envelopePoints { "attack", "decay", "release" };
        const std::array<const char*, 3> envelopeBends { "attackCurve", "decayCurve", "releaseCurve" };

        // the EQ's large picture: its line in this many pieces across; its gain ruler every this many dB, inside the
        // picture's +-mostGainDb; the wheel's notches that double a band's Q
        constexpr int eqPieces = 192;
        constexpr int gainRulerDb = 6;
        constexpr float notchesToDouble = 6.0f;

        juce::String percentWords(float level) { return level <= 0.0f ? juce::String("0") : juce::String(juce::roundToInt(level * 100.0f)) + " %"; }
        juce::String hzWords(double hz) { return hz >= 1000.0 ? trimmed(hz / 1000.0, 1) + "k" : trimmed(hz, 0); }
    }

    float shareAtMiddle(float bend) { return static_cast<float>(sv3::drawnShare(0.5, bend)); }
    float bendThrough(float share) { return sv3::drawnBendThrough(static_cast<double>(share)); }

    // ---- The envelope -----------------------------------------------------------------------------------------------------

    EnvelopeFrame fitEnvelope(const screens::Envelope& e)
    {
        EnvelopeFrame f;
        const double stages = std::max(0.0f, e.delay) + std::max(0.0f, e.attack) + std::max(0.0f, e.hold) + std::max(0.0f, e.decay) + std::max(0.0f, e.release);
        f.perSecond = static_cast<double>(stagesShare) / std::max(leastSeconds, stages);
        f.sustainWidth = 1.0f - stagesShare;
        return f;
    }

    EnvelopeLayout layOutEnvelope(const screens::Envelope& e, const EnvelopeFrame& f)
    {
        EnvelopeLayout l;
        const auto across = [&f](float seconds) { return static_cast<float>(static_cast<double>(std::max(0.0f, seconds)) * f.perSecond); };
        const float sus = juce::jlimit(0.0f, 1.0f, e.sustain);
        l.delayEnd = across(e.delay);
        l.attackEnd = l.delayEnd + across(e.attack);
        l.holdEnd = l.attackEnd + across(e.hold);
        l.decayEnd = l.holdEnd + across(e.decay);
        l.noteOff = l.decayEnd + f.sustainWidth;
        l.releaseEnd = l.noteOff + across(e.release);
        l.sustainY = levelY(sus);
        l.points = { juce::Point<float> { l.attackEnd, 0.0f }, juce::Point<float> { l.decayEnd, l.sustainY }, juce::Point<float> { l.releaseEnd, 1.0f } };
        l.bends = { juce::Point<float> { (l.delayEnd + l.attackEnd) * 0.5f, levelY(shareAtMiddle(e.attackCurve)) },
                    juce::Point<float> { (l.holdEnd + l.decayEnd) * 0.5f, levelY(1.0f + (sus - 1.0f) * shareAtMiddle(e.decayCurve)) },
                    juce::Point<float> { (l.noteOff + l.releaseEnd) * 0.5f, levelY(sus * (1.0f - shareAtMiddle(e.releaseCurve))) } };
        auto& p = l.line;
        p.startNewSubPath(0.0f, 1.0f);
        p.lineTo(l.delayEnd, 1.0f);
        const auto stage = [&](float x0, float x1, float from, float to, float curve)
        {
            constexpr int pieces = 48;
            for (int i = 1; i <= pieces; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(pieces);
                p.lineTo(x0 + (x1 - x0) * t, levelY(from + (to - from) * static_cast<float>(sv3::drawnShare(t, curve))));
            }
        };
        stage(l.delayEnd, l.attackEnd, 0.0f, 1.0f, e.attackCurve);
        p.lineTo(l.holdEnd, 0.0f);
        stage(l.holdEnd, l.decayEnd, 1.0f, sus, e.decayCurve);
        p.lineTo(l.noteOff, l.sustainY);
        stage(l.noteOff, l.releaseEnd, sus, 0.0f, e.releaseCurve);
        return l;
    }

    float attackAt(float x, const screens::Envelope& e, const EnvelopeFrame& f)
    {
        return std::max(0.0f, static_cast<float>(static_cast<double>(x - layOutEnvelope(e, f).delayEnd) / f.perSecond));
    }

    float decayAt(float x, const screens::Envelope& e, const EnvelopeFrame& f)
    {
        return std::max(0.0f, static_cast<float>(static_cast<double>(x - layOutEnvelope(e, f).holdEnd) / f.perSecond));
    }

    float sustainAt(float y) { return juce::jlimit(0.0f, 1.0f, 1.0f - y); }

    float releaseAt(float x, const screens::Envelope& e, const EnvelopeFrame& f)
    {
        return std::max(0.0f, static_cast<float>(static_cast<double>(x - layOutEnvelope(e, f).noteOff) / f.perSecond));
    }

    float curveAt(int stage, float y, const screens::Envelope& e)
    {
        const float level = sustainAt(y), sus = juce::jlimit(0.0f, 1.0f, e.sustain);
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

    juce::String timeWords(double seconds)
    {
        if (seconds < 1.0)
            return trimmed(seconds * 1000.0, seconds < 0.01 ? 1 : 0) + " ms";
        return trimmed(seconds, 2) + " s";
    }

    // ---- The filter -------------------------------------------------------------------------------------------------------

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
        return juce::jlimit(0.0f, 1.0f, startResonance + up / std::max(1.0e-6f, height));
    }

    // ---- The EQ -----------------------------------------------------------------------------------------------------------

    float hzX(double hz)
    {
        return static_cast<float>(std::log(juce::jlimit(static_cast<double>(Eq::minHz), static_cast<double>(Eq::maxHz), hz) / Eq::minHz)
                                  / std::log(static_cast<double>(Eq::maxHz / Eq::minHz)));
    }

    double hzAt(float x)
    {
        return juce::jlimit(static_cast<double>(Eq::minHz), static_cast<double>(Eq::maxHz),
                            Eq::minHz * std::pow(static_cast<double>(Eq::maxHz / Eq::minHz), static_cast<double>(x)));
    }

    float dbY(double db) { return 0.5f - juce::jlimit(-Eq::mostGainDb, Eq::mostGainDb, static_cast<float>(db)) / (2.0f * Eq::mostGainDb); }

    float widthAfter(float q, float notches) { return juce::jlimit(Eq::minQ, Eq::maxQ, q * std::exp2(notches / notchesToDouble)); }

    // ---- The drawn LFO (v0.35.1's, the panel's LfoEditor) ------------------------------------------------------------------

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

    int lineAt(const Drawn& d, float x)
    {
        int i = 0;
        while (i + 2 < d.points() && d.x[static_cast<std::size_t>(i + 1)] <= x)
            ++i;
        return i;
    }

    int addPoint(Drawn& d, float x, float level)
    {
        if (d.points() >= sv3::LfoDrawnShape::mostPoints || d.points() < 2 || x <= 0.0f || x >= 1.0f)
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
        // the share of the way the middle has gone, kept off the ends (a bend's law reaches them only at infinity)
        constexpr float farthest = 0.02f;
        d.bend[at] = bendThrough(juce::jlimit(farthest, 1.0f - farthest, (level - l0) / (l1 - l0)));
        d.step[at] = false;
    }

    bool stepCell(Drawn& d, int grid, int cell, float level)
    {
        grid = juce::jlimit(1, mostGrid, grid);
        if (cell < 0 || cell >= grid || d.points() < 2)
            return false;
        const float a = static_cast<float>(cell) / static_cast<float>(grid), b = static_cast<float>(cell + 1) / static_cast<float>(grid);
        constexpr float same = 1.0e-4f;
        const auto old = shapeOf(d, 0.0f);
        const auto keep = [&d](Drawn& out, int k, bool line)
        {
            out.x.push_back(d.x[static_cast<std::size_t>(k)]);
            out.level.push_back(d.level[static_cast<std::size_t>(k)]);
            if (line && k + 1 < d.points())
            {
                out.bend.push_back(d.bend[static_cast<std::size_t>(k)]);
                out.step.push_back(d.step[static_cast<std::size_t>(k)]);
            }
        };
        Drawn out;
        // the points before the cell, and its start
        int i = 0;
        for (; i < d.points() && d.x[static_cast<std::size_t>(i)] < a - same; ++i)
            keep(out, i, true);
        // a point already at the cell's start takes the level (the last of several there); else one is added
        int startAt = -1;
        for (int k = i; k < d.points() && d.x[static_cast<std::size_t>(k)] <= a + same; ++k)
            startAt = k;
        for (int k = i; k < startAt; ++k) // the upright ones before it stay
            keep(out, k, true);
        // the line into the cell keeps its way there: unless it is a step (which holds, then jumps), an upright pair at
        // the cell's start, the old level, then the step's
        if (a > same && ! out.x.empty() && ! out.step.empty() && ! out.step.back())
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
        int rest = -1;
        for (int k = 0; k < d.points() && rest < 0; ++k)
            if (std::abs(d.x[static_cast<std::size_t>(k)] - b) <= same)
                rest = k;
        if (rest < 0)
        {
            const int line = lineAt(d, b);
            out.x.push_back(b);
            out.level.push_back(sv3::drawnLevelAt(old, static_cast<double>(b)));
            out.bend.push_back(d.bend[static_cast<std::size_t>(line)]);
            out.step.push_back(d.step[static_cast<std::size_t>(line)]);
            rest = line + 1;
        }
        for (int k = rest; k < d.points(); ++k)
            keep(out, k, true);
        // the last point's line, which leads nowhere, goes
        while (! out.bend.empty() && out.bend.size() + 1 > out.x.size())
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

    float snapToGrid(float x, int grid)
    {
        const float g = static_cast<float>(juce::jlimit(1, mostGrid, grid));
        return std::round(x * g) / g;
    }

    const juce::StringArray& startingShapes()
    {
        static const juce::StringArray names { "Sine", "Triangle", "Saw", "Square", "Random steps" };
        return names;
    }

    Drawn startingShape(const juce::String& name, std::uint32_t seed)
    {
        Drawn d;
        const auto line = [&d](float bend, bool step)
        {
            d.bend.push_back(bend);
            d.step.push_back(step);
        };
        const auto point = [&d](float x, float level)
        {
            d.x.push_back(x);
            d.level.push_back(level);
        };
        if (name == "Sine")
        {
            // four quarters, each bent so its middle lies where the sine's is (0.5 + 0.5 sin 45 degrees)
            const float middle = 0.5f * std::sqrt(2.0f);
            const float fast = bendThrough(middle), slow = bendThrough(1.0f - middle);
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
            // the shape's 16 lines, each a step at a level of its own (from the seed), back to the first's
            constexpr int steps = sv3::LfoDrawnShape::mostPoints - 1;
            juce::Random random(static_cast<juce::int64>(seed));
            std::array<float, steps> levels {};
            for (auto& v : levels)
                v = random.nextFloat();
            for (int i = 0; i < steps; ++i)
            {
                point(static_cast<float>(i) / static_cast<float>(steps), levels[static_cast<std::size_t>(i)]);
                line(0.0f, true);
            }
            point(1.0f, levels[0]);
        }
        else // Triangle: the engine's own, from the middle up
        {
            const sv3::LfoDrawnShape start;
            for (int i = 0; i < start.points; ++i)
            {
                point(start.x[static_cast<std::size_t>(i)], start.level[static_cast<std::size_t>(i)]);
                if (i + 1 < start.points)
                    line(0.0f, false);
            }
        }
        return d;
    }

    juce::Path drawnLine(const sv3::LfoDrawnShape& s)
    {
        juce::Path p;
        const int n = juce::jlimit(2, sv3::LfoDrawnShape::mostPoints, s.points);
        p.startNewSubPath(s.x[0], levelY(s.level[0]));
        constexpr int pieces = 32; // a bent line's
        for (int i = 0; i + 1 < n; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const float x0 = s.x[at], x1 = s.x[at + 1], l0 = s.level[at], l1 = s.level[at + 1];
            if (s.step[at])
            {
                p.lineTo(x1, levelY(l0));
                p.lineTo(x1, levelY(l1));
                continue;
            }
            const int count = std::abs(s.bend[at]) < 1.0e-3f ? 1 : pieces;
            for (int k = 1; k <= count; ++k)
            {
                const float t = static_cast<float>(k) / static_cast<float>(count);
                p.lineTo(x0 + (x1 - x0) * t, levelY(l0 + (l1 - l0) * static_cast<float>(sv3::drawnShare(t, s.bend[at]))));
            }
        }
        return p;
    }

    // ---- A Sample's recording ---------------------------------------------------------------------------------------------

    int zeroCrossingNear(const float* frames, int count, int frame, int within)
    {
        if (frames == nullptr || count < 2)
            return frame;
        frame = juce::jlimit(0, count - 1, frame);
        // outward from the frame: the first pair whose signs differ, its frame nearer zero
        for (int d = 0; d <= within; ++d)
            for (const int f : { frame - d, frame + d })
            {
                if (f < 0 || f + 1 >= count)
                    continue;
                const float a = frames[f], b = frames[f + 1];
                if (a == 0.0f)
                    return f;
                if ((a < 0.0f) != (b < 0.0f))
                    return std::abs(a) <= std::abs(b) ? f : f + 1;
            }
        return frame;
    }

    // ---- The editing ------------------------------------------------------------------------------------------------------

    /** What a key names: its kind, its card's key, the settings it reads. */
    struct Editing::Target
    {
        enum class Kind { none, envelope, filter, eq, steps, lfo, sample, grain, output } kind = Kind::none;
        bool opens = false;            // a card's small picture that opens a large one (key + ".large")
        bool small = false;            // the EQ's card picture edited in place: its handles on the card's geometry
        int layer = 0, slot = 0;       // a Sample's or a Grain's slot, 1 to 3
        /** A large picture of a recording, which zooms: a Sample's, a Grain's. */
        [[nodiscard]] bool recorded() const noexcept { return kind == Kind::sample || kind == Kind::grain; }
        juce::String card, name;       // the card's key ("pA.amp", "pA.i2"); a large picture's name
        juce::String prefix;           // a drawn LFO's ids' start ("pA.lfo1")
        std::vector<juce::String> ids; // an envelope's plan's; a filter's Cutoff and Resonance; the EQ's slot values (p1 to
                                       // p17); the steps' s1 to s16; a Sample's (sampleIds)
    };

    namespace
    {
        // a Sample's large picture: its settings in Target::ids, in this order (SampleGenerator's p2, End, p4 to p7, p1,
        // p8), the flags' names, and its picture's room: the crossfade's handle this far down
        enum SampleField { startField, endField, loopStartField, loopEndField, fadeField, loopField, reverseField, sampleField, styleField };
        const std::array<const char*, 4> sampleFlags { "start", "end", "loopstart", "loopend" };
        const std::array<const char*, 4> sampleFlagWords { "Start", "End", "Loop Start", "Loop End" };
        constexpr const char* fadeHandle = "fade";
        constexpr float fadeHandleY = 0.75f;
        // the loop's band between its flags at the foot, dragged sideways it moves the loop whole (v0.35.1's loop band)
        constexpr const char* loopBand = "loop";
        // a Grain's large picture (the old panel's two marks on its picture, v0.35.1 Screens.cpp): its settings in
        // Target::ids in this order (GrainGenerator's p2, p4, p1), its flags Position at the top and the grain's end, a
        // Size after it, at the foot
        enum GrainField { grainPositionField, grainSizeField, grainSampleField };
        constexpr const char* grainPositionFlag = "position";
        constexpr const char* grainSizeFlag = "size";
        // its view: the shortest span shown, in frames; the span a wheel's notch keeps, and the share of it a scroll's
        // notch moves; the frames a zero crossing is looked for within, at least, and in columns shown
        constexpr double leastFramesShown = 32.0, zoomNotch = 0.8, scrollNotch = 0.125;
        constexpr int snapLeastFrames = 64, snapColumns = 8;
        // Start and End at least this far apart: a couple of frames, at least this share of the recording
        constexpr double leastApartFrames = 2.0, leastApartShare = 1.0e-4;
        [[nodiscard]] double leastApart(int frames) { return std::max(leastApartFrames / std::max(1, frames), leastApartShare); }
        // a selection let go no wider than this many columns shown is none (the old screen's two pixels)
        constexpr double leastSelectionColumns = 2.0;
        // a Sample's selection buttons (picture.press), the old screen's words
        constexpr const char* setStartEndButton = "setStartEnd";
        constexpr const char* setLoopButton = "setLoop";
        constexpr const char* zoomToSelectionButton = "zoomToSelection";
        // the columns a span's peaks are served in at most; the frames a block of the kept peaks holds
        constexpr int mostColumns = 4096, peakBlock = 64;
        // the LFO's handles: a bend handle on a line whose ends differ by at least this much
        constexpr float bentLeast = 0.02f;

        juce::String signedPercent(float v)
        {
            const int p = juce::roundToInt(v * 100.0f);
            return (p > 0 ? "+" : p < 0 ? juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) : juce::String()) + juce::String(std::abs(p)) + " %";
        }
    }

    /** A Sample's recording as its large picture shows it: its frames (both sides as one), their rate, whether the synth
        made it (the factory's; its loop and Reverse are the slot's), the peaks of each block of frames, the loudest. */
    struct Editing::Recording
    {
        std::shared_ptr<const screens::Read> read; // a file's or an instrument's, kept while shown
        const float* frames = nullptr;
        int count = 0;
        double rate = 0.0;
        bool generated = false;
        std::vector<float> low, high;
        float loudest = 0.0f;
        double grainSeconds = 0.0; // a Grain's: the seconds a grain at C4 takes through all of it (Pictures.h grainSecondsOf)

        [[nodiscard]] Peaks peaks(double from, double to, int columns) const
        {
            Peaks out;
            out.from = from;
            out.to = to;
            columns = juce::jlimit(1, mostColumns, columns);
            out.low.resize(static_cast<std::size_t>(columns));
            out.high.resize(static_cast<std::size_t>(columns));
            const double scale = loudest > 0.0f ? 1.0 / loudest : 1.0;
            for (int c = 0; c < columns; ++c)
            {
                const int a = juce::jlimit(0, count, static_cast<int>(std::floor((from + (to - from) * c / columns) * count)));
                const int b = juce::jlimit(a + 1, std::max(a + 1, count), static_cast<int>(std::ceil((from + (to - from) * (c + 1) / columns) * count)));
                float lo = 0.0f, hi = 0.0f;
                bool any = false;
                const auto take = [&](float l, float h)
                {
                    lo = any ? std::min(lo, l) : l;
                    hi = any ? std::max(hi, h) : h;
                    any = true;
                };
                if (b - a >= 2 * peakBlock) // wide: the blocks inside, the frames at the edges
                {
                    const int firstBlock = (a + peakBlock - 1) / peakBlock, lastBlock = b / peakBlock;
                    for (int f = a; f < std::min(b, firstBlock * peakBlock); ++f)
                        take(frames[f], frames[f]);
                    for (int k = firstBlock; k < lastBlock; ++k)
                        take(low[static_cast<std::size_t>(k)], high[static_cast<std::size_t>(k)]);
                    for (int f = std::max(a, lastBlock * peakBlock); f < b; ++f)
                        take(frames[f], frames[f]);
                }
                else
                    for (int f = a; f < std::min(b, count); ++f)
                        take(frames[f], frames[f]);
                out.low[static_cast<std::size_t>(c)] = static_cast<float>(juce::jlimit(-1.0, 1.0, lo * scale));
                out.high[static_cast<std::size_t>(c)] = static_cast<float>(juce::jlimit(-1.0, 1.0, hi * scale));
            }
            return out;
        }
    };

    /** A zooming picture's span shown, the columns it is shown in, and its peaks worked out for them (from the
        recording they were worked out from). */
    struct Editing::Shown
    {
        double from = 0.0, to = 1.0;
        int columns = 0;
        std::shared_ptr<const Recording> recording;
        std::optional<Peaks> wave, overview;
    };

    /** A Sample's selection: where its drag began and its ends (0 to 1 of the recording as the picture shows it, not
        mirrored), whether the drag is on, and the recording it was made on (another one drops it, as the old screen
        dropped it at a new file or sample). */
    struct Editing::Chosen
    {
        double anchor = 0.0, from = 0.0, to = 0.0;
        bool dragging = false;
        std::shared_ptr<const Recording> recording;
    };

    /** A drag on: its picture and handle, where the handle is (the pointer, Shift's slowing in), the pointer last, Shift,
        Alt; the envelope's scale held; Resonance's or a band's gain at the press and the press's height; the bar set last. */
    struct Editing::Held
    {
        juce::String key, handle, kind;
        juce::Point<float> at, last;
        bool fine = false, free = false;
        EnvelopeFrame frame;
        float startValue = 0.0f, startY = 0.0f;
        float startX = 0.0f;                     // where a band's drag began (0 to 1 of the box)
        double startFrom = 0.0, startTo = 0.0;   // a loop band's ends at the press (settings, 0 to 1 of the recording)
        int lastBar = -1;
        float lastLevel = 0.0f;
    };

    Editing::Editing(SynthAudioProcessor& s, Hand h) : synth(s), hand(std::move(h)) {}
    Editing::~Editing() = default;

    namespace
    {
        Eq::Settings eqNow(SynthAudioProcessor& synth, const std::vector<juce::String>& ids);

        /** A band's point on the EQ's card picture, 0 to 1 down (Pictures.cpp eqResponse's ring: on the response where
            its type has a gain, else at Output). */
        float eqCardYOf(const Eq::Settings& s, const Eq::Band& band)
        {
            return screens::eqCardY(Eq::hasGain(band.type) ? Eq::totalDb(s, band.hz) : s.outputDb);
        }
    }

    Editing::Target Editing::targetOf(const juce::String& key) const
    {
        constexpr const char* largeEnd = ".large";
        const bool large = key.endsWith(largeEnd);
        Target t;
        t.card = large ? key.dropLastCharacters(static_cast<int>(std::strlen(largeEnd))) : key;
        const auto letter = t.card.substring(0, 2), rest = t.card.substring(2);
        const bool layered = letter == "pA" || letter == "pB";
        t.layer = letter == "pB" ? 1 : 0;
        if (layered && rest.startsWith(".mod."))
        {
            namespace src = coolsynth::ui::sources;
            if (const auto* s = src::find(rest.fromFirstOccurrenceOf(".mod.", false, false)); s != nullptr && (s->kind == src::Kind::lfo || s->kind == src::Kind::globalLfo))
            {
                // an LFO's card opens its drawn shape's large picture
                t.opens = ! large;
                if (large)
                {
                    t.kind = Target::Kind::lfo;
                    t.name = s->name;
                    t.prefix = pv::lfoParameterId(t.layer == 1 ? pv::Part::b : pv::Part::a, src::lfoName(*s), "shape").upToLastOccurrenceOf(".", false, false);
                }
                return t;
            }
            if (rest != ".mod.step")
                return t; // the other modulators' pictures take no editing
            if (! large)
            {
                t.kind = Target::Kind::steps;
                for (int i = 1; i <= 16; ++i)
                    t.ids.push_back(pv::stepParameterId(t.layer == 1 ? pv::Part::b : pv::Part::a, "s" + juce::String(i)));
            }
            return t;
        }
        if (layered && rest == ".layer.output" && ! large)
        {
            // the Layer lane's Output picture: its dot (outputPicture), the layer's level and pan
            const auto part = t.layer == 1 ? pv::Part::b : pv::Part::a;
            t.kind = Target::Kind::output;
            t.ids = { pv::mixParameterId(part, "pan"), pv::mixParameterId(part, "level") };
            return t;
        }
        const auto view = layered && (rest == ".amp" || rest == ".eg") ? envelopeCardView(t.layer, rest == ".amp") : slotCardOf(synth, t.card);
        if (view.empty)
            return t;
        const auto plan = cardScreen::planOf(view);
        if (plan.drawing == cardScreen::Drawing::envelope)
        {
            t.opens = ! large;
            if (large)
            {
                t.kind = Target::Kind::envelope;
                t.ids = plan.ids;
                t.name = pv::envelopeName(plan.envelopeIndex + 1);
            }
        }
        else if (plan.drawing == cardScreen::Drawing::filter && ! large && plan.ids.size() >= 2)
        {
            t.kind = Target::Kind::filter;
            t.ids = { plan.ids[0], plan.ids[1] };
        }
        else if (view.typeName == "EQ")
        {
            t.name = names::nameOf(synth.getValueTreeState(), t.card, false);
            for (int i = 1; i <= sv3::eqParameter::output + 1; ++i)
                t.ids.push_back(t.card + ".p" + juce::String(i));
            // the card's small picture has its bands as handles and opens the large view: the page edits it in place
            // while its handles lie handleGap apart or more at the size it draws it, else a click opens the large view
            // (the drawing edit-eq-step-2026-12-23; v0.35.1's editable(), measured on the picture as drawn)
            t.opens = ! large;
            t.kind = Target::Kind::eq;
            t.small = ! large;
        }
        else if (view.typeName == "Sample" && layered && rest.startsWith(".g"))
        {
            t.opens = ! large;
            if (large)
            {
                using P = sv3::SampleGenerator::Param;
                t.kind = Target::Kind::sample;
                t.name = names::nameOf(synth.getValueTreeState(), t.card, false);
                t.slot = rest.substring(2).getIntValue();
                const auto p = [&t](int param) { return t.card + ".p" + juce::String(param + 1); };
                t.ids = { p(P::start), t.card + ".end", p(P::loopStart), p(P::loopEnd), p(P::fade), p(P::loop), p(P::reverse), p(P::sample), p(P::style) };
            }
        }
        else if (view.typeName == "Grain" && layered && rest.startsWith(".g"))
        {
            t.opens = ! large;
            if (large)
            {
                using P = sv3::GrainGenerator::Param;
                t.kind = Target::Kind::grain;
                t.name = names::nameOf(synth.getValueTreeState(), t.card, false);
                t.slot = rest.substring(2).getIntValue();
                const auto p = [&t](int param) { return t.card + ".p" + juce::String(param + 1); };
                t.ids = { p(P::position), p(P::size), p(P::sample) };
            }
        }
        return t;
    }

    namespace
    {
        juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id)
        {
            return dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id));
        }

        float unitsOf(SynthAudioProcessor& synth, const juce::String& id)
        {
            auto* p = parameterOf(synth, id);
            return p != nullptr ? cardScreen::unitsOf(*p) : 0.0f;
        }

        /** The EQ's bands and Output as its slot's values have them (EqInsert's units). */
        Eq::Settings eqNow(SynthAudioProcessor& synth, const std::vector<juce::String>& ids)
        {
            Eq::Settings s;
            const auto u = [&](int index) { return static_cast<std::size_t>(index) < ids.size() ? unitsOf(synth, ids[static_cast<std::size_t>(index)]) : 0.0f; };
            for (int b = 0; b < Eq::bandCount; ++b)
            {
                auto& band = s.bands[static_cast<std::size_t>(b)];
                band.type = juce::jlimit(0, Eq::typeCount - 1, juce::roundToInt(u(sv3::eqParameter::type(b))));
                band.hz = u(sv3::eqParameter::freq(b));
                band.gainDb = u(sv3::eqParameter::gain(b));
                band.q = u(sv3::eqParameter::width(b));
            }
            s.outputDb = u(sv3::eqParameter::output);
            return s;
        }

        int numberAfter(const juce::String& name, const juce::String& word)
        {
            return name.startsWith(word) ? name.substring(word.length()).getIntValue() : 0;
        }
    }

    screens::Envelope Editing::envelopeNow(const Target& t) const
    {
        namespace cs = cardScreen;
        cs::Plan plan;
        plan.ids = t.ids;
        return cs::envelopeOf(cs::valuesOf(synth.getValueTreeState(), plan));
    }

    float Editing::unitsNow(const juce::String& id) const { return unitsOf(synth, id); }

    void Editing::setUnits(const juce::String& id, float units)
    {
        if (auto* p = parameterOf(synth, id))
            touch(id, cardScreen::placeOfUnits(*p, units));
    }

    // ---- the drawn LFO's settings ------------------------------------------------------------------------------------------

    sv3::LfoDrawnShape Editing::drawnNow(const Target& t) const
    {
        // as the engine reads them (Modulators.cpp settingsOf)
        const auto u = [&](const juce::String& field) { return unitsNow(t.prefix + "." + field); };
        sv3::LfoDrawnShape d;
        d.points = juce::roundToInt(u("points"));
        d.smooth = u("smooth");
        for (int i = 0; i < sv3::LfoDrawnShape::mostPoints; ++i)
        {
            const juce::String k(i + 1);
            d.x[static_cast<std::size_t>(i)] = u("point" + k + "X");
            d.level[static_cast<std::size_t>(i)] = u("point" + k + "Level");
            if (i + 1 < sv3::LfoDrawnShape::mostPoints)
            {
                d.bend[static_cast<std::size_t>(i)] = u("line" + k + "Bend");
                d.step[static_cast<std::size_t>(i)] = u("line" + k + "Step") >= 0.5f;
            }
        }
        sv3::prepareDrawn(d);
        return d;
    }

    bool Editing::isDrawn(const Target& t) const
    {
        return juce::roundToInt(unitsNow(t.prefix + ".shape")) == static_cast<int>(sv3::LfoShape::drawn);
    }

    int Editing::gridOf(const Target& t) const
    {
        const int g = synth.lfoGrid(t.prefix);
        return g > 0 ? juce::jlimit(1, mostGrid, g) : startGrid;
    }

    void Editing::writeShape(const Target& t, const Drawn& d)
    {
        // Shape to Drawn, then every point and line (the ones past the last at their starts, as the engine leaves them)
        const auto id = [&t](const juce::String& field) { return t.prefix + "." + field; };
        setUnits(id("shape"), static_cast<float>(static_cast<int>(sv3::LfoShape::drawn)));
        const auto s = shapeOf(d, unitsNow(id("smooth")));
        const sv3::LfoDrawnShape unused;
        setUnits(id("points"), static_cast<float>(s.points));
        for (int i = 0; i < sv3::LfoDrawnShape::mostPoints; ++i)
        {
            const auto at = static_cast<std::size_t>(i);
            const juce::String k(i + 1);
            const bool used = i < s.points;
            setUnits(id("point" + k + "X"), used ? s.x[at] : unused.x.back());
            setUnits(id("point" + k + "Level"), used ? s.level[at] : unused.level.back());
            if (i + 1 < sv3::LfoDrawnShape::mostPoints)
            {
                const bool line = i + 1 < s.points;
                setUnits(id("line" + k + "Bend"), line ? s.bend[at] : 0.0f);
                setUnits(id("line" + k + "Step"), line && s.step[at] ? 1.0f : 0.0f);
            }
        }
    }

    // ---- a Sample's recording ------------------------------------------------------------------------------------------------

    std::shared_ptr<const Editing::Recording> Editing::recordingOf(const Target& t) const
    {
        // what the slot plays: the player's file, a library instrument's style, or the factory's own (SampleRack.cpp's
        // order); a file or an instrument read on the screens' worker, none until it is
        // A Grain plays the factory's made samples and the player's files only, a file's first minute (the grains' own
        // read, its length in Read::grainLength): the recording shown is what its grains read
        const bool grain = t.kind == Target::Kind::grain;
        const auto file = synth.getUserFile(t.layer, t.slot);
        const int sample = juce::roundToInt(unitsNow(t.ids[grain ? static_cast<std::size_t>(grainSampleField) : static_cast<std::size_t>(sampleField)]));
        const int style = grain ? 0 : juce::roundToInt(unitsNow(t.ids[styleField]));
        const bool instrument = ! grain && sample >= sv3::SampleBank::sampleCount;
        const auto key = juce::String(grain ? "grain:" : "") + (file.isNotEmpty() ? "file:" + file
                                                                : instrument ? "style:" + juce::String(sample) + ":" + juce::String(style)
                                                                             : "made:" + juce::String(sample));
        if (const auto kept = recordings.find(key); kept != recordings.end())
            return kept->second;
        auto r = std::make_shared<Recording>();
        if (file.isNotEmpty() || instrument)
        {
            if (reads == nullptr)
                reads = screens::keepReads();
            r->read = file.isNotEmpty() ? screens::userFileRead(file) : screens::instrumentRead(sample - sv3::SampleBank::sampleCount, style);
            if (r->read == nullptr || r->read->wave.empty())
                return nullptr; // still reading (asked again), or nothing to show
            r->frames = r->read->wave.data();
            r->count = static_cast<int>(r->read->wave.size());
            r->rate = r->read->rate;
            if (grain)
            {
                if (r->read->grainSeconds <= 0.0)
                    return nullptr; // no grains read from it: nothing a Grain plays
                r->grainSeconds = r->read->grainSeconds;
                if (r->read->grainLength > 0.0)
                    r->count = std::min(r->count, static_cast<int>(std::ceil(r->read->grainLength * r->rate)));
            }
        }
        else
        {
            r->generated = true;
            r->frames = sv3::SampleBank::instance().data(juce::jlimit(0, sv3::SampleBank::sampleCount - 1, sample), 0);
            r->count = sv3::SampleBank::length;
            r->rate = sv3::SampleBank::sourceRate;
            r->grainSeconds = screens::grainSecondsOf(sv3::SampleBank::length, sv3::SampleBank::sourceRate, sv3::SampleBank::rootHz);
        }
        if (r->frames == nullptr || r->count <= 0)
            return nullptr;
        const int blocks = (r->count + peakBlock - 1) / peakBlock;
        r->low.assign(static_cast<std::size_t>(blocks), 0.0f);
        r->high.assign(static_cast<std::size_t>(blocks), 0.0f);
        for (int b = 0; b < blocks; ++b)
        {
            const auto [lo, hi] = std::minmax_element(r->frames + b * peakBlock, r->frames + std::min(r->count, (b + 1) * peakBlock));
            r->low[static_cast<std::size_t>(b)] = *lo;
            r->high[static_cast<std::size_t>(b)] = *hi;
            r->loudest = std::max({ r->loudest, std::abs(*lo), std::abs(*hi) });
        }
        recordings[key] = r;
        return r;
    }

    double Editing::snapped(const Target& t, const Recording& r, double place) const
    {
        // the zero crossing nearest, within a few columns' frames as shown (at least snapLeastFrames)
        const auto s = shown.find(t.card + ".large");
        const bool known = s != shown.end() && s->second->columns > 0;
        const double framesPerColumn = known ? (s->second->to - s->second->from) * r.count / s->second->columns : 0.0;
        const int within = std::max(snapLeastFrames, static_cast<int>(std::ceil(snapColumns * framesPerColumn)));
        return zeroCrossingNear(r.frames, r.count, static_cast<int>(std::lround(place * r.count)), within) / static_cast<double>(r.count);
    }

    std::optional<std::pair<double, double>> Editing::selectionOf(const juce::String& key, const Target& t) const
    {
        const auto c = chosen.find(key);
        if (c == chosen.end() || t.kind != Target::Kind::sample || shown.count(key) == 0 || recordingOf(t) != c->second->recording)
            return std::nullopt;
        return std::pair { c->second->from, c->second->to };
    }

    std::vector<Handle> Editing::handlesOf(const juce::String& key, const juce::Path& cardLine) const
    {
        const auto t = targetOf(key);
        std::vector<Handle> out;
        const auto id = [&t](std::size_t i) { return i < t.ids.size() ? t.ids[i] : juce::String(); };
        switch (t.kind)
        {
            case Target::Kind::envelope:
            {
                const auto e = envelopeNow(t);
                const auto l = layOutEnvelope(e, held != nullptr && held->key == key ? held->frame : fitEnvelope(e));
                const std::array<juce::StringArray, 3> moves { juce::StringArray { id(attackField) }, juce::StringArray { id(decayField), id(sustainField) },
                                                               juce::StringArray { id(releaseField) } };
                const std::array<const char*, 3> axes { "x", "xy", "x" };
                for (std::size_t i = 0; i < 3; ++i)
                    out.push_back({ envelopePoints[i], l.points[i].x, l.points[i].y, axes[i], "point", moves[i], moves[i].size() });
                for (std::size_t i = 0; i < 3; ++i)
                    out.push_back({ envelopeBends[i], l.bends[i].x, l.bends[i].y, "y", "bend", { id(attackCurveField + i) }, 1 });
                break;
            }
            case Target::Kind::filter:
            {
                // on the card's own line at the cutoff's corner, kept on the line's ends
                auto* cutoff = parameterOf(synth, id(0));
                float x = screens::cornerOf(cutoff != nullptr ? cutoff->getValue() : 0.0f), y = screens::boxHeight * 0.5f;
                if (const auto bounds = cardLine.getBounds(); ! bounds.isEmpty())
                {
                    x = juce::jlimit(bounds.getX(), bounds.getRight(), x);
                    y = lineYAt(cardLine, x).value_or(bounds.getCentreY());
                }
                out.push_back({ "cutoff", x / screens::boxWidth, y / screens::boxHeight, "xy", "point", { id(0), id(1) }, 2 });
                break;
            }
            case Target::Kind::eq:
            {
                // a numbered point per band on the curve: Freq sideways, Gain up and down where its type has one
                const auto s = eqNow(synth, t.ids);
                for (int b = 0; b < Eq::bandCount; ++b)
                {
                    const auto& band = s.bands[static_cast<std::size_t>(b)];
                    const bool gained = Eq::hasGain(band.type);
                    // on the card's small picture at its ring (eqResponse), in the large view on its curve
                    Handle h { "band" + juce::String(b + 1), t.small ? screens::eqCardX(band.hz) : hzX(band.hz),
                               t.small ? eqCardYOf(s, band) : dbY(Eq::totalDb(s, band.hz)), gained ? "xy" : "x", "point" };
                    h.ids.add(id(static_cast<std::size_t>(sv3::eqParameter::freq(b))));
                    if (gained)
                        h.ids.add(id(static_cast<std::size_t>(sv3::eqParameter::gain(b))));
                    h.moves = h.ids.size();
                    h.ids.add(id(static_cast<std::size_t>(sv3::eqParameter::width(b))));
                    h.ids.add(id(static_cast<std::size_t>(sv3::eqParameter::type(b))));
                    h.label = juce::String(b + 1);
                    h.wheel = "Width";
                    out.push_back(h);
                }
                break;
            }
            case Target::Kind::steps:
            {
                // the steps played as bars on the middle line of the modulator's picture (sources::shapeOf)
                namespace src = coolsynth::ui::sources;
                const auto settings = src::settingsOf(synth.getValueTreeState(), *src::find("step"), t.layer);
                const int count = juce::jlimit(1, 16, settings.stepLength);
                for (int i = 0; i < count; ++i)
                {
                    const float left = src::stepX(i, count, screens::boxWidth), right = src::stepX(i + 1, count, screens::boxWidth);
                    Handle h { "s" + juce::String(i + 1), (left + right) * 0.5f / screens::boxWidth, src::stepY(settings.steps[static_cast<std::size_t>(i)]) / src::pictureHeight,
                               "y", "bar", { id(static_cast<std::size_t>(i)) }, 1 };
                    h.w = (right - left) / screens::boxWidth;
                    h.base = src::pictureMiddle / src::pictureHeight;
                    out.push_back(h);
                }
                break;
            }
            case Target::Kind::lfo:
            {
                if (! isDrawn(t))
                    break; // nothing drawn yet: the starting shapes and a double-click (largeOf's words)
                const auto s = drawnNow(t);
                const int grid = gridOf(t);
                const auto stepWords = [grid](float x)
                {
                    const float steps = x * static_cast<float>(grid);
                    const bool whole = std::abs(steps - std::round(steps)) < 0.01f;
                    return "step " + (whole ? juce::String(juce::roundToInt(steps)) : juce::String(steps, 1)) + " of " + juce::String(grid);
                };
                if (stepsMode.count(key) > 0)
                {
                    // Steps: a bar a cell of the grid, at the shape's level in the cell's middle, from the middle line
                    for (int c = 0; c < grid; ++c)
                    {
                        const float mid = (static_cast<float>(c) + 0.5f) / static_cast<float>(grid);
                        const float level = sv3::drawnLevelAt(s, static_cast<double>(mid));
                        Handle h { "c" + juce::String(c + 1), mid, levelY(level), "y", "bar" };
                        h.w = 1.0f / static_cast<float>(grid);
                        h.base = levelY(0.5f);
                        h.says = "Step " + juce::String(c + 1) + " of " + juce::String(grid) + ": " + signedPercent(2.0f * level - 1.0f);
                        out.push_back(h);
                    }
                    break;
                }
                const auto d = drawnOf(s);
                for (int i = 0; i < d.points(); ++i)
                {
                    const auto at = static_cast<std::size_t>(i);
                    const bool end = i == 0 || i == d.points() - 1;
                    Handle h { "p" + juce::String(i + 1), d.x[at], levelY(d.level[at]), end ? "y" : "xy", "point" };
                    h.says = "Point " + juce::String(i + 1) + ": " + stepWords(d.x[at]) + ", " + signedPercent(2.0f * d.level[at] - 1.0f);
                    out.push_back(h);
                }
                for (int i = 0; i + 1 < d.points(); ++i)
                {
                    const auto at = static_cast<std::size_t>(i);
                    const float l0 = d.level[at], l1 = d.level[at + 1];
                    if (d.step[at] || std::abs(l1 - l0) < bentLeast)
                        continue; // a step or a flat line has nothing to bend
                    Handle h { "l" + juce::String(i + 1), (d.x[at] + d.x[at + 1]) * 0.5f, levelY(l0 + (l1 - l0) * shareAtMiddle(d.bend[at])), "y", "bend" };
                    h.says = "Line " + juce::String(i + 1) + " curve " + (d.bend[at] > 0.005f ? "+" : "") + juce::String(d.bend[at], 2);
                    out.push_back(h);
                }
                break;
            }
            case Target::Kind::sample:
            {
                const auto r = shown.count(key) > 0 ? recordingOf(t) : nullptr; // a picture not shown reads nothing
                if (r == nullptr)
                    break;
                // each flag at its place in the span shown (none outside it), Start and End at the top, the loop's at the
                // foot while the slot loops the factory's recording (one of the player's plays its own loop); mirrored
                // under Reverse, as the engine reads it from its end
                const auto [from, to] = spanOf(key);
                const bool mirrored = r->generated && unitsNow(t.ids[reverseField]) >= 0.5f;
                const bool loop = r->generated && unitsNow(t.ids[loopField]) >= 0.5f;
                const auto across = [&, from = from, to = to](double setting) { return static_cast<float>(((mirrored ? 1.0 - setting : setting) - from) / std::max(1.0e-9, to - from)); };
                const auto seconds = [&r](double setting) { return juce::String(setting * r->count / std::max(1.0, r->rate), 2) + " s"; };
                if (loop)
                {
                    // the band first, so the flags' tags lie over its ends; the part of it in the span shown
                    const double a = unitsNow(t.ids[loopStartField]), b = unitsNow(t.ids[loopEndField]);
                    const float x0 = juce::jlimit(0.0f, 1.0f, std::min(across(a), across(b))), x1 = juce::jlimit(0.0f, 1.0f, std::max(across(a), across(b)));
                    if (x1 > x0)
                    {
                        Handle h { loopBand, 0.5f * (x0 + x1), 1.0f, "x", "band", { t.ids[loopStartField], t.ids[loopEndField] }, 2 };
                        h.w = x1 - x0;
                        h.says = seconds(b - a) + " long";
                        out.push_back(h);
                    }
                }
                for (int f = startField; f <= loopEndField; ++f)
                {
                    if (f >= loopStartField && ! loop)
                        break;
                    const auto at = static_cast<std::size_t>(f);
                    const double setting = unitsNow(t.ids[at]);
                    const float x = across(setting);
                    if (x < 0.0f || x > 1.0f)
                        continue;
                    Handle h { sampleFlags[at], x, f < loopStartField ? 0.0f : 1.0f, "x", "flag", { t.ids[at] }, 1 };
                    h.label = sampleFlagWords[at];
                    h.side = (f == startField || f == loopStartField) != mirrored ? "right" : "left";
                    h.says = seconds(mirrored ? 1.0 - setting : setting);
                    out.push_back(h);
                }
                if (loop)
                {
                    // the crossfade's start: the engine fades over half the loop at Loop Fade 1
                    const double a = unitsNow(t.ids[loopStartField]), b = unitsNow(t.ids[loopEndField]);
                    const float x = across(b - 0.5 * (b - a) * unitsNow(t.ids[fadeField]));
                    if (x >= 0.0f && x <= 1.0f)
                        out.push_back({ fadeHandle, x, fadeHandleY, "x", "point", { t.ids[fadeField] }, 1 });
                }
                break;
            }
            case Target::Kind::grain:
            {
                const auto r = shown.count(key) > 0 ? recordingOf(t) : nullptr; // a picture not shown reads nothing
                if (r == nullptr)
                    break;
                // Position at the top, the grain's end at the foot (Size against the recording as a grain at C4 reads
                // it), each where it lies in the span shown
                const auto [from, to] = spanOf(key);
                const auto across = [from = from, to = to](double place) { return static_cast<float>((place - from) / std::max(1.0e-9, to - from)); };
                const auto seconds = [&r](double place) { return juce::String(place * r->count / std::max(1.0, r->rate), 2) + " s"; };
                const double position = unitsNow(t.ids[grainPositionField]);
                const double end = position + unitsNow(t.ids[grainSizeField]) / 1000.0 / r->grainSeconds;
                if (const float x = across(position); x >= 0.0f && x <= 1.0f)
                {
                    Handle h { grainPositionFlag, x, 0.0f, "x", "flag", { t.ids[grainPositionField] }, 1 };
                    h.label = "Position";
                    h.side = "right";
                    h.says = seconds(position);
                    out.push_back(h);
                }
                if (const float x = across(end); x >= 0.0f && x <= 1.0f)
                {
                    Handle h { grainSizeFlag, x, 1.0f, "x", "flag", { t.ids[grainSizeField] }, 1 };
                    h.label = "Size";
                    h.side = "left";
                    out.push_back(h);
                }
                break;
            }
            case Target::Kind::output:
            {
                // on the pan's line where the pan has it; the level moves by the height dragged
                const auto& o = outputPicture;
                auto* pan = parameterOf(synth, id(0));
                const float x = o.panFrom + (o.panTo - o.panFrom) * (pan != nullptr ? pan->getValue() : 0.5f);
                out.push_back({ "dot", x, o.panY, "xy", "point", { id(0), id(1) }, 2, {}, {}, 0.0f, 1.0f,
                                "Pan sideways, Level up and down" });
                break;
            }
            case Target::Kind::none: break;
        }
        return out;
    }

    std::pair<double, double> Editing::spanOf(const juce::String& key) const
    {
        const auto s = shown.find(key);
        return s != shown.end() ? std::pair { s->second->from, s->second->to } : std::pair { 0.0, 1.0 };
    }

    juce::String Editing::opensOf(const juce::String& key) const
    {
        return targetOf(key).opens ? key + ".large" : juce::String();
    }

    std::optional<Large> Editing::largeOf(const juce::String& key) const
    {
        const auto t = targetOf(key);
        Large out;
        out.name = t.name;
        out.card = t.card;
        if (t.kind == Target::Kind::envelope)
        {
            const auto e = envelopeNow(t);
            const auto f = held != nullptr && held->key == key ? held->frame : fitEnvelope(e);
            const auto l = layOutEnvelope(e, f);
            out.line = l.line;
            out.fill = true;
            // the time ruler: from the note's start to the decay's end, then the release's times from the note-off line
            const double step = rulerStep(1.0 / f.perSecond), k = f.perSecond;
            constexpr double near = 1.0e-9;
            for (double s = 0.0; s * k <= static_cast<double>(l.decayEnd) + near; s += step)
                out.x.push_back({ static_cast<float>(s * k), timeWords(s) });
            for (double s = step; static_cast<double>(l.noteOff) + s * k <= 1.0 + near; s += step)
                out.x.push_back({ l.noteOff + static_cast<float>(s * k), "+" + timeWords(s) });
            out.x.push_back({ l.noteOff, "Note off", true });
            for (const float level : { 1.0f, 0.5f, 0.0f })
                out.y.push_back({ levelY(level), percentWords(level), level == 0.0f });
            return out;
        }
        if (t.kind == Target::Kind::eq)
        {
            const auto s = eqNow(synth, t.ids);
            for (int i = 0; i <= eqPieces; ++i)
            {
                const float x = static_cast<float>(i) / static_cast<float>(eqPieces);
                const juce::Point<float> at { x, juce::jlimit(0.0f, 1.0f, dbY(Eq::totalDb(s, hzAt(x)))) };
                if (i == 0)
                    out.line.startNewSubPath(at);
                else
                    out.line.lineTo(at);
            }
            // the frequency ruler: 1, 2 and 5 of every decade inside the picture, the decades worded; the gain ruler
            for (double decade = 1.0; decade < Eq::maxHz; decade *= 10.0)
                for (const double m : { 1.0, 2.0, 5.0 })
                    if (const double hz = m * decade; hz > Eq::minHz && hz < Eq::maxHz)
                        out.x.push_back({ hzX(hz), m == 1.0 ? hzWords(hz) : juce::String() });
            for (int db = -static_cast<int>(Eq::mostGainDb) + gainRulerDb; db < static_cast<int>(Eq::mostGainDb); db += gainRulerDb)
                out.y.push_back({ dbY(db), db == 0 ? juce::String("0 dB") : (db > 0 ? juce::String("+") : juce::String(juce::CharPointer_UTF8("\xe2\x88\x92"))) + juce::String(std::abs(db)),
                                  db == 0 });
            return out;
        }
        if (t.kind == Target::Kind::lfo)
        {
            const int grid = gridOf(t);
            const bool drawn = isDrawn(t), steps = stepsMode.count(key) > 0;
            out.adds = ! steps;
            if (drawn)
                out.line = drawnLine(drawnNow(t));
            else
                out.words = "Not drawn: pick a starting shape above, or double-click to add a point";
            // the grid's lines, numbered by the steps from the cycle's start; the levels +1, 0 and -1
            for (int i = 0; i <= grid; ++i)
                out.x.push_back({ static_cast<float>(i) / static_cast<float>(grid), juce::String(i), i == 0 || i == grid });
            out.y.push_back({ levelY(1.0f), "+1" });
            out.y.push_back({ levelY(0.5f), "0", true });
            out.y.push_back({ levelY(0.0f), juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) + "1" });
            for (const auto& name : startingShapes())
                out.buttons.push_back({ name.upToFirstOccurrenceOf(" ", false, false).toLowerCase(), name, "press", false, 0, 0, 0,
                                        name + ": the shape drawn from it, Shape to Drawn" });
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            Button stepsButton { "steps", "Steps", "toggle", steps };
            stepsButton.says = steps ? "Steps: on, a drag across the grid's cells draws steps" + dot + "click: off"
                                     : "Steps: off" + dot + "click: a drag across the grid's cells draws steps";
            out.buttons.push_back(stepsButton);
            out.buttons.push_back({ "grid", "Grid", "count", false, grid, 1, mostGrid,
                                    "Grid: " + juce::String(grid) + " steps a cycle, the points snap to its lines" + dot + "Alt: off the grid" });
            return out;
        }
        if (t.recorded())
        {
            const auto r = shown.count(key) > 0 ? recordingOf(t) : nullptr; // a picture not shown reads nothing
            const bool snap = snapOff.count(key) == 0;
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            if (t.kind == Target::Kind::sample) // a Grain's flags need no zero crossing: its grains fade in and out
                out.buttons.push_back({ "snap", "Snap to zero", "toggle", snap, 0, 0, 0,
                                        snap ? "Snap to zero: on, a flag lands on the zero crossing nearest" + dot + "Alt: off" + dot + "click: off"
                                             : "Snap to zero: off" + dot + "click: on, a flag lands on the zero crossing nearest" });
            if (t.kind == Target::Kind::sample)
            {
                // the selection's buttons (v0.35.1's bar over it, its words): dim without one; Set loop dim where the
                // recording plays its own loop (one of the player's, an instrument's), as the old screen had it
                const auto sel = selectionOf(key, t);
                const bool none = ! sel.has_value() || sel->second <= sel->first;
                const bool ownLoop = r != nullptr && ! r->generated;
                const juce::String first = "drag across the wave to select a piece first";
                const juce::String ends = snap ? ", each on the zero crossing nearest" : "";
                Button setBoth { setStartEndButton, "Set start and end", "press", false, 0, 0, 0,
                                 "Set start and end" + dot + (none ? first : "click: Start and End to the selection's ends" + ends) };
                Button setLoop { setLoopButton, "Set loop", "press", false, 0, 0, 0,
                                 "Set loop" + dot + (ownLoop ? juce::String("dim: the recording plays its own loop")
                                                             : none ? first : "click: Loop Start and Loop End to the selection's ends" + ends + "; Loop turns on") };
                Button zoomTo { zoomToSelectionButton, "Zoom to selection", "press", false, 0, 0, 0,
                                "Zoom to selection" + dot + (none ? first : juce::String("click: the view to the selection")) };
                setBoth.dim = none;
                setLoop.dim = none || ownLoop;
                zoomTo.dim = none;
                out.buttons.insert(out.buttons.end(), { setBoth, setLoop, zoomTo });
            }
            // it zooms: the page shows a span of it (picture.view), its shortest and its seconds once it is read
            Zoom z;
            z.notch = zoomNotch;
            z.scroll = scrollNotch;
            out.zoom = z;
            if (r == nullptr)
            {
                if (shown.count(key) > 0)
                    out.words = "Reading the recording";
                return out;
            }
            const auto [from, to] = spanOf(key);
            const double seconds = r->count / std::max(1.0, r->rate);
            out.zoom->least = std::min(1.0, leastFramesShown / r->count);
            out.zoom->seconds = seconds;
            // the time ruler over the span shown; the level's middle line; the loop tinted
            const double shownSeconds = (to - from) * seconds, step = rulerStep(shownSeconds);
            for (double s = std::ceil(from * seconds / step) * step; s <= to * seconds + 1.0e-9; s += step)
                out.x.push_back({ static_cast<float>((s / seconds - from) / std::max(1.0e-9, to - from)), timeWords(s) });
            out.y.push_back({ 0.5f, juce::String(), true });
            if (t.kind == Target::Kind::sample && r->generated && unitsNow(t.ids[loopField]) >= 0.5f)
            {
                const bool mirrored = unitsNow(t.ids[reverseField]) >= 0.5f;
                double a = unitsNow(t.ids[loopStartField]), b = unitsNow(t.ids[loopEndField]);
                if (mirrored)
                    std::tie(a, b) = std::pair { 1.0 - b, 1.0 - a };
                const auto across = [&, from = from, to = to](double v) { return static_cast<float>(juce::jlimit(0.0, 1.0, (v - from) / std::max(1.0e-9, to - from))); };
                if (across(b) > across(a))
                    out.spans.push_back({ across(a), across(b) });
            }
            if (t.kind == Target::Kind::sample)
            {
                // a drag across the wave selects; the selection across the span shown, its times and length in words
                out.selects = true;
                if (const auto sel = selectionOf(key, t))
                {
                    const auto across = [from = from, to = to](double v) { return static_cast<float>((v - from) / std::max(1.0e-9, to - from)); };
                    const auto time = [seconds](double share)
                    {
                        constexpr double longTime = 10.0; // the old screen's: two decimals under ten seconds, one from there
                        const double s = share * seconds;
                        return juce::String(s, s < longTime ? 2 : 1) + " s";
                    };
                    out.selection = Selection { across(sel->first), across(sel->second),
                                                "Selection " + time(sel->first) + " to " + time(sel->second) + dot + time(sel->second - sel->first) };
                }
                if (const auto a = asked.find(key); a != asked.end())
                {
                    out.zoom->askFrom = a->second.first.first;
                    out.zoom->askTo = a->second.first.second;
                    out.zoom->asked = a->second.second;
                }
            }
            return out;
        }
        return std::nullopt;
    }

    // ---- the mouse's work -----------------------------------------------------------------------------------------------

    void Editing::touch(const juce::String& id, float normalised)
    {
        auto* p = parameterOf(synth, id);
        if (p == nullptr)
            return;
        normalised = juce::jlimit(0.0f, 1.0f, normalised);
        if (std::abs(p->getValue() - normalised) < 1.0e-7f && touched.count(id) == 0)
            return;
        if (touched.insert(id).second)
            hand.begin(id);
        hand.move(id, normalised);
    }

    void Editing::endTouches()
    {
        for (const auto& id : touched)
            hand.end(id);
        touched.clear();
    }

    void Editing::letGo()
    {
        endTouches();
        held.reset();
    }

    void Editing::place(const Target& t, const juce::String& handle, juce::Point<float> at)
    {
        const auto id = [&t](std::size_t i) { return i < t.ids.size() ? t.ids[i] : juce::String(); };
        const auto units = [this](const juce::String& setting, float value)
        {
            auto* p = parameterOf(synth, setting);
            if (p != nullptr)
                touch(setting, cardScreen::placeOfUnits(*p, value));
        };
        switch (t.kind)
        {
            case Target::Kind::envelope:
            {
                // the scale held: the point stays under the pointer (the old panel's EnvelopeEditor::dragTo)
                const auto e = envelopeNow(t);
                const auto& f = held->frame;
                at.y = juce::jlimit(0.0f, 1.0f, at.y);
                at.x = juce::jlimit(0.0f, 1.0f + beyondRight, at.x);
                for (std::size_t stage = 0; stage < 3; ++stage)
                    if (handle == envelopeBends[stage])
                        units(id(attackCurveField + stage), curveAt(static_cast<int>(stage), at.y, e));
                if (handle == envelopePoints[0])
                    units(id(attackField), 1000.0f * attackAt(at.x, e, f));
                else if (handle == envelopePoints[1])
                {
                    units(id(decayField), 1000.0f * decayAt(at.x, e, f));
                    units(id(sustainField), sustainAt(at.y));
                }
                else if (handle == envelopePoints[2])
                    units(id(releaseField), 1000.0f * releaseAt(at.x, e, f));
                break;
            }
            case Target::Kind::filter:
                // sideways the cutoff's place at the corner; Resonance from where it was, by the height dragged
                touch(id(0), juce::jlimit(0.0f, 1.0f, screens::placeAt(at.x * screens::boxWidth)));
                touch(id(1), resonanceFor(held->startValue, held->startY - at.y, 1.0f));
                break;
            case Target::Kind::output:
            {
                // sideways the pan's place along its line; the level from where it was, the bar's height its whole range
                const auto& o = outputPicture;
                touch(id(0), juce::jlimit(0.0f, 1.0f, (at.x - o.panFrom) / (o.panTo - o.panFrom)));
                touch(id(1), resonanceFor(held->startValue, held->startY - at.y, o.barFoot - o.barTop));
                break;
            }
            case Target::Kind::eq:
            {
                const int b = numberAfter(handle, "band") - 1;
                if (b < 0 || b >= Eq::bandCount)
                    break;
                units(id(static_cast<std::size_t>(sv3::eqParameter::freq(b))), static_cast<float>(t.small ? screens::eqCardHzAt(at.x) : hzAt(at.x)));
                // the gain a unit of height moves: the card's picture's scale on it, the large view's on its own
                const float dbPerUnit = t.small ? screens::boxHeight * screens::eqCardDbPerUnit : 2.0f * Eq::mostGainDb;
                if (Eq::hasGain(eqNow(synth, t.ids).bands[static_cast<std::size_t>(b)].type))
                    units(id(static_cast<std::size_t>(sv3::eqParameter::gain(b))),
                          juce::jlimit(-Eq::mostGainDb, Eq::mostGainDb, held->startValue + (held->startY - at.y) * dbPerUnit));
                break;
            }
            case Target::Kind::steps:
            {
                // the bar set where the pointer is; the bars passed since the last one take the line between, so a quick
                // stroke leaves no gap (the old panel's StepEditor::dragOff)
                namespace src = coolsynth::ui::sources;
                const int i = numberAfter(handle, "s");
                const int count = juce::jlimit(1, 16, src::settingsOf(synth.getValueTreeState(), *src::find("step"), t.layer).stepLength);
                if (i < 1 || i > count)
                    break;
                const float v = src::stepLevelAt(at.y * src::pictureHeight);
                const int from = held->fine ? -1 : held->lastBar;
                if (from >= 1 && std::abs(i - from) > 1)
                    for (int j = from + (i > from ? 1 : -1); j != i; j += i > from ? 1 : -1)
                        units(id(static_cast<std::size_t>(j - 1)), held->lastLevel + (v - held->lastLevel) * static_cast<float>(j - from) / static_cast<float>(i - from));
                units(id(static_cast<std::size_t>(i - 1)), v);
                held->lastBar = i;
                held->lastLevel = v;
                break;
            }
            case Target::Kind::lfo:
            {
                // the shape changed as the old panel's LfoEditor changed it, then written whole (Shape to Drawn)
                auto d = drawnOf(drawnNow(t));
                const float level = juce::jlimit(0.0f, 1.0f, 1.0f - at.y);
                const int grid = gridOf(t);
                if (const int p = numberAfter(handle, "p"); p >= 1)
                    movePoint(d, p - 1, held->free ? juce::jlimit(0.0f, 1.0f, at.x) : snapToGrid(juce::jlimit(0.0f, 1.0f, at.x), grid), level);
                else if (const int l = numberAfter(handle, "l"); l >= 1)
                    bendLine(d, l - 1, level);
                else if (const int c = numberAfter(handle, "c"); c >= 1 && c <= grid)
                {
                    // the cell under the pointer held at its height; the cells passed since the last one too, so a quick
                    // stroke leaves no gap (the old panel's dragOff)
                    const int from = held->fine || held->lastBar < 1 ? c : held->lastBar;
                    for (int k = std::min(from, c); k <= std::max(from, c); ++k)
                        if (k == c || k != held->lastBar)
                        {
                            const float share = from == c ? 1.0f : static_cast<float>(k - from) / static_cast<float>(c - from);
                            (void) stepCell(d, grid, k - 1, from == c ? level : held->lastLevel + (level - held->lastLevel) * share);
                        }
                    held->lastBar = c;
                    held->lastLevel = level;
                }
                writeShape(t, d);
                break;
            }
            case Target::Kind::sample:
            {
                const auto r = recordingOf(t);
                if (r == nullptr)
                    break;
                // the pointer's place in the span shown, mirrored under Reverse; a flag on the zero crossing nearest
                // (Snap to zero, unless Alt), Start before End, the loop at least the engine's shortest
                const auto [from, to] = spanOf(held->key);
                const bool mirrored = r->generated && unitsNow(t.ids[reverseField]) >= 0.5f;
                const auto setting = [mirrored](double place) { return mirrored ? 1.0 - place : place; };
                const double place = juce::jlimit(0.0, 1.0, from + (to - from) * static_cast<double>(juce::jlimit(0.0f, 1.0f, at.x)));
                if (handle == fadeHandle)
                {
                    const double a = unitsNow(t.ids[loopStartField]), b = unitsNow(t.ids[loopEndField]), half = 0.5 * (b - a);
                    setUnits(t.ids[fadeField], half > 0.0 ? static_cast<float>(juce::jlimit(0.0, 1.0, (b - setting(place)) / half)) : 0.0f);
                    break;
                }
                const bool snap = snapOff.count(held->key) == 0 && ! held->free;
                if (handle == loopBand)
                {
                    // the loop moved whole by the way dragged, its length kept, inside the recording; its start on the
                    // zero crossing nearest with Snap (the old screen's loop band)
                    const double length = held->startTo - held->startFrom;
                    const double by = (to - from) * static_cast<double>(at.x - held->startX) * (mirrored ? -1.0 : 1.0);
                    double start = juce::jlimit(0.0, 1.0 - length, held->startFrom + by);
                    if (snap)
                        start = juce::jlimit(0.0, 1.0 - length, setting(snapped(t, *r, setting(start))));
                    setUnits(t.ids[loopStartField], static_cast<float>(start));
                    setUnits(t.ids[loopEndField], static_cast<float>(start + length));
                    break;
                }
                const double v = setting(snap ? snapped(t, *r, place) : place);
                const double least = leastApart(r->count), shortest = sv3::SampleGenerator::shortestLoopFrames / r->count;
                const auto u = [&](int field) { return static_cast<double>(unitsNow(t.ids[static_cast<std::size_t>(field)])); };
                const auto put = [&](int field, double low, double high) { setUnits(t.ids[static_cast<std::size_t>(field)], static_cast<float>(juce::jlimit(low, std::max(low, high), v))); };
                if (handle == sampleFlags[startField])
                    put(startField, 0.0, u(endField) - least);
                else if (handle == sampleFlags[endField])
                    put(endField, std::min(1.0, u(startField) + least), 1.0);
                else if (handle == sampleFlags[loopStartField])
                    put(loopStartField, 0.0, u(loopEndField) - shortest);
                else if (handle == sampleFlags[loopEndField])
                    put(loopEndField, std::min(1.0, u(loopStartField) + shortest), 1.0);
                break;
            }
            case Target::Kind::grain:
            {
                const auto r = recordingOf(t);
                if (r == nullptr)
                    break;
                // the pointer's place in the span shown: Position there, or the grain's end there (Size, within its range)
                const auto [from, to] = spanOf(held->key);
                const double place = juce::jlimit(0.0, 1.0, from + (to - from) * static_cast<double>(juce::jlimit(0.0f, 1.0f, at.x)));
                if (handle == grainPositionFlag)
                    setUnits(t.ids[grainPositionField], static_cast<float>(place));
                else if (handle == grainSizeFlag)
                    setUnits(t.ids[grainSizeField], static_cast<float>((place - unitsNow(t.ids[grainPositionField])) * r->grainSeconds * 1000.0));
                break;
            }
            case Target::Kind::none: break;
        }
    }

    juce::String Editing::drag(const juce::String& key, const juce::String& handle, float x, float y, bool fine, const juce::String& phase, bool free)
    {
        const auto t = targetOf(key);
        if (t.kind == Target::Kind::none)
            return "no picture to edit: " + key;
        if (! std::isfinite(x) || ! std::isfinite(y))
            return "x and y: 0 to 1 of the picture";
        const juce::Point<float> p { x, y };
        if (phase == "begin")
        {
            const auto hs = handlesOf(key);
            const auto h = std::find_if(hs.begin(), hs.end(), [&handle](const Handle& one) { return one.name == handle; });
            if (h == hs.end())
                return "no handle " + handle + " on " + key;
            letGo(); // a drag left on (its end lost) ends here
            if (t.kind == Target::Kind::sample)
                chosen.erase(key); // a flag or the fade's handle taken lets the selection go, as on the old screen
            held = std::make_unique<Held>();
            held->key = key;
            held->handle = h->name;
            held->kind = h->kind;
            // the page's begin is at the handle as served (grips.js; a bar's at the pointer): its moves move it from there
            held->at = held->last = p;
            held->fine = fine;
            held->free = free;
            held->startY = y;
            held->startX = x;
            if (h->kind == "band" && h->ids.size() >= 2)
            {
                held->startFrom = unitsNow(h->ids[0]);
                held->startTo = unitsNow(h->ids[1]);
            }
            if (t.kind == Target::Kind::envelope)
                held->frame = fitEnvelope(envelopeNow(t));
            else if (t.kind == Target::Kind::filter || t.kind == Target::Kind::output)
            {
                auto* moved = parameterOf(synth, t.ids[1]); // the Resonance; the Output's level
                held->startValue = moved != nullptr ? moved->getValue() : 0.0f;
            }
            else if (t.kind == Target::Kind::eq)
                if (const int b = numberAfter(h->name, "band") - 1; b >= 0 && b < Eq::bandCount)
                    held->startValue = eqNow(synth, t.ids).bands[static_cast<std::size_t>(b)].gainDb;
            if (h->kind == "bar") // a bar takes the press where it is; a point moves only as the pointer does
                place(t, h->name, p);
            return {};
        }
        if (held == nullptr || held->key != key)
            return "no drag on " + key;
        if (phase != "move" && phase != "end")
            return "phase: begin, move or end";
        held->at += (p - held->last) * (fine ? fineFactor : 1.0f);
        held->last = p;
        held->free = free;
        if (fine != held->fine)
        {
            held->fine = fine;
            held->lastBar = -1;
        }
        // across the bars the pointer's own bar, unless fine; else the handle pressed, slowed by Shift
        if (held->kind == "bar" && ! fine)
        {
            held->at = p;
            place(t, handle.isNotEmpty() ? handle : held->handle, p);
        }
        else
            place(t, held->handle, held->at);
        if (phase == "end")
            letGo(); // one undo step; the envelope's scale fitted again
        return {};
    }

    juce::String Editing::reset(const juce::String& key, const juce::String& handle)
    {
        const auto t = targetOf(key);
        const auto hs = handlesOf(key);
        const auto h = std::find_if(hs.begin(), hs.end(), [&handle](const Handle& one) { return one.name == handle; });
        if (h == hs.end())
            return "no handle " + handle + " on " + key;
        letGo();
        if (t.kind == Target::Kind::lfo)
        {
            // a point removed (the first and the last stay), a line straight, a step to the middle
            auto d = drawnOf(drawnNow(t));
            if (const int p = numberAfter(handle, "p"); p >= 1)
            {
                if (! removePoint(d, p - 1))
                    return "The first and the last point stay";
            }
            else if (const int l = numberAfter(handle, "l"); l >= 1 && l < d.points())
                d.bend[static_cast<std::size_t>(l - 1)] = 0.0f;
            else if (const int c = numberAfter(handle, "c"); c >= 1)
                (void) stepCell(d, gridOf(t), c - 1, 0.5f);
            writeShape(t, d);
            endTouches();
            return {};
        }
        const auto toZero = [this](const juce::String& id)
        {
            if (auto* p = parameterOf(synth, id))
                touch(id, cardScreen::placeOfUnits(*p, 0.0f));
        };
        const auto toDefault = [this](const juce::String& id)
        {
            if (touched.insert(id).second)
                hand.begin(id);
            hand.toDefault(id);
        };
        if (t.kind == Target::Kind::steps)
            toZero(h->ids[0]); // a bar to 0
        else if (t.kind == Target::Kind::eq)
        {
            // a band's gain to 0 dB at its own frequency; a cut's frequency back to its start
            if (h->moves > 1)
                toZero(h->ids[1]);
            else
                toDefault(h->ids[0]);
        }
        else
            for (int i = 0; i < h->moves; ++i)
                toDefault(h->ids[i]);
        endTouches();
        return {};
    }

    juce::String Editing::wheel(const juce::String& key, const juce::String& handle, float steps)
    {
        const auto t = targetOf(key);
        const int b = numberAfter(handle, "band") - 1;
        if (! std::isfinite(steps))
            return "steps: the wheel's notches, up narrower";
        if (t.kind != Target::Kind::eq || b < 0 || b >= Eq::bandCount)
            return "no wheel on " + handle + " of " + key;
        const auto id = t.ids[static_cast<std::size_t>(sv3::eqParameter::width(b))];
        auto* p = parameterOf(synth, id);
        if (p == nullptr)
            return "no wheel on " + handle + " of " + key;
        const float q = widthAfter(eqNow(synth, t.ids).bands[static_cast<std::size_t>(b)].q, steps);
        const float normalised = cardScreen::placeOfUnits(*p, q);
        if (held != nullptr)
            touch(id, normalised); // inside a drag, the drag's own undo step takes it
        else
            hand.step(id, normalised);
        return {};
    }

    juce::String Editing::add(const juce::String& key, float x, float y, bool free)
    {
        const auto t = targetOf(key);
        if (t.kind != Target::Kind::lfo || stepsMode.count(key) > 0)
            return "no point to add on " + key;
        if (! std::isfinite(x) || ! std::isfinite(y))
            return "x and y: 0 to 1 of the picture";
        letGo();
        auto d = isDrawn(t) ? drawnOf(drawnNow(t)) : startingShape("Triangle", 0);
        const float at = juce::jlimit(0.0f, 1.0f, x);
        if (addPoint(d, free ? at : snapToGrid(at, gridOf(t)), juce::jlimit(0.0f, 1.0f, 1.0f - y)) < 0)
            return d.points() >= sv3::LfoDrawnShape::mostPoints ? "The shape has its 17 points" : "Not on the first or the last point's place";
        writeShape(t, d);
        endTouches();
        return {};
    }

    juce::String Editing::press(const juce::String& key, const juce::String& button, std::optional<int> value)
    {
        const auto t = targetOf(key);
        if (t.kind == Target::Kind::lfo)
        {
            for (const auto& name : startingShapes())
                if (button == name.upToFirstOccurrenceOf(" ", false, false).toLowerCase())
                {
                    letGo();
                    writeShape(t, startingShape(name, randomSeed++));
                    endTouches();
                    return {};
                }
            if (button == "steps")
            {
                if (stepsMode.erase(key) == 0)
                    stepsMode.insert(key);
                return {};
            }
            if (button == "grid")
            {
                const int now = gridOf(t);
                synth.setLfoGrid(t.prefix, juce::jlimit(1, mostGrid, value.has_value() ? *value : now % mostGrid + 1));
                return {};
            }
        }
        else if (t.kind == Target::Kind::sample && button == "snap")
        {
            if (snapOff.erase(key) == 0)
                snapOff.insert(key);
            return {};
        }
        else if (t.kind == Target::Kind::sample && (button == setStartEndButton || button == setLoopButton || button == zoomToSelectionButton))
            return useSelection(key, t, button);
        return "no button " + button + " on " + key;
    }

    juce::String Editing::useSelection(const juce::String& key, const Target& t, const juce::String& button)
    {
        const auto sel = selectionOf(key, t);
        const auto r = recordingOf(t);
        if (! sel.has_value() || r == nullptr || sel->second <= sel->first)
            return "no selection: drag across the wave first";
        if (button == zoomToSelectionButton)
        {
            // the view only: the span the synth serves over at once, and asked of the page, which holds the span shown
            const auto s = shown.find(key);
            if (const auto why = view(key, sel->first, sel->second, s != shown.end() ? s->second->columns : 1); why.isNotEmpty())
                return why;
            asked[key] = { spanOf(key), ++askedCount };
            return {};
        }
        if (button == setLoopButton && ! r->generated)
            return "Set loop is dim: the recording plays its own loop";
        letGo();
        // each end on the zero crossing nearest with Snap to zero, mirrored under Reverse as the engine reads it; Start
        // before End and the loop at least the engine's shortest, as a flag's drag keeps them
        const bool snap = snapOff.count(key) == 0;
        const bool mirrored = r->generated && unitsNow(t.ids[reverseField]) >= 0.5f;
        const auto setting = [&](double place)
        {
            const double p = snap ? snapped(t, *r, place) : place;
            return mirrored ? 1.0 - p : p;
        };
        const double a = setting(sel->first), b = setting(sel->second);
        const auto put = [&](int field, double v) { setUnits(t.ids[static_cast<std::size_t>(field)], static_cast<float>(juce::jlimit(0.0, 1.0, v))); };
        if (button == setStartEndButton)
        {
            const double least = leastApart(r->count), low = std::min(std::min(a, b), 1.0 - least);
            put(startField, low);
            put(endField, std::max(std::max(a, b), low + least));
        }
        else
        {
            const double shortest = sv3::SampleGenerator::shortestLoopFrames / r->count, low = std::min(std::min(a, b), 1.0 - shortest);
            put(loopStartField, low);
            put(loopEndField, std::max(std::max(a, b), low + shortest));
            put(loopField, 1.0); // Loop turns on
        }
        endTouches(); // one undo step
        return {};
    }

    juce::String Editing::select(const juce::String& key, float x, float y, const juce::String& phase)
    {
        const auto t = targetOf(key);
        if (t.kind != Target::Kind::sample)
            return "no selection on " + key;
        if (phase == "clear")
        {
            chosen.erase(key);
            return {};
        }
        if (! std::isfinite(x) || ! std::isfinite(y))
            return "x and y: 0 to 1 of the picture";
        const auto r = shown.count(key) > 0 ? recordingOf(t) : nullptr;
        if (r == nullptr)
            return "no recording shown on " + key;
        const auto [from, to] = spanOf(key);
        const double place = juce::jlimit(0.0, 1.0, from + (to - from) * static_cast<double>(juce::jlimit(0.0f, 1.0f, x)));
        if (phase == "begin")
        {
            // a press on the wave begins one there (the one before goes); a press elsewhere lets it go
            if (x < 0.0f || x > 1.0f || y < 0.0f || y > 1.0f)
            {
                chosen.erase(key);
                return {};
            }
            letGo();
            auto c = std::make_unique<Chosen>();
            c->anchor = c->from = c->to = place;
            c->dragging = true;
            c->recording = r;
            chosen[key] = std::move(c);
            return {};
        }
        if (phase != "move" && phase != "end")
            return "phase: begin, move, end or clear";
        const auto c = chosen.find(key);
        if (c == chosen.end() || ! c->second->dragging || c->second->recording != r)
            return "no selection drag on " + key;
        auto& one = *c->second;
        one.from = std::min(one.anchor, place);
        one.to = std::max(one.anchor, place);
        if (phase == "end")
        {
            one.dragging = false;
            const auto s = shown.find(key);
            const double columns = s != shown.end() ? s->second->columns : 0.0;
            if ((one.to - one.from) / std::max(1.0e-9, to - from) * columns <= leastSelectionColumns)
                chosen.erase(c); // a click, or a drag of a pixel or two: no selection
        }
        return {};
    }

    juce::String Editing::view(const juce::String& key, double from, double to, int columns)
    {
        if (columns <= 0)
        {
            shown.erase(key);
            chosen.erase(key); // the selection goes with the view, as with the old big screen
            asked.erase(key);
            if (shown.empty())
            {
                recordings.clear(); // the recordings read go with the last picture shown
                reads.reset();
            }
            return {};
        }
        if (! targetOf(key).recorded())
            return "no span to show on " + key;
        if (! std::isfinite(from) || ! std::isfinite(to))
            return "from and to: 0 to 1 of the recording";
        auto& s = shown[key];
        if (s == nullptr)
            s = std::make_unique<Shown>();
        if (from > to)
            std::swap(from, to);
        from = juce::jlimit(0.0, 1.0, from);
        to = juce::jlimit(from, 1.0, to);
        if (const auto r = recordingOf(targetOf(key)); r != nullptr)
        {
            // at least the shortest span shown, inside the recording
            const double least = std::min(1.0, leastFramesShown / r->count);
            if (to - from < least)
            {
                to = std::min(1.0, from + least);
                from = to - least;
            }
        }
        const bool same = s->columns == juce::jlimit(1, mostColumns, columns) && s->from == from && s->to == to;
        s->from = from;
        s->to = to;
        s->columns = juce::jlimit(1, mostColumns, columns);
        if (! same)
            s->wave.reset();
        return {};
    }

    juce::StringArray Editing::viewKeys() const
    {
        juce::StringArray out;
        for (const auto& [key, s] : shown)
            out.add(key);
        return out;
    }

    std::optional<Peaks> Editing::peaksOf(const juce::String& key) const
    {
        const auto s = shown.find(key);
        if (s == shown.end())
            return std::nullopt;
        auto& one = *s->second;
        const auto r = recordingOf(targetOf(key));
        if (r == nullptr)
            return std::nullopt;
        if (r != one.recording)
        {
            one.recording = r; // another recording: both worked out again
            one.wave.reset();
            one.overview.reset();
        }
        if (! one.wave.has_value())
            one.wave = r->peaks(one.from, one.to, one.columns);
        return one.wave;
    }

    std::optional<Peaks> Editing::overviewOf(const juce::String& key) const
    {
        if (! peaksOf(key).has_value())
            return std::nullopt;
        auto& one = *shown.at(key);
        if (! one.overview.has_value() || static_cast<int>(one.overview->low.size()) != one.columns)
            one.overview = one.recording->peaks(0.0, 1.0, one.columns);
        return one.overview;
    }

    void Editing::forgetViews()
    {
        shown.clear();
        chosen.clear();
        asked.clear();
        recordings.clear();
        reads.reset();
        stepsMode.clear();
    }
}
