#pragma once

#include <juce_graphics/juce_graphics.h>

#include "plugin/panel/TopLayout.h"

/*
    The Play view's lanes (0.29.0, the designer's note of 20 December items 12 and 13, his page
    docs/design/prototyping/prototypes/2026-12-20-designer-notes; before, 0.25.0's three lanes side by side, D604, and
    the lid closed's lanes of WP30, WP38 and WP42). 10 under the bar, or under the pinned row while Controls shows it, in
    two rows of lanes from the left line: the Arp 941 wide (his 905 and 0.31.0's layer choice, 36), then 10 after it
    the Chord 272; under them, 10 lower, the Voices lane 518 (his; 0.29.0's per-layer Arp pill went with 0.31.0). A lane: radius 10, its name tag 22 wide joined at its
    left, its card 28 in (the tag and 6, his padding-left 28) and 6 from its other edges, 85 high, so a lane is 97 high.
    In the board's pixels.
*/
namespace coolsynth::panel::closedLid
{
    inline constexpr float left = topLayout::left, right = topLayout::right;
    /** Between lanes side by side and between the two rows: the sections' 10 (his row gap is 4; the app keeps one gap). */
    inline constexpr float gap = static_cast<float>(topLayout::sectionGap);
    inline constexpr float pad = 6.0f, labelWidth = 22.0f, labelGap = 6.0f, cardInset = labelWidth + labelGap; // 28
    inline constexpr float cardHeight = 85.0f;                        // his cards, one knob row
    /** 0.33.0 (D656): each row 7 taller than its card and padding (the navigation row's freed height), its card 9 under
        the row's top and 10 over its foot. */
    inline constexpr float rowExtra = static_cast<float>(topLayout::playRowExtra), cardDown = pad + 3.0f; // 9
    inline constexpr float rowHeight = cardHeight + 2.0f * pad + rowExtra; // 104 (97 before)
    /** Both rows and the gap between them: 218 (topLayout::playLanesHeight; 204 before). */
    inline constexpr float laneHeight = static_cast<float>(topLayout::playLanesHeight);
    static_assert(2.0f * rowHeight + gap == laneHeight, "the Play view's height is its two rows of lanes");
    inline constexpr float corner = 10.0f;
    /** His lanes' widths: the Arp 905 and the layer choice's 36 (card 907), the Chord 272 (card 238); the Voices 518.
        0.32.0 (D647): the Arp's layer choice the three-stop Plays switch, 38 wider; each card that hides settings has
        the rack's side column, 21, with its ›: the Arp 1000, the Chord
        293; the Voices card lost its A | B (it shows the layer picked in the navigation row): 432, its knobs from 34.
        The Chord stands in the second row after the Voices, where its wide state (its keys beside its settings, 184
        more) has room; the first row's 53 after the Arp had none. */
    inline constexpr float arpWidth = 1000.0f, chordWidth = 293.0f, chordKeysRoom = 184.0f; // 0.34.0: the Voices' 432 went
    /** The pinned row's room over the lanes while it shows: its 10 and 76. */
    inline constexpr float pinnedRoom = static_cast<float>(topLayout::sectionGap + topLayout::pinnedLaneHeight);

    /** The lanes' top: 10 under the pinned row, or under the bar while it is hidden (376 or 290). */
    [[nodiscard]] inline constexpr float lanesTopOf(bool pinned, bool twoLayers = true)
    {
        // 0.34.0: the strip 216 with two layers, 248 with one (its low row's two lines)
        return static_cast<float>(topLayout::stripHeightFor(twoLayers) + topLayout::barHeight) + (pinned ? pinnedRoom : 0.0f) + gap;
    }
    inline constexpr float lanesTop = lanesTopOf(true);

    /** The Arp lane, the first row's first: 20 to 925. */
    [[nodiscard]] inline juce::Rectangle<float> arpLane(float top) { return { left, top, arpWidth, rowHeight }; }

    /** The Chord lane (0.32.0): the second row, 8 under the first; 0.34.0 (D665): the Voices lane before it went to the
        Layer lane, so the Chord stands at the left line: 20 to 313, wide to 497. */
    [[nodiscard]] inline juce::Rectangle<float> chordLane(float top, bool wide = false)
    {
        return { left, top + rowHeight + gap, chordWidth + (wide ? chordKeysRoom : 0.0f), rowHeight };
    }

    /** A lane's card: 28 in from its left, 6 from its right, 85 high, 9 under the lane's top (0.33.0). */
    [[nodiscard]] inline juce::Rectangle<float> cardOf(juce::Rectangle<float> lane)
    {
        return { lane.getX() + cardInset, lane.getY() + cardDown, lane.getWidth() - cardInset - pad, cardHeight };
    }

    /** A lane's name tag: 22 wide, joined at its left, the lane's whole height. */
    [[nodiscard]] inline juce::Rectangle<float> labelOf(juce::Rectangle<float> lane) { return lane.withWidth(labelWidth); }
}
