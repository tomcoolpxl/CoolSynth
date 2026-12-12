#include "plugin/panel/Drag.h"

#include <cmath>

namespace coolsynth::panel
{
    namespace
    {
        // .sk-etched .chip span: the chip's own lettering, uppercase, in the lettering's ink
        juce::Font copyFont() { return kit::cssFont(kit::Face::labelBold, 10.0f, 0.0f); }
        // the name's room in the copy: its 1 px edge and 4 each side (a name is never cut, D427)
        constexpr float copyPad = 5.0f;
        // the kit's ring: 2.6 wide, round ends, over the knob's travel of 270 degrees from -135
        constexpr float ringWidth = 2.6f;
        constexpr float shadowBelow = 12.0f; // the floating shadow's 11 under the plate, and its round edge
    }

    DragLayer::DragLayer(const kit::Skin& s, Repaints& r) : skin(s), repaints(r)
    {
        setInterceptsMouseClicks(false, false);
        setOpaque(false);
        addChildComponent(copySpot);
        addChildComponent(lineSpot);
        copySpot.setInterceptsMouseClicks(false, false);
        lineSpot.setInterceptsMouseClicks(false, false);
    }

    float DragLayer::copyWidthFor(const juce::String& name)
    {
        return std::max(copyMinWidth, std::ceil(kit::shapedWidth(copyFont(), name) + 2.0f * copyPad));
    }

    namespace
    {
        // A card held by its head (WP29, the drawing's state "drag"): a plate 150 wide and 26 high, the grip at 6, the
        // card's name at 22 in the card name's lettering
        juce::Font cardNameFont() { return kit::cssFont(kit::Face::labelBold, 12.0f, 0.0f); }
        juce::Font gripFont() { return kit::cssFont(kit::Face::labelBold, 10.0f, 0.0f); }
        constexpr float ghostWidth = 150.0f, ghostHeight = 26.0f, ghostNameX = 22.0f;
        const juce::String grip(juce::CharPointer_UTF8("\xe2\x9c\xa5"));
    }

    juce::Rectangle<float> DragLayer::copyArea() const
    {
        if (cardMode)
            return { at.x + copyRight, at.y + copyDown, std::max(ghostWidth, std::ceil(ghostNameX + kit::shapedWidth(cardNameFont(), words) + 10.0f)), ghostHeight };
        return { at.x + copyRight, at.y + copyDown, copyWidthFor(words), copyHeight };
    }

    juce::Rectangle<int> DragLayer::swapRegion() const
    {
        if (! swapArea.has_value())
            return {};
        return swapArea->expanded(4.0f).getSmallestIntegerContainer();
    }

    void DragLayer::startCard(const juce::String& name, juce::Colour nameColour, juce::Point<float> start, juce::Rectangle<float> held, juce::Colour ground)
    {
        if (shown)
            stop();
        cardMode = true;
        words = name;
        colour = nameColour;
        from = at = start;
        heldArea = held;
        heldGround = ground;
        swapArea.reset();
        lit.clear();
        shown = true;
        placeSpots();
        repaints.askArea(*this, held.expanded(1.0f).getSmallestIntegerContainer());
        repaints.askArea(*this, movingArea());
    }

    void DragLayer::setSwapTarget(std::optional<juce::Rectangle<float>> target)
    {
        if (target == swapArea)
            return;
        if (swapArea.has_value())
            repaints.askArea(*this, swapRegion());
        swapArea = target;
        if (swapArea.has_value())
            repaints.askArea(*this, swapRegion());
    }

    juce::Rectangle<float> DragLayer::lineArea() const
    {
        return juce::Rectangle<float>(from, at).expanded(dotAcross * 0.5f);
    }

    juce::Rectangle<int> DragLayer::movingArea() const
    {
        const auto copy = copyArea();
        return copy.withHeight(copy.getHeight() + shadowBelow).getUnion(lineArea()).expanded(1.0f).getSmallestIntegerContainer();
    }

    juce::RectangleList<int> DragLayer::litRegion() const
    {
        juce::RectangleList<int> all;
        for (const auto& l : lit)
            all.add(l.area.expanded(ringWidth).getSmallestIntegerContainer());
        return all;
    }

    void DragLayer::placeSpots()
    {
        copySpot.setBounds(copyArea().getSmallestIntegerContainer());
        lineSpot.setBounds(lineArea().getSmallestIntegerContainer());
        copySpot.setVisible(shown);
        lineSpot.setVisible(shown);
    }

    void DragLayer::start(const juce::String& name, juce::Colour c, juce::Point<float> start, std::vector<Lit> parts)
    {
        if (shown)
            stop();
        cardMode = false;
        swapArea.reset();
        words = name;
        colour = c;
        from = at = start;
        lit = std::move(parts);
        shown = true;
        placeSpots();
        askLit();
        repaints.askArea(*this, movingArea());
    }

    void DragLayer::outline(juce::Colour c, std::vector<Lit> parts)
    {
        const auto same = [](const std::vector<Lit>& a, const std::vector<Lit>& b) {
            if (a.size() != b.size())
                return false;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (a[i].kind != b[i].kind || a[i].area != b[i].area)
                    return false;
            return true;
        };
        if (c == outlinedColour && same(parts, outlined))
            return;
        // the old parts and the new, each on its own, as the drag's lit parts
        for (const auto& l : outlined)
            repaints.askArea(*this, l.area.expanded(ringWidth).getSmallestIntegerContainer());
        outlined = std::move(parts);
        outlinedColour = c;
        for (const auto& l : outlined)
            repaints.askArea(*this, l.area.expanded(ringWidth).getSmallestIntegerContainer());
    }

    void DragLayer::drawParts(juce::Graphics& g, const std::vector<Lit>& parts, const char* note) const
    {
        const auto clip = g.getClipBounds().toFloat();
        for (const auto& l : parts)
        {
            if (! clip.intersects(l.area.expanded(ringWidth)))
                continue;
            switch (l.kind)
            {
                case Lit::Kind::ring:
                {
                    const auto c = l.area.getCentre();
                    const float r = l.area.getWidth() * 0.5f;
                    juce::Path arc;
                    arc.addCentredArc(c.x, c.y, r, r, 0.0f, juce::degreesToRadians(-135.0f), juce::degreesToRadians(135.0f), true);
                    g.strokePath(arc, juce::PathStrokeType(ringWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    kit::noteDrawn("ring", l.area, note);
                    break;
                }
                case Lit::Kind::bar:
                    g.drawRoundedRectangle(l.area.reduced(0.5f), 2.5f, 1.0f); // the bar's own edge, 3 round
                    kit::noteDrawn("bar", l.area, note);
                    break;
                case Lit::Kind::card:
                    g.drawRoundedRectangle(l.area.reduced(0.5f), 5.5f, 1.0f); // the card's own edge, 6 round
                    kit::noteDrawn("plate", l.area, note);
                    break;
            }
        }
    }

    void DragLayer::askLit()
    {
        // each lit part on its own: their union would be most of the rack
        for (const auto& l : lit)
            repaints.askArea(*this, l.area.expanded(ringWidth).getSmallestIntegerContainer());
    }

    void DragLayer::setLit(std::vector<Lit> parts)
    {
        if (! shown)
            return;
        const auto same = [&]
        {
            if (parts.size() != lit.size())
                return false;
            for (std::size_t i = 0; i < parts.size(); ++i)
                if (parts[i].kind != lit[i].kind || parts[i].area != lit[i].area)
                    return false;
            return true;
        };
        if (same())
            return;
        askLit();
        lit = std::move(parts);
        askLit();
    }

    void DragLayer::moveTo(juce::Point<float> tip)
    {
        if (! shown || tip == at)
            return;
        const auto before = movingArea();
        at = tip;
        placeSpots();
        // the old and the new place, as one area when they overlap, else each its own
        const auto now = movingArea();
        if (before.intersects(now))
            repaints.askArea(*this, before.getUnion(now));
        else
        {
            repaints.askArea(*this, before);
            repaints.askArea(*this, now);
        }
    }

    void DragLayer::stop()
    {
        if (! shown)
            return;
        const auto moving = movingArea();
        askLit();
        if (cardMode)
        {
            repaints.askArea(*this, heldArea.expanded(1.0f).getSmallestIntegerContainer());
            if (swapArea.has_value())
                repaints.askArea(*this, swapRegion());
        }
        shown = false;
        cardMode = false;
        swapArea.reset();
        lit.clear();
        placeSpots();
        repaints.askArea(*this, moving);
    }

    void DragLayer::paint(juce::Graphics& g)
    {
        if (! shown)
        {
            // what a hovered source moves (WP15 E14): drawn as the drag lights, in the source's colour
            if (! outlined.empty())
            {
                g.setColour(outlinedColour);
                drawParts(g, outlined, "outline");
            }
            return;
        }
        const auto& p = skin.colours;
        const auto clip = g.getClipBounds().toFloat();
        if (cardMode)
        {
            // WP29's drag to swap (the drawing's state "drag"): the held card dimmed to 40 % under its lane's ground,
            // the target in the ink frame (2 wide, 3 outside its plate, 8 round) with the "Swap" tag in ink, the card
            // name's colour on it; a dim dotted line from the held card's head to the tip; the small plate under the tip
            if (clip.intersects(heldArea))
            {
                g.setColour(heldGround.withAlpha(0.6f));
                g.fillRoundedRectangle(heldArea, 6.0f);
                kit::noteDrawn("held", heldArea);
            }
            if (swapArea.has_value() && clip.intersects(swapArea->expanded(4.0f)))
            {
                g.setColour(p.ink);
                g.drawRoundedRectangle(swapArea->expanded(2.0f), 8.0f, 2.0f);
                kit::noteDrawn("outline", swapArea->expanded(3.0f));
                const auto tag = swapTagArea(*swapArea);
                g.fillRoundedRectangle(tag, 3.0f);
                g.setFont(kit::tagFont());
                kit::wordInk(g, p.plate);
                kit::shapedText(g, "Swap", tag, juce::Justification::centred, false);
                kit::noteDrawn("tag", tag, "Swap");
            }
            const float length = from.getDistanceFrom(at);
            if (length > 0.5f && clip.intersects(lineArea()))
            {
                g.setColour(p.dim);
                const auto step = (at - from) / length;
                for (float d = 0.0f; d <= length + 0.01f; d += dotStep)
                {
                    const auto dot = from + step * d;
                    g.fillEllipse(dot.x - dotAcross * 0.5f, dot.y - dotAcross * 0.5f, dotAcross, dotAcross);
                }
            }
            const auto ghost = copyArea();
            if (clip.intersects(ghost.withHeight(ghost.getHeight() + shadowBelow)))
            {
                kit::drawFloatShadow(g, skin, ghost, 6.0f);
                g.setColour(p.plate.withAlpha(0.92f));
                g.fillRoundedRectangle(ghost, 6.0f);
                g.setColour(p.hair);
                g.drawRoundedRectangle(ghost.reduced(0.5f), 5.5f, 1.0f);
                g.setFont(gripFont());
                kit::wordInk(g, p.dim);
                kit::shapedText(g, grip, juce::Rectangle<float>(ghost.getX() + 6.0f, ghost.getY() + 6.0f, 12.0f, 14.0f), juce::Justification::centred, false);
                g.setFont(cardNameFont());
                kit::wordInk(g, colour);
                kit::shapedText(g, words, juce::Rectangle<float>(ghost.getX() + ghostNameX, ghost.getY() + 6.0f, ghost.getWidth() - ghostNameX - 4.0f, 14.0f),
                                juce::Justification::centredLeft, false);
                kit::noteDrawn("text", ghost, words);
            }
            return;
        }
        // what lights (questions-6.html?q=2 way A): a full ring on the next track, a bar's whole edge, a very narrow
        // card's own 1 px border (D444 view 2, way C); nothing is dimmed
        g.setColour(colour);
        drawParts(g, lit, "lit");
        // the dotted line (questions-6.html?q=1 way A): round dots 2 across, 6 from middle to middle, from the chip's top
        // to the pointer's tip, in the source's colour
        const float length = from.getDistanceFrom(at);
        if (length > 0.5f && clip.intersects(lineArea()))
        {
            const auto step = (at - from) / length;
            for (float d = 0.0f; d <= length + 0.01f; d += dotStep)
            {
                const auto dot = from + step * d;
                g.fillEllipse(dot.x - dotAcross * 0.5f, dot.y - dotAcross * 0.5f, dotAcross, dotAcross);
            }
        }
        // the copy, over the line
        const auto copy = copyArea();
        if (clip.intersects(copy.withHeight(copy.getHeight() + shadowBelow)))
        {
            kit::drawChipCopy(g, skin, copy, colour);
            g.setFont(copyFont());
            kit::wordInk(g, p.wellInk); // the well's own ink: Ice's ink is dark, as dark as the well (0.11.0 bundle 4)
            // .chip.ghost span: bottom 6, as the chip's name sits 6 over its foot
            kit::shapedText(g, words, juce::Rectangle<float>(copy.getX() + 1.0f, copy.getBottom() - 11.0f - 20.0f, copy.getWidth() - 2.0f, 40.0f),
                            juce::Justification::centred, false);
            kit::noteDrawn("text", copy, words);
        }
    }
}
