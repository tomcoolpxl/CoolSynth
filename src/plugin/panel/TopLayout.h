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

    // the top card and what it holds
    inline constexpr float cardTop = 58.0f, cardBottom = 231.0f, cardPad = 6.0f;
    inline constexpr float platesTop = cardTop + cardPad, platesBottom = 191.0f;            // 64 to 191
    inline constexpr float fadersWidth = 252.0f, platesGap = 6.0f;
    inline constexpr float slidersTop = platesBottom + 6.0f, slidersHeight = 28.0f;         // 197 to 225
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
    /** The Play strip's section: the top bar and the top card, one pixel of ground under the card. */
    inline constexpr int stripHeight = 232;

    // the bar
    // 0.25.1: his flex's 10 under the card (231), so 9 under the strip's foot (232; 0.25.0 had 10 there, 11 from the card)
    inline constexpr float barGap = 9.0f, barPlateHeight = 38.0f, barPad = 5.0f, buttonHeight = 28.0f;
    inline constexpr float barTop = static_cast<float>(stripHeight) + barGap;                 // 241
    inline constexpr float buttonTop = barTop + barPad;                                       // 246
    /** The bar's section, from the strip's foot: its 9 of ground and the plates' 38. */
    inline constexpr int barHeight = 47;
    /** The plates' widths (his page: the left 5 + 64 + 64 joined + 8 + 60 + 8 + 94 + 5; the middle 5 + 28 + 270 + 28 +
        8 + 128 + 5; the right 5 + 18 + 8 + four segments + 5). D604: the left measured in the app's Inter SemiBold 11,
        each tab its words and 12 each side rounded up: 5 + Layer A 65 + 1 + Layer B 64 + 8 + Matrix 58 + 8 + Copy 94 + 5
        = 308 (the joined pair touches with a 1 px seam; a Solo or Muted tag widens it to 397 at most, Editor::plateArea()).
        The middle, measured likewise (D604): 5 + ‹ 28 + 1 + name 270 + 1 + › 28 + 8 + Save 51 + 1 + Revert 59 + 5 = 457.
        The right: 5 + the eye's 5 margin + 18 + 8 + Controls 70 + 1 + Play 47 + 1 + Editor 56 + 1 + Keys 51 + 5 = 268. */
    inline constexpr float leftPlateWidth = 308.0f, middlePlateWidth = 457.0f, rightPlateWidth = 268.0f;
    [[nodiscard]] inline juce::Rectangle<float> leftPlate() { return { left, barTop, leftPlateWidth, barPlateHeight }; }
    [[nodiscard]] inline juce::Rectangle<float> rightPlate()
    {
        return { right - rightPlateWidth, barTop, rightPlateWidth, barPlateHeight };
    }
    [[nodiscard]] inline juce::Rectangle<float> middlePlate()
    {
        const float middle = std::round((leftPlate().getRight() + rightPlate().getX()) * 0.5f);
        return { middle - std::round(middlePlateWidth * 0.5f), barTop, middlePlateWidth, barPlateHeight };
    }

    // what follows, each 10 under what is above it
    inline constexpr int sectionGap = 10;
    /** The pinned row: his card (his .lane's card, no margin), 6 of padding round places 64 high: 76. */
    /** 0.29.0: the Play lanes in two rows of 97 (his 85 high cards, 6 round them), 10 apart: 204 (192 before). */
    inline constexpr int pinnedLaneHeight = 76, playLanesHeight = 204;
}
