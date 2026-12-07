#include "plugin/panel/Drag.h"

#include <cmath>

namespace coolsynth::panel
{
    namespace
    {
        // .sk-etched .chip span: the chip's own lettering, uppercase, in the lettering's ink
        juce::Font copyFont() { return kit::cssFont(kit::Face::labelBold, 10.0f, 0.08f); }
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
        return std::max(copyMinWidth, std::ceil(kit::shapedWidth(copyFont(), name.toUpperCase()) + 2.0f * copyPad));
    }

    juce::Rectangle<float> DragLayer::copyArea() const
    {
        return { at.x + copyRight, at.y + copyDown, copyWidthFor(words), copyHeight };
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
        shown = false;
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
            kit::wordInk(g, p.ink);
            // .chip.ghost span: bottom 6, as the chip's name sits 6 over its foot
            kit::shapedText(g, words.toUpperCase(), juce::Rectangle<float>(copy.getX() + 1.0f, copy.getBottom() - 11.0f - 20.0f, copy.getWidth() - 2.0f, 40.0f),
                            juce::Justification::centred, false);
            kit::noteDrawn("text", copy, words.toUpperCase());
        }
    }
}
