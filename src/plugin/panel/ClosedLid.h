#pragma once

#include "plugin/panel/PlayStrip.h"

/*
    The lid closed's lanes (0.10.1, WP30 "The measures"; WP38; 0.18.0, WP42: the designer's closed lid). Under the strip
    the Pinned bar (the open lid's, 98 with its 10) while it shows; the lanes 10 under it (or under the strip), 192 high
    and 10 apart, in his order: Sounds from x 16, the Arp, the Chord, the Voices lane, and a column of 130 at the right
    with Open the lid and the Pinned button. The Arp is 400 wide while it plays (his 390 would lay its side tab on the
    third knob) and 120 while it is off; the Chord 190 (his while on: Learn and the keys stay in reach while off); Voices
    244; Sounds the rest. A lane: radius 10, its strip 22 wide joined at its left, its card 24 in and 6 from its other
    edges (180 high). In the board's pixels; `pinned`: the Pinned bar shows.
*/
namespace coolsynth::panel::closedLid
{
    inline constexpr float laneHeight = 192.0f, left = 16.0f, right = 1264.0f, gap = 10.0f;
    inline constexpr float pad = 6.0f, labelWidth = 22.0f, labelGap = 2.0f, cardInset = labelWidth + labelGap; // 24
    inline constexpr float cardHeight = laneHeight - 2.0f * pad;                                                // 180
    inline constexpr float corner = 10.0f;
    /** WP38: the Arp lane 400 wide on, 120 off; WP42: the Chord 190, the Voices lane 244, the buttons' column 130. */
    inline constexpr float arpWidth = 400.0f, arpOffWidth = 120.0f, chordWidth = 190.0f, voicesWidth = 244.0f, buttonsWidth = 130.0f;
    /** The Pinned bar's room over the lanes while it shows: the open lid's 10 and 88. */
    inline constexpr float pinnedRoom = static_cast<float>(PlayStrip::pinnedBarHeight);

    /** The lanes' top: 10 under the Pinned bar, or under the strip while it is hidden (292 or 194). */
    [[nodiscard]] inline constexpr float lanesTopOf(bool pinned) { return static_cast<float>(PlayStrip::height) + (pinned ? pinnedRoom : 0.0f) + gap; }
    inline constexpr float lanesTop = lanesTopOf(true);

    /** The buttons' column (Open the lid, the Pinned button): 1134 to 1264, the lanes' height. */
    [[nodiscard]] inline juce::Rectangle<float> buttonsColumn(bool pinned) { return { right - buttonsWidth, lanesTopOf(pinned), buttonsWidth, laneHeight }; }

    /** The Voices lane, 10 before the buttons: 880 to 1124. */
    [[nodiscard]] inline juce::Rectangle<float> voicesLane(bool pinned)
    {
        return { buttonsColumn(pinned).getX() - gap - voicesWidth, lanesTopOf(pinned), voicesWidth, laneHeight };
    }

    /** The Chord lane, 10 before the Voices lane: 680 to 870. */
    [[nodiscard]] inline juce::Rectangle<float> chordLane(bool pinned)
    {
        return { voicesLane(pinned).getX() - gap - chordWidth, lanesTopOf(pinned), chordWidth, laneHeight };
    }

    /** The Arp lane, 10 before the Chord's: 270 to 670 while the arp plays, 550 to 670 while it is off. */
    [[nodiscard]] inline juce::Rectangle<float> arpLane(bool on, bool pinned)
    {
        const float width = on ? arpWidth : arpOffWidth;
        return { chordLane(pinned).getX() - gap - width, lanesTopOf(pinned), width, laneHeight };
    }

    /** The Sounds lane, from the left line to 10 before the Arp's: 244 wide with the arp on, 524 with it off. */
    [[nodiscard]] inline juce::Rectangle<float> soundsLane(bool arpOn, bool pinned)
    {
        return { left, lanesTopOf(pinned), arpLane(arpOn, pinned).getX() - gap - left, laneHeight };
    }

    /** A lane's card: 24 in from its left, 6 from the other edges. */
    [[nodiscard]] inline juce::Rectangle<float> cardOf(juce::Rectangle<float> lane)
    {
        return { lane.getX() + cardInset, lane.getY() + pad, lane.getWidth() - cardInset - pad, lane.getHeight() - 2.0f * pad };
    }

    /** A lane's strip: 22 wide, joined at its left, the lane's whole height. */
    [[nodiscard]] inline juce::Rectangle<float> labelOf(juce::Rectangle<float> lane) { return lane.withWidth(labelWidth); }
}
