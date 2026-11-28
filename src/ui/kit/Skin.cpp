#include "ui/kit/Skin.h"

#include <cmath>

namespace coolsynth::kit
{
    namespace
    {
        using C = juce::Colour;

        // ---- the contrast lifter, CoolSynth 303's ui/Theme.cpp (WCAG 2's relative luminance and contrast ratio)
        float luminanceOf(juce::Colour c)
        {
            const auto lin = [](float u) { return u <= 0.04045f ? u / 12.92f : std::pow((u + 0.055f) / 1.055f, 2.4f); };
            return 0.2126f * lin(c.getFloatRed()) + 0.7152f * lin(c.getFloatGreen()) + 0.0722f * lin(c.getFloatBlue());
        }
        float ratioOf(juce::Colour a, juce::Colour b)
        {
            const float x = luminanceOf(a), y = luminanceOf(b);
            return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f);
        }
        juce::Colour brighter(juce::Colour c, float add) { return c.withBrightness(std::min(1.0f, c.getBrightness() + add)); }
        /** An ink brought to 4.5:1 on its ground (aimed a hair over, for rounding): lighter on a dark ground, darker on a
            light one; where its own hue cannot get there, pure white or near black, whichever stands further off. */
        juce::Colour inkOn(juce::Colour ink, juce::Colour ground)
        {
            constexpr float need = 4.6f;
            if (ratioOf(ink, ground) >= need)
                return ink;
            const bool dark = luminanceOf(ground) < 0.18f;
            for (float step = 0.0f; step <= 1.0f; step += 0.01f)
            {
                const auto c = dark ? brighter(ink, step) : ink.withBrightness(std::max(0.0f, ink.getBrightness() - step));
                if (ratioOf(c, ground) >= need)
                    return c;
            }
            const juce::Colour white(0xffffffff), black(0xff101113);
            return ratioOf(white, ground) > ratioOf(black, ground) ? white : black;
        }

        /** The 303's strengthen (D352) on this palette: every ink 4.5:1 on each ground it prints on. The 303's other
            targets (a grid's keys, caps, lanes) have no counterpart in this palette. */
        void strengthen(Palette& p)
        {
            for (const auto ground : { p.panel, p.plate, p.strip, p.barGround })
                p.ink = inkOn(p.ink, ground);
            for (const auto ground : { p.panel, p.plate, p.strip })
                p.dim = inkOn(p.dim, ground);
            for (const auto ground : { p.plate, p.strip, p.barGround })
                p.number = inkOn(p.number, ground);
            for (const auto ground : { p.source, p.filter, p.effect })
                p.onTag = inkOn(p.onTag, ground);
        }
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
        p.onTag = C(0xff1a120c);      // --ontag
        p.source = C(0xffe8742a);     // --gen
        p.filter = C(0xffe3b341);     // DARK --shp
        p.effect = C(0xffd8553a);     // the window's --fx
        p.valueBand = C(0xffe8742a);  // --gen
        p.macro = { C(0xff6db7ff), C(0xff9fd06a), C(0xff7fd3e8) }; // DARK --m1, --m2, --m3 (the third a stand-in)
        p.envelope = C(0xffb3a1f2);   // DARK --env
        p.lfo = C(0xff5cc4b8);        // DARK --lfo
        p.brush = 0.012f;
        p.light = false;
        p.plateLit = 0.07f;
        p.plateNear = 0.55f;
        p.plateFar = 0.22f;
        p.floatNear = 0.45f;
        p.floatFar = 0.2f;
        p.glassLine = 0.13f;
        strengthen(p);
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
        p.number = C(0xff9a4a06);     // .kv, .bar em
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
        p.onTag = C(0xff1a120c);
        p.source = C(0xffe8742a);
        p.filter = C(0xffe3b341);
        p.effect = C(0xffd8553a);
        p.valueBand = C(0xffe8742a);
        p.macro = { C(0xff2a84ff), C(0xff2fb24a), C(0xff10a8d8) }; // SILVER --m1, --m2, --m3 (the third a stand-in)
        p.envelope = C(0xff6548c8);
        p.lfo = C(0xff0a756d);
        p.brush = 0.09f;
        p.light = true;
        p.plateLit = 0.85f;
        p.plateNear = 0.24f;
        p.plateFar = 0.1f;
        p.floatNear = 0.26f;
        p.floatFar = 0.11f;
        p.glassLine = 0.75f;
        strengthen(p);
        return p;
    }
}
