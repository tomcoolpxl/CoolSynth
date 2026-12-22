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
    0.34.0 (D666, D667; the drawings layer-lane-height-2026-12-23 part 2 and low-row-2-2026-12-23): tightened, and the
    62 px bar one low row:
    - the top card from 56 (the face's padding above it 8, was 10) to 216; the plates from 62 to 176, the faders' plate
      114 high (127 before; the faders keep their travel), the chain plate as high (two rows of 42, 10 between, 10 of
      padding);
    - the low row 6 under the plates, 28 high (182 to 210), the card's padding 6 under it. From the right: Init, Save and
      Revert as one dark block, its right edge the faders' plate's; 12 before it the sound's dark unit (‹, the name with
      its ▾, ›), its left edge the scope's; Brightness and Space in the room left of it, from the chain plate's left
      edge. The block's and the sliders' widths come from their words (PlayStrip);
    - the sections under the card 8 apart (10 before); the pinned row 68 high (76), its places 60 (64).
*/
namespace coolsynth::panel::topLayout
{
    /** His face's content: the window's 1280 less his margin 10 and padding 10 each side. */
    inline constexpr float faceMargin = 10.0f, facePadding = 10.0f;
    inline constexpr float left = faceMargin + facePadding, right = 1280.0f - faceMargin - facePadding; // 20 and 1260
    inline constexpr float topBarHeight = 48.0f;

    // the top card and what it holds
    /** 0.34.0 (D666): the face's padding above the card 8 (10 before): the card from 56 (58). */
    inline constexpr float cardTop = 56.0f, cardPad = 6.0f;
    /** 0.34.0 (D666): the plates 114 high (127 before). */
    inline constexpr float platesHeight = 114.0f;
    inline constexpr float platesTop = cardTop + cardPad, platesBottom = platesTop + platesHeight;      // 62 to 176
    inline constexpr float fadersWidth = 252.0f, platesGap = 6.0f;
    /** 0.34.0 (D666, D667): the low row, 6 under the plates, 28 high. */
    inline constexpr float lowRowTop = platesBottom + 6.0f, lowRowHeight = 28.0f;                       // 182 to 210
    inline constexpr float cardBottom = lowRowTop + lowRowHeight + cardPad;                             // 216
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
    /** The scope (the wave display) at the chain plate's right: 180 wide, 12 in from the plate's right edge. */
    inline constexpr float scopeWidth = 180.0f, scopeInset = 12.0f;
    [[nodiscard]] inline float scopeLeft() { return chainPlate().getRight() - scopeInset - scopeWidth; } // 804
    /** 0.34.0 (D667): the low row, from the chain plate's left edge to the faders' plate's right edge. */
    [[nodiscard]] inline juce::Rectangle<float> lowRow()
    {
        const float x = chainPlate().getX();
        return { x, lowRowTop, fadersPlate().getRight() - x, lowRowHeight };
    }
    /** Its right part, the lid row's section: the sound's unit and the Init | Save | Revert block, from the scope's left
        edge to the faders' plate's right edge (804 to 1254). */
    [[nodiscard]] inline juce::Rectangle<float> soundRow()
    {
        const float x = scopeLeft();
        return { x, lowRowTop, fadersPlate().getRight() - x, lowRowHeight };
    }
    /** The gap between the row's three groups (the sliders, the unit, the block), and the sliders' padding at their
        group's ends; the two sliders 24 apart (lr2.css). */
    inline constexpr float lowRowGap = 12.0f, slidersPad = 12.0f, slidersGap = 24.0f;
    /** The sliders' room: from the chain plate's left edge to 12 before the unit, less 12 at each end. */
    [[nodiscard]] inline juce::Rectangle<float> slidersRoom()
    {
        const float x = chainPlate().getX() + slidersPad;
        return { x, lowRowTop, scopeLeft() - lowRowGap - slidersPad - x, lowRowHeight };
    }
    /** The Play strip's section: the top bar and the top card, to the card's foot (0.34.0: 216; 0.33.0's 265 held the
        62 px bar; 0.32.0's 279 the navigation row's 48 and 0.25.0's slider line). With two layers; one layer's strip is
        stripHeightFor(false). */
    inline constexpr int stripHeight = static_cast<int>(cardBottom);

    /** 0.34.0 (the owner's pick: one-layer-row-2-2026-12-23, variant K): with one layer the low row is two lines of 28,
        4 apart (60; line one 182 to 210, line two 214 to 242), the card 32 taller (to 248). Line one keeps the sound's
        unit and the block at its right; the room left of them, from the chain plate's left edge to 12 before the unit,
        is one grid of two lines of eight equal cells, no gaps. */
    inline constexpr float lowRowOneLayer = 60.0f, lowRowLineGap = 4.0f;
    inline constexpr float lowRowLineTwoTop = lowRowTop + lowRowHeight + lowRowLineGap;                  // 214
    [[nodiscard]] inline constexpr float cardBottomFor(bool twoLayers)
    {
        return lowRowTop + (twoLayers ? lowRowHeight : lowRowOneLayer) + cardPad;                       // 216 or 248
    }
    [[nodiscard]] inline constexpr int stripHeightFor(bool twoLayers) { return static_cast<int>(cardBottomFor(twoLayers)); }
    [[nodiscard]] inline juce::Rectangle<float> cardFor(bool twoLayers) { return { left, cardTop, right - left, cardBottomFor(twoLayers) - cardTop }; }
    /** The one-layer grid's room: from the chain plate's left edge to 12 before the sound's unit (scopeLeft), both lines. */
    [[nodiscard]] inline juce::Rectangle<float> gridRoom()
    {
        const float x = chainPlate().getX();
        return { x, lowRowTop, scopeLeft() - lowRowGap - x, lowRowOneLayer };
    }
    inline constexpr int gridColumns = 8;
    /** Cell `column` (0 to 7) of line `line` (0 or 1): the cells' edges on whole pixels, rounded from the room's eighths,
        so the two lines share every edge and the last cell ends on the room's right edge. */
    [[nodiscard]] inline juce::Rectangle<float> gridCell(int line, int column)
    {
        const auto room = gridRoom();
        const auto edge = [&room](int i) { return std::round(room.getX() + room.getWidth() * static_cast<float>(i) / static_cast<float>(gridColumns)); };
        return { edge(column), line == 0 ? lowRowTop : lowRowLineTwoTop, edge(column + 1) - edge(column), lowRowHeight };
    }

    // 0.33.0 (D653): the navigation in the top bar: from 201 (where the bar's row started after the logo), each group
    // in a recess 38 high (5 round its buttons 28 high), 12 apart; a joined pair 1 apart, Controls and Keys 8 apart
    inline constexpr float navLeft = 201.0f, barPlateHeight = 38.0f, barPad = 5.0f, buttonHeight = 28.0f, navGroupGap = 12.0f;
    inline constexpr float barTop = (topBarHeight - barPlateHeight) * 0.5f;                   // 5
    inline constexpr float buttonTop = barTop + barPad;                                       // 10
    /** What the board adds after the strip: nothing (0.25.0's bar under the card went with 0.32.0). */
    inline constexpr int barHeight = 0;
    /** The sound list's popup hangs from the low row (0.34.0, the name's unit in it): 457 wide, its right on the faders'
        plate's right, 4 under the row; the plate it hung from before (0.25.0's middle plate) is gone. */
    inline constexpr float middlePlateWidth = 457.0f;
    [[nodiscard]] inline juce::Rectangle<float> middlePlate()
    {
        return { fadersPlate().getRight() - middlePlateWidth, lowRowTop, middlePlateWidth, lowRowHeight };
    }

    // what follows, each 8 under what is above it (0.34.0, D666; 10 before)
    inline constexpr int sectionGap = 8;
    /** The pinned row: his card (his .lane's card, no margin), 4 of padding round places 60 high: 68 (0.34.0, D666; 6
        round 64 before, 76). */
    inline constexpr int pinnedPlaceHeight = 60;
    /** 0.29.0: the Play lanes in two rows, 10 apart; 0.33.0 each row 7 taller (104, its card 85 in it, 9 over and 10
        under): 218 (204 before); 0.34.0 (D666): the rows sectionGap (8) apart, 216, as ClosedLid.h asserts. */
    inline constexpr int pinnedLaneHeight = 68, playRowExtra = 7, playLanesHeight = 2 * (97 + playRowExtra) + sectionGap;
}
