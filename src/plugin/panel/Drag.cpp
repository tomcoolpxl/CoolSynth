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
        addChildComponent(insertSpot);
        copySpot.setInterceptsMouseClicks(false, false);
        lineSpot.setInterceptsMouseClicks(false, false);
        insertSpot.setInterceptsMouseClicks(false, false);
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
        if (cardMode && liftedPicture.isValid())
            return liftedArea(); // 0.35.0: the card itself, lifted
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

    void DragLayer::startCard(const juce::String& name, juce::Colour nameColour, juce::Point<float> start, juce::Rectangle<float> held, juce::Colour ground,
                              juce::Image lifted, juce::Colour line)
    {
        if (shown)
            stop();
        cardMode = true;
        words = name;
        colour = nameColour;
        from = at = start;
        heldArea = held;
        heldGround = ground;
        liftedPicture = lifted;
        lineColour = line;
        swapArea.reset();
        lit.clear();
        shown = true;
        placeSpots();
        repaints.askArea(*this, held.expanded(1.0f).getSmallestIntegerContainer());
        repaints.askArea(*this, movingArea());
    }

    void DragLayer::setInsertion(std::optional<juce::Rectangle<float>> target)
    {
        if (target == swapArea)
            return;
        if (swapArea.has_value())
            repaints.askArea(*this, swapRegion());
        swapArea = target;
        if (swapArea.has_value())
            repaints.askArea(*this, swapRegion());
        placeSpots();
    }

    juce::Rectangle<float> DragLayer::lineArea() const
    {
        return juce::Rectangle<float>(from, at).expanded(dotAcross * 0.5f);
    }

    juce::Rectangle<int> DragLayer::movingArea() const
    {
        const auto copy = copyArea();
        if (cardMode && liftedPicture.isValid()) // 0.35.0: the lifted card and its shadow all round
            return copy.expanded(16.0f).withHeight(copy.getHeight() + 32.0f + shadowBelow).getSmallestIntegerContainer();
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
        if (swapArea.has_value())
            insertSpot.setBounds(swapArea->getSmallestIntegerContainer());
        insertSpot.setVisible(shown && swapArea.has_value());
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
        liftedPicture = {};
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
            // 0.35.0 (the drawing loose-ends-2026-12-23, part 1): the card's place an empty slot (the lane's ground, a
            // dashed edge 1.5 wide in the ink at 45 %), the insertion line (3 wide, 2 round, in the lane's colour) in the
            // gap a drop goes into, and the card itself lifted 8 with the float shadow, following the pointer
            if (clip.intersects(heldArea.expanded(1.0f)))
            {
                g.setColour(heldGround);
                g.fillRoundedRectangle(heldArea, 6.0f);
                juce::Path edge, dashed;
                edge.addRoundedRectangle(heldArea.reduced(0.75f), 5.25f);
                const float dashes[] { 4.0f, 3.0f };
                juce::PathStrokeType(1.5f).createDashedStroke(dashed, edge, dashes, 2);
                g.setColour(p.ink.withAlpha(0.45f));
                g.fillPath(dashed);
                kit::noteDrawn("held", heldArea, "empty slot");
            }
            const auto paintLine = [&]
            {
                if (swapArea.has_value() && clip.intersects(swapArea->expanded(4.0f)))
                {
                    g.setColour(lineColour);
                    g.fillRoundedRectangle(*swapArea, 1.5f);
                    kit::noteDrawn("rule", *swapArea, "insertion line");
                }
            };
            if (liftedPicture.isValid())
            {
                const auto lifted = liftedArea();
                if (clip.intersects(lifted.expanded(16.0f).withHeight(lifted.getHeight() + 32.0f + shadowBelow)))
                {
                    kit::drawFloatShadow(g, skin, lifted, 6.0f);
                    juce::Graphics::ScopedSaveState s(g);
                    juce::Path round;
                    round.addRoundedRectangle(lifted, 6.0f);
                    g.reduceClipRegion(round);
                    g.setOpacity(1.0f); // the image whole, not at the last colour's alpha
                    g.drawImage(liftedPicture, lifted, juce::RectanglePlacement::stretchToFit);
                    kit::noteDrawn("plate", lifted, "lifted card");
                }
                paintLine(); // over the lifted card: the gap stays in view
                return;
            }
            paintLine();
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
