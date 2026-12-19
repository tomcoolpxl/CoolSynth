#pragma once

#include "ui/kit/Skin.h"

/*
    The top card's parts (0.25.0, D604: the designer's newest light page, "Consolidate master stuff"): the card and its
    two plates, the four faders with their dark lettered caps and their meter windows, the six sliders under the
    plates, the chain's chevron and the bridge of two combined sources, the scope's padlock. Ice is his light page;
    Fresh keeps the shapes on its dark grounds. Each function draws only its part: the words beside them are the
    caller's.
*/
namespace coolsynth::kit::topCard
{
    /** The colours of these parts per look, from his page (Ice) and their dark forms (Fresh). */
    struct Colours
    {
        juce::Colour card, cardLine, plate;            // the card (#dce5ea), its light top line (#f3f7f9), a plate (#c0ccd3)
        juce::Colour groove, grooveLine, fill;         // a fader's or slider's groove (#a9b6be), the white line under it, its fill
        juce::Colour tick, tickStrong, volumeOver;     // the groove's ticks (#7e8c95), Volume's 0 dB and a centre tick, Volume past 0 dB
        juce::Colour capTop, capMiddle, capBottom;     // the dark cap's gradient, top to bottom
        juce::Colour capEdge, capLight, capInk;        // its 1 px edge, its light top line, its letter and centre line
        juce::Colour shadow;                           // what the caps' and the card's shadows are cast in
        juce::Colour meterLit, meterMiddle, meterDark; // the meter window's 135 degree glass
        juce::Colour meterEdge, meterFill, meterPeak;  // its edge, a bar's fill, the peak mark
        juce::Colour chevron, wellGround;              // the chain's chevrons and bracket; the chips' and the scope's ground
        juce::Colour lockOpen, lockShut, lockGround;   // the scope's padlock open, shut, and its ground while shut
    };
    [[nodiscard]] Colours coloursOf(const Palette&);

    /** The card: 8 round, its shadow (0 1px 2px) and its light line inside its top. */
    void drawCard(juce::Graphics&, const Skin&, juce::Rectangle<float>);
    /** A plate on the card: 8 round, flat. */
    void drawPlate(juce::Graphics&, const Skin&, juce::Rectangle<float>);

    /** A fader's groove (4 by 79, 2 round): its still part, the ground and the white line under it. */
    void drawFaderGroove(juce::Graphics&, const Skin&, juce::Rectangle<float> groove);
    /** Its moving part: the fill from the foot (Volume's past `overFrom` of the travel in the amber), the groove's inset
        shade, the four ticks at a fifth apart (Volume's top one dark), and the dark cap lettered `letter`. */
    void drawFaderMoving(juce::Graphics&, const Skin&, juce::Rectangle<float> groove, float value, bool volume,
                         const juce::String& letter, float overFrom = 63.0f / 79.0f);
    /** The cap on a vertical groove: 22 wide, 12 high, its middle on the value. */
    [[nodiscard]] juce::Rectangle<float> faderCap(juce::Rectangle<float> groove, float value);

    /** A slider's groove (64 by 4, 2 round): the ground and the white line under it. */
    void drawSliderGroove(juce::Graphics&, const Skin&, juce::Rectangle<float> groove);
    /** Its moving part: the fill (from the middle on a centred one), the shade, the ticks, the dark block handle with
        its light centre line. */
    void drawSliderMoving(juce::Graphics&, const Skin&, juce::Rectangle<float> groove, float value, bool centred);
    /** The handle on a horizontal groove: 12 wide, 22 high, its middle on the value. */
    [[nodiscard]] juce::Rectangle<float> sliderHandle(juce::Rectangle<float> groove, float value);

    /** A fader's meter window (11 by 91): the 135 degree glass, 1 px edge, 3 round. The bars are the meter's. */
    void drawMeterWindow(juce::Graphics&, const Skin&, juce::Rectangle<float> window);

    /** The chain's chevron (6 by 10, his M1 1 L5 5 L1 9, 1.5 wide, round), its middle at `centre`; `down` turned a
        quarter, pointing down. */
    void drawChevron(juce::Graphics&, juce::Colour, juce::Point<float> centre, bool down = false);
    /** The bridge of a combined source (his M0 0 H12 L20 12 L12 24 H0 Z): `area` 24 high, its point the last 8. */
    void drawBridge(juce::Graphics&, juce::Colour, juce::Rectangle<float> area);
    /** The scope's padlock (his 12 by 12 drawing), shut or open, in `colour`, its box at `area`. */
    void drawScopePadlock(juce::Graphics&, juce::Colour, juce::Rectangle<float> area, bool shut);
}
