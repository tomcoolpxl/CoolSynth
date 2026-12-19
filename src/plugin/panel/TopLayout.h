#pragma once

#include <cmath>

#include <juce_graphics/juce_graphics.h>

/*
    0.25.0 (D604): the designer's newest page ("Consolidate master stuff") on the app's horizontal frame (the content
    from 16 to 1264, as the lanes have it since 0.15.0). Top to bottom, in the board's pixels:
    - the top bar, 0 to 48;
    - the top card, 16 to 1264 and 58 to 231 (his .card, 6 of padding): the chain plate and the faders plate from 64 to
      191 (his 127), the faders plate 252 wide at the right, 6 apart; the six sliders' row under them, 197 to 225;
    - the bar, 10 under the card: three sunken plates 38 high (5 of padding round 28 high buttons), 242 to 280. The left
      plate (Layer A and B, Matrix, Copy to B) from 16; the right plate (the eye, Controls, Play, Editor, Keys) ending
      on 1264; the middle plate (the sound's name group, Save and Revert) centred between them;
    - then, each 10 under what is above it: the pinned lane (88), the Play lanes (192), the editor's lanes, as the view
      switch shows them; the hint line 13 under the last; the keys.
*/
namespace coolsynth::panel::topLayout
{
    inline constexpr float left = 16.0f, right = 1264.0f;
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
    inline constexpr float barGap = 10.0f, barPlateHeight = 38.0f, barPad = 5.0f, buttonHeight = 28.0f;
    inline constexpr float barTop = static_cast<float>(stripHeight) + barGap;                 // 242
    inline constexpr float buttonTop = barTop + barPad;                                       // 247
    /** The bar's section, from the strip's foot: its 10 of ground and the plates' 38. */
    inline constexpr int barHeight = 48;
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
    inline constexpr int pinnedLaneHeight = 88, playLanesHeight = 192;
}
