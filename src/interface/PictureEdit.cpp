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
#include "synth/v3/Inserts.h"
#include "synth/v3/Lfo.h"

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

    // ---- The editing ------------------------------------------------------------------------------------------------------

    /** What a key names: its kind, its card's key, the settings it reads. */
    struct Editing::Target
    {
        enum class Kind { none, envelope, filter, eq, steps } kind = Kind::none;
        bool opens = false;            // a card's small picture that opens a large one (key + ".large")
        int layer = 0;
        juce::String card, name;       // the card's key ("pA.amp", "pA.i2"); a large picture's name
        std::vector<juce::String> ids; // an envelope's plan's; a filter's Cutoff and Resonance; the EQ's slot values (p1 to
                                       // p17); the steps' s1 to s16
    };

    /** A drag on: its picture and handle, where the handle is (the pointer, Shift's slowing in), the pointer last, Shift;
        the envelope's scale held; Resonance's or a band's gain at the press and the press's height; the bar set last. */
    struct Editing::Held
    {
        juce::String key, handle, kind;
        juce::Point<float> at, last;
        bool fine = false;
        EnvelopeFrame frame;
        float startValue = 0.0f, startY = 0.0f;
        int lastBar = -1;
        float lastLevel = 0.0f;
    };

    Editing::Editing(SynthAudioProcessor& s, Hand h) : synth(s), hand(std::move(h)) {}
    Editing::~Editing() = default;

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
            t.opens = ! large;
            if (large)
            {
                t.kind = Target::Kind::eq;
                t.name = names::nameOf(synth.getValueTreeState(), t.card, false);
                for (int i = 1; i <= sv3::eqParameter::output + 1; ++i)
                    t.ids.push_back(t.card + ".p" + juce::String(i));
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
                    Handle h { "band" + juce::String(b + 1), hzX(band.hz), dbY(Eq::totalDb(s, band.hz)), gained ? "xy" : "x", "point" };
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
            case Target::Kind::none: break;
        }
        return out;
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
            case Target::Kind::eq:
            {
                const int b = numberAfter(handle, "band") - 1;
                if (b < 0 || b >= Eq::bandCount)
                    break;
                units(id(static_cast<std::size_t>(sv3::eqParameter::freq(b))), static_cast<float>(hzAt(at.x)));
                if (Eq::hasGain(eqNow(synth, t.ids).bands[static_cast<std::size_t>(b)].type))
                    units(id(static_cast<std::size_t>(sv3::eqParameter::gain(b))),
                          juce::jlimit(-Eq::mostGainDb, Eq::mostGainDb, held->startValue + (held->startY - at.y) * 2.0f * Eq::mostGainDb));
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
            case Target::Kind::none: break;
        }
    }

    juce::String Editing::drag(const juce::String& key, const juce::String& handle, float x, float y, bool fine, const juce::String& phase)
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
            held = std::make_unique<Held>();
            held->key = key;
            held->handle = h->name;
            held->kind = h->kind;
            // the page's begin is at the handle as served (grips.js; a bar's at the pointer): its moves move it from there
            held->at = held->last = p;
            held->fine = fine;
            held->startY = y;
            if (t.kind == Target::Kind::envelope)
                held->frame = fitEnvelope(envelopeNow(t));
            else if (t.kind == Target::Kind::filter)
            {
                auto* resonance = parameterOf(synth, t.ids[1]);
                held->startValue = resonance != nullptr ? resonance->getValue() : 0.0f;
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
}
