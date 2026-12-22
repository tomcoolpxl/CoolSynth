#pragma once

#include <functional>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/panel/Parts.h"

/*
    A source dragged onto a knob (WP09: D389, D420, D427, D444), what floats over the board while it is on: the
    chip's copy under the pointer, the dotted line from the chip to the pointer's tip, and what lights for the source:
    a full ring outside a knob's own, a compact bar's edge, a very narrow card's outline. Laid over every section,
    taking no mouse; the rack runs the drag and tells it what to draw. Board coordinates. Message thread.
*/
namespace coolsynth::panel
{
    /** A press that becomes a drag after 5 px of movement (the two-faces mock-up); one that does not move stays a
        click (D420: a chip is still chosen by a click). For a chip and a macro's name. */
    struct PressDrag
    {
        std::function<void()> begin;
        std::function<void(const juce::MouseEvent&)> move, drop;
        static constexpr int threshold = 5;

        void down() { pressed = true; dragging = false; }
        /** True while it drags. */
        bool drag(const juce::MouseEvent& e)
        {
            if (! pressed)
                return false;
            if (! dragging && e.getDistanceFromDragStart() >= threshold)
            {
                dragging = true;
                if (begin)
                    begin();
            }
            if (dragging && move)
                move(e);
            return dragging;
        }
        /** True when the press was a drag (its drop done), false for a click. */
        bool up(const juce::MouseEvent& e)
        {
            const bool was = dragging;
            pressed = dragging = false;
            if (was && drop)
                drop(e);
            return was;
        }

    private:
        bool pressed = false, dragging = false;
    };

    /** The property a chip, a macro's name and the modulator row carry (WP15 E14): the source they stand for, which the
        board outlines what it moves for while the pointer or the keys rest on them. */
    inline juce::Identifier modSourceKey() { return "modSource"; }

    class DragLayer final : public juce::Component
    {
    public:
        DragLayer(const kit::Skin&, Repaints&);

        /** What lights for the dragged source (questions-6.html?q=2 way A). */
        struct Lit
        {
            enum class Kind { ring, bar, card };
            Kind kind = Kind::ring;
            juce::Rectangle<float> area;  // a bar's or a card's plate; a ring's circle (its track's middle)
        };

        /** The copy's words and colour, where the line starts (the middle of the chip's top, or of the macro's name),
            and what lights. */
        void start(const juce::String& name, juce::Colour colour, juce::Point<float> from, std::vector<Lit> lit);
        /** A card held by its head (0.35.0, the drawing loose-ends-2026-12-23 part 1): its place (`held`, its plate) an
            empty slot (the lane's `ground` and a dashed edge), the card itself (`lifted`, its picture) raised 8 with its
            shadow, following the pointer along the lane; without a picture a small plate with the grip and the name in
            `nameColour`. `line` the insertion line's colour (the lane's). */
        void startCard(const juce::String& name, juce::Colour nameColour, juce::Point<float> from, juce::Rectangle<float> held, juce::Colour ground,
                       juce::Image lifted = {}, juce::Colour line = {});
        /** The gap a drop goes into: the insertion line, 3 wide in the lane's colour; none clears it. */
        void setInsertion(std::optional<juce::Rectangle<float>> line);
        [[nodiscard]] bool holdsCard() const noexcept { return shown && cardMode; }
        [[nodiscard]] std::optional<juce::Rectangle<float>> insertionLine() const noexcept { return swapArea; }
        /** The lifted card's plate now: its place moved along with the pointer, 8 up. */
        [[nodiscard]] juce::Rectangle<float> liftedArea() const { return heldArea.translated(at.x - from.x, -liftedRaise); }
        static constexpr float liftedRaise = 8.0f;
        /** What lights, changed while the drag is on (0.11.0, WP34 q1 C: a free place's drag lights only the setting
            under the pointer). */
        void setLit(std::vector<Lit> parts);
        /** The pointer's tip moved. */
        void moveTo(juce::Point<float> tip);
        /** The drag is over: nothing floats or lights. */
        void stop();
        [[nodiscard]] bool on() const noexcept { return shown; }

        /** What a source moves, outlined in its colour (WP15 E14): a chip, the modulator row or a macro's name under the
            pointer, as the drag lights what could take it, the same parts; none clears it. Drawn while no drag is on. */
        void outline(juce::Colour colour, std::vector<Lit> parts);
        [[nodiscard]] const std::vector<Lit>& outlineParts() const noexcept { return outlined; }
        [[nodiscard]] juce::Colour outlineColour() const noexcept { return outlinedColour; }

        /** The copy (questions-2.html?q=1 way A): 22 high, 12 right of and 14 under the tip; 74 wide at least, wider to
            hold a longer name (D427). Its plate, without the shadow. */
        [[nodiscard]] juce::Rectangle<float> copyArea() const;
        /** The dotted line's dots' box, with the dots' radius. */
        [[nodiscard]] juce::Rectangle<float> lineArea() const;
        [[nodiscard]] const std::vector<Lit>& litParts() const noexcept { return lit; }
        /** What lights, each part with its ring's width around it: what the drag's start and end repaint. */
        [[nodiscard]] juce::RectangleList<int> litRegion() const;
        [[nodiscard]] juce::Point<float> tip() const noexcept { return at; }
        [[nodiscard]] juce::Point<float> lineStart() const noexcept { return from; }
        /** The copy's width for a name. */
        [[nodiscard]] static float copyWidthFor(const juce::String& name);

        /** The copy and the line as parts of their own, for the MCP's names and pictures (drag.copy, drag.line). */
        [[nodiscard]] juce::Component& copyPart() noexcept { return copySpot; }
        [[nodiscard]] juce::Component& linePart() noexcept { return lineSpot; }
        /** 0.35.0: the insertion line of a card drag as a part of its own (drag.insert); shown only with a line. */
        [[nodiscard]] juce::Component& insertPart() noexcept { return insertSpot; }

        void paint(juce::Graphics&) override;

        static constexpr float copyHeight = 22.0f, copyMinWidth = 74.0f, copyRight = 12.0f, copyDown = 14.0f;
        static constexpr float dotAcross = 2.0f, dotStep = 6.0f; // the page's stroke 2, round caps, dashes "0 6"

    private:
        /** Everything the drag draws now, with the copy's shadow: what a move repaints. */
        [[nodiscard]] juce::Rectangle<int> movingArea() const;
        void askLit();
        void placeSpots();
        void drawParts(juce::Graphics&, const std::vector<Lit>&, const char* note) const;

        const kit::Skin& skin;
        Repaints& repaints;
        bool shown = false;
        juce::String words;
        juce::Colour colour;
        juce::Point<float> from, at;
        std::vector<Lit> lit;
        std::vector<Lit> outlined;
        juce::Colour outlinedColour;
        bool cardMode = false;
        juce::Rectangle<float> heldArea;
        juce::Colour heldGround;
        juce::Image liftedPicture;
        juce::Colour lineColour;
        std::optional<juce::Rectangle<float>> swapArea; // 0.35.0: the insertion line
        [[nodiscard]] juce::Rectangle<int> swapRegion() const;
        juce::Component copySpot, lineSpot, insertSpot;
    };
}
