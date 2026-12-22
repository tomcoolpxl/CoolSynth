#include "ui/kit/Skin.h"

#include <cmath>

namespace coolsynth::kit
{
    namespace
    {
        using C = juce::Colour;

        // WCAG 2's relative luminance, as CoolSynth 303's ui/Theme.cpp measures it
        float luminanceOf(juce::Colour c)
        {
            const auto lin = [](float u) { return u <= 0.04045f ? u / 12.92f : std::pow((u + 0.055f) / 1.055f, 2.4f); };
            return 0.2126f * lin(c.getFloatRed()) + 0.7152f * lin(c.getFloatGreen()) + 0.0722f * lin(c.getFloatBlue());
        }

        /** The etched panel's fields that follow the new ones the same way in both looks (WP29: flat plates, no grain,
            no bevels; the drawing's names in its PAL table, coolsynth-redesign-r1.html). */
        void sharedParts(Palette& p)
        {
            p.panelEdge = p.desk;          // no frame edge: the face lies flat on the frame
            p.panelLit = juce::Colours::transparentBlack;
            p.plateEdge = p.hair;          // what still outlines with it: a hairline
            p.line = p.hair;
            p.number = p.ink;              // values are lettered in ink (F.val: Plex 10 in ink)
            p.numberOnKnob = p.ink;
            p.screen = p.well;
            p.barGround = p.well;
            p.knobLit = p.knobCap;         // the cap is flat: no lit side, no dark side
            p.knobMid = p.knobCap;
            p.knobDark = p.knobCap;
            p.tick = p.dim;                // no ticks are drawn; what borrowed their colour gets the dim ink
            p.paleLine = p.dim;
            p.trace = p.hair;
            p.lampOn = p.source;           // the power dot's and Arp's "on": a filled dot (WP28's repair)
            p.lampOff = p.offInk;
            p.valueBand = p.source;
            p.brush = 0.0f;                // no grain
            p.plateLit = 0.0f;
            p.plateFar = 0.0f;
            p.glassLine = 0.0f;
            p.capTop = p.button;           // a button: flat, 6 round
            p.capBottom = p.button;
            p.capInk = p.buttonInk;
            p.capLit = juce::Colours::transparentBlack;
            p.capDrop = juce::Colours::transparentBlack;
            p.wellEdge = p.well;
            p.wellName = p.wellInk;
            p.wellUnit = p.wellDim;
            p.wellHint = p.wellDim;
            p.lensOn = p.source;
            p.lensHalo = juce::Colours::transparentBlack;
            p.dash = p.ink.withAlpha(0.36f);
            p.glassGround = p.well;        // the live picture: a well, lettered as a well
            p.glassScreen = p.well;
            p.glassInk = p.wellInk;
            p.glassTagInk = p.onTag;
            p.glassSource = p.light ? C(0xffff3d7a) : p.source; // on a well the sources' bright colour in both looks
            p.glassFilter = p.light ? C(0xffff8a1f) : p.filter;
            p.glassEffect = p.light ? C(0xff19d3a2) : p.effect;
            p.glassAmp = p.light ? C(0xfff4f8fa) : p.amp;
            p.hotTop = p.tabOn;            // the chosen tab: ink, with the card's ground as its lettering
            p.hotBottom = p.tabOn;
            p.hotEdge = p.tabOn;
            p.hotInk = p.tabOnInk;
            p.screenInk = p.wellInk;
            p.barFill2 = p.hair;
            p.barTint = p.source.withAlpha(0.30f);
            p.cellRing = p.ink;
            p.alarmOnDark = C(0xffff6a58); // the red on a well, in both looks
            p.alarm = p.red;
            p.live = p.ink;
        }
    }

    float contrastRatio(juce::Colour a, juce::Colour b)
    {
        const float x = luminanceOf(a), y = luminanceOf(b);
        return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f);
    }

    Palette fresh()
    {
        // 0.13.0 (D560): the outside designer's dark look (look-dark.js), which is his light look with his dark
        // neutrals: the section colours, the top band, the tags, the keys and the screens as in the light look. What
        // his files do not name is derived from his dark neutrals (the menus, the dialogs, the Matrix's cells).
        Palette p;
        p.light = false;
        p.desk = C(0xff0d1114);        // the dark band round the panel: top bar, hint line, keys
        p.panel = C(0xff161c21);       // face
        p.plate = C(0xff2a343b);       // cards and buttons
        p.strip = C(0xff1e262c);       // the sections, the lanes' ground under the grain
        p.well = C(0xff0b0f12);        // screens, pills, chips
        p.floatGround = C(0xff2a343b);
        p.raisedInner = C(0xff9aabb6); // derived: his dim, a pale line inside what lies over the panel
        p.raisedOuter = C(0xff0b0f12); // derived: his well
        p.sideTabPlate = C(0xff2a343b); // derived: his button and his off ink
        p.sideTabEdge = C(0xff74858f);
        p.ink = C(0xffe4ebef);
        p.dim = C(0xff9aabb6);
        p.offInk = C(0xff74858f);
        p.wellInk = C(0xffdfe7eb);
        p.wellDim = C(0xff9fb0ba);
        p.topInk = C(0xffdfe7eb);
        p.topDim = C(0xff9fb0ba);
        p.topButton = C(0xff1a2127);
        p.button = C(0xff2a343b);
        p.buttonInk = C(0xffe4ebef);
        p.buttonEdge = juce::Colours::transparentBlack; // his buttons have no edge, a shadow instead
        p.tabOn = C(0xffe4ebef);
        p.tabOnInk = C(0xff141b20);    // 0.25.0: his chosen tab's and badges' words (DraftDark line 1130, 299)
        p.track = C(0xff0e1317);
        p.knobCap = C(0xff525f69);     // derived: the middle of his dark cap's gradient
        p.knobEdge = C(0xff525f69);
        p.pointer = C(0xffe4ebef);
        p.hair = C(0xff3c4953);
        p.source = C(0xffff3d7a);
        p.filter = C(0xffff8a1f);
        p.amp = C(0xfff4f8fa);
        p.effect = C(0xff19d3a2);
        p.envelope = C(0xff9d8cff);
        p.lfo = C(0xffffcc00);         // 0.29.0 (D633): all of Mods in the designer's #ffcc00 (was #7fd4ff, now the Arp's)
        p.arp = C(0xff7fd4ff);
        p.ringEnvelope = p.envelope;   // on his dark card the rings in their own colours
        p.ringLfo = p.lfo;
        p.laneSources = p.strip;
        p.laneFilters = p.strip;
        p.laneEffects = p.strip;
        p.laneAmp = p.strip;
        p.laneModulation = p.strip;
        p.labelTabs = true;            // his tags filled in their section's colour with dark words, as in the light look
        p.labelInk = C(0xff0d1114);
        p.amber = C(0xffffb020);       // his amber (barHot)
        p.amberInk = C(0xff0d1114);
        p.red = C(0xffff6a58);
        p.logoSecond = C(0xffffffff);  // the title white, whole
        p.onTag = C(0xff0d1114);
        p.keysGround = C(0xff0d1114);
        p.whiteKeyTop = C(0xffe9eff2);
        p.whiteKeyBottom = C(0xffe9eff2);
        p.blackKey = C(0xff0d1114);
        p.keyRange = C(0xffff8a1f);
        p.chosenFill = 0.30f;
        p.thumb = C(0xffdfe7eb);       // 0.22.0 (D597): a fader's block handle, the designer's first version
        p.thumbEdge = C(0xff0b0f12);   // 0.25.0: its 1 px edge (DraftDark line 37)
        p.amberOnWell = C(0xffffb35c);
        p.keyOffWell = C(0xff686d73);
        p.barTrack = C(0xff0e1317);
        p.barAmber = C(0xffffb020);
        p.barTick = C(0xffffffff);
        p.barMark = C(0xff9fb0ba);
        p.meterTrack = C(0xff0e1317);
        p.meterFill = C(0xff9fb0ba);
        p.meterAmber = C(0xffffb35c);
        p.meterTick = C(0xffffffff);
        p.meterOver = C(0xffffb35c);
        // the sound's 8 macros as picked (D380), the bright set for a dark card
        p.macro = { C(0xff6db7ff), C(0xff9fd06a), C(0xff7fd3e8), C(0xfff060e8), C(0xffff8496), C(0xffffb890), C(0xfff2ea6a), C(0xff7ef0b4) };
        p.plateNear = 0.5f;            // 0.25.0: his cards and buttons, 0 1px 2px rgba(0,0,0,.5) (DraftDark line 19, 28)
        p.buttonNear = 0.5f;
        p.shadowInk = juce::Colours::black;
        p.floatNear = 0.45f;
        p.floatFar = 0.2f;
        p.floatShadow = juce::Colours::black.withAlpha(0.6f);
        p.boxEdge = C(0xff3c4953);     // derived: his hair
        p.selection = p.source.withAlpha(0.22f);
        p.picked = C(0xff2c4554);        // 0.32.0 (D647): the picked layer's plate on the strip, the Arp's blue deep over the dark track tone
        p.stripe = juce::Colours::white.withAlpha(0.03f);
        p.cellNumber = p.source;
        p.cellDot = p.dim;
        p.cellDotRim = p.well;
        p.socket = juce::Colours::black.withAlpha(0.3f);
        p.laneModulationHue = C(0xffffcc00); // 0.29.0 (D633)
        p.laneEnvelopeHue = C(0xff9d8cff);
        p.laneIdle = C(0xff9fb0ba);
        p.laneIdleInk = C(0xff0d1114);
        p.lfoOnPlate = p.lfo;
        p.envelopeOnPlate = p.envelope;
        p.labelFill = C(0xfff4f8fa);   // his lanePlainStrip: the plain tags light on the dark strip
        p.levelFill = C(0xff9fb0ba);
        p.dotRing = C(0xff0b0f12);     // his cardDotEdge
        p.optionOffInk = C(0xff74858f);
        p.fadersLine = C(0xff3c4953);
        p.tagShadow = 0.0f;            // no shadows under the name tags
        p.patternOpacity = 0.75f;      // patternDark.png at 75 % over #1e262c
        p.smallFill = C(0xff36424b);   // 0.13.2: his smallFill, combineFill, combineOffFill, offArc, envelope arc
        p.combineFill = C(0xff4d2637);
        p.combineOffFill = C(0xff2f3a41); // 0.25.0: DraftDark line 826
        p.offArc = C(0xff7f909b);      // 0.25.0: his HUE.off (DraftDark line 611)
        p.envelopeArc = C(0xffb9a8ff);
        // 0.25.0 (D604): the first dark page's values for the parts named in Skin.h
        p.plateLine = juce::Colours::white.withAlpha(0.07f);
        p.page = C(0xff050708);
        p.plusFill = C(0xff1e262c);
        p.plusDash = C(0xff5d6d78);
        p.plusInk = C(0xff9aabb6);
        p.pinnedPlace = C(0xff252d33);
        p.pinnedEmptyFill = C(0xff3c4953);
        p.pinnedEmptyDots = C(0xff7f909b);
        p.badgeInk = C(0xff141b20);
        p.seqHue = C(0xffb6e04a);      // 0.29.0 (D633): the step sequencer's lime, apart from the LFOs' yellow (was #ffd166)
        p.seqOnPlate = p.seqHue;       // on his dark card in its own colour
        p.ringSeq = p.seqHue;
        p.volumeFill = C(0xff19d3a2);
        p.nameWell = C(0xff1a2127);
        p.scopeTrace = C(0xfff4f8fa);
        sharedParts(p);
        return p;
    }

    Palette ice()
    {
        // 0.13.0 (D560): the outside designer's light look (look-light.js), his colours over Ice; Ice's own where his
        // file names none, the pale menus derived from his lightest neutral
        Palette p;
        p.light = true;
        p.desk = C(0xff0d1114);        // the dark band round the panel: top bar, hint line, keys
        p.panel = C(0xffcdd8de);       // face
        p.plate = C(0xffdce5ea);       // cards and buttons
        p.strip = C(0xffc0ccd3);       // the sections, the lanes' ground under the grain
        p.well = C(0xff141b20);
        p.floatGround = C(0xfff4f8fa); // derived: his lightest neutral (labelFill, tabOnInk)
        p.raisedInner = C(0xff1f2a31);
        p.raisedOuter = C(0xfff4f8fa);
        p.sideTabPlate = C(0xfff4f8fa); // derived as the menus
        p.sideTabEdge = C(0xff5d6d78);
        p.ink = C(0xff1f2a31);
        p.dim = C(0xff3f4d57);
        p.offInk = C(0xff53626c);
        p.wellInk = C(0xffdfe7eb);
        p.wellDim = C(0xff9fb0ba);
        p.topInk = C(0xffdfe7eb);
        p.topDim = C(0xff9fb0ba);
        p.topButton = C(0xff1a2127);
        p.button = C(0xffdce5ea);
        p.buttonInk = C(0xff1f2a31);
        p.buttonEdge = juce::Colours::transparentBlack; // his buttons have no edge, a shadow and a light top line instead
        p.tabOn = C(0xff1f2a31);
        p.tabOnInk = C(0xfff4f8fa);
        p.track = C(0xff2b3740);
        p.knobCap = C(0xffe9eff2);
        p.knobEdge = C(0xff9fb0ba);
        p.pointer = C(0xff2b363f);
        p.hair = C(0xffb4c0c8);
        p.source = C(0xffff3d7a);
        p.filter = C(0xffff8a1f);
        p.amp = C(0xfff4f8fa);
        p.effect = C(0xff19d3a2);
        p.envelope = C(0xff9d8cff);
        p.lfo = C(0xffffcc00);          // 0.29.0 (D633): all of Mods in the designer's #ffcc00 (was #7fd4ff, now the Arp's)
        p.arp = C(0xff7fd4ff);
        p.ringEnvelope = C(0xff5b45c8); // on a pale card the rings are darker (3.21 to 5.25 to 1)
        p.ringLfo = C(0xff7a6200);      // 0.29.0: the yellow darkened in its hue, as lfoOnPlate (was #0a756d)
        p.laneSources = p.strip;
        p.laneFilters = p.strip;
        p.laneEffects = p.strip;
        p.laneAmp = p.strip;
        p.laneModulation = p.strip;
        p.labelTabs = true;
        p.labelInk = C(0xff0d1114);
        p.amber = C(0xff8a4400);       // with white lettering, 7.22 to 1; 5.65 on a card as a ring
        p.amberInk = C(0xffffffff);
        p.red = C(0xff9a1208);
        p.logoSecond = C(0xffffffff);  // the title white, whole
        p.onTag = C(0xff0d1114);
        p.keysGround = C(0xff0d1114);
        p.whiteKeyTop = C(0xffe9eff2);
        p.whiteKeyBottom = C(0xffe9eff2);
        p.blackKey = C(0xff0d1114);
        p.keyRange = C(0xffff8a1f);
        p.chosenFill = 0.30f;
        p.thumb = C(0xffeef3f6);       // 0.22.0 (D597): a fader's block handle, the designer's first version (his 12 and 13
        p.thumbEdge = C(0xff05080a);   // Dec light exports), a 1 px edge; 0.25.0: the newest page's edge (Consolidate line 39)
        p.amberOnWell = C(0xffffb35c);
        p.keyOffWell = C(0xff686d73);
        p.barTrack = C(0xff2b3740);
        p.barAmber = C(0xffffb020);    // his barHot
        p.barTick = C(0xffffffff);
        p.barMark = C(0xff9fb0ba);
        p.meterTrack = C(0xff2b3740);
        p.meterFill = C(0xff9fb0ba);
        p.meterAmber = C(0xffffb35c);
        p.meterTick = C(0xfff4f8fa);   // 0.25.0: his peak mark (Consolidate line 115)
        p.meterOver = C(0xff8a4400);
        // the macros darkened for the pale card
        p.macro = { C(0xff1f6fe0), C(0xff1f8a36), C(0xff0a7fa6), C(0xffc81ac0), C(0xffd8304e), C(0xff96582a), C(0xff7d7d00), C(0xff008f66) };
        p.plateNear = 0.25f;           // his cards: 0 1px 2px rgba(31,42,49,.25) and a light line inside the top
        p.buttonNear = 0.3f;           // his buttons: 0 1px 2px rgba(31,42,49,.3), the same light line
        p.shadowInk = C(0xff1f2a31);
        p.floatNear = 0.3f;
        p.floatFar = 0.15f;
        p.floatShadow = C(0xff0d1114).withAlpha(0.45f);
        p.boxEdge = C(0xff5d6d78);
        p.selection = C(0xffff3d7a).withAlpha(0.22f);
        p.picked = C(0xffaedcf2);        // 0.32.0 (D647): the picked layer's plate on the strip, the Arp's blue (#7fd4ff) paled, lighter than the plate's track tone
        p.stripe = juce::Colours::black.withAlpha(0.045f);
        p.cellNumber = C(0xff8a4400);
        p.cellDot = p.ink;
        p.cellDotRim = p.plate;
        p.socket = juce::Colours::black.withAlpha(0.12f);
        p.laneModulationHue = C(0xffffcc00); // 0.29.0 (D633)
        p.laneEnvelopeHue = C(0xff9d8cff);
        p.laneIdle = C(0xff9fb0ba);    // his grey strip with dark words
        p.laneIdleInk = C(0xff0d1114);
        p.lfoOnPlate = C(0xff7a6200);  // 0.29.0: the yellow's hue darkened, 4.6 to 1 on the card (was #006ba2)
        p.envelopeOnPlate = C(0xff5c3fff);
        p.labelFill = C(0xfff4f8fa);
        p.levelFill = C(0xff9fb0ba);
        p.dotRing = C(0xff1f2a31);
        p.optionOffInk = C(0xff7d8c96);
        p.fadersLine = C(0xff9fb0ba);
        p.tagShadow = 1.0f;            // 0.25.0: his two, 1.5px 0 2px -0.5px rgba(31,42,49,.25) and 4px 0 6px -3px rgba(31,42,49,.45)
        p.patternOpacity = 1.0f;
        p.smallFill = C(0xffc3cfd6);   // 0.13.2: his smallFill, combineFill, combineOffFill, offArc, envelope arc
        p.combineFill = C(0xffe6b9c8);
        p.combineOffFill = C(0xffd3dde3);
        p.offArc = C(0xff7f909b);
        p.envelopeArc = C(0xffb9a8ff);
        // 0.25.0 (D604): the newest light page's values for the parts named in Skin.h
        p.plateLine = C(0xfff3f7f9);
        p.page = C(0xff050708);
        p.plusFill = C(0xffc0ccd3);
        p.plusDash = C(0xff5d6d78);
        p.plusInk = C(0xff3a4852);
        p.pinnedPlace = C(0xffc0ccd3);
        p.pinnedEmptyFill = C(0xffbdcbd2);
        p.pinnedEmptyDots = C(0xff7f909b);
        p.badgeInk = C(0xffffffff);
        p.seqHue = C(0xffb6e04a);      // 0.29.0 (D633): the step sequencer's lime on a well (was #ffd166)
        p.seqOnPlate = C(0xff5a8a1a);  // the lime darkened in its hue, 3.2 to 1 on the card's #dce5ea
        p.ringSeq = p.seqOnPlate;
        p.volumeFill = C(0xff19d3a2);
        p.nameWell = C(0xff1a2127);
        p.scopeTrace = C(0xfff4f8fa);
        sharedParts(p);
        return p;
    }
}
