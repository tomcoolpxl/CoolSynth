#pragma once

#include "ui/kit/Draw.h"

/*
    0.25.0 (D604): the parts of the designer's newest page ("Consolidate master stuff") that the top bar and the bar
    under the top card draw and the kit has not: the sunken plates behind the bar's groups, the joined groups (his .seg:
    parts 1 apart, square inner corners, 6 round outer corners, one shadow on the group), the top bar's icons (Undo,
    Redo, the gear) and the bar's eye, the Arp button's lamp. Ice follows his light page; Fresh the same shapes in his
    first dark page's colours. Each draws only its shape: the lettering is the caller's.
*/
namespace coolsynth::kit::bar
{
    /** The colours these parts need that the palette has no name for. */
    namespace colour
    {
        /** A sunken plate's inner shadow: his 0 1px 2px rgba(31,42,49,.24); Fresh the dark page's shadow ink, black at .5. */
        inline juce::Colour plateShadow(const Palette& p) { return p.light ? juce::Colour(31, 42, 49).withAlpha(0.24f) : juce::Colours::black.withAlpha(0.5f); }
        /** Save's and Revert's words while nothing is edited: his #8a99a3; Fresh his dark page's off ink, #74858f. */
        inline juce::Colour notEditedInk(const Palette& p) { return p.light ? juce::Colour(0xff8a99a3) : juce::Colour(0xff74858f); }
        /** The Arp button's lamp: the sources' pink when on (the owner's pick, D604), his dark off grey #5d6d78 when off;
            the top bar is dark in both looks. */
        inline juce::Colour lamp(bool on) { return on ? juce::Colour(0xffff3d7a) : juce::Colour(0xff5d6d78); }
        /** A pinned place's x: his .x #3f4d57; Fresh the dim ink. */
        inline juce::Colour crossInk(const Palette& p) { return p.light ? juce::Colour(0xff3f4d57) : p.dim; }
        /** A pinned place's tag ground: his #141b20 in both looks. */
        inline juce::Colour tagGround() { return juce::Colour(0xff141b20); }
        /** 0.33.0 (D653, the drawing title-bar-2026-12-22): the navigation's buttons in the top bar, a step lighter than
            their recess (the bar's well tone): the track tone #2b3740, both looks. */
        inline juce::Colour navButton() { return juce::Colour(0xff2b3740); }
        /** The words on the picked layer's pale half: Ice #0d1114 on #aedcf2, Fresh the bar's ink on #2c4554. */
        inline juce::Colour pickedInk(const Palette& p) { return p.light ? juce::Colour(0xff0d1114) : p.topInk; }
        /** The words on the chosen view's half, filled in the bar's light ink: #0d1114. */
        inline juce::Colour chosenInk() { return juce::Colour(0xff0d1114); }
        /** The lamps of Matrix, Controls, Keys and the bar's Arp (the owner's pick, D653): a soft cyan-white #b8ecff lit,
            a dim dot #3a4852 off. */
        inline juce::Colour navLamp(bool on) { return on ? juce::Colour(0xffb8ecff) : juce::Colour(0xff3a4852); }
    }

    /** 0.33.0 (D653): a lamp of the top bar, 7 across, lit with a small glow (his 0 0 5px at 70 %). */
    inline void navLamp(juce::Graphics& g, juce::Point<float> centre, bool on)
    {
        const auto dot = juce::Rectangle<float>(7.0f, 7.0f).withCentre(centre);
        if (on)
        {
            juce::Path round;
            round.addEllipse(dot);
            drawPathShadow(g, colour::navLamp(true).withAlpha(0.7f), 5, round);
        }
        g.setColour(colour::navLamp(on));
        g.fillEllipse(dot);
        noteDrawn("lamp", dot, on ? "on" : "off");
    }

    /** 0.33.0 (D653): a recess of the top bar's navigation, the bar's well tone, 8 round, the dark look's inset shadow
        (0 1px 2px at .5). */
    inline void navRecess(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area)
    {
        noteDrawn("plate", area, "recess");
        juce::Path plate;
        plate.addRoundedRectangle(area, 8.0f);
        g.setColour(skin.colours.topButton);
        g.fillPath(plate);
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(plate);
        juce::Path outside;
        outside.addRectangle(area.expanded(8.0f));
        outside.addRoundedRectangle(area, 8.0f);
        outside.setUsingNonZeroWinding(false);
        outside.applyTransform(juce::AffineTransform::translation(0.0f, 1.0f));
        drawPathShadow(g, juce::Colours::black.withAlpha(0.5f), 2, outside);
    }

    /** 0.33.0: a navigation button's shadow (his 0 1px 2px rgba(0,0,0,.45)), drawn under it. */
    inline void navShadow(juce::Graphics& g, juce::Rectangle<float> area, bool first, bool last)
    {
        juce::Path outline;
        outline.addRoundedRectangle(area.getX(), area.getY() + 1.0f, area.getWidth(), area.getHeight(), 6.0f, 6.0f, first, last, first, last);
        drawPathShadow(g, juce::Colours::black.withAlpha(0.45f), 2, outline);
    }

    /** One part of a joined group: `area` with its left corners round (`first`), its right ones (`last`), or both. */
    inline juce::Path part(juce::Rectangle<float> area, bool first, bool last, float corner = 6.0f)
    {
        juce::Path p;
        p.addRoundedRectangle(area.getX(), area.getY(), area.getWidth(), area.getHeight(), corner, corner, first, last, first, last);
        return p;
    }

    /** His .b shadow on a joined group (0 1px 2px in the shadow ink at the button's share): the group's outline 1 down,
        blurred by 2. Drawn under the parts. */
    inline void groupShadow(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> group, float corner = 6.0f)
    {
        const auto& p = skin.colours;
        if (p.buttonNear <= 0.0f)
            return;
        juce::Path outline;
        outline.addRoundedRectangle(group.translated(0.0f, 1.0f), corner);
        drawPathShadow(g, p.shadowInk.withAlpha(p.buttonNear), 2, outline);
    }

    /** A sunken plate (his bar's groups' ground): the strip's colour, 8 round, the inner shadow 0 1px 2px at its top. */
    inline void sunkenPlate(juce::Graphics& g, const Skin& skin, juce::Rectangle<float> area, float corner = 8.0f)
    {
        noteDrawn("plate", area, "sunken");
        juce::Path plate;
        plate.addRoundedRectangle(area, corner);
        g.setColour(skin.colours.strip);
        g.fillPath(plate);
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(plate);
        // the inset shadow: what lies outside the plate, 1 down, blurred, seen only inside it
        juce::Path outside;
        outside.addRectangle(area.expanded(8.0f));
        outside.addRoundedRectangle(area, corner);
        outside.setUsingNonZeroWinding(false);
        outside.applyTransform(juce::AffineTransform::translation(0.0f, 1.0f));
        drawPathShadow(g, colour::plateShadow(skin.colours), 2, outside);
    }

    /** His Undo icon (a 14 square: the head M5.2 2.6 L2.4 5.4 L5.2 8.2, the stem M2.8 5.4 H8.3, a half turn of 3.3 down
        to 8.3 12, H5.6; 1.7 wide, round), centred in `area`; Redo the same turned left for right. */
    inline void undoIcon(juce::Graphics& g, juce::Colour ink, juce::Rectangle<float> area, bool redo)
    {
        juce::Path head, stem;
        head.startNewSubPath(5.2f, 2.6f);
        head.lineTo(2.4f, 5.4f);
        head.lineTo(5.2f, 8.2f);
        stem.startNewSubPath(2.8f, 5.4f);
        stem.lineTo(8.3f, 5.4f);
        stem.addCentredArc(8.3f, 8.7f, 3.3f, 3.3f, 0.0f, 0.0f, juce::MathConstants<float>::pi, false);
        stem.lineTo(5.6f, 12.0f);
        auto place = juce::AffineTransform::translation(area.getCentreX() - 7.0f, area.getCentreY() - 7.0f);
        if (redo)
            place = juce::AffineTransform::scale(-1.0f, 1.0f, 7.0f, 7.0f).followedBy(place);
        g.setColour(ink);
        g.strokePath(head, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), place);
        g.strokePath(stem, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), place);
        noteDrawn("mark", juce::Rectangle<float>(14.0f, 14.0f).withCentre(area.getCentre()), redo ? "redo" : "undo");
    }

    /** His gear (15 across, a 14 box: a ring of radius 4.7, 2.6 wide, dashed 1.9 and 1.79 and turned -14 degrees, round a
        ring of radius 3.2, 1.7 wide), centred in `area`. */
    inline void gearIcon(juce::Graphics& g, juce::Colour ink, juce::Rectangle<float> area)
    {
        const float s = 15.0f / 14.0f;
        const auto c = area.getCentre();
        juce::Path teeth, ring, cut;
        ring.addEllipse(-4.7f, -4.7f, 9.4f, 9.4f);
        // SVG starts a circle's dashes at its right, turning clockwise on the screen; JUCE's ellipse starts at its top
        ring.applyTransform(juce::AffineTransform::rotation(juce::degreesToRadians(90.0f - 14.0f)));
        const float dashes[] { 1.9f, 1.79f };
        juce::PathStrokeType(2.6f).createDashedStroke(cut, ring, dashes, 2);
        teeth = cut;
        juce::Path hub;
        hub.addEllipse(-3.2f, -3.2f, 6.4f, 6.4f);
        const auto place = juce::AffineTransform::scale(s).translated(c.x, c.y);
        g.setColour(ink);
        g.fillPath(teeth, place);
        g.strokePath(hub, juce::PathStrokeType(1.7f), place);
        noteDrawn("mark", juce::Rectangle<float>(15.0f, 15.0f).withCentre(c), "gear");
    }

    /** His eye (18 by 12: the lids M1 6 C3.4 2.4 6.1 1 9 1 S14.6 2.4 17 6 C14.6 9.6 11.9 11 9 11 S3.4 9.6 1 6 Z, 1.5 wide,
        the pupil 2.4 round at 9 6), from `area`'s top left. */
    inline void eyeIcon(juce::Graphics& g, juce::Colour ink, juce::Rectangle<float> area)
    {
        juce::Path lids;
        lids.startNewSubPath(1.0f, 6.0f);
        lids.cubicTo(3.4f, 2.4f, 6.1f, 1.0f, 9.0f, 1.0f);
        lids.cubicTo(11.9f, 1.0f, 14.6f, 2.4f, 17.0f, 6.0f); // S: the first control mirrored
        lids.cubicTo(14.6f, 9.6f, 11.9f, 11.0f, 9.0f, 11.0f);
        lids.cubicTo(6.1f, 11.0f, 3.4f, 9.6f, 1.0f, 6.0f);
        lids.closeSubPath();
        const auto place = juce::AffineTransform::translation(area.getX(), area.getY());
        g.setColour(ink);
        g.strokePath(lids, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded), place);
        g.fillEllipse(area.getX() + 9.0f - 2.4f, area.getY() + 6.0f - 2.4f, 4.8f, 4.8f);
        noteDrawn("mark", area, "eye");
    }

    /** The Arp button's lamp: 7 across. */
    inline void lampDot(juce::Graphics& g, juce::Point<float> centre, bool on)
    {
        const auto dot = juce::Rectangle<float>(7.0f, 7.0f).withCentre(centre);
        g.setColour(colour::lamp(on));
        g.fillEllipse(dot);
        noteDrawn("lamp", dot, on ? "on" : "off");
    }
}
