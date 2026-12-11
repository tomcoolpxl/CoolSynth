#pragma once

#include <juce_graphics/juce_graphics.h>

#include <array>

/*
    The skin (D375, WP01): one object per window, handed to all paint code by reference. No global colours: in a host,
    two CoolSynth windows may differ. Its colours are the etched panel's as approved: graphite from the rules under
    .sk-etched in docs/design/mockups/coolsynth-styles.html with the string DARK of coolsynth-etched-arcs.html laid
    over them, silver from the string SILVER; the shadows are the "Crisp" ones of coolsynth-etched-window.html.
*/
namespace coolsynth::kit
{
    struct Palette
    {
        juce::Colour desk, panel, panelEdge, plate, plateEdge, line;            // the board and its plates
        juce::Colour ink, dim, number;                                            // lettering, small lettering, the amber numbers
        juce::Colour numberOnKnob;                                                // a choice's name drawn in a knob's dark round place (D465)
        juce::Colour screen, barGround, barFill;                                  // the little screens, a bar's ground and fill
        juce::Colour knobLit, knobMid, knobDark, knobEdge, pointer, tick, paleLine, trace;
        juce::Colour lampOn, lampOff, onTag;                                      // the red lamp lit and off, lettering on a coloured tag
        juce::Colour alarm;       // "NO AUDIO"'s red, 4.5 to 1 or better on the bar: a fault's word (0.9.6)
        juce::Colour alarmOnDark; // the same red where the ground is dark in both looks (the glass)
        juce::Colour source, filter, effect;                                      // warm: the sound's path. effect is #d8553a in both
        juce::Colour valueBand;                                                   // a card knob's value band
        std::array<juce::Colour, 8> macro;                                        // what moves: the sound's 8 macros as picked (D380)
        juce::Colour envelope, lfo;
        float brush;                                                              // the panel's fine vertical grain, as an alpha
        bool light;

        juce::Colour strip;    // the ground of the macro strip and the source chips (--panel); a card's is `plate` (--card)
        juce::Colour panelLit;  // the board's top edge, a line inside its border (.frame's inset box-shadow)
        juce::Colour live;      // the live dot on a knob (.klive)

        // The crisp shadows (#skin.sh-crisp, and .lt for silver), as alphas
        float plateLit;                 // a plate's top edge, white
        float plateNear, plateFar;      // under a plate, black: 2 down, then 4 down
        float floatNear, floatFar;      // under what floats, black: 5 down, then 11 down
        juce::Colour boxEdge;           // a dialog's or small box's edge (D421, --edge2 of coolsynth-etched-questions-5.html)
        float glassLine;                // the light line under a display, white

        // The whole window's own parts (D375, WP04): coolsynth-etched-window.html's rules for .cap2, .well, .lens,
        // .it, .keys and the live picture's glass, as that drawing gives them (its ".sk-etched" and ".lt" lines).
        juce::Colour capTop, capBottom, capEdge, capInk, capLit, capDrop;   // a button: its two ends, edge, lettering, top line, shadow
        juce::Colour wellEdge, wellInk, wellName, wellUnit, wellHint;       // a display: its edge, numbers, the sound's name, a unit, an empty field
        juce::Colour lensOn, lensHalo;                                      // a lit lens and its ring (an unlit one is lampOff)
        juce::Colour selection, dash;                                       // a chosen row, a dashed or faint edge
        juce::Colour keysGround, whiteKeyTop, whiteKeyBottom, blackKey;     // the keys
        juce::Colour glassGround, glassScreen, glassInk, glassAmber, glassTagInk;  // the live picture, the same in both themes
        juce::Colour glassSource, glassFilter, glassEffect, glassAmp;

        // The lid's open face (D375, WP05): the chosen tab (.cap2.hot, the same in both themes) and the Matrix's
        // every other row (--stripe).
        juce::Colour hotTop, hotBottom, hotEdge, hotInk;
        juce::Colour stripe;

        // The rack (D375, WP06): an amount's fill in a knob's box (--barfill2) and what the Amp and Notes cards' little
        // screens are drawn in (--scrink, the same in both themes).
        juce::Colour barFill2, screenInk;

        // A compact card's bar fill (D414): the panel's orange at 30 % over the bar's ground, the same in both themes
        // (coolsynth-etched-questions-1.html, view 1, way A2).
        juce::Colour barTint;

        // The Matrix's knob grid (WP16, D464/D465, the user on the drawing's Picked: "make orange darker and white light
        // grey"): a cell's number, the selected knob's ring, the dot at its band's end and its rim, an empty cell's socket.
        juce::Colour cellNumber, cellRing, cellDot, cellDotRim, socket;
    };

    struct Skin
    {
        Palette colours;
        bool valueMarks = true;   // the switch in Prefs
        int revision = 0;         // raised on every change; kept images are made again when it moves
    };

    /** The window's measures that the slice of coolsynth-styles.html does not have (coolsynth-etched-window.html):
        four cards fit in 1280 with the little screen narrowed from 96 to 68 (the user). */
    namespace windowMeasure
    {
        inline constexpr float cardWidth = 292.0f;
        inline constexpr float screenWidth = 68.0f;
        inline constexpr float screenHeight = 70.0f;
    }

    /** The colours as the user picked them, never changed by code. */
    [[nodiscard]] Palette graphite();
    [[nodiscard]] Palette silver();

    /** WCAG 2's contrast ratio of two colours (CoolSynth 303's measure, D352), from 1 to 21. A measure only: nothing
        alters a palette by it. */
    [[nodiscard]] float contrastRatio(juce::Colour a, juce::Colour b);
}
