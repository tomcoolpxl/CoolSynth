#pragma once

#include <cmath>

#include <juce_graphics/juce_graphics.h>

/*
    0.25.0 (D604): the designer's newest page ("Consolidate master stuff") in his horizontal frame: his face 10 in from
    the window's sides (margin 0 10px) with 10 of padding, so the content from 20 to 1260 (the app had 16 to 1264 from
    0.15.0, the face 6 in). Top to bottom, in the board's pixels:
    - the top bar, 0 to 48 (his header, 16 in: not this frame);
    - the top card, 20 to 1260 and 58 to 231 (his .card, 6 of padding): the chain plate and the faders plate from 64 to
      191 (his 127), the faders plate 252 wide at the right, 6 apart; the six sliders' row under them, 197 to 225;
    - the bar, 10 under the card: three sunken plates 38 high (5 of padding round 28 high buttons), 241 to 279 (0.25.1;
      242 to 280 before, 11 under the card). The left
      plate (Layer A and B, Matrix, Copy to B) from 20; the right plate (the eye, Controls, Play, Editor, Keys) ending
      on 1260; the middle plate (the sound's name group, Save and Revert) centred between them;
    - then, each 10 under what is above it: the pinned row (76: his card, 6 of padding round places 64 high, with no
      inset or plate round it), the Play lanes (204 since 0.29.0, 192 before), the editor's lanes, as the view switch shows them; the hint line
      13 under the last; the keys.
*/
namespace coolsynth::panel::topLayout
{
    /** His face's content: the window's 1280 less his margin 10 and padding 10 each side. */
    inline constexpr float faceMargin = 10.0f, facePadding = 10.0f;
    inline constexpr float left = faceMargin + facePadding, right = 1280.0f - faceMargin - facePadding; // 20 and 1260
    inline constexpr float topBarHeight = 48.0f;

    // 0.32.0 (D647, the drawing direction-2026-12-21): the navigation row 10 under the top bar, its plates 38 high (58
    // to 96); the top card 10 under it, 48 lower than before (106 to 279), so what follows keeps its place
    inline constexpr float navShift = 48.0f;
    // the top card and what it holds
    inline constexpr float cardTop = 58.0f + navShift, cardBottom = 231.0f + navShift, cardPad = 6.0f;   // 106 to 279
    inline constexpr float platesTop = cardTop + cardPad, platesBottom = 191.0f + navShift;              // 112 to 239
    inline constexpr float fadersWidth = 252.0f, platesGap = 6.0f;
    inline constexpr float slidersTop = platesBottom + 6.0f, slidersHeight = 28.0f;                      // 245 to 273
    [[nodiscard]] inline juce::Rectangle<float> card() { return { left, cardTop, right - left, cardBottom - cardTop }; }
    [[nodiscard]] inline juce::Rectangle<float> fadersPlate()
    {
        return { right - cardPad - fadersWidth, platesTop, fadersWidth, platesBottom - platesTop };
    }
    [[nodiscard]] inline juce::Rectangle<float> chainPlate()
    {
        const float x = left + cardPad;
        return { x, platesTop, fadersPlate().getX() - platesGap - x, platesBottom - platesTop };
    }
    [[nodiscard]] inline juce::Rectangle<float> slidersRow()
    {
        return { left + cardPad, slidersTop, right - left - 2.0f * cardPad, slidersHeight };
    }
    /** The Play strip's section: the top bar, the navigation row's room and the top card, to the card's foot (0.32.0;
        232 before, one pixel of ground under the card at 231). */
    inline constexpr int stripHeight = 279;

    // the bar
    // 0.25.1: his flex's 10 under the card (231), so 9 under the strip's foot (232; 0.25.0 had 10 there, 11 from the card)
    // 0.32.0: the navigation row, 10 under the top bar (the bar under the strip before, 9 under its foot)
    inline constexpr float barGap = 10.0f, barPlateHeight = 38.0f, barPad = 5.0f, buttonHeight = 28.0f;
    inline constexpr float barTop = topBarHeight + barGap;                                    // 58
    inline constexpr float buttonTop = barTop + barPad;                                       // 63
    /** The navigation row's section in the board: from the top bar's foot, its 10 of ground and the plates' 38 (48 to
        96); it lies over the strip's room for it. */
    inline constexpr int navTop = static_cast<int>(topBarHeight), navHeight = static_cast<int>(barGap + barPlateHeight);
    /** What the board adds after the strip for the bar: nothing since 0.32.0 (47 before, the bar under the card); the
        navigation row lies inside the strip's height. */
    inline constexpr int barHeight = 0;
    /** The sound's plate, measured in the app's Inter SemiBold 11 (D604): 5 + ‹ 28 + 1 + name 270 + 1 + › 28 + 8 + Save
        51 + 1 + Revert 59 + 5 = 457. */
    /** 0.32.0 (D647, the navigation row): the view and layer buttons on plates of their own from the left (Editor.h,
        their widths from their words); the sound's plate, the middle plate before, at the row's right end. */
    inline constexpr float middlePlateWidth = 457.0f, navGroupGap = 12.0f;
    [[nodiscard]] inline juce::Rectangle<float> middlePlate() { return { right - middlePlateWidth, barTop, middlePlateWidth, barPlateHeight }; }
    /** The sound's plate (the middle plate's name since 0.32.0). */
    [[nodiscard]] inline juce::Rectangle<float> soundPlate() { return middlePlate(); }

    // what follows, each 10 under what is above it
    inline constexpr int sectionGap = 10;
    /** The pinned row: his card (his .lane's card, no margin), 6 of padding round places 64 high: 76. */
    /** 0.29.0: the Play lanes in two rows of 97 (his 85 high cards, 6 round them), 10 apart: 204 (192 before). */
    inline constexpr int pinnedLaneHeight = 76, playLanesHeight = 204;
}
