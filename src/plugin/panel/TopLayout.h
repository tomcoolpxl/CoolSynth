#pragma once

#include <cmath>

#include <juce_graphics/juce_graphics.h>

/*
    0.25.0 (D604): the designer's page ("Consolidate master stuff") in his horizontal frame: his face 10 in from the
    window's sides (margin 0 10px) with 10 of padding, so the content from 20 to 1260. Top to bottom, in the board's pixels:
    - the top bar, 0 to 48 (his header, 16 in: not this frame). 0.33.0 (D652, D653, the drawing title-bar-2026-12-22):
      the navigation in it after the logo, four recessed groups 38 high (5 to 43), 12 apart, from 201; the bar's other
      parts after it;
    - the top card, 20 to 1260 and 58 to 265 (his .card, 6 of padding): the chain plate and the faders plate from 64 to
      191 (his 127), the faders plate 252 wide at the right, 6 apart; under them, 6 lower, the strip's bar, 62 high (197
      to 259; D656, D657, the drawing name-place-2026-12-22 part D): the sound's block under the faders' plate with its
      width and edges (the name on its first line, ‹ › Init Save Revert on its second, 28 high each, 6 apart), and the
      six sliders over the chain plate's width less 12 each side;
    - then, each 10 under what is above it: the pinned row (76), the Play lanes, the editor's lanes, as the view
      buttons show them; the hint line 12 under the last; the keys. 0.32.0's navigation row (48) is gone: the bar took
      34 of it, the rows below the other 14 (Editor: Sources and Filters 4 each, Mods and Fx 3 each; Play: its two rows
      7 each), so the window keeps its heights.
*/
namespace coolsynth::panel::topLayout
{
    /** His face's content: the window's 1280 less his margin 10 and padding 10 each side. */
    inline constexpr float faceMargin = 10.0f, facePadding = 10.0f;
    inline constexpr float left = faceMargin + facePadding, right = 1280.0f - faceMargin - facePadding; // 20 and 1260
    inline constexpr float topBarHeight = 48.0f;

    // the top card and what it holds
    inline constexpr float cardTop = 58.0f, cardPad = 6.0f;
    inline constexpr float platesTop = cardTop + cardPad, platesBottom = 191.0f;                         // 64 to 191
    inline constexpr float fadersWidth = 252.0f, platesGap = 6.0f;
    /** 0.33.0 (D656): the strip's bar, 6 under the plates, 62 high: two lines of 28, 6 apart. */
    inline constexpr float stripBarTop = platesBottom + 6.0f, stripBarHeight = 62.0f, stripLineHeight = 28.0f, stripLineGap = 6.0f; // 197 to 259
    inline constexpr float cardBottom = stripBarTop + stripBarHeight + cardPad;                          // 265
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
    /** 0.33.0 (D657): the sliders' room, under the chain and the scope: the chain plate's width less its 12 each side. */
    inline constexpr float slidersInset = 12.0f;
    [[nodiscard]] inline juce::Rectangle<float> slidersRow()
    {
        const auto plate = chainPlate();
        return { plate.getX() + slidersInset, stripBarTop, plate.getWidth() - 2.0f * slidersInset, stripBarHeight };
    }
    /** 0.33.0 (D656): the sound's block, directly under the faders' plate, its width and edges. */
    [[nodiscard]] inline juce::Rectangle<float> soundBlock() { return { fadersPlate().getX(), stripBarTop, fadersWidth, stripBarHeight }; }
    /** Its first line, the name box with its drop-down mark. */
    [[nodiscard]] inline juce::Rectangle<float> nameLine() { return soundBlock().withHeight(stripLineHeight); }
    /** Its second line: ‹ › Init Save Revert, 6 apart. */
    [[nodiscard]] inline juce::Rectangle<float> buttonsLine() { return nameLine().translated(0.0f, stripLineHeight + stripLineGap); }
    /** The Play strip's section: the top bar and the top card, to the card's foot (0.33.0: 265; 0.32.0's 279 held the
        navigation row's 48 and 0.25.0's slider line). */
    inline constexpr int stripHeight = static_cast<int>(cardBottom);

    // 0.33.0 (D653): the navigation in the top bar: from 201 (where the bar's row started after the logo), each group
    // in a recess 38 high (5 round its buttons 28 high), 12 apart; a joined pair 1 apart, Controls and Keys 8 apart
    inline constexpr float navLeft = 201.0f, barPlateHeight = 38.0f, barPad = 5.0f, buttonHeight = 28.0f, navGroupGap = 12.0f;
    inline constexpr float barTop = (topBarHeight - barPlateHeight) * 0.5f;                   // 5
    inline constexpr float buttonTop = barTop + barPad;                                       // 10
    /** What the board adds after the strip: nothing (0.25.0's bar under the card went with 0.32.0). */
    inline constexpr int barHeight = 0;
    /** The sound list's popup hangs from the name box (0.33.0): 457 wide, its right on the block's right, 4 under the
        name; the plate it hung from before (0.25.0's middle plate) is gone. */
    inline constexpr float middlePlateWidth = 457.0f;
    [[nodiscard]] inline juce::Rectangle<float> middlePlate()
    {
        return { soundBlock().getRight() - middlePlateWidth, nameLine().getY(), middlePlateWidth, stripLineHeight };
    }

    // what follows, each 10 under what is above it
    inline constexpr int sectionGap = 10;
    /** The pinned row: his card (his .lane's card, no margin), 6 of padding round places 64 high: 76. */
    /** 0.29.0: the Play lanes in two rows, 10 apart; 0.33.0 each row 7 taller (104, its card 85 in it, 9 over and 10
        under): 218 (204 before). */
    inline constexpr int pinnedLaneHeight = 76, playRowExtra = 7, playLanesHeight = 204 + 2 * playRowExtra;
}
