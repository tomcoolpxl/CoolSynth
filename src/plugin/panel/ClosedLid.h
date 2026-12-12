#pragma once

#include "plugin/panel/PlayStrip.h"

/*
    The lid closed's lanes (0.10.1, WP30 "The measures"): under the strip, at y 172 and 192 high, Sounds from x 16, the
    Arp 8 after it and 652 wide, the Chord in a column under the Macros and the lid's buttons, from the Macros button's x
    to the right line, at y 206. A lane: radius 8, 4 of padding, its upright label 16 wide, 4 to its card, which is 184
    high (WP29's lane). In the board's pixels; the Sounds lane's width follows from the Arp's place (403).
*/
namespace coolsynth::panel::closedLid
{
    inline constexpr float lanesTop = 172.0f, laneHeight = 192.0f, lanesFoot = lanesTop + laneHeight;
    inline constexpr float left = 16.0f, right = 1264.0f, gap = 8.0f;
    inline constexpr float pad = 4.0f, labelWidth = 16.0f, labelGap = 4.0f, cardInset = pad + labelWidth + labelGap; // 24
    inline constexpr float cardHeight = laneHeight - 2.0f * pad;                                                    // 184
    inline constexpr float arpWidth = 652.0f, chordTop = 206.0f;
    /** The Macros strip's section (8 and its plate's 64) under the lanes, its plate 372 to 436 (WP29's strip unchanged). */
    inline constexpr float macrosTop = lanesFoot;

    /** The Chord lane: under the Macros button and the lid's, from the Macros button's x (1087) to the right line. */
    [[nodiscard]] inline juce::Rectangle<float> chordLane()
    {
        const float x = PlayStrip::macrosButtonArea().getX();
        return { x, chordTop, right - x, lanesFoot - chordTop };
    }

    /** The Arp lane, 8 before the Chord's (from 427). */
    [[nodiscard]] inline juce::Rectangle<float> arpLane() { return { chordLane().getX() - gap - arpWidth, lanesTop, arpWidth, laneHeight }; }

    /** The Sounds lane, from the left line to 8 before the Arp's (403 wide). */
    [[nodiscard]] inline juce::Rectangle<float> soundsLane() { return { left, lanesTop, arpLane().getX() - gap - left, laneHeight }; }

    /** A lane's card: 24 in from its left, 4 from the other edges. */
    [[nodiscard]] inline juce::Rectangle<float> cardOf(juce::Rectangle<float> lane)
    {
        return { lane.getX() + cardInset, lane.getY() + pad, lane.getWidth() - cardInset - pad, lane.getHeight() - 2.0f * pad };
    }

    /** A lane's upright label strip: 4 in, 16 wide, as high as its card. */
    [[nodiscard]] inline juce::Rectangle<float> labelOf(juce::Rectangle<float> lane)
    {
        return { lane.getX() + pad, lane.getY() + pad, labelWidth, lane.getHeight() - 2.0f * pad };
    }
}
