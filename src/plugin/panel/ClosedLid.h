#pragma once

#include "plugin/panel/PlayStrip.h"

/*
    The lid closed's lanes (0.10.1, WP30 "The measures"; WP38, the layout draft's Q5 C and Q6 B): under the strip, at y
    PlayStrip::height + 8 (192) and 192 high, Sounds from x 16, the Arp 8 after it, the Voices lane 244 wide 8 after the Arp, the Chord in a
    column under the Macros and the lid's buttons, from the Macros button's x to the right line, at y 226 (0.15.0). The Arp is
    400 wide while it plays (its six knobs) and 120 while it is off (its Off switch); the Sounds lane takes the rest, 398
    or 678. A lane: radius 8, 4 of padding, its upright label 16 wide, 4 to its card, which is 184 high (WP29's lane).
    In the board's pixels.
*/
namespace coolsynth::panel::closedLid
{
    inline constexpr float lanesTop = static_cast<float>(PlayStrip::height) + 8.0f, laneHeight = 192.0f, lanesFoot = lanesTop + laneHeight;
    inline constexpr float left = 16.0f, right = 1264.0f, gap = 8.0f;
    inline constexpr float pad = 4.0f, labelWidth = 16.0f, labelGap = 4.0f, cardInset = pad + labelWidth + labelGap; // 24
    inline constexpr float cardHeight = laneHeight - 2.0f * pad;                                                    // 184
    inline constexpr float chordTop = lanesTop + 34.0f;
    /** WP38: the Arp lane 400 wide on (Q6 B, "about 400"), 120 off; the Voices lane 244 (Q5 C). */
    inline constexpr float arpWidth = 400.0f, arpOffWidth = 120.0f, voicesWidth = 244.0f;
    /** The Macros strip's section (8 and its plate's 64) under the lanes, its plate 372 to 436 (WP29's strip unchanged). */
    inline constexpr float macrosTop = lanesFoot;

    /** The Chord lane: under the Macros button and the lid's, from the Macros button's x (1082) to the right line. */
    [[nodiscard]] inline juce::Rectangle<float> chordLane()
    {
        const float x = PlayStrip::macrosButtonArea().getX();
        return { x, chordTop, right - x, lanesFoot - chordTop };
    }

    /** The Voices lane (WP38), 8 before the Chord's: 830 to 1074. */
    [[nodiscard]] inline juce::Rectangle<float> voicesLane() { return { chordLane().getX() - gap - voicesWidth, lanesTop, voicesWidth, laneHeight }; }

    /** The Arp lane, 8 before the Voices lane: 422 to 822 while the arp plays, 702 to 822 while it is off. */
    [[nodiscard]] inline juce::Rectangle<float> arpLane(bool on)
    {
        const float width = on ? arpWidth : arpOffWidth;
        return { voicesLane().getX() - gap - width, lanesTop, width, laneHeight };
    }

    /** The Sounds lane, from the left line to 8 before the Arp's: 398 wide with the arp on, 678 with it off. */
    [[nodiscard]] inline juce::Rectangle<float> soundsLane(bool arpOn) { return { left, lanesTop, arpLane(arpOn).getX() - gap - left, laneHeight }; }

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
