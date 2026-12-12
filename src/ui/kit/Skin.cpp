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

        /** The whole window's parts that are the same in both themes (coolsynth-etched-window.html). */
        void windowParts(Palette& p)
        {
            p.capDrop = juce::Colours::black.withAlpha(0.55f); // the low bevel's 0 1px 0 rgba(0,0,0,.55) (D407)
            p.wellEdge = C(0xff050506);   // .well border
            p.wellInk = C(0xffffb35c);    // .well
            p.wellName = C(0xfff1ebde);   // .well.name
            p.wellUnit = C(0xff8f9196);   // .well i
            p.wellHint = C(0xff7d7f84);   // the search field's empty text
            p.lensOn = C(0xffffb067);     // .lens.on
            p.lensHalo = C(0xffff8c32).withAlpha(0.3f);
            p.keysGround = C(0xff0c0c0d); // .keys
            p.whiteKeyTop = C(0xfffbfaf6);
            p.whiteKeyBottom = C(0xffe6e2d8);
            p.blackKey = C(0xff141416);
            p.glassGround = C(0xff07080a); // picture(): the glass, its screen, ink, arrows, the tags' lettering
            p.glassScreen = C(0xff161c22);
            p.glassInk = C(0xffd9d3c4);
            p.glassAmber = C(0xffffb35c);
            p.glassTagInk = C(0xff14110c);
            p.glassSource = C(0xfff0803a); // G.gen, G.shp, G.fx, G.amp
            p.glassFilter = C(0xffe9bd4a);
            p.glassEffect = C(0xffe0603f);
            p.glassAmp = C(0xffe9e4d8);
            p.hotTop = C(0xffee8c48);     // .cap2.hot in the low bevel (D407, coolsynth-etched-buttons.html look 1)
            p.hotBottom = C(0xffde7632);
            p.hotEdge = C(0xff5a2607);
            p.hotInk = C(0xff1d0f05);
            p.barTint = C(0x4de8742a);    // a compact card's bar fill, rgba(232,116,42,.30): 76.5 of 255 rounded as a browser does (D414)
        }
    }

    float contrastRatio(juce::Colour a, juce::Colour b)
    {
        const float x = luminanceOf(a), y = luminanceOf(b);
        return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f);
    }

    Palette graphite()
    {
        Palette p;
        p.desk = C(0xff0b0c0e);       // the page around the slice
        p.panel = C(0xff26272a);      // --bg
        p.panelEdge = C(0xff0d0d0e);  // --edge
        p.panelLit = C(0xff3a3b3f);   // .frame inset 0 1px 0
        p.plate = C(0xff1b1c1f);      // --card
        p.strip = C(0xff1f2023);      // --panel
        p.plateEdge = C(0xff3a362f);  // --line
        p.line = C(0xff3a362f);       // --line (and --track, the same)
        p.ink = C(0xffe9e4d8);        // --text, --print
        p.dim = C(0xff9a917f);        // --dim
        p.number = C(0xffe8a15c);     // .kv, .bar em; --amber
        p.numberOnKnob = p.number;
        p.screen = C(0xff0e0e0f);     // --screen
        p.barGround = C(0xff0e0e0f);  // .bar: --screen
        p.barFill = C(0xff4a4438);    // --barfill
        p.knobLit = C(0xff3b3b3d);    // #gHard
        p.knobMid = C(0xff161617);
        p.knobDark = C(0xff0a0a0a);
        p.knobEdge = C(0xff050505);   // --knobedge
        p.pointer = C(0xfff4f1ea);    // --ptr
        p.live = C(0xfff4f1ea);       // .klive: --ptr
        p.tick = C(0xffb9ad94);       // .ktick
        p.paleLine = C(0xffb9ad94);   // --printdim
        p.trace = C(0xff8a6f45);      // .traces
        p.lampOn = C(0xffff3b28);     // --lamp
        p.lampOff = C(0xff5a2a20);    // the window's --lensoff
        p.alarm = C(0xffff6a58);      // NO AUDIO's red on graphite (5.3 to 1 on the bar)
        p.alarmOnDark = p.alarm;
        p.onTag = C(0xff1a120c);      // --ontag
        p.source = C(0xffe8742a);     // --gen
        p.filter = C(0xffe3b341);     // DARK --shp
        p.effect = C(0xffd8553a);     // the window's --fx
        p.valueBand = C(0xffe8742a);  // --gen
        // DARK --m1, --m2, --m3 (the third a stand-in); 4 to 8 as approved on coolsynth-etched-macros.html (D380)
        p.macro = { C(0xff6db7ff), C(0xff9fd06a), C(0xff7fd3e8), C(0xfff060e8), C(0xffff8496), C(0xffffb890), C(0xfff2ea6a), C(0xff7ef0b4) };
        p.envelope = C(0xffb3a1f2);   // DARK --env
        p.lfo = C(0xff5cc4b8);        // DARK --lfo
        p.brush = 0.012f;
        p.light = false;
        p.plateLit = 0.07f;
        p.plateNear = 0.55f;
        p.plateFar = 0.22f;
        p.floatNear = 0.45f;
        p.floatFar = 0.2f;
        p.boxEdge = C(0xff6e675a);    // --edge2 (D421)
        p.glassLine = 0.13f;
        windowParts(p);
        p.capTop = C(0xff3d3e43);     // --captop
        p.capBottom = C(0xff232427);  // --capbottom
        p.capEdge = C(0xff08090a);    // --capedge
        p.capInk = C(0xffe7e5df);     // --capink
        p.capLit = juce::Colours::white.withAlpha(0.14f); // --caplit
        p.selection = C(0xffe8742a).withAlpha(0.2f);      // --sel
        p.dash = C(0xffe9e4d8).withAlpha(0.36f);          // --dash
        p.stripe = juce::Colours::white.withAlpha(0.03f); // --stripe
        p.barFill2 = C(0xff6a6253);   // --barfill2
        p.screenInk = C(0xffe9e4d8);  // --scrink
        p.cellNumber = C(0xffee7a30); // WP16's --pnum (--gen, #e8742a) a touch lighter: 4.5:1 on the etched stripe too
        p.cellRing = p.ink;           // the Matrix grid's chosen knob ringed in ink (WP27 repair; before --printdim, the ticks' colour)
        p.cellDot = C(0xffb9ad94);    // --pdot: --printdim
        p.cellDotRim = C(0xff050505); // --pdotrim: --knobedge
        p.socket = juce::Colours::black.withAlpha(0.3f); // .sock
        return p;
    }

    Palette silver()
    {
        Palette p;
        p.desk = C(0xff0b0c0e);
        p.panel = C(0xffc3c6c9);      // SILVER --bg
        p.panelEdge = C(0xff7c8187);  // --edge
        p.panelLit = juce::Colours::white.withAlpha(0.6f); // .frame inset 0 1px 0 rgba(255,255,255,.6)
        p.plate = C(0xffe2e4e6);      // --card
        p.strip = C(0xffd5d8db);      // --panel
        p.plateEdge = C(0xff8a8f95);  // --line
        p.line = C(0xff8a8f95);       // --line (and --track, the same)
        p.ink = C(0xff16181b);        // --text, --print
        p.dim = C(0xff41464d);        // --dim
        p.number = C(0xff7a3a04);     // .kv, .bar em: darker for 4.5 to 1 on the light ground (D465; was #9a4a06)
        p.numberOnKnob = C(0xff9a4a06); // the old one on a dark knob, where the new would drop to 2.30 to 1 (D465)
        p.screen = C(0xff0e0e0f);     // --screen, unchanged on silver
        p.barGround = C(0xfff1f2f3);  // .bar background
        p.barFill = C(0xffbcc0c5);    // --barfill
        p.knobLit = C(0xff3b3b3d);    // the knob is the same on both
        p.knobMid = C(0xff161617);
        p.knobDark = C(0xff0a0a0a);
        p.knobEdge = C(0xff050505);
        p.pointer = C(0xfff4f1ea);
        p.live = C(0xff16181b);       // .klive
        p.tick = C(0xff5d6268);       // .ktick
        p.paleLine = C(0xff5d6268);   // --printdim
        p.trace = C(0xff8f949a);      // .traces
        p.lampOn = C(0xffff3b28);
        p.lampOff = C(0xff8b6f66);    // .lt --lensoff
        p.alarm = C(0xffa01208);      // NO AUDIO's red on silver (4.7 to 1 on the bar)
        p.alarmOnDark = C(0xffff6a58); // graphite's: the glass is dark in both looks
        p.onTag = C(0xff1a120c);
        p.source = C(0xffe8742a);
        p.filter = C(0xffe3b341);
        p.effect = C(0xffd8553a);
        p.valueBand = C(0xffe8742a);
        // SILVER --m1, --m2, --m3 (the third a stand-in); 4 to 8 as approved on coolsynth-etched-macros.html (D380)
        p.macro = { C(0xff2a84ff), C(0xff2fb24a), C(0xff10a8d8), C(0xffc81ac0), C(0xffd8304e), C(0xff96582a), C(0xff7d7d00), C(0xff008f66) };
        p.envelope = C(0xff6548c8);
        p.lfo = C(0xff0a756d);
        p.brush = 0.09f;
        p.light = true;
        p.plateLit = 0.85f;
        p.plateNear = 0.24f;
        p.plateFar = 0.1f;
        p.floatNear = 0.26f;
        p.floatFar = 0.11f;
        p.boxEdge = C(0xff0e0f11);    // .lt --edge2 (D421)
        p.glassLine = 0.75f;
        windowParts(p);
        p.capTop = C(0xfffbfbfc);     // .lt --captop
        p.capBottom = C(0xffd5d8db);  // --capbottom
        p.capEdge = C(0xff7c8187);    // --capedge
        p.capInk = C(0xff16181b);     // --capink
        p.capLit = C(0xffffffff);     // --caplit
        p.selection = C(0xffe8742a).withAlpha(0.28f);     // --sel
        p.dash = C(0xff16181b).withAlpha(0.38f);          // --dash
        p.stripe = juce::Colours::black.withAlpha(0.045f); // --stripe
        p.barFill2 = C(0xff9aa0a8);   // .lt --barfill2
        p.screenInk = C(0xffe9e4d8);  // --scrink, not changed by .lt
        p.cellNumber = C(0xff7a3a04); // WP16's .lt --pnum: a darker orange, new
        p.cellRing = C(0xff16181b);   // --psel: --text
        p.cellDot = C(0xff16181b);    // --pdot: --text
        p.cellDotRim = C(0xffe2e4e6); // --pdotrim: --card
        p.socket = juce::Colours::black.withAlpha(0.12f); // .lt .sock
        return p;
    }
}
