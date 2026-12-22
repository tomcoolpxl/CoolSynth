#include "plugin/panel/HintPopup.h"

#include <cmath>

#include "plugin/panel/Focus.h"
#include "plugin/panel/Parts.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"

/*
    Layout (hints-2-2026-12-23, .tip; D672): one left line for the title and every line under it, the place tag on the
    title's line ending on the right inset, 10 padding all round, 5 between the lines, at most 300 wide; 6 round, the
    shadow 0 4px 14px at .35 and 0 1px 2px at .3. The title Inter 600 12/16, the tag 500 10 dim, the words 400 11/14,
    the value in the mono face 500 11/16 lit and its range dim 8 after it, "Modulated by" and its chips (1 6 padding, 3
    round, 500 10/14), the gestures 400 10/13 dim under a 1 px rule and 5. Ice's hint is dark on the light panel, Fresh's
    light on the dark one.
*/
namespace coolsynth::panel
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        constexpr float pad = 10.0f, gap = 5.0f, maxWidth = 300.0f, tagGap = 12.0f, valueGap = 8.0f, chipGap = 4.0f;
        constexpr float titleLine = 16.0f, noteLine = 14.0f, valueLine = 16.0f, chipLine = 16.0f, footLine = 13.0f;
        constexpr float cellWidth = 50.0f, cellGap = 6.0f, cellHeight = 43.0f, curveWidth = 44.0f, curveHeight = 26.0f;
        constexpr float unisonWidth = 46.0f, unisonGap = 8.0f;

        juce::Font titleFont() { return kit::cssFont(kit::Face::labelBold, 12.0f); }
        juce::Font tagFont() { return kit::cssFont(kit::Face::label, 10.0f); }
        juce::Font bodyFont() { return kit::cssFont(kit::Face::body, 11.0f); }
        juce::Font valueFont() { return kit::cssFont(kit::Face::mono, 11.0f); }
        juce::Font chipFont() { return kit::cssFont(kit::Face::label, 10.0f); }
        juce::Font footFont() { return kit::cssFont(kit::Face::body, 10.0f); }
        juce::Font cellFont() { return kit::cssFont(kit::Face::label, 9.0f); }

        struct Ink
        {
            juce::Colour ground, ink, dim, lit, chip, line;
        };
        /** The drawing's two hints: dark on Ice's light panel, light on Fresh's dark one. */
        Ink inkOf(const kit::Palette& p)
        {
            if (p.light)
                return { juce::Colour(0xff1a2127), juce::Colour(0xffe8eef1), juce::Colour(0xff9fb0ba), juce::Colour(0xffb8ecff), juce::Colour(0xff2b3740),
                         juce::Colour(0xff3a4852) };
            return { juce::Colour(0xffeef2f4), juce::Colour(0xff1a2127), juce::Colour(0xff5d6c75), juce::Colour(0xff1f7a99), juce::Colour(0xffd9e1e6),
                     juce::Colour(0xffb9c5cc) };
        }

        /** A line box's baseline: the font's box centred in the line (CSS's half leading). */
        float baselineIn(float top, float line, const juce::Font& f) { return top + (line - f.getHeight()) * 0.5f + f.getAscent(); }

        juce::StringArray wrapped(const juce::String& text, const juce::Font& f, float room)
        {
            juce::StringArray lines;
            juce::String now;
            for (const auto& word : juce::StringArray::fromTokens(text, " ", ""))
            {
                if (word.isEmpty())
                    continue;
                const auto tried = now.isEmpty() ? word : now + " " + word;
                if (now.isNotEmpty() && widthOf(f, tried) > room)
                {
                    lines.add(now);
                    now = word;
                }
                else
                    now = tried;
            }
            if (now.isNotEmpty())
                lines.add(now);
            return lines;
        }

        juce::String capitalised(const juce::String& s)
        {
            return s.isEmpty() ? s : s.substring(0, 1).toUpperCase() + s.substring(1);
        }

        bool isGesture(const juce::String& part)
        {
            static const char* const starts[] { "drag", "click", "double-click", "right-click", "Shift", "Ctrl", "Cmd", "Space", "Esc", "Enter",
                                                "Return", "the arrow", "arrow", "wheel", "scroll", "Tab" };
            for (const auto* s : starts)
                if (part.startsWith(s))
                    return true;
            // a computer key's letter: "Z: down"
            return part.length() >= 2 && part[1] == ':' && juce::CharacterFunctions::isLetterOrDigit(part[0]);
        }

        /** A filter mode's curve in a 44 by 26 box (the drawing's), by its choice's name; empty for none drawn. */
        juce::String curveOf(const juce::String& mode)
        {
            if (mode == "LP24" || mode == "LP")
                return "M2 8H22C30 8 32 12 36 22";
            if (mode == "LP12")
                return "M2 8H18C28 8 34 14 42 20";
            if (mode == "BP")
                return "M2 22C12 21 16 6 22 6S32 21 42 22";
            if (mode == "HP12" || mode == "HP")
                return "M2 22C10 16 16 8 26 8H42";
            return {};
        }

        juce::Path pathOf(const juce::String& svg, float x, float y)
        {
            auto p = juce::Drawable::parseSVGPath(svg);
            p.applyTransform(juce::AffineTransform::translation(x, y));
            return p;
        }

        /** Unison's rows: as many as the most voices, a zigzag each, the first `value` lit (the drawing's 7 at 11, 8, 5,
            2, 5, 8, 11 across, 7 apart from 6). */
        float unisonHeight(int rows) { return 6.0f + 7.0f * static_cast<float>(juce::jmax(1, rows) - 1) + 2.0f; }
        juce::String unisonRow(int i, int rows)
        {
            const float mid = static_cast<float>(rows - 1) * 0.5f;
            const float x = 2.0f + 3.0f * std::abs(static_cast<float>(i) - mid);
            const float y = 6.0f + 7.0f * static_cast<float>(i);
            return "M" + juce::String(x) + " " + juce::String(y) + "l8-4v4l8-4v4l8-4v4";
        }

        /** A choice's names: the parameter's own, else the knob's stops (a slot's setting, worded by its type). */
        juce::StringArray stopsOf(juce::RangedAudioParameter& p, int knobSteps)
        {
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(&p))
                return choice->choices;
            juce::StringArray out;
            int n = knobSteps;
            if (n < 2 && dynamic_cast<juce::AudioParameterInt*>(&p) == nullptr && p.isDiscrete())
                n = p.getNumSteps();
            if (n >= 2 && n <= 12)
                for (int i = 0; i < n; ++i)
                    out.add(p.getText(static_cast<float>(i) / static_cast<float>(n - 1), 64));
            return out;
        }

        bool allNumbers(const juce::StringArray& words)
        {
            for (const auto& w : words)
                if (w.isEmpty() || ! w.containsOnly("0123456789+-."))
                    return false;
            return ! words.isEmpty();
        }

        /** Lays the card out at width `w` (its words' room); draws it when `g` is given. Returns its height. */
        float layCard(juce::Graphics* g, const HintCard& c, float w, const Ink& k)
        {
            const float x = pad;
            float y = pad;
            bool first = true;
            const auto next = [&] { if (! first) y += gap; first = false; };
            // the title and the place tag, which ends on the right inset
            next();
            {
                const float tagW = c.place.isEmpty() ? 0.0f : widthOf(tagFont(), c.place);
                if (g != nullptr)
                {
                    const float base = baselineIn(y, titleLine, titleFont());
                    letterOnBaseline(*g, titleFont(), k.ink, c.title, x, base);
                    if (tagW > 0.0f)
                        letterOnBaseline(*g, tagFont(), k.dim, c.place, x + w - tagW, base);
                }
                y += titleLine;
            }
            for (const auto& note : c.notes)
            {
                next();
                for (const auto& line : wrapped(note, bodyFont(), w))
                {
                    if (g != nullptr)
                        letterOnBaseline(*g, bodyFont(), k.ink, line, x, baselineIn(y, noteLine, bodyFont()));
                    y += noteLine;
                }
            }
            if (c.picture == HintCard::Picture::unison)
            {
                next();
                const float svgH = unisonHeight(c.pictureCount);
                const auto words = wrapped(c.pictureWords, bodyFont(), w - unisonWidth - unisonGap);
                const float h = juce::jmax(svgH, noteLine * static_cast<float>(words.size()));
                if (g != nullptr)
                {
                    const float top = y + (h - svgH) * 0.5f;
                    for (int i = 0; i < c.pictureCount; ++i)
                    {
                        g->setColour(i < c.pictureValue ? k.lit : k.dim);
                        g->strokePath(pathOf(unisonRow(i, c.pictureCount), x, top),
                                      juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    }
                    float ty = y + (h - noteLine * static_cast<float>(words.size())) * 0.5f;
                    for (const auto& line : words)
                    {
                        letterOnBaseline(*g, bodyFont(), k.dim, line, x + unisonWidth + unisonGap, baselineIn(ty, noteLine, bodyFont()));
                        ty += noteLine;
                    }
                }
                y += h;
            }
            if (c.picture == HintCard::Picture::mode)
            {
                next();
                if (g != nullptr)
                    for (int i = 0; i < c.modes.size(); ++i)
                    {
                        const bool on = i == c.pictureValue;
                        const auto cell = juce::Rectangle<float>(x + static_cast<float>(i) * (cellWidth + cellGap), y, cellWidth, cellHeight);
                        if (on)
                        {
                            g->setColour(k.chip);
                            g->fillRoundedRectangle(cell, 4.0f);
                        }
                        g->setColour(on ? k.lit : k.dim);
                        g->strokePath(pathOf(curveOf(c.modes[i]), cell.getCentreX() - curveWidth * 0.5f, cell.getY() + 3.0f),
                                      juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                        const float nameW = widthOf(cellFont(), c.modes[i]);
                        letterOnBaseline(*g, cellFont(), on ? k.ink : k.dim, c.modes[i], cell.getCentreX() - nameW * 0.5f,
                                         baselineIn(cell.getY() + 3.0f + curveHeight + 1.0f, 11.0f, cellFont()));
                    }
                y += cellHeight;
            }
            if (c.value.isNotEmpty())
            {
                next();
                const float vw = std::ceil(widthOf(valueFont(), c.value));
                if (g != nullptr)
                    letterOnBaseline(*g, valueFont(), k.lit, c.value, x, baselineIn(y, valueLine, valueFont()));
                const auto lines = c.range.isEmpty() ? juce::StringArray() : wrapped(c.range, bodyFont(), w - vw - valueGap);
                float ry = y;
                for (const auto& line : lines)
                {
                    if (g != nullptr)
                        letterOnBaseline(*g, bodyFont(), k.dim, line, x + vw + valueGap, baselineIn(ry, valueLine, valueFont()) + 0.0f);
                    ry += valueLine;
                }
                y += valueLine * static_cast<float>(juce::jmax(1, lines.size()));
            }
            if (! c.modulators.isEmpty())
            {
                next();
                const juce::String label("Modulated by");
                float cx = x, cy = y;
                const auto place = [&](float itemW)
                {
                    if (cx > x && cx + itemW > x + w)
                    {
                        cx = x;
                        cy += chipLine + chipGap;
                    }
                    const float at = cx;
                    cx += itemW + chipGap;
                    return at;
                };
                const float lw = widthOf(bodyFont(), label) + 2.0f;
                const float lx = place(lw);
                if (g != nullptr)
                    letterOnBaseline(*g, bodyFont(), k.dim, label, lx, baselineIn(cy, chipLine, bodyFont()));
                for (const auto& m : c.modulators)
                {
                    const float cw = std::ceil(widthOf(chipFont(), m)) + 12.0f;
                    const float mx = place(cw);
                    if (g != nullptr)
                    {
                        g->setColour(k.chip);
                        g->fillRoundedRectangle(juce::Rectangle<float>(mx, cy, cw, chipLine), 3.0f);
                        letterOnBaseline(*g, chipFont(), k.ink, m, mx + 6.0f, baselineIn(cy + 1.0f, 14.0f, chipFont()));
                    }
                }
                y = cy + chipLine;
            }
            if (c.gestures.isNotEmpty())
            {
                next();
                if (g != nullptr)
                {
                    g->setColour(k.line);
                    g->fillRect(juce::Rectangle<float>(x, y, w, 1.0f));
                }
                y += 1.0f + 5.0f;
                for (const auto& line : wrapped(c.gestures, footFont(), w))
                {
                    if (g != nullptr)
                        letterOnBaseline(*g, footFont(), k.dim, line, x, baselineIn(y, footLine, footFont()));
                    y += footLine;
                }
            }
            return y + pad;
        }

        /** The card's words' room: as wide as its widest line wants, at most 280 (300 with the padding). */
        float roomOf(const HintCard& c)
        {
            const float most = maxWidth - 2.0f * pad;
            float w = widthOf(titleFont(), c.title) + (c.place.isEmpty() ? 0.0f : tagGap + widthOf(tagFont(), c.place));
            for (const auto& note : c.notes)
                w = juce::jmax(w, widthOf(bodyFont(), note));
            if (c.picture == HintCard::Picture::mode)
                w = juce::jmax(w, static_cast<float>(c.modes.size()) * (cellWidth + cellGap) - cellGap);
            if (c.picture == HintCard::Picture::unison)
                w = juce::jmax(w, unisonWidth + unisonGap + widthOf(bodyFont(), c.pictureWords));
            if (c.value.isNotEmpty())
                w = juce::jmax(w, std::ceil(widthOf(valueFont(), c.value)) + (c.range.isEmpty() ? 0.0f : valueGap + widthOf(bodyFont(), c.range)));
            if (! c.modulators.isEmpty())
            {
                float row = widthOf(bodyFont(), "Modulated by") + 2.0f;
                for (const auto& m : c.modulators)
                    row += chipGap + std::ceil(widthOf(chipFont(), m)) + 12.0f;
                w = juce::jmax(w, row);
            }
            w = juce::jmax(w, widthOf(footFont(), c.gestures));
            return std::ceil(juce::jmin(most, w + 1.0f));
        }
    }

    // ---- When ---------------------------------------------------------------------------------------------------------

    void HintTiming::pointerOn(const void* t, juce::uint32 now)
    {
        if (t == on)
            return;
        if (on == nullptr)
            cool(now); // a rest of a second on no control ends the run of hints at once
        on = t;
        shown = false;
        dismissed = false;
        since = now;
        if (t == nullptr)
            offSince = now;
    }

    void HintTiming::pointerMoved(juce::uint32 now)
    {
        if (on != nullptr && ! shown && ! dismissed && ! hot)
            since = now;
    }

    void HintTiming::dismiss()
    {
        if (on != nullptr)
            dismissed = true;
        shown = false;
    }

    void HintTiming::cool(juce::uint32 now)
    {
        if (on == nullptr && hot && now - offSince >= coolAfter)
            hot = false;
    }

    bool HintTiming::shows(juce::uint32 now)
    {
        if (on == nullptr)
        {
            cool(now);
            return false;
        }
        if (dismissed)
            return false;
        if (! shown && (hot || now - since >= firstDelay))
        {
            shown = true;
            hot = true;
        }
        return shown;
    }

    // ---- Where --------------------------------------------------------------------------------------------------------

    juce::Rectangle<float> placeHint(juce::Point<float> pointer, juce::Rectangle<float> control, juce::Point<float> size, juce::Rectangle<float> panel)
    {
        constexpr float edge = 8.0f;
        const float w = size.x, h = size.y;
        float x = pointer.x + 12.0f;
        float y = juce::jmax(pointer.y + 20.0f, control.getBottom() + 6.0f);
        if (x + w > panel.getRight() - edge)
            x = pointer.x - 12.0f - w; // to the pointer's left
        if (y + h > panel.getBottom() - edge)
            y = control.getY() - 6.0f - h; // above the control
        x = juce::jmax(panel.getX() + edge, juce::jmin(x, panel.getRight() - edge - w));
        y = juce::jmax(panel.getY() + edge, juce::jmin(y, panel.getBottom() - edge - h));
        return { x, y, w, h };
    }

    // ---- What ---------------------------------------------------------------------------------------------------------

    juce::String HintCard::says() const
    {
        juce::StringArray out;
        out.add(title + (place.isEmpty() ? juce::String() : " (" + place + ")"));
        for (const auto& n : notes)
            out.add(n);
        if (picture == Picture::unison)
            out.add("picture: " + pictureWords);
        if (picture == Picture::mode)
            out.add("picture: " + modes.joinIntoString(", ") + ", " + modes[pictureValue] + " lit");
        if (value.isNotEmpty())
            out.add(value + (range.isEmpty() ? juce::String() : " (" + range + ")"));
        if (! modulators.isEmpty())
            out.add("modulated by " + modulators.joinIntoString(", "));
        if (gestures.isNotEmpty())
            out.add(gestures);
        return out.joinIntoString("; ");
    }

    HintCard hintCardFor(const juce::Component* control, const juce::String& text)
    {
        HintCard c;
        juce::StringArray parts; // split on the whole " · ", never on its characters
        for (auto rest = text;;)
        {
            const int at = rest.indexOf(dot);
            parts.add(at < 0 ? rest : rest.substring(0, at));
            if (at < 0)
                break;
            rest = rest.substring(at + dot.length());
        }
        parts.trim();
        parts.removeEmptyStrings();
        if (parts.isEmpty())
            return c;
        int g = parts.size();
        for (int i = 1; i < parts.size(); ++i)
            if (isGesture(parts[i]))
            {
                g = i;
                break;
            }
        int t = 0;
        for (int i = 0; i < g; ++i)
            if (parts[i].contains(": "))
            {
                t = i;
                break;
            }
        juce::StringArray placeParts;
        for (int i = 0; i < t; ++i)
            placeParts.add(parts[i]);
        c.place = placeParts.joinIntoString(dot);
        const auto head = parts[t];
        c.title = head.upToFirstOccurrenceOf(": ", false, false).trim();
        const auto valueText = head.contains(": ") ? head.fromFirstOccurrenceOf(": ", false, false).trim() : juce::String();
        auto* setting = dynamic_cast<const coolsynth::controls::SettingControl*>(control);
        auto* parameter = setting != nullptr ? setting->parameter() : nullptr;
        const auto* knob = dynamic_cast<const coolsynth::controls::Knob*>(control);
        const int knobSteps = knob != nullptr ? knob->steps : 0;
        juce::StringArray stops;
        if (parameter != nullptr)
        {
            c.value = valueText;
            stops = stopsOf(*parameter, knobSteps);
            if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
                c.range = parameter->getText(0.0f, 64) + ", " + parameter->getText(1.0f, 64);
            else if (! stops.isEmpty() && ! allNumbers(stops))
                c.range = stops.joinIntoString(", ");
            else
                c.range = parameter->getText(0.0f, 64) + " to " + parameter->getText(1.0f, 64);
        }
        else if (valueText.isNotEmpty())
        {
            // a switch's state ("on") on the value's line, a sentence as a line of words
            if (juce::StringArray::fromTokens(valueText, " ", "").size() <= 2)
                c.value = valueText;
            else
                c.notes.add(capitalised(valueText));
        }
        for (int i = t + 1; i < g; ++i)
        {
            const auto& p = parts[i];
            if (p.startsWith("mod: "))
            {
                auto by = juce::StringArray::fromTokens(p.fromFirstOccurrenceOf("mod: ", false, false), ",", "");
                by.trim();
                by.removeEmptyStrings();
                c.modulators.addArray(by);
            }
            else
                c.notes.add(capitalised(p));
        }
        juce::StringArray gestures;
        for (int i = g; i < parts.size(); ++i)
        {
            gestures.add(parts[i]);
            // a knob that takes a typed value says so (Ctrl-click, Cmd-click on a Mac: Knob::mouseUp)
            if (parts[i] == "double-click: reset" && setting != nullptr && setting->canType())
                gestures.add((juce::SystemStats::getOperatingSystemType() & juce::SystemStats::MacOSX) != 0 ? "Cmd-click: type" : "Ctrl-click: type");
        }
        c.gestures = gestures.joinIntoString(dot);
        // the pictures (D672): Unison's voices, the filter's Mode
        if (parameter != nullptr && setting != nullptr)
        {
            const auto name = setting->settingName();
            if (name == "Unison" && dynamic_cast<juce::AudioParameterChoice*>(parameter) == nullptr)
            {
                // by its words: a slot's setting runs 0 to 1 and says the type's own numbers
                const int most = parameter->getText(1.0f, 64).getIntValue();
                const int now = parameter->getCurrentValueAsText().getIntValue();
                if (most >= 2 && most <= 8 && now >= 1)
                {
                    c.picture = HintCard::Picture::unison;
                    c.pictureCount = most;
                    c.pictureValue = now;
                    c.pictureWords = juce::String(now) + (now == 1 ? " voice" : " voices") + " now, up to " + juce::String(most);
                }
            }
            else if (name == "Mode")
            {
                const auto& modes = stops;
                bool drawn = modes.size() >= 2;
                for (const auto& m : modes)
                    drawn = drawn && curveOf(m).isNotEmpty();
                if (drawn)
                {
                    c.picture = HintCard::Picture::mode;
                    c.modes = modes;
                    c.pictureCount = modes.size();
                    const int named = modes.indexOf(parameter->getCurrentValueAsText());
                    c.pictureValue = named >= 0 ? named
                                                : juce::jlimit(0, modes.size() - 1, juce::roundToInt(parameter->getValue() * static_cast<float>(modes.size() - 1)));
                }
            }
        }
        return c;
    }

    // ---- The pop-up ---------------------------------------------------------------------------------------------------

    class HintPopup::Watch final : public juce::MouseListener
    {
    public:
        explicit Watch(HintPopup& o) : owner(o) {}
        void mouseMove(const juce::MouseEvent& e) override
        {
            follow(e);
            owner.timing.pointerMoved(owner.now());
        }
        void mouseEnter(const juce::MouseEvent& e) override { follow(e); }
        void mouseDown(const juce::MouseEvent&) override { owner.dismiss(); }
        void mouseDrag(const juce::MouseEvent&) override { owner.dismiss(); }
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override { owner.dismiss(); }

    private:
        void follow(const juce::MouseEvent& e)
        {
            owner.pointer = e.getEventRelativeTo(&owner.board).position;
            owner.pointerKnown = true;
        }
        HintPopup& owner;
    };

    HintPopup::HintPopup(juce::Component& b, const kit::Skin& s) : board(b), skin(s), watch(std::make_unique<Watch>(*this))
    {
        setInterceptsMouseClicks(false, false); // under the pointer it never stays in the way: it takes no clicks
        setAccessible(false);                   // the hint line says the same to a screen reader
        setWantsKeyboardFocus(false);
        setVisible(false);
        keysSeen = focus::keysCounted();
        board.addMouseListener(watch.get(), true);
    }

    HintPopup::~HintPopup() { board.removeMouseListener(watch.get()); }

    juce::MouseListener& HintPopup::mouseWatch() noexcept { return *watch; }

    void HintPopup::pointerOn(juce::Component* c, const juce::String& words)
    {
        timing.pointerOn(c, now());
        if (c != control.getComponent())
            hide();
        control = c;
        text = c != nullptr ? words : juce::String();
    }

    void HintPopup::dismiss()
    {
        timing.dismiss();
        hide();
    }

    void HintPopup::hide()
    {
        if (isVisible())
            setVisible(false);
        shownCard = {};
    }

    void HintPopup::poll()
    {
        if (const auto keys = focus::keysCounted(); keys != keysSeen)
        {
            keysSeen = keys; // Escape or any key
            dismiss();
        }
        auto* c = control.getComponent();
        if (c == nullptr && timing.target() != nullptr)
            timing.pointerOn(nullptr, now()); // the control went
        const bool may = c != nullptr && text.isNotEmpty() && (! allowed || allowed()) && focus::shownWithin(c, &board);
        if (! timing.shows(now()) || ! may)
        {
            hide();
            return;
        }
        auto card = hintCardFor(c, text);
        if (card.empty())
        {
            hide();
            return;
        }
        const bool coming = ! isVisible();
        if (coming)
        {
            const auto at = board.getLocalArea(c, c->getLocalBounds()).toFloat();
            anchor = pointerKnown && at.contains(pointer) ? pointer : at.getCentre();
        }
        if (coming || ! (card == shownCard))
        {
            shownCard = std::move(card);
            repaint();
        }
        place();
        if (coming)
        {
            setVisible(true);
            toFront(false);
        }
    }

    juce::Point<float> HintPopup::sizeOf(const HintCard& card)
    {
        const float w = roomOf(card);
        return { w + 2.0f * pad, std::ceil(layCard(nullptr, card, w, Ink {})) };
    }

    void HintPopup::place()
    {
        auto* c = control.getComponent();
        if (c == nullptr)
            return;
        const auto at = board.getLocalArea(c, c->getLocalBounds()).toFloat();
        const auto spot = placeHint(anchor, at, sizeOf(shownCard), board.getLocalBounds().toFloat());
        area = spot.withPosition(std::round(spot.getX()), std::round(spot.getY()));
        const auto bounds = area.expanded(margin).getSmallestIntegerContainer();
        if (bounds != getBounds())
            setBounds(bounds);
    }

    juce::String HintPopup::says() const
    {
        if (! isVisible())
            return "hidden";
        return "shown at " + juce::String(area.getX(), 0) + "," + juce::String(area.getY(), 0) + " " + juce::String(area.getWidth(), 0) + " x "
               + juce::String(area.getHeight(), 0) + ": " + shownCard.says();
    }

    void HintPopup::paint(juce::Graphics& g)
    {
        if (shownCard.empty())
            return;
        const auto k = inkOf(skin.colours);
        const auto card = area.withPosition(area.getX() - static_cast<float>(getX()), area.getY() - static_cast<float>(getY()));
        juce::Path shape;
        shape.addRoundedRectangle(card, 6.0f);
        // the drawing's two shadows: 0 4px 14px at .35, 0 1px 2px at .3
        auto far = shape, near = shape;
        far.applyTransform(juce::AffineTransform::translation(0.0f, 4.0f));
        near.applyTransform(juce::AffineTransform::translation(0.0f, 1.0f));
        kit::drawPathShadow(g, juce::Colours::black.withAlpha(0.35f), 7, far);
        kit::drawPathShadow(g, juce::Colours::black.withAlpha(0.3f), 1, near);
        g.setColour(k.ground);
        g.fillPath(shape);
        kit::noteDrawn("hint", card, shownCard.title);
        juce::Graphics::ScopedSaveState s(g);
        g.setOrigin(card.getPosition().toInt());
        (void) layCard(&g, shownCard, card.getWidth() - 2.0f * pad, k);
    }
}
