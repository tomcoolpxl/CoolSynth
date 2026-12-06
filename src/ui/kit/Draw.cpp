#include "ui/kit/Draw.h"

#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

#include <cmath>

namespace coolsynth::kit
{
    namespace
    {
        const juce::Colour black = juce::Colours::black, white = juce::Colours::white;

        juce::Path rounded(juce::Rectangle<float> r, float corner)
        {
            juce::Path p;
            p.addRoundedRectangle(r, std::max(0.0f, corner));
            return p;
        }

        /** A CSS inset box-shadow 0 `depth` 0: the part of the box the box moved down does not cover, inside it. */
        void insetTop(juce::Graphics& g, juce::Rectangle<float> box, float corner, float depth, juce::Colour c)
        {
            juce::Path p = rounded(box, corner);
            p.setUsingNonZeroWinding(false);
            p.addRoundedRectangle(box.translated(0.0f, depth), corner);
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(rounded(box, corner));
            g.setColour(c);
            g.fillPath(p);
        }

        /** A CSS inset box-shadow 0 0 0 `width`: a ring inside the box. */
        void insetRing(juce::Graphics& g, juce::Rectangle<float> box, float corner, float width, juce::Colour c)
        {
            juce::Path p = rounded(box, corner);
            p.setUsingNonZeroWinding(false);
            p.addRoundedRectangle(box.reduced(width), std::max(0.0f, corner - width));
            g.setColour(c);
            g.fillPath(p);
        }

        /** A CSS box-shadow 0 `dy` 0, solid: the box moved down, seen only below the box itself. */
        void dropBelow(juce::Graphics& g, juce::Rectangle<float> box, float corner, float dy, juce::Colour c)
        {
            juce::Path p = rounded(box.translated(0.0f, dy), corner);
            p.setUsingNonZeroWinding(false);
            p.addRoundedRectangle(box, corner);
            juce::Path below;
            below.addRectangle(box.getX() - 1.0f, box.getCentreY(), box.getWidth() + 2.0f, box.getHeight() * 0.5f + dy + 2.0f);
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(below);
            g.setColour(c);
            g.fillPath(p);
        }

        // ---- the knob, as coolsynth-styles.html's knob(): 0 is 135 degrees left of the top, 1 as far right
        float angleOf(float n) { return juce::degreesToRadians(-135.0f + 270.0f * n); }
        juce::Point<float> pointOf(juce::Point<float> c, float radius, float n)
        {
            const float a = angleOf(n);
            return { c.x + radius * std::sin(a), c.y - radius * std::cos(a) };
        }
        juce::Path arcOf(juce::Point<float> c, float radius, float a, float b)
        {
            if (b < a)
                std::swap(a, b);
            juce::Path p;
            p.addCentredArc(c.x, c.y, radius, radius, 0.0f, angleOf(a), angleOf(b), true);
            return p;
        }
        float bodyRadiusOf(const KnobLook& k) { return k.size * 0.5f - 11.0f; }

        void ticks(juce::Graphics& g, const Skin& skin, juce::Point<float> c, float r)
        {
            g.setColour(skin.colours.tick);
            for (int i = 0; i <= 10; ++i)
            {
                const float n = static_cast<float>(i) / 10.0f;
                g.drawLine(juce::Line<float>(pointOf(c, r + 2.5f, n), pointOf(c, r + 5.5f, n)), 1.2f);
            }
        }

        juce::Rectangle<float> disc(juce::Point<float> c, float radius) { return { c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f }; }

        void knobShadow(juce::Graphics& g, juce::Point<float> c, float r)
        {
            g.setColour(black.withAlpha(0.55f));
            g.fillEllipse(disc(c.translated(0.0f, 2.0f), r + 0.5f));
        }

        constexpr float bandRadius = 2.7f;   // past the body's radius: the pale line and the band (f3: r + 1 + 3.4 / 2)
        constexpr float bandWidth = 3.4f;

        // The small knob of a very narrow card (coolsynth-etched-effects-row.html, its mini()): the same parts at 18,
        // the body 5 in radius, the pale line and the band at 7 (0.8 and 2.2 thick), the ticks from 6.9 to 8.7 and 0.7
        // thick, the shadow 1 down and 5.3 round, the body's edge 1, the pointer from 1.75 to 4 and 1.4 thick.
        constexpr float smallBody = 5.0f, smallBandRadius = 7.0f, smallBandWidth = 2.2f;
        // D422's small knob (coolsynth-etched-modulation-explained.html ?q=6): its ring at the body's radius plus 5.5,
        // 1.5 wide
        constexpr float smallRingRadius = smallBody + 5.5f, smallRingWidth = 1.5f;

        void smallTicks(juce::Graphics& g, const Skin& skin, juce::Point<float> c)
        {
            g.setColour(skin.colours.tick);
            for (int i = 0; i <= 10; ++i)
            {
                const float n = static_cast<float>(i) / 10.0f;
                g.drawLine(juce::Line<float>(pointOf(c, smallBody + 1.9f, n), pointOf(c, smallBody + 3.7f, n)), 0.7f);
            }
        }

        void smallShadow(juce::Graphics& g, juce::Point<float> c)
        {
            g.setColour(black.withAlpha(0.55f));
            g.fillEllipse(disc(c.translated(0.0f, 1.0f), smallBody + 0.3f));
        }

        bool isSmall(const KnobLook& k) { return k.size < 30.0f; }

        std::vector<DrawnPart>* drawnList = nullptr;
    }

    void listDrawnParts(std::vector<DrawnPart>* list) { drawnList = list; }
    bool listingDrawnParts() { return drawnList != nullptr; }

    void noteDrawn(const juce::String& kind, juce::Rectangle<float> area, const juce::String& text)
    {
        if (drawnList != nullptr)
            drawnList->push_back({ kind, area, text });
    }

    void drawPanel(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        // .frame: 12 round, a 1 px border; the grain is a 1 px line every 3 px from the inner edge
        const auto& p = skin.colours;
        constexpr float corner = 12.0f;
        g.setColour(p.panel);
        g.fillRoundedRectangle(area, corner);
        {
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(rounded(area, corner));
            g.setColour(white.withAlpha(p.brush));
            for (float x = area.getX() + 1.0f; x < area.getRight(); x += 3.0f)
                g.fillRect(x, area.getY(), 1.0f, area.getHeight());
        }
        g.setColour(p.panelEdge);
        g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        insetTop(g, area.reduced(1.0f), corner - 1.0f, 1.0f, p.panelLit);
    }

    void drawTraces(juce::Graphics& g, const Skin& skin, const juce::Path& lines)
    {
        // .traces: 1.4 wide at 55 %; each line and pad its own shape, as the mock-up's path and circles are
        g.setColour(skin.colours.trace.withAlpha(0.55f));
        const juce::PathStrokeType stroke(1.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
        juce::Path part;
        const auto flush = [&] {
            if (! part.isEmpty())
                g.strokePath(part, stroke);
            part.clear();
        };
        for (juce::Path::Iterator it(lines); it.next();)
        {
            using E = juce::Path::Iterator::PathElementType;
            switch (it.elementType)
            {
                case E::startNewSubPath: flush(); part.startNewSubPath(it.x1, it.y1); break;
                case E::lineTo: part.lineTo(it.x1, it.y1); break;
                case E::quadraticTo: part.quadraticTo(it.x1, it.y1, it.x2, it.y2); break;
                case E::cubicTo: part.cubicTo(it.x1, it.y1, it.x2, it.y2, it.x3, it.y3); break;
                case E::closePath: part.closeSubPath(); break;
            }
        }
        flush();
    }

    void drawPlateShadow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float cornerRadius)
    {
        dropBelow(g, plate, cornerRadius, 4.0f, black.withAlpha(skin.colours.plateFar));
        dropBelow(g, plate, cornerRadius, 2.0f, black.withAlpha(skin.colours.plateNear));
    }

    void drawFloatShadow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float cornerRadius)
    {
        dropBelow(g, plate, cornerRadius, 11.0f, black.withAlpha(skin.colours.floatFar));
        dropBelow(g, plate, cornerRadius, 5.0f, black.withAlpha(skin.colours.floatNear));
    }

    void drawFloatingBox(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, std::optional<juce::Colour> ground)
    {
        // .eC .rbox: border 1px var(--edge2); box-shadow inset 0 1px 0 var(--caplit) and the shadow of what floats
        constexpr float corner = 6.0f;
        const auto& p = skin.colours;
        noteDrawn("plate", plate);
        drawFloatShadow(g, skin, plate, corner);
        g.setColour(ground.value_or(p.plate));
        g.fillRoundedRectangle(plate, corner);
        g.setColour(p.boxEdge);
        g.drawRoundedRectangle(plate.reduced(0.5f), corner - 0.5f, 1.0f);
        insetTop(g, plate.reduced(1.0f), corner - 1.0f, 1.0f, p.capLit);
    }

    void drawSetInEdge(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> glass, float cornerRadius)
    {
        // inset 0 2px 0 #000, inset 0 0 0 1px #000, 0 1px 0 white
        dropBelow(g, glass, cornerRadius, 1.0f, white.withAlpha(skin.colours.glassLine));
        insetTop(g, glass, cornerRadius, 2.0f, black);
        insetRing(g, glass, cornerRadius, 1.0f, black);
    }

    void drawPlate(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool withTitleLine, bool strip)
    {
        // .card (6 round) or .strip (8 round): a 1 px border in --line, the crisp shadows
        const auto& p = skin.colours;
        const float corner = strip ? 8.0f : 6.0f;
        noteDrawn(strip ? "strip" : "plate", area);
        drawPlateShadow(g, skin, area, corner);
        g.setColour(strip ? p.strip : p.plate);
        g.fillRoundedRectangle(area, corner);
        g.setColour(p.plateEdge);
        g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        insetTop(g, area.reduced(1.0f), corner - 1.0f, 1.0f, white.withAlpha(p.plateLit));
        if (withTitleLine) // .ch: 26 high inside the border, its 1 px bottom border the last of them
        {
            g.setColour(p.line);
            g.fillRect(area.getX() + 1.0f, area.getY() + 26.0f, area.getWidth() - 2.0f, 1.0f);
        }
    }

    juce::Font tagFont()
    {
        // 10 px as CSS sizes a font (its em), in JUCE's height (ascent plus descent)
        return fontOf(Face::labelBold, 10.0f / fontOf(Face::labelBold, 10.0f).getHeightToPointsFactor());
    }

    void drawTag(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, const juce::String& code, juce::Colour colour,
                 std::optional<juce::Colour> ink)
    {
        // .tag: 2 round, padding 3 by 5, the lettering 10 px on a line of 10
        noteDrawn("tag", area, code);
        g.setColour(colour);
        g.fillRoundedRectangle(area, 2.0f);
        g.setColour(ink.value_or(skin.colours.onTag));
        g.setFont(tagFont());
        shapedText(g, code, juce::Rectangle<float>(area.getX() + 5.0f, area.getY() + 3.0f, area.getWidth() - 5.0f, 10.0f), juce::Justification::centredLeft, false);
    }

    void drawLamp(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on)
    {
        // .lamp: 7 across, a 2 px ring of its colour at 30 % around it; off, the window's --lensoff with no halo and
        // the unlit lens's faint dark ring inside its edge (.lens: inset 0 0 0 1px rgba(0,0,0,.4), WP04)
        if (! on)
        {
            g.setColour(skin.colours.lampOff);
            g.fillEllipse(disc(centre, 3.5f));
            g.setColour(black.withAlpha(0.4f));
            g.drawEllipse(disc(centre, 3.0f), 1.0f);
            return;
        }
        g.setColour(skin.colours.lampOn.withAlpha(0.3f));
        g.fillEllipse(disc(centre, 5.5f));
        g.setColour(skin.colours.lampOn);
        g.fillEllipse(disc(centre, 3.5f));
    }

    void drawScreen(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        // .disp: 4 round, no border, the crisp glass edge
        noteDrawn("screen", area);
        g.setColour(skin.colours.screen);
        g.fillRoundedRectangle(area, 4.0f);
        drawSetInEdge(g, skin, area, 4.0f);
    }

    void drawKnobStill(juce::Graphics& g, const Skin& skin, juce::Point<float> c, const KnobLook& k)
    {
        const auto& p = skin.colours;
        if (isSmall(k))
        {
            if (skin.valueMarks)
            {
                g.setColour(p.paleLine.withAlpha(0.55f));
                g.strokePath(arcOf(c, smallBandRadius, 0.0f, 1.0f), juce::PathStrokeType(0.8f));
            }
            smallTicks(g, skin, c);
            smallShadow(g, c);
            const float r = smallBody;
            juce::ColourGradient body(p.knobLit, c.x - 0.2f * r, c.y - 0.4f * r, p.knobDark, c.x - 0.2f * r + 1.8f * r, c.y - 0.4f * r, true);
            body.addColour(0.6, p.knobMid);
            g.setGradientFill(body);
            g.fillEllipse(disc(c, r));
            g.setColour(p.knobEdge);
            g.drawEllipse(disc(c, r), 1.0f);
            return;
        }
        const float r = bodyRadiusOf(k);
        // the pale line all the way round, under the tick marks (the value band's ground, f3)
        if (skin.valueMarks)
        {
            g.setColour(p.paleLine.withAlpha(0.55f));
            g.strokePath(arcOf(c, r + bandRadius, 0.0f, 1.0f), juce::PathStrokeType(1.0f));
        }
        ticks(g, skin, c, r);
        knobShadow(g, c, r);
        // the body: #gHard, centred at 40 % across and 30 % down of its box, 0.9 of the box for its radius
        juce::ColourGradient body(p.knobLit, c.x - 0.2f * r, c.y - 0.4f * r, p.knobDark, c.x - 0.2f * r + 1.8f * r, c.y - 0.4f * r, true);
        body.addColour(0.6, p.knobMid);
        g.setGradientFill(body);
        g.fillEllipse(disc(c, r));
        g.setColour(p.knobEdge);
        g.drawEllipse(disc(c, r), 1.5f);
    }

    void drawKnobMoving(juce::Graphics& g, const Skin& skin, juce::Point<float> c, const KnobLook& k,
                        juce::Span<const Ring> rings, std::optional<float> liveValue)
    {
        const auto& p = skin.colours;
        const float value = juce::jlimit(0.0f, 1.0f, k.value);
        // The value in use (D422, D425; coolsynth-etched-modulation-explained.html ?q=5 and ?q=6): an arc on the first
        // ring's track from the set value to the value in use, round ends, in the live dot's colour, and the dot at
        // its tip
        const auto inUse = [&](float radius, float arcWidth, float dotRadius)
        {
            if (! liveValue.has_value())
                return;
            const float at = juce::jlimit(0.0f, 1.0f, *liveValue);
            g.setColour(p.live);
            if (std::abs(at - value) > 1.0e-4f)
                g.strokePath(arcOf(c, radius, juce::jmin(value, at), juce::jmax(value, at)),
                             juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.fillEllipse(disc(pointOf(c, radius, at), dotRadius));
            noteDrawn("arc", disc(c, radius)); // its track's circle, for "Panel: alignment" (D406)
        };
        if (isSmall(k)) // the small knob (D422, D444): band, one ring at the body's radius plus 5.5, the arc and the dot on it
        {
            if (skin.valueMarks && std::abs(value - k.bandFrom) > 0.01f)
            {
                juce::Path band;
                juce::PathStrokeType(smallBandWidth).createStrokedPath(band, arcOf(c, smallBandRadius, k.bandFrom, value));
                g.setColour(k.band);
                g.fillPath(band);
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(band);
                smallTicks(g, skin, c);
                smallShadow(g, c);
            }
            // one ring only, the largest modulation (D444 view 2, way C: no second track on the 18 knob)
            if (! rings.empty())
                if (const float from = juce::jlimit(0.0f, 1.0f, rings[0].from), to = juce::jlimit(0.0f, 1.0f, rings[0].to); std::abs(to - from) >= 1.0e-4f)
                {
                    g.setColour(rings[0].colour);
                    g.strokePath(arcOf(c, smallRingRadius, from, to), juce::PathStrokeType(smallRingWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    noteDrawn("ring", disc(c, smallRingRadius));
                }
            juce::Path pointer;
            pointer.startNewSubPath(pointOf(c, smallBody * 0.35f, value));
            pointer.lineTo(pointOf(c, smallBody - 1.0f, value));
            g.setColour(p.pointer);
            g.strokePath(pointer, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            inUse(smallRingRadius, smallRingWidth, 1.3f); // the arc the ring's full width; the dot 1.3
            return;
        }
        const float r = bodyRadiusOf(k);
        if (skin.valueMarks && std::abs(value - k.bandFrom) > 0.01f)
        {
            juce::Path band;
            juce::PathStrokeType(bandWidth).createStrokedPath(band, arcOf(c, r + bandRadius, k.bandFrom, value));
            g.setColour(k.band);
            g.fillPath(band);
            // in the mock-up the band lies under the tick marks and the knob's shadow: both drawn again where it is
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(band);
            ticks(g, skin, c, r);
            knobShadow(g, c, r);
        }
        for (size_t i = 0; i < rings.size(); ++i)
        {
            const auto& ring = rings[i];
            const float from = juce::jlimit(0.0f, 1.0f, ring.from), to = juce::jlimit(0.0f, 1.0f, ring.to);
            if (std::abs(to - from) < 1.0e-4f)
                continue;
            g.setColour(ring.colour);
            g.strokePath(arcOf(c, r + 7.5f + 3.0f * static_cast<float>(i), from, to),
                         juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            noteDrawn("ring", disc(c, r + 7.5f + 3.0f * static_cast<float>(i))); // its track's circle (D406)
        }
        juce::Path pointer;
        pointer.startNewSubPath(pointOf(c, r * 0.35f, value));
        pointer.lineTo(pointOf(c, r - 2.0f, value));
        g.setColour(p.pointer);
        g.strokePath(pointer, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // on the first ring's track, also with two rings (D427, questions-6.html?q=3 way A); 0.6 of the ring's width so
        // the ring's edges stay visible along it (D422)
        inUse(r + 7.5f, 2.6f * 0.6f, 2.2f);
    }

    void drawKnobMark(juce::Graphics& g, const Skin& skin, juce::Point<float> c, const KnobLook& k, float at)
    {
        const float r = bodyRadiusOf(k);
        juce::Path mark;
        mark.startNewSubPath(pointOf(c, r + 7.5f, at));
        mark.lineTo(pointOf(c, r + 11.5f, at));
        g.setColour(skin.colours.ink);
        g.strokePath(mark, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawBar(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float value, std::optional<Ring> ring,
                 std::optional<juce::Colour> fill)
    {
        // .bar: 3 round, a 1 px border in --track (the same as --line), the crisp glass edge inside it; the fill and
        // the ring (3 high along the bottom) lie over that edge, as the mock-up's children over its box-shadow
        const auto& p = skin.colours;
        constexpr float corner = 3.0f;
        const auto inside = area.reduced(1.0f);
        noteDrawn("bar", area);
        dropBelow(g, area, corner, 1.0f, white.withAlpha(p.glassLine));
        g.setColour(p.barGround);
        g.fillRoundedRectangle(area, corner);
        g.setColour(p.line);
        g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        insetTop(g, inside, corner - 1.0f, 2.0f, black);
        insetRing(g, inside, corner - 1.0f, 1.0f, black);
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(rounded(inside, corner - 1.0f));
        const float v = juce::jlimit(0.0f, 1.0f, value);
        if (v > 0.0f)
        {
            g.setColour(fill.value_or(p.barFill));
            g.fillRect(inside.withWidth(inside.getWidth() * v));
        }
        if (ring.has_value())
        {
            const float from = juce::jlimit(0.0f, 1.0f, std::min(ring->from, ring->to)), to = juce::jlimit(0.0f, 1.0f, std::max(ring->from, ring->to));
            g.setColour(ring->colour);
            g.fillRect(inside.getX() + inside.getWidth() * from, inside.getBottom() - 3.0f, inside.getWidth() * (to - from), 3.0f);
        }
    }

    void drawChip(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, juce::Colour colour, bool inUse)
    {
        // .chip: 6 round, the strip's ground, its border in its source's colour while in use, else --line
        const auto& p = skin.colours;
        constexpr float corner = 6.0f;
        noteDrawn("chip", area);
        drawPlateShadow(g, skin, area, corner);
        g.setColour(p.strip);
        g.fillRoundedRectangle(area, corner);
        g.setColour(inUse ? colour : p.plateEdge);
        g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        insetTop(g, area.reduced(1.0f), corner - 1.0f, 1.0f, white.withAlpha(p.plateLit));
    }

    void drawChipCopy(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, juce::Colour colour)
    {
        // .chip.ghost (questions-2.html?q=1 way A): the chip, its edge in the source's colour, with the shadow of what
        // floats (--f) in place of the plate's
        const auto& p = skin.colours;
        constexpr float corner = 6.0f;
        noteDrawn("chip", area);
        drawFloatShadow(g, skin, area, corner);
        g.setColour(p.strip);
        g.fillRoundedRectangle(area, corner);
        g.setColour(colour);
        g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        insetTop(g, area.reduced(1.0f), corner - 1.0f, 1.0f, white.withAlpha(p.plateLit));
    }

    void drawCap(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool hot)
    {
        // The low bevel (D407, coolsynth-etched-buttons.html look 1, "1. Low bevel"): almost flat, the drawing's two
        // tones mixed 62 to 38 and 38 to 62 (the lit one #ee8c48 to #de7632), 2 round, its 1 px edge, a hairline of
        // light on top (inset 0 1px 0 --caplit), a hairline of shade at the foot (inset 0 -1px 0 rgba(0,0,0,.22)), the
        // 1 px drop under it (0 1px 0 rgba(0,0,0,.55))
        const auto& p = skin.colours;
        constexpr float corner = 2.0f;
        noteDrawn("cap", area);
        dropBelow(g, area, corner, 1.0f, p.capDrop);
        const auto top = hot ? p.hotTop : p.capTop.interpolatedWith(p.capBottom, 0.38f);
        const auto bottom = hot ? p.hotBottom : p.capTop.interpolatedWith(p.capBottom, 0.62f);
        g.setGradientFill(juce::ColourGradient(top, area.getX(), area.getY(), bottom, area.getX(), area.getBottom(), false));
        g.fillRoundedRectangle(area, corner);
        g.setColour(hot ? p.hotEdge : p.capEdge);
        g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        insetTop(g, area.reduced(1.0f), corner - 1.0f, 1.0f, p.capLit);
        insetTop(g, area.reduced(1.0f), corner - 1.0f, -1.0f, black.withAlpha(0.22f));
    }

    void drawWell(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        // .well: 3 round, --screen, a 1 px edge #050506; crisp: inset 0 2px 0 #000, inset 0 0 0 1px #000 inside the
        // edge, 0 1px 0 white under it
        const auto& p = skin.colours;
        constexpr float corner = 3.0f;
        noteDrawn("well", area);
        dropBelow(g, area, corner, 1.0f, white.withAlpha(p.glassLine));
        g.setColour(p.screen);
        g.fillRoundedRectangle(area, corner);
        g.setColour(p.wellEdge);
        g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        const auto inside = area.reduced(1.0f);
        insetTop(g, inside, corner - 1.0f, 2.0f, black);
        insetRing(g, inside, corner - 1.0f, 1.0f, black);
    }

    void drawPin(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool on)
    {
        // .pin (coolsynth-etched-effects-row.html): a 13 by 13 drawing scaled to `area`; held, filled and drawn in --gen;
        // free, only drawn, in --text at 45 %
        const auto toArea = juce::AffineTransform::scale(area.getWidth() / 13.0f, area.getHeight() / 13.0f).translated(area.getX(), area.getY());
        juce::Path head;
        head.startNewSubPath(4.2f, 1.5f);
        head.lineTo(8.8f, 1.5f);
        head.lineTo(8.2f, 5.0f);
        head.lineTo(10.3f, 7.2f);
        head.lineTo(2.7f, 7.2f);
        head.lineTo(4.8f, 5.0f);
        head.closeSubPath();
        juce::Path stem;
        stem.startNewSubPath(6.5f, 7.2f);
        stem.lineTo(6.5f, 12.0f);
        juce::Path headOutline, stemOutline;
        juce::PathStrokeType(1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt).createStrokedPath(headOutline, head, toArea);
        juce::PathStrokeType(1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath(stemOutline, stem, toArea);
        // the page's opacity is the whole drawing's: the head's and the stem's outlines filled as one path, so where they
        // meet a free pin is not darker
        headOutline.addPath(stemOutline);
        g.setColour(on ? skin.colours.source : skin.colours.ink.withMultipliedAlpha(0.45f));
        if (on) // held: opaque, so its fill may lie under the outline
            g.fillPath(head, toArea);
        g.fillPath(headOutline);
    }

    void drawLens(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on)
    {
        // .lens.on: #ffb067, 0 0 0 2px rgba(255,140,50,.3); unlit: the off lamp
        if (! on)
        {
            drawLamp(g, skin, centre, false);
            return;
        }
        g.setColour(skin.colours.lensHalo);
        g.fillEllipse(disc(centre, 5.5f));
        g.setColour(skin.colours.lensOn);
        g.fillEllipse(disc(centre, 3.5f));
    }
}
