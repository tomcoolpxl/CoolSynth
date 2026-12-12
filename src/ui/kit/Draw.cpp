#include "ui/kit/Draw.h"

#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

#include <cmath>

namespace coolsynth::kit
{
    namespace
    {
        const juce::Colour black = juce::Colours::black;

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

        juce::Rectangle<float> disc(juce::Point<float> c, float radius) { return { c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f }; }

        constexpr float bandRadius = 2.7f;   // past the body's radius: the pale line and the band (f3: r + 1 + 3.4 / 2)
        constexpr float bandWidth = 3.4f;

        // The small knob of a very narrow card (coolsynth-etched-effects-row.html, its mini()): the same parts at 18,
        // the body 5 in radius, the pale line and the band at 7 (0.8 and 2.2 thick), the ticks from 6.9 to 8.7 and 0.7
        // thick, the shadow 1 down and 5.3 round, the body's edge 1, the pointer from 1.75 to 4 and 1.4 thick.
        constexpr float smallBody = 5.0f, smallBandRadius = 7.0f, smallBandWidth = 2.2f;
        // D422's small knob (coolsynth-etched-modulation-explained.html ?q=6): its ring at the body's radius plus 5.5,
        // 1.5 wide
        constexpr float smallRingRadius = smallBody + 5.5f, smallRingWidth = 1.5f;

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
        // WP29: the frame flat in its colour, and on Ice the pale face over it (the board's skin.face, 12 round); no
        // grain, no edge. `area` is the whole board in the caller's pixels.
        const auto& p = skin.colours;
        g.setColour(p.desk);
        g.fillRect(area);
        if (p.panel != p.desk && ! skin.face.isEmpty())
        {
            g.setColour(p.panel);
            g.fillRoundedRectangle(skin.face.translated(area.getX(), area.getY()), 12.0f);
        }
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
        // Ice's card: 1 down in its ink at 30 % (the drawing's 0 1px 2px rgba(31,42,49,.3)); Fresh's lie flat
        if (skin.colours.plateNear > 0.0f)
            dropBelow(g, plate, cornerRadius, 1.0f, skin.colours.ink.withAlpha(skin.colours.plateNear));
    }

    void drawFloatShadow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float cornerRadius)
    {
        dropBelow(g, plate, cornerRadius, 11.0f, black.withAlpha(skin.colours.floatFar));
        dropBelow(g, plate, cornerRadius, 5.0f, black.withAlpha(skin.colours.floatNear));
    }

    void drawFloatingBox(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, std::optional<juce::Colour> ground)
    {
        // .eC .rbox: border 1px var(--edge2); box-shadow inset 0 1px 0 var(--caplit) and the shadow of what floats
        // WP29's floating plate (the drawing's floatPlate): 6 round, its ground, the float shadow; a hairline edge so a
        // menu over a plate of the same tone keeps its outline
        constexpr float corner = 6.0f;
        const auto& p = skin.colours;
        noteDrawn("plate", plate);
        drawFloatShadow(g, skin, plate, corner);
        g.setColour(ground.value_or(p.floatGround));
        g.fillRoundedRectangle(plate, corner);
        drawRaisedEdge(g, skin, plate, corner);
    }

    void drawRaisedEdge(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate, float corner)
    {
        // WP34 (q12 A): two 1 px lines, the dark (Fresh) or light (Ice) one outermost, the other inside it; both inside
        // the box's bounds, so a box keeps its size and place (the drawing's outer line lies 1 outside it)
        const auto& p = skin.colours;
        g.setColour(p.raisedOuter);
        g.drawRoundedRectangle(plate.reduced(0.5f), corner - 0.5f, 1.0f);
        g.setColour(p.raisedInner);
        g.drawRoundedRectangle(plate.reduced(1.5f), juce::jmax(0.0f, corner - 1.5f), 1.0f);
    }

    void drawSetInEdge(juce::Graphics&, const Skin&, juce::Rectangle<float>, float)
    {
        // WP29: a well lies flat; no set-in edge
    }

    void drawPlate(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool, bool strip)
    {
        // WP29: a card (6 round, its ground) or a strip's plate (8 round); flat, no border, no title line; Ice's card a
        // hairline of light inside its top (the drawing's inset 0 1px 0 #f3f7f9) and its 1 px shadow
        const auto& p = skin.colours;
        const float corner = strip ? 8.0f : 6.0f;
        noteDrawn(strip ? "strip" : "plate", area);
        drawPlateShadow(g, skin, area, corner);
        g.setColour(strip ? p.strip : p.plate);
        g.fillRoundedRectangle(area, corner);
        if (p.light && ! strip)
            insetTop(g, area, corner, 1.0f, juce::Colour(0xfff3f7f9));
    }

    juce::Font tagFont()
    {
        // 10 px as CSS sizes a font (its em), in JUCE's height (ascent plus descent)
        return fontOf(Face::labelBold, 10.0f / fontOf(Face::labelBold, 10.0f).getHeightToPointsFactor());
    }

    void drawTag(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, const juce::String& code, juce::Colour colour,
                 std::optional<juce::Colour> ink)
    {
        // .tag: 3 round (WP29's tags), padding 3 by 5, the lettering 10 px on a line of 10
        noteDrawn("tag", area, code);
        g.setColour(colour);
        g.fillRoundedRectangle(area, 3.0f);
        wordInk(g, ink.value_or(skin.colours.onTag));
        g.setFont(tagFont());
        shapedText(g, code, juce::Rectangle<float>(area.getX() + 5.0f, area.getY() + 3.0f, area.getWidth() - 5.0f, 10.0f), juce::Justification::centredLeft, false);
    }

    void drawLamp(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on)
    {
        drawPowerDot(g, skin, centre, on, skin.colours.lampOn);
    }

    void drawPowerDot(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on, juce::Colour colour, std::optional<juce::Colour> ringColour)
    {
        // WP29 (WP28's repair, WP27 finding 10): a power dot, not a lamp; 10 across with a 1.5 ring. On: filled in its
        // colour, the ring its colour on Fresh and ink on Ice; off: hollow, the ring in the off ink (Ice: ink). On and
        // off differ by shape, not by colour alone.
        const auto& p = skin.colours;
        const auto ring = ringColour.value_or(p.light ? p.ink : (on ? colour : p.offInk));
        if (on)
        {
            g.setColour(colour);
            g.fillEllipse(disc(centre, 5.0f));
        }
        g.setColour(ring);
        g.drawEllipse(disc(centre, 4.25f), 1.5f);
    }

    void drawScreen(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float opacity)
    {
        // WP29: a well, 4 round, flat; a switched-off card's at 0.4, so Ice's turns grey on its pale card (the drawing's
        // screen() with dim, 0.10.1)
        noteDrawn("screen", area);
        g.setColour(skin.colours.screen.withMultipliedAlpha(opacity));
        g.fillRoundedRectangle(area, 4.0f);
    }

    void drawKnobStill(juce::Graphics& g, const Skin& skin, juce::Point<float> c, const KnobLook& k)
    {
        // WP29's knob (the drawing's knob()): a dark value track all the way round at the band's radius, 3.4 wide (the
        // switch in Prefs shows or hides it), and a flat cap 1 inside the body's radius; Ice's pale cap a 0.75 edge. No
        // ticks, no shadow.
        const auto& p = skin.colours;
        const auto cap = [&](float radius, float edge)
        {
            g.setColour(p.knobCap);
            g.fillEllipse(disc(c, radius));
            if (p.light)
            {
                g.setColour(p.knobEdge);
                g.drawEllipse(disc(c, radius - edge * 0.5f), edge);
            }
        };
        if (isSmall(k))
        {
            if (skin.valueMarks)
            {
                g.setColour(p.track);
                g.strokePath(arcOf(c, smallBandRadius, 0.0f, 1.0f), juce::PathStrokeType(smallBandWidth));
            }
            cap(smallBody - 0.5f, 0.6f);
            return;
        }
        const float r = bodyRadiusOf(k);
        if (skin.valueMarks)
        {
            g.setColour(p.track);
            g.strokePath(arcOf(c, r + bandRadius, 0.0f, 1.0f), juce::PathStrokeType(bandWidth));
        }
        cap(r - 1.0f, 0.75f);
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
                g.setColour(k.band);
                g.strokePath(arcOf(c, smallBandRadius, k.bandFrom, value), juce::PathStrokeType(smallBandWidth));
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
        // the value's arc on its track, in the section's colour (WP29)
        if (skin.valueMarks && std::abs(value - k.bandFrom) > 0.004f)
        {
            g.setColour(k.band);
            g.strokePath(arcOf(c, r + bandRadius, k.bandFrom, value), juce::PathStrokeType(bandWidth));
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
        juce::Path pointer; // the drawing's from 3.5 to 8 on its cap of 10
        pointer.startNewSubPath(pointOf(c, (r - 1.0f) * 0.35f, value));
        pointer.lineTo(pointOf(c, r - 3.0f, value));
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

    juce::Rectangle<float> faderThumb(juce::Rectangle<float> track, float value)
    {
        const float v = juce::jlimit(0.0f, 1.0f, value);
        return { track.getCentreX() - 10.0f, track.getY() + track.getHeight() * (1.0f - v) - 5.0f, 20.0f, 10.0f };
    }

    void drawFaderStill(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> track, float mark)
    {
        // the drawing's track: div(cx - 2, ty, 4, th), 2 round, in --track; Volume's 0 dB mark div(cx - 9, ty + th * .2
        // - .5, 5, 1.5) in ink
        const auto& p = skin.colours;
        const auto bar = juce::Rectangle<float>(track.getCentreX() - 2.0f, track.getY(), 4.0f, track.getHeight());
        noteDrawn("track", bar);
        g.setColour(p.track);
        g.fillRoundedRectangle(bar, 2.0f);
        if (mark >= 0.0f)
        {
            const auto at = juce::Rectangle<float>(track.getCentreX() - 9.0f, track.getY() + track.getHeight() * (1.0f - mark) - 0.75f, 5.0f, 1.5f);
            noteDrawn("mark", at);
            g.setColour(p.ink);
            g.fillRect(at);
        }
    }

    void drawFaderMoving(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> track, float value)
    {
        // the fill: div(cx - 2, ty + th * (1 - f), 4, th * f), 2 round, ink at 55 %; the thumb div(cx - 10, ty + th *
        // (1 - f) - 5, 20, 10), 3 round, Fresh's in ink, Ice's #eef3f6 with a 1 px ink edge
        const auto& p = skin.colours;
        const float v = juce::jlimit(0.0f, 1.0f, value);
        if (v > 0.0f)
        {
            g.setColour(p.ink.withMultipliedAlpha(0.55f));
            g.fillRoundedRectangle(track.getCentreX() - 2.0f, track.getY() + track.getHeight() * (1.0f - v), 4.0f, track.getHeight() * v, 2.0f);
        }
        const auto thumb = faderThumb(track, v);
        noteDrawn("thumb", thumb);
        g.setColour(p.thumb); // Fresh's is its ink
        g.fillRoundedRectangle(thumb, 3.0f);
        if (p.light)
        {
            g.setColour(p.ink);
            g.drawRoundedRectangle(thumb.reduced(0.5f), 2.5f, 1.0f);
        }
    }

    void drawBar(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float value, std::optional<Ring> ring,
                 std::optional<juce::Colour> fill)
    {
        // .bar: 3 round, a 1 px border in --track (the same as --line), the crisp glass edge inside it; the fill and
        // the ring (3 high along the bottom) lie over that edge, as the mock-up's children over its box-shadow
        // WP29: a dark well, 3 round, flat; the fill and the ring (3 high along the bottom) inside 1 of its edge
        const auto& p = skin.colours;
        constexpr float corner = 3.0f;
        const auto inside = area.reduced(1.0f);
        noteDrawn("bar", area);
        g.setColour(p.barGround);
        g.fillRoundedRectangle(area, corner);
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
        // WP29's modulator chip: a well, 8 round, flat; in use a 1 px edge in its colour (the chosen one's fill and 2 px
        // edge are its section's own drawing)
        const auto& p = skin.colours;
        constexpr float corner = 8.0f;
        noteDrawn("chip", area);
        g.setColour(p.well);
        g.fillRoundedRectangle(area, corner);
        if (inUse)
        {
            g.setColour(colour.withAlpha(0.55f));
            g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        }
    }

    void drawChipCopy(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, juce::Colour colour)
    {
        // .chip.ghost (questions-2.html?q=1 way A): the chip, its edge in the source's colour, with the shadow of what
        // floats (--f) in place of the plate's
        const auto& p = skin.colours;
        constexpr float corner = 8.0f;
        noteDrawn("chip", area);
        drawFloatShadow(g, skin, area, corner);
        g.setColour(p.well);
        g.fillRoundedRectangle(area, corner);
        g.setColour(colour);
        g.drawRoundedRectangle(area.reduced(1.0f), corner - 1.0f, 2.0f);
    }

    void drawCap(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, bool hot)
    {
        // WP29's button (the drawing's btn and tabRow): flat, 6 round, in the button's colour; on Ice a 1 px edge
        // (3.69 to 1 on the face); `hot`, the chosen tab, filled in ink, no edge
        const auto& p = skin.colours;
        constexpr float corner = 6.0f;
        noteDrawn("cap", area);
        g.setColour(hot ? p.tabOn : p.capTop);
        g.fillRoundedRectangle(area, corner);
        if (! hot && p.light)
        {
            g.setColour(p.buttonEdge);
            g.drawRoundedRectangle(area.reduced(0.5f), corner - 0.5f, 1.0f);
        }
    }

    void drawTopCap(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        // the top bar's button: on the dark band in both looks, no edge
        noteDrawn("cap", area);
        g.setColour(skin.colours.topButton);
        g.fillRoundedRectangle(area, 6.0f);
    }

    void drawWell(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        // WP29: a dark well, 4 round, flat (the tab row's wells, the top bar's tempo and name)
        const auto& p = skin.colours;
        constexpr float corner = 4.0f;
        noteDrawn("well", area);
        g.setColour(p.screen);
        g.fillRoundedRectangle(area, corner);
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

    void drawLens(juce::Graphics& g, const Skin& skin, juce::Point<float> centre, bool on, std::optional<juce::Colour> ring)
    {
        // WP29: a lens is a power dot (filled when on, hollow when off)
        drawPowerDot(g, skin, centre, on, skin.colours.lensOn, ring);
    }
}
