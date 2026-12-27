#include "plugin/panel/Sources.h"

#include "interface/SlotClipboard.h"

#include <cmath>
#include <tuple>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "synth/v3/Lfo.h"
#include "synth/v3/Modulation.h"

/*
    Measures from build/wp08-measure/ (the chips page's "Way B", the modulator row's page and the window's "Lid open"
    and "Compact and folded", at one CSS pixel on one device pixel). See Sources.h.
*/
namespace coolsynth::panel
{
    namespace
    {
        // 0.33.0 (D656): the Mods lane 3 taller (ViewState's modulationExtra), its tiles 1 lower, its card 1 lower
        const float tilesDown = std::floor(static_cast<float>(coolsynth::ui::designHeights::modulationExtra) * 0.5f);
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;

        /** Env 1 and Env 2 (WP34, q6 A): on the Amp EG and EG cards, no chip in the Modulation lane. */
        bool onCards(const juce::String& key) { return key == "env1" || key == "env2"; }
        using coolsynth::controls::Knob;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        juce::Font whoFont() { return kit::cssFont(kit::Face::labelBold, 12.0f, 0.0f); }   // the row's name: .silk at 12
        // 0.25.0 (D604, the designer's card head): the power dot 12 across at the head's left, the name 6 after it (the
        // fold's triangle there went)
        constexpr float headDotSize = 12.0f, headDotGap = 6.0f, headNameX = headDotSize + headDotGap;

        // A chip's picture (.chip svg): inside its 1 px edge, 40 high; the page's heights inside it
        constexpr float pictureTop = 6.0f, pictureFoot = 36.0f, middle = 20.0f;
        /** A Step Seq step past its Length, not played: drawn at this share of its colour (0.9.7, WP23). */
        constexpr float pastLengthAlpha = 0.3f;

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** 0.25.0 (D604, the designer's seq): Step seq, Chaos and Drift, and Random, drawn in his yellow. */
        bool seqSource(const sources::Source& s) { return s.key == "step" || s.key == "chaos" || s.key == "drift" || s.key == "random"; }

        /** A source's colour on the modulator's knobs, dot and picture: 0.25.0 (D604) an envelope his envelope arc, the
            seq sources his seq, an LFO the LFO's, the playing sources the ink. */
        juce::Colour familyColour(const kit::Skin& skin, const sources::Source& s)
        {
            const auto& p = skin.colours;
            if (seqSource(s))
                return p.seqHue;
            const auto f = s.family;
            return f == sources::Family::envelope ? p.envelopeArc : f == sources::Family::lfo ? p.lfo : p.ink;
        }

        /** The same on the card's plate (its knobs' arcs, its power dot): 0.29.0 (D633) the step sequencer's lime
            darkened on Ice's pale card, readable there; the rest as familyColour. */
        juce::Colour familyColourOnPlate(const kit::Skin& skin, const sources::Source& s)
        {
            return seqSource(s) ? skin.colours.seqOnPlate : familyColour(skin, s);
        }

        float valueOf(juce::AudioProcessorValueTreeState& state, const juce::String& id)
        {
            auto* p = state.getParameter(id);
            return p != nullptr ? p->getValue() : 0.0f;
        }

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
        float waveOf(const sources::Settings& s, float p)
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

        juce::String lfoName(const sources::Source& s)
        {
            return (s.kind == sources::Kind::globalLfo ? "glfo" : "lfo") + juce::String(s.index + 1);
        }
    }

    // ---- The sources ----------------------------------------------------------------------------------------------------

    namespace sources
    {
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

        /** An LFO's picture across time (0.9.7, WP24's marks): with a Delay or a Fade In, one time scale, the delay flat
            at the middle, the fade growing, then one whole cycle; with One Shot, its cycle in the first 88 of 104 (85 %),
            then held at its end value to a 2 px stop bar. `cycleX0` to `cycleX1`: the whole cycle the mark rides. */
        struct LfoTime
        {
            bool marked = false;
            float seconds = 1.0f, end = 0.0f, cycleX0 = 0.0f, cycleX1 = 0.0f;
            [[nodiscard]] float x(float t, float x0) const { return x0 + (end - x0) * t / seconds; }
        };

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
            const float x0 = 4.0f, x1 = width - 4.0f;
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
    }

    // ---- A mark ---------------------------------------------------------------------------------------------------------

    namespace
    {
        /** The mark on a picture: a dot (r 3, the lettering's ink with a thin edge in the ground's colour), a line at a
            value (2 wide, in the picture's colour), or the lit step. Placed by its parent; paints only itself. */
        class Marker final : public juce::Component
        {
        public:
            Marker()
            {
                setInterceptsMouseClicks(false, false);
                setAccessible(false); // it only moves (WP12)
            }

            sources::Mark mark;
            std::function<juce::Colour()> fill, edge, lineColour; // asked as it paints, so a theme change needs nothing
            juce::AffineTransform toParent; // the picture's box into the parent's coordinates
            float stepWidth = 0.0f, stepValue = 0.0f;

            /** Moves to a new mark; true when it moved by half a pixel or more, or came or went. */
            bool show(const sources::Mark& m, Repaints& repaints)
            {
                const auto area = areaOf(m);
                const bool came = (m.type == sources::Mark::Type::none) != (mark.type == sources::Mark::Type::none);
                const bool moved = m.type != mark.type || m.step != mark.step || m.at.getDistanceFrom(mark.at) >= 0.5f || std::abs(m.to - mark.to) >= 0.5f;
                if (! came && ! moved)
                    return false;
                mark = m;
                setVisible(m.type != sources::Mark::Type::none);
                if (m.type != sources::Mark::Type::none)
                {
                    const auto box = whole(area);
                    if (box != getBounds())
                        setBounds(box); // the old place repaints with it
                    repaints.ask(*this);
                }
                return true;
            }

            juce::Rectangle<float> areaOf(const sources::Mark& m) const
            {
                switch (m.type)
                {
                    case sources::Mark::Type::dot:
                        return juce::Rectangle<float>(8.0f, 8.0f).withCentre(m.at.transformedBy(toParent));
                    case sources::Mark::Type::line:
                    {
                        const auto a = m.at.transformedBy(toParent), b = juce::Point<float>(m.to, m.at.y).transformedBy(toParent);
                        return { a.x, a.y - 2.0f, b.x - a.x, 4.0f };
                    }
                    case sources::Mark::Type::step:
                    {
                        const float x0 = 4.0f, each = (stepX1 - x0) / 16.0f, cx = x0 + each * (static_cast<float>(m.step) + 0.5f);
                        const auto top = juce::Point<float>(cx, middle - 15.0f).transformedBy(toParent), bottom = juce::Point<float>(cx, middle + 15.0f).transformedBy(toParent);
                        return { top.x - stepWidth * 0.5f - 1.0f, top.y, stepWidth + 2.0f, bottom.y - top.y };
                    }
                    case sources::Mark::Type::none:
                        break;
                }
                return {};
            }

            float stepX1 = 0.0f; // the picture's width less 4

            void paint(juce::Graphics& g) override
            {
                const auto o = -getPosition().toFloat();
                switch (mark.type)
                {
                    case sources::Mark::Type::dot:
                    {
                        const auto c = mark.at.transformedBy(toParent) + o;
                        g.setColour(fill());
                        g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre(c));
                        g.setColour(edge());
                        g.drawEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre(c), 1.0f);
                        break;
                    }
                    case sources::Mark::Type::line:
                    {
                        const auto a = mark.at.transformedBy(toParent) + o, b = juce::Point<float>(mark.to, mark.at.y).transformedBy(toParent) + o;
                        g.setColour(lineColour());
                        g.drawLine({ a, b }, 2.0f);
                        break;
                    }
                    case sources::Mark::Type::step:
                    {
                        // the playing step again over its bar, in the lettering's ink (the page's .lit)
                        const float x0 = 4.0f, each = (stepX1 - x0) / 16.0f, cx = x0 + each * (static_cast<float>(mark.step) + 0.5f);
                        const float h = std::max(1.0f, std::abs(stepValue) * 14.0f);
                        const auto a = juce::Point<float>(cx, middle).transformedBy(toParent) + o;
                        const auto b = juce::Point<float>(cx, stepValue >= 0.0f ? middle - h : middle + h).transformedBy(toParent) + o;
                        g.setColour(fill());
                        g.drawLine({ a, b }, stepWidth);
                        break;
                    }
                    case sources::Mark::Type::none:
                        break;
                }
            }
        };

        /** A picture's shape drawn into `g`, the box `width` by 40 taken through `t`: its line 2 wide in `colour`, its
            dashed middle, its steps; filled under it at 18 % with `fillUnder`. */
        void drawShape(juce::Graphics& g, const kit::Skin& skin, const sources::Shape& shape, float width, juce::AffineTransform t, juce::Colour colour,
                       bool used, bool fillUnder)
        {
            if (shape.midLine && used)
            {
                // .mid: --printdim, 1 wide, dashes of 2 and gaps of 3, at 70 %
                juce::Path mid, dashed;
                mid.startNewSubPath(juce::Point<float>(4.0f, middle).transformedBy(t));
                mid.lineTo(juce::Point<float>(width - 4.0f, middle).transformedBy(t));
                const float dashes[] { 2.0f, 3.0f };
                juce::PathStrokeType(1.0f).createDashedStroke(dashed, mid, dashes, 2);
                g.setColour(skin.colours.paleLine.withMultipliedAlpha(0.7f));
                g.fillPath(dashed);
            }
            if (! shape.line.isEmpty())
            {
                if (fillUnder)
                {
                    juce::Path under(shape.under.isEmpty() ? shape.line : shape.under);
                    under.lineTo(under.getCurrentPosition().x, pictureFoot);
                    under.lineTo(4.0f, pictureFoot);
                    under.closeSubPath();
                    g.setColour(colour.withAlpha(0.18f));
                    g.fillPath(under, t);
                }
                juce::Path line(shape.line);
                line.applyTransform(t);
                g.setColour(colour);
                g.strokePath(line, juce::PathStrokeType(2.0f));
            }
            if (! shape.thin.isEmpty()) // an envelope's Loop: its repeat, 1 px (0.9.7, WP24's marks)
            {
                juce::Path thin(shape.thin);
                thin.applyTransform(t);
                g.setColour(colour);
                g.strokePath(thin, juce::PathStrokeType(1.0f));
            }
            if (! shape.dashed.isEmpty()) // its One Shot: the sustain skipped, dashed 3 and 3
            {
                juce::Path dashedLine(shape.dashed), dashes;
                dashedLine.applyTransform(t);
                const float pattern[] { 3.0f, 3.0f };
                juce::PathStrokeType(2.0f).createDashedStroke(dashes, dashedLine, pattern, 2);
                g.setColour(colour);
                g.fillPath(dashes);
            }
            if (! shape.steps.empty())
            {
                const float x0 = 4.0f, each = (width - 8.0f) / 16.0f;
                g.setColour(colour);
                for (std::size_t i = 0; i < shape.steps.size(); ++i)
                {
                    g.setColour(static_cast<int>(i) < shape.stepsPlayed ? colour : colour.withMultipliedAlpha(pastLengthAlpha));
                    const float v = shape.steps[i], cx = x0 + each * (static_cast<float>(i) + 0.5f), h = std::max(1.0f, std::abs(v) * 14.0f);
                    const auto a = juce::Point<float>(cx, middle).transformedBy(t), b = juce::Point<float>(cx, v >= 0.0f ? middle - h : middle + h).transformedBy(t);
                    g.drawLine({ a, b }, shape.stepWidth);
                }
            }
        }
    }

    // ---- The strip: WP29's modulation lane --------------------------------------------------------------------------

    namespace
    {
        /** A chip's line in its well (WP29's MOD_KIND): an envelope's and an LFO's colour; a playing source's the well's
            lettering (the drawing's perf). 0.25.0 (D604): an envelope his envelope arc, Step seq, Chaos and Drift his
            seq, a playing source his #f4f8fa (amp). */
        juce::Colour chipHue(const kit::Skin& skin, const sources::Source& s)
        {
            const auto& p = skin.colours;
            if (s.key == "step" || s.key == "chaos" || s.key == "drift")
                return p.seqHue;
            const auto f = s.family;
            return f == sources::Family::envelope ? p.envelopeArc : f == sources::Family::lfo ? p.lfo : p.amp;
        }

        /** A kept chip whose source moves nothing now: its picture at this share of its colour, its name in the well's
            dim lettering. */
        constexpr float unusedAlpha = 0.45f;

        juce::Font chipNameFont() { return kit::cssFont(kit::Face::labelBold, 10.0f); } // 0.15.0: the designer's tile name, Inter 600 10
    }

    /** A chip: its well and name are in the strip's kept image; it paints its shape, and its mark moves over it. A click
        chooses its source; a press that moves drags it onto a knob. */
    class SourceStrip::Chip final : public juce::Component, public Clickable
    {
    public:
        Chip(SourceStrip& s, const sources::Source& src) : strip(s), source(src)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            addChildComponent(marker);
            setTitle(source.name);
            getProperties().set(modSourceKey(), source.id); // what it moves outlined while it is hovered (WP15 E14)
            marker.fill = [this] { return strip.skin().colours.wellInk; };
            marker.edge = [this] { return strip.skin().colours.well; };
            marker.lineColour = [this] { return lit() ? chipHue(strip.skin(), source) : chipHue(strip.skin(), source).withMultipliedAlpha(unusedAlpha); };
            // a press that moves 5 drags the source onto a knob (WP09); one that does not stays a click
            press.begin = [this] { strip.rack.startDrag(source.id, *this); };
            press.move = [this](const juce::MouseEvent& e) { strip.rack.moveDrag(e); };
            press.drop = [this](const juce::MouseEvent& e) { (void) strip.rack.dropDrag(e); };
        }

        SourceStrip& strip;
        PressDrag press;
        const sources::Source& source;
        juce::Rectangle<float> area; // in the strip
        sources::Settings settings;
        sources::Shape shape;
        bool used = false;
        Marker marker;

        /** The shape's box: 7 in from the tile's sides (0.15.0, the designer's 90 of 104). */
        [[nodiscard]] float pictureWidth() const { return area.getWidth() - 14.0f; }
        /** The shape's box (`pictureWidth` by 40) into this component: 0.4 of its height (16), 5 under the tile's top, 7
            in (0.15.0, the designer's tile). */
        [[nodiscard]] juce::AffineTransform toHere() const
        {
            return juce::AffineTransform::scale(1.0f, 0.4f).translated(area.getX() + 7.0f - static_cast<float>(getX()), area.getY() + 5.0f - static_cast<float>(getY()));
        }

        /** In use, or chosen: drawn at full strength. */
        [[nodiscard]] bool lit() const { return used || chosen(); }

        void place(juce::Rectangle<float> where)
        {
            area = where;
            setBounds(whole(area));
            marker.toParent = toHere();
            marker.stepX1 = pictureWidth() - 4.0f;
        }

        /** Its words on the hint line (WP11): used, a click edits it; either way a drag onto a knob modulates. */
        [[nodiscard]] juce::String hint() const
        {
            return source.name + dot + (used ? juce::String("click: edit") : juce::String("not used")) + dot + "drag onto a knob: modulate";
        }

        /** Its settings and whether it is used, read again; true when its shape changed (it repaints then). */
        bool refresh(juce::AudioProcessorValueTreeState& state, int layer, bool nowUsed)
        {
            const auto s = sources::settingsOf(state, source, layer, strip.rack.processor().tempoBpm());
            const auto newShape = sources::shapeOf(source, s, pictureWidth());
            if (s == settings && newShape == shape && nowUsed == used)
                return false;
            settings = s;
            shape = newShape;
            used = nowUsed;
            setDescription(used ? "Used" : "Not used"); // to a screen reader (WP12)
            setHelpText(hint());
            marker.stepWidth = shape.stepWidth;
            strip.repaints().ask(*this);
            return true;
        }

        void showLive(const coolsynth::synth::v3::LiveLayer& live, float follower)
        {
            auto m = sources::markOf(source, settings, live, pictureWidth(), follower);
            // a kept chip whose source moves nothing has no mark; a line at a value is its picture and stays, pale
            if (! used && m.type != sources::Mark::Type::line)
                m = {};
            if (m.type == sources::Mark::Type::step)
                marker.stepValue = settings.steps[static_cast<std::size_t>(juce::jlimit(0, 15, m.step))];
            (void) marker.show(m, strip.repaints());
        }

        void paint(juce::Graphics& g) override
        {
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(whole(juce::Rectangle<float>(pictureWidth(), 40.0f).transformedBy(toHere())));
            const auto hue = chipHue(strip.skin(), source);
            drawShape(g, strip.skin(), shape, pictureWidth(), toHere(), lit() ? hue : hue.withMultipliedAlpha(unusedAlpha), used, false);
        }

        void click() override
        {
            strip.rack.chooseSource(source.key);
            strip.rove();
        }

        [[nodiscard]] bool chosen() const { return strip.rack.view().selectedModulator == source.key; }

        /** The chips are one radio group (WP12): Tab lands on the chosen one, the arrows choose the one before or after,
            Home and End the ends; Return and Space choose. */
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (focus::isPressKey(key))
            {
                click();
                return true;
            }
            if (key.getModifiers().isAnyModifierKeyDown())
                return false;
            const int code = key.getKeyCode();
            int by = 0;
            if (code == juce::KeyPress::leftKey || code == juce::KeyPress::upKey)
                by = -1;
            else if (code == juce::KeyPress::rightKey || code == juce::KeyPress::downKey)
                by = 1;
            else if (code == juce::KeyPress::homeKey)
                by = -1000;
            else if (code == juce::KeyPress::endKey)
                by = 1000;
            if (by == 0)
                return false;
            if (auto* next = strip.chipBeside(*this, by); next != nullptr && next != this)
            {
                next->click();
                focus::moveTo(*next, focus::How::keys);
            }
            return true;
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu())
                press.down();
        }

        void mouseDrag(const juce::MouseEvent& e) override { (void) press.drag(e); }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (press.up(e))
                return; // a drag, dropped
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

    };

    std::unique_ptr<juce::AccessibilityHandler> SourceStrip::Chip::createAccessibilityHandler()
    {
        setDescription(used ? "Used" : "Not used"); // and kept as it changes (refresh)
        return focus::radioHandler(*this, [this] { return chosen(); }, [this] { click(); });
    }

    /** "+ Add modulator" (WP29): its dashed edge and words are in the strip's kept image. A click opens the sources
        without a chip at it in four groups; a choice by name (the MCP's) adds one. */
    class SourceStrip::AddTile final : public juce::Component, public Clickable, public Choosable
    {
    public:
        explicit AddTile(SourceStrip& s) : strip(s)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setWantsKeyboardFocus(true); // WP12: Return and Space as a click
            setTitle("Add modulator");
            setHelpText("Add modulator" + dot + "click: the sources not shown");
        }

        void click() override { strip.showAddMenu(); }
        [[nodiscard]] juce::StringArray choices() const override { return strip.addable(); }
        bool choose(const juce::String& choice, juce::String& said) override
        {
            const auto wanted = choice.trim();
            for (const auto& s : sources::all())
                if (wanted.equalsIgnoreCase(s.name) || wanted.equalsIgnoreCase(sources::lettered(s)) || wanted == s.key)
                {
                    // WP34: Env 1 and Env 2 have no chip; they are the Amp EG and EG cards
                    if (s.key == "env1" || s.key == "env2")
                    {
                        const auto letter = strip.rack.layer() == 1 ? juce::String("B") : juce::String("A");
                        said = s.key == "env1" ? "Env 1 is on the Amp Env card (card." + letter + ".AMPEG)"
                                               : "Env 2 is on the Filter Env card (card." + letter + ".EG)";
                        return false;
                    }
                    const bool had = strip.shownNow.contains(s.key);
                    strip.addSource(s.key);
                    said = sources::lettered(s) + (had ? " (its chip was shown: chosen)" : " (its chip shown and chosen)");
                    return true;
                }
            said = "no source called \"" + wanted + "\"; one of: " + strip.addable().joinIntoString(", ");
            return false;
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

    private:
        SourceStrip& strip;
    };

    /** 0.29.0 (the designer's note of 20 December, item 11): the Mods eye button at the start of the tile row, drawn in
        the strip's kept image (paintEye). A click hides or shows the chosen modulator's card; hidden, only the tile row
        stays in the lane and a tile click chooses without opening the card again. It replaces the card's fold (the
        name's click and the folded line of 24, 0.15.0 to 0.28.0). */
    class SourceStrip::EyeButton final : public juce::Component, public Clickable
    {
    public:
        explicit EyeButton(SourceStrip& s) : strip(s)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setWantsKeyboardFocus(true); // WP12: Return and Space as a click
            setTitle("Show or hide the modulator card");
            follow();
        }

        void click() override { strip.rack.toggleModulatorRow(); }
        /** Its hint and description as the card's state is now. */
        void follow()
        {
            const bool hidden = strip.cardHidden();
            setHelpText(hidden ? "Show the modulator card" + dot + "click" : "Hide the modulator card: only the tiles stay" + dot + "click");
            setDescription(hidden ? "Card hidden" : "Card shown");
        }
        bool keyPressed(const juce::KeyPress& key) override { return focus::isPressKey(key) && (click(), true); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && e.eventComponent == this && getLocalBounds().contains(e.getPosition()))
                click();
        }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

    private:
        SourceStrip& strip;
    };

    juce::Component& SourceStrip::eyeButton() { return *eye; }
    bool SourceStrip::cardHidden() const { return rack.view().modulatorRowFolded; }

    namespace
    {
        /** The eye button's face (the designer's page, item 11): his button (drawCap), in it his two pictures in the
            button's ink, centred together 6 apart: the eye 18 by 12 (an almond of two curves 1.5 wide, the pupil 2.4
            round; struck through from its foot left to its top right while the card is hidden) and the arrow 8 by 5
            (up while shown, down while hidden). */
        void paintEye(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> area, bool hidden)
        {
            const auto& p = skin.colours;
            kit::drawCap(g, skin, area);
            const float eyeW = 18.0f, eyeH = 12.0f, arrowW = 8.0f, arrowH = 5.0f, gap = 6.0f;
            const float x0 = area.getCentreX() - eyeW * 0.5f, y0 = area.getCentreY() - (eyeH + gap + arrowH) * 0.5f;
            const auto at = [x0, y0](float x, float y) { return juce::Point<float>(x0 + x, y0 + y); };
            const juce::PathStrokeType line(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            g.setColour(p.buttonInk);
            juce::Path almond;
            almond.startNewSubPath(at(1.0f, 6.0f));
            almond.quadraticTo(at(9.0f, -3.0f), at(17.0f, 6.0f));
            almond.quadraticTo(at(9.0f, 15.0f), at(1.0f, 6.0f));
            almond.closeSubPath();
            g.strokePath(almond, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered));
            g.fillEllipse(juce::Rectangle<float>(4.8f, 4.8f).withCentre(at(9.0f, 6.0f)));
            if (hidden)
            {
                juce::Path slash;
                slash.startNewSubPath(at(3.0f, 11.0f));
                slash.lineTo(at(15.0f, 1.0f));
                g.strokePath(slash, line);
            }
            const float ax = area.getCentreX() - arrowW * 0.5f, ay = y0 + eyeH + gap;
            juce::Path arrow;
            if (hidden)
            {
                arrow.startNewSubPath(ax + 1.0f, ay + 1.0f);
                arrow.lineTo(ax + 4.0f, ay + 4.0f);
                arrow.lineTo(ax + 7.0f, ay + 1.0f);
            }
            else
            {
                arrow.startNewSubPath(ax + 1.0f, ay + 4.0f);
                arrow.lineTo(ax + 4.0f, ay + 1.0f);
                arrow.lineTo(ax + 7.0f, ay + 4.0f);
            }
            g.strokePath(arrow, line);
            kit::noteDrawn("eye", area, hidden ? "hidden" : "shown");
        }
    }

    SourceStrip::Chip* SourceStrip::chipBeside(const Chip& from, int by)
    {
        std::vector<Chip*> shownChips;
        for (auto& c : chips)
            if (c->isVisible())
                shownChips.push_back(c.get());
        if (shownChips.empty())
            return nullptr;
        int at = 0;
        for (int i = 0; i < static_cast<int>(shownChips.size()); ++i)
            if (shownChips[static_cast<std::size_t>(i)] == &from)
                at = i;
        const int n = static_cast<int>(shownChips.size());
        const int to = by <= -1000 ? 0 : by >= 1000 ? n - 1 : (at + by + n) % n; // round, as the APG's radio group
        return shownChips[static_cast<std::size_t>(to)];
    }

    void SourceStrip::rove()
    {
        // one stop of the keys: the chosen chip, else the first shown
        Chip* stop = nullptr;
        for (auto& c : chips)
            if (c->isVisible() && c->chosen())
                stop = c.get();
        if (stop == nullptr)
            for (auto& c : chips)
                if (stop == nullptr && c->isVisible())
                    stop = c.get();
        for (auto& c : chips)
            c->setWantsKeyboardFocus(c.get() == stop);
    }

    SourceStrip::SourceStrip(Context c, Rack& r) : Section(std::move(c)), rack(r)
    {
        nameRegion("Modulation sources"); // WP12
        for (const auto& s : sources::all())
        {
            chips.push_back(std::make_unique<Chip>(*this, s));
            addChildComponent(*chips.back());
            chips.back()->setHelpText(chips.back()->hint());
        }
        adder = std::make_unique<AddTile>(*this);
        addChildComponent(*adder);
        eye = std::make_unique<EyeButton>(*this);
        addChildComponent(*eye);
        shownUsed.assign(chips.size(), false);
        kept.loads = rack.processor().loadsMade();
    }

    SourceStrip::~SourceStrip()
    {
        for (auto& chip : chips)
            rack.map().remove(*chip);
        rack.map().remove(*adder);
        rack.map().remove(*eye);
    }

    bool SourceStrip::used(int i) const { return chips[static_cast<std::size_t>(i)]->used; }
    bool SourceStrip::shown(int i) const { return shownNow.contains(chips[static_cast<std::size_t>(i)]->source.key); }
    juce::Component& SourceStrip::chip(int i) { return *chips[static_cast<std::size_t>(i)]; }
    juce::Component& SourceStrip::addTile() { return *adder; }

    float SourceStrip::chipWidthFor(int count)
    {
        // WP29's modLane(): the chips and the tile in the lane's room; past the 120s that fit, narrower, down to 88
        // (0.29.0: the room after the eye button)
        const float chipsRoom = tilesRoom - addWidth;
        const auto perLine = [chipsRoom](float w) { return static_cast<int>(std::floor(chipsRoom / (w + chipGap))); };
        if (perLine(chipWidth) >= count)
            return chipWidth;
        return std::max(chipMin, std::floor(chipsRoom / static_cast<float>(std::max(1, count))) - chipGap);
    }

    int SourceStrip::perLineFor(int count)
    {
        return static_cast<int>(std::floor((tilesRoom - addWidth) / (chipWidthFor(count) + chipGap)));
    }

    void SourceStrip::place(float atTop, float height)
    {
        top = atTop;
        laneHeight = height;
        arrange();
        remake();
    }

    void SourceStrip::arrange()
    {
        const int n = shownNow.size();
        const float w = chipWidthFor(n);
        const int fit = perLineFor(n);
        float x = tilesX, y = top + chipPad + tilesDown;
        int i = 0;
        // 0.29.0 (item 11): the eye button at the row's start, the tiles after it (a second line under the tiles)
        rack.map().remove(*eye);
        eye->setBounds(whole({ chipsX, top + chipPad + tilesDown, eyeSize, eyeSize }));
        eye->setVisible(true);
        eye->follow();
        rack.map().add("mods.eye", *eye, [this]
        {
            return cardHidden() ? juce::String("button, the Mods eye, the card hidden: the eye struck through, its arrow down; only the tiles show (a click shows the card)")
                                : juce::String("button, the Mods eye, the card shown: the eye open, its arrow up (a click hides the card; the tiles stay)");
        });
        rack.map().addAlias("modrow.fold", "mods.eye"); // the old fold's name (0.15.0 to 0.28.0) reaches the eye
        for (auto& chip : chips)
        {
            rack.map().remove(*chip);
            const bool on = shownNow.contains(chip->source.key);
            chip->setVisible(on);
            if (! on)
                continue;
            if (i == fit && n > fit) // the second line (WP29)
            {
                x = tilesX;
                y += lineStep;
            }
            chip->place({ x, y, w, chipHeight });
            x += w + chipGap;
            ++i;
            auto& c = *chip;
            rack.map().add("source." + c.source.key, c, [this, &c]
            {
                const auto& view = rack.view();
                return "chip, " + c.source.name + (c.used ? ", used by layer " : ", not used by layer ") + juce::String(rack.layer() == 1 ? "B" : "A")
                       + (view.selectedModulator == c.source.key ? ", chosen" : "") + " (a click chooses it; the drag tool drags it onto a knob)";
            });
        }
        // the tile after the last chip on its line; none while every source has its chip
        rack.map().remove(*adder);
        addArea = { x, y, addWidth, chipHeight };
        const bool any = ! addable().isEmpty();
        adder->setVisible(any);
        adder->setBounds(whole(addArea));
        if (any)
            rack.map().add("source.add", *adder, [this]
            {
                return "button, + Add modulator (a click opens the sources not shown at the tile, in four groups, its rows "
                       "source.add.menu.<name>; or a choice by name: " + addable().joinIntoString(", ") + ")";
            });
    }

    juce::StringArray SourceStrip::addable() const
    {
        juce::StringArray out;
        for (const auto& g : sources::addableBesides(shownNow))
            for (const auto& key : g.keys)
                out.add(sources::lettered(*sources::find(key)));
        return out;
    }

    void SourceStrip::addSource(const juce::String& key)
    {
        if (sources::find(key) == nullptr)
            return;
        kept.keys[static_cast<std::size_t>(rack.layer() == 1 ? 1 : 0)].insert(key);
        rack.chooseSource(key); // the chip shown, chosen, the modulator row on it; no routing (a drag makes one)
        rove();
    }

    void SourceStrip::dropSource(const juce::String& key)
    {
        kept.keys[static_cast<std::size_t>(rack.layer() == 1 ? 1 : 0)].erase(key);
        rove();
    }

    void SourceStrip::showAddMenu()
    {
        Menu::Spec spec;
        spec.head = "Add a modulator to Layer " + juce::String(rack.layer() == 1 ? "B" : "A");
        spec.choice = true;
        spec.mapName = "source.add.menu";
        // WP29's MOD_GROUPS, each a column under its head, the sources with a chip left out, and a group left
        // with none (sources::addableBesides)
        for (const auto& g : sources::addableBesides(shownNow))
        {
            Menu::Column column;
            column.head = g.head;
            for (const auto& key : g.keys)
                for (std::size_t i = 0; i < sources::all().size(); ++i)
                    if (sources::all()[i].key == key)
                    {
                        Menu::Item item;
                        item.text = sources::lettered(sources::all()[i]);
                        item.id = static_cast<int>(i) + 1;
                        column.items.push_back(std::move(item));
                    }
            spec.columns.push_back(std::move(column));
        }
        if (spec.columns.empty())
            return;
        Menu::showFor(*adder, std::move(spec), [this, alive = juce::Component::SafePointer<juce::Component>(this)](int chosen)
        {
            if (alive == nullptr || chosen <= 0 || chosen > static_cast<int>(sources::all().size()))
                return;
            addSource(sources::all()[static_cast<std::size_t>(chosen - 1)].key);
        });
    }

    bool SourceStrip::refresh()
    {
        auto& state = rack.processor().getValueTreeState();
        const int layer = rack.layer();
        // a source that moves something in the layer in view (sources::usedIn)
        const auto used = sources::usedIn(rack.routings(), layer);
        std::vector<bool> nowUsed(chips.size(), false);
        for (std::size_t i = 0; i < chips.size(); ++i)
            nowUsed[i] = used.count(chips[i]->source.id) > 0;
        // the chips: the sources in use and those kept since the last load (sources::tilesOf). The chosen one has no chip
        // of its own (0.11.0 repair): a stored choice not in use, Env 3 from an earlier session, falls to the first in use
        const auto nowShown = sources::tilesOf(kept, used, layer, rack.processor().loadsMade());
        // the chosen chip: the first shown while none of those shown is (a new sound's "env1"), none with none shown
        if (auto& chosen = rack.view().selectedModulator; ! nowShown.contains(chosen))
        {
            chosen = nowShown.isEmpty() ? juce::String() : nowShown[0];
            rack.modulatorChosenAgain();
        }
        bool still = nowUsed != shownUsed || rack.view().selectedModulator != shownChosen || layer != shownLayer;
        if (nowShown != shownNow)
        {
            shownNow = nowShown;
            arrange();
            rove();
            still = true;
        }
        // a second line of chips, or one fewer: the window's height follows (WP29)
        if (const int lines = linesFor(shownNow.size()); lines != rack.view().modulatorLines)
        {
            rack.view().modulatorLines = lines;
            rack.modulatorLinesChanged();
        }
        for (std::size_t i = 0; i < chips.size(); ++i)
            if (chips[i]->refresh(state, layer, nowUsed[i]) || still)
            {
                // its mark from the last record (a line at a value shows from the start), in its new colour
                chips[i]->showLive(lastLive, lastFollower);
                if (chips[i]->marker.isVisible())
                    repaints().ask(chips[i]->marker);
                repaints().ask(*chips[i]);
            }
        shownUsed = nowUsed;
        shownChosen = rack.view().selectedModulator;
        shownLayer = layer;
        return still;
    }

    void SourceStrip::lookAgain()
    {
        if (refresh())
            remake();
        rove();
    }

    void SourceStrip::readValues() { lookAgain(); }

    std::optional<juce::Rectangle<int>> SourceStrip::markArea(int i) const
    {
        const auto& m = chips[static_cast<std::size_t>(i)]->marker;
        if (! m.isVisible() || ! chips[static_cast<std::size_t>(i)]->isVisible())
            return std::nullopt;
        return m.getBounds() + chips[static_cast<std::size_t>(i)]->getPosition();
    }

    void SourceStrip::showLive(const coolsynth::synth::v3::LiveLayer& live, float follower)
    {
        lastLive = live;
        lastFollower = follower;
        for (auto& chip : chips)
            if (chip->isVisible())
                chip->showLive(live, follower);
    }

    void SourceStrip::paintStill(juce::Graphics& g)
    {
        const auto& skin = this->skin();
        const auto& p = skin.colours;
        paintPanel(g);
        // WP29's lane(): 8 round in its tint, its label upright at 20 (Fresh: the envelope's colour; Ice: on a tab of it)
        const juce::Rectangle<float> lane { laneX, top, laneWidth, laneHeight };
        paintLane(g, lane, 10.0f, p.laneModulation); // 0.16.1: the designer's 10
        kit::noteDrawn("lane", lane);
        // WP37: the layout draft's blue, the strip joined to the lane's left edge, 22 wide, the lane's full height.
        // 0.25.0 (D604): the designer's "Layer A modulation" (93 wide in Inter 600 10; the lane 158 high, 86 with the
        // modulator row folded, where "Modulation", 54, stands in for it)
        // 0.29.0 (the designer's note of 20 December, item 9): "Mods", the layer shown by its tab
        Rack::paintLaneLabel(g, skin, "Mods", { laneX, top, stripWidth, laneHeight }, p.laneModulationHue, p.laneModulationHue, true);
        paintEye(g, skin, { chipsX, top + chipPad + tilesDown, eyeSize, eyeSize }, cardHidden()); // 0.29.0 (item 11)
        for (const auto& chip : chips)
        {
            if (! chip->isVisible())
                continue;
            const auto hue = chipHue(skin, chip->source);
            const bool chosen = chip->source.key == shownChosen;
            const auto& a = chip->area;
            // 0.25.0 (D604, the designer's tile, Consolidate.dc.html line 355): 6 round, his screens' glass (135 degrees,
            // #46586a, #1c262e at 40 %, #05080a); the chosen one a 2 px edge in its colour inside and a 2 px ring outside
            // in the dot's ring (his #1f2a31)
            {
                const float len = (a.getWidth() + a.getHeight()) * 0.70710678f * 0.5f * 0.70710678f;
                juce::ColourGradient glass(juce::Colour(0xff46586a), a.getCentre() - juce::Point<float>(len, len), juce::Colour(0xff05080a),
                                           a.getCentre() + juce::Point<float>(len, len), false);
                glass.addColour(0.4, juce::Colour(0xff1c262e));
                g.setGradientFill(glass);
                g.fillRoundedRectangle(a, 6.0f);
            }
            if (chosen)
            {
                g.setColour(hue);
                g.drawRoundedRectangle(a.reduced(1.0f), 5.0f, 2.0f);
                g.setColour(p.dotRing);
                g.drawRoundedRectangle(a.expanded(1.0f), 7.0f, 2.0f);
            }
            const auto name = sources::lettered(chip->source);
            kit::noteDrawn("chip", a, name);
            // its name 7 in, 12 high 27 under its top (0.15.0), in the well's lettering; dim on a kept chip that moves nothing
            const juce::Rectangle<float> nameBox { a.getX() + 7.0f, a.getY() + 27.0f, a.getWidth() - 14.0f, 12.0f };
            letter(g, chipNameFont(), chip->lit() ? p.wellInk : p.wellDim, name, nameBox.getX(), nameBox.getCentreY(), nameBox.getWidth(), juce::Justification::centredLeft);
        }
        if (adder->isVisible())
        {
            // the dashed tile (WP29's plusTile): the envelope's colour on Fresh, the lettering's ink on Ice
            // 0.25.0 (D604): the designer's "+" place, filled in plusFill, dashed in plusDash, lettered in plusInk
            Rack::paintDashedTile(g, addArea, p.plusDash, p.plusFill);
            kit::noteDrawn("add", addArea, "+ Add modulator");
            letter(g, Rack::tileFont(), p.plusInk, "+ Add modulator", addArea.getX(), addArea.getCentreY() - 1.0f, addArea.getWidth(), juce::Justification::centred);
        }
    }

    juce::String SourceStrip::says() const
    {
        juce::StringArray usedNames, shownNames;
        for (const auto& chip : chips)
        {
            if (chip->used)
                usedNames.add(chip->source.name);
            if (chip->isVisible())
                shownNames.add(chip->source.name);
        }
        const auto* chosen = sources::find(rack.view().selectedModulator);
        return "Sources of layer " + juce::String(rack.layer() == 1 ? "B" : "A") + ": the chosen one " + (chosen != nullptr ? chosen->name : juce::String("none"))
               + "; used: " + (usedNames.isEmpty() ? juce::String("none") : usedNames.joinIntoString(", "))
               + "; chips: " + shownNames.joinIntoString(", ") + (adder->isVisible() ? ", + Add modulator" : "");
    }

    // ---- The modulator row ---------------------------------------------------------------------------------------------

    /** A small area of the row a click works: its arrow (the fold), its folded line, a knob's name. */
    class ModulatorRow::Spot final : public juce::Component, public Clickable
    {
    public:
        /** `keys`: the fold and the folded line are stops of the keys (WP12); a knob's name is not. */
        explicit Spot(bool keys = false)
        {
            setWantsKeyboardFocus(keys);
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
        std::function<void()> onClick;
        std::function<void(juce::Graphics&)> look; // drawn live (0.16.0: the Matrix button); none: the row's image shows
        void click() override
        {
            if (onClick)
                onClick();
        }
        void paint(juce::Graphics& g) override
        {
            if (look)
                look(g);
        }
        bool keyPressed(const juce::KeyPress& key) override { return getWantsKeyboardFocus() && focus::isPressKey(key) && (click(), true); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }
    };

    /** The chosen source's picture, large: the chip's by the same rules, stretched to the glass's 92, with the same mark.
        Its glass is in the row's kept image. */
    namespace sources
    {
        void paintPicture(juce::Graphics& g, const kit::Skin& skin, const Source& source, juce::AudioProcessorValueTreeState& state, int layer, double bpm,
                          juce::Rectangle<float> area)
        {
            // 0.35.0: the modulator row's picture drawn large (a modulator's big screen): its box `area.getWidth()` by 40
            // stretched to the area's height
            const auto s = settingsOf(state, source, layer, bpm);
            const auto shape = shapeOf(source, s, area.getWidth());
            const auto colour = source.family == Family::hands ? skin.colours.ink : familyColour(skin, source);
            const bool envelope = source.kind == Kind::envelope || source.kind == Kind::globalEnvelope;
            drawShape(g, skin, shape, area.getWidth(), juce::AffineTransform::scale(1.0f, area.getHeight() / 40.0f).translated(area.getX(), area.getY()),
                      colour, true, envelope);
        }
    }

    class ModulatorRow::Picture final : public juce::Component
    {
    public:
        explicit Picture(ModulatorRow& r) : row(r)
        {
            setInterceptsMouseClicks(false, false);
            addChildComponent(marker);
            // on the dark glass, as the page draws Velocity's line: the hands' sources in the glass's ink, and the mark in the
            // glass's ink in both themes (D397: the lettering's dark ink on silver would not show there)
            marker.fill = [this] { return row.skin().colours.screenInk; };
            marker.edge = [this] { return row.skin().colours.screen; };
            marker.lineColour = [this] { return colour(); };
        }

        ModulatorRow& row;
        const sources::Source* source = nullptr;
        sources::Settings settings;
        sources::Shape shape;
        Marker marker;

        [[nodiscard]] juce::AffineTransform box() const
        {
            return juce::AffineTransform::scale(1.0f, static_cast<float>(getHeight()) / 40.0f);
        }

        bool refresh(juce::AudioProcessorValueTreeState& state, int layer)
        {
            if (source == nullptr)
                return false;
            const auto s = sources::settingsOf(state, *source, layer, row.rack.processor().tempoBpm());
            const auto newShape = sources::shapeOf(*source, s, static_cast<float>(getWidth()));
            if (s == settings && newShape == shape)
                return false;
            settings = s;
            shape = newShape;
            marker.toParent = box();
            marker.stepX1 = static_cast<float>(getWidth()) - 4.0f;
            marker.stepWidth = shape.stepWidth;
            row.repaints().ask(*this);
            return true;
        }

        [[nodiscard]] juce::Colour colour() const
        {
            const auto& p = row.skin().colours;
            return source == nullptr || source->family == sources::Family::hands ? p.screenInk : familyColour(row.skin(), *source);
        }

        void showLive(const coolsynth::synth::v3::LiveLayer& live, float follower)
        {
            if (source == nullptr || source->kind == sources::Kind::step)
                return;
            (void) marker.show(sources::markOf(*source, settings, live, static_cast<float>(getWidth()), follower), row.repaints());
        }

        void paint(juce::Graphics& g) override
        {
            if (source == nullptr || source->kind == sources::Kind::step)
                return;
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(getLocalBounds());
            const bool envelope = source->kind == sources::Kind::envelope || source->kind == sources::Kind::globalEnvelope;
            drawShape(g, row.skin(), shape, static_cast<float>(getWidth()), box(), colour(), true, envelope); // the page fills an envelope
        }
    };

    /** The step sequencer's sixteen bars (the page's .msteps): drag a bar up or down for its step, one undo step a drag; a
        click on its top line makes the step slide, or not; 0.23.0: a click on its foot accents the step, or not. */
    class ModulatorRow::Steps final : public juce::Component
    {
    public:
        class Bar final : public juce::Component, public Settable, public Clickable, public controls::HasFocusOutline
        {
        public:
            /** 0.23.0: its foot, for the MCP's click ("modrow.step.N.accent"): the mouse's click there is the bar's own. */
            struct Foot final : public juce::Component, public Clickable
            {
                explicit Foot(Bar& b) : bar(b)
                {
                    setInterceptsMouseClicks(false, false);
                    setAccessible(false); // the bar's menu has Accent for a screen reader
                }
                void click() override { bar.flipAccent(); }
                Bar& bar;
            };

            Bar(Steps& s, int i) : steps(s), index(i), foot(*this)
            {
                addAndMakeVisible(foot);
                setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
                setTitle("Step " + juce::String(index + 1));
                setWantsKeyboardFocus(true); // WP12: a setting's keys
                setMouseClickGrabsKeyboardFocus(false);
            }

            /** The mark inside its plate (WP12): the next bar is 3 px away. */
            [[nodiscard]] controls::FocusOutline focusOutline() const override
            {
                return { getLocalBounds().toFloat().withHeight(92.0f), 3.0f, true };
            }

            Steps& steps;
            const int index;
            juce::RangedAudioParameter* value = nullptr;
            juce::RangedAudioParameter* slide = nullptr;
            juce::RangedAudioParameter* accent = nullptr; // 0.23.0
            float shownValue = -2.0f;
            bool shownSlide = false;
            bool shownAccent = false;
            bool shownPlayed = true; // within the sequencer's Length (0.9.7, WP23): past it the step is drawn pale
            static constexpr float numberRoom = 14.0f; // under the bar: 5, its number 8 high, 1
            static constexpr float clickRoom = 8.0f;   // the top line's and the foot's: a click there flips Slide, Accent

            bool refresh()
            {
                const float v = value != nullptr ? value->convertFrom0to1(value->getValue()) : 0.0f;
                const bool s = slide != nullptr && slide->getValue() >= 0.5f;
                const bool a = accent != nullptr && accent->getValue() >= 0.5f;
                const bool played = index < steps.length();
                events.changed(*this, v != shownValue || s != shownSlide || a != shownAccent);
                if (v == shownValue && s == shownSlide && a == shownAccent && played == shownPlayed)
                    return false;
                shownValue = v;
                shownSlide = s;
                shownAccent = a;
                shownPlayed = played;
                setHelpText(hint());
                steps.row.repaints().ask(*this);
                return true;
            }

            /** Its words on the hint line (WP11): "Step 5: 40 % · drag · click top: slide · click foot: accent"; past Length
                "Step 12: 40 %, not played (Length 8) · drag · click top: slide · click foot: accent". */
            [[nodiscard]] juce::String hint() const
            {
                auto text = value != nullptr ? value->getCurrentValueAsText().trim() : juce::String();
                if (text.endsWith("%") && ! text.endsWith(" %"))
                    text = text.dropLastCharacters(1).trimEnd() + " %";
                return "Step " + juce::String(index + 1) + (text.isNotEmpty() ? ": " + text : juce::String())
                       + (shownPlayed ? juce::String() : ", not played (Length " + juce::String(steps.length()) + ")") + dot + "drag" + dot
                       + "click top: slide" + dot + "click foot: accent";
            }

            bool setFromOutside(float travel, juce::String& said) override
            {
                if (value == nullptr)
                    return false;
                setTo(travel);
                said = value->getCurrentValueAsText();
                return true;
            }

            /** To `travel` (0 to 1), one undo step: the MCP's click, the screen reader's value, Home and End. */
            void setTo(float travel)
            {
                if (value == nullptr)
                    return;
                auto& model = steps.row.rack.model();
                events.byPlayer();
                model.beginDrag(*value);
                model.dragTo(*value, juce::jlimit(0.0f, 1.0f, travel));
                model.endDrag(*value);
                (void) refresh();
            }

            /** Its value as a screen reader hears it (WP12): "40 %", ", slide" when it slides. */
            [[nodiscard]] juce::String valueWords() const
            {
                auto text = value != nullptr ? value->getCurrentValueAsText().trim() : juce::String();
                if (text.endsWith("%") && ! text.endsWith(" %"))
                    text = text.dropLastCharacters(1).trimEnd() + " %";
                return text + (shownSlide ? ", slide" : "") + (shownAccent ? ", accent" : "");
            }

            /** A setting's keys (WP12): the arrows, Page keys, Home, End, Delete. */
            bool keyPressed(const juce::KeyPress& key) override
            {
                if (value == nullptr)
                    return false;
                const auto step = controls::keyStep(key);
                using K = controls::KeyStep::Kind;
                switch (step.kind)
                {
                    case K::none: return false;
                    case K::by:
                        events.byPlayer();
                        steps.row.rack.model().nudge(*value, step.by);
                        (void) refresh();
                        return true;
                    case K::minimum: setTo(0.0f); return true;
                    case K::maximum: setTo(1.0f); return true;
                    case K::reset:
                        events.byPlayer();
                        steps.row.rack.model().resetToDefault(*value);
                        (void) refresh();
                        return true;
                }
                return false;
            }

            [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

            /** A click: the step slides, or not, one undo step. */
            void click() override
            {
                if (slide == nullptr)
                    return;
                events.byPlayer();
                auto& model = steps.row.rack.model();
                model.beginDrag(*slide);
                model.dragTo(*slide, slide->getValue() >= 0.5f ? 0.0f : 1.0f);
                model.endDrag(*slide);
                (void) refresh();
            }

            /** 0.23.0: a click on its foot: the step accented, or not, one undo step. */
            void flipAccent()
            {
                if (accent == nullptr)
                    return;
                events.byPlayer();
                auto& model = steps.row.rack.model();
                model.beginDrag(*accent);
                model.dragTo(*accent, accent->getValue() >= 0.5f ? 0.0f : 1.0f);
                model.endDrag(*accent);
                (void) refresh();
            }

            void paint(juce::Graphics& g) override
            {
                const auto& p = steps.row.skin().colours;
                // 0.15.0: the bar the component's height less its number's 14 (56 in the card's 70)
                const auto area = getLocalBounds().toFloat().withTrimmedBottom(numberRoom);
                const float mid = std::floor(area.getHeight() * 0.5f);
                // .mst: 22 wide, the screen's ground, a 1 px edge in --track, 3 round; the middle line; the fill from the
                // middle, 2 in from the edge, 46 % of the inside for a whole step; a step that slides has a line across
                // its top; its number under it
                g.setColour(p.screen);
                g.fillRoundedRectangle(area, 3.0f);
                g.setColour(p.line);
                g.drawRoundedRectangle(area.reduced(0.5f), 2.5f, 1.0f);
                g.fillRect(1.0f, mid, area.getWidth() - 2.0f, 1.0f);
                const float v = juce::jlimit(-1.0f, 1.0f, shownValue), h = std::abs(v) * 0.46f * (area.getHeight() - 2.0f);
                // past Length: not played, pale; 0.29.0 (D633): the step sequencer's lime on its well (was the LFOs' colour)
                g.setColour(shownPlayed ? p.seqHue : p.seqHue.withMultipliedAlpha(pastLengthAlpha));
                g.fillRoundedRectangle(3.0f, v >= 0.0f ? mid - h : mid, area.getWidth() - 6.0f, h, 2.0f);
                // both lines in the screens' own ink, the same in both looks: the look's word ink is dark in Ice and did not
                // show on the bar's dark ground (0.23.0)
                if (shownSlide)
                {
                    g.setColour(p.screenInk);
                    g.fillRoundedRectangle(3.0f, 3.0f, area.getWidth() - 6.0f, 2.0f, 1.0f);
                }
                // 0.23.0: a step accented has the same line across its foot
                if (shownAccent)
                {
                    g.setColour(p.screenInk);
                    g.fillRoundedRectangle(3.0f, area.getBottom() - 5.0f, area.getWidth() - 6.0f, 2.0f, 1.0f);
                }
                kit::wordInk(g, p.dim);
                g.setFont(kit::cssFont(kit::Face::mono, 8.0f));
                kit::shapedText(g, juce::String(index + 1), juce::Rectangle<float>(1.0f, area.getBottom() + 5.0f, area.getWidth() - 2.0f, 8.0f), juce::Justification::centred, false);
            }

            void mouseDown(const juce::MouseEvent& e) override
            {
                dragged = false;
                startY = e.position.y;
                startValue = value != nullptr ? value->getValue() : 0.0f;
            }

            void mouseDrag(const juce::MouseEvent& e) override
            {
                if (value == nullptr || e.mods.isPopupMenu())
                    return;
                if (! dragged)
                {
                    if (std::abs(e.position.y - startY) < 2.0f)
                        return;
                    steps.row.rack.model().beginDrag(*value);
                    dragged = true;
                }
                // the bar's inside for the whole travel, from -1 at its foot to 1 at its top
                steps.row.rack.model().dragTo(*value, juce::jlimit(0.0f, 1.0f, startValue - (e.position.y - startY) / (static_cast<float>(getHeight()) - numberRoom - 2.0f)));
                events.byPlayer();
                (void) refresh();
            }

            void mouseUp(const juce::MouseEvent& e) override
            {
                if (dragged && value != nullptr)
                    steps.row.rack.model().endDrag(*value);
                else if (e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                    openMenu(); // WP12: its menu, Slide
                else if (! e.mods.isPopupMenu() && e.position.y <= clickRoom && getLocalBounds().contains(e.getPosition()))
                    click(); // its top line
                else if (! e.mods.isPopupMenu() && e.position.y >= static_cast<float>(getHeight()) - numberRoom - clickRoom
                         && getLocalBounds().contains(e.getPosition()))
                    flipAccent(); // 0.23.0: its foot, its number under it too
                dragged = false;
            }

            /** Its menu (WP12, "modrow.step.N.menu"): Slide, ticked while the step slides; the same as a click on its top;
                0.23.0: Accent, ticked while it is accented, the same as a click on its foot. */
            void openMenu()
            {
                if (slide == nullptr)
                    return;
                Menu::Spec spec;
                spec.head = "Step " + juce::String(index + 1);
                spec.mapName = "modrow.step." + juce::String(index + 1) + ".menu";
                Menu::Column column;
                for (const auto& [id, text, ticked] : { std::tuple<int, const char*, bool> { 1, "Slide", shownSlide }, { 2, "Accent", shownAccent } })
                {
                    if (id == 2 && accent == nullptr)
                        continue;
                    Menu::Item item;
                    item.text = text;
                    item.id = id;
                    item.lens = true;
                    item.ticked = ticked;
                    column.items.push_back(item);
                }
                spec.columns.push_back(std::move(column));
                juce::Component::SafePointer<Bar> self(this);
                Menu::showFor(*this, std::move(spec), [self](int id)
                {
                    if (self == nullptr)
                        return;
                    if (id == 1)
                        self->click();
                    else if (id == 2)
                        self->flipAccent();
                });
            }

            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
            {
                // "Step 5", "40 %, slide", its place 0 to 1 (WP12)
                controls::SettingValue::Source source;
                source.text = [this] { return valueWords(); };
                source.number = [this] { return value != nullptr ? static_cast<double>(value->getValue()) : 0.0; };
                source.set = [this](double v) { setTo(static_cast<float>(v)); };
                source.readOnly = [this] { return value == nullptr; };
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider,
                                                                    juce::AccessibilityActions().addAction(juce::AccessibilityActionType::showMenu, [this] { openMenu(); }),
                                                                    juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
            }

            void resized() override
            {
                const float footTop = static_cast<float>(getHeight()) - numberRoom - clickRoom;
                foot.setBounds(juce::Rectangle<float>(0.0f, footTop, static_cast<float>(getWidth()), static_cast<float>(getHeight()) - footTop).toNearestInt());
            }

            Foot foot;

        private:
            bool dragged = false;
            float startY = 0.0f, startValue = 0.0f;
            controls::ValueEvents events;
        };

        explicit Steps(ModulatorRow& r) : row(r)
        {
            setInterceptsMouseClicks(false, true);
            for (int i = 0; i < 16; ++i)
            {
                bars.push_back(std::make_unique<Bar>(*this, i));
                addAndMakeVisible(*bars.back());
                bars.back()->setBounds(25 * i, 0, 22, static_cast<int>(stepsHeight));
            }
        }

        void bind(int layer)
        {
            auto& state = row.rack.processor().getValueTreeState();
            const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
            lengthParameter = state.getParameter(pv::stepParameterId(part, "length"));
            for (int i = 0; i < 16; ++i)
            {
                auto& bar = *bars[static_cast<std::size_t>(i)];
                bar.value = state.getParameter(pv::stepParameterId(part, "s" + juce::String(i + 1)));
                bar.slide = state.getParameter(pv::stepParameterId(part, "slide" + juce::String(i + 1)));
                bar.accent = state.getParameter(pv::stepParameterId(part, "accent" + juce::String(i + 1)));
                bar.shownValue = -2.0f;
                (void) bar.refresh();
                bar.setHelpText(bar.hint());
            }
        }

        void refresh()
        {
            for (auto& bar : bars)
                (void) bar->refresh();
        }

        /** The steps the sequencer plays, 1 to 16: its Length. */
        [[nodiscard]] int length() const
        {
            return lengthParameter != nullptr ? juce::jlimit(1, 16, juce::roundToInt(lengthParameter->convertFrom0to1(lengthParameter->getValue()))) : 16;
        }

        ModulatorRow& row;
        std::vector<std::unique_ptr<Bar>> bars;
        juce::RangedAudioParameter* lengthParameter = nullptr;
    };

    /** 0.18.1, the designer's cs-amount: one of the source's modulations as a short bar from its middle, the target's name
        and the amount under it. It sets the amount as that modulation's row in the Matrix list does: a drag left or right
        (220 for the whole travel, the Matrix's, so the two move alike; Shift a quarter as fast), one undo step a drag; a
        double-click its default; Ctrl-click or Return types; the wheel and the keys step. With none it is dim. */
    class ModulatorRow::Amount final : public juce::Component, public Settable
    {
    public:
        explicit Amount(ModulatorRow& r) : row(r)
        {
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(true);
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        }

        static constexpr float dragWidth = 220.0f, fineDivisor = 4.0f, wheelStep = 1.0f / 50.0f;

        [[nodiscard]] const coolsynth::ui::RoutingRow* routing() const
        {
            return juce::isPositiveAndBelow(row.barShown, static_cast<int>(row.barRows.size())) ? &row.barRows[static_cast<std::size_t>(row.barShown)] : nullptr;
        }
        [[nodiscard]] juce::RangedAudioParameter* parameter() const
        {
            const auto* r = routing();
            return r != nullptr ? row.rack.amountParameterOf(*r) : nullptr;
        }
        /** The amount now, -1 to 1, from its setting. */
        [[nodiscard]] float amountNow() const
        {
            auto* p = parameter();
            return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f;
        }
        /** The value as the Matrix letters it: the setting's own text (D378); none on the empty bar. */
        [[nodiscard]] juce::String text() const
        {
            auto* p = parameter();
            return p != nullptr ? p->getCurrentValueAsText() : juce::String();
        }
        /** The words under the bar: the target fitted to its room, or the empty bar's "None". */
        [[nodiscard]] std::pair<juce::String, juce::Font> nameLettered() const
        {
            const auto* r = routing();
            if (r == nullptr)
                return { "None", Knob::nameFont() };
            return fitAmountName(targetWords(*r), r->targetSetting, row.barRows.size() > 1);
        }
        /** "VA 2 Detune" from "A · VA 2 · Detune": the layer's letter off, as the designer letters it. */
        static juce::String targetWords(const coolsynth::ui::RoutingRow& r)
        {
            return r.targetName.fromFirstOccurrenceOf(dot, false, false).replace(dot, " ");
        }

        // in its own coordinates: the bar's 68 from amountWordsOver, its words in the 80
        [[nodiscard]] juce::Rectangle<float> track() const { return { amountWordsOver + amountTrackInset, amountTrackTop, amountWidth - 2.0f * amountTrackInset, amountTrackHeight }; }
        [[nodiscard]] juce::Rectangle<float> nameLine() const { return { 0.0f, 45.0f, static_cast<float>(getWidth()), 10.35f }; }
        [[nodiscard]] juce::Rectangle<float> valueLine() const { return { 0.0f, 56.35f, static_cast<float>(getWidth()), 11.5f }; }
        [[nodiscard]] juce::Rectangle<float> nameBox() const
        {
            const auto [words, font] = nameLettered();
            const float w = widthOf(font, words) + (row.barRows.size() > 1 ? menuRoom : 0.0f);
            return nameLine().withSizeKeepingCentre(w, capHeightOf(font));
        }
        [[nodiscard]] juce::Rectangle<float> valueBox() const
        {
            const auto words = text();
            return words.isEmpty() ? juce::Rectangle<float>() : valueLine().withSizeKeepingCentre(widthOf(Knob::numberFont(), words), capHeightOf(Knob::numberFont()));
        }
        static constexpr float menuRoom = 8.0f; // a choice's triangle (4 wide since 0.18.4), 3 after the name

        /** Reads its setting and repaints when what it shows moved; its hint as the Matrix row's. */
        void refresh(bool force)
        {
            const auto now = amountNow();
            const auto words = text() + "|" + nameLettered().first + "|" + juce::String(row.barRows.size()) + "|" + juce::String(row.barShown);
            if (! force && now == shownAmount && words == shownWords)
                return;
            events.changed(*this, painted && now != shownAmount);
            painted = true;
            shownAmount = now;
            shownWords = words;
            const auto& source = row.shown != nullptr ? row.shown->name : juce::String();
            if (const auto* r = routing())
            {
                const auto head = source + arrowWord() + r->targetName;
                setTitle(head);
                setHelpText(head + ": " + text() + dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset" + dot + "Ctrl-click: type" + dot + "wheel: step"
                            + (r->slotEmpty ? dot + "idle: slot empty" : juce::String()));
            }
            else
            {
                setTitle(source + " amount");
                setHelpText(source + ": no modulation yet" + dot + "drag its tile onto a knob to make one");
            }
            if (isVisible())
                row.rack.repaints().ask(*this);
        }

        void paint(juce::Graphics& g) override
        {
            // his bar: the track in --cs-track, the fill from the middle in the source's colour, his ink tick 2 by 12 in the
            // middle; dim with nothing to show (the idle opacity); the name and the value on the knobs' lines
            const auto& skin = row.skin();
            const auto& p = skin.colours;
            const bool none = routing() == nullptr;
            const auto t = track();
            kit::noteDrawn("bar", t);
            if (none)
                g.beginTransparencyLayer(Knob::idleOpacity);
            g.setColour(p.track);
            g.fillRoundedRectangle(t, t.getHeight() * 0.5f);
            const float half = t.getWidth() * 0.5f, mid = t.getCentreX(), a = juce::jlimit(-1.0f, 1.0f, shownAmount);
            if (! none && a != 0.0f)
            {
                g.setColour(row.shown != nullptr ? familyColour(skin, *row.shown) : p.lfo);
                g.fillRoundedRectangle(juce::Rectangle<float>(std::min(mid, mid + a * half), t.getY(), std::abs(a) * half, t.getHeight()), t.getHeight() * 0.5f);
            }
            g.setColour(p.ink);
            g.fillRoundedRectangle(juce::Rectangle<float>(mid - 1.0f, t.getCentreY() - 6.0f, 2.0f, 12.0f), 1.0f);
            if (none)
                g.endTransparencyLayer();
            const auto [words, font] = nameLettered();
            const auto box = nameBox();
            letter(g, font, none ? p.dim : p.ink, words, box.getX(), box.getCentreY());
            // a choice: the menu's triangle after the name; 0.18.4: the tab row's menus' size (em 10, 4 by 2.8, was 7) in
            // the name's own ink, 3 after the name, inside the box
            if (row.barRows.size() > 1)
                triangle(g, none ? p.dim : p.ink, { box.getRight() - menuRoom * 0.5f + 1.0f, box.getCentreY() + 0.5f }, 10.0f, true);
            if (typingBox == nullptr && ! none)
                letter(g, Knob::numberFont(), p.ink, text(), 0.0f, valueLine().getCentreY(), static_cast<float>(getWidth()), juce::Justification::centred);
            // 0.22.0 (D591): with several, how many, under the value where the name's menu chooses ("1 of 3"); the card's
            // two lines that counted them went
            if (row.barRows.size() > 1)
            {
                letter(g, type::silk(), p.dim, countWords(), 0.0f, countLine().getCentreY(), static_cast<float>(getWidth()), juce::Justification::centred);
            }
        }

        [[nodiscard]] juce::Rectangle<float> countLine() const { return { 0.0f, 68.5f, static_cast<float>(getWidth()), 10.0f }; }
        /** "1 of 3": the modulation shown and how many the bar can show. */
        [[nodiscard]] juce::String countWords() const
        {
            return juce::String(row.barShown + 1) + " of " + juce::String(static_cast<int>(row.barRows.size()));
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            downX = e.position.x;
            dragStart = amountNow(); // as it is now: an undo may have moved it since the last frame
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            auto* p = parameter();
            if (p == nullptr || e.mods.isPopupMenu())
                return;
            const float dx = e.position.x - downX;
            downX = e.position.x;
            if (dx == 0.0f)
                return;
            if (! dragging)
            {
                held = p;
                row.rack.model().beginDrag(*p); // at the first movement: a click alone is no undo step
                dragging = true;
            }
            else if (p != held)
                return;
            dragStart = juce::jlimit(-1.0f, 1.0f, dragStart + dx * 2.0f / dragWidth / (e.mods.isShiftDown() ? fineDivisor : 1.0f));
            events.byPlayer();
            row.rack.routings().setAmount(*routing(), dragStart);
            refresh(false);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            const bool clicked = ! dragging && getLocalBounds().contains(e.getPosition());
            if (auto* p = std::exchange(held, nullptr); dragging && p != nullptr)
                row.rack.model().endDrag(*p);
            dragging = false;
            if (clicked && e.mods.isCommandDown() && ! e.mods.isPopupMenu() && parameter() != nullptr)
                openTyping(); // Ctrl-click types, as on a knob and the Matrix's bar
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            auto* p = parameter();
            if (p == nullptr || e.mods.isPopupMenu())
                return;
            events.byPlayer();
            row.rack.routings().setAmount(*routing(), p->convertFrom0to1(p->getDefaultValue())); // one undo step
            refresh(false);
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            auto* p = parameter();
            if (p == nullptr)
                return;
            if (const int steps = Knob::wheelNotches(wheel, wheelSum); steps != 0)
            {
                events.byPlayer();
                row.rack.model().nudge(*p, static_cast<float>(steps) * wheelStep);
                refresh(false);
            }
        }

        bool keyPressed(const juce::KeyPress& key) override
        {
            auto* p = parameter();
            if (p == nullptr)
                return false;
            if (key == juce::KeyPress::returnKey)
            {
                openTyping();
                return true;
            }
            const auto step = controls::keyStep(key, 0, true);
            using K = controls::KeyStep::Kind;
            switch (step.kind)
            {
                case K::none: return false;
                case K::by:
                    events.byPlayer();
                    row.rack.model().nudge(*p, p->convertTo0to1(juce::jlimit(-1.0f, 1.0f, amountNow() + step.by)) - p->getValue());
                    break;
                case K::minimum: setAmountTo(-1.0f); break;
                case K::maximum: setAmountTo(1.0f); break;
                case K::reset: setAmountTo(0.0f); break;
            }
            refresh(false);
            return true;
        }

        /** To `a` (-1 to 1), one undo step. */
        void setAmountTo(float a)
        {
            auto* p = parameter();
            if (p == nullptr)
                return;
            events.byPlayer();
            row.rack.model().beginDrag(*p);
            row.rack.routings().setAmount(*routing(), juce::jlimit(-1.0f, 1.0f, a));
            row.rack.model().endDrag(*p);
            refresh(false);
        }

        bool setFromOutside(float travel, juce::String& said) override
        {
            // the MCP's click with a value: 0 to 1 of the bar, 0.5 none, as the Matrix's amounts
            if (parameter() == nullptr)
            {
                said = "the bar shows no modulation";
                return false;
            }
            setAmountTo(juce::jlimit(0.0f, 1.0f, travel) * 2.0f - 1.0f);
            said = "set to " + text();
            return true;
        }

        /** A typed amount, read as the setting reads it ("-35", "-35 %"); words are refused, as on the Matrix's bar. */
        bool setTypedText(const juce::String& typed)
        {
            auto* p = parameter();
            const auto t = typed.trim().removeCharacters("% ");
            if (p == nullptr || t.isEmpty())
                return false;
            if (! t.containsOnly("+-.0123456789"))
            {
                row.rack.model().refuse(Knob::refusalOf(getTitle(), typed));
                return false;
            }
            events.byPlayer();
            row.rack.routings().setAmount(*routing(), p->convertFrom0to1(p->getValueForText(typed)));
            refresh(false);
            return true;
        }

        [[nodiscard]] bool typing() const noexcept { return typingBox != nullptr; }

        void openTyping()
        {
            if (typingBox != nullptr)
                return;
            retiredBox.reset();
            typingBox = Knob::makeTypingBox(row.skin()); // the knob's box (D394), on the value's line
            auto& editor = *typingBox;
            const auto place = [this]
            {
                const float w = kit::shapedWidth(Knob::numberFont(), typingBox->getText()) + 10.0f;
                typingBox->setBounds(juce::Rectangle<float>(w, 15.0f).withCentre(valueLine().getCentre()).toNearestInt());
            };
            editor.setTitle(getTitle() + " value");
            editor.setText(text(), false);
            editor.onTextChange = place;
            editor.setSelectAllWhenFocused(true);
            editor.onReturnKey = [this]
            {
                const auto typed = typingBox->getText();
                if (typed.trim().isNotEmpty() && ! setTypedText(typed))
                {
                    if (typingBox != nullptr)
                        typingBox->selectAll();
                    return;
                }
                closeTyping();
            };
            editor.onEscapeKey = [this] { closeTyping(); };
            editor.onFocusLost = [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<Amount>(this)] { if (safe != nullptr) safe->closeTyping(); }); };
            place();
            addAndMakeVisible(editor);
            editor.grabKeyboardFocus();
            repaint();
        }

        void closeTyping()
        {
            if (typingBox == nullptr)
                return;
            const bool hadKeys = typingBox->hasKeyboardFocus(true);
            retiredBox = std::move(typingBox);
            removeChildComponent(retiredBox.get());
            if (hadKeys)
                grabKeyboardFocus();
            repaint();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            // a slider from -100 % to +100 % by 1 %, as the Matrix's bar (WP12)
            controls::SettingValue::Source source;
            source.text = [this] { const auto t = text(); return t.isNotEmpty() ? t : juce::String("None"); }; // the empty bar: its word
            source.number = [this] { return static_cast<double>(amountNow()); };
            source.set = [this](double v) { setAmountTo(static_cast<float>(v)); };
            source.type = [this](const juce::String& t) { return setTypedText(t); };
            source.readOnly = [this] { return parameter() == nullptr; };
            source.minimum = -1.0;
            source.maximum = 1.0;
            source.interval = 0.01;
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<controls::SettingValue>(std::move(source)) });
        }

        static juce::String arrowWord() { return juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 ")); }

        float shownAmount = 0.0f;

    private:
        ModulatorRow& row;
        juce::String shownWords;
        bool painted = false, dragging = false;
        float dragStart = 0.0f, downX = 0.0f, wheelSum = 0.0f;
        juce::RangedAudioParameter* held = nullptr;
        std::unique_ptr<juce::TextEditor> typingBox, retiredBox;
        controls::ValueEvents events;
    };

    std::pair<juce::String, juce::Font> ModulatorRow::fitAmountName(const juce::String& target, const juce::String& setting, bool menu)
    {
        // his 80 (the bar's 68 and 6 past each side), less the triangle of a choice; Inter as the knobs' names, made
        // smaller down to 8; past that the setting alone ("Detune"), made smaller as far as it needs: never cut
        const float room = amountWidth + 2.0f * amountWordsOver - (menu ? Amount::menuRoom : 0.0f);
        const auto base = Knob::nameFont();
        if (const auto font = fittedTo(base, target, room); font.getHeight() >= base.getHeight() * (8.0f / Knob::nameSize) - 0.001f || setting.isEmpty())
            return { target, font };
        return { setting, fittedTo(base, setting, room) };
    }

    ModulatorRow::ModulatorRow(Context c, Rack& r) : Section(std::move(c)), rack(r)
    {
        picture = std::make_unique<Picture>(*this);
        addChildComponent(*picture);
        steps = std::make_unique<Steps>(*this);
        addChildComponent(*steps);
        arrow = std::make_unique<Spot>(true);
        foldLine = std::make_unique<Spot>(true);
        for (auto* s : { arrow.get(), foldLine.get() })
        {
            addChildComponent(*s);
            s->onClick = [this] { rack.toggleModulatorRow(); };
        }
        arrow->setHelpText("Modulator" + dot + "click: collapse");
        foldLine->setHelpText("Modulator" + dot + "click: expand");
        arrow->setTitle("Modulator row"); // WP12
        foldLine->setTitle("Modulator row");
        picture->setAccessible(false); // it only moves (WP12)
        // 0.25.0 (D604): the head's power dot, drawn in the kept image; read only, no mouse
        powerDot = std::make_unique<juce::Component>();
        powerDot->setInterceptsMouseClicks(false, false);
        powerDot->setAccessible(false);
        addChildComponent(*powerDot);
        rack.map().add("modrow.dot", *powerDot, [this]
        {
            if (shown == nullptr || folded)
                return juce::String("power dot, not drawn (no card shown)");
            return juce::String("power dot, ") + (sourceMoves() ? "lit: " + shown->name + " moves something in the layer" : "off: " + shown->name + " moves nothing in the layer")
                   + " (read only)";
        });
        // the Matrix button (0.16.0, the designer's board): the small buttons' fill, "Matrix" in Inter 9 semibold, as Fold
        matrix = std::make_unique<Spot>(true);
        addChildComponent(*matrix);
        matrix->setTitle("Matrix");
        // 0.28.0 (D630, the owner's "Lit button goes back"): on the Matrix tab it is lit as a small button that is on (the
        // library row's play: drawCap hot, hotInk), reads "‹ Back to Layer A" and goes back to that layer's tab
        matrix->onClick = [this]
        {
            if (matrixLit())
                rack.backToLayer();
            else
                showInMatrix();
        };
        matrix->look = [this](juce::Graphics& g)
        {
            const auto& skin = this->skin();
            const auto box = matrix->getLocalBounds().toFloat();
            const bool lit = matrixLit();
            kit::drawCap(g, skin, box, lit, true);
            letter(g, kit::cssFont(kit::Face::labelBold, 9.0f, 0.0f), lit ? skin.colours.hotInk : skin.colours.buttonInk, matrixWords(), 0.0f,
                   box.getCentreY(), box.getWidth(), juce::Justification::centred);
        };
        // 0.35.0 (the drawing edit-eq-step-2026-12-23): the Step Seq's "›", a small button after Matrix: its big screen
        stepOpen = std::make_unique<Spot>(true);
        addChildComponent(*stepOpen);
        stepOpen->setTitle("Open the Step Seq's big screen");
        stepOpen->onClick = [this]
        {
            if (shown != nullptr && shown->kind == sources::Kind::step)
                rack.openLfoScreen("step", shownLayer);
            else if (shown != nullptr) // 0.35.0: any other modulator without a screen of its own: the generic big screen
                (void) rack.openModulatorScreen(shown->key, shownLayer, settings);
        };
        stepOpen->look = [this](juce::Graphics& g)
        {
            const auto& skin = this->skin();
            const auto box = stepOpen->getLocalBounds().toFloat();
            kit::drawCap(g, skin, box, false, true);
            letter(g, kit::cssFont(kit::Face::labelBold, 11.0f, 0.0f), skin.colours.buttonInk, juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")), 0.0f,
                   box.getCentreY(), box.getWidth(), juce::Justification::centred);
        };
        // 0.18.1: the amount bar and its name, a menu with several modulations (a spot over the name, on top of the bar)
        amount = std::make_unique<Amount>(*this);
        addChildComponent(*amount);
        amountName = std::make_unique<Spot>(false);
        addChildComponent(*amountName);
        amountName->setTitle("Modulation shown");
        amountName->onClick = [this] { showAmountMenu(); };
    }

    void ModulatorRow::showInMatrix()
    {
        if (shown == nullptr)
            return;
        // 0.18.1 (TODO 68): the modulation the bar shows; with none, as KnobBox::showInMatrix: the first routing the player
        // made from the source in this layer, else the first the engine always makes; none: the Matrix tab alone
        std::optional<coolsynth::ui::RoutingRow> chosen;
        if (const auto* onBar = amount->routing())
            chosen = *onBar;
        else
            for (const auto& r : rack.routings().rows())
                if (r.layer == shownLayer && r.source == shown->id && ! r.stale
                    && (! chosen.has_value() || (chosen->kind == coolsynth::ui::RoutingRow::Kind::builtIn && r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)))
                    chosen = r;
        rack.fold();
        rack.showRouting(chosen);
    }

    juce::String ModulatorRow::amountKeyOf() const
    {
        return juce::String(shownLayer == 1 ? "B " : "A ") + (shown != nullptr ? shown->key : juce::String());
    }

    void ModulatorRow::readAmountRows()
    {
        // the layer's matrix rows and effect routes from the source, in the Matrix's order (a fixed connection has no
        // amount to set); the one the view keeps for this layer and source, else the first
        barRows.clear();
        if (shown != nullptr)
            for (const auto& r : rack.routings().rows())
                if (r.layer == shownLayer && r.source == shown->id && r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                    barRows.push_back(r);
        const auto keptChoice = rack.view().amountBarShows[amountKeyOf()];
        barShown = barRows.empty() ? -1 : 0;
        for (std::size_t i = 0; i < barRows.size(); ++i)
            if (keptChoice == (barRows[i].kind == coolsynth::ui::RoutingRow::Kind::matrix ? "m" : "e") + juce::String(barRows[i].index + 1))
                barShown = static_cast<int>(i);
    }

    void ModulatorRow::showAmountOf(int index)
    {
        if (! juce::isPositiveAndBelow(index, static_cast<int>(barRows.size())))
            return;
        const auto& r = barRows[static_cast<std::size_t>(index)];
        rack.view().amountBarShows.set(amountKeyOf(), (r.kind == coolsynth::ui::RoutingRow::Kind::matrix ? "m" : "e") + juce::String(r.index + 1));
        barShown = index;
        placeAmount();
        remake();
    }

    void ModulatorRow::showAmountMenu()
    {
        // a choice of the modulations, the one shown ticked, each by its target as the Matrix names it; `modrow.amount.menu`
        if (barRows.size() < 2)
            return;
        Menu::Spec spec;
        spec.head = "Show on the bar";
        spec.choice = true;
        spec.mapName = "modrow.amount.menu";
        Menu::Column column;
        for (std::size_t i = 0; i < barRows.size(); ++i)
        {
            Menu::Item item;
            item.text = Amount::targetWords(barRows[i]);
            item.id = static_cast<int>(i) + 1;
            item.ticked = static_cast<int>(i) == barShown;
            column.items.push_back(item);
        }
        spec.columns.push_back(std::move(column));
        juce::Component::SafePointer<ModulatorRow> self(this);
        Menu::showFor(*amountName, std::move(spec), [self](int id)
        {
            if (self != nullptr && id > 0)
                self->showAmountOf(id - 1);
        });
    }

    float ModulatorRow::amountLeft() const
    {
        // 1 before where the knobs started (his 126 on the card); the step sequencer's after its bars
        return contentX + (shown != nullptr && shown->kind == sources::Kind::step ? stepKnobsX : knobsX) - 1.0f;
    }

    bool ModulatorRow::sourceMoves() const
    {
        if (shown == nullptr)
            return false;
        for (const auto& r : rack.routings().rows())
            if (r.layer == shownLayer && r.source == shown->id && ! r.bypassed)
                return true;
        return false;
    }

    juce::StringArray ModulatorRow::unusedWords() const
    {
        // 0.22.0 (D591): no Matrix connection and no effect route, so no bar; Velocity and the Mod wheel move what their
        // knobs say all the same
        if (folded || ! hasAmount() || ! barRows.empty())
            return {};
        return sources::idleWords(*shown);
    }

    void ModulatorRow::placeAmount()
    {
        const bool on = ! folded && hasAmount() && ! barRows.empty(); // 0.22.0 (D591): no bar without a connection
        amount->setVisible(on);
        rack.map().remove(*amount);
        rack.map().remove(*amountName);
        amountName->setVisible(on && barRows.size() > 1);
        if (! on)
            return;
        // 0.22.0: 80 high, the count "1 of 3" on a line under the value with several
        amount->setBounds(whole({ amountLeft() - amountWordsOver, top + knobTop, amountWidth + 2.0f * amountWordsOver, 80.0f }));
        amount->refresh(true);
        amountName->setBounds(whole(amount->nameBox().expanded(2.0f, 3.0f) + amount->getPosition().toFloat()));
        amountName->setHelpText(shown->name + dot + "click: choose the modulation the bar shows");
        rack.map().add("modrow.amount", *amount, [this]
        {
            const auto* r = amount->routing();
            if (r == nullptr)
                return "amount bar, empty (" + shown->name + " modulates nothing yet; drag its tile onto a knob to make one)";
            return "amount bar, " + shown->name + Amount::arrowWord() + r->targetName + " = " + amount->text() + " (printed \"" + amountNameLettered()
                   + "\"; a value from 0 to 1 sets it, 0.5 none"
                   + (barRows.size() > 1 ? "; " + amount->countWords() + " printed under it, " + juce::String(static_cast<int>(barRows.size())) + " modulations, the name chooses"
                                         : juce::String()) + ")";
        });
        if (barRows.size() > 1)
            rack.map().add("modrow.amount.name", *amountName, [this]
            {
                juce::StringArray all;
                for (const auto& r : barRows)
                    all.add(Amount::targetWords(r));
                return "menu button, the modulation the bar shows: " + Amount::targetWords(barRows[static_cast<std::size_t>(barShown)]) + " (a click opens the choice of "
                       + all.joinIntoString(", ") + ")";
            });
    }

    juce::String ModulatorRow::amountNameLettered() const { return amount->nameLettered().first; }
    juce::String ModulatorRow::amountValueText() const { return amount->text(); }
    juce::Rectangle<float> ModulatorRow::amountTrackArea() const { return amount->isVisible() ? amount->track() + amount->getPosition().toFloat() : juce::Rectangle<float>(); }
    juce::Rectangle<float> ModulatorRow::amountNameArea() const { return amount->isVisible() ? amount->nameBox() + amount->getPosition().toFloat() : juce::Rectangle<float>(); }
    juce::Rectangle<float> ModulatorRow::amountValueArea() const { return amount->isVisible() ? amount->valueBox() + amount->getPosition().toFloat() : juce::Rectangle<float>(); }

    juce::Rectangle<int> ModulatorRow::matrixArea() const { return matrix->isVisible() ? matrix->getBounds() : juce::Rectangle<int>(); }

    bool ModulatorRow::matrixLit() const { return rack.modulationOnly(); }

    juce::String ModulatorRow::matrixWords() const
    {
        if (! matrixLit())
            return "Matrix";
        return juce::String(juce::CharPointer_UTF8("\xe2\x80\xb9 Back to Layer ")) + (rack.view().lastLayerTab == 1 ? "B" : "A");
    }

    void ModulatorRow::placeLfoEditor(bool on)
    {
        // 0.33.0 (D661): the LFO's picture: a drawn shape edited on it while every two handles are 8 px or more apart
        // (and it shows one plain cycle); else, or with another shape, a click opens the big screen
        if (lfoEdit != nullptr)
            rack.map().remove(*lfoEdit);
        if (! on || shown == nullptr)
        {
            if (lfoEdit != nullptr)
            {
                removeChildComponent(lfoEdit.get());
                lfoEdit.reset();
            }
            lfoEditPrefix.clear();
            return;
        }
        const auto key = lfoName(*shown);
        const int layer = shownLayer;
        const auto prefix = pv::lfoParameterId(layer == 1 ? pv::Part::b : pv::Part::a, key, "");
        if (lfoEdit == nullptr || lfoEditPrefix != prefix)
        {
            if (lfoEdit != nullptr)
                removeChildComponent(lfoEdit.get());
            pictureEdit::Context c;
            c.parameter = [this](const juce::String& id) { return rack.parameter(id); };
            c.skin = [this]() -> const kit::Skin& { return skin(); };
            c.open = [this, key, layer] { rack.openLfoScreen(key, layer); };
            c.where = juce::String(layer == 1 ? "B" : "A") + dot + shown->name;
            lfoEdit = std::make_unique<pictureEdit::LfoEditor>(std::move(c), false, prefix, [this, key, layer] { return rack.lfoGrid(layer, key); });
            lfoEdit->cycleShown = [this] { return ! sources::lfoTimeOf(picture->settings, 4.0f, static_cast<float>(picture->getWidth()) - 4.0f).marked; };
            addAndMakeVisible(*lfoEdit);
            lfoEditPrefix = prefix;
        }
        lfoEdit->setPicture(picture->getBounds());
        lfoEdit->toFront(false);
        auto* editor = lfoEdit.get();
        rack.map().add("modrow.picture", *editor, [editor] { return editor->says(); });
    }

    ModulatorRow::~ModulatorRow()
    {
        if (lfoEdit != nullptr)
            rack.map().remove(*lfoEdit);
        rack.map().remove(*this);
        rack.map().remove(*arrow);
        rack.map().remove(*foldLine);
        rack.map().remove(*powerDot);
        rack.map().remove(*matrix);
        rack.map().remove(*stepOpen);
        rack.map().remove(*amount);
        rack.map().remove(*amountName);
        for (auto& k : pool)
        {
            rack.map().remove(*k);
            for (auto& part : k->parts)
                rack.map().remove(*part);
        }
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& c : counts)
            rack.map().remove(*c);
        for (auto& b : steps->bars)
            rack.map().remove(*b);
    }

    std::vector<Knob*> ModulatorRow::knobs() const
    {
        std::vector<Knob*> out;
        for (int i = 0; i < used; ++i)
            out.push_back(pool[static_cast<std::size_t>(i)].get());
        return out;
    }

    float ModulatorRow::knobX(int i) const
    {
        // a knob's .kb (48) 2 in its box of 52 (0.15.0); the step sequencer's after its bars and the hair line's 17; 0.18.1:
        // after the amount bar and its hair line, his first box at 229.75
        const float start = (shown != nullptr && shown->kind == sources::Kind::step ? stepKnobsX : knobsX) + (hasAmount() ? amountShift : 0.0f) + 2.0f;
        const float x = contentX + start + knobStep * static_cast<float>(i);
        return x + (drawnCount > 0 && i >= drawnCount ? sepShift : 0.0f);
    }

    void ModulatorRow::place(float atTop, bool foldedNow)
    {
        top = atTop;
        folded = foldedNow;
        rack.map().remove(*foldLine);
        rack.map().remove(*matrix);
        if (! folded)
            rack.map().add("modrow.matrix", *matrix, [this]
            {
                if (matrixLit()) // 0.28.0 (D630)
                    return "button, " + matrixWords() + ", lit (the Matrix tab is open; a click goes back to Layer "
                           + juce::String(rack.view().lastLayerTab == 1 ? "B" : "A") + ")";
                return "button, Matrix (a click opens the Matrix tab at " + (shown != nullptr ? shown->name : juce::String("the source"))
                       + ": its first modulation in this layer selected)";
            });
        // the row itself, for its menu (WP11): `modrow`, the one in view
        rack.map().remove(*this);
        if (! folded)
            rack.map().add("modrow", *this, [this]
            {
                return "the modulator row, " + (shown != nullptr ? shown->name : juce::String("no source"))
                       + (coolsynth::ui::clip::Spot::ofSource(shown != nullptr ? shown->key : juce::String(), rack.layer()).has_value()
                              ? " (a right-click opens its menu: Copy, Paste, Reset)" : juce::String());
            });
        // 0.29.0 (item 11): the card has no fold of its own; the Mods eye ("mods.eye", "modrow.fold" its old name) hides it
        (void) refresh(true);
    }

    bool ModulatorRow::refresh(bool force)
    {
        const auto* now = sources::find(rack.view().selectedModulator);
        const int layer = rack.layer();
        // what it moves: the routings of the layer in view with it as their source
        juce::StringArray targets;
        bool builtIn = false;
        if (now != nullptr)
            for (const auto& row : rack.routings().rows())
                // 0.22.0 (D591): a Matrix connection or effect route at 0 counts, as the bar shows it; a fixed one at 0 moves nothing
                if (row.layer == layer && row.source == now->id && ! row.stale && row.targetName.isNotEmpty()
                    && (row.amount != 0.0f || row.kind != coolsynth::ui::RoutingRow::Kind::builtIn))
                {
                    // "A · P1 SVF · Cutoff" as the page writes it: "P1 SVF · Cutoff (fixed)"
                    auto words = row.targetName.fromFirstOccurrenceOf(dot, false, false);
                    if (row.kind == coolsynth::ui::RoutingRow::Kind::builtIn)
                    {
                        words << " (fixed)";
                        builtIn = true;
                    }
                    targets.addIfNotAlreadyThere(words);
                }
        juce::ignoreUnused(builtIn);
        const auto l = juce::String(layer == 1 ? "B" : "A");
        const auto moves = targets.isEmpty() ? juce::String("Not used. Drag onto a knob.")
                                             : juce::String(targets.size()) + (targets.size() == 1 ? " destination" : " destinations") + " in layer " + l;
        const auto movesNow = moves + "|" + targets.joinIntoString(dot);
        // 0.18.1: the modulations the amount bar can show, by row and target (an amount alone moves the bar, not this)
        juce::String barNow;
        if (now != nullptr)
            for (const auto& row : rack.routings().rows())
                if (row.layer == layer && row.source == now->id)
                    // 0.25.0 (D604): the fixed connections and each row's bypass too, which light the head's power dot
                    barNow << static_cast<int>(row.kind) << ":" << row.index << ":" << row.targetName << (row.slotEmpty ? "!" : "") << (row.bypassed ? "~" : "") << "|";
        if (! force && now == shown && layer == shownLayer && movesNow == movesText && barNow == barKey)
        {
            // the same source: its picture and its knobs' values
            if (picture->isVisible())
                (void) picture->refresh(rack.processor().getValueTreeState(), layer);
            if (lfoEdit != nullptr) // 0.33.0: its handles follow the drawn shape
                (void) lfoEdit->readValues();
            if (steps->isVisible())
                steps->refresh();
            return false;
        }
        const bool sourceChanged = force || now != shown || layer != shownLayer;
        shown = now;
        shownLayer = layer;
        barKey = barNow;
        readAmountRows();
        nameRegion(shown != nullptr ? shown->name : juce::String("Modulator row")); // the region by its source (WP12): "LFO 1"
        movesText = movesNow;
        movesWords = juce::StringArray(moves.replace(" in layer ", " in Layer ")); // lettered "in Layer A" (WP29); 0.15.0: one line, on the head line
        // what it moves by name on the hint line, outlined while the pointer rests on the row (WP15 E14)
        getProperties().set(modSourceKey(), shown != nullptr ? shown->id : 0);
        setHelpText(shown == nullptr ? juce::String()
                    : targets.isEmpty() ? shown->name + ": not used. Drag onto a knob."
                                        : shown->name + " moves: " + targets.joinIntoString(", "));
        // the sentence under it, WP11's for each source (none for Aftertouch, Mod Wheel, Pitch Bend, Expression)
        juce::String say;
        if (shown != nullptr)
        {
            switch (shown->kind)
            {
                case sources::Kind::envelope: say = shown->index == 1 ? "Per voice. Always controls level." : "Per voice."; break;
                case sources::Kind::globalEnvelope: case sources::Kind::globalLfo: say = "One for the whole layer."; break;
                case sources::Kind::lfo: say = "Per voice."; break;
                case sources::Kind::step: say = "Drag a step up or down. Click its top: slide; its foot: accent."; break; // D398, 0.23.0
                case sources::Kind::chaos: say = "Slow random movement."; break;
                case sources::Kind::follower: say = "Follows a layer's loudness."; break; // 0.27.0
                case sources::Kind::level:
                    say = shown->key == "velocity" ? "Note-on velocity." : shown->key == "releaseVelocity" ? "Note-off velocity." : shown->key == "key" ? "Key tracking."
                        : shown->key == "random" ? "New random value per note." : shown->key == "drift" ? "Slow random movement." : juce::String();
                    break;
            }
        }
        sayWords = say.isEmpty() ? juce::StringArray() : juce::StringArray(say);
        if (sourceChanged)
        {
            // its settings, in the page's order: the drawn ones, then the rest (sources::cardSettings)
            settings.clear();
            drawnCount = 0;
            if (shown != nullptr)
                settings = sources::cardSettings(*shown, layer, &drawnCount);
            layOutParts();
        }
        placeAmount(); // 0.18.1: its rows or the one shown may have changed
        fitCard(); // its words may be longer now (0.15.0)
        (void) placeCounts();
        remake();
        return true;
    }

    void ModulatorRow::layOutParts()
    {
        for (auto& k : pool)
        {
            rack.map().remove(*k);
            for (auto& part : k->parts)
                rack.map().remove(*part);
        }
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& c : counts)
            rack.map().remove(*c);
        for (auto& b : steps->bars)
            rack.map().remove(*b);
        const bool open = ! folded;
        // 0.29.0 (item 11): no fold on the card (the designer's card has none): the name's click and the folded line went,
        // the Mods eye hides the card
        arrow->setVisible(false);
        foldLine->setVisible(false);
        foldLine->setBounds(whole({ plateX, top, plateWidth, foldHeight }));
        // 0.25.0 (D604): the name folds the row (the triangle before it went); the power dot before it, read only
        if (shown != nullptr)
            arrow->setBounds(whole({ contentX + headNameX - 2.0f, top + headMiddle - 8.5f, widthOf(whoFont(), shown->name) + 4.0f, 17.0f }));
        powerDot->setVisible(open && shown != nullptr);
        powerDot->setBounds(whole(juce::Rectangle<float>(headDotSize, headDotSize).withCentre({ contentX + headDotSize * 0.5f, top + headMiddle })));
        while (pool.size() < settings.size())
        {
            pool.push_back(std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), 44.0f, false));
            pool.back()->wearRings(); // WP09
            pool.back()->raisedCap = true; // 0.25.0 (D604): the designer's modulation knobs wear the small raised cap
            // the modulators' short words ("Rnd glide", "1st note", "This"): MainKnobs.h shortWords
            pool.back()->shortValues.addArray(coolsynth::panel::mainKnobs::shortWords(coolsynth::panel::mainKnobs::ShortWords::modulator));
            addChildComponent(*pool.back());
            names.push_back(std::make_unique<Spot>());
            addChildComponent(*names.back());
            counts.push_back(std::make_unique<Spot>());
            addChildComponent(*counts.back());
            names.back()->setAccessible(false); // the knob says them (WP12)
            counts.back()->setAccessible(false);
            countAt.emplace_back();
            countShown.push_back(0);
        }
        const auto where = shown != nullptr ? juce::String(shownLayer == 1 ? "B" : "A") + dot + shown->name : juce::String();
        used = 0;
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto& k = *pool[i];
            auto& n = *names[i];
            const bool on = open && i < settings.size();
            k.setVisible(on);
            n.setVisible(on);
            if (i >= settings.size())
                continue;
            // a knob's .kb 48 wide (its knob 2 in, 10 under the card's top: 0.15.0), widened to 56 as a card's so a long
            // number is not cut off
            const auto box = Knob::boxOf({ knobX(static_cast<int>(i)) + 2.0f, top + knobTop }, 44.0f);
            k.pill = false;
            k.placement.reset();
            k.place(whole(box.withSizeKeepingCentre(56.0f, box.getHeight())));
            const Place place { settings[i], where };
            // WP37: the knobs' arcs in the source's own colour, as the layout draft draws its display (was the cards' pink)
            rack.bindKnob(k, place, shown != nullptr ? std::optional<juce::Colour>(familyColourOnPlate(rack.skin(), *shown)) : std::nullopt);
            // 0.15.0 (the designer's board): Sync, Retrigger and One shot, two stops each, are upright switches in the
            // knob's place: the pill 14 by 38, 10 into the knob's box of 52 and 3 under its dial's top; the name and the
            // value on the knob's lines
            if (k.steps == 2 && (settings[i].name == juce::String("Sync") || settings[i].name == juce::String("Retrigger") || settings[i].name == juce::String("One Shot")
                                 || settings[i].name == juce::String("Loop") || settings[i].name == juce::String("Trigger"))) // 0.16.1: Loop and Trigger too
            {
                const auto o = k.getPosition().toFloat();
                const float boxLeft = knobX(static_cast<int>(i)) - 2.0f;
                Knob::Placement at;
                at.track = juce::Rectangle<float> { boxLeft + 10.0f, top + knobTop + 3.0f, 14.0f, 38.0f } - o;
                at.centre = at.track.getCentre();
                at.name = juce::Rectangle<float> { box.getCentreX() - 28.0f, top + knobTop + 45.0f, 56.0f, 10.35f } - o;
                at.number = juce::Rectangle<float> { box.getCentreX() - 28.0f, top + knobTop + 56.35f, 56.0f, 11.5f } - o;
                at.hit = juce::Rectangle<float> { boxLeft, top + knobTop, 52.0f, 67.85f } - o;
                k.placement = at;
                k.pill = true;
            }
            n.setBounds(whole(k.nameArea().translated(k.nameShift, 0.0f) + k.getPosition().toFloat())); // where the name is lettered
            n.onClick = [this, &k, place] { rack.openBox(place, k); };
            n.setHelpText(place.where + dot + place.setting.name + dot + "click: modulation");
            counts[i]->onClick = n.onClick; // the count opens the box as the name does (D429)
            const auto field = settings[i].id.fromLastOccurrenceOf(".", false, false);
            if (on) // the row in view has the names (the folded one has none, the one in the effects' place has them)
                rack.nameMarks("modrow." + field, k, place, counts[i].get());
            if (on)
                rack.map().add("modrow." + field + ".name", n, [&k] { return "the name of " + k.name + " (a click opens its box)"; });
            used = static_cast<int>(i) + 1;
        }
        const bool isStep = shown != nullptr && shown->kind == sources::Kind::step;
        // the Matrix button (0.16.0): under the picture; the step sequencer's on the head line 10 after its name
        matrix->setVisible(open && shown != nullptr);
        if (shown != nullptr)
        {
            const float nameEnd = contentX + headNameX + widthOf(whoFont(), shown->name);
            matrix->setBounds(whole(isStep ? juce::Rectangle<float> { std::ceil(nameEnd + 10.0f), top + headMiddle - 7.0f, matrixWidth, matrixHeight }
                                           : juce::Rectangle<float> { contentX + pictureX, top + matrixTop, matrixWidth, matrixHeight }));
            // 0.28.0 (D630): the words and the hint as the click: lit on the Matrix tab, back to the layer
            matrix->setTitle(matrixWords());
            matrix->setHelpText(matrixLit() ? shown->name + dot + matrixWords().fromFirstOccurrenceOf(" ", false, false) + dot + "click: back to Layer "
                                                  + juce::String(rack.view().lastLayerTab == 1 ? "B" : "A") + "'s tab"
                                            : shown->name + dot + "Matrix" + dot + "click: its modulations in the Matrix tab");
            matrix->repaint();
        }
        // 0.35.0: the Step Seq's "›" 6 after Matrix, as high
        // and every other modulator's but an LFO's (its picture opens its editor): the generic big screen, "modrow.open"
        const bool otherOpens = shown != nullptr && ! isStep && shown->kind != sources::Kind::lfo && shown->kind != sources::Kind::globalLfo && ! settings.empty();
        stepOpen->setVisible(open && (isStep || otherOpens));
        rack.map().remove(*stepOpen);
        if (isStep || otherOpens)
        {
            const auto m = matrix->getBounds().toFloat();
            stepOpen->setBounds(whole({ m.getRight() + 6.0f, m.getY(), m.getHeight() + 4.0f, m.getHeight() }));
            stepOpen->setTitle(isStep ? juce::String("Open the Step Seq's big screen") : "Open " + shown->name + "'s big screen");
            stepOpen->setHelpText(shown->name + dot + (isStep ? "click: its big screen, the steps drawn large" : "click: its big screen, every setting large"));
            if (open && isStep)
                rack.map().add("modrow.step.open", *stepOpen, [] { return juce::String(juce::CharPointer_UTF8("button, \xe2\x80\xba: opens the Step Seq's big screen")); });
            else if (open)
                rack.map().add("modrow.open", *stepOpen, [this]
                {
                    return juce::String(juce::CharPointer_UTF8("button, \xe2\x80\xba: opens ")) + (shown != nullptr ? shown->name : juce::String("the modulator"))
                           + "'s big screen (modrow.big.opened.*)";
                });
        }
        picture->source = isStep ? nullptr : shown;
        picture->setVisible(open && shown != nullptr && ! isStep);
        picture->setBounds(whole({ contentX + pictureX, top + pictureTop, pictureWidth, pictureHeight }));
        picture->settings = {};
        picture->shape = {};
        (void) picture->refresh(rack.processor().getValueTreeState(), shownLayer);
        picture->marker.mark = {};
        picture->showLive(lastLive, lastFollower);
        placeLfoEditor(open && shown != nullptr && (shown->kind == sources::Kind::lfo || shown->kind == sources::Kind::globalLfo));
        steps->setVisible(open && isStep);
        // the bars and their numbers (70) under the head line, in the picture's place
        steps->setBounds(whole({ contentX, top + stepsTop, stepsWidth, stepsHeight }));
        fitCard();
        if (isStep && open)
        {
            steps->bind(shownLayer);
            for (int i = 0; i < 16; ++i)
            {
                auto& bar = *steps->bars[static_cast<std::size_t>(i)];
                rack.map().add("modrow.step." + juce::String(i + 1), bar, [&bar]
                {
                    return "step " + juce::String(bar.index + 1) + " = " + juce::String(bar.shownValue, 2) + (bar.shownSlide ? ", slides" : "")
                           + (bar.shownAccent ? ", accented" : "")
                           + (bar.shownPlayed ? juce::String() : ", not played (past Length, drawn pale)")
                           + " (a value from 0 to 1 sets it; a click makes it slide or not; modrow.step." + juce::String(bar.index + 1)
                           + ".accent accents it or not)";
                });
                // 0.23.0: its foot, a click accents the step or not, as the mouse's click there
                rack.map().add("modrow.step." + juce::String(i + 1) + ".accent", bar.foot, [&bar]
                {
                    return "step " + juce::String(bar.index + 1) + "'s accent: " + (bar.shownAccent ? juce::String("on") : juce::String("off"))
                           + " (a click turns it " + (bar.shownAccent ? juce::String("off") : juce::String("on")) + ")";
                });
            }
        }
    }

    void ModulatorRow::mouseUp(const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu() && e.eventComponent == this && shown != nullptr && ! folded)
            rack.showModulatorMenu(shown->key, rack.layer(), *this);
    }

    void ModulatorRow::lookAgain()
    {
        // another look (0.11.0 repair): its knobs bound again, their bands in the new colours; only on a skin change
        const bool newLook = skinShown != rack.skin().revision;
        skinShown = rack.skin().revision;
        if (newLook || sources::find(rack.view().selectedModulator) != shown || rack.layer() != shownLayer)
            (void) refresh(true);
        else
            (void) refresh(false);
    }

    void ModulatorRow::readValues()
    {
        (void) refresh(false);
        if (amount->isVisible())
            amount->refresh(false); // 0.18.1: the bar follows its setting (the Matrix, an undo, the host)
        for (int i = 0; i < used; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(i)];
            const bool moved = k.refresh();
            if (rack.ringKnob(k) && ! moved)
                rack.repaints().ask(k);
        }
        if (placeCounts()) // WP09: a count is in the kept image
            remake();
    }

    bool ModulatorRow::placeCounts()
    {
        bool changed = false;
        float left = 4.0f;
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            std::optional<juce::Rectangle<float>> at;
            if (static_cast<int>(i) < used && pool[i]->isVisible())
            {
                std::optional<juce::Rectangle<float>> next;
                if (static_cast<int>(i + 1) < used && pool[i + 1]->isVisible())
                    next = Rack::nameTextArea(*pool[i + 1]).translated(-pool[i + 1]->nameShift, 0.0f); // where it stands unmoved
                at = Rack::countArea(*pool[i], next, plateArea().getRight() - 4.0f, left);
                left = (at.has_value() ? at->getRight() : Rack::nameTextArea(*pool[i]).getRight()) + 3.0f;
            }
            else
                pool[i]->nameShift = 0.0f;
            if (static_cast<int>(i) < used) // the name's click spot where the name is lettered (0.10.4)
                names[i]->setBounds(whole(pool[i]->nameArea().translated(pool[i]->nameShift, 0.0f) + pool[i]->getPosition().toFloat()));
            changed = changed || at != countAt[i] || pool[i]->count != countShown[i];
            countAt[i] = at;
            countShown[i] = pool[i]->count;
            counts[i]->setVisible(at.has_value());
            if (at.has_value() && i < settings.size())
            {
                counts[i]->setBounds(whole(at->expanded(2.0f, 0.0f)));
                counts[i]->setHelpText(rack.countWords({ settings[i], shown != nullptr ? juce::String(shownLayer == 1 ? "B" : "A") + dot + shown->name : juce::String() }));
            }
        }
        return changed;
    }

    void ModulatorRow::showKnobsLive(const coolsynth::synth::v3::LiveFrame& frame)
    {
        for (int i = 0; i < used; ++i)
            if (auto& k = *pool[static_cast<std::size_t>(i)]; k.isVisible() && k.parameter() != nullptr)
                (void) k.setLive(rack.liveValueOf(*k.parameter(), frame));
    }

    void ModulatorRow::showLive(const coolsynth::synth::v3::LiveLayer& live, float follower)
    {
        lastLive = live;
        lastFollower = follower;
        if (picture->isVisible())
            picture->showLive(live, follower);
    }

    juce::Rectangle<float> ModulatorRow::whoArea() const
    {
        // 0.15.0: the head line as paintStill letters it, the power dot (0.25.0), the name and its words, 16 high on its middle
        if (shown == nullptr)
            return {};
        const float w = headNameX + widthOf(whoFont(), shown->name) + (wordsAfterKnobs() ? 0.0f : 10.0f + widthOf(type::silk(), headWords()));
        return { contentX, top + headMiddle - 8.0f, std::min(w, cardWidth - 18.0f), 16.0f };
    }

    bool ModulatorRow::wordsAfterKnobs() const { return shown != nullptr && used > 0; }

    float ModulatorRow::wordsColumnX() const { return used > 0 ? knobX(used - 1) - 2.0f + 52.0f + sepShift : contentX + knobsX + amountShift + 2.0f; }

    juce::Rectangle<float> ModulatorRow::wordsArea() const
    {
        // 0.22.0 (D591): the two lines at the card's end (what it moves, the sentence) went, as on the designer's cards;
        // the bar's name and its count say where it goes. The hint line and read_screen keep them.
        return {};
    }

    juce::String ModulatorRow::headWords() const { return {}; }

    void ModulatorRow::fitCard()
    {
        // 0.15.0: the card as wide as what it holds, 9 past its last knob's box; at least its head line, its picture or
        // its words; at most the lane's room
        const bool isStep = shown != nullptr && shown->kind == sources::Kind::step;
        float right = shown == nullptr ? 0.0f : isStep ? stepsWidth : pictureX + pictureWidth;
        for (int i = 0; i < used; ++i)
            right = std::max(right, knobX(i) - 2.0f + 52.0f - contentX);
        if (shown != nullptr)
        {
            right = std::max(right, headNameX + widthOf(whoFont(), shown->name));
            if (hasAmount()) // 0.18.1: the bar and its words; 0.22.0: none on Pitch bend's card
                right = std::max(right, amountLeft() - contentX + amountWidth + amountWordsOver);
            if (shown->kind == sources::Kind::level && used == 0)
                right = std::max(right, knobsX + amountShift + 2.0f + widthOf(type::silk(), "No settings."));
        }
        cardWidth = std::min(plateWidth, std::ceil(9.0f + right + rightPad));
    }

    void ModulatorRow::paintStill(juce::Graphics& g)
    {
        const auto& skin = this->skin();
        const auto& p = skin.colours;
        paintPanel(g);
        // WP29: it lies over the modulation lane, from the label's right edge to the lane's: the lane's tint, its foot's
        // round corners at the section's foot (its top lies over the section's, under the chips)
        paintLane(g, { SourceStrip::laneX - boardX, -100.0f, SourceStrip::laneWidth, static_cast<float>(getHeight()) + 100.0f }, 10.0f, p.laneModulation);
        if (folded) // 0.29.0 (item 11): hidden by the eye, nothing (the section is 0 high)
            return;
        if (shown == nullptr) // WP34: no chip chosen (none shown) shows the folded line
        {
            // .fold: 24 high, a dashed edge, 4 round; the drawing's words
            juce::Path edge, dashed;
            edge.addRoundedRectangle(juce::Rectangle<float> { plateX, top, plateWidth, foldHeight }.reduced(0.5f), 3.5f);
            const float dashes[] { 3.0f, 3.0f };
            juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
            g.setColour(p.dash);
            g.fillPath(dashed);
            const auto text = juce::String(" Modulator: click a source to edit");
            triangle(g, p.dim, { contentX + 0.66f * 9.5f * 0.5f, top + 12.0f }, 9.5f, false);
            letter(g, type::silk(), p.dim, text, contentX + 0.66f * 9.5f, top + 12.0f);
            return;
        }
        // 0.15.0 (the designer's board): the settings card, 8 round, --card, a 1 px edge in --line, the crisp shadow
        const auto plate = plateArea();
        kit::noteDrawn("plate", plate);
        kit::drawPlateShadow(g, skin, plate, 8.0f);
        g.setColour(p.plate);
        g.fillRoundedRectangle(plate, 8.0f);
        g.setColour(p.line);
        g.drawRoundedRectangle(plate.reduced(0.5f), 7.5f, 1.0f);
        if (shown == nullptr)
            return;
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(whole(plate.reduced(1.0f)));
        // the head line, its middle 14 down: 0.25.0 (D604, the designer's card head) the power dot 9 in, lit while the
        // source moves something, then 6 after it the name in the ink (Inter 600 12; his page's #1f2a31, Fresh #e4ebef; was
        // its family's colour, WP37), the dot alone in the family's colour; the fold's triangle went
        const float head = top + headMiddle;
        kit::drawPowerDot(g, skin, { contentX + headDotSize * 0.5f, head }, sourceMoves(), familyColourOnPlate(skin, *shown));
        kit::noteDrawn("dot", juce::Rectangle<float>(headDotSize, headDotSize).withCentre({ contentX + headDotSize * 0.5f, head }));
        letter(g, whoFont(), p.ink, shown->name, contentX + headNameX, head);
        // 0.22.0 (D591): no bar without a Matrix connection or an effect route, only the "not used" words in its column,
        // on the 13.3 line pitch centred down the picture's 44
        if (const auto unused = unusedWords(); ! unused.isEmpty())
        {
            const float x = amountLeft() - amountWordsOver, middleY = top + pictureTop + pictureHeight * 0.5f;
            for (int i = 0; i < unused.size(); ++i)
            {
                const float y = middleY + (static_cast<float>(i) - 0.5f * static_cast<float>(unused.size() - 1)) * 13.3f;
                letter(g, type::silk(), p.dim, unused[i], x, y);
            }
        }
        if (shown->kind != sources::Kind::step)
            kit::drawScreen(g, skin, { contentX + pictureX, top + pictureTop, pictureWidth, pictureHeight });
        // the knobs' still parts and names, as a card's; a switch draws its pill itself
        for (int i = 0; i < used; ++i)
        {
            const auto& k = *pool[static_cast<std::size_t>(i)];
            const auto at = k.getBounds().toFloat();
            if (! k.pill)
            {
                auto look = k.look();
                look.raised = look.raised || k.raisedCap; // 0.25.0 (D604): the raised cap (Knob::look ors it in too once it reads raisedCap)
                kit::drawKnobStill(g, skin, at.getPosition() + k.centre(), look);
            }
            kit::wordInk(g, p.ink);
            g.setFont(Knob::nameFont());
            if (kit::listingDrawnParts()) // for the tests, as a card's (0.18.1's overlap check)
                kit::noteDrawn("knob name", (k.nameArea() + at.getPosition()).translated(k.nameShift, 0.0f), k.lettered.isNotEmpty() ? k.lettered : k.name);
            kit::shapedText(g, k.lettered.isNotEmpty() ? k.lettered : k.name, (k.nameArea() + at.getPosition()).translated(k.nameShift, 0.0f).expanded(20.0f, 0.0f),
                            juce::Justification::centred, false);
            if (const auto& count = countAt[static_cast<std::size_t>(i)]; count.has_value()) // WP09: "+2", as a card's
            {
                kit::wordInk(g, p.dim);
                kit::noteDrawn("text", *count, Rack::countText(k.count));
                kit::shapedText(g, Rack::countText(k.count), count->expanded(4.0f, 0.0f).withX(count->getX()), juce::Justification::centredLeft, false);
            }
        }
        // the hair line between the drawn settings and the rest: 1 wide in the middle of its 17, from 4 under the dials'
        // top, 68 long, to the foot of the knobs' values (0.31.0, the designer's point 2; 60 before); the step
        // sequencer's between its bars and its settings
        const auto sepAt = [&](float x)
        {
            const juce::Rectangle<float> line { x, top + knobTop + 4.0f, 1.0f, 68.0f };
            kit::noteDrawn("rule", line);
            g.setColour(p.line);
            g.fillRect(line);
        };
        if (drawnCount > 0 && used > drawnCount)
            sepAt(knobX(drawnCount) - 2.0f - 9.0f);
        if (shown->kind == sources::Kind::step)
            sepAt(contentX + stepsWidth + 8.0f);
        if (hasAmount())
            sepAt(amountLeft() + amountSepAt); // 0.18.1: his hair line after the amount bar, 78 after its left (his 78.5)
        if (shown->kind == sources::Kind::level && used == 0)
        {
            // "No settings." in the knobs' place, in the small type and dim ink, on the picture's middle (0.22.0: what it
            // modulates went with the card's two lines; the bar says it)
            const float x = contentX + knobsX + amountShift + 2.0f, middleY = top + pictureTop + pictureHeight * 0.5f;
            letter(g, type::silk(), p.dim, "No settings.", x, middleY);
        }
    }

    juce::String ModulatorRow::says() const
    {
        if (shown == nullptr)
            return "The modulator row: no source chosen";
        juce::StringArray values;
        for (int i = 0; i < used; ++i)
            values.add(pool[static_cast<std::size_t>(i)]->name + " " + pool[static_cast<std::size_t>(i)]->valueText());
        const auto targets = getHelpText().fromFirstOccurrenceOf(" moves: ", false, false); // WP15 E14: by name
        return "The modulator row" + juce::String(folded ? " (folded)" : "") + ": " + shown->name + ", " + movesText.upToFirstOccurrenceOf("|", false, false)
               + (targets.isEmpty() ? juce::String() : " (" + targets + ")")
               + (values.isEmpty() ? juce::String(", nothing to set") : ": " + values.joinIntoString(", "))
               + (folded ? juce::String() // 0.18.1: the amount bar, "; bar: VA 2 Detune +12 % (1 of 2)"
                         : ! hasAmount() ? juce::String("; no bar") // 0.22.0 (D591): Pitch bend's card
                         : amount->routing() == nullptr ? "; no bar: \"" + unusedWords().joinIntoString(" ") + "\""
                                                        : "; bar: " + amountNameLettered() + " " + amount->text()
                                                              + (barRows.size() > 1 ? " (" + juce::String(barShown + 1) + " of " + juce::String(static_cast<int>(barRows.size())) + ")" : juce::String()));
    }
}
