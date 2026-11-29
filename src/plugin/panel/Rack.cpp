#include "plugin/panel/Rack.h"

#include <cmath>
#include <optional>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Screens.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Samples.h"

/*
    Layout, in design pixels, read off coolsynth-etched-window.html at width 1280 with one CSS pixel on one device
    pixel (build/wp06-measure/), states "Lid open", "A card unfolded, a knob's box" and "Compact and folded". The editor
    starts at the drawing's 324.34, here 324 (see PlayStrip.cpp); a row's top is rounded to a whole pixel (the compact
    rows sit a quarter pixel off), and inside a row everything is where the drawing has it.
*/
namespace coolsynth::panel
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;
        using coolsynth::controls::Knob;
        using coolsynth::ui::RoutingRow;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        // A row (.row): its label (.rowlab) 48 wide at 17, then its cards 8 apart from 73 to 1263
        constexpr float rowLeft = 17.0f, labelWidth = 48.0f, firstX = 73.0f, rowRight = 1263.0f, gap = 8.0f;
        // A card (.card): 292 wide, 114 high; compact (.card.cmp) 54. An empty slot (.slot) 113, lowered 54; a tile 44 wide.
        constexpr float cardWidth = 292.0f, cardHeight = 114.0f, compactHeight = 54.0f, slotHeight = 113.0f, tileWidth = 44.0f;
        // Inside a card: the header (.ch) 26 under its 1 px edge, the little screen (.disp) 68 by 70, 4 knobs of 44
        constexpr float headerMiddle = 13.5f, arrowX = 9.0f, arrowWidth = 8.36f, tagX = 24.36f, tagY = 5.5f;
        const juce::Rectangle<float> screenArea { 9.0f, 35.0f, 68.0f, 70.0f };
        constexpr float knobX = 83.0f, knobStep = 52.0f, knobY = 36.08f, knobSize = 44.0f;
        // Unfolded (.cardwrap): a line under the main four, then rows of 4 knobs 75.84 apart, indented to sit under them
        constexpr float sepY = 113.0f, moreTop = 122.0f, moreRowStep = 75.84f, moreX = 82.67f, moreStep = 51.33f;
        // Compact (.cmp): the title (.ttl) 84 wide, the bars (.bars) a grid of 2 by 2, 19 high, 4 apart
        constexpr float barsX = 101.0f, barsY = 6.0f, barHeight = 19.0f, barGap = 4.0f;

        juce::Font typeFont() { return kit::cssFont(kit::Face::labelBold, 12.0f, 0.08f); }   // .ty
        juce::Font moreFont() { return kit::cssFont(kit::Face::labelBold, 10.5f, 0.08f); }   // .more
        juce::Font barFont() { return kit::cssFont(kit::Face::labelBold, 10.5f, 0.08f); }    // .bar span

        juce::Rectangle<int> whole(juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

        /** A card's knob: the drawing's .kb (48 wide) about the same middle, 56 wide so that a number as long as
            "12.00 kHz" is not cut off (the drawing's lets it run over, as CSS does); 2 over each neighbour. */
        juce::Rectangle<float> cardKnobBox(juce::Point<float> knobTopLeft)
        {
            const auto box = coolsynth::controls::Knob::boxOf(knobTopLeft, 44.0f);
            return box.withSizeKeepingCentre(56.0f, box.getHeight());
        }

        /** The small arrow the drawing sets before a label ("▾ Sources"): its advance, as the browser's fallback glyph. */
        float arrowAdvance(float em) { return 0.66f * em; }

        /** A label read from the bottom up, centred in `box` (.rowlab span: vertical-rl turned half round), with its
            arrow first: ▾ open, ▸ folded or compact. */
        void verticalLabel(juce::Graphics& g, const kit::Skin& skin, const juce::String& words, bool open, juce::Rectangle<float> box)
        {
            const auto font = type::silk();
            const auto text = " " + words.toUpperCase();
            const float em = 9.5f, length = arrowAdvance(em) + widthOf(font, text);
            juce::Graphics::ScopedSaveState s(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, box.getCentreX(), box.getCentreY()));
            const float x = box.getCentreX() - length * 0.5f, y = box.getCentreY();
            triangle(g, skin.colours.dim, { x + arrowAdvance(em) * 0.5f, y }, em, open);
            letter(g, font, skin.colours.dim, text, x + arrowAdvance(em), y);
        }

        /** A dashed edge in --dash (.slot, .tile, .fold): 1 px, dashes of 3. */
        void dashedBox(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> area, float corner)
        {
            juce::Path edge, dashed;
            edge.addRoundedRectangle(area.reduced(0.5f), corner - 0.5f);
            const float dashes[] { 3.0f, 3.0f };
            juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dashes, 2);
            g.setColour(skin.colours.dash);
            g.fillPath(dashed);
        }

        /** An empty slot's tag (.slot .tag): no ground, a 1 px edge in --line, its code in --dim; 18 high. */
        float emptyTagWidth(const juce::String& code) { return kit::shapedWidth(kit::tagFont(), code) + 12.0f; }
        void emptyTag(juce::Graphics& g, const kit::Skin& skin, juce::Rectangle<float> area, const juce::String& code)
        {
            g.setColour(skin.colours.line);
            g.drawRoundedRectangle(area.reduced(0.5f), 1.5f, 1.0f);
            g.setColour(skin.colours.dim);
            g.setFont(kit::tagFont());
            kit::shapedText(g, code, juce::Rectangle<float>(area.getX() + 6.0f, area.getY() + 4.0f, area.getWidth(), 10.0f), juce::Justification::centredLeft, false);
        }

        float tagWidth(const juce::String& code) { return kit::shapedWidth(kit::tagFont(), code) + 10.0f; }

        /** A setting's value as a number in its own units: a slot's value in its type's units, any other as JUCE has it. */
        float unitsOf(const juce::RangedAudioParameter& p)
        {
            if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
            {
                const int n = p.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& d = generic->currentDescriptor();
                if (n >= 1 && n <= d.usedParams)
                    return sv3::descriptorToUnits(d.params[static_cast<std::size_t>(n - 1)], p.getValue());
            }
            return p.convertFrom0to1(p.getValue());
        }

        /** "-35%", as the two-faces mock-up writes an amount on the hint line. */
        juce::String percent(float a)
        {
            return (std::abs(a) < 0.05f ? juce::String(a * 100.0f, 1) : juce::String(juce::roundToInt(a * 100.0f))) + "%";
        }

        /** Repaints a component through the ledger only when it is in view. */
        bool inView(const juce::Component& c)
        {
            for (auto* at = &c; at != nullptr; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return true;
        }
    }

    juce::String CardView::where() const
    {
        // As the two-faces mock-up words a setting's place: "A · G1 VA", "Master · F1 Delay", "A · Amp". GAP (WP06
        // question): the Notes card's, which the mock-up calls "Play"; here "Notes", the card's tag
        if (code == "AMP")
            return juce::String(layer == 1 ? "B" : "A") + dot + "Amp";
        if (code == "NOTES")
            return juce::String(layer == 1 ? "B" : "A") + dot + "Notes";
        return (owner == "M" ? juce::String("Master") : owner) + dot + code + " " + typeName;
    }

    // ---- The parts of a card ---------------------------------------------------------------------------------------

    /** A click on any part of a card puts the model on its slot: a listener on each of the card's parts. */
    struct RackPressWatch final : juce::MouseListener
    {
        std::function<void()> pressed;
        void mouseDown(const juce::MouseEvent&) override
        {
            if (pressed)
                pressed();
        }
    };

    /** A small area of a card that a click works: the compact arrow, the type's name, "N more", a knob's or a bar's name.
        Its look is in its section's kept image. */
    class RackSpot final : public juce::Component, public Clickable, public Choosable
    {
    public:
        RackSpot()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        std::function<void()> onClick;
        std::function<juce::StringArray()> listChoices;              // a type's name: the types
        std::function<bool(const juce::String&, juce::String&)> pick; // and one chosen by name

        void click() override
        {
            if (onClick)
                onClick();
        }
        [[nodiscard]] juce::StringArray choices() const override { return listChoices ? listChoices() : juce::StringArray(); }
        bool choose(const juce::String& choice, juce::String& said) override
        {
            if (! pick)
            {
                said = "it takes no choice";
                return false;
            }
            return pick(choice, said);
        }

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

    /** A compact card's bar (.bar): its ground, its fill from the left, a thin line for a routing, its name and its value.
        It paints all of itself (the fill lies over the ground's set-in edge). A drag left or right sets it, the bar's width
        for the whole travel, Shift a quarter as fast, one undo step a drag; a double-click resets it; the wheel nudges. */
    class RackBar final : public juce::Component, public Settable
    {
    public:
        explicit RackBar(Rack& r) : rack(r)
        {
            setWantsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        }

        Place place;

        void bind(const Place& p)
        {
            place = p;
            parameter = rack.parameter(p.setting.id);
            stops = parameter != nullptr ? rack.stopsOf(*parameter) : 0;
            setTitle(p.setting.name);
            shownValue = -1.0f;
            (void) refresh();
        }

        bool refresh()
        {
            if (parameter == nullptr)
                return false;
            const float v = parameter->getValue();
            const auto text = parameter->getCurrentValueAsText();
            std::optional<kit::Ring> line;
            for (const auto& row : rack.routings().movers(place.setting.id))
            {
                line = kit::Ring { rack.sourceColour(row.source), v, juce::jlimit(0.0f, 1.0f, v + row.amount) };
                break;
            }
            const bool same = v == shownValue && text == shownText
                              && line.has_value() == ring.has_value() && (! line.has_value() || (line->to == ring->to && line->colour == ring->colour));
            if (same)
                return false;
            shownValue = v;
            shownText = text;
            ring = line;
            setHelpText(rack.describe(place));
            if (inView(*this))
                rack.repaints().ask(*this);
            return true;
        }

        [[nodiscard]] float value() const noexcept { return shownValue < 0.0f ? 0.0f : shownValue; }
        [[nodiscard]] const juce::String& valueText() const noexcept { return shownText; }

        /** The least room the drawing leaves between a bar's name and its value where they do not meet (Pitch, 1.95). */
        static constexpr float nameGap = 1.95f;

        /** The name as the bar letters it (the user's pick): whole, or, where it would meet the value, cut on a whole
            character where the value begins, ending in an ellipsis; the value is always whole. The hint line has the
            whole name. */
        [[nodiscard]] juce::String lettered() const
        {
            const auto font = barFont();
            const auto name = place.setting.name.toUpperCase();
            const float room = static_cast<float>(getWidth()) - 6.0f - kit::shapedWidth(Knob::numberFont(), shownText) - nameGap - 6.0f;
            if (widthOf(font, name) <= room)
                return name;
            // U+2026 where the lettering's face has it, else three dots
            static const juce::String dots = font.getTypefacePtr() != nullptr && font.getTypefacePtr()->getNominalGlyphForCodepoint(0x2026).has_value()
                                                 ? juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")) : juce::String("...");
            for (int n = name.length() - 1; n > 0; --n)
                if (const auto cut = name.substring(0, n).trimEnd() + dots; widthOf(font, cut) <= room)
                    return cut;
            return widthOf(font, dots) <= room ? dots : juce::String();
        }

        bool setFromOutside(float travel, juce::String& said) override
        {
            if (parameter == nullptr || place.setting.chooser)
            {
                said = parameter == nullptr ? "it has no setting" : "a file or a sample is chosen by name, on the card's knob in its place";
                return false;
            }
            auto& model = rack.model();
            model.beginDrag(*parameter);
            model.dragTo(*parameter, onStop(juce::jlimit(0.0f, 1.0f, travel)));
            model.endDrag(*parameter);
            (void) refresh();
            said = shownText;
            return true;
        }

        void paint(juce::Graphics& g) override
        {
            const auto& p = rack.skin().colours;
            const auto area = getLocalBounds().toFloat();
            kit::drawBar(g, rack.skin(), area, value(), ring);
            letter(g, barFont(), p.ink, lettered(), 6.0f, area.getCentreY());
            g.setColour(p.number);
            g.setFont(Knob::numberFont());
            kit::shapedText(g, shownText, juce::Rectangle<float>(0.0f, 0.0f, area.getWidth() - 6.0f, area.getHeight()), juce::Justification::centredRight, false);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            lastX = e.position.x;
            dragAt = parameter != nullptr ? parameter->getValue() : 0.0f;
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (parameter == nullptr || e.mods.isPopupMenu() || place.setting.chooser) // a file: from its list only
                return;
            const float dx = e.position.x - lastX;
            lastX = e.position.x;
            if (dx == 0.0f)
                return;
            if (! dragging)
            {
                rack.model().beginDrag(*parameter); // at the first movement: a click alone is no undo step
                dragging = true;
            }
            const float inside = juce::jmax(1.0f, static_cast<float>(getWidth()) - 2.0f);
            dragAt = juce::jlimit(0.0f, 1.0f, dragAt + dx / inside / (e.mods.isShiftDown() ? 4.0f : 1.0f));
            rack.model().dragTo(*parameter, onStop(dragAt));
            (void) refresh();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (dragging && parameter != nullptr)
                rack.model().endDrag(*parameter);
            else if (place.setting.chooser && ! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                rack.showChooser(place, *this);
            dragging = false;
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            if (parameter == nullptr || e.mods.isPopupMenu() || place.setting.chooser)
                return;
            rack.model().resetToDefault(*parameter);
            (void) refresh();
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            if (parameter == nullptr || place.setting.chooser)
                return;
            const float step = stops >= 2 ? 1.0f / static_cast<float>(stops - 1) : Knob::wheelStep;
            if (wheel.deltaY != 0.0f)
            {
                rack.model().nudge(*parameter, wheel.deltaY > 0.0f ? step : -step);
                (void) refresh();
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            struct Value final : juce::AccessibilityTextValueInterface
            {
                explicit Value(RackBar& b) : bar(b) {}
                bool isReadOnly() const override { return true; }
                juce::String getCurrentValueAsString() const override { return bar.shownText; }
                void setValueAsString(const juce::String&) override {}
                RackBar& bar;
            };
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(),
                                                                juce::AccessibilityHandler::Interfaces { std::make_unique<Value>(*this) });
        }

    private:
        float onStop(float v) const
        {
            if (stops < 2)
                return v;
            const float last = static_cast<float>(stops - 1);
            return std::round(v * last) / last;
        }

        Rack& rack;
        juce::RangedAudioParameter* parameter = nullptr;
        int stops = 0;
        float shownValue = -1.0f, lastX = 0.0f, dragAt = 0.0f;
        juce::String shownText;
        std::optional<kit::Ring> ring;
        bool dragging = false;
    };

    /** A card's little screen: its glass is in the section's kept image; this draws on it, for the seven types a
        mock-up draws (VA, SVF, Ladder, Delay, Reverb, the Amp, Notes), the approved drawing's shape moved by the
        settings (Screens.h, the user's pick); the other 31 types the approved page's picture moved by the one or two
        settings it is about (D381, screens::pictureOf), or held still where no true picture can be made. At rest
        nothing moves; movement with the note comes with WP08's live pass. */
    class RackScreen final : public juce::Component
    {
    public:
        explicit RackScreen(Rack& r) : rack(r) { setInterceptsMouseClicks(false, false); }

        enum class Drawing { none, wave, filter, delay, reverb, envelope, voices, type };

        void setUp(const CardView& v)
        {
            drawing = Drawing::none;
            ids.clear();
            names.clear();
            outline.clear();
            outlineOf = -1;
            colour = rack.skin().colours.source;
            const auto idOf = [&v](const juce::String& name)
            {
                for (const auto& s : v.settings.main)
                    if (s.name == name)
                        return s.id;
                for (const auto& s : v.settings.rest)
                    if (s.name == name)
                        return s.id;
                return juce::String();
            };
            const auto part = v.layer == 1 ? pv::Part::b : pv::Part::a;
            const auto& p = rack.skin().colours;
            kind = v.kind == mainKnobs::Kind::source ? 0 : v.kind == mainKnobs::Kind::filter ? 1 : 2;
            type = v.typeName;
            if (v.kind == mainKnobs::Kind::filter)
                colour = p.filter;
            else if (v.kind == mainKnobs::Kind::effect)
                colour = p.effect;
            if (v.empty)
                ;
            else if (v.kind == mainKnobs::Kind::source && v.typeName == "VA")
            {
                drawing = Drawing::wave;
                ids = { idOf("Shape"), idOf("Pulse Width") }; // Unison and Detune do not change the picture
            }
            else if (v.kind == mainKnobs::Kind::filter && (v.typeName == "SVF" || v.typeName == "Ladder"))
            {
                drawing = Drawing::filter;
                ids = { idOf("Cutoff"), idOf("Resonance"), idOf("Mode") };
                names = { "", "", "Mode" };
            }
            else if (v.kind == mainKnobs::Kind::effect && v.typeName == "Delay")
            {
                drawing = Drawing::delay;
                ids = { idOf("Feedback"), idOf("Time") };
            }
            else if (v.kind == mainKnobs::Kind::effect && v.typeName == "Reverb")
            {
                drawing = Drawing::reverb;
                ids = { idOf("Size") };
            }
            else if (v.kind == mainKnobs::Kind::amp)
            {
                drawing = Drawing::envelope;
                colour = p.screenInk;
                ids = { pv::envelopeParameterId(part, 1, "attack"), pv::envelopeParameterId(part, 1, "decay"),
                        pv::envelopeParameterId(part, 1, "sustain"), pv::envelopeParameterId(part, 1, "release") };
            }
            else if (v.kind == mainKnobs::Kind::notes)
            {
                drawing = Drawing::voices;
                colour = p.screenInk;
                ids = { pv::playParameterId(part, "voices") };
            }
            else if (screens::pagePath(kind, type) != nullptr)
            {
                // the other 31 (D381): every setting of the slot, by its name, for its type's picture
                drawing = Drawing::type;
                std::vector<mainKnobs::Setting> all(v.settings.main.begin(), v.settings.main.end());
                all.insert(all.end(), v.settings.rest.begin(), v.settings.rest.end());
                for (const auto& s : all)
                    if (s.id.isNotEmpty())
                    {
                        ids.push_back(s.id);
                        names.add(s.name);
                    }
            }
            values.clear();
            texts.clear();
            (void) refresh();
            rack.repaints().ask(*this);
        }

        /** Reads its settings; true and a repaint when one changed. */
        bool refresh()
        {
            std::vector<float> now;
            juce::StringArray textsNow;
            for (std::size_t i = 0; i < ids.size(); ++i)
            {
                auto* p = rack.parameter(ids[i]);
                now.push_back(p != nullptr ? p->getValue() : 0.0f);
                now.push_back(p != nullptr ? unitsOf(*p) : 0.0f);
                // the words of the few choices a picture reads (a Sample's or Grain's other texts can ask the library)
                static const juce::StringArray worded { "Mode", "Loop", "Curve", "Grid" };
                textsNow.add(p != nullptr && i < static_cast<std::size_t>(names.size()) && worded.contains(names[static_cast<int>(i)]) ? p->getCurrentValueAsText() : juce::String());
            }
            // the outline from this reading: values still holds the last one (empty just after setUp)
            const bool outlineMoved = drawing == Drawing::type && readOutline(now);
            if (now == values && textsNow == texts && ! outlineMoved)
                return false;
            values = std::move(now);
            texts = std::move(textsNow);
            if (drawing == Drawing::type)
            {
                screens::Reading reading;
                reading.place = [this](const juce::String& name) { return valueOf(values, name, 0); };
                reading.units = [this](const juce::String& name) { return valueOf(values, name, 1); };
                reading.text = [this](const juce::String& name)
                {
                    const int i = names.indexOf(name);
                    return i >= 0 && i < texts.size() ? texts[i] : juce::String();
                };
                picture = screens::pictureOf(kind, type, reading, outline);
            }
            if (inView(*this))
                rack.repaints().ask(*this);
            return true;
        }

        /** The picture as it is now (Drawing::type), for tests. */
        [[nodiscard]] const screens::Picture& shown() const noexcept { return picture; }

        void paint(juce::Graphics& g) override
        {
            if (drawing == Drawing::none || values.empty())
                return;
            const auto n = [this](std::size_t i) { return 2 * i < values.size() ? values[2 * i] : 0.0f; };      // its knob's place
            const auto u = [this](std::size_t i) { return 2 * i + 1 < values.size() ? values[2 * i + 1] : 0.0f; }; // its units
            juce::Path line;
            bool fill = false;
            switch (drawing)
            {
                case Drawing::wave: line = screens::wave(u(0), u(1)); break;
                case Drawing::filter: line = screens::filter(texts[2], n(0), u(1)); fill = true; break;
                case Drawing::delay: line = screens::taps(u(0), u(1)); break;
                case Drawing::reverb: line = screens::decay(n(0)); fill = true; break;
                case Drawing::envelope: line = screens::envelope(n(0), n(1), n(2), n(3)); fill = true; break;
                case Drawing::voices: line = screens::dashes(juce::roundToInt(u(0))); break;
                case Drawing::type: line = picture.line; fill = picture.fill; break;
                case Drawing::none: return;
            }
            // the drawing's box, 96 by 70, stretched to the glass (.disp: preserveAspectRatio none), its line 2 wide in
            // that box and its fill at 18 % (.fillp)
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(getLocalBounds());
            const auto box = juce::AffineTransform::scale(static_cast<float>(getWidth()) / screens::boxWidth, static_cast<float>(getHeight()) / screens::boxHeight);
            if (fill)
            {
                g.setColour(colour.withAlpha(0.18f));
                g.fillPath(screens::filled(line), box);
            }
            g.setColour(colour);
            g.strokePath(line, juce::PathStrokeType(2.0f), box);
        }

    private:
        /** Sample and Grain: the outline of the recording the slot plays, when it is in memory (D381). The factory's
            samples (SampleBank) are made when the engine is prepared; until then, and for an instrument of the library
            or a file of the user's, the page's picture. Worked out here, off the paint, once per recording, and kept.
            True when the outline changed. */
        bool readOutline(const std::vector<float>& reading)
        {
            if (type != "Sample" && type != "Grain")
                return false;
            const int which = names.contains("Sample") ? juce::roundToInt(valueOf(reading, "Sample", 1)) : -1;
            // GAP (D381): an instrument of the library or the user's own file: no way in from the message thread
            // that is safe while the audio reads it; the page's picture stays
            const bool ready = which >= 0 && which < sv3::SampleBank::sampleCount && rack.processor().getSampleRate() > 0.0;
            const int now = ready ? which : -1;
            if (now == outlineOf)
                return false;
            outlineOf = now;
            outline = ready ? screens::factoryOutline(which) : screens::Outline();
            return true;
        }

        /** A setting's place (0) or units (1) in a reading by its name; 0 when the name or the reading has none. */
        [[nodiscard]] float valueOf(const std::vector<float>& reading, const juce::String& name, int which) const
        {
            const int i = names.indexOf(name);
            if (i < 0)
                return 0.0f;
            const auto at = 2 * static_cast<std::size_t>(i) + static_cast<std::size_t>(which);
            return at < reading.size() ? reading[at] : 0.0f;
        }

        Rack& rack;
        Drawing drawing = Drawing::none;
        int kind = 0, outlineOf = -1;
        juce::String type;
        std::vector<juce::String> ids;
        juce::StringArray names;
        std::vector<float> values;
        juce::StringArray texts;
        screens::Outline outline;
        screens::Picture picture;
        juce::Colour colour;
    };

    /** A file or sample a slot reads in, in its knob's place (Setting::chooser). GAP (WP06 question): no drawing has
        one; here the plainest that works: its name under it as a knob's, its choice's name where the knob would be, and
        a click opens the list of its choices (the instruments, or the samples), one undo step. The user's own files
        (D207) are not in the list. Its name in the kept image is the section's. */
    class RackChooser final : public juce::Component, public Choosable
    {
    public:
        explicit RackChooser(Rack& r) : rack(r)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        Place place;

        void bind(const Place& p)
        {
            place = p;
            setTitle(p.setting.name);
            shown = "\x01";
            (void) refresh();
        }

        bool refresh()
        {
            auto* p = rack.parameter(place.setting.id);
            const auto now = p != nullptr ? p->getCurrentValueAsText() : juce::String();
            if (now == shown)
                return false;
            shown = now;
            setHelpText(rack.describe(place) + dot + "click: the list");
            if (inView(*this))
                rack.repaints().ask(*this);
            return true;
        }

        [[nodiscard]] const juce::String& valueText() const noexcept { return shown; }
        [[nodiscard]] juce::StringArray choices() const override { return rack.chooserChoices(place); }
        bool choose(const juce::String& choice, juce::String& said) override { return rack.chooseSetting(place, choice, said); }

        void paint(juce::Graphics& g) override
        {
            // the choice's name in the knob's round place, two lines at most
            g.setColour(rack.skin().colours.number);
            g.setFont(Knob::numberFont());
            g.drawFittedText(shown, juce::Rectangle<int>(0, 8, getWidth(), 28), juce::Justification::centred, 2, 0.8f);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                rack.showChooser(place, *this);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press,
                                                                                                       [this] { rack.showChooser(place, *this); }));
        }

    private:
        Rack& rack;
        juce::String shown;
    };

    // ---- A card ----------------------------------------------------------------------------------------------------

    /** A card of a row: open, compact, or an empty slot (a dashed box, or the effects row's narrow tile). Its plate,
        lettering, glass and knob bodies are in its row's kept image; its knobs, bars and screen paint what moves. */
    class RackRow::Card final : public juce::Component, public Clickable, public Choosable
    {
    public:
        Card(RackRow& r, int p) : row(r), rack(r.rack), place(p)
        {
            setMouseClickGrabsKeyboardFocus(false);
            watch.pressed = [this] { pressed(); };
            for (std::size_t k = 0; k < 4; ++k)
            {
                knobs[k] = std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), knobSize, false);
                bars[k] = std::make_unique<RackBar>(rack);
                choosers[k] = std::make_unique<RackChooser>(rack);
                knobNames[k] = std::make_unique<RackSpot>();
                barNames[k] = std::make_unique<RackSpot>();
                for (auto* c : std::initializer_list<juce::Component*> { knobs[k].get(), bars[k].get(), knobNames[k].get(), barNames[k].get(), choosers[k].get() })
                {
                    addChildComponent(*c);
                    c->addMouseListener(&watch, false);
                }
                knobNames[k]->onClick = [this, k] { rack.openBox(placeOf(k), *knobs[k]); };
                barNames[k]->onClick = [this, k] { rack.openBox(placeOf(k), *bars[k]); };
            }
            screen = std::make_unique<RackScreen>(rack);
            addChildComponent(*screen);
            for (auto* s : { &arrow, &type, &more, &own })
            {
                *s = std::make_unique<RackSpot>();
                addChildComponent(**s);
                (*s)->addMouseListener(&watch, false);
            }
            own->onClick = [this] { rack.toggleOwnArp(view); };
            arrow->onClick = [this] { rack.toggleCompact(view); };
            type->onClick = [this] { rack.showTypeList(view, *type); };
            type->listChoices = [this] { return rack.typeChoices(view); };
            type->pick = [this](const juce::String& c, juce::String& said) { return rack.chooseType(view, c, said); };
            more->onClick = [this] { rack.unfold(*this); };
        }

        ~Card() override { forget(); }

        CardView view;
        bool shownCompact = false, lowered = false, tile = false;
        juce::Rectangle<float> area; // in its row

        /** Shows a slot; true when what is printed changed. */
        bool show(const CardView& v)
        {
            if (v == view && named)
                return false;
            const bool newNames = ! named || v.nameBase() != view.nameBase() || v.empty != view.empty || v.settings != view.settings;
            view = v;
            for (std::size_t k = 0; k < 4; ++k)
            {
                const auto& s = view.settings.main[k];
                rack.bindKnob(*knobs[k], placeOf(k));
                bars[k]->bind(placeOf(k));
                choosers[k]->bind(placeOf(k));
                knobNames[k]->setHelpText(s.name + dot + "click: what moves it"); // GAP (WP06 question): the hint line's words
                barNames[k]->setHelpText(s.name + dot + "click: what moves it");
            }
            screen->setUp(view);
            // GAP (WP06 question): the hint line's words for a card's parts
            arrow->setHelpText(juce::String(shownCompact ? "Open the card" : "Make the card compact") + dot + "click");
            type->setHelpText(view.typeName + ": the list of types" + dot + "click");
            more->setHelpText(juce::String(static_cast<int>(view.settings.rest.size())) + " more settings" + dot + "click");
            // GAP (WP07 question): the hint line's words for the Own arp switch
            own->setHelpText(juce::String(view.ownArp == 1 ? "This layer plays its own arp and chord" : "This layer plays the sound's arp and chord")
                             + dot + "click");
            setHelpText(view.empty ? "+ " + addWords() + dot + "click: the list of types" : view.where());
            setTitle(view.empty ? view.code + ", empty" : view.where());
            if (newNames)
                registerNames();
            return true;
        }

        /** The words of an empty slot, as drawn. */
        [[nodiscard]] juce::String addWords() const
        {
            return row.which == 0 ? "Add a source" : row.which == 1 ? "Add a filter or shaper" : juce::String();
        }

        [[nodiscard]] Place placeOf(std::size_t k) const { return { view.settings.main[k], view.where() }; }
        [[nodiscard]] Knob& knob(int k) { return *knobs[static_cast<std::size_t>(k)]; }
        [[nodiscard]] RackBar& bar(int k) { return *bars[static_cast<std::size_t>(k)]; }

        /** Lays its parts out for its place in the row; true when what is printed moved. */
        bool layOut(juce::Rectangle<float> where, bool compact, bool lowerEmpty, bool asTile)
        {
            const bool changed = where != area || compact != shownCompact || lowerEmpty != lowered || asTile != tile;
            area = where;
            shownCompact = compact && ! view.empty;
            lowered = lowerEmpty;
            tile = asTile;
            setBounds(whole(area));
            const auto o = area.getPosition() - getPosition().toFloat();
            const bool open = ! view.empty && ! shownCompact, folded = shownCompact;
            const float w = area.getWidth();
            // GAP (WP06 question): a card narrowed to fit a crowded effects row (no drawing has one) drops its little
            // screen, and the knobs that do not fit; "N more" unfolds it to its whole width with all of them
            const bool narrow = w < cardWidth - 0.5f;
            const float firstKnob = narrow ? screenArea.getX() + 2.0f : knobX;
            for (std::size_t k = 0; k < 4; ++k)
            {
                const bool has = view.settings.main[k].id.isNotEmpty();
                const auto box = cardKnobBox({ firstKnob + knobStep * static_cast<float>(k), knobY }) + o;
                const bool fits = box.getCentreX() + 24.0f <= o.x + w - 4.0f;
                const bool picked = view.settings.main[k].chooser;
                knobs[k]->setBounds(whole(box));
                knobs[k]->setVisible(open && has && fits && ! picked);
                choosers[k]->setBounds(knobs[k]->getBounds().withHeight(juce::roundToInt(knobSize)));
                choosers[k]->setVisible(open && has && fits && picked);
                knobNames[k]->setBounds(whole(knobs[k]->nameArea() + knobs[k]->getPosition().toFloat()));
                knobNames[k]->setVisible(open && has && fits);
                const float barWidth = juce::jmax(10.0f, (w - 114.0f) * 0.5f);
                const auto barArea = juce::Rectangle<float>(barsX + static_cast<float>(k % 2) * (barWidth + barGap), barsY + static_cast<float>(k / 2) * (barHeight + barGap),
                                                            barWidth, barHeight) + o;
                bars[k]->setBounds(whole(barArea));
                bars[k]->setVisible(folded && has);
                barNames[k]->setBounds(whole(juce::Rectangle<float>(barArea.getX() + 1.0f, barArea.getY() + 1.0f,
                                                                    juce::jmin(barArea.getWidth() * 0.5f, widthOf(barFont(), view.settings.main[k].name.toUpperCase()) + 10.0f), barHeight - 2.0f)));
                barNames[k]->setVisible(folded && has);
            }
            screen->setBounds(whole(screenArea + o));
            screen->setVisible(open && ! narrow);
            if (open)
            {
                arrow->setBounds(whole(juce::Rectangle<float>(arrowX - 3.0f, 4.0f, arrowWidth + 6.0f, 19.0f) + o));
                const float nameX = tagX + tagWidth(view.code) + 7.0f;
                type->setBounds(whole(juce::Rectangle<float>(nameX - 2.0f, 4.0f, widthOf(typeFont(), view.typeName.toUpperCase()) + 4.0f, 19.0f) + o));
                const auto words = moreWords();
                const float mw = widthOf(moreFont(), words.toUpperCase());
                more->setBounds(whole(juce::Rectangle<float>(w - 9.0f - mw - 3.0f, 4.0f, mw + 6.0f, 19.0f) + o));
                if (view.ownArp >= 0)
                {
                    const float ow = widthOf(moreFont(), ownArpWords(view).toUpperCase());
                    const float ox = ownArpX(view, area.withPosition(0.0f, 0.0f), view.settings.rest.empty() ? juce::String() : words);
                    own->setBounds(whole(juce::Rectangle<float>(ox - 3.0f, 4.0f, ow + 6.0f, 19.0f) + o));
                }
            }
            else if (folded)
            {
                arrow->setBounds(whole(juce::Rectangle<float>(arrowX - 3.0f, 9.0f, arrowWidth + 6.0f, 19.0f) + o));
                type->setBounds(whole(juce::Rectangle<float>(7.0f, 29.0f, 88.0f, 17.0f) + o));
            }
            arrow->setVisible(! view.empty);
            type->setVisible(! view.empty && view.typeId.isNotEmpty());
            more->setVisible(open && ! view.settings.rest.empty());
            own->setVisible(open && view.ownArp >= 0);
            return changed;
        }

        [[nodiscard]] juce::String moreWords() const { return juce::String(static_cast<int>(view.settings.rest.size())) + " more"; }

        /** The Notes card's switch (D380), as the two-faces mock-up words it in the card's header, before "N more".
            GAP (WP07 question): its place and words, and how "on" looks (here only its words differ). */
        [[nodiscard]] static juce::String ownArpWords(const CardView& v) { return v.ownArp == 1 ? "Own arp: on" : "Own arp: off"; }
        /** Where its words start in a card of `area` (its row's coordinates), 12 before "N more" (or the right edge). */
        [[nodiscard]] static float ownArpX(const CardView& v, juce::Rectangle<float> area, const juce::String& moreText)
        {
            const float moreStart = moreText.isNotEmpty() ? area.getRight() - 9.0f - widthOf(moreFont(), moreText.toUpperCase()) : area.getRight() - 9.0f;
            return moreStart - 12.0f - widthOf(moreFont(), ownArpWords(v).toUpperCase());
        }

        /** Its still parts, into its row's image (in the row's coordinates). */
        void paintStill(juce::Graphics& g) const
        {
            const auto& skin = rack.skin();
            const auto& p = skin.colours;
            const auto x = area.getX(), y = area.getY();
            if (view.empty)
            {
                dashedBox(g, skin, area, 6.0f);
                if (tile)
                {
                    // .tile: the tag and "+" in a column, centred, 6 apart
                    const float tw = emptyTagWidth(view.code), top = y + (area.getHeight() - 33.5f) * 0.5f;
                    emptyTag(g, skin, { area.getCentreX() - tw * 0.5f, top, tw, 18.0f }, view.code);
                    letter(g, type::silk(), p.dim, "+", area.getX(), top + 24.0f + 4.75f, area.getWidth(), juce::Justification::centred);
                }
                else
                {
                    const float tw = emptyTagWidth(view.code), ty = y + (area.getHeight() - 18.0f) * 0.5f;
                    emptyTag(g, skin, { x + 11.0f, ty, tw, 18.0f }, view.code);
                    letter(g, type::silk(), p.dim, ("+ " + addWords()).toUpperCase(), x + 11.0f + tw + 8.0f, ty + 9.0f);
                }
                return;
            }
            const auto tag = rack.tagColour(view.code);
            const auto ink = view.code == "AMP" || view.code == "NOTES" ? std::optional<juce::Colour>(p.panel) : std::nullopt;
            if (shownCompact)
            {
                kit::drawPlate(g, skin, area, false);
                triangle(g, p.dim, { x + arrowX + arrowWidth * 0.5f, y + 18.5f }, 10.0f, false);
                kit::drawTag(g, skin, { x + 22.36f, y + 10.5f, tagWidth(view.code), 16.0f }, view.code, tag, ink);
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(whole({ x + 9.0f, y + 28.0f, 84.0f, 20.0f }));
                letter(g, typeFont(), p.ink, view.typeName.toUpperCase(), x + 9.0f, y + 37.5f);
                return;
            }
            juce::Graphics::ScopedSaveState s(g);
            kit::drawPlate(g, skin, area, true);
            g.reduceClipRegion(whole(area.withHeight(area.getHeight() + 6.0f)));
            paintHeader(g, rack, view, area, view.settings.rest.empty() ? juce::String() : moreWords(), false);
            if (area.getWidth() >= cardWidth - 0.5f) // a narrowed card has no screen (see layOut)
                kit::drawScreen(g, skin, screenArea + area.getPosition());
            const auto o = getPosition().toFloat();
            for (std::size_t k = 0; k < 4; ++k)
                if (knobs[k]->isVisible())
                    paintKnobStill(g, rack, *knobs[k], o);
                else if (choosers[k]->isVisible())
                    paintKnobName(g, rack, *knobs[k], o); // a file's list in the knob's place: only its name is still
        }

        /** A knob's name alone, where the knob is (a setting chosen from a list). */
        static void paintKnobName(juce::Graphics& g, Rack& rack, const Knob& k, juce::Point<float> o)
        {
            const auto at = k.getBounds().toFloat() + o;
            g.setColour(rack.skin().colours.ink);
            g.setFont(Knob::nameFont());
            kit::shapedText(g, letteredOf(k), (k.nameArea() + at.getPosition()).expanded(20.0f, 0.0f), juce::Justification::centred, false);
        }

        /** The name a card letters under a knob: its short name where it has one (D383), in capitals. */
        static juce::String letteredOf(const Knob& k) { return (k.lettered.isNotEmpty() ? k.lettered : k.name).toUpperCase(); }

        /** A card's header (.ch): the compact arrow, the tag, the type's name, the lamp, "N more" or "Less". */
        static void paintHeader(juce::Graphics& g, Rack& rack, const CardView& view, juce::Rectangle<float> area, const juce::String& moreText, bool less)
        {
            const auto& skin = rack.skin();
            const auto& p = skin.colours;
            const float x = area.getX(), y = area.getY();
            triangle(g, p.dim, { x + arrowX + arrowWidth * 0.5f, y + headerMiddle }, 10.0f, true);
            const auto ink = view.code == "AMP" || view.code == "NOTES" ? std::optional<juce::Colour>(p.panel) : std::nullopt;
            const float tw = tagWidth(view.code);
            kit::drawTag(g, skin, { x + tagX, y + tagY, tw, 16.0f }, view.code, rack.tagColour(view.code), ink);
            const auto name = view.typeName.toUpperCase();
            const float nameX = x + tagX + tw + 7.0f;
            const auto words = (less ? juce::String("Less") : moreText).toUpperCase();
            float moreX = less || moreText.isNotEmpty() ? area.getRight() - 9.0f - widthOf(moreFont(), words) : area.getRight() - 9.0f;
            const float wordsX = moreX;
            if (view.ownArp >= 0 && ! less) // the Notes card's Own arp switch (D380), before "N more"
            {
                moreX = ownArpX(view, area, moreText);
                letter(g, moreFont(), p.dim, ownArpWords(view).toUpperCase(), moreX, y + headerMiddle);
            }
            {
                // the name, cut off before "N more" on a narrowed card
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(whole({ nameX, y, juce::jmax(0.0f, moreX - 6.0f - nameX), 26.0f }));
                letter(g, typeFont(), p.ink, name, nameX, y + headerMiddle);
            }
            // GAP (WP06 question): what the lamp shows; the drawing lights every card's, and so does this
            const float lampX = nameX + widthOf(typeFont(), name) + 7.0f;
            if (lampX + 7.0f <= moreX - 6.0f)
                kit::drawLamp(g, skin, { lampX + 3.5f, y + headerMiddle }, true);
            if (less || moreText.isNotEmpty())
                letter(g, moreFont(), p.dim, words, wordsX, y + headerMiddle);
        }

        /** A knob's body, ticks and name, where the knob component is (`o`: its parent's place in the image). */
        static void paintKnobStill(juce::Graphics& g, Rack& rack, const Knob& k, juce::Point<float> o)
        {
            const auto at = k.getBounds().toFloat() + o;
            kit::drawKnobStill(g, rack.skin(), at.getPosition() + k.centre(), k.look());
            g.setColour(rack.skin().colours.ink);
            g.setFont(Knob::nameFont());
            kit::shapedText(g, letteredOf(k), (k.nameArea() + at.getPosition()).expanded(20.0f, 0.0f), juce::Justification::centred, false);
        }

        void readValues()
        {
            if (rack.unfolded().source() == this)
                return; // the unfolded card over it shows the same settings
            for (std::size_t k = 0; k < 4; ++k)
            {
                if (knobs[k]->isVisible())
                {
                    const bool moved = knobs[k]->refresh();
                    if (rack.ringKnob(*knobs[k]) && ! moved)
                        rack.repaints().ask(*knobs[k]);
                    knobNames[k]->setHelpText(knobs[k]->hint());
                }
                if (choosers[k]->isVisible())
                    (void) choosers[k]->refresh();
                if (bars[k]->isVisible())
                    (void) bars[k]->refresh();
            }
            if (screen->isVisible())
                (void) screen->refresh();
        }

        /** A click on the card, as the mouse's: the model on its slot; an empty slot opens the list of types. */
        void click() override
        {
            if (view.empty)
                rack.showTypeList(view, *this);
            else
                rack.selectSlot(view);
        }

        [[nodiscard]] juce::StringArray choices() const override { return rack.typeChoices(view); }
        bool choose(const juce::String& choice, juce::String& said) override { return rack.chooseType(view, choice, said); }

        void mouseDown(const juce::MouseEvent&) override { pressed(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (view.empty && ! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                rack.showTypeList(view, *this);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
        }

        /** The card in words, for its name's value and read_screen. */
        [[nodiscard]] juce::String says() const
        {
            if (view.empty)
                return view.code + " empty";
            juce::StringArray values;
            for (std::size_t k = 0; k < 4; ++k)
                if (view.settings.main[k].id.isNotEmpty())
                    values.add(view.settings.main[k].name + " "
                               + (shownCompact ? bars[k]->valueText() : view.settings.main[k].chooser ? choosers[k]->valueText() : knobs[k]->valueText()));
            const bool unfolded = rack.unfolded().source() == this;
            return view.code + " " + view.typeName + " (" + (unfolded ? "unfolded" : shownCompact ? "compact" : "open")
                   + (view.settings.rest.empty() ? juce::String() : ", " + moreWords())
                   + (view.ownArp < 0 ? juce::String() : ", " + ownArpWords(view)) + "): " + values.joinIntoString(", ");
        }

        /** Its names in the map, in the pattern card.<layer>.<slot>[.part]. */
        void registerNames()
        {
            forget();
            named = true;
            auto& map = rack.map();
            const auto base = view.nameBase();
            map.add(base, *this, [this] { return (view.empty ? juce::String("empty slot, ") : juce::String("card, ")) + says(); });
            if (view.empty)
            {
                map.add(base + ".type", *this, [this] { return "empty slot " + view.code + " (a click or a choice by name: " + rack.typeChoices(view).joinIntoString(", ") + ")"; });
                return;
            }
            map.add(base + ".compact", *arrow, [this] { return juce::String("button, ") + (shownCompact ? "compact (a click opens it)" : "open (a click makes it compact)"); });
            if (view.typeId.isNotEmpty())
                map.add(base + ".type", *type, [this] { return "button, the type " + view.typeName + " (a click opens the list; or a choice by name)"; });
            if (! view.settings.rest.empty())
                map.add(base + ".more", *more, [this] { return "button, " + moreWords() + " (a click unfolds the card)"; });
            if (view.ownArp >= 0)
                map.add(base + ".ownArp", *own, [this]
                {
                    return juce::String("switch, Own arp ") + (view.ownArp == 1 ? "on: the layer plays its own arp and chord (a click turns it off)"
                                                                                 : "off: the layer plays the sound's arp and chord (a click turns it on)");
                });
            registerKnobNames();
        }

        /** Its knobs' and bars' names (again after the card folds: the unfolded card had them). */
        void registerKnobNames()
        {
            auto& map = rack.map();
            const auto base = view.nameBase();
            for (std::size_t k = 0; k < 4; ++k)
            {
                if (view.settings.main[k].id.isEmpty())
                    continue;
                const auto n = base + ".knob." + juce::String(static_cast<int>(k) + 1);
                auto& kn = *knobs[k];
                if (view.settings.main[k].chooser)
                {
                    auto& ch = *choosers[k];
                    map.add(n, ch, [&ch] { return "a file's list, " + ch.place.setting.name + " = " + ch.valueText() + " (a choice by name)"; });
                }
                else
                    map.add(n, kn, [&kn] { return "knob, " + kn.name + " = " + kn.valueText(); });
                map.add(n + ".name", *knobNames[k], [&kn] { return "the name of " + kn.name + " (a click opens its box)"; });
                const auto b = base + ".bar." + juce::String(static_cast<int>(k) + 1);
                auto& br = *bars[k];
                map.add(b, br, [&br]
                {
                    const auto shown = br.lettered();
                    return "bar, " + br.place.setting.name + " = " + br.valueText()
                           + (shown == br.place.setting.name.toUpperCase() ? juce::String() : " (lettered \"" + shown + "\")");
                });
                map.add(b + ".name", *barNames[k], [&br] { return "the name of " + br.place.setting.name + " (a click opens its box)"; });
            }
        }

        void forget()
        {
            auto& map = rack.map();
            map.remove(*this);
            for (std::size_t k = 0; k < 4; ++k)
                for (auto* c : std::initializer_list<juce::Component*> { knobs[k].get(), bars[k].get(), knobNames[k].get(), barNames[k].get(), choosers[k].get() })
                    map.remove(*c);
            for (auto* s : { arrow.get(), type.get(), more.get(), own.get() })
                map.remove(*s);
        }

        [[nodiscard]] RackSpot& typeSpot() { return *type; }

        [[nodiscard]] screens::Picture screenNow()
        {
            (void) screen->refresh();
            return screen->shown();
        }

    private:
        void pressed()
        {
            if (! view.empty)
                rack.selectSlot(view);
        }

        RackRow& row;
        Rack& rack;
        const int place;
        RackPressWatch watch;
        std::array<std::unique_ptr<Knob>, 4> knobs;
        std::array<std::unique_ptr<RackBar>, 4> bars;
        std::array<std::unique_ptr<RackSpot>, 4> knobNames, barNames;
        std::array<std::unique_ptr<RackChooser>, 4> choosers;
        std::unique_ptr<RackScreen> screen;
        std::unique_ptr<RackSpot> arrow, type, more, own;
        bool named = false;
    };

    /** A row's label (.rowlab), or the effects row folded to its line (.fold): a click compacts the row's cards or
        opens them, or folds the effects row or opens it (the two-faces mock-up). */
    class RackRow::Label final : public juce::Component, public Clickable
    {
    public:
        explicit Label(RackRow& r) : row(r)
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        void click() override
        {
            if (row.which == 2)
                row.rack.toggleEffects();
            else
                row.rack.toggleRowCompact(row.which);
        }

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
        RackRow& row;
    };

    // ---- A row -----------------------------------------------------------------------------------------------------

    RackRow::RackRow(Context c, Rack& r, int row) : Section(std::move(c)), rack(r), which(row)
    {
        const int count = row == 2 ? 12 : 4;
        for (int i = 0; i < count; ++i)
        {
            cards.push_back(std::make_unique<Card>(*this, i));
            addChildComponent(*cards.back());
        }
        label = std::make_unique<Label>(*this);
        addAndMakeVisible(*label);
    }

    RackRow::~RackRow()
    {
        rack.map().remove(*label);
        cards.clear();
    }

    void RackRow::place(float top, float height, bool compact, bool folded)
    {
        rowTop = top;
        rowHeight = height;
        bool changed = compact != shownCompact || folded != shownFolded;
        shownCompact = compact;
        shownFolded = folded;
        auto& view = rack.view();
        const int layer = rack.layer();
        const juce::String l = layer == 1 ? "B" : "A";
        // GAP (WP06 question): the hint line's words for the rows' labels
        if (which == 2)
        {
            label->setBounds(folded ? whole({ rowLeft, top, rowRight - rowLeft, 24.0f }) : whole({ rowLeft, top, labelWidth, height }));
            label->setHelpText((folded ? juce::String("Show the effects") : juce::String("Fold the effects to one line")) + dot + "click");
        }
        else
        {
            label->setBounds(whole({ rowLeft, top, labelWidth, height }));
            label->setHelpText((compact ? juce::String("Open the row's cards") : juce::String("Make the row's cards compact")) + dot + "click");
        }
        const auto names = juce::StringArray { "sources", "filters", "effects" };
        rack.map().remove(*label); // the other layer's name goes
        rack.map().add("rack." + l + "." + names[which], *label, [this]
        {
            if (which == 2)
                return juce::String("fold, the effects ") + (shownFolded ? "folded to a line: " + shownFold + " (a click shows them)" : "shown (a click folds them)");
            return juce::String("row label, ") + (shownCompact ? "compact (a click opens the cards)" : "open (a click makes the cards compact)");
        });

        if (which == 2 && folded)
        {
            for (auto& card : cards)
                card->setVisible(false);
            juce::StringArray effects;
            for (auto& card : cards)
                if (! card->view.empty)
                    effects.add(card->view.typeName);
            auto words = "Effects: " + (effects.isEmpty() ? juce::String("none") : effects.joinIntoString(", "));
            changed = changed || words != shownFold;
            shownFold = words;
            if (changed)
                remake();
            return;
        }

        float x = firstX;
        if (which < 2)
        {
            int filled = 0;
            for (auto& card : cards)
                filled += card->view.empty ? 0 : 1;
            const int empties = static_cast<int>(cards.size()) - filled;
            const float room = rowRight - firstX - gap * static_cast<float>(cards.size() - 1);
            const float share = empties > 0 ? (room - cardWidth * static_cast<float>(filled)) / static_cast<float>(empties) : 0.0f;
            for (auto& card : cards)
            {
                const bool isCompact = ! card->view.empty && view.compactCards.count(card->view.owner + "." + card->view.code) > 0;
                const float w = card->view.empty ? share : cardWidth;
                const float h = card->view.empty ? (compact ? compactHeight : slotHeight) : (isCompact ? compactHeight : cardHeight);
                changed = card->layOut({ x, top, w, h }, isCompact, compact, false) || changed;
                card->setVisible(true);
                x += w + gap;
            }
        }
        else
        {
            // GAP (WP06 question): more filled effects than fit at the drawing's card width (two fit beside the ten
            // tiles); here the filled cards share the room, each at most 292, and a knob that no longer fits is left out
            int filled = 0;
            for (auto& card : cards)
                filled += card->view.empty ? 0 : 1;
            const float room = rowRight - firstX - 2.0f * gap - labelWidth - gap * static_cast<float>(cards.size() - 1)
                               - tileWidth * static_cast<float>(static_cast<int>(cards.size()) - filled);
            const float w = filled > 0 ? juce::jmin(cardWidth, std::floor(room / static_cast<float>(filled))) : cardWidth;
            for (std::size_t i = 0; i < cards.size(); ++i)
            {
                if (i == 6)
                    x += labelWidth + gap; // "Master effects"
                auto& card = *cards[i];
                const bool isCompact = ! card.view.empty && view.compactCards.count(card.view.owner + "." + card.view.code) > 0;
                // GAP (WP06 question): no drawing has a compact effects row; its tiles lower with the cards, as a row's
                // empty slots do
                const float cw = card.view.empty ? tileWidth : w;
                const float h = card.view.empty ? (compact ? compactHeight : slotHeight) : (isCompact ? compactHeight : cardHeight);
                changed = card.layOut({ x, top, cw, h }, isCompact, compact, card.view.empty) || changed;
                card.setVisible(true);
                x += cw + gap;
            }
        }
        const auto words = which == 2 ? "Layer " + l + " effects" : juce::String(which == 0 ? "Sources" : "Filters");
        changed = changed || words != shownLabel;
        shownLabel = words;
        if (changed)
            remake();
    }

    void RackRow::lookAgain()
    {
        bool changed = false;
        for (int i = 0; i < cardCount(); ++i)
            changed = cards[static_cast<std::size_t>(i)]->show(rack.viewOf(which, i)) || changed;
        const auto m = rack.measures();
        const auto& view = rack.view();
        const int layer = rack.layer();
        if (which == 2)
            place(0.0f, m.effectsHeight, view.rowCompact(layer, 2), view.effectsFolded);
        else
            place(0.0f, which == 0 ? m.sourcesHeight : m.filtersHeight, view.rowCompact(layer, which), false);
        if (changed)
            remake();
        readValues();
    }

    void RackRow::readValues()
    {
        for (auto& card : cards)
            if (card->isVisible())
                card->readValues();
    }

    void RackRow::paintStill(juce::Graphics& g)
    {
        const auto& skin = this->skin();
        paintPanel(g);
        if (which == 2 && shownFolded)
        {
            // .fold: 24 high, a dashed edge, 4 round; its words 11 in
            dashedBox(g, skin, { rowLeft, rowTop, rowRight - rowLeft, 24.0f }, 4.0f);
            const auto text = " " + shownFold.toUpperCase();
            triangle(g, skin.colours.dim, { 28.0f + arrowAdvance(9.5f) * 0.5f, rowTop + 12.0f }, 9.5f, false);
            letter(g, type::silk(), skin.colours.dim, text, 28.0f + arrowAdvance(9.5f), rowTop + 12.0f);
            return;
        }
        // GAP (WP06 question): a compact effects row (54 high) is shorter than its label, which is cut off at its ends
        verticalLabel(g, skin, shownLabel, ! (shownCompact && which < 2), { rowLeft, rowTop, labelWidth, rowHeight });
        if (which == 2 && cards.size() > 6)
        {
            const float x = cards[5]->area.getRight() + gap;
            verticalLabel(g, skin, "Master effects", true, { x, rowTop, labelWidth, rowHeight });
        }
        for (auto& card : cards)
            if (card->isVisible())
                card->paintStill(g);
    }

    juce::String RackRow::says() const
    {
        static const char* const rowNames[] { "Sources", "Filters", "Effects" };
        if (which == 2 && shownFolded)
            return juce::String(rowNames[which]) + ", folded to a line: " + shownFold;
        juce::StringArray parts;
        for (const auto& card : cards)
            parts.add(card->says());
        return juce::String(rowNames[which]) + (shownCompact ? " (compact)" : "") + ": " + parts.joinIntoString("; ");
    }

    // ---- The unfolded card ---------------------------------------------------------------------------------------------

    Unfolded::Unfolded(Context c, Rack& r) : Section(std::move(c)), rack(r)
    {
        makeSeeThrough();
        screen = std::make_unique<RackScreen>(rack);
        addAndMakeVisible(*screen);
        for (auto& h : header)
        {
            auto spot = std::make_unique<RackSpot>();
            addAndMakeVisible(*spot);
            h = std::move(spot);
        }
        auto& arrowSpot = static_cast<RackSpot&>(*header[0]);
        auto& typeSpot = static_cast<RackSpot&>(*header[1]);
        auto& lessSpot = static_cast<RackSpot&>(*header[2]);
        arrowSpot.onClick = [this] { if (from != nullptr) rack.toggleCompact(shown); };
        typeSpot.onClick = [this, &typeSpot] { if (from != nullptr) rack.showTypeList(shown, typeSpot); };
        typeSpot.listChoices = [this] { return rack.typeChoices(shown); };
        typeSpot.pick = [this](const juce::String& c, juce::String& said) { return rack.chooseType(shown, c, said); };
        lessSpot.onClick = [this] { rack.fold(); };
        // GAP (WP06 question): the hint line's words for these
        arrowSpot.setHelpText("Make the card compact" + dot + "click");
        lessSpot.setHelpText("Fold the card again" + dot + "click");
    }

    Unfolded::~Unfolded()
    {
        for (auto& k : pool)
            rack.map().remove(*k);
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& c : pickers)
            rack.map().remove(*c);
        for (auto& h : header)
            rack.map().remove(*h);
    }

    std::vector<Knob*> Unfolded::knobs() const
    {
        std::vector<Knob*> out;
        for (int i = 0; i < used; ++i)
            out.push_back(pool[static_cast<std::size_t>(i)].get());
        return out;
    }

    bool Unfolded::hitTest(int, int y) { return static_cast<float>(y) < height; }

    void Unfolded::show(RackRow::Card* card)
    {
        // the names the unfolded card took go back to its card
        for (auto& k : pool)
            rack.map().remove(*k);
        for (auto& n : names)
            rack.map().remove(*n);
        for (auto& c : pickers)
            rack.map().remove(*c);
        for (auto& h : header)
            rack.map().remove(*h);
        if (from != nullptr && from != card)
        {
            auto* was = from;
            from = nullptr;
            was->registerNames();
            was->readValues();
        }
        from = card;
        if (card == nullptr)
        {
            setVisible(false);
            return;
        }
        setUp();
        setVisible(true);
    }

    void Unfolded::setUp()
    {
        shown = from->view;
        const auto& settings = shown.settings;
        std::vector<Place> places;
        for (const auto& s : settings.main)
            places.push_back({ s, shown.where() });
        for (const auto& s : settings.rest)
            places.push_back({ s, shown.where() });
        const int moreRows = (static_cast<int>(settings.rest.size()) + 3) / 4;
        height = moreTop + moreRowStep * static_cast<float>(moreRows) + 1.0f;
        // over its card, in the board; kept inside the rows' right edge
        auto* row = from->getParentComponent();
        const auto at = from->area.getPosition() + row->getPosition().toFloat();
        const float x = juce::jmin(at.x, rowRight - cardWidth);
        setBounds(whole({ x, at.y, cardWidth, height + 12.0f }));
        const auto base = shown.nameBase();
        used = 0;
        while (pool.size() < places.size())
        {
            pool.push_back(std::make_unique<Knob>(rack.skin(), rack.model(), rack.repaints(), knobSize, false));
            addChildComponent(*pool.back());
            auto spot = std::make_unique<RackSpot>();
            addChildComponent(*spot);
            names.push_back(std::move(spot));
            auto picker = std::make_unique<RackChooser>(rack);
            addChildComponent(*picker);
            pickers.push_back(std::move(picker));
        }
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            auto& k = *pool[i];
            auto& spot = static_cast<RackSpot&>(*names[i]);
            auto& picker = static_cast<RackChooser&>(*pickers[i]);
            const bool on = i < places.size() && places[i].setting.id.isNotEmpty();
            const bool picked = on && places[i].setting.chooser;
            k.setVisible(on && ! picked);
            picker.setVisible(picked);
            spot.setVisible(on);
            if (! on)
                continue;
            const auto topLeft = i < 4 ? juce::Point<float>(knobX + knobStep * static_cast<float>(i), knobY)
                                       : juce::Point<float>(moreX + moreStep * static_cast<float>((i - 4) % 4), moreTop + moreRowStep * static_cast<float>((i - 4) / 4));
            k.setBounds(whole(cardKnobBox(topLeft)));
            picker.setBounds(k.getBounds().withHeight(juce::roundToInt(knobSize)));
            spot.setBounds(whole(k.nameArea() + k.getPosition().toFloat()));
            rack.bindKnob(k, places[i]);
            picker.bind(places[i]);
            const auto place = places[i];
            spot.onClick = [this, &k, place] { rack.openBox(place, k); };
            spot.setHelpText(place.setting.name + dot + "click: what moves it");
            const auto n = base + ".knob." + juce::String(static_cast<int>(i) + 1);
            if (picked)
                rack.map().add(n, picker, [&picker] { return "a file's list, " + picker.place.setting.name + " = " + picker.valueText() + " (a choice by name)"; });
            else
                rack.map().add(n, k, [&k] { return "knob, " + k.name + " = " + k.valueText(); });
            rack.map().add(n + ".name", spot, [&k] { return "the name of " + k.name + " (a click opens its box)"; });
            used = static_cast<int>(i) + 1;
        }
        screen->setBounds(whole(screenArea));
        static_cast<RackScreen&>(*screen).setUp(shown);
        const float nameX = tagX + tagWidth(shown.code) + 7.0f;
        header[0]->setBounds(whole({ arrowX - 3.0f, 4.0f, arrowWidth + 6.0f, 19.0f }));
        header[1]->setBounds(whole({ nameX - 2.0f, 4.0f, widthOf(typeFont(), shown.typeName.toUpperCase()) + 4.0f, 19.0f }));
        const float lw = widthOf(moreFont(), "LESS");
        header[2]->setBounds(whole({ cardWidth - 9.0f - lw - 3.0f, 4.0f, lw + 6.0f, 19.0f }));
        header[1]->setVisible(shown.typeId.isNotEmpty());
        header[1]->setHelpText(shown.typeName + ": the list of types" + dot + "click");
        rack.map().add(base + ".compact", *header[0], [] { return juce::String("button, open (a click makes it compact)"); });
        if (shown.typeId.isNotEmpty())
            rack.map().add(base + ".type", *header[1], [this] { return "button, the type " + shown.typeName + " (a click opens the list; or a choice by name)"; });
        rack.map().add(base + ".more", *header[2], [] { return juce::String("button, Less (a click folds the card again)"); });
        remake();
        readValues();
    }

    void Unfolded::lookAgain()
    {
        if (from == nullptr)
            return;
        if (from->view.empty || from->view.nameBase() != shown.nameBase())
        {
            rack.fold();
            return;
        }
        if (! (from->view == shown))
            setUp();
    }

    void Unfolded::readValues()
    {
        for (int i = 0; i < used; ++i)
        {
            auto& k = *pool[static_cast<std::size_t>(i)];
            if (pickers[static_cast<std::size_t>(i)]->isVisible())
                (void) static_cast<RackChooser&>(*pickers[static_cast<std::size_t>(i)]).refresh();
            if (! k.isVisible())
                continue;
            const bool moved = k.refresh();
            if (rack.ringKnob(k) && ! moved)
                rack.repaints().ask(k);
            names[static_cast<std::size_t>(i)]->setHelpText(k.hint());
        }
        (void) static_cast<RackScreen&>(*screen).refresh();
    }

    void Unfolded::paintStill(juce::Graphics& g)
    {
        if (from == nullptr)
            return;
        const auto& skin = this->skin();
        const auto& p = skin.colours;
        const juce::Rectangle<float> plate { 0.0f, 0.0f, cardWidth, height };
        // .cardwrap > .card: the card's plate with the floating shadow in place of a plate's
        kit::drawFloatShadow(g, skin, plate, 6.0f);
        g.setColour(p.plate);
        g.fillRoundedRectangle(plate, 6.0f);
        g.setColour(p.plateEdge);
        g.drawRoundedRectangle(plate.reduced(0.5f), 5.5f, 1.0f);
        g.setColour(p.line);
        g.fillRect(1.0f, 26.0f, cardWidth - 2.0f, 1.0f);
        RackRow::Card::paintHeader(g, rack, shown, plate, {}, true);
        kit::drawScreen(g, skin, screenArea);
        g.setColour(p.line);
        g.fillRect(81.0f, sepY, 202.0f, 1.0f); // .sepline: 80 in from the card's inside, 8 from its right
        for (int i = 0; i < used; ++i)
            if (pool[static_cast<std::size_t>(i)]->isVisible())
                RackRow::Card::paintKnobStill(g, rack, *pool[static_cast<std::size_t>(i)], {});
            else if (pickers[static_cast<std::size_t>(i)]->isVisible())
                RackRow::Card::paintKnobName(g, rack, *pool[static_cast<std::size_t>(i)], {});
    }

    // ---- The knob's box ----------------------------------------------------------------------------------------------

    namespace
    {
        // .box at the drawing's (393, 439): 320 wide, 1 px edge, padding 10 by 12. Its parts in its own coordinates.
        constexpr float boxPad = 13.0f, boxHeaderMiddle = 15.75f, boxValueY = 26.5f, boxRowsTop = 46.0f, boxRowHeight = 26.0f;
        // The drawing's box beside the knob of its setting (P2's Cutoff, whose .kb is at 454, 528.42). GAP (WP06 question):
        // where the box goes for another knob; here the same offset from it, kept inside the editor (the two-faces
        // mock-up puts it under the knob)
        constexpr float boxFromKnobX = -85.0f, boxFromKnobY = -89.42f; // from the knob's middle (the .kb is 48 wide) and its top
        // A row (.brow): a dot of 9, the source in 84, the amount's bar 150 wide, remove in 26; 8 apart
        constexpr float rowNameX = 18.0f, rowBarX = 110.0f, rowBarWidth = 150.0f, rowRemoveX = 268.0f;
    }

    /** A routing's amount in the box (.bar with its fill from the middle in --barfill2, as the drawing has it), dragged
        as the Matrix's amount is: left or right, the bar's width for the whole travel, Shift a quarter as fast, one undo
        step a drag; a double-click sets none; the wheel nudges. Its number is the amount's setting's own text (D378). */
    class BoxAmount final : public juce::Component, public Settable
    {
    public:
        explicit BoxAmount(Rack& r) : rack(r) { setMouseCursor(juce::MouseCursor::LeftRightResizeCursor); }

        RoutingRow row {};

        [[nodiscard]] juce::RangedAudioParameter* parameter() const
        {
            const auto part = row.layer == 1 ? pv::Part::b : pv::Part::a;
            if (row.kind == RoutingRow::Kind::matrix)
                return rack.parameter(pv::matrixParameterId(part, row.index + 1, "amount"));
            if (row.kind == RoutingRow::Kind::effectRoute)
                return rack.parameter(pv::effectRouteParameterId(part, row.index + 1, "amount"));
            return nullptr;
        }

        void show(const RoutingRow& r)
        {
            row = r;
            const auto text = parameter() != nullptr ? parameter()->getCurrentValueAsText() : juce::String();
            if (r.amount == shownAmount && text == shownText)
                return;
            shownAmount = r.amount;
            shownText = text;
            if (inView(*this))
                rack.repaints().ask(*this);
        }

        [[nodiscard]] const juce::String& text() const noexcept { return shownText; }

        bool setFromOutside(float travel, juce::String& said) override
        {
            auto* p = parameter();
            if (p == nullptr)
            {
                said = "it has no amount to set (a connection the engine always makes)";
                return false;
            }
            rack.model().beginDrag(*p);
            rack.routings().setAmount(row, juce::jlimit(-1.0f, 1.0f, juce::jlimit(0.0f, 1.0f, travel) * 2.0f - 1.0f));
            rack.model().endDrag(*p);
            show(row.kind == RoutingRow::Kind::matrix || row.kind == RoutingRow::Kind::effectRoute ? withAmount(p) : row);
            said = shownText;
            return true;
        }

        void paint(juce::Graphics& g) override
        {
            const auto& p = rack.skin().colours;
            const auto area = getLocalBounds().toFloat();
            kit::drawBar(g, rack.skin(), area, 0.0f, std::nullopt);
            const auto inside = area.reduced(1.0f);
            const float half = inside.getWidth() * 0.5f, middle = inside.getX() + half, a = juce::jlimit(-1.0f, 1.0f, shownAmount);
            if (std::abs(a) > 0.0f)
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(whole(inside));
                g.setColour(p.barFill2);
                g.fillRect(juce::Rectangle<float>(std::min(middle, middle + a * half), inside.getY(), std::abs(a) * half, inside.getHeight()));
            }
            g.setColour(p.number);
            g.setFont(Knob::numberFont());
            kit::shapedText(g, shownText, juce::Rectangle<float>(0.0f, 0.0f, area.getWidth() - 6.0f, area.getHeight()), juce::Justification::centredRight, false);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging = false;
            downX = e.position.x;
            auto* p = parameter();
            start = p != nullptr ? p->convertFrom0to1(p->getValue()) : row.amount;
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
                rack.model().beginDrag(*p);
                dragging = true;
            }
            start = juce::jlimit(-1.0f, 1.0f, start + dx * 2.0f / juce::jmax(1.0f, static_cast<float>(getWidth()) - 2.0f) / (e.mods.isShiftDown() ? 4.0f : 1.0f));
            rack.routings().setAmount(row, start);
            show(withAmount(p));
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (dragging)
                if (auto* p = parameter())
                    rack.model().endDrag(*p);
            dragging = false;
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            auto* p = parameter();
            if (p == nullptr || e.mods.isPopupMenu())
                return;
            rack.routings().setAmount(row, 0.0f); // one undo step
            show(withAmount(p));
        }

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
        {
            auto* p = parameter();
            if (p == nullptr || wheel.deltaY == 0.0f)
                return;
            rack.model().nudge(*p, wheel.deltaY > 0.0f ? Knob::wheelStep : -Knob::wheelStep);
            show(withAmount(p));
        }

    private:
        RoutingRow withAmount(const juce::RangedAudioParameter* p) const
        {
            auto r = row;
            r.amount = p->convertFrom0to1(p->getValue());
            return r;
        }

        Rack& rack;
        float shownAmount = -9.0f, downX = 0.0f, start = 0.0f;
        juce::String shownText;
        bool dragging = false;
    };

    /** A row of the box: its dot, its source and "built in" are in the box's kept image; its amount and remove are
        components. Kept in a pool: a removed routing's row is hidden, never deleted inside its own click. */
    class KnobBox::Row final : public juce::Component
    {
    public:
        explicit Row(Rack& r) : amount(r)
        {
            addChildComponent(amount);
            addChildComponent(remove);
            amount.setBounds(whole({ rowBarX, 3.5f, rowBarWidth, 19.0f }));
            remove.setBounds(whole({ rowRemoveX - 4.0f, 3.0f, 26.0f, 20.0f }));
            setInterceptsMouseClicks(false, true);
        }

        BoxAmount amount;
        RackSpot remove;
    };

    /** "×", "Show in the matrix ›" and "Reset": lettering in the box's image, a click area over it. */
    class KnobBox::Link final : public juce::Component, public Clickable
    {
    public:
        Link()
        {
            setMouseClickGrabsKeyboardFocus(false);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
        std::function<void()> onClick;
        void click() override
        {
            if (onClick)
                onClick();
        }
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

    KnobBox::KnobBox(Context c, Rack& r) : Section(std::move(c)), rack(r)
    {
        makeSeeThrough();
        closeLink = std::make_unique<Link>();
        matrixLink = std::make_unique<Link>();
        resetLink = std::make_unique<Link>();
        closeLink->onClick = [this] { close(); };
        matrixLink->onClick = [this] { showInMatrix(); };
        resetLink->onClick = [this]
        {
            if (auto* p = rack.parameter(shown.setting.id))
                rack.model().resetToDefault(*p); // one undo step
            refresh(false);
        };
        // GAP (WP06 question): the hint line's words for these
        closeLink->setHelpText("Close the box" + dot + "click");
        matrixLink->setHelpText("The Matrix, on this routing" + dot + "click");
        resetLink->setHelpText("Back to its start" + dot + "click");
        for (auto* l : { closeLink.get(), matrixLink.get(), resetLink.get() })
            addAndMakeVisible(*l);
        value = std::make_unique<Readout>(repaints(), [this]
        {
            auto* p = rack.parameter(shown.setting.id);
            return p != nullptr ? p->getCurrentValueAsText() : juce::String();
        },
        [this](juce::Graphics& g, const juce::String& text)
        {
            g.setColour(skin().colours.number);
            g.setFont(Knob::numberFont());
            kit::shapedText(g, text, juce::Rectangle<float>(0.0f, 0.0f, 290.0f, 11.5f), juce::Justification::centredLeft, false);
        });
        addAndMakeVisible(*value);
        value->setBounds(whole({ boxPad, boxValueY, 294.0f, 11.5f }));
        auto& map = rack.map();
        map.add("box", *this, [this] { return isVisible() ? "the box of " + shown.where + dot + shown.setting.name : juce::String("the knob's box, closed"); });
        map.add("box.close", *closeLink, [] { return juce::String("button, closes the box"); });
        map.add("box.matrix", *matrixLink, [] { return juce::String("button, Show in the matrix"); });
        map.add("box.reset", *resetLink, [] { return juce::String("button, Reset: the setting back to its start"); });
        setVisible(false);
    }

    KnobBox::~KnobBox()
    {
        auto& map = rack.map();
        map.remove(*this);
        for (auto* l : { closeLink.get(), matrixLink.get(), resetLink.get() })
            map.remove(*l);
        for (auto& row : pool)
        {
            map.remove(row->amount);
            map.remove(row->remove);
        }
    }

    bool KnobBox::hitTest(int, int y) { return static_cast<float>(y) < height; }

    void KnobBox::open(const Place& p, juce::Rectangle<float> at)
    {
        shown = p;
        anchor = at;
        movers.clear();
        setVisible(true);
        refresh(true);
    }

    void KnobBox::close()
    {
        if (! isVisible())
            return;
        setVisible(false);
        movers.clear();
        for (auto& row : pool)
            row->setVisible(false);
    }

    void KnobBox::refresh(bool force)
    {
        if (! isVisible())
            return;
        auto now = rack.routings().movers(shown.setting.id);
        const bool movable = rack.routings().canBeMoved(shown.setting.id);
        // what is printed: the sources, which rows are built in, how many
        bool still = force || now.size() != movers.size() || movable != canBeMoved;
        for (std::size_t i = 0; ! still && i < now.size(); ++i)
            still = now[i].source != movers[i].source || now[i].kind != movers[i].kind || now[i].layer != movers[i].layer || now[i].index != movers[i].index;
        movers = std::move(now);
        canBeMoved = movable;
        const int lines = juce::jmax(1, static_cast<int>(movers.size()));
        const float footer = boxRowsTop + boxRowHeight * static_cast<float>(lines) + 8.0f;
        height = footer + 29.5f;
        if (still)
        {
            // beside the knob as the drawing has it, kept inside the editor under its tabs
            const float x = juce::jlimit(rowLeft, rowRight - width, anchor.getCentreX() + boxFromKnobX);
            const float y = juce::jlimit(static_cast<float>(rack.editorTop()) + 36.0f, juce::jmax(static_cast<float>(rack.editorTop()) + 36.0f, static_cast<float>(rack.editorBottom()) - height - 12.0f),
                                         anchor.getY() + boxFromKnobY);
            setBounds(whole({ x, y, width, height + 12.0f }));
            closeLink->setBounds(whole({ width - boxPad - 10.0f, 7.0f, 14.0f, 17.0f }));
            const auto silk = type::silk();
            matrixLink->setBounds(whole({ boxPad - 2.0f, footer + 5.0f, widthOf(silk, "SHOW IN THE MATRIX \xe2\x80\xba") + 4.0f, 17.0f }));
            const float rw = widthOf(silk, "RESET");
            resetLink->setBounds(whole({ width - boxPad - rw - 2.0f, footer + 5.0f, rw + 4.0f, 17.0f }));
            while (pool.size() < movers.size())
            {
                pool.push_back(std::make_unique<Row>(rack));
                addChildComponent(*pool.back());
            }
            auto& map = rack.map();
            for (std::size_t i = 0; i < pool.size(); ++i)
            {
                auto& row = *pool[i];
                const bool on = i < movers.size();
                row.setVisible(on);
                map.remove(row.amount);
                map.remove(row.remove);
                if (! on)
                    continue;
                row.setBounds(whole({ boxPad, boxRowsTop + boxRowHeight * static_cast<float>(i), 294.0f, boxRowHeight }));
                const bool builtIn = movers[i].kind == RoutingRow::Kind::builtIn;
                row.amount.setVisible(! builtIn);
                row.remove.setVisible(! builtIn);
                const auto n = "box.row." + juce::String(static_cast<int>(i) + 1);
                if (! builtIn)
                {
                    auto& a = row.amount;
                    map.add(n + ".amount", a, [&a] { return "amount, " + a.text(); });
                    map.add(n + ".remove", row.remove, [] { return juce::String("button, removes the routing"); });
                    const auto r = movers[i];
                    row.remove.onClick = [this, r]
                    {
                        rack.routings().remove(r); // one undo step; its row is hidden on the refresh
                        refresh(false);
                    };
                    row.remove.setHelpText("Remove this routing" + dot + "click");
                }
            }
            remake();
        }
        for (std::size_t i = 0; i < movers.size() && i < pool.size(); ++i)
            pool[i]->amount.show(movers[i]);
        value->refresh();
    }

    void KnobBox::showInMatrix()
    {
        // The routing it shows: the first one the player made, else the first the engine always makes
        std::optional<RoutingRow> chosen;
        for (const auto& r : movers)
            if (! chosen.has_value() && r.kind != RoutingRow::Kind::builtIn)
                chosen = r;
        if (! chosen.has_value() && ! movers.empty())
            chosen = movers.front();
        close();
        rack.fold();
        rack.showRouting(chosen);
    }

    void KnobBox::lookAgain()
    {
        if (! isVisible())
            return;
        // the setting is still on a card of this layer: kept open; a type changed under it: closed
        for (int r = 0; r < 3; ++r)
            for (int i = 0; i < rack.row(r).cardCount(); ++i)
            {
                const auto v = rack.viewOf(r, i);
                if (v.where() != shown.where)
                    continue;
                for (const auto& s : v.settings.main)
                    if (s.id == shown.setting.id)
                        return refresh(false);
                for (const auto& s : v.settings.rest)
                    if (s.id == shown.setting.id)
                        return refresh(false);
            }
        close();
    }

    void KnobBox::readValues() { refresh(false); }

    void KnobBox::paintStill(juce::Graphics& g)
    {
        const auto& skin = this->skin();
        const auto& p = skin.colours;
        const juce::Rectangle<float> plate { 0.0f, 0.0f, width, height };
        kit::drawFloatShadow(g, skin, plate, 6.0f);
        g.setColour(p.plate);
        g.fillRoundedRectangle(plate, 6.0f);
        g.setColour(p.plateEdge);
        g.drawRoundedRectangle(plate.reduced(0.5f), 5.5f, 1.0f);
        const auto silk = type::silk();
        const auto name = shown.setting.name.toUpperCase();
        letter(g, silk, p.ink, name, boxPad, boxHeaderMiddle);
        letter(g, silk, p.dim, shown.where.toUpperCase(), boxPad + widthOf(silk, name) + 8.0f, boxHeaderMiddle);
        letter(g, silk, p.dim, juce::String(juce::CharPointer_UTF8("\xc3\x97")), width - boxPad - widthOf(silk, juce::String(juce::CharPointer_UTF8("\xc3\x97"))), boxHeaderMiddle);
        for (std::size_t i = 0; i < movers.size(); ++i)
        {
            const float y = boxRowsTop + boxRowHeight * static_cast<float>(i), middle = y + boxRowHeight * 0.5f;
            const auto& r = movers[i];
            g.setColour(rack.sourceColour(r.source));
            g.fillEllipse(boxPad, middle - 4.5f, 9.0f, 9.0f);
            letter(g, silk, p.ink, rack.routings().sourceName(r.layer, r.source).toUpperCase(), boxPad + rowNameX, middle, 84.0f);
            if (r.kind == RoutingRow::Kind::builtIn)
            {
                const juce::Rectangle<float> bar { boxPad + rowBarX, middle - 9.5f, rowBarWidth, 19.0f };
                kit::drawBar(g, skin, bar, 0.0f, std::nullopt);
                g.setColour(p.number);
                g.setFont(Knob::numberFont());
                kit::shapedText(g, "built in", bar.withTrimmedRight(6.0f), juce::Justification::centredRight, false);
            }
            else
                letter(g, silk, p.dim, juce::String(juce::CharPointer_UTF8("\xc3\x97")), boxPad + rowRemoveX, middle);
        }
        if (movers.empty())
        {
            // GAP (WP06 question): the etched drawing has no box without a routing; the two-faces mock-up's words.
            // Dragging a source onto a knob comes with the source strip (WP08)
            const auto words = canBeMoved ? juce::String("Nothing moves this yet. Drag an envelope, an LFO or a macro's name onto it.")
                                          : juce::String("This one is set by hand only.");
            letter(g, kit::cssFont(kit::Face::labelBold, 9.5f, 0.0f), p.dim, words, boxPad, boxRowsTop + boxRowHeight * 0.5f, 294.0f);
        }
        const float footer = boxRowsTop + boxRowHeight * static_cast<float>(juce::jmax(1, static_cast<int>(movers.size()))) + 8.0f;
        g.setColour(p.line);
        g.fillRect(boxPad, footer, 294.0f, 1.0f);
        letter(g, silk, p.ink, juce::String(juce::CharPointer_UTF8("SHOW IN THE MATRIX \xe2\x80\xba")), boxPad, footer + 13.75f);
        letter(g, silk, p.ink, "RESET", width - boxPad - widthOf(silk, "RESET"), footer + 13.75f);
    }

    juce::String KnobBox::says() const
    {
        if (! isVisible())
            return "closed";
        juce::StringArray rows;
        for (std::size_t i = 0; i < movers.size(); ++i)
        {
            const auto& r = movers[i];
            rows.add(rack.routings().sourceName(r.layer, r.source) + " "
                     + (r.kind == RoutingRow::Kind::builtIn ? juce::String("built in") : (i < pool.size() ? pool[i]->amount.text() : juce::String())));
        }
        auto* p = rack.parameter(shown.setting.id);
        return shown.where + dot + shown.setting.name + ": " + (p != nullptr ? p->getCurrentValueAsText() : juce::String()) + "; "
               + (rows.isEmpty() ? juce::String("nothing moves it") : "moved by " + rows.joinIntoString(", ")) + " (box.close, box.matrix, box.reset"
               + (rows.isEmpty() ? juce::String() : ", box.row.N.amount and .remove") + ")";
    }

    // ---- The rack ----------------------------------------------------------------------------------------------------

    Rack::Rack(Section::Context c, SynthAudioProcessor& s, UiMap& n, Actions a)
        : context(std::move(c)), synth(s), interfaceModel(s.getInterfaceModel()), viewState(s.getViewState()), modRoutings(s.getModRoutings()),
          names(n), actions(std::move(a))
    {
        for (int r = 0; r < 3; ++r)
            rows[static_cast<std::size_t>(r)] = std::make_unique<RackRow>(context, *this, r);
        floating = std::make_unique<Unfolded>(context, *this);
        floating->setVisible(false);
        knobBox = std::make_unique<KnobBox>(context, *this);
        names.add("rack", *rows[0], [this] { return "the rack of layer " + juce::String(layer() == 1 ? "B" : "A"); });
    }

    Rack::~Rack()
    {
        names.remove(*rows[0]);
        knobBox.reset();
        floating.reset();
        for (auto& r : rows)
            r.reset();
    }

    std::vector<Section*> Rack::sections() const { return { rows[0].get(), rows[1].get(), rows[2].get(), floating.get(), knobBox.get() }; }

    int Rack::layer() const { return (viewState.tab == 2 ? viewState.lastLayerTab : viewState.tab) == 1 ? 1 : 0; }

    Rack::Measures Rack::measures() const
    {
        namespace h = coolsynth::ui::designHeights;
        const int l = layer();
        Measures m {};
        m.sourcesTop = 46.0f;
        m.sourcesHeight = viewState.rowCompact(l, 0) ? cardHeight - static_cast<float>(h::compactSources) : cardHeight;
        m.filtersTop = m.sourcesTop + m.sourcesHeight + gap;
        m.filtersHeight = viewState.rowCompact(l, 1) ? cardHeight - static_cast<float>(h::compactFilters) : cardHeight;
        m.effectsTop = m.filtersTop + m.filtersHeight + gap;
        m.effectsHeight = viewState.effectsFolded ? cardHeight - static_cast<float>(h::effectsFolded)
                                                  : viewState.rowCompact(l, 2) ? cardHeight - static_cast<float>(h::compactEffects) : cardHeight;
        return m;
    }

    void Rack::layOut(int editorTopInBoard, bool shown)
    {
        top = editorTopInBoard;
        const bool was = shownNow;
        shownNow = shown;
        const auto m = measures();
        const std::array<std::pair<float, float>, 3> spans { std::pair { m.sourcesTop, m.sourcesHeight }, std::pair { m.filtersTop, m.filtersHeight },
                                                             std::pair { m.effectsTop, m.effectsHeight } };
        for (int r = 0; r < 3; ++r)
        {
            auto& row = *rows[static_cast<std::size_t>(r)];
            const int y = top + juce::roundToInt(spans[static_cast<std::size_t>(r)].first);
            row.setBounds(0, y, 1280, juce::roundToInt(spans[static_cast<std::size_t>(r)].second) + (r == 2 ? 10 : 8));
            row.setVisible(shown);
            if (shown)
                row.lookAgain(); // its layer, its cards, its places
        }
        if (! shown || ! was)
            closeAll();
        if (floating->source() != nullptr)
            floating->show(floating->source()); // over its card, which may have moved
    }

    void Rack::noteFilled()
    {
        for (int l = 0; l < 2; ++l)
        {
            std::set<juce::String> filled;
            for (const int section : { 0, 1, 3 })
                for (const auto& slot : interfaceModel.slotsOf(section, l))
                    if (! slot.empty)
                        filled.insert((slot.code.startsWith("F") ? juce::String("M") : juce::String(l == 1 ? "B" : "A")) + "." + slot.code);
            viewState.filledCards[static_cast<std::size_t>(l)] = std::move(filled);
        }
    }

    void Rack::clickedOn(const juce::Component* c)
    {
        const auto within = [c](const juce::Component& top)
        {
            for (auto* at = c; at != nullptr; at = at->getParentComponent())
                if (at == &top)
                    return true;
            return false;
        };
        if (knobBox->isOpen() && ! within(*knobBox))
            knobBox->close();
        if (floating->source() != nullptr && ! within(*floating) && ! within(*knobBox))
            fold();
    }

    void Rack::closeAll()
    {
        knobBox->close();
        fold();
    }

    screens::Picture Rack::screenOf(int row, int place)
    {
        if (row < 0 || row >= static_cast<int>(rows.size()) || place < 0 || place >= rows[static_cast<std::size_t>(row)]->cardCount())
            return {};
        return rows[static_cast<std::size_t>(row)]->card(place).screenNow();
    }

    CardView Rack::viewOf(int row, int place) const
    {
        CardView v;
        const int l = layer();
        const juce::String letterOf = l == 1 ? "B" : "A";
        v.layer = l;
        v.owner = letterOf;
        auto& state = synth.getValueTreeState();
        if (row < 2 && place == 3)
        {
            v.empty = false;
            if (row == 0)
            {
                v.code = "AMP";
                v.typeName = "Env 1"; // as drawn
                v.kind = mainKnobs::Kind::amp;
                v.settings = mainKnobs::ampSettings(l);
            }
            else
            {
                v.code = "NOTES";
                v.typeName = "Voices"; // as drawn
                v.kind = mainKnobs::Kind::notes;
                const auto* own = state.getRawParameterValue(coolsynth::parameters::ids::ownArpOf(l));
                v.ownArp = own != nullptr && own->load() >= 0.5f ? 1 : 0;
                v.settings = mainKnobs::notesSettings(l, v.ownArp == 1);
            }
            return v;
        }
        v.section = row == 0 ? 0 : row == 1 ? 1 : 3;
        v.slot = place;
        v.kind = row == 0 ? mainKnobs::Kind::source : row == 1 ? mainKnobs::Kind::filter : mainKnobs::Kind::effect;
        const auto slots = interfaceModel.slotsOf(v.section, l);
        if (place < 0 || place >= static_cast<int>(slots.size()))
            return v;
        const auto& slot = slots[static_cast<std::size_t>(place)];
        v.code = slot.code;
        v.owner = slot.code.startsWith("F") ? juce::String("M") : letterOf;
        v.typeId = slot.typeId;
        v.empty = slot.empty;
        if (! v.empty)
        {
            v.typeName = slot.typeName;
            v.settings = mainKnobs::settingsOf(state, v.kind, slot.typeId.upToLastOccurrenceOf(".", false, false), slot.typeName);
        }
        return v;
    }

    juce::String Rack::says() const
    {
        juce::StringArray out;
        out.add("the rack of layer " + juce::String(layer() == 1 ? "B" : "A") + ":");
        for (const auto& r : rows)
            out.add("  " + r->says());
        if (auto* card = floating->source())
            out.add("  unfolded: " + card->view.nameBase() + ", " + juce::String(static_cast<int>(card->view.settings.rest.size())) + " more settings (its knobs .knob.5 and on)");
        out.add("  the knob's box: " + knobBox->says());
        out.add("  the source strip and the modulator row come in a later version");
        return out.joinIntoString("\n");
    }

    juce::RangedAudioParameter* Rack::parameter(const juce::String& id) const
    {
        return id.isEmpty() ? nullptr : synth.getValueTreeState().getParameter(id);
    }

    int Rack::stopsOf(const juce::RangedAudioParameter& p) const
    {
        if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&p))
            return choice->choices.size();
        if (dynamic_cast<const juce::AudioParameterBool*>(&p) != nullptr)
            return 2;
        if (auto* integer = dynamic_cast<const juce::AudioParameterInt*>(&p))
            return integer->getRange().getLength() + 1;
        if (auto* generic = dynamic_cast<const pv::GenericSlotParameter*>(&p))
        {
            const int n = p.getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
            const auto& d = generic->currentDescriptor();
            if (n >= 1 && n <= d.usedParams)
            {
                const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                if (one.options != nullptr)
                    return juce::StringArray::fromTokens(one.options, "|", {}).size();
                if (one.unit == sv3::Unit::choice)
                    return juce::roundToInt(one.max - one.min) + 1;
            }
        }
        return 0;
    }

    void Rack::bindKnob(Knob& knob, const Place& place)
    {
        auto* p = parameter(place.setting.id);
        knob.name = place.setting.name;
        knob.lettered = place.setting.lettered;
        knob.steps = p != nullptr ? stopsOf(*p) : 0;
        // a setting with a middle starts its band there (the drawing's data-bi: a pan, a pitch, an octave, a fine tune):
        // one that runs as far below 0 as above, from its 0. A level in dB (-60 to +6) has no middle.
        knob.bandFrom = 0.0f;
        const auto even = [](float low, float high) { return low < 0.0f && high > 0.0f && std::abs(low + high) <= 1.0e-4f * (high - low); };
        if (p != nullptr)
        {
            if (auto* generic = dynamic_cast<pv::GenericSlotParameter*>(p))
            {
                const int n = p->getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                const auto& d = generic->currentDescriptor();
                if (n >= 1 && n <= d.usedParams)
                {
                    const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                    if (even(one.min, one.max))
                        knob.bandFrom = sv3::unitsToNormalised(one, 0.0f);
                }
            }
            else if (const auto range = p->getNormalisableRange(); even(range.start, range.end))
                knob.bandFrom = range.convertTo0to1(0.0f);
        }
        knob.band = skin().colours.valueBand;
        knob.describe = [this, place] { return describe(place); };
        // GAP (WP06 question): a card's knob's right click; the Play strip's learns, here nothing
        knob.onMenu = nullptr;
        knob.bind(p);
        knob.setTitle(place.setting.name);
        (void) ringKnob(knob);
    }

    bool Rack::ringKnob(Knob& knob)
    {
        std::vector<kit::Ring> rings;
        if (auto* p = knob.parameter())
        {
            const float v = knob.value();
            for (const auto& row : modRoutings.movers(p->getParameterID()))
                rings.push_back({ sourceColour(row.source), v, juce::jlimit(0.0f, 1.0f, v + row.amount) });
        }
        const bool same = rings.size() == knob.rings.size()
                          && std::equal(rings.begin(), rings.end(), knob.rings.begin(),
                                        [](const kit::Ring& a, const kit::Ring& b) { return a.colour == b.colour && a.from == b.from && a.to == b.to; });
        if (same)
            return false;
        knob.rings = std::move(rings);
        return true;
    }

    juce::String Rack::describe(const Place& place) const
    {
        // As the two-faces mock-up's hint line, and the drawing's: "A · P2 Ladder · Cutoff: 12.0 kHz · moved by Warmth -35%, Env 2"
        auto* p = parameter(place.setting.id);
        juce::String text = place.where + dot + place.setting.name + ": " + (p != nullptr ? p->getCurrentValueAsText() : juce::String());
        juce::StringArray by;
        for (const auto& row : const_cast<coolsynth::ui::ModRoutings&>(modRoutings).movers(place.setting.id))
            by.add(modRoutings.sourceName(row.layer, row.source) + (row.kind == RoutingRow::Kind::builtIn ? juce::String() : " " + percent(row.amount)));
        if (! by.isEmpty())
            text << dot << "moved by " << by.joinIntoString(", ");
        return text;
    }

    juce::Colour Rack::sourceColour(int source) const
    {
        // As the Matrix colours a source (Matrix::sourceColour, WP05): the macros their own, envelopes --env, LFOs, the
        // step sequencer and chaos --lfo, the rest --text. GAP (WP05 question) as there: the sources without a chip
        const auto& p = skin().colours;
        using S = sv3::ModSource;
        for (int k = 0; k < sv3::macroCount; ++k) // the sound's 8 macros, each its own (D380)
            if (source == static_cast<int>(sv3::macroSource(k)))
                return p.macro[static_cast<std::size_t>(k)];
        switch (static_cast<S>(source))
        {
            case S::env1: case S::env2: case S::env3: case S::genv: return p.envelope;
            case S::lfo1: case S::lfo2: case S::glfo1: case S::glfo2: case S::step: case S::chaos: return p.lfo;
            default: return p.ink;
        }
    }

    juce::Colour Rack::tagColour(const juce::String& code) const
    {
        const auto& p = skin().colours;
        if (code.startsWith("G"))
            return p.source;
        if (code.startsWith("P"))
            return p.filter;
        if (code.startsWith("F") || code.startsWith("I"))
            return p.effect;
        return p.ink; // AMP, NOTES: --text, lettered in --bg
    }

    void Rack::selectSlot(const CardView& v)
    {
        // GAP (WP06 question): the Amp and Notes cards are no slot; the plainest true place in the model for each.
        // Notes: Home's Voice page on its layer, which holds the card's four main settings.
        if (v.kind == mainKnobs::Kind::notes)
        {
            const int voice = interfaceModel.livePageNames().indexOf("Voice");
            const bool there = interfaceModel.view() == coolsynth::ui::InterfaceModel::View::home && interfaceModel.part() == v.layer
                               && interfaceModel.livePage() == voice;
            if (! there && voice >= 0)
            {
                interfaceModel.openHomeFor(v.layer);
                interfaceModel.clickPage(voice);
            }
            return;
        }
        // The Amp: Motion's E1, the envelope its screen draws (its Velocity on E1's Timing page). The layer's Level,
        // Pan and Pitch, its other three, are on no page of a controller's.
        if (v.kind == mainKnobs::Kind::amp)
        {
            if (interfaceModel.openSlotOf(v.layer, 2) != 0)
                interfaceModel.openSlot(v.layer, 2, 0);
            return;
        }
        if (v.section < 0 || v.empty)
            return;
        // a second openSlot on the slot already open would open the type list on the MiniLab's screen
        if (interfaceModel.openSlotOf(v.layer, v.section) == v.slot)
            return;
        interfaceModel.openSlot(v.layer, v.section, v.slot);
    }

    juce::StringArray Rack::typeChoices(const CardView& v) const
    {
        // the types of the slot's kind in the engine's order, Off last (the two-faces mock-up)
        juce::StringArray out;
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(v.typeId)))
        {
            for (int i = 1; i < type->choices.size(); ++i)
                out.add(type->choices[i]);
            if (! type->choices.isEmpty())
                out.add(type->choices[0]);
        }
        return out;
    }

    void Rack::showTypeList(const CardView& v, juce::Component& near)
    {
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(v.typeId));
        if (type == nullptr)
            return;
        selectSlot(v);
        // GAP (WP06 question): the type list's look; here the Matrix's menus' as they are now, JUCE's own
        juce::PopupMenu menu;
        const int current = type->getIndex();
        for (int i = 1; i < type->choices.size(); ++i)
            menu.addItem(i + 1, type->choices[i], true, i == current);
        menu.addItem(1, type->choices[0], true, current == 0);
        const auto slot = v;
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&near), [this, slot, alive = juce::Component::SafePointer<juce::Component>(rows[0].get())](int chosen)
        {
            if (alive == nullptr || chosen == 0)
                return;
            interfaceModel.setSlotType(slot.layer, slot.section, slot.slot, chosen - 1); // one undo step
            if (actions.changed)
                actions.changed();
        });
    }

    bool Rack::chooseType(const CardView& v, const juce::String& typeName, juce::String& said)
    {
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameter(v.typeId));
        if (type == nullptr || v.section < 0)
        {
            said = "it has no type to choose";
            return false;
        }
        const int index = type->choices.indexOf(typeName.trim(), true);
        if (index < 0)
        {
            said = "choose one of: " + typeChoices(v).joinIntoString(", ");
            return false;
        }
        interfaceModel.setSlotType(v.layer, v.section, v.slot, index); // one undo step
        if (actions.changed)
            actions.changed();
        said = type->choices[index];
        return true;
    }

    void Rack::toggleOwnArp(const CardView& v)
    {
        if (v.ownArp < 0)
            return;
        if (auto* own = synth.getValueTreeState().getParameter(coolsynth::parameters::ids::ownArpOf(v.layer)))
            synth.performUndoableEdit("Own arp", [own, on = v.ownArp == 0]
            {
                own->beginChangeGesture();
                own->setValueNotifyingHost(on ? 1.0f : 0.0f);
                own->endChangeGesture();
            });
    }

    void Rack::toggleCompact(const CardView& v)
    {
        if (v.empty)
            return;
        const auto key = v.owner + "." + v.code;
        if (viewState.compactCards.count(key) > 0)
            viewState.compactCards.erase(key);
        else
            viewState.compactCards.insert(key);
        if (auto* card = floating->source(); card != nullptr && card->view.nameBase() == v.nameBase())
            fold();
        synth.rememberViewState();
        if (actions.viewChanged)
            actions.viewChanged();
    }

    void Rack::toggleRowCompact(int which)
    {
        // as the two-faces mock-up: every filled card of the row compact, or all open again when they all are
        const int l = layer();
        const auto cards = coolsynth::ui::ViewState::rowCards(l, which);
        bool all = true;
        for (const auto& card : cards)
            if (viewState.filled(l, card) && viewState.compactCards.count(card) == 0)
                all = false;
        for (const auto& card : cards)
            if (viewState.filled(l, card))
            {
                if (all)
                    viewState.compactCards.erase(card);
                else
                    viewState.compactCards.insert(card);
            }
        fold();
        synth.rememberViewState();
        if (actions.viewChanged)
            actions.viewChanged();
    }

    void Rack::toggleEffects()
    {
        viewState.effectsFolded = ! viewState.effectsFolded;
        fold();
        knobBox->close();
        synth.rememberViewState();
        if (actions.viewChanged)
            actions.viewChanged();
    }

    void Rack::unfold(RackRow::Card& card)
    {
        // one card unfolded at a time, as the two-faces mock-up has it
        knobBox->close();
        floating->show(&card);
    }

    void Rack::fold()
    {
        if (floating->source() != nullptr)
            floating->show(nullptr);
    }

    void Rack::openBox(const Place& place, const juce::Component& at)
    {
        auto* board = rows[0]->getParentComponent();
        const auto area = board != nullptr ? board->getLocalArea(&at, at.getLocalBounds()).toFloat() : at.getBounds().toFloat();
        knobBox->open(place, area);
    }

    juce::StringArray Rack::chooserChoices(const Place& place) const
    {
        // every stop of the setting, by the name the setting gives it
        juce::StringArray out;
        if (auto* p = parameter(place.setting.id))
        {
            const int stops = stopsOf(*p);
            for (int i = 0; i < stops; ++i)
                out.add(p->getText(stops > 1 ? static_cast<float>(i) / static_cast<float>(stops - 1) : 0.0f, 128));
        }
        return out;
    }

    bool Rack::chooseSetting(const Place& place, const juce::String& choice, juce::String& said)
    {
        auto* p = parameter(place.setting.id);
        const auto names = chooserChoices(place);
        const int index = names.indexOf(choice.trim(), true);
        if (p == nullptr || index < 0)
        {
            said = "choose one of: " + names.joinIntoString(", ");
            return false;
        }
        interfaceModel.beginDrag(*p); // one undo step; the slot reads the file or sample in once
        interfaceModel.dragTo(*p, names.size() > 1 ? static_cast<float>(index) / static_cast<float>(names.size() - 1) : 0.0f);
        interfaceModel.endDrag(*p);
        said = names[index];
        return true;
    }

    void Rack::showChooser(const Place& place, juce::Component& near)
    {
        auto* p = parameter(place.setting.id);
        if (p == nullptr)
            return;
        // GAP (WP06 question): a file's list on a card; here the Matrix's menus' look, every choice the setting has
        const auto names = chooserChoices(place);
        const auto current = p->getCurrentValueAsText();
        juce::PopupMenu menu;
        for (int i = 0; i < names.size(); ++i)
            menu.addItem(i + 1, names[i], true, names[i] == current);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&near), [this, place, alive = juce::Component::SafePointer<juce::Component>(rows[0].get())](int chosen)
        {
            if (alive == nullptr || chosen == 0)
                return;
            juce::String said;
            (void) chooseSetting(place, chooserChoices(place)[chosen - 1], said);
            if (actions.changed)
                actions.changed();
        });
    }

    void Rack::showRouting(const std::optional<RoutingRow>& row)
    {
        if (actions.showRouting)
            actions.showRouting(row);
    }
}
