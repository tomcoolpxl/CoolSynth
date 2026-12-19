#pragma once

#include <juce_graphics/juce_graphics.h>

#include "plugin/panel/TopLayout.h"

/*
    The Play view's lanes (0.25.0, D604, the designer's page "Consolidate master stuff"; before, the lid closed's lanes of
    WP30, WP38 and WP42). 10 under the bar, or under the pinned row while Controls shows it, 192 high and 10 apart across
    the panel's width: the Arp from 20 (it takes the room the Sounds lane and the buttons' column left), the Chord 190, the
    Voices lane 244 ending on 1260 (the designer's content, TopLayout.h). A lane: radius 10, its strip 22 wide joined at its left, its card 24 in and 6 from its
    other edges (180 high). In the board's pixels; `pinned`: the pinned row shows.
*/
namespace coolsynth::panel::closedLid
{
    inline constexpr float laneHeight = static_cast<float>(topLayout::playLanesHeight), left = topLayout::left, right = topLayout::right;
    inline constexpr float gap = static_cast<float>(topLayout::sectionGap);
    inline constexpr float pad = 6.0f, labelWidth = 22.0f, labelGap = 2.0f, cardInset = labelWidth + labelGap; // 24
    inline constexpr float cardHeight = laneHeight - 2.0f * pad;                                                // 180
    inline constexpr float corner = 10.0f;
    /** The Chord 190 and the Voices lane 244 (WP42); the Arp the rest, 786. */
    inline constexpr float chordWidth = 190.0f, voicesWidth = 244.0f;
    /** The pinned row's room over the lanes while it shows: its 10 and 76. */
    inline constexpr float pinnedRoom = static_cast<float>(topLayout::sectionGap + topLayout::pinnedLaneHeight);

    /** The lanes' top: 10 under the pinned row, or under the bar while it is hidden (376 or 290). */
    [[nodiscard]] inline constexpr float lanesTopOf(bool pinned)
    {
        return static_cast<float>(topLayout::stripHeight + topLayout::barHeight) + (pinned ? pinnedRoom : 0.0f) + gap;
    }
    inline constexpr float lanesTop = lanesTopOf(true);

    /** The Voices lane, ending on the right line: 1016 to 1260. */
    [[nodiscard]] inline juce::Rectangle<float> voicesLane(float top) { return { right - voicesWidth, top, voicesWidth, laneHeight }; }

    /** The Chord lane, 10 before the Voices lane: 816 to 1006. */
    [[nodiscard]] inline juce::Rectangle<float> chordLane(float top)
    {
        return { voicesLane(top).getX() - gap - chordWidth, top, chordWidth, laneHeight };
    }

    /** The Arp lane, from the left line to 10 before the Chord's: 20 to 806. */
    [[nodiscard]] inline juce::Rectangle<float> arpLane(float top) { return { left, top, chordLane(top).getX() - gap - left, laneHeight }; }

    /** A lane's card: 24 in from its left, 6 from the other edges. */
    [[nodiscard]] inline juce::Rectangle<float> cardOf(juce::Rectangle<float> lane)
    {
        return { lane.getX() + cardInset, lane.getY() + pad, lane.getWidth() - cardInset - pad, lane.getHeight() - 2.0f * pad };
    }

    /** A lane's strip: 22 wide, joined at its left, the lane's whole height. */
    [[nodiscard]] inline juce::Rectangle<float> labelOf(juce::Rectangle<float> lane) { return lane.withWidth(labelWidth); }
}
