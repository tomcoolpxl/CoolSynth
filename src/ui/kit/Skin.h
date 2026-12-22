#pragma once

#include <juce_graphics/juce_graphics.h>

#include <array>

/*
    The skin (D375, WP01): one object per window, handed to all paint code by reference. No global colours: in a host,
    two CoolSynth windows may differ. Its colours are 0.10.0's two looks, Fresh and Ice, as the build drawing
    docs/design/mockups/coolsynth-redesign-r1.html names them (WP29 "The palettes"); the etched panel's fields keep
    their names and carry the new colours, so every part drawn before the redesign wears the new look.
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
        float floatNear, floatFar;      // under what floats, black: 5 down, then 11 down (the drag's ghost, the dialogs)
        juce::Colour floatShadow;       // a raised box's soft shadow (q12, 0 8px 24px): Fresh black .6, Ice #0d1114 .45
        juce::Colour boxEdge;           // a dialog's or small box's edge (D421, --edge2 of coolsynth-etched-questions-5.html)
        float glassLine;                // the light line under a display, white

        // The whole window's own parts (D375, WP04): coolsynth-etched-window.html's rules for .cap2, .well, .lens,
        // .it, .keys and the live picture's glass, as that drawing gives them (its ".sk-etched" and ".lt" lines).
        juce::Colour capTop, capBottom, capEdge, capInk, capLit, capDrop;   // a button: its two ends, edge, lettering, top line, shadow
        juce::Colour wellEdge, wellInk, wellName, wellUnit, wellHint;       // a display: its edge, numbers, the sound's name, a unit, an empty field
        juce::Colour lensOn, lensHalo;                                      // a lit lens and its ring (an unlit one is lampOff)
        juce::Colour picked;                                                // 0.32.0: the picked layer's plate on the strip (each look its own accent)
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

        // 0.10.0's looks (WP29 "The palettes", D496 part 2): the colours the new panel adds. `panel` is the faceplate,
        // `desk` the window's ground around it (Ice: the dark band of the top bar, the hint line and the keys), `plate`
        // a card, `strip` the top strip's and the Macros strip's plates.
        juce::Colour well, wellDim;                 // screens, the scope, chain chips, modulator chips; lesser lettering on one
        juce::Colour offInk;                        // a switched-off card's words
        juce::Colour amp;                           // the Amp and Notes cards (the fourth section colour)
        juce::Colour track, knobCap;                // a knob's value track and its cap (knobEdge: the cap's thin edge on Ice)
        juce::Colour hair;                          // hairlines, the other layer's box
        juce::Colour floatGround;                   // menus and the knob's box
        juce::Colour raisedInner, raisedOuter;      // what lies over the panel (WP34, q12 A): a 1 px line inside, one outside it
        juce::Colour sideTabPlate, sideTabEdge;     // a card's side tab (WP34, q7 C): its plate and its 1 px edge
        juce::Colour topInk, topDim, topButton;     // the top bar's lettering and buttons
        juce::Colour button, buttonInk, buttonEdge; // buttons and unchosen tabs; the edge only on Ice (WP28's repair)
        juce::Colour tabOn, tabOnInk;               // the chosen tab, in ink (WP27 finding 19)
        juce::Colour ringEnvelope, ringLfo;         // a modulation's ring on a card (Ice: darker than on a well)
        juce::Colour amber, amberInk;               // MIDI learn waiting, the CPU from 60 %; lettering on amber
        juce::Colour red;                           // Missing, No audio, clip, the CPU from 90 %
        juce::Colour logoSecond;                    // "SYNTH" in the sources' colour
        juce::Colour laneSources, laneFilters, laneEffects, laneAmp, laneModulation; // the lanes' tints
        juce::Colour labelInk;                      // a lane label's lettering on its section's fill (Ice)
        bool labelTabs = false;                     // Ice: the lane labels filled in their section's colour
        juce::Colour keyRange;                      // the keyboard's range line and held keys
        float chosenFill = 0.26f;                   // a chosen chip's fill in its colour (26 % Fresh, 30 % Ice)
        juce::Colour thumb;                         // a fader's block handle (0.22.0, the designer's first version)
        juce::Colour thumbEdge;                     // its 1 px edge (Ice), transparent for none (Fresh)
        // 0.10.1 (WP30's palettes, new): the Arp's step playing on its screen (fed from 0.10.2 on), an unlit key on the
        // Chord's keyboard; both on a well
        juce::Colour amberOnWell, keyOffWell;
        // 0.10.2 (WP32 "The colours added"): a chain chip's level bar on the well, both looks dark there: its track, its
        // amber past -6 dB and the notch, the held peak tick, the -6 dB mark
        juce::Colour barTrack, barAmber, barTick, barMark;
        // 0.10.2 (WP32 "The colours added"): the four faders' meters on the strip's plate: a column (mTrack), its fill to
        // -6 dB (mFill), past it (mAmber), the held peak tick (mTick), the "over 0 dBFS" triangle on the plate (Ice's dark
        // amber on its pale plate)
        juce::Colour meterTrack, meterFill, meterAmber, meterTick, meterOver;
        // 0.11.2 (WP37, the layout draft): the Modulation lane's colour (its strip, Fresh its words and "+" tile) and the
        // Amp env and Filter env lanes' (their strips); a lane's strip with nothing in the lane on (Ice: the fill, its
        // words in laneIdleInk; Fresh: the words); an LFO's and an envelope's colour as words on a pale plate (Ice darker
        // in the same hue, Fresh their own)
        juce::Colour laneModulationHue, laneEnvelopeHue, laneIdle, laneIdleInk, lfoOnPlate, envelopeOnPlate;
        // 0.13.0 (D560, the outside designer's look-light.js and look-dark.js): the plain name tags (Always, Pinned) and
        // their words' ground; a chain chip's level fill; what the shadows under cards and buttons are cast in; the
        // on/off dot's ring; an upright switch's unlit words; the line between Always's knobs and the faders
        juce::Colour labelFill, levelFill, shadowInk, dotRing, optionOffInk, fadersLine;
        float buttonNear = 0.0f;     // a button's 1 px shadow under it, in shadowInk (light .3, dark .35)
        float tagShadow = 0.0f;      // a lane's name tag's two shadows on the lane, in shadowInk, as a share of his alphas (light 1, dark none)
        float patternOpacity = 1.0f; // the grain on the lanes and the Pinned strip (light 1, dark .75 over the strip)
        // 0.13.2 (D566, the rest of the designer's look files): a button on a card or a box (his smallFill, no shadow);
        // the combine block's fill with its mode on and Off; a switched-off card's arcs (his offArc); the Amp EG and EG
        // cards' arcs (his envelope arc)
        juce::Colour smallFill, combineFill, combineOffFill, offArc, envelopeArc;
        // 0.25.0 (D604, the designer's newest light page "Consolidate master stuff" and his first dark page): the light
        // line inside a card's and a button's top (light #f3f7f9, dark white at .07); the window's ground outside the
        // top bar, the hint line and the keys (his page, #050708 in both); a "+" place's fill, dashed edge and words;
        // the Pinned row's place, an empty place's ring fill and its dots; a number badge's digit (light white, dark
        // #141b20); the Step seq, Chaos and Drift modulators' arcs and waves (his seq); the Volume meter's fill; the
        // sound name's and the tempo's wells (his #1a2127); the scope's output trace
        juce::Colour plateLine, page, plusFill, plusDash, plusInk, pinnedPlace, pinnedEmptyFill, pinnedEmptyDots, badgeInk,
                     seqHue, volumeFill, nameWell, scopeTrace;
        // 0.29.0 (the designer's note of 20 December; D633, the owner's pick: all of Mods #ffcc00): the Arp's and the
        // Chord's own light blue (#7fd4ff, which `lfo` was before); the step sequencer's (and Chaos's and Drift's) lime
        // on a plate (seqHue is on a well) and as a modulation's ring on a card
        juce::Colour arp, seqOnPlate, ringSeq;
    };

    struct Skin
    {
        Palette colours;
        bool valueMarks = true;   // the switch in Prefs
        int revision = 0;         // raised on every change; kept images are made again when it moves
        /** The faceplate in the board's pixels (WP29): Ice lays a pale face from under the top bar to 4 above the hint
            line, 6 in from the sides, 12 round, on its dark frame; Fresh's face is its frame. The board sets it. */
        juce::Rectangle<float> face;
    };

    /** The window's measures that the slice of coolsynth-styles.html does not have (coolsynth-etched-window.html):
        four cards fit in 1280 with the little screen narrowed from 96 to 68 (the user). */
    namespace windowMeasure
    {
        inline constexpr float cardWidth = 292.0f;
        inline constexpr float screenWidth = 68.0f;
        inline constexpr float screenHeight = 70.0f;
    }

    /** The two looks (WP29, D496 part 2), never changed by code: Fresh the dark, Ice the pale; since 0.13.0 (D560) the
        outside designer's dark and light looks under the old names. A saved theme 0 (Graphite until 0.9.8) opens as
        Fresh, 1 (Silver) as Ice: the setting's number is unchanged. */
    [[nodiscard]] Palette fresh();
    [[nodiscard]] Palette ice();
    /** The look of a saved theme number: 1 Ice, anything else Fresh. */
    [[nodiscard]] inline Palette paletteFor(int theme) { return theme == 1 ? ice() : fresh(); }

    /** WCAG 2's contrast ratio of two colours (CoolSynth 303's measure, D352), from 1 to 21. A measure only: nothing
        alters a palette by it. */
    [[nodiscard]] float contrastRatio(juce::Colour a, juce::Colour b);
}
