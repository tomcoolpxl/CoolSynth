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
        // WP29 "Fresh, the dark look"; the drawing's PAL.fresh
        Palette p;
        p.light = false;
        p.desk = C(0xff111317);        // frame
        p.panel = C(0xff111317);       // face: the frame's own
        p.plate = C(0xff14161a);       // card
        p.strip = C(0xff191b20);       // plate: the top strip's and the Macros strip's
        p.well = C(0xff0e1013);
        p.floatGround = C(0xff23262c);
        p.raisedInner = C(0xffd8d5cc); // WP34 q12 A
        p.raisedOuter = C(0xff0b0c0e);
        p.sideTabPlate = C(0xff1d2026); // WP34 q7 C: the button's plate, the off ink's edge
        p.sideTabEdge = C(0xff8b8d92);
        p.ink = C(0xffe9e6df);
        p.dim = C(0xffa3a5aa);
        p.offInk = C(0xff8b8d92);
        p.wellInk = C(0xffe9e6df);
        p.wellDim = C(0xffa3a5aa);
        p.topInk = C(0xffe9e6df);
        p.topDim = C(0xffa3a5aa);
        p.topButton = C(0xff1d2026);
        p.button = C(0xff1d2026);
        p.buttonInk = C(0xffe9e6df);
        p.buttonEdge = C(0xff1d2026);  // none drawn on Fresh: the button's own fill
        p.tabOn = C(0xffe9e6df);
        p.tabOnInk = C(0xff111317);
        p.track = C(0xff3a3f48);
        p.knobCap = C(0xff2a2e35);
        p.knobEdge = C(0xff2a2e35);    // no edge on Fresh's cap
        p.pointer = C(0xffe9e6df);
        p.hair = C(0xff3a3f48);
        p.source = C(0xfff0883e);
        p.filter = C(0xffe6c94a);
        p.amp = C(0xffd8d5cc);
        p.effect = C(0xff6fb1ff);
        p.envelope = C(0xffb3a6ee);
        p.lfo = C(0xff5fd0c0);
        p.ringEnvelope = p.envelope;
        p.ringLfo = p.lfo;
        p.laneSources = C(0xff2b2018);
        p.laneFilters = C(0xff2a2718);
        p.laneEffects = C(0xff17242f);
        p.laneAmp = C(0xff22252b);
        p.laneModulation = C(0xff221d33);
        p.labelTabs = false;
        p.labelInk = p.ink;            // Fresh letters its labels in their section's colour, on the lane
        p.amber = C(0xffffb35c);
        p.amberInk = C(0xff111317);
        p.red = C(0xffff6a58);
        p.logoSecond = C(0xfff0883e);
        p.onTag = C(0xff111317);
        p.keysGround = C(0xff0b0c0e);
        p.whiteKeyTop = C(0xfff3f1ea);
        p.whiteKeyBottom = C(0xfff3f1ea);
        p.blackKey = C(0xff111317);
        p.keyRange = C(0xfff0883e);
        p.chosenFill = 0.26f;
        p.thumb = C(0xffe9e6df);
        p.amberOnWell = C(0xffffb35c); // WP30: the step playing
        p.keyOffWell = C(0xff60646a);  // WP30: an unlit key on the Chord's screen
        p.barTrack = C(0xff262a31);    // WP32: a chip's bar
        p.barAmber = C(0xffffb35c);
        p.barTick = C(0xffe9e6df);
        p.barMark = C(0xffa3a5aa);
        p.meterTrack = C(0xff3a3f48);  // WP32: the faders' meters
        p.meterFill = C(0xff5fd0c0);
        p.meterAmber = C(0xffffb35c);
        p.meterTick = C(0xffe9e6df);
        p.meterOver = C(0xffffb35c);
        // the sound's 8 macros as picked (D380), Graphite's
        p.macro = { C(0xff6db7ff), C(0xff9fd06a), C(0xff7fd3e8), C(0xfff060e8), C(0xffff8496), C(0xffffb890), C(0xfff2ea6a), C(0xff7ef0b4) };
        p.plateNear = 0.0f;            // Fresh's cards lie flat, no shadow
        p.floatNear = 0.45f;
        p.floatFar = 0.2f;
        p.floatShadow = juce::Colours::black.withAlpha(0.6f); // q12's floatShadow: 0 8px 24px rgba(0,0,0,.6)
        p.boxEdge = C(0xff3a3f48);
        p.selection = p.source.withAlpha(0.2f);
        p.stripe = juce::Colours::white.withAlpha(0.03f);
        p.cellNumber = p.source;       // 6.9 to 1 on a card
        p.cellDot = p.dim;
        p.cellDotRim = p.well;
        p.socket = juce::Colours::black.withAlpha(0.3f);
        // WP37: the draft's blue as it is (9.1 to 9.9 to 1 on the lanes), the envelope's own purple (hue 251 to the
        // draft's 249; 6.9 to 7.4 to 1); the draft's grey's hue at 4.71 to 5.12 to 1 on every lane (its #9fb0ba, 6.7 and
        // up, read as lit)
        p.laneModulationHue = C(0xff7fd4ff);
        p.laneEnvelopeHue = p.envelope;
        p.laneIdle = C(0xff7c94a1);
        p.laneIdleInk = p.laneIdle;
        p.lfoOnPlate = p.lfo;
        p.envelopeOnPlate = p.envelope;
        sharedParts(p);
        return p;
    }

    Palette ice()
    {
        // WP29 "Ice, the pale look"; the drawing's PAL.ice
        Palette p;
        p.light = true;
        p.desk = C(0xff0b0f12);        // frame: the dark band of the top bar, the hint line and the keys
        p.panel = C(0xffcdd8de);       // face
        p.plate = C(0xffdce5ea);       // card
        p.strip = C(0xffc0ccd3);       // plates and lanes
        p.well = C(0xff141b20);
        p.floatGround = C(0xffeef3f6);
        p.raisedInner = C(0xff1f2a31); // WP34 q12 A
        p.raisedOuter = C(0xfff4f8fa);
        p.sideTabPlate = C(0xffeef3f6); // WP34 q7 C: the menus' ground, the button's edge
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
        p.buttonEdge = C(0xff5d6d78);  // 3.69 to 1 on the face (it was 2.36)
        p.tabOn = C(0xff1f2a31);
        p.tabOnInk = C(0xfff4f8fa);
        p.track = C(0xff2b3740);
        p.knobCap = C(0xffe9eff2);
        p.knobEdge = C(0xff9fb0ba);    // the pale cap's thin edge
        p.pointer = C(0xff1f2a31);
        p.hair = C(0xff7d8d97);
        p.source = C(0xffff3d7a);
        p.filter = C(0xffff8a1f);
        p.amp = C(0xfff4f8fa);
        p.effect = C(0xff19d3a2);
        p.envelope = C(0xff9d8cff);
        p.lfo = C(0xff7fd4ff);
        p.ringEnvelope = C(0xff5b45c8); // on a pale card the rings are darker (3.21 to 5.25 to 1)
        p.ringLfo = C(0xff0a756d);
        p.laneSources = C(0xffc0ccd3);
        p.laneFilters = C(0xffc0ccd3);
        p.laneEffects = C(0xffc0ccd3);
        p.laneAmp = C(0xffc0ccd3);
        p.laneModulation = C(0xffc0ccd3);
        p.labelTabs = true;
        p.labelInk = C(0xff0d1114);
        p.amber = C(0xff8a4400);       // with white lettering, 7.22 to 1; 5.65 on a card as a ring
        p.amberInk = C(0xffffffff);
        p.red = C(0xff9a1208);         // 5.20 on a lane, 6.67 on a card (it was 4.20 with #b3180c)
        p.logoSecond = C(0xffff3d7a);
        p.onTag = C(0xff0d1114);
        p.keysGround = C(0xff0b0f12);
        p.whiteKeyTop = C(0xffe9eff2);
        p.whiteKeyBottom = C(0xffe9eff2);
        p.blackKey = C(0xff0d1114);
        p.keyRange = C(0xffff8a1f);
        p.chosenFill = 0.30f;
        p.thumb = C(0xffeef3f6);
        p.amberOnWell = C(0xffffb35c); // WP30: Ice's wells are dark too
        p.keyOffWell = C(0xff686d73);
        p.barTrack = C(0xff2a343d);    // WP32: a chip's bar, on Ice's dark well too
        p.barAmber = C(0xffffb35c);
        p.barTick = C(0xffdfe7eb);
        p.barMark = C(0xff9fb0ba);
        p.meterTrack = C(0xff2b3740);  // WP32: the faders' meters, dark columns, the fills bright on them
        p.meterFill = C(0xff7fd4ff);
        p.meterAmber = C(0xffffb35c);  // on the dark column
        p.meterTick = C(0xffffffff);
        p.meterOver = C(0xff8a4400);   // the "over" triangle on the pale plate: Ice's amber
        // the macros darkened for the pale card
        p.macro = { C(0xff1f6fe0), C(0xff1f8a36), C(0xff0a7fa6), C(0xffc81ac0), C(0xffd8304e), C(0xff96582a), C(0xff7d7d00), C(0xff008f66) };
        p.plateNear = 0.3f;            // a card's 1 px shadow, in ink (the drawing's 0 1px 2px rgba(31,42,49,.3))
        p.floatNear = 0.3f;
        p.floatFar = 0.15f;
        p.floatShadow = C(0xff0d1114).withAlpha(0.45f); // q12's floatShadow: 0 8px 24px rgba(13,17,20,.45)
        p.boxEdge = C(0xff5d6d78);
        p.selection = C(0xffff3d7a).withAlpha(0.22f);
        p.stripe = juce::Colours::black.withAlpha(0.045f);
        p.cellNumber = C(0xff8a4400);  // the amber, 5.65 to 1 on a card: the sources' pink is 2.9 there
        p.cellDot = p.ink;
        p.cellDotRim = p.plate;
        p.socket = juce::Colours::black.withAlpha(0.12f);
        // WP37: the layout draft's #7fd4ff and #9d8cff as drawn; its grey #9fb0ba (1.36 to 1 on the lane) darkened in
        // its hue to 3.12 to 1, its words white at 4.78 (the label ink would be 3.71); the blue and the purple as words on
        // the card darkened in their hue to 4.54 and 4.55 to 1 (as drawn 1.29 and 2.15)
        p.laneModulationHue = C(0xff7fd4ff);
        p.laneEnvelopeHue = C(0xff9d8cff);
        p.laneIdle = C(0xff5b717f);
        p.laneIdleInk = C(0xfff4f8fa);
        p.lfoOnPlate = C(0xff006ba2);
        p.envelopeOnPlate = C(0xff5c3fff);
        sharedParts(p);
        return p;
    }
}
