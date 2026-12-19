#include "ui/kit/TopCard.h"

#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"

#include <algorithm>
#include <cmath>

/*
    0.25.0 (D604): the top card's parts as the designer's light page draws them (his .card, .fd, .hs, the meter windows
    and the chain's pieces). His colours are written here once per look; Fresh's are the same shapes on its dark grounds.
*/
namespace coolsynth::kit::topCard
{
    namespace
    {
        juce::Colour C(juce::uint32 argb) { return juce::Colour(argb); }

        /** A CSS box-shadow 0 `dy` `blur` in `colour` (its alpha the shadow's), drawn under the box: the box moved down,
            its blur as layers from `blur` / 2 larger to as much smaller, each the share that makes them add to the alpha
            where all of them lie. */
        void softShadow(juce::Graphics& g, juce::Rectangle<float> box, float corner, float dy, float blur, juce::Colour colour)
        {
            const auto moved = box.translated(0.0f, dy);
            const int layers = std::max(2, static_cast<int>(std::ceil(blur)) + 1);
            const float alpha = colour.getFloatAlpha();
            const float share = 1.0f - std::pow(1.0f - alpha, 1.0f / static_cast<float>(layers));
            for (int i = 0; i < layers; ++i)
            {
                const float grow = blur * 0.5f - blur * static_cast<float>(i) / static_cast<float>(layers - 1);
                const auto r = moved.expanded(grow);
                if (r.isEmpty())
                    continue;
                g.setColour(colour.withAlpha(share));
                g.fillRoundedRectangle(r, std::max(0.0f, corner + grow));
            }
        }

        /** The groove's inset shade (his inset 0 1px 2px rgba(31,42,49,.55), inset 0 0 0 .5px rgba(31,42,49,.25)): a
            dark band along its top fading down, and a half-pixel ring. */
        void grooveShade(juce::Graphics& g, const Colours& c, juce::Rectangle<float> groove, float corner)
        {
            juce::Graphics::ScopedSaveState s(g);
            juce::Path inside;
            inside.addRoundedRectangle(groove, corner);
            g.reduceClipRegion(inside);
            g.setGradientFill(juce::ColourGradient(c.shadow.withAlpha(0.55f), 0.0f, groove.getY(), c.shadow.withAlpha(0.0f), 0.0f,
                                                   groove.getY() + std::min(3.0f, groove.getHeight()), false));
            g.fillRect(groove.withHeight(std::min(3.0f, groove.getHeight())));
            g.setColour(c.shadow.withAlpha(0.25f));
            g.drawRoundedRectangle(groove.reduced(0.25f), std::max(0.0f, corner - 0.25f), 0.5f);
        }

        /** The dark block (his thumb): the gradient top to bottom, 1 px edge, 3 round, the light line inside its top, the
            two shadows under it. */
        void darkBlock(juce::Graphics& g, const Colours& c, juce::Rectangle<float> block)
        {
            constexpr float corner = 3.0f;
            softShadow(g, block, corner, 5.0f, 7.0f, c.shadow.withAlpha(0.2f));
            softShadow(g, block, corner, 2.0f, 3.0f, c.shadow.withAlpha(0.45f));
            juce::ColourGradient body(c.capTop, 0.0f, block.getY(), c.capBottom, 0.0f, block.getBottom(), false);
            body.addColour(0.48, c.capMiddle);
            g.setGradientFill(body);
            g.fillRoundedRectangle(block, corner);
            g.setColour(c.capLight);
            g.fillRect(block.getX() + 2.0f, block.getY() + 1.0f, block.getWidth() - 4.0f, 1.0f);
            g.setColour(c.capEdge);
            g.drawRoundedRectangle(block.reduced(0.5f), corner - 0.5f, 1.0f);
        }
    }

    Colours coloursOf(const Palette& p)
    {
        Colours c;
        c.card = p.plate;
        c.cardLine = p.plateLine;
        c.plate = p.strip;
        c.shadow = p.shadowInk;
        c.capTop = C(0xff3b4954);
        c.capMiddle = C(0xff1f2a31);
        c.capBottom = C(0xff141b20);
        c.capEdge = C(0xff05080a);
        c.capLight = juce::Colours::white.withAlpha(0.22f);
        c.capInk = C(0xfff4f8fa);
        c.meterLit = C(0xff46586a);
        c.meterMiddle = C(0xff1c262e);
        c.meterDark = C(0xff05080a);
        c.meterEdge = C(0xff05080a);
        c.meterFill = C(0xff9fb0ba);
        c.meterPeak = C(0xfff4f8fa);
        c.volumeOver = C(0xfff0a030);
        c.tick = C(0xff7e8c95);
        c.wellGround = p.well;
        c.lockOpen = C(0xff6f7f8a);
        c.lockShut = C(0xfff4f8fa);
        c.lockGround = C(0xff2b3740);
        if (p.light)
        {
            c.groove = C(0xffa9b6be);
            c.grooveLine = juce::Colours::white.withAlpha(0.75f);
            c.fill = juce::Colours::white;
            c.tickStrong = C(0xff1f2a31);
            c.chevron = C(0xff1f2a31);
        }
        else
        {
            // the dark look: the designer's dark track (DraftDark's .fd, 4 px #0e1317, 2 round); the light page's white
            // fill on its grey groove becomes a slate one step up from the track (#5d6d78, his tag edge), so the groove
            // still reads dark at 0 dB; the ticks his dim words (#9aabb6) over both, the strong tick light
            c.groove = C(0xff0e1317);
            c.grooveLine = juce::Colours::white.withAlpha(0.07f);
            c.fill = C(0xff5d6d78);
            c.tick = C(0xff9aabb6);
            c.tickStrong = C(0xfff4f8fa);
            c.chevron = p.ink;
        }
        return c;
    }

    void drawCard(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> card)
    {
        // his .card: background #dce5ea, 8 round, box-shadow 0 1px 2px rgba(31,42,49,.25), inset 0 1px 0 #f3f7f9
        constexpr float corner = 8.0f;
        const auto c = coloursOf(skin.colours);
        noteDrawn("card", card);
        softShadow(g, card, corner, 1.0f, 2.0f, c.shadow.withAlpha(skin.colours.light ? 0.25f : 0.5f));
        g.setColour(c.card);
        g.fillRoundedRectangle(card, corner);
        juce::Graphics::ScopedSaveState s(g);
        juce::Path inside;
        inside.addRoundedRectangle(card, corner);
        g.reduceClipRegion(inside);
        juce::Path line;
        line.addRoundedRectangle(card, corner);
        line.setUsingNonZeroWinding(false);
        line.addRoundedRectangle(card.translated(0.0f, 1.0f), corner);
        g.setColour(c.cardLine);
        g.fillPath(line);
    }

    void drawPlate(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> plate)
    {
        noteDrawn("strip", plate);
        g.setColour(coloursOf(skin.colours).plate);
        g.fillRoundedRectangle(plate, 8.0f);
    }

    void drawFaderGroove(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> groove)
    {
        const auto c = coloursOf(skin.colours);
        noteDrawn("track", groove);
        g.setColour(c.grooveLine);
        g.fillRoundedRectangle(groove.translated(0.0f, 1.0f), 2.0f);
        g.setColour(c.groove);
        g.fillRoundedRectangle(groove, 2.0f);
    }

    juce::Rectangle<float> faderCap(juce::Rectangle<float> groove, float value)
    {
        // his range input of 91 turned upright: the thumb's middle travels the groove's 79, from its foot to its top
        const float v = juce::jlimit(0.0f, 1.0f, value);
        return juce::Rectangle<float>(22.0f, 12.0f).withCentre({ groove.getCentreX(), groove.getBottom() - groove.getHeight() * v });
    }

    void drawFaderMoving(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> groove, float value, bool volume,
                         const juce::String& letter, float overFrom)
    {
        const auto c = coloursOf(skin.colours);
        const float v = juce::jlimit(0.0f, 1.0f, value);
        constexpr float corner = 2.0f;
        {
            juce::Graphics::ScopedSaveState s(g);
            juce::Path inside;
            inside.addRoundedRectangle(groove, corner);
            g.reduceClipRegion(inside);
            const float h = groove.getHeight() * v;
            if (h > 0.0f)
            {
                g.setColour(c.fill);
                g.fillRect(groove.withTop(groove.getBottom() - h));
                // Volume past 0 dB: his fill's top 16 of 79 in the amber
                if (volume && v > overFrom)
                {
                    const float over = groove.getBottom() - groove.getHeight() * overFrom;
                    g.setColour(c.volumeOver);
                    g.fillRect(juce::Rectangle<float>(groove.getX(), groove.getBottom() - h, groove.getWidth(), over - (groove.getBottom() - h)));
                }
            }
        }
        grooveShade(g, c, groove, corner);
        // his ticks 4 by 1 across the groove at 16, 32, 47 and 63 of its 79 (a fifth apart), over the fill
        for (int i = 0; i < 4; ++i)
        {
            const float y = groove.getY() + std::round(groove.getHeight() * (0.2f + 0.2f * static_cast<float>(i)));
            g.setColour(volume && i == 0 ? c.tickStrong : c.tick);
            g.fillRect(groove.getX(), y, groove.getWidth(), 1.0f);
        }
        const auto cap = faderCap(groove, v);
        noteDrawn("thumb", cap, letter);
        darkBlock(g, c, cap);
        if (letter.isNotEmpty())
        {
            // his Inter Bold 8.5 upright on the cap; the kit has no Inter Bold: its SemiBold
            g.setColour(c.capInk);
            g.setFont(cssFont(Face::labelBold, 8.5f));
            g.drawText(letter, cap, juce::Justification::centred, false);
        }
    }

    void drawSliderGroove(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> groove)
    {
        drawFaderGroove(g, skin, groove);
    }

    juce::Rectangle<float> sliderHandle(juce::Rectangle<float> groove, float value)
    {
        // his range input of 76: the thumb's middle travels the groove's 64 from its left end
        const float v = juce::jlimit(0.0f, 1.0f, value);
        return juce::Rectangle<float>(12.0f, 22.0f).withCentre({ groove.getX() + groove.getWidth() * v, groove.getCentreY() });
    }

    void drawSliderMoving(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> groove, float value, bool centred)
    {
        const auto c = coloursOf(skin.colours);
        const float v = juce::jlimit(0.0f, 1.0f, value);
        constexpr float corner = 2.0f;
        const float w = groove.getWidth(), x = v * w, middle = w * 0.5f;
        {
            juce::Graphics::ScopedSaveState s(g);
            juce::Path inside;
            inside.addRoundedRectangle(groove, corner);
            g.reduceClipRegion(inside);
            // his fill: from the left end, or from the middle on a centred one (left min(32, x), width |x - 32|)
            const float from = centred ? std::min(middle, x) : 0.0f, length = centred ? std::abs(x - middle) : x;
            if (length > 0.0f)
            {
                g.setColour(c.fill);
                g.fillRect(groove.getX() + from, groove.getY(), length, groove.getHeight());
            }
        }
        grooveShade(g, c, groove, corner);
        // his ticks 1 wide across the groove: at 12.8, 25.6, 38.4 and 51.2 of 64; a centred one's at 16, 31.5 (dark) and 48
        const float scale = w / 64.0f;
        if (centred)
        {
            for (const auto& [at, strong] : { std::pair { 16.0f, false }, std::pair { 31.5f, true }, std::pair { 48.0f, false } })
            {
                g.setColour(strong ? c.tickStrong : c.tick);
                g.fillRect(groove.getX() + at * scale, groove.getY(), 1.0f, groove.getHeight());
            }
        }
        else
            for (const float at : { 12.8f, 25.6f, 38.4f, 51.2f })
            {
                g.setColour(c.tick);
                g.fillRect(groove.getX() + at * scale, groove.getY(), 1.0f, groove.getHeight());
            }
        const auto handle = sliderHandle(groove, v);
        noteDrawn("thumb", handle);
        darkBlock(g, c, handle);
        // his light centre line, 1.5 by 12
        g.setColour(c.capInk);
        g.fillRect(juce::Rectangle<float>(1.5f, 12.0f).withCentre(handle.getCentre()));
    }

    void drawMeterWindow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> window)
    {
        // his window: linear-gradient(135deg, #46586a 0%, #1c262e 40%, #05080a 100%), border 1px #05080a, 3 round
        const auto c = coloursOf(skin.colours);
        noteDrawn("meter", window, "window");
        // CSS's 135 degrees runs from the top left to the bottom right corner's line through the box
        const float reach = (window.getWidth() + window.getHeight()) * 0.5f;
        const auto mid = window.getCentre();
        const juce::Point<float> along { 0.70710678f * reach, 0.70710678f * reach };
        juce::ColourGradient glass(c.meterLit, mid - along, c.meterDark, mid + along, false);
        glass.addColour(0.4, c.meterMiddle);
        g.setGradientFill(glass);
        g.fillRoundedRectangle(window, 3.0f);
        g.setColour(c.meterEdge);
        g.drawRoundedRectangle(window.reduced(0.5f), 2.5f, 1.0f);
    }

    void drawChevron(juce::Graphics& g, juce::Colour colour, juce::Point<float> centre, bool down)
    {
        juce::Path p;
        p.startNewSubPath(1.0f, 1.0f);
        p.lineTo(5.0f, 5.0f);
        p.lineTo(1.0f, 9.0f);
        auto at = juce::AffineTransform::translation(-3.0f, -5.0f);
        if (down)
            at = at.rotated(juce::MathConstants<float>::halfPi);
        p.applyTransform(at.translated(centre.x, centre.y));
        g.setColour(colour);
        g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        noteDrawn("mark", p.getBounds().expanded(0.75f), down ? "chevron down" : "chevron");
    }

    void drawBridge(juce::Graphics& g, juce::Colour colour, juce::Rectangle<float> area)
    {
        const float point = std::min(8.0f, area.getWidth() * 0.5f);
        juce::Path p;
        p.startNewSubPath(area.getX(), area.getY());
        p.lineTo(area.getRight() - point, area.getY());
        p.lineTo(area.getRight(), area.getCentreY());
        p.lineTo(area.getRight() - point, area.getBottom());
        p.lineTo(area.getX(), area.getBottom());
        p.closeSubPath();
        g.setColour(colour);
        g.fillPath(p);
        noteDrawn("mark", area, "bridge");
    }

    void drawScopePadlock(juce::Graphics& g, juce::Colour colour, juce::Rectangle<float> area, bool shut)
    {
        // his 12 by 12: rect x 2 y 5.5 w 8 h 5.5 rx 1.2 filled; shut M4 5.5 V4 a2 2 0 0 1 4 0 V5.5, open M4 5.5 V3.6 a2 2 0 0 1 4 0;
        // the stroke 1.3, round
        const float sx = area.getWidth() / 12.0f, sy = area.getHeight() / 12.0f;
        const auto at = juce::AffineTransform::scale(sx, sy).translated(area.getX(), area.getY());
        g.setColour(colour);
        juce::Path body;
        body.addRoundedRectangle(2.0f, 5.5f, 8.0f, 5.5f, 1.2f);
        g.fillPath(body, at);
        juce::Path shackle;
        const float top = shut ? 4.0f : 3.6f;
        shackle.startNewSubPath(4.0f, 5.5f);
        shackle.lineTo(4.0f, top);
        shackle.addCentredArc(6.0f, top, 2.0f, 2.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
        if (shut)
            shackle.lineTo(8.0f, 5.5f);
        g.strokePath(shackle, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), at);
        noteDrawn("mark", area, shut ? "padlock shut" : "padlock open");
    }
}
