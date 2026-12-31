#include "interface/Modulators.h"

#include <cmath>

#include "parameters/v3/PartParameters.h"
#include "synth/v3/Modulation.h"

namespace coolsynth::ui::sources
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;

        constexpr float middle = pictureMiddle;

        /** Env 1 and Env 2 (WP34, q6 A): on the Amp EG and EG cards, no chip in the Modulation lane. */
        bool onCards(const juce::String& key) { return key == "env1" || key == "env2"; }

        float unitsOf(juce::AudioProcessorValueTreeState& state, const juce::String& id)
        {
            auto* p = state.getParameter(id);
            return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f;
        }

        float waveAt(int shape, float p)
        {
            switch (static_cast<sv3::LfoShape>(shape))
            {
                case sv3::LfoShape::sine: return std::sin(juce::MathConstants<float>::twoPi * p);
                case sv3::LfoShape::triangle: return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
                case sv3::LfoShape::sawUp: return 2.0f * p - 1.0f;
                case sv3::LfoShape::sawDown: return 1.0f - 2.0f * p;
                case sv3::LfoShape::square: return p < 0.5f ? 1.0f : -1.0f;
                case sv3::LfoShape::steps: return std::min(15.0f, std::floor(p * 16.0f)) * (2.0f / 15.0f) - 1.0f;
                default: return 0.0f;
            }
        }

        /** An LFO's wave at a phase, its drawn shape (0.33.0) as the engine reads it, Smooth and all. */
        float waveOf(const Settings& s, float p)
        {
            if (static_cast<sv3::LfoShape>(s.lfoShape) == sv3::LfoShape::drawn)
                return sv3::drawnValueAt(s.lfoDrawn, static_cast<double>(p));
            return waveAt(s.lfoShape, p);
        }

        bool fixedShape(int shape)
        {
            const auto s = static_cast<sv3::LfoShape>(shape);
            return s != sv3::LfoShape::sampleHold && s != sv3::LfoShape::smoothRandom;
        }

    }

    juce::String lfoName(const Source& s)
    {
        return (s.kind == Kind::globalLfo ? "glfo" : "lfo") + juce::String(s.index + 1);
    }

    const std::vector<Source>& all()
    {
        using S = sv3::ModSource;
        static const std::vector<Source> list {
            // 0.34.0 (D664): the cards', the Matrix's and the host's names (were "Env 1", "Env 2")
            { "env1", "Amp Env", static_cast<int>(S::env1), Kind::envelope, Family::envelope, false, 1 },
            { "env2", "Filter Env", static_cast<int>(S::env2), Kind::envelope, Family::envelope, false, 2 },
            { "env3", "Env 3", static_cast<int>(S::env3), Kind::envelope, Family::envelope, false, 3 },
            // 0.34.0 (D664): "Layer Env", the host's (was "Layer env")
            { "genv", "Layer Env", static_cast<int>(S::genv), Kind::globalEnvelope, Family::envelope, false, 0 },
            // 0.27.0: the layer's envelope follower, with the envelopes; its own number after Macro 8
            { "follower", "Env Follower", static_cast<int>(S::follower), Kind::follower, Family::envelope, false, 0 },
            { "lfo1", "Voice LFO 1", static_cast<int>(S::lfo1), Kind::lfo, Family::lfo, true, 0 }, // 0.22.0 (D597): each note's own
            { "lfo2", "Voice LFO 2", static_cast<int>(S::lfo2), Kind::lfo, Family::lfo, true, 1 },
            { "glfo1", "Layer LFO 1", static_cast<int>(S::glfo1), Kind::globalLfo, Family::lfo, true, 0 },
            { "glfo2", "Layer LFO 2", static_cast<int>(S::glfo2), Kind::globalLfo, Family::lfo, true, 1 },
            { "step", "Step Seq", static_cast<int>(S::step), Kind::step, Family::lfo, true, 0 },
            { "chaos", "Chaos", static_cast<int>(S::chaos), Kind::chaos, Family::lfo, true, 0 },
            { "drift", "Drift", static_cast<int>(S::drift), Kind::level, Family::lfo, true, 0 },
            { "velocity", "Velocity", static_cast<int>(S::velocity), Kind::level, Family::hands, false, 0 },
            { "releaseVelocity", "Rel Velocity", static_cast<int>(S::releaseVelocity), Kind::level, Family::hands, false, 0 },
            { "key", "Key", static_cast<int>(S::key), Kind::level, Family::hands, true, 0 },
            { "random", "Random", static_cast<int>(S::noteRandom), Kind::level, Family::hands, true, 0 },
            { "aftertouch", "Aftertouch", static_cast<int>(S::aftertouch), Kind::level, Family::hands, false, 0 },
            { "wheel", "Mod Wheel", static_cast<int>(S::wheel), Kind::level, Family::hands, false, 0 },
            { "bend", "Pitch Bend", static_cast<int>(S::bend), Kind::level, Family::hands, true, 0 },
            { "expression", "Expression", static_cast<int>(S::expression), Kind::level, Family::hands, false, 0 },
        };
        return list;
    }

    bool offered(int source)
    {
        using S = sv3::ModSource;
        if (source == static_cast<int>(S::mpePressure) || source == static_cast<int>(S::mpeSlide)) return false; // until MPE is built: then this line goes
        return source > static_cast<int>(S::none) && source < sv3::ModSources::count;
    }

    const Source* find(const juce::String& key)
    {
        for (const auto& s : all())
            if (s.key == key)
                return &s;
        return nullptr;
    }

    std::vector<mainKnobs::Setting> cardSettings(const Source& shown, int layer, int* drawn)
    {
        std::vector<mainKnobs::Setting> settings;
        int drawnCount = 0;
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        const auto add = [&settings](const juce::String& id, const char* name) { settings.push_back({ id, name, false, {} }); };
        switch (shown.kind)
        {
            case Kind::envelope:
            case Kind::globalEnvelope:
            {
                const bool own = shown.kind == Kind::envelope;
                const auto id = [&](const char* f) { return own ? pv::envelopeParameterId(part, shown.index, f) : pv::globalEnvelopeParameterId(part, f); };
                add(id("attack"), "Attack"); add(id("decay"), "Decay"); add(id("sustain"), "Sustain"); add(id("release"), "Release"); add(id("times"), "Times");
                drawnCount = 5;
                add(id("delay"), "Delay"); add(id("hold"), "Hold");
                add(id("attackCurve"), "Atk Curve"); add(id("decayCurve"), "Dec Curve"); add(id("releaseCurve"), "Rel Curve");
                if (own)
                {
                    add(id("velocity"), "Velocity"); add(id("keyTime"), "Key Time"); add(id("loop"), "Loop"); add(id("oneShot"), "One Shot");
                }
                else
                {
                    add(id("loop"), "Loop"); add(id("sync"), "Sync"); add(id("trigger"), "Trigger");
                }
                break;
            }
            case Kind::lfo:
            case Kind::globalLfo:
            {
                const auto name = lfoName(shown);
                const auto id = [&](const char* f) { return pv::lfoParameterId(part, name, f); };
                add(id("shape"), "Shape"); add(id("rate"), "Rate"); add(id("delay"), "Delay"); add(id("fade"), "Fade");
                drawnCount = 4;
                add(id("sync"), "Sync"); add(id("division"), "Division"); add(id("phase"), "Phase"); add(id("retrigger"), "Retrigger"); add(id("oneShot"), "One Shot");
                if (name == "lfo1")
                    add(pv::voiceParameterId(part, "wheelToLfo1"), "Wheel");
                else if (name == "glfo1")
                    add(pv::voiceParameterId(part, "wheelToGlfo1"), "Wheel"); // 0.19.0 (D582): last, as the designer's card
                break;
            }
            case Kind::step:
                add(pv::stepParameterId(part, "division"), "Division"); add(pv::stepParameterId(part, "length"), "Length");
                add(pv::stepParameterId(part, "glide"), "Glide"); add(pv::stepParameterId(part, "retrigger"), "Retrigger");
                break;
            case Kind::chaos:
                add(pv::chaosParameterId(part), "Rate");
                break;
            case Kind::follower: // 0.27.0
                add(pv::followerParameterId(part, "input"), "Input"); add(pv::followerParameterId(part, "attack"), "Attack");
                add(pv::followerParameterId(part, "release"), "Release"); add(pv::followerParameterId(part, "gain"), "Gain");
                break;
            case Kind::level:
                // 0.22.0 (D591, the designer's Velocity and Pitch bend cards): the amounts the engine always
                // makes become knobs on the card (they stay where they are too); Pitch bend's card its Range, the
                // Notes settings' bend range
                if (shown.key == "velocity")
                {
                    // 0.34.0 (D664): "Velocity" as on Amp Env (was "Loudness"); Cutoff moves every filter's cutoff
                    add(pv::envelopeParameterId(part, 1, "velocity"), "Velocity");
                    add(pv::voiceParameterId(part, "velToP1"), "Cutoff");
                }
                else if (shown.key == "wheel")
                {
                    add(pv::voiceParameterId(part, "wheelToLfo1"), "Voice LFO 1"); // 0.34.0 (D664): its own name (was "Voice LFO")
                    add(pv::voiceParameterId(part, "wheelToGlfo1"), "Layer LFO");
                }
                else if (shown.key == "bend")
                    add(pv::playParameterId(part, "bendRange"), "Range");
                break;
        }
        if (drawn != nullptr)
            *drawn = drawnCount;
        return settings;
    }

    juce::String lettered(const Source& s)
    {
        // sentence case: a word after the first in small letters unless it is all capitals ("LFO") or a number
        auto words = juce::StringArray::fromTokens(s.name, " ", "");
        for (int i = 1; i < words.size(); ++i)
            if (words[i] != words[i].toUpperCase() && words[i] != "Env") // 0.34.0 (D664): "Layer Env", as the host and the envelopes' cards
                words.set(i, words[i].toLowerCase());
        return words.joinIntoString(" ");
    }

    const std::vector<Group>& groups()
    {
        static const std::vector<Group> list {
            { "Envelopes", { "env1", "env2", "env3", "genv", "follower" } },
            { "LFOs", { "lfo1", "lfo2", "glfo1", "glfo2" } },
            { "Sequencers and random", { "step", "chaos", "drift", "random" } },
            { "Performance", { "velocity", "releaseVelocity", "key", "aftertouch", "wheel", "bend", "expression" } },
        };
        return list;
    }

    std::set<int> usedIn(coolsynth::ui::ModRoutings& routings, int layer)
    {
        std::set<int> used;
        for (const auto& row : routings.rows())
            if (row.layer == layer && ! row.stale && row.targetName.isNotEmpty() && row.amount != 0.0f)
                used.insert(row.source);
        return used;
    }

    juce::StringArray tilesOf(Kept& kept, const std::set<int>& used, int layer, std::uint32_t loadsMade)
    {
        // a sound loaded: the tiles kept for a routing gone or added by "+ Add modulator" go (WP28)
        if (loadsMade != kept.loads)
        {
            kept.loads = loadsMade;
            for (auto& k : kept.keys)
                k.clear();
        }
        auto& here = kept.keys[static_cast<std::size_t>(layer == 1 ? 1 : 0)];
        juce::StringArray shown;
        for (const auto& s : all())
        {
            if (onCards(s.key))
                continue;
            if (used.count(s.id) > 0)
                here.insert(s.key);
            if (here.count(s.key) > 0)
                shown.add(s.key);
        }
        return shown;
    }

    std::vector<Group> addableBesides(const juce::StringArray& shown)
    {
        std::vector<Group> out;
        for (const auto& g : groups())
        {
            Group left { g.head, {} };
            for (const auto& key : g.keys)
                if (! shown.contains(key) && ! onCards(key) && find(key) != nullptr)
                    left.keys.add(key);
            if (! left.keys.isEmpty())
                out.push_back(std::move(left));
        }
        return out;
    }

    juce::StringArray idleWords(const Source& s)
    {
        if (s.key == "bend")
            return {};
        const bool fixedOnCard = s.key == "velocity" || s.key == "wheel";
        return { fixedOnCard ? "No Matrix use." : "Not used.", "Drag onto a knob." };
    }

    LfoTime lfoTimeOf(const Settings& s, float x0, float x1)
    {
        LfoTime t;
        t.cycleX0 = x0;
        t.cycleX1 = x1;
        const float delay = std::max(0.0f, s.lfoDelay), fade = std::max(0.0f, s.lfoFade), cycle = std::max(1.0e-4f, s.lfoCycle);
        t.marked = s.lfoOneShot || delay > 0.0f || fade > 0.0f;
        if (! t.marked)
            return t;
        if (s.lfoOneShot)
        {
            // the cycle, and the fade growing on past it while it holds (Lfo.h: depth keeps rising once finished)
            t.seconds = delay + std::max(cycle, fade);
            t.end = x0 + (x1 - x0) * 88.0f / 104.0f;
            t.cycleX0 = t.x(delay, x0);
            t.cycleX1 = t.x(delay + cycle, x0);
        }
        else
        {
            t.seconds = delay + fade + cycle;
            t.end = x1;
            t.cycleX0 = t.x(delay + fade, x0);
        }
        return t;
    }

    juce::Path lfoTimeline(const Settings& s, const LfoTime& t, float x0, float x1)
    {
        const auto y = [](float v) { return middle - v * 14.0f; };
        const float delay = std::max(0.0f, s.lfoDelay), fade = std::max(0.0f, s.lfoFade), cycle = std::max(1.0e-4f, s.lfoCycle);
        const auto depthAt = [&](float time) { return time < delay ? 0.0f : (fade > 0.0f ? std::min(1.0f, (time - delay) / fade) : 1.0f); };
        juce::Path p;
        p.startNewSubPath(x0, middle);
        if (delay > 0.0f)
            p.lineTo(t.x(delay, x0), middle);
        if (s.lfoOneShot)
        {
            // one cycle (its last point the value it holds), then held as the fade still grows, to the stop bar
            const float held = waveOf(s, 1.0f - 1.0e-6f);
            for (int i = 1; i <= 96; ++i)
            {
                const float u = static_cast<float>(i) / 96.0f, time = delay + cycle * u;
                p.lineTo(t.x(time, x0), y(depthAt(time) * (i == 96 ? held : waveOf(s, u))));
            }
            for (int i = 1; i <= 24 && fade > cycle; ++i)
            {
                const float time = delay + cycle + (fade - cycle) * static_cast<float>(i) / 24.0f;
                p.lineTo(t.x(time, x0), y(depthAt(time) * held));
            }
            const float endY = y(held);
            p.lineTo(x1, endY);
            p.startNewSubPath(x1, endY - 4.0f); // the stop bar
            p.lineTo(x1, endY + 4.0f);
            return p;
        }
        if (fade > 4.0f * cycle)
        {
            // a long fade: its growing outline, both edges, not its cycles; then one whole cycle
            const float a = t.x(delay, x0), b = t.x(delay + fade, x0);
            p.lineTo(b, y(1.0f));
            p.startNewSubPath(a, middle);
            p.lineTo(b, y(-1.0f));
            p.startNewSubPath(b, y(waveOf(s, 0.0f)));
            for (int i = 1; i <= 48; ++i)
            {
                const float u = static_cast<float>(i) / 48.0f;
                p.lineTo(t.x(delay + fade + cycle * u, x0), y(waveOf(s, u)));
            }
            return p;
        }
        // the fade's cycles growing, then one whole cycle, the phase running on from the delay's end
        const float cycles = (fade + cycle) / cycle;
        const int pieces = juce::jlimit(48, 480, juce::roundToInt(48.0f * cycles));
        for (int i = 1; i <= pieces; ++i)
        {
            const float time = delay + (fade + cycle) * static_cast<float>(i) / static_cast<float>(pieces), phase = (time - delay) / cycle;
            p.lineTo(t.x(time, x0), y(depthAt(time) * waveOf(s, phase - std::floor(phase))));
        }
        return p;
    }

    Settings settingsOf(juce::AudioProcessorValueTreeState& state, const Source& s, int layer, double bpm)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        Settings out;
        if (s.kind == Kind::envelope || s.kind == Kind::globalEnvelope)
        {
            const auto u = [&](const char* field) { return unitsOf(state, s.kind == Kind::envelope ? pv::envelopeParameterId(part, s.index, field)
                                                                                                  : pv::globalEnvelopeParameterId(part, field)); };
            auto& e = out.envelope;
            e.delay = u("delay") / 1000.0f;
            e.attack = u("attack") / 1000.0f;
            e.hold = u("hold") / 1000.0f;
            e.decay = u("decay") / 1000.0f;
            e.sustain = u("sustain");
            e.release = u("release") / 1000.0f;
            e.attackCurve = u("attackCurve");
            e.decayCurve = u("decayCurve");
            e.releaseCurve = u("releaseCurve");
            e.loop = u("loop") >= 0.5f;       // the global envelope has Loop only (0.9.7, WP24's marks)
            e.oneShot = u("oneShot") >= 0.5f;
        }
        else if (s.kind == Kind::lfo || s.kind == Kind::globalLfo)
        {
            const auto u = [&](const char* field) { return unitsOf(state, pv::lfoParameterId(part, lfoName(s), field)); };
            out.lfoShape = juce::roundToInt(u("shape"));
            if (static_cast<sv3::LfoShape>(out.lfoShape) == sv3::LfoShape::drawn)
            {
                // 0.33.0: its points, lines and Smooth, prepared as the engine reads them
                const auto f = [&](const juce::String& field) { return unitsOf(state, pv::lfoParameterId(part, lfoName(s), field.toRawUTF8())); };
                auto& d = out.lfoDrawn;
                d.points = juce::roundToInt(u("points"));
                d.smooth = u("smooth");
                for (int i = 0; i < sv3::LfoDrawnShape::mostPoints; ++i)
                {
                    const juce::String k(i + 1);
                    d.x[static_cast<std::size_t>(i)] = f("point" + k + "X");
                    d.level[static_cast<std::size_t>(i)] = f("point" + k + "Level");
                    if (i + 1 < sv3::LfoDrawnShape::mostPoints)
                    {
                        d.bend[static_cast<std::size_t>(i)] = f("line" + k + "Bend");
                        d.step[static_cast<std::size_t>(i)] = f("line" + k + "Step") >= 0.5f;
                    }
                }
                sv3::prepareDrawn(d);
            }
            // Delay, Fade In, One Shot and the cycle's length, for WP24's marks (0.9.7), the rate as Lfo::cyclesPerSecond
            out.lfoDelay = u("delay") / 1000.0f;
            out.lfoFade = u("fade") / 1000.0f;
            out.lfoOneShot = u("oneShot") >= 0.5f;
            const auto& d = sv3::lfoDivisions[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(sv3::lfoDivisions.size()) - 1, juce::roundToInt(u("division"))))];
            const double hz = u("sync") >= 0.5f ? std::max(1.0, bpm) / 60.0 / d.beats : static_cast<double>(u("rate"));
            out.lfoCycle = hz > 0.0 ? static_cast<float>(1.0 / hz) : 1.0f;
        }
        else if (s.kind == Kind::step)
        {
            for (int i = 0; i < 16; ++i)
                out.steps[static_cast<std::size_t>(i)] = unitsOf(state, pv::stepParameterId(part, "s" + juce::String(i + 1)));
            out.stepLength = juce::roundToInt(unitsOf(state, pv::stepParameterId(part, "length")));
        }
        return out;
    }

    bool drawsLevel(const Source& s, const Settings& settings)
    {
        return s.kind == Kind::level || s.kind == Kind::chaos || s.kind == Kind::follower || ((s.kind == Kind::lfo || s.kind == Kind::globalLfo) && ! fixedShape(settings.lfoShape));
    }

    Shape shapeOf(const Source& s, const Settings& settings, float width)
    {
        Shape shape;
        const float x0 = pictureInset, x1 = width - pictureInset;
        if (drawsLevel(s, settings))
        {
            // a line at the value now: the mark; about a dashed middle for a source that goes both ways
            const bool both = s.bothWays || s.kind == Kind::lfo || s.kind == Kind::globalLfo;
            shape.midLine = both;
            return shape;
        }
        switch (s.kind)
        {
            case Kind::envelope:
            case Kind::globalEnvelope:
            {
                // its real curves, each stage as long as its real time (D397), one rule with the row and the Amp screen
                shape.line = screens::envelope(settings.envelope, x0, x1, pictureTop, pictureFoot);
                // Loop and One Shot (0.9.7, WP24's marks): the line leaves the sustain's fifth to them; the fill keeps it
                auto marks = screens::envelopeMarks(settings.envelope, x0, x1, pictureTop, pictureFoot);
                shape.thin = std::move(marks.thin);
                shape.dashed = std::move(marks.dashed);
                if (settings.envelope.loop || settings.envelope.oneShot)
                {
                    auto whole = settings.envelope;
                    whole.loop = whole.oneShot = false;
                    shape.under = screens::envelope(whole, x0, x1, pictureTop, pictureFoot);
                }
                break;
            }
            case Kind::lfo:
            case Kind::globalLfo:
            {
                // one cycle of its wave (the page's lfo(): 48 pieces, a square as its four corners)
                const auto y = [](float v) { return middle - v * 14.0f; };
                if (const auto time = lfoTimeOf(settings, x0, x1); time.marked)
                    shape.line = lfoTimeline(settings, time, x0, x1);
                else if (static_cast<sv3::LfoShape>(settings.lfoShape) == sv3::LfoShape::square)
                {
                    shape.line.startNewSubPath(x0, y(1.0f));
                    shape.line.lineTo((x0 + x1) * 0.5f, y(1.0f));
                    shape.line.lineTo((x0 + x1) * 0.5f, y(-1.0f));
                    shape.line.lineTo(x1, y(-1.0f));
                }
                else if (static_cast<sv3::LfoShape>(settings.lfoShape) == sv3::LfoShape::steps)
                {
                    // the engine's staircase of 16 levels over a cycle (Lfo.h), drawn as it is
                    for (int i = 0; i < 16; ++i)
                    {
                        const float v = waveOf(settings, (static_cast<float>(i) + 0.5f) / 16.0f);
                        const float a = x0 + (x1 - x0) * static_cast<float>(i) / 16.0f, b = x0 + (x1 - x0) * static_cast<float>(i + 1) / 16.0f;
                        if (i == 0)
                            shape.line.startNewSubPath(a, y(v));
                        else
                            shape.line.lineTo(a, y(v));
                        shape.line.lineTo(b, y(v));
                    }
                }
                else
                {
                    // 0.33.0: a drawn shape in finer pieces, its steps upright
                    const int pieces = static_cast<sv3::LfoShape>(settings.lfoShape) == sv3::LfoShape::drawn ? 416 : 48;
                    for (int i = 0; i <= pieces; ++i)
                    {
                        const auto at = juce::Point<float>(x0 + (x1 - x0) * static_cast<float>(i) / static_cast<float>(pieces),
                                                           y(waveOf(settings, static_cast<float>(i) / static_cast<float>(pieces))));
                        if (i == 0)
                            shape.line.startNewSubPath(at);
                        else
                            shape.line.lineTo(at);
                    }
                }
                break;
            }
            case Kind::step:
            {
                // its sixteen steps from the middle (the page's steps())
                shape.midLine = true;
                shape.steps.assign(settings.steps.begin(), settings.steps.end());
                shape.stepWidth = std::max(1.4f, (x1 - x0) / 16.0f - 1.4f);
                shape.stepsPlayed = juce::jlimit(1, 16, settings.stepLength); // those past Length pale (0.9.7, WP23)
                // the steps played as one line, a level a step over the box, for a picture drawn from lines alone (the
                // web screen's tiles and card, as the LFO's Steps shape above)
                for (int i = 0; i < shape.stepsPlayed; ++i)
                {
                    const float y = stepY(shape.steps[static_cast<std::size_t>(i)]);
                    const float a = stepX(i, shape.stepsPlayed, width), b = stepX(i + 1, shape.stepsPlayed, width);
                    if (i == 0)
                        shape.line.startNewSubPath(a, y);
                    else
                        shape.line.lineTo(a, y);
                    shape.line.lineTo(b, y);
                }
                break;
            }
            case Kind::chaos:
            case Kind::level:
            case Kind::follower:
                break;
        }
        return shape;
    }

    Mark markOf(const Source& s, const Settings& settings, const sv3::LiveLayer& live, float width, float follower)
    {
        Mark m;
        const float x0 = 4.0f, x1 = width - 4.0f;
        const float value = s.kind == Kind::follower ? follower // 0.27.0: the frame's, outside the layer's record
                          : s.id >= 0 && s.id < static_cast<int>(live.sources.size()) ? live.sources[static_cast<std::size_t>(s.id)] : 0.0f;
        if (drawsLevel(s, settings))
        {
            // the page's level(): from the foot for a source that goes from 0 to 1, about the middle for one both ways
            const bool both = s.bothWays || s.kind == Kind::lfo || s.kind == Kind::globalLfo;
            const float y = both ? middle - juce::jlimit(-1.0f, 1.0f, value) * 14.0f : 34.0f - juce::jlimit(0.0f, 1.0f, value) * 28.0f;
            m.type = Mark::Type::line;
            m.at = { 10.0f, y };
            m.to = width - 10.0f;
            return m;
        }
        switch (s.kind)
        {
            case Kind::envelope:
            {
                // where it is now from its stage, level and progress (package 10, D397); with no note sounding (idle) there is none
                const auto i = static_cast<std::size_t>(juce::jlimit(1, 3, s.index) - 1);
                if (const auto at = screens::envelopeMark(settings.envelope, live.envelopeStage[i], live.envelopeLevel[i], live.envelopeProgress[i],
                                                          x0, x1, pictureTop, pictureFoot, live.envelopePeak[i]))
                {
                    m.type = Mark::Type::dot;
                    m.at = *at;
                }
                return m;
            }
            case Kind::globalEnvelope:
                // the record's global envelope stage, level and progress, the same rule as a voice's (package 10, D397)
                if (const auto at = screens::envelopeMark(settings.envelope, live.globalEnvelopeStage, live.globalEnvelope, live.globalEnvelopeProgress,
                                                          x0, x1, pictureTop, pictureFoot, live.globalEnvelopePeak))
                {
                    m.type = Mark::Type::dot;
                    m.at = *at;
                }
                return m;
            case Kind::lfo:
            case Kind::globalLfo:
            {
                const auto& phases = s.kind == Kind::lfo ? live.lfoPhase : live.globalLfoPhase;
                const float p = phases[static_cast<std::size_t>(juce::jlimit(0, 1, s.index))];
                const float phase = p - std::floor(p);
                m.type = Mark::Type::dot;
                // on the whole cycle the picture ends with (a delay, a fade or One Shot before it: 0.9.7)
                const auto time = lfoTimeOf(settings, x0, x1);
                m.at = { time.cycleX0 + (time.cycleX1 - time.cycleX0) * phase, middle - waveOf(settings, phase) * 14.0f };
                return m;
            }
            case Kind::step:
                m.type = Mark::Type::step;
                m.step = juce::jlimit(0, 15, static_cast<int>(live.stepPosition));
                return m;
            case Kind::chaos:
            case Kind::level:
            case Kind::follower:
                break;
        }
        return m;
    }

    float dropAmount(float value, int source)
    {
        // Vital starts a drop from the room left to the top, at least 25 % (modulation_manager.cpp,
        // kDefaultModulationRatio), which still runs past the top near it; here the swing is kept whole by going down
        // where the room above is short. A source that runs both ways swings round the value either way: the sign
        // changes nothing, it stays +25 %.
        constexpr float amount = 0.25f;
        bool bothWays = false;
        for (const auto& s : all())
            if (s.id == source)
                bothWays = s.bothWays;
        return ! bothWays && 1.0f - value < amount - 1.0e-4f && value >= amount ? -amount : amount;
    }
}
