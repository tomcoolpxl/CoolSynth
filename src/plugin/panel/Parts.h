#pragma once

#include <functional>
#include <map>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/panel/Focus.h"
#include "ui/controls/FocusOutline.h"
#include "ui/controls/Repaints.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/KeptImages.h"
#include "ui/kit/Text.h"

/*
    What the new panel's sections share (D375, WP04): the lettering of the whole-window drawing
    (docs/design/mockups/coolsynth-etched-window.html), a button and a read-out that paint only what moves, and the
    section itself: an opaque component with one kept image of everything still.
*/
namespace coolsynth::panel
{
    namespace kit = coolsynth::kit;
    using coolsynth::controls::Repaints;

    /** The drawing's lettering, by its CSS class. */
    namespace type
    {
        inline juce::Font silk() { return kit::cssFont(kit::Face::label, 10.0f); }               // WP29 F.small: small labels, sentence case
        inline juce::Font cap() { return kit::cssFont(kit::Face::labelBold, 11.0f); }            // WP29 F.top: a button's lettering (0.13.0: weight 600)
        inline juce::Font capBig() { return kit::cssFont(kit::Face::labelBold, 12.0f); }         // a big button (F.name's size)
        inline juce::Font logo() { return kit::cssFont(kit::Face::title, 16.0f, 0.16f); }        // WP29 F.logo: Archivo ExtraBold 16, 0.16 em
        inline juce::Font wellNumber() { return kit::cssFont(kit::Face::mono, 12.0f); }          // WP29 F.topMono: the tempo
        inline juce::Font wellUnit() { return kit::cssFont(kit::Face::mono, 10.0f); }            // .well i
        inline juce::Font wellName() { return kit::cssFont(kit::Face::mono, 12.0f); }            // WP29 F.topMono: the sound's name
        inline juce::Font wellNameUnit() { return kit::cssFont(kit::Face::label, 10.0f); }       // .well.name i
        inline juce::Font item() { return kit::cssFont(kit::Face::label, 12.0f); }               // .it, WP29 F.name
        inline juce::Font itemKind() { return kit::cssFont(kit::Face::label, 10.0f); }           // .it em, sentence case
        inline juce::Font engine() { return kit::cssFont(kit::Face::mono, 9.0f); }               // .eng
        inline juce::Font hint() { return kit::cssFont(kit::Face::body, 11.0f); }
        /** A button's lettering as it was before 0.13.0 (D560), only to measure: buttons and tabs sized from their
            words keep their sizes under the new lettering, which is drawn in them. */
        inline juce::Font capRoom() { return kit::cssFont(kit::Face::measure, 11.0f); }                // .hintline: 0.13.0, the designer's Inter 400 at 11
        inline juce::Font glassName() { return kit::cssFont(kit::Face::label, 10.0f); }          // .gx-pn, sentence case
        inline juce::Font glassLetter() { return kit::cssFont(kit::Face::labelBold, 11.0f); }    // .gx-pl
        inline juce::Font glassTag() { return kit::cssFont(kit::Face::labelBold, 8.0f); }        // .gx-pt: system-ui in the drawing, the tags' face here (WP01)
    }

    /** The height of a font's capitals: the ink of "H" above its baseline, kept per font. */
    inline float capHeightOf(const juce::Font& font)
    {
        static std::map<juce::String, float> kept;
        const auto key = juce::String::toHexString(static_cast<juce::pointer_sized_int>(reinterpret_cast<std::uintptr_t>(font.getTypefacePtr().get())))
                         + "|" + juce::String(font.getHeight(), 4);
        if (const auto found = kept.find(key); found != kept.end())
            return found->second;
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText(font, "H", 0.0f, 0.0f);
        juce::Path ink;
        glyphs.createPath(ink);
        const float h = -ink.getBounds().getY();
        kept.emplace(key, h);
        return h;
    }

    /** For the alignment test: a text's capitals as drawn, from `x`, `width` wide, their middle at `middle`. */
    inline void noteText(const juce::Font& font, const juce::String& text, float x, float width, float middle, juce::Justification just)
    {
        if (! kit::listingDrawnParts())
            return;
        const float w = kit::shapedWidth(font, text);
        const float left = just.testFlags(juce::Justification::right) ? x + width - w : just.testFlags(juce::Justification::horizontallyCentred) ? x + (width - w) * 0.5f : x;
        const float cap = capHeightOf(font);
        kit::noteDrawn("text", { left, middle - cap * 0.5f, w, cap }, text);
    }

    /** Lettering with its middle at `centreY`, from `x`, left or right aligned or centred in `width`. */
    inline void letter(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, float x, float centreY,
                       float width = 2000.0f, juce::Justification just = juce::Justification::centredLeft)
    {
        g.setFont(font);
        kit::wordInk(g, colour);
        kit::shapedText(g, text, juce::Rectangle<float>(x, centreY - 20.0f, width, 40.0f), just, false);
        // the capitals' middle: the font's box centred, its baseline at its ascent from the box's top
        if (kit::listingDrawnParts())
            noteText(font, text, x, width, centreY - font.getHeight() * 0.5f + font.getAscent() - capHeightOf(font) * 0.5f, just);
    }

    /** Lettering with its capitals' middle at `centreY` (D406: a button's or a display's words on its middle line, not
        the font's box with its descent). */
    inline void letterCaps(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, float x, float centreY,
                           float width = 2000.0f, juce::Justification just = juce::Justification::centredLeft)
    {
        g.setFont(font);
        kit::wordInk(g, colour);
        const float baseline = centreY + capHeightOf(font) * 0.5f;
        const auto horizontal = juce::Justification(just.getOnlyHorizontalFlags() | juce::Justification::top);
        kit::shapedText(g, text, juce::Rectangle<float>(x, baseline - font.getAscent(), width, font.getHeight()), horizontal, false);
        noteText(font, text, x, width, centreY, just);
    }

    /** A loaded row's mark where its lens is (WP14): the layers that have the row's sound, "A", "B" or "AB", from the
        lens's left, in the readings' amber, which each look keeps readable on its plate. */
    inline void letterLayerMarks(juce::Graphics& g, const kit::Skin& skin, const juce::String& marks, float x, float centreY)
    {
        letterCaps(g, type::silk(), skin.colours.number, marks, x, centreY);
    }

    /** How far right of its origin a text's first ink lies (the first letter's side bearing), kept per font and letter. */
    inline float inkLeftOf(const juce::Font& font, const juce::String& text)
    {
        if (text.isEmpty())
            return 0.0f;
        static std::map<juce::String, float> kept;
        const auto first = text.substring(0, 1);
        const auto key = first + "|" + juce::String::toHexString(static_cast<juce::pointer_sized_int>(reinterpret_cast<std::uintptr_t>(font.getTypefacePtr().get())))
                         + "|" + juce::String(font.getHeight(), 4);
        if (const auto found = kept.find(key); found != kept.end())
            return found->second;
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText(font, first, 0.0f, 0.0f);
        juce::Path ink;
        glyphs.createPath(ink);
        const float left = ink.isEmpty() ? 0.0f : ink.getBounds().getX();
        kept.emplace(key, left);
        return left;
    }

    /** A mark lettered with its own ink's middle at `centreY` (a close mark "×", whose ink is not a capital's). */
    inline void letterByInk(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, float x, float centreY)
    {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText(font, text, 0.0f, 0.0f);
        juce::Path ink;
        glyphs.createPath(ink);
        const float baseline = centreY - ink.getBounds().getCentreY();
        g.setFont(font);
        kit::wordInk(g, colour);
        kit::shapedText(g, text, juce::Rectangle<float>(x, baseline - font.getAscent(), 2000.0f, font.getHeight()), juce::Justification::topLeft, false);
        kit::noteDrawn("mark", ink.getBounds().translated(x, baseline), text);
    }

    /** Lettering whose baseline is at `baseline` (an SVG text's y). */
    inline void letterOnBaseline(juce::Graphics& g, const juce::Font& font, juce::Colour colour, const juce::String& text, float x, float baseline)
    {
        g.setFont(font);
        kit::wordInk(g, colour);
        kit::shapedText(g, text, juce::Rectangle<float>(x, baseline - font.getAscent(), 2000.0f, font.getHeight()), juce::Justification::topLeft, false);
        if (kit::listingDrawnParts())
            noteText(font, text, x, 2000.0f, baseline - capHeightOf(font) * 0.5f, juce::Justification::left);
    }

    inline float widthOf(const juce::Font& font, const juce::String& text) { return kit::shapedWidth(font, text); }

    /** The screens around the panel in the designer's measures (0.17.0, WP41): the browser, Preferences, Save sound, the
        boxes and the controller card take his control height, his buttons' padding and his type by role. */
    namespace screen
    {
        inline constexpr float control = 28.0f;     // his top bar's and tab row's controls
        inline constexpr float buttonPad = 12.0f;   // each side of a button's words (his tabs' 12)
        inline constexpr float tabGap = 8.0f;       // between tabs and buttons of a group (his tab row)
        inline constexpr float wellCorner = 6.0f;   // his top bar's wells
        inline constexpr float listCorner = 8.0f;   // a list's plate: his cards' 8
        inline juce::Font title() { return kit::cssFont(kit::Face::labelBold, 14.0f); }  // a dialog's title: Inter 14 SemiBold (0.25.0, D604: his dialogs)
        inline juce::Font sentence() { return kit::cssFont(kit::Face::body, 11.0f); }    // a line of words: his hint line, Inter 11 Regular
        /** A button's width from Inter itself: the words in Inter 11 SemiBold and 12 each side, on a whole pixel. */
        inline float buttonWidth(const juce::String& words) { return std::ceil(widthOf(type::cap(), words) + 2.0f * buttonPad); }
        /** A switch's (his Own arp): the dot 9 in, the words 25 in, 9 after them. */
        inline float switchWidth(const juce::String& words) { return std::ceil(widthOf(type::cap(), words) + 34.0f); }
    }

    /** `font` made smaller, if need be, so `text` fits `room` (0.13.0, D560: a reading in the wider new lettering keeps
        the room the old one measured). */
    inline juce::Font fittedTo(const juce::Font& font, const juce::String& text, float room)
    {
        const float w = widthOf(font, text);
        return w <= room || w <= 0.0f ? font : font.withHeight(font.getHeight() * room / w * 0.995f);
    }

    /** A controller's mark on a knob (D406's .kno, K11): 11 high, at least 11 wide, 2 each side of its words, radius 2,
        filled in the lettering's ink with the panel's colour on it; noted as "tag". Its width. */
    inline float paintControllerBadge(juce::Graphics& g, const kit::Skin& skin, float x, float y, const juce::String& words)
    {
        const auto font = kit::cssFont(kit::Face::labelBold, 8.0f);
        const float w = std::max(11.0f, std::ceil(widthOf(font, words) + 4.0f));
        const juce::Rectangle<float> badge { x, y, w, 11.0f };
        kit::noteDrawn("tag", badge, words);
        g.setColour(skin.colours.ink);
        g.fillRoundedRectangle(badge, 2.0f);
        letterCaps(g, font, skin.colours.panel, words, badge.getX(), badge.getCentreY(), badge.getWidth(), juce::Justification::centred);
        return w;
    }

    /** Several marks side by side from `x` (Volume's "8" and "F4"): each 2 after the last, as the drawing's 13 after a
        one-letter badge and 15 after "F4". */
    inline void paintControllerBadges(juce::Graphics& g, const kit::Skin& skin, float x, float y, const juce::StringArray& marks)
    {
        for (const auto& m : marks)
            x += paintControllerBadge(g, skin, x, y, m) + 2.0f;
    }

    /** The small triangles the drawing's lettering carries (▾ ▸), which the kit's faces lack: a filled triangle the size
        of the browser's fallback glyph (0.4 em wide), its middle at `centre`. */
    inline void triangle(juce::Graphics& g, juce::Colour colour, juce::Point<float> centre, float em, bool down)
    {
        const float w = 0.4f * em, h = 0.28f * em;
        juce::Path p;
        if (down)
            p.addTriangle(centre.x - w * 0.5f, centre.y - h * 0.5f, centre.x + w * 0.5f, centre.y - h * 0.5f, centre.x, centre.y + h * 0.5f);
        else
            p.addTriangle(centre.x - h * 0.5f, centre.y - w * 0.5f, centre.x - h * 0.5f, centre.y + w * 0.5f, centre.x + h * 0.5f, centre.y);
        g.setColour(colour);
        g.fillPath(p);
    }

    /** The same pointing up (▴, "Close the lid ▴"). */
    inline void triangleUp(juce::Graphics& g, juce::Colour colour, juce::Point<float> centre, float em)
    {
        const float w = 0.4f * em, h = 0.28f * em;
        juce::Path p;
        p.addTriangle(centre.x - w * 0.5f, centre.y + h * 0.5f, centre.x + w * 0.5f, centre.y + h * 0.5f, centre.x, centre.y - h * 0.5f);
        g.setColour(colour);
        g.fillPath(p);
    }

    /** Undo's curved arrow (↶), or Redo's (↷) with `redo`, as Surge XT and Serum 2 draw theirs: an arc over the top of a
        circle of 4, 1.5 wide, its head at the left (Redo: the right) pointing down; the whole centred on `centre`. */
    inline void undoArrow(juce::Graphics& g, juce::Colour colour, juce::Point<float> centre, bool redo)
    {
        constexpr float r = 4.0f, head = 2.6f, tip = 3.0f, pi = juce::MathConstants<float>::pi;
        const float side = redo ? -1.0f : 1.0f;
        // the icon spans from the head's outer edge (r + head) to the arc's far side (r), and from the arc's top (r) to
        // the head's tip: its middle on `centre`
        const juce::Point<float> c { centre.x + side * head * 0.5f, centre.y + (r - tip) * 0.5f };
        juce::Path arc;
        if (redo)
            arc.addCentredArc(c.x, c.y, r, r, 0.0f, -2.0f * pi / 3.0f, pi / 2.0f, true);
        else
            arc.addCentredArc(c.x, c.y, r, r, 0.0f, -pi / 2.0f, 2.0f * pi / 3.0f, true);
        g.setColour(colour);
        g.strokePath(arc, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float x = c.x - side * r;
        juce::Path p;
        p.addTriangle(x - head, c.y - 0.5f, x + head, c.y - 0.5f, x, c.y + tip);
        g.fillPath(p);
    }

    /** A notice for a step that takes something away (after 0.11.0: a cleared slot, a removed modulation, an unpin): its
        words, then " · Undo brings it back". The hint line knows such a notice by these closing words
        (HintLine::noticeOffersUndo), so the closing can give way to an Undo button in the notice without its callers
        changing. */
    namespace undoNotice
    {
        inline juce::String closing() { return juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "Undo brings it back"; }
        inline juce::String of(const juce::String& words) { return words + closing(); }
        inline bool offers(const juce::String& notice) { return notice.endsWith(closing()); }
        /** The notice without its closing: the words an Undo button would stand beside. */
        inline juce::String wordsOf(const juce::String& notice) { return offers(notice) ? notice.dropLastCharacters(closing().length()) : notice; }
    }

    /** Anything on the board a click works: the MCP's click calls this, as the mouse does. */
    struct Clickable
    {
        virtual ~Clickable() = default;
        virtual void click() = 0;
    };

    /** Anything that takes a value from 0 to 1 of its travel as one undo step (WP06: a compact card's bar, an amount in
        a knob's box): the MCP's click with a value. False, with the reason, when it cannot. */
    struct Settable
    {
        virtual ~Settable() = default;
        virtual bool setFromOutside(float travel, juce::String& said) = 0;
    };

    /** Anything that takes a choice by its name (WP06: a card's type): the MCP's click with a choice. */
    struct Choosable
    {
        virtual ~Choosable() = default;
        [[nodiscard]] virtual juce::StringArray choices() const = 0;
        virtual bool choose(const juce::String& choice, juce::String& said) = 0;
        /** The MCP's click with no choice: true when it did what the mouse's click does (a Sample or Grain card's sample
            opens the browser as that card's, D442); false, nothing done, and the choices are listed. */
        virtual bool clickWithoutChoice() { return false; }
    };

    /** A button of the drawing (.cap2): its body and lettering are in its section's kept image; it paints only its lens.
        The keys reach it (WP12): Return and Space press it; a click never gives it the keys. */
    class CapButton final : public juce::Component, public Clickable, public coolsynth::controls::HasFocusOutline
    {
    public:
        CapButton(const kit::Skin& s, Repaints& r, const juce::String& text, bool withLens, bool big = false)
            : skin(s), repaints(r), label(text), lens(withLens), large(big)
        {
            setTitle(text);
            setWantsKeyboardFocus(true);
            setMouseClickGrabsKeyboardFocus(false); // the board gives the keys to the editor (Board::mouseDown)
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (! focus::isPressKey(key))
                return false;
            click();
            return true;
        }

        /** Its body, the cap's 2 round corners (kit::drawCap). */
        [[nodiscard]] coolsynth::controls::FocusOutline focusOutline() const override { return { getLocalBounds().toFloat(), 6.0f, false }; }

        std::function<void()> onClick;
        std::function<bool()> lit;   // the lens's state, read on a frame
        bool square = false;         // .cap2.sq: 8 each side instead of 11
        bool onTop = false;          // a top bar button (WP29): on the dark band, lettered in the top bar's ink
        /** Drawn in place of its lettering: 1 Undo's curved arrow, 2 Redo's (WP15, TODO 53); 0 none. Dim at 40 %, as a
            Free macro's knob, while it is not enabled (nothing to undo). */
        int arrow = 0;
        /** 0.10.0 (WP29's tab row): filled in the chosen tab's ink, lettered in its ground ("Macros ▴" while the strip is
            open); and its words centred in it, as the tab row's buttons letter them. */
        bool filled = false, centred = false;
        /** 0.10.1 (WP30's cap with o.sw): a switch, filled in the chosen tab's ink while lit, with a 10 px dot 9 in (a
            hollow ring off; filled on), its words from 25 in. Its section remakes its kept image when refresh() says
            the state moved. */
        bool switchDot = false;
        /** 0.10.1 (WP30's By room and By kind): filled in the chosen tab's ink while lit, its words centred; no lens. */
        bool fillWhenLit = false;
        /** 0.13.2 (D566): on a card or a box, the designer's small button's fill (kit::drawCap's `small`). */
        bool small = false;
        /** 0.35.1: a segment of a joined switch, square on the side joined to its neighbour (Grid | List). */
        bool joinLeft = false, joinRight = false;
        /** A switch cap's width for `words` (WP30's capW(label, true)): the words, 34 more. */
        [[nodiscard]] static float switchWidth(const juce::String& words) { return std::ceil(widthOf(measureCap(), words) + 34.0f); }
        /** A plain cap's width for `words` (WP30's capW(label)): the words, 24 more. */
        [[nodiscard]] static float plainWidth(const juce::String& words) { return std::ceil(widthOf(measureCap(), words) + 24.0f); }
        /** The width the tab row's buttons take for `words` (the drawing's tw + 28): the words, a ▾ or ▴ after them, and
            14 each side. */
        [[nodiscard]] static float roomyWidth(const juce::String& words)
        {
            const auto plain = words.dropLastCharacters(2);
            return std::ceil(widthOf(measureCap(), plain + " ") + 0.5f * 10.0f) + 28.0f;
        }
        /** The cap's lettering before 0.13.0 (D560), only to measure the widths above: the new lettering changes no size. */
        [[nodiscard]] static juce::Font measureCap() { return type::capRoom(); }

        /** What it is to a screen reader (WP12): a button; a switch, checked while lit; a fold (the lid), expanded while
            lit; a choice of a radio group, checked while lit. */
        enum class Kind { button, toggle, fold, radio };
        Kind kind = Kind::button;
        /** Its name to a screen reader where its lettering is a glyph or carries one ("‹": "Previous sound"). */
        void speakAs(const juce::String& name)
        {
            spoken = name;
            setTitle(name);
        }

        /** As the mouse clicks it. */
        void click() override
        {
            if (onClick)
                onClick();
            refresh();
        }

        /** True when the lens changed; repaints it then. */
        bool refresh()
        {
            const bool now = lit && lit();
            if (now == shownLit)
                return false;
            shownLit = now;
            repaints.ask(*this);
            return true;
        }

        [[nodiscard]] bool isLit() const noexcept { return shownLit; }
        [[nodiscard]] const juce::String& text() const noexcept { return label; }
        /** New lettering (the lid's two states); its section makes its kept image again. */
        void setText(const juce::String& text)
        {
            label = text;
            if (spoken.isEmpty())
                setTitle(text);
        }
        [[nodiscard]] bool hasLens() const noexcept { return lens; }

        /** Its still part, into its section's image, at its place there. */
        void paintStill(juce::Graphics& g, juce::Rectangle<float> area) const
        {
            // WP29: the top bar's buttons on its dark band in both looks, the others in the button's colour
            const bool fill = filled || ((switchDot || fillWhenLit) && shownLit);
            if (onTop)
                kit::drawTopCap(g, skin, area);
            else if (joinLeft || joinRight)
            {
                // 0.35.1: a segment of a joined switch (the title bar's form): its outer corners round only, its
                // group's shadow drawn by its section under it; lit, filled in ink
                const auto& p = skin.colours;
                kit::noteDrawn("cap", area);
                const auto shape = [&](juce::Rectangle<float> r, float corner)
                {
                    juce::Path path;
                    path.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner, ! joinLeft, ! joinRight, ! joinLeft, ! joinRight);
                    return path;
                };
                g.setColour(fill ? p.tabOn : p.capTop);
                g.fillPath(shape(area, 6.0f));
                if (! fill && ! p.buttonEdge.isTransparent())
                {
                    g.setColour(p.buttonEdge);
                    g.strokePath(shape(area.reduced(0.5f), 5.5f), juce::PathStrokeType(1.0f));
                }
            }
            else
                kit::drawCap(g, skin, area, fill, small);
            const auto ink = onTop ? skin.colours.topInk : fill ? skin.colours.tabOnInk : skin.colours.capInk;
            // 0.13.0 (D560): the cap keeps the size the old lettering measured; words wider than that room are centred in
            // it, so both sides keep the same padding
            const auto balanced = [&area](float x, float contentWidth, float before = 0.0f)
            {
                const float left = x - area.getX() - before, right = area.getRight() - x - contentWidth;
                return right < left ? x - 0.5f * (left - right) : x;
            };
            if (switchDot)
            {
                // the dot: 10 across, 9 in, its ring 1.5 wide (on: the tab's ink, filled in the LFOs' colour, on Ice in
                // the tab's ink; off: the dim ink, hollow); the words 25 in (the drawing's inset of Ice's 1 px edge kept)
                const auto& p = skin.colours;
                // never nearer an edge than 5: a longer name drawn smaller
                const auto font = fittedTo(type::cap(), label, area.getWidth() - 10.0f - 16.0f);
                const float dotX = balanced(area.getX() + 9.0f, 16.0f + widthOf(font, label));
                const juce::Rectangle<float> dotArea { dotX, area.getCentreY() - 5.0f, 10.0f, 10.0f };
                kit::noteDrawn("dot", dotArea, shownLit ? "on" : "off");
                if (shownLit)
                {
                    g.setColour(p.labelTabs ? p.tabOnInk : p.arp);
                    g.fillEllipse(dotArea);
                }
                g.setColour(shownLit ? p.tabOnInk : p.dim);
                g.drawEllipse(dotArea.reduced(0.75f), 1.5f);
                letterCaps(g, font, ink, label, dotX + 16.0f, area.getCentreY());
                return;
            }
            if (fillWhenLit)
            {
                letterCaps(g, type::cap(), ink, label, area.getX(), area.getCentreY(), area.getWidth(), juce::Justification::centred);
                return;
            }
            if (arrow != 0)
            {
                undoArrow(g, ink.withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f), area.getCentre(), arrow == 2);
                return;
            }
            const auto font = large ? type::capBig() : type::cap();
            float x = area.getX() + 1.0f + padding() + (lens ? 14.0f : 0.0f);
            auto words = label; // sentence case (WP29)
            const bool down = words.endsWith(juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe")));
            const bool up = words.endsWith(juce::String(juce::CharPointer_UTF8(" \xe2\x96\xb4")));
            if (down || up)
                words = words.dropLastCharacters(2);
            const float em = large ? 11.5f : 10.0f;
            if (centred) // the words and the triangle after them on the button's middle
                x = area.getCentreX() - (widthOf(font, words + ((down || up) ? juce::String(" ") : juce::String())) + ((down || up) ? 0.5f * em : 0.0f)) * 0.5f;
            else
                x = balanced(x, widthOf(font, words + ((down || up) ? juce::String(" ") : juce::String())) + ((down || up) ? 0.5f * em : 0.0f), lens ? 14.0f : 0.0f);
            letterCaps(g, font, ink, words, x, area.getCentreY()); // the capitals on the cap's middle (D406)
            const juce::Point<float> arrowAt { x + widthOf(font, words + " ") + 0.3f * em, area.getCentreY() };
            if (down) // "Open the lid ▾"
                triangle(g, ink, arrowAt, em, true);
            else if (up) // "Close the lid ▴"
                triangleUp(g, ink, arrowAt, em);
        }

        void paint(juce::Graphics& g) override
        {
            if (lens)
                kit::drawLens(g, skin, lensCentre(), shownLit, onTop && skin.colours.labelTabs ? std::optional<juce::Colour>(skin.colours.topInk) : std::nullopt);
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            const auto press = [this] { click(); };
            const auto on = [this] { return lit && lit(); };
            switch (kind)
            {
                case Kind::toggle: return focus::switchHandler(*this, on, press);
                case Kind::fold:   return focus::foldHandler(*this, on, press);
                case Kind::radio:  return focus::radioHandler(*this, on, press);
                case Kind::button: break;
            }
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, press));
        }

    private:
        juce::String spoken;
        /** .cap2: 11 each side; .sq 8; .big 16 */
        float padding() const { return large ? 16.0f : (square ? 8.0f : 11.0f); }
        juce::Point<float> lensCentre() const { return { 1.0f + padding() + 3.5f, static_cast<float>(getHeight()) * 0.5f }; }

        const kit::Skin& skin;
        Repaints& repaints;
        juce::String label;
        bool lens, large, shownLit = false;
    };

    /** Text that changes (the sound's name, the tempo, the load): read on a frame, repainted only when it changed. */
    class Readout final : public juce::Component, public Clickable
    {
    public:
        Readout(Repaints& r, std::function<juce::String()> read, std::function<void(juce::Graphics&, const juce::String&)> draw)
            : repaints(r), source(std::move(read)), painter(std::move(draw))
        {
            setInterceptsMouseClicks(false, false);
            setMouseClickGrabsKeyboardFocus(false);
        }

        /** Its words on the hint line, read with its text (WP11); with them the mouse finds it. */
        void setHint(std::function<juce::String()> words)
        {
            hint = std::move(words);
            setInterceptsMouseClicks(hint != nullptr, false);
            setHelpText(hint ? hint() : juce::String());
        }

        /** What a click does (D399: the load opens Preferences); none by default. */
        void setOnClick(std::function<void()> action)
        {
            onClick = std::move(action);
            setMouseCursor(onClick ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            setWantsKeyboardFocus(onClick != nullptr); // WP12: one that clicks is a button on the keys too
        }

        void click() override
        {
            if (onClick)
                onClick();
        }

        bool keyPressed(const juce::KeyPress& key) override
        {
            if (onClick == nullptr || ! focus::isPressKey(key))
                return false;
            click();
            return true;
        }
        /** False for a read-out that only shows (the MCP's click says so). */
        [[nodiscard]] bool clickable() const noexcept { return onClick != nullptr; }

        void mouseUp(const juce::MouseEvent& e) override
        {
            if (onClick && ! e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
                click();
        }

        bool refresh()
        {
            auto now = source ? source() : juce::String();
            if (now == shown)
                return false;
            shown = std::move(now);
            setTitle(titleOf ? titleOf(shown) : shown);
            if (hint)
                setHelpText(hint());
            repaints.ask(*this);
            return true;
        }

        [[nodiscard]] const juce::String& text() const noexcept { return shown; }
        /** Its name to a screen reader from its text (WP12: the sound's name as "Sound: Supersaw"); its text by default. */
        std::function<juce::String(const juce::String&)> titleOf;

        void paint(juce::Graphics& g) override
        {
            if (painter)
                painter(g, shown);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            if (onClick)
                return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button,
                                                                    juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] { click(); }));
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
        }

    private:
        Repaints& repaints;
        std::function<juce::String()> source, hint;
        std::function<void()> onClick;
        std::function<void(juce::Graphics&, const juce::String&)> painter;
        juce::String shown { "\x01" }; // never a real text: the first refresh paints
    };

    /** Words a plate paints in its kept image, as a screen reader's text element (WP12, TODO 56): the guided setup's
        lines, "Name already in use", a box's question. It paints nothing, takes no click and no key; its title is the
        words, and it shows while it has words. */
    class TextLine final : public juce::Component
    {
    public:
        TextLine()
        {
            setInterceptsMouseClicks(false, false);
            setVisible(false);
        }

        /** New words, told to a screen reader when they changed; empty hides it. */
        void say(const juce::String& words)
        {
            setVisible(words.isNotEmpty());
            if (words == getTitle())
                return;
            setTitle(words);
            if (auto* h = getAccessibilityHandler())
                h->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
        }
    };

    /** A row of a dialog as a screen reader's named group (WP12, TODO 56: Preferences' and the controller card's
        rows): its parts are its children; it takes no click itself and does not stop Tab. */
    class RowGroup final : public juce::Component
    {
    public:
        RowGroup()
        {
            setInterceptsMouseClicks(false, true);
            setFocusContainerType(FocusContainerType::focusContainer);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
        }
    };

    /** A section of the board: opaque, with one kept image of everything still, made again when its layout, the
        skin or the pixel scale changes (while the window is resized the old one is stretched, and made anew 120 ms
        after the last change). Its controls paint only what moves, over the copy of their rectangle. */
    class Section : public juce::Component
    {
    public:
        struct Context
        {
            const kit::Skin& skin;
            Repaints& repaints;
            std::function<juce::Rectangle<float>()> boardArea; // the whole board, for the frame's grain and edge
            std::function<bool()> resizing;
        };

        explicit Section(Context c) : context(std::move(c))
        {
            setOpaque(true);
            setMouseClickGrabsKeyboardFocus(false); // a click on its ground: see Board::mouseDown
        }

        /** A region to a screen reader (WP12): a group named `name` holding its controls; Tab is not stopped by it. A
            section never named is left out, its controls heard in its parent's group. */
        void nameRegion(const juce::String& name)
        {
            setTitle(name);
            setFocusContainerType(FocusContainerType::focusContainer);
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
        {
            if (getTitle().isEmpty())
                return createIgnoredAccessibilityHandler(*this);
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
        }

        /** Draws everything still, in this section's own coordinates. */
        virtual void paintStill(juce::Graphics&) = 0;
        /** The structure epoch moved: compare what it would show with what it shows; remake only on a difference. */
        virtual void lookAgain() {}
        /** The parameter epoch moved: read the values of the controls in view. */
        virtual void readValues() {}
        /** Every frame, cheap: read-outs that change on their own (the load, the tempo). */
        virtual void poll() {}

        /** The kept image is made again at the next paint. */
        void remake()
        {
            kept.clear();
            context.repaints.ask(*this);
        }

        /** Only the layout changed (WP08: the effects row's cards changing size): the kept image of this layout is shown,
            drawn the first time and kept, beside those of the layouts before it; `layout` names everything the still
            picture depends on but what remake() clears. The same picture as made anew, pixel for pixel: it is the
            same image. */
        void showLayout(const juce::String& layout, int layoutsKept)
        {
            kept.keepAtMost(layoutsKept);
            stillKey = layout;
            context.repaints.ask(*this);
        }
        [[nodiscard]] int keptCount() const noexcept { return kept.count(); }
        /** The pixels its kept images hold (four bytes each). */
        [[nodiscard]] std::int64_t keptPixels() const { return kept.pixels(); }
        /** Tests: its kept images count as lost on the graphics card at their next use (D577). */
        void loseKeptForTesting() { kept.loseAllForTesting(); }

        /** D577: only `part` (its own coordinates) of the still picture changed, and nothing outside it (the Matrix list's
            scroll): that part of the kept image is drawn again in place and repainted, the same pixels as remake() gives.
            False when no kept image is there to draw into; the caller remakes then. */
        bool redrawPart(juce::Rectangle<int> part)
        {
            if (keptScale <= 0.0f || getWidth() <= 0 || getHeight() <= 0)
                return false;
            if (! kept.redrawPart(getLocalBounds().toFloat(), stillKey, keptScale, [this](juce::Graphics& c, juce::Rectangle<float>) { paintStill(c); }, keptOpaque(),
                                  part.toFloat()))
                return false;
            context.repaints.askArea(*this, part);
            return true;
        }

        /** The scale its kept image was made at, 0 before its first paint. */
        [[nodiscard]] float scaleKept() const noexcept { return keptScale; }

        /** Its kept image made now at `physical` pixels a unit, as its next paint at that scale would make it: the lid's
            sections before the window grows, so the first frame at the new size only copies pictures. True when one
            was drawn. */
        bool prepare(float physical)
        {
            if (physical <= 0.0f || getWidth() <= 0 || getHeight() <= 0)
                return false;
            followScale(physical, false);
            return kept.make(getLocalBounds().toFloat(), stillKey, keptScale, [this](juce::Graphics& c, juce::Rectangle<float>) { paintStill(c); }, keptOpaque());
        }

        void paint(juce::Graphics& g) override
        {
            context.repaints.arrived();
            const float physical = g.getInternalContext().getPhysicalPixelScaleFactor();
            followScale(physical, context.resizing && context.resizing());
            const bool opaque = keptOpaque();
            const auto mine = getBounds().toFloat();
            // On whole pixels of the screen (WP06): a section whose place falls between two (a rack's row at 46 below
            // the editor, 80.5 pixels at 175 %) would have its image resampled, blurred and three times as slow; the
            // image moves by less than half a pixel instead
            const auto fraction = [physical](float at) { return (at * physical - std::round(at * physical)) / physical; };
            const auto area = getLocalBounds().toFloat().translated(-fraction(mine.getX()), -fraction(mine.getY()));
            // what other opaque sections lie over (WP06: the rack's rows over the editor) is not drawn twice
            for (const auto& r : covered)
                g.excludeClipRegion(r);
            kept.draw(g, area, stillKey, keptScale, [this](juce::Graphics& c, juce::Rectangle<float>) { paintStill(c); }, opaque);
        }

        /** The board's grained panel and its edge, as much of it as lies under this section. */
        void paintPanel(juce::Graphics& g) const
        {
            kit::drawPanel(g, context.skin, context.boardArea().translated(static_cast<float>(-getX()), static_cast<float>(-getY())));
        }

        /** The board's top left in this section's pixels: where the designer's grain starts its tiles (0.13.0). */
        juce::Point<float> boardOrigin() const
        {
            return context.boardArea().getPosition().translated(static_cast<float>(-getX()), static_cast<float>(-getY()));
        }

        /** A lane's ground in `colour` with the grain over it (0.13.0, D560). */
        void paintLane(juce::Graphics& g, juce::Rectangle<float> area, float corner, juce::Colour colour) const
        {
            kit::drawLaneGround(g, context.skin, area, corner, colour, boardOrigin());
        }

        /** A section's 1 px bottom line in --line, as the drawing's .tb and .sec have. */
        void paintRule(juce::Graphics& g, float y) const
        {
            g.setColour(context.skin.colours.line);
            g.fillRect(1.0f, y, static_cast<float>(getWidth()) - 2.0f, 1.0f);
        }

        const kit::Skin& skin() const noexcept { return context.skin; }
        Repaints& repaints() noexcept { return context.repaints; }

        /** Areas, in its own coordinates, that opaque sections lying over it cover: left out of its paint (WP06). */
        juce::RectangleList<int> covered;

    protected:
        /** A section that floats over others with a shadow (WP06: an unfolded card, a knob's box): not opaque, and its
            kept image keeps its alpha. */
        void makeSeeThrough()
        {
            seeThrough = true;
            setOpaque(false);
        }

        Context context;

    private:
        /** The scale the kept image is made at: `physical` unless the window is being resized (the old one stretched);
            one within a hair of the kept scale is the same (the scale worked out before a resize and the renderer's
            own differ in the last bits; the images' keys round to 3 places). */
        void followScale(float physical, bool resizingNow)
        {
            const bool same = std::abs(physical - keptScale) < 0.0005f;
            if (keptScale <= 0.0f || (! same && ! resizingNow))
            {
                if (keptScale > 0.0f && ! same)
                    kept.clear();
                keptScale = physical;
            }
        }

        /** A section clear of the frame's round corners covers all of its image: kept without alpha, copied, not
            blended (WP05: the Matrix, twice the Play strip's height, cost a third more than its budget blended). */
        [[nodiscard]] bool keptOpaque() const
        {
            const auto board = context.boardArea();
            const auto mine = getBounds().toFloat();
            return ! seeThrough && mine.getY() >= board.getY() + 12.0f && mine.getBottom() <= board.getBottom() - 12.0f;
        }

        bool seeThrough = false;
        juce::String stillKey { "still" };
        kit::KeptImages kept;
        float keptScale = 0.0f;
    };
}
