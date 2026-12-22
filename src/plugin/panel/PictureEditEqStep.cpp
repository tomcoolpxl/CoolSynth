#include "plugin/panel/PictureEdit.h"

#include <algorithm>
#include <cmath>

#include "plugin/panel/Menu.h"
#include "synth/v3/Inserts.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"

/*
    0.35.0: the EQ's and the Step Seq's big screen pictures (the drawing edit-eq-step-2026-12-23), on the 0.33.0 editor
    (PictureEdit.h): handles on hover, Ctrl for fine, a double-click resets, one undo step a drag.
*/
namespace coolsynth::panel::pictureEdit
{
    namespace
    {
        using Eq = sv3::EqInsert;

        std::optional<juce::Point<float>> pairIn(const juce::String& choice)
        {
            juce::StringArray parts;
            parts.addTokens(choice.replace(",", " "), " ", "");
            parts.removeEmptyStrings();
            if (parts.size() != 2 || ! parts[0].containsOnly("+-.0123456789") || ! parts[1].containsOnly("+-.0123456789"))
                return std::nullopt;
            return juce::Point<float>(juce::jlimit(0.0f, 1.0f, parts[0].getFloatValue()), juce::jlimit(0.0f, 1.0f, parts[1].getFloatValue()));
        }

        int numberIn(const juce::String& part, int after)
        {
            return part.substring(after).upToFirstOccurrenceOf(".", false, false).getIntValue();
        }

        const sv3::ParameterDescriptor& eqParameter(int index)
        {
            return sv3::insertDescriptor(sv3::insertType::eq).params[static_cast<std::size_t>(index)];
        }

        juce::String hzWords(double hz)
        {
            if (hz < 1000.0)
                return juce::String(juce::roundToInt(hz)) + " Hz";
            return juce::String(hz / 1000.0, hz >= 9995.0 ? 1 : 2) + " kHz";
        }

        juce::String signedWords(double v, int places) { return (v >= 0.0 ? "+" : "") + juce::String(v, places); }

        juce::String qWords(double q) { return "Q " + juce::String(q, q < 0.995 ? 2 : 1); }

        const juce::StringArray& typeNames()
        {
            static const auto names = juce::StringArray::fromTokens(Eq::typeNames, "|", "");
            return names;
        }

        /** An octave's span of a band's width: RBJ's bandwidth in octaves for a Q. */
        double octavesOf(double q) { return 2.0 / std::log(2.0) * std::asinh(1.0 / (2.0 * std::max(0.05, q))); }
        double qOf(double octaves) { return 1.0 / (2.0 * std::sinh(std::log(2.0) * 0.5 * std::max(0.01, octaves))); }

        constexpr float pointRadius = 7.5f, haloRadius = 10.5f, diamond = 5.0f;
    }

    // ---- The EQ ---------------------------------------------------------------------------------------------------------

    EqEditor::EqEditor(Context c, juce::String p) : Editor(std::move(c), true), prefix(std::move(p))
    {
        setTitle("EQ picture");
        setHelpText(context.where + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "drag a band's point: sideways Freq, up and down Gain; the wheel or its side handles: Width; "
                                    "Ctrl: fine; double-click: 0 dB");
    }

    juce::String EqEditor::idOf(int band, const juce::String& field) const
    {
        int index = sv3::eqParameter::output;
        if (band >= 0)
            index = field == "freq" ? sv3::eqParameter::freq(band) : field == "gain" ? sv3::eqParameter::gain(band)
                  : field == "width" ? sv3::eqParameter::width(band) : sv3::eqParameter::type(band);
        return prefix + ".p" + juce::String(index + 1);
    }

    juce::Rectangle<float> EqEditor::box() const
    {
        return { area.getX() + 52.0f, area.getY() + 16.5f, area.getWidth() - 67.5f, area.getHeight() - 46.5f };
    }

    float EqEditor::xOf(double hz) const
    {
        const auto b = box();
        return b.getX() + b.getWidth() * static_cast<float>(std::log(juce::jlimit(20.0, 20000.0, hz) / 20.0) / std::log(1000.0));
    }

    double EqEditor::hzAt(float x) const
    {
        const auto b = box();
        return juce::jlimit(20.0, 20000.0, 20.0 * std::pow(1000.0, static_cast<double>((x - b.getX()) / b.getWidth())));
    }

    float EqEditor::yOf(double db) const
    {
        const auto b = box();
        return b.getCentreY() - static_cast<float>(juce::jlimit(-Eq::mostGainDb, Eq::mostGainDb, static_cast<float>(db))) * b.getHeight() / (2.0f * Eq::mostGainDb);
    }

    bool EqEditor::readValues()
    {
        Eq::Settings now;
        const auto units = [this](const juce::String& id, int index)
        {
            auto* p = context.parameter ? context.parameter(id) : nullptr;
            return sv3::descriptorToUnits(eqParameter(index), p != nullptr ? p->getValue() : 0.0f);
        };
        for (int b = 0; b < Eq::bandCount; ++b)
        {
            auto& band = now.bands[static_cast<std::size_t>(b)];
            band.type = juce::jlimit(0, Eq::typeCount - 1, juce::roundToInt(units(idOf(b, "type"), sv3::eqParameter::type(b))));
            band.hz = units(idOf(b, "freq"), sv3::eqParameter::freq(b));
            band.gainDb = units(idOf(b, "gain"), sv3::eqParameter::gain(b));
            band.q = units(idOf(b, "width"), sv3::eqParameter::width(b));
        }
        now.outputDb = units(idOf(-1, {}), sv3::eqParameter::output);
        if (now == values)
            return false;
        values = now;
        repaint();
        return true;
    }

    double EqEditor::pointDb(int band) const
    {
        const auto& b = values.bands[static_cast<std::size_t>(band)];
        return Eq::totalDb(values, b.hz);
    }

    std::pair<double, double> EqEditor::widthEdges(int band) const
    {
        const auto& b = values.bands[static_cast<std::size_t>(band)];
        const double half = 0.5 * octavesOf(b.q);
        return { b.hz * std::pow(2.0, -half), b.hz * std::pow(2.0, half) };
    }

    std::vector<Handle> EqEditor::handles() const
    {
        std::vector<Handle> out;
        for (int b = 0; b < Eq::bandCount; ++b)
            out.push_back({ Handle::Kind::point, b, { xOf(values.bands[static_cast<std::size_t>(b)].hz), yOf(pointDb(b)) } });
        if (focus >= 0)
        {
            const auto& band = values.bands[static_cast<std::size_t>(focus)];
            const auto [low, high] = widthEdges(focus);
            int side = 0;
            for (const double hz : { low, high })
                out.push_back({ Handle::Kind::bend, 2 * focus + side++, { xOf(hz), yOf(Eq::bandDb(band, hz)) } });
        }
        return out;
    }

    void EqEditor::showBand(int band)
    {
        const int now = juce::jlimit(-1, Eq::bandCount - 1, band);
        if (now != focus)
        {
            focus = now;
            repaint();
        }
    }

    void EqEditor::mouseMove(const juce::MouseEvent& e)
    {
        Editor::mouseMove(e);
        if (held >= 0)
            return;
        const auto hs = handles();
        if (hover >= 0 && hover < static_cast<int>(hs.size()) && hs[static_cast<std::size_t>(hover)].kind == Handle::Kind::point)
            showBand(hs[static_cast<std::size_t>(hover)].index);
        else if (hover < 0)
            if (const int b = bandAt(e.position); b >= 0)
                showBand(b);
    }

    void EqEditor::mouseExit(const juce::MouseEvent& e)
    {
        Editor::mouseExit(e);
        if (held < 0)
            showBand(-1);
    }

    int EqEditor::bandAt(juce::Point<float> at) const
    {
        const auto hs = handles();
        for (std::size_t i = 0; i < hs.size(); ++i)
            if (hs[i].kind == Handle::Kind::point && hs[i].at.getDistanceFrom(at) <= haloRadius)
                return hs[i].index;
        // on a band's own curve, or the whole one near a band's point: the nearest band by frequency
        const double hz = hzAt(at.x);
        int best = -1;
        double bestOctaves = 1.0e9;
        for (int b = 0; b < Eq::bandCount; ++b)
        {
            const auto& band = values.bands[static_cast<std::size_t>(b)];
            const bool onOwn = std::abs(at.y - yOf(Eq::bandDb(band, hz))) <= 6.0f && std::abs(Eq::bandDb(band, hz)) > 0.25;
            const bool onWhole = std::abs(at.y - yOf(Eq::totalDb(values, hz))) <= 6.0f;
            const double octaves = std::abs(std::log2(hz / band.hz));
            if ((onOwn || onWhole) && octaves < bestOctaves && (onOwn || octaves <= 2.0))
            {
                best = b;
                bestOctaves = octaves;
            }
        }
        return best;
    }

    juce::StringArray EqEditor::settingsOf(const Handle& h) const
    {
        if (h.kind == Handle::Kind::bend)
            return { idOf(h.index / 2, "width") };
        return { idOf(h.index, "freq"), idOf(h.index, "gain") };
    }

    void EqEditor::dragStarted(const Handle& h)
    {
        const int band = h.kind == Handle::Kind::point ? h.index : h.index / 2;
        showBand(band);
        startGain = values.bands[static_cast<std::size_t>(band)].gainDb;
        startY = h.at.y;
    }

    void EqEditor::dragTo(const Handle& h, juce::Point<float> to)
    {
        const auto plainOf = [this](int index, float units, const juce::String& id)
        {
            auto* p = context.parameter ? context.parameter(id) : nullptr;
            const float normalised = sv3::unitsToNormalised(eqParameter(index), units);
            return p != nullptr ? p->convertFrom0to1(normalised) : normalised;
        };
        if (h.kind == Handle::Kind::point)
        {
            const int b = h.index;
            touch(idOf(b, "freq"), plainOf(sv3::eqParameter::freq(b), static_cast<float>(hzAt(to.x)), idOf(b, "freq")));
            if (Eq::hasGain(values.bands[static_cast<std::size_t>(b)].type))
            {
                const float perDb = box().getHeight() / (2.0f * Eq::mostGainDb);
                const float gain = juce::jlimit(-Eq::mostGainDb, Eq::mostGainDb, startGain + (startY - to.y) / perDb);
                touch(idOf(b, "gain"), plainOf(sv3::eqParameter::gain(b), gain, idOf(b, "gain")));
            }
        }
        else
        {
            const int b = h.index / 2;
            const double octaves = 2.0 * std::abs(std::log2(hzAt(to.x) / static_cast<double>(values.bands[static_cast<std::size_t>(b)].hz)));
            const float q = juce::jlimit(Eq::minQ, Eq::maxQ, static_cast<float>(qOf(octaves)));
            touch(idOf(b, "width"), plainOf(sv3::eqParameter::width(b), q, idOf(b, "width")));
        }
        readValues();
    }

    juce::String EqEditor::readoutOf(const Handle& h) const
    {
        const int b = h.kind == Handle::Kind::point ? h.index : h.index / 2;
        const auto& band = values.bands[static_cast<std::size_t>(b)];
        const auto dot = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "));
        return "Band " + juce::String(b + 1) + dot + hzWords(band.hz) + dot
               + (Eq::hasGain(band.type) ? signedWords(band.gainDb, 1) + " dB" : typeNames()[band.type]) + dot + qWords(band.q);
    }

    void EqEditor::resetBand(int band)
    {
        auto* p = context.parameter ? context.parameter(idOf(band, "gain")) : nullptr;
        if (p != nullptr)
            touch(idOf(band, "gain"), p->convertFrom0to1(sv3::unitsToNormalised(eqParameter(sv3::eqParameter::gain(band)), 0.0f)));
        endTouches();
        readValues();
    }

    void EqEditor::doubleClicked(juce::Point<float>, int handle)
    {
        const auto hs = handles();
        if (handle < 0 || handle >= static_cast<int>(hs.size()))
            return;
        const auto& h = hs[static_cast<std::size_t>(handle)];
        if (h.kind == Handle::Kind::point)
        {
            resetBand(h.index); // 0 dB at its own frequency
            return;
        }
        const int b = h.index / 2;
        const auto& d = eqParameter(sv3::eqParameter::width(b));
        if (auto* p = context.parameter ? context.parameter(idOf(b, "width")) : nullptr)
            touch(idOf(b, "width"), p->convertFrom0to1(sv3::unitsToNormalised(d, d.def)));
        endTouches();
        readValues();
    }

    void EqEditor::menuOn(int handle)
    {
        const auto hs = handles();
        if (handle < 0 || handle >= static_cast<int>(hs.size()))
            return;
        const int band = hs[static_cast<std::size_t>(handle)].kind == Handle::Kind::point ? hs[static_cast<std::size_t>(handle)].index
                                                                                           : hs[static_cast<std::size_t>(handle)].index / 2;
        Menu::Spec spec;
        spec.mapName = "eq.point." + juce::String(band + 1) + ".menu";
        Menu::Column column;
        Menu::Item reset;
        reset.text = "Reset";
        reset.id = 1;
        column.items.push_back(reset);
        Menu::Item rule;
        rule.kind = Menu::Item::Kind::separator;
        column.items.push_back(rule);
        for (int t = 0; t < Eq::typeCount; ++t)
        {
            Menu::Item type;
            type.text = typeNames()[t];
            type.id = 10 + t;
            type.ticked = values.bands[static_cast<std::size_t>(band)].type == t;
            column.items.push_back(type);
        }
        spec.columns.push_back(column);
        juce::Component::SafePointer<EqEditor> self(this);
        Menu::showFor(*this, spec, [self, band](int id)
        {
            if (self == nullptr)
                return;
            if (id == 1)
                self->resetBand(band);
            else if (id >= 10 && id < 10 + Eq::typeCount)
            {
                if (auto* p = self->context.parameter ? self->context.parameter(self->idOf(band, "type")) : nullptr)
                    self->touch(self->idOf(band, "type"), p->convertFrom0to1(sv3::unitsToNormalised(eqParameter(sv3::eqParameter::type(band)), static_cast<float>(id - 10))));
                self->endTouches();
                self->readValues();
            }
        });
    }

    void EqEditor::wheelWidth(int band, float notches)
    {
        if (band < 0 || band >= Eq::bandCount)
            return;
        const float q = juce::jlimit(Eq::minQ, Eq::maxQ, values.bands[static_cast<std::size_t>(band)].q * std::exp2(notches / 6.0f));
        if (auto* p = context.parameter ? context.parameter(idOf(band, "width")) : nullptr)
            touch(idOf(band, "width"), p->convertFrom0to1(sv3::unitsToNormalised(eqParameter(sv3::eqParameter::width(band)), q)));
        if (held < 0) // inside a drag, the drag's own undo step takes it
            endTouches();
        showBand(band);
        readValues();
        if (held >= 0)
            readoutWords = readoutOf({ Handle::Kind::point, band, {} });
    }

    void EqEditor::holdForPicture(int band)
    {
        if (band < 0 || band >= Eq::bandCount)
        {
            held = -1;
            readoutWords.clear();
            repaint();
            return;
        }
        showBand(band);
        held = band;
        readoutWords = readoutOf(handles()[static_cast<std::size_t>(band)]);
        repaint();
    }

    void EqEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        const auto hs = handles();
        const int band = held >= 0 && held < static_cast<int>(hs.size())
                             ? (hs[static_cast<std::size_t>(held)].kind == Handle::Kind::point ? hs[static_cast<std::size_t>(held)].index : hs[static_cast<std::size_t>(held)].index / 2)
                             : bandAt(e.position);
        if (band < 0)
        {
            Editor::mouseWheelMove(e, wheel);
            return;
        }
        const float notches = (wheel.isReversed ? -wheel.deltaY : wheel.deltaY) * 8.0f * (e.mods.isCtrlDown() ? fineFactor : 1.0f);
        wheelWidth(band, notches);
    }

    void EqEditor::paintPicture(juce::Graphics& g)
    {
        const auto& skin = context.skin();
        const auto& p = skin.colours;
        const auto hue = p.effect, ink = p.screenInk;
        coolsynth::kit::drawScreen(g, skin, area);
        juce::Graphics::ScopedSaveState keep(g);
        g.reduceClipRegion(area.reduced(1.0f).toNearestInt());
        const auto b = box();
        g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::mono, 11.0f));
        const std::array<std::pair<double, const char*>, 5> marks { std::pair { 20.0, "20 Hz" }, std::pair { 100.0, "100" }, std::pair { 1000.0, "1 kHz" },
                                                                     std::pair { 10000.0, "10k" }, std::pair { 20000.0, "20k" } };
        for (const auto& [hz, words] : marks)
        {
            const float x = xOf(hz);
            g.setColour(ink.withAlpha(0.08f));
            g.fillRect(x - 0.5f, b.getY(), 1.0f, b.getHeight());
            g.setColour(ink.withAlpha(0.62f));
            const auto j = hz == 20.0 ? juce::Justification::centredLeft : hz == 20000.0 ? juce::Justification::centredRight : juce::Justification::centred;
            g.drawText(words, juce::Rectangle<float>(hz == 20.0 ? x : hz == 20000.0 ? x - 60.0f : x - 30.0f, area.getBottom() - 22.0f, 60.0f, 14.0f), j, false);
        }
        for (const int db : { 12, 6, 0, -6, -12 })
        {
            const float y = yOf(db);
            g.setColour(ink.withAlpha(db == 0 ? 0.16f : 0.08f));
            g.fillRect(b.getX(), y - 0.5f, b.getWidth(), 1.0f);
            g.setColour(ink.withAlpha(0.62f));
            g.drawText((db > 0 ? "+" : "") + juce::String(db) + " dB", juce::Rectangle<float>(area.getX() + 6.0f, y - 7.0f, 46.0f, 14.0f), juce::Justification::centredLeft, false);
        }
        // a curve across the box, and its fill to the 0 dB line
        const auto curve = [&](auto&& dbAt, juce::Path& line, juce::Path& fill)
        {
            const int n = juce::roundToInt(b.getWidth() / 2.0f);
            const float zero = yOf(0.0);
            fill.startNewSubPath(b.getX(), zero);
            for (int i = 0; i <= n; ++i)
            {
                const float x = b.getX() + b.getWidth() * static_cast<float>(i) / static_cast<float>(n);
                const float y = yOf(dbAt(hzAt(x)));
                if (i == 0)
                    line.startNewSubPath(x, y);
                else
                    line.lineTo(x, y);
                fill.lineTo(x, y);
            }
            fill.lineTo(b.getRight(), zero);
            fill.closeSubPath();
        };
        {
            juce::Graphics::ScopedSaveState inside(g);
            g.reduceClipRegion(b.toNearestInt());
            if (focus >= 0)
            {
                const auto& band = values.bands[static_cast<std::size_t>(focus)];
                juce::Path line, fill;
                curve([&band](double hz) { return Eq::bandDb(band, hz); }, line, fill);
                g.setColour(hue.withAlpha(0.30f));
                g.fillPath(fill);
                juce::Path dashed;
                const float dashes[] { 3.0f, 3.0f };
                juce::PathStrokeType(1.0f).createDashedStroke(dashed, line, dashes, 2);
                g.setColour(hue.withAlpha(0.9f));
                g.fillPath(dashed);
                coolsynth::kit::noteDrawn("band", line.getBounds().getIntersection(b), "band " + juce::String(focus + 1));
            }
            juce::Path line, fill;
            curve([this](double hz) { return Eq::totalDb(values, hz); }, line, fill);
            g.setColour(hue.withAlpha(0.14f));
            g.fillPath(fill);
            g.setColour(hue);
            g.strokePath(line, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            coolsynth::kit::noteDrawn("eq", line.getBounds().getIntersection(b), "big screen");
        }
        // the width handles of the band in view, then the points, numbered
        const auto hs = handles();
        const auto pale = juce::Colour(0xffeef2f4), dark = juce::Colour(0xff06090b);
        for (std::size_t i = 0; i < hs.size(); ++i)
            if (hs[i].kind == Handle::Kind::bend)
            {
                juce::Path d;
                const auto c = hs[i].at;
                const float r = static_cast<int>(i) == hotHandle() ? diamond + 1.5f : diamond;
                d.startNewSubPath(c.x, c.y - r);
                d.lineTo(c.x + r, c.y);
                d.lineTo(c.x, c.y + r);
                d.lineTo(c.x - r, c.y);
                d.closeSubPath();
                g.setColour(pale);
                g.fillPath(d);
                g.setColour(hue);
                g.strokePath(d, juce::PathStrokeType(1.5f));
                coolsynth::kit::noteDrawn("width handle", d.getBounds(), "band " + juce::String(hs[i].index / 2 + 1));
            }
        const auto number = coolsynth::kit::fontOf(coolsynth::kit::Face::monoBold, 10.0f);
        for (std::size_t i = 0; i < hs.size(); ++i)
            if (hs[i].kind == Handle::Kind::point)
            {
                const auto c = hs[i].at;
                const bool hot = static_cast<int>(i) == hotHandle() || (held < 0 && hotHandle() < 0 && hs[i].index == focus);
                if (hot)
                {
                    g.setColour(pale.withAlpha(0.9f));
                    g.drawEllipse(juce::Rectangle<float>(2.0f * haloRadius, 2.0f * haloRadius).withCentre(c), 1.5f);
                }
                const auto dot = juce::Rectangle<float>(2.0f * pointRadius, 2.0f * pointRadius).withCentre(c);
                g.setColour(hue);
                g.fillEllipse(dot);
                g.setColour(dark);
                g.drawEllipse(dot, 1.0f);
                g.setFont(number);
                g.drawText(juce::String(hs[i].index + 1), dot, juce::Justification::centred, false);
                coolsynth::kit::noteDrawn("point", dot, "band " + juce::String(hs[i].index + 1));
            }
    }

    juce::String EqEditor::says() const
    {
        juce::StringArray bands;
        const auto hs = handles();
        for (int b = 0; b < Eq::bandCount; ++b)
        {
            const auto& band = values.bands[static_cast<std::size_t>(b)];
            const auto at = hs[static_cast<std::size_t>(b)].at;
            bands.add("band " + juce::String(b + 1) + " " + typeNames()[band.type] + " " + hzWords(band.hz) + " "
                      + (Eq::hasGain(band.type) ? signedWords(band.gainDb, 1) + " dB " : juce::String()) + qWords(band.q) + " (its point at "
                      + juce::String(juce::roundToInt(at.x)) + "," + juce::String(juce::roundToInt(at.y)) + ")");
        }
        return "picture, the EQ's four bands on frequency and level rulers: " + bands.joinIntoString(", ") + ", Output " + signedWords(values.outputDb, 1) + " dB"
               + (focus >= 0 ? "; band " + juce::String(focus + 1) + " in view, tinted, its two width handles shown" : juce::String())
               + (readoutWords.isNotEmpty() ? "; dragging: " + readoutWords : juce::String())
               + " (.point.N takes a choice 'x y', 0 to 1 of the picture, as one drag: sideways Freq, up and down Gain; .point.N.reset its double-click; "
                 ".width.N.left or .right a choice 'x y' or a value across; .wheel.N a value in the wheel's notches, up narrower; .band.N shows a band; "
                 ".type.N a choice by name)";
    }

    juce::String EqEditor::actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice)
    {
        if (part.isEmpty())
            return says();
        const auto bandOf = [&](int after) { return numberIn(part, after) - 1; };
        if (part.startsWith("band."))
        {
            const int b = bandOf(5);
            if (b < 0 || b >= Eq::bandCount)
                return "no band " + juce::String(b + 1) + " (1 to 4)";
            showBand(b);
            return says();
        }
        if (part.startsWith("point."))
        {
            const int b = bandOf(6);
            if (b < 0 || b >= Eq::bandCount)
                return "no band " + juce::String(b + 1) + " (1 to 4)";
            if (part.endsWith(".reset"))
            {
                resetBand(b);
                return "reset to 0 dB (one undo step); " + says();
            }
            const auto pair = pairIn(choice);
            if (! pair.has_value())
                return "give a choice 'x y', 0 to 1 of the picture";
            showBand(b);
            dragHandle(b, atShare(pair->x, pair->y));
            return "dragged (one undo step); " + says();
        }
        if (part.startsWith("width."))
        {
            const int b = bandOf(6);
            if (b < 0 || b >= Eq::bandCount)
                return "no band " + juce::String(b + 1) + " (1 to 4)";
            showBand(b);
            const int handle = Eq::bandCount + (part.endsWith(".right") ? 1 : 0);
            auto to = handles()[static_cast<std::size_t>(handle)].at;
            if (const auto pair = pairIn(choice); pair.has_value())
                to = atShare(pair->x, pair->y);
            else if (value.has_value())
                to.x = atShare(static_cast<float>(*value), 0.0f).x;
            else
                return "give a choice 'x y' (0 to 1 of the picture) or a value across";
            dragHandle(handle, to);
            return "width dragged (one undo step); " + says();
        }
        if (part.startsWith("wheel."))
        {
            const int b = bandOf(6);
            if (b < 0 || b >= Eq::bandCount || ! value.has_value())
                return "give band 1 to 4 and a value in notches (up narrower)";
            wheelWidth(b, static_cast<float>(*value));
            return "width set by the wheel (one undo step); " + says();
        }
        if (part.startsWith("type."))
        {
            const int b = bandOf(5);
            const int t = typeNames().indexOf(choice, true);
            if (b < 0 || b >= Eq::bandCount || t < 0)
                return "give band 1 to 4 and a choice: " + typeNames().joinIntoString(", ");
            if (auto* p = context.parameter ? context.parameter(idOf(b, "type")) : nullptr)
                touch(idOf(b, "type"), p->convertFrom0to1(sv3::unitsToNormalised(eqParameter(sv3::eqParameter::type(b)), static_cast<float>(t))));
            endTouches();
            readValues();
            return "type set (one undo step); " + says();
        }
        return Editor::actForMcp(part, value, choice);
    }

    // ---- The Step Seq ---------------------------------------------------------------------------------------------------

    StepEditor::StepEditor(Context c, int l, std::function<int()> playing) : Editor(std::move(c), true), layer(l), playingOf(std::move(playing))
    {
        setTitle("Step Seq picture");
        setHelpText(context.where + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "drag across the bars to draw; Shift-click: a straight line from the last step; a step's top: slide, "
                                    "its foot: accent; Length's tab at the end; Ctrl: fine; double-click: 0");
    }

    juce::String StepEditor::idOf(const juce::String& field) const { return juce::String(layer == 1 ? "pB" : "pA") + ".step." + field; }

    juce::Rectangle<float> StepEditor::lane() const { return { area.getX() + 52.0f, area.getY() + 20.0f, area.getWidth() - 67.5f, 194.0f }; }

    juce::Rectangle<float> StepEditor::barArea(int step) const
    {
        const auto l = lane();
        const float pitch = l.getWidth() / 16.0f;
        return { l.getX() + pitch * static_cast<float>(step) + 4.0f, l.getY(), pitch - 8.0f, l.getHeight() };
    }

    int StepEditor::stepAt(float x) const
    {
        const auto l = lane();
        return juce::jlimit(0, 15, static_cast<int>(std::floor((x - l.getX()) / (l.getWidth() / 16.0f))));
    }

    float StepEditor::valueAt(float y) const
    {
        const auto l = lane();
        return juce::jlimit(-1.0f, 1.0f, (l.getCentreY() - y) / (0.5f * l.getHeight()));
    }

    bool StepEditor::readValues()
    {
        bool moved = false;
        for (int i = 0; i < 16; ++i)
        {
            const auto n = juce::String(i + 1);
            const float v = valueOf(idOf("s" + n));
            const bool s = valueOf(idOf("slide" + n)) >= 0.5f, a = valueOf(idOf("accent" + n)) >= 0.5f;
            auto& was = value[static_cast<std::size_t>(i)];
            moved = moved || was != v || slide[static_cast<std::size_t>(i)] != s || accent[static_cast<std::size_t>(i)] != a;
            was = v;
            slide[static_cast<std::size_t>(i)] = s;
            accent[static_cast<std::size_t>(i)] = a;
        }
        const int len = juce::jlimit(1, 16, juce::roundToInt(valueOf(idOf("length"))));
        const int now = playingOf ? juce::jlimit(-1, 15, playingOf()) : -1;
        moved = moved || len != steps || now != playingShown;
        steps = len;
        playingShown = now;
        if (moved)
            repaint();
        return moved;
    }

    std::vector<Handle> StepEditor::handles() const
    {
        const auto l = lane();
        return { Handle { Handle::Kind::bend, 16, { l.getX() + l.getWidth() / 16.0f * static_cast<float>(steps), area.getY() + 236.0f } } };
    }

    juce::StringArray StepEditor::settingsOf(const Handle&) const { return { idOf("length") }; }

    void StepEditor::dragTo(const Handle&, juce::Point<float> to)
    {
        const auto l = lane();
        const int n = juce::jlimit(1, 16, juce::roundToInt((to.x - l.getX()) / (l.getWidth() / 16.0f)));
        touch(idOf("length"), static_cast<float>(n));
        readValues();
    }

    juce::String StepEditor::readoutOf(const Handle&) const { return "Length " + juce::String(steps); }

    void StepEditor::setStep(int step, float v)
    {
        const int i = juce::jlimit(0, 15, step);
        touch(idOf("s" + juce::String(i + 1)), juce::jlimit(-1.0f, 1.0f, v));
        value[static_cast<std::size_t>(i)] = juce::jlimit(-1.0f, 1.0f, v);
        lastSet = i;
        lastValue = value[static_cast<std::size_t>(i)];
    }

    bool StepEditor::pressOff(juce::Point<float> at, const juce::ModifierKeys& mods)
    {
        const auto l = lane();
        stroking = false;
        strokeWords.clear();
        if (at.x < l.getX() || at.x > l.getRight())
            return false;
        const int step = stepAt(at.x);
        const auto n = juce::String(step + 1);
        if (at.y < area.getY() + 17.0f) // its top mark: slide or not
        {
            touch(idOf("slide" + n), slide[static_cast<std::size_t>(step)] ? 0.0f : 1.0f);
            readValues();
            return true;
        }
        if (at.y >= area.getY() + 217.0f && at.y < area.getY() + 228.0f) // its foot mark: accent or not
        {
            touch(idOf("accent" + n), accent[static_cast<std::size_t>(step)] ? 0.0f : 1.0f);
            readValues();
            return true;
        }
        if (at.y >= area.getY() + 228.0f) // the numbers' row
            return false;
        stroking = true;
        fine = mods.isCtrlDown();
        strokeAt = at;
        pressStep = step;
        pressY = at.y;
        pressValue = value[static_cast<std::size_t>(step)];
        if (mods.isShiftDown() && lastSet >= 0 && lastSet != step)
        {
            // a straight line from the step set last to this one
            const int from = lastSet;
            const float a = lastValue, b = valueAt(at.y);
            const int lo = std::min(from, step), hi = std::max(from, step);
            for (int i = lo; i <= hi; ++i)
            {
                const float t = static_cast<float>(i - from) / static_cast<float>(step - from);
                setStep(i, a + (b - a) * t);
            }
            lastSet = step;
            lastValue = b;
            const auto dot = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "));
            const auto signedValue = [](float v) { return (v < 0.0f ? juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) : juce::String("+")) + juce::String(std::abs(v), 2); };
            strokeWords = "Steps " + juce::String(lo + 1) + " to " + juce::String(hi + 1) + dot + signedValue(from < step ? a : b) + " to " + signedValue(from < step ? b : a);
            strokeFrom = lo;
            strokeTo = step;
            readValues();
            repaint();
            return true;
        }
        strokeFrom = strokeTo = step;
        setStep(step, valueAt(at.y));
        strokeWords = "Step " + n + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + juce::String(value[static_cast<std::size_t>(step)], 2);
        readValues();
        repaint();
        return true;
    }

    void StepEditor::dragOff(juce::Point<float> at)
    {
        if (! stroking)
            return;
        strokeAt = at;
        const int step = stepAt(at.x);
        if (fine)
        {
            // Ctrl: the step pressed moves slowly, the others stay
            setStep(pressStep, pressValue + (pressY - at.y) / (0.5f * lane().getHeight()) * fineFactor);
            strokeWords = "Step " + juce::String(pressStep + 1) + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + juce::String(value[static_cast<std::size_t>(pressStep)], 2);
            readValues();
            repaint();
            return;
        }
        const float v = valueAt(at.y);
        // the bars passed between the last and this one take the line between them, so a quick stroke leaves no gap
        const int from = strokeTo;
        const float fromValue = value[static_cast<std::size_t>(juce::jlimit(0, 15, from))];
        if (step != from && std::abs(step - from) > 1)
            for (int i = from + (step > from ? 1 : -1); i != step; i += step > from ? 1 : -1)
                setStep(i, fromValue + (v - fromValue) * static_cast<float>(i - from) / static_cast<float>(step - from));
        setStep(step, v);
        strokeTo = step;
        strokeWords = "Step " + juce::String(step + 1) + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + juce::String(v, 2);
        readValues();
        repaint();
    }

    void StepEditor::mouseDrag(const juce::MouseEvent& e)
    {
        if (stroking && e.mods.isCtrlDown() != fine)
        {
            fine = e.mods.isCtrlDown(); // Ctrl pressed or let go: the step in hand from where it is
            pressStep = stepAt(e.position.x);
            pressValue = value[static_cast<std::size_t>(pressStep)];
            pressY = e.position.y;
        }
        Editor::mouseDrag(e);
    }

    void StepEditor::mouseUp(const juce::MouseEvent& e)
    {
        Editor::mouseUp(e);
        stroking = false;
        strokeWords.clear();
        repaint();
    }

    void StepEditor::drawStroke(juce::Point<float> from, juce::Point<float> to, bool shift, bool slow)
    {
        juce::ModifierKeys mods((shift ? juce::ModifierKeys::shiftModifier : 0) | (slow ? juce::ModifierKeys::ctrlModifier : 0));
        if (pressOff(from, mods) && from != to)
            dragOff(to);
        endTouches();
        stroking = false;
        strokeWords.clear();
        repaint();
    }

    void StepEditor::strokeForPicture(juce::Point<float> from, juce::Point<float> to)
    {
        if (pressOff(from, {}) && from != to)
            dragOff(to);
        repaint();
    }

    void StepEditor::letGoForPicture()
    {
        endTouches();
        stroking = false;
        strokeWords.clear();
        repaint();
    }

    void StepEditor::doubleClicked(juce::Point<float> at, int handle)
    {
        if (handle >= 0)
        {
            touch(idOf("length"), 16.0f);
            readValues();
            return;
        }
        const auto l = lane();
        if (at.x < l.getX() || at.x > l.getRight() || at.y < area.getY() + 17.0f || at.y >= area.getY() + 217.0f)
            return;
        setStep(stepAt(at.x), 0.0f);
        stroking = false;
        strokeWords.clear();
        readValues();
    }

    void StepEditor::paintPicture(juce::Graphics& g)
    {
        const auto& skin = context.skin();
        const auto& p = skin.colours;
        const auto hue = p.seqHue, ink = p.screenInk;
        coolsynth::kit::drawScreen(g, skin, area);
        juce::Graphics::ScopedSaveState keep(g);
        g.reduceClipRegion(area.reduced(1.0f).toNearestInt());
        const auto l = lane();
        const float pitch = l.getWidth() / 16.0f, zero = l.getCentreY();
        const float top = area.getY() + 8.0f, foot = area.getY() + 226.0f;
        // the playing step lit behind its bar
        if (playingShown >= 0)
        {
            const auto bar = barArea(playingShown);
            g.setColour(hue.withAlpha(0.14f));
            g.fillRoundedRectangle({ bar.getX() - 3.0f, top, pitch - 2.0f, foot - top }, 3.0f);
            coolsynth::kit::noteDrawn("playing", { bar.getX() - 3.0f, top, pitch - 2.0f, foot - top }, "step " + juce::String(playingShown + 1));
        }
        g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::mono, 11.0f));
        const std::array<std::pair<float, const char*>, 5> rulers { std::pair { 1.0f, "+100 %" }, std::pair { 0.5f, "+50" }, std::pair { 0.0f, "0" },
                                                                     std::pair { -0.5f, "\xe2\x88\x92" "50" }, std::pair { -1.0f, "\xe2\x88\x92" "100 %" } };
        for (const auto& [v, words] : rulers)
        {
            const float y = zero - v * 0.5f * l.getHeight();
            g.setColour(ink.withAlpha(v == 0.0f ? 0.16f : 0.08f));
            g.fillRect(l.getX(), y - 0.5f, l.getWidth(), 1.0f);
            g.setColour(ink.withAlpha(0.62f));
            g.drawText(juce::String(juce::CharPointer_UTF8(words)), juce::Rectangle<float>(area.getX() + 6.0f, y - 7.0f, 46.0f, 14.0f), juce::Justification::centredLeft, false);
        }
        for (int beat = 4; beat < 16; beat += 4) // a line every four steps
        {
            g.setColour(ink.withAlpha(0.08f));
            g.fillRect(l.getX() + pitch * static_cast<float>(beat) - 0.5f, top, 1.0f, foot - top);
        }
        const auto pale = juce::Colour(0xffeef2f4);
        g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::mono, 10.0f));
        for (int i = 0; i < 16; ++i)
        {
            const auto bar = barArea(i);
            const float v = value[static_cast<std::size_t>(i)];
            const float y = zero - v * 0.5f * l.getHeight();
            const bool played = i < steps;
            auto shape = juce::Rectangle<float>(bar.getX(), std::min(y, zero), bar.getWidth(), std::max(2.0f, std::abs(y - zero)));
            g.setColour(hue.withAlpha(played ? 1.0f : 0.35f));
            g.fillRoundedRectangle(shape, 2.0f);
            coolsynth::kit::noteDrawn("bar", shape, "step " + juce::String(i + 1));
            const auto mark = [&](float markY, bool on, const char* what)
            {
                const juce::Rectangle<float> m { bar.getX() + 6.0f, markY, bar.getWidth() - 12.0f, 3.0f };
                g.setColour(pale.withAlpha(on ? 0.95f : 0.14f));
                g.fillRoundedRectangle(m, 1.5f);
                coolsynth::kit::noteDrawn(what, m, "step " + juce::String(i + 1));
            };
            mark(area.getY() + 10.0f, slide[static_cast<std::size_t>(i)], "slide");
            mark(area.getY() + 221.0f, accent[static_cast<std::size_t>(i)], "accent");
            g.setColour(ink.withAlpha(i == playingShown ? 1.0f : i % 4 == 0 ? 0.85f : 0.5f));
            g.drawText(juce::String(i + 1), juce::Rectangle<float>(bar.getCentreX() - 14.0f, area.getY() + 230.0f, 28.0f, 13.0f), juce::Justification::centred, false);
        }
        // Length: its line at the end of the steps played, its tab under the lane with the number
        {
            const float x = l.getX() + pitch * static_cast<float>(steps);
            g.setColour(hue);
            g.fillRect(x - 0.75f, top, 1.5f, foot - top);
            const bool hot = hotHandle() >= 0;
            const juce::Rectangle<float> tab { x - 9.0f - (hot ? 1.0f : 0.0f), area.getY() + 228.0f, 18.0f + (hot ? 2.0f : 0.0f), 16.0f };
            const auto shown = tab.withX(juce::jlimit(area.getX() + 1.0f, area.getRight() - tab.getWidth() - 1.0f, tab.getX()));
            g.fillRoundedRectangle(shown, 4.0f);
            g.setColour(juce::Colour(0xff06090b));
            g.setFont(coolsynth::kit::fontOf(coolsynth::kit::Face::monoBold, 10.0f));
            g.drawText(juce::String(steps), shown, juce::Justification::centred, false);
            coolsynth::kit::noteDrawn("length", shown, juce::String(steps));
        }
        // a stroke's read-out by the pointer (a drag on the Length tab has the editor's own)
        if (stroking && strokeWords.isNotEmpty())
        {
            const auto font = coolsynth::kit::fontOf(coolsynth::kit::Face::monoBold, 13.0f);
            const float w = std::ceil(juce::GlyphArrangement::getStringWidth(font, strokeWords)) + 12.0f, h = 17.0f;
            auto plate = juce::Rectangle<float>(strokeAt.x + 12.0f, strokeAt.y - h - 8.0f, w, h);
            if (plate.getRight() > area.getRight() - 4.0f)
                plate.setX(strokeAt.x - 12.0f - w);
            plate.setY(juce::jlimit(area.getY() + 2.0f, area.getBottom() - h - 2.0f, plate.getY()));
            g.setColour(juce::Colours::black.withAlpha(0.35f));
            g.fillRoundedRectangle(plate.translated(0.0f, 1.0f), 4.0f);
            g.setColour(juce::Colour(0xfff4f8fa));
            g.fillRoundedRectangle(plate, 4.0f);
            g.setColour(juce::Colour(0xff10171c));
            g.setFont(font);
            g.drawText(strokeWords, plate, juce::Justification::centred, false);
            coolsynth::kit::noteDrawn("readout", plate, strokeWords);
        }
    }

    juce::String StepEditor::says() const
    {
        juce::StringArray bars;
        for (int i = 0; i < 16; ++i)
            bars.add(juce::String(value[static_cast<std::size_t>(i)], 2) + (slide[static_cast<std::size_t>(i)] ? " slide" : "") + (accent[static_cast<std::size_t>(i)] ? " accent" : ""));
        return "picture, the Step Seq's 16 bars (-1 to +1 on the middle line): " + bars.joinIntoString(", ") + "; Length " + juce::String(steps)
               + (playingShown >= 0 ? ", step " + juce::String(playingShown + 1) + " playing (lit)" : juce::String())
               + (strokeWords.isNotEmpty() ? "; drawing: " + strokeWords : juce::String())
               + (readoutWords.isNotEmpty() ? "; dragging: " + readoutWords : juce::String())
               + " (.bar.N takes a value -1 to 1 or a choice 'x y'; .stroke a choice 'x1 y1 x2 y2', 0 to 1 of the picture, as one drag across; "
                 ".line.N a value: a straight line from the step set last to step N; .slide.N, .accent.N switch it; .length a value 1 to 16 as its "
                 "tab's drag)";
    }

    juce::String StepEditor::actForMcp(const juce::String& part, std::optional<double> v, const juce::String& choice)
    {
        if (part.isEmpty())
            return says();
        const auto l = lane();
        const auto barMiddle = [&](int i, float to) { return juce::Point<float>(barArea(i).getCentreX(), l.getCentreY() - juce::jlimit(-1.0f, 1.0f, to) * 0.5f * l.getHeight()); };
        if (part.startsWith("bar."))
        {
            const int i = numberIn(part, 4) - 1;
            if (i < 0 || i > 15)
                return "no step " + juce::String(i + 1) + " (1 to 16)";
            if (const auto pair = pairIn(choice); pair.has_value())
                drawStroke(atShare(pair->x, pair->y), atShare(pair->x, pair->y));
            else if (v.has_value())
                drawStroke(barMiddle(i, static_cast<float>(*v)), barMiddle(i, static_cast<float>(*v)));
            else
                return "give a value -1 to 1 or a choice 'x y'";
            return "set (one undo step); " + says();
        }
        if (part == "stroke")
        {
            juce::StringArray xs;
            xs.addTokens(choice.replace(",", " "), " ", "");
            xs.removeEmptyStrings();
            if (xs.size() != 4)
                return "give a choice 'x1 y1 x2 y2', 0 to 1 of the picture";
            drawStroke(atShare(xs[0].getFloatValue(), xs[1].getFloatValue()), atShare(xs[2].getFloatValue(), xs[3].getFloatValue()));
            return "drawn (one undo step); " + says();
        }
        if (part.startsWith("line."))
        {
            const int i = numberIn(part, 5) - 1;
            if (i < 0 || i > 15 || ! v.has_value())
                return "give step 1 to 16 and a value -1 to 1";
            const auto at = barMiddle(i, static_cast<float>(*v));
            drawStroke(at, at, true);
            return "a straight line drawn (one undo step); " + says();
        }
        if (part.startsWith("slide.") || part.startsWith("accent."))
        {
            const bool isSlide = part.startsWith("slide.");
            const int i = numberIn(part, isSlide ? 6 : 7) - 1;
            if (i < 0 || i > 15)
                return "no step " + juce::String(i + 1) + " (1 to 16)";
            const auto at = juce::Point<float>(barArea(i).getCentreX(), area.getY() + (isSlide ? 11.0f : 222.0f));
            drawStroke(at, at);
            return "switched (one undo step); " + says();
        }
        if (part == "length")
        {
            if (! v.has_value())
                return "give a value 1 to 16";
            const float x = l.getX() + l.getWidth() / 16.0f * static_cast<float>(juce::jlimit(1, 16, juce::roundToInt(*v)));
            dragHandle(0, { x, handles().front().at.y });
            return "Length dragged (one undo step); " + says();
        }
        return Editor::actForMcp(part, v, choice);
    }
}
