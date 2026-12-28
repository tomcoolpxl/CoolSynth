#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/*
    The pop-up hint's words (0.35.0, D665, D669, D672; the drawing hints-2-2026-12-23), the same for every editor: made
    from the hint line's text of the control under the pointer (its place, name and value, what it does, what modulates
    it, its gestures), a setting's range from its parameter, "Ctrl-click: type" where a knob takes a typed value, and
    the two pictures, Unison's voices and the filter's Mode. The link serves it to the page (hint.card), which draws it
    and decides when and where it shows. Message thread.
*/
namespace coolsynth::ui
{
    struct HintCard
    {
        juce::String title, place, value, range, gestures;
        juce::StringArray notes;      // what it does, idle, locked: a line each
        juce::StringArray modulators; // "Modulated by" chips
        enum class Picture { none, unison, mode };
        Picture picture = Picture::none;
        int pictureValue = 0, pictureCount = 0; // Unison: the voices and the most; Mode: the choice and the choices' count
        juce::StringArray modes;                // Mode: the choices' names
        juce::StringArray curves;               // Mode: each choice's curve, an SVG path in a 44 by 26 box
        juce::String pictureWords;              // Unison: "2 voices now, up to 7"

        [[nodiscard]] bool empty() const { return title.isEmpty(); }
        /** One line for read_screen and the tests. */
        [[nodiscard]] juce::String says() const;
    };

    /** What a control's hint says. `text` the hint line's words for it; `parameter` its setting (null for a control that
        is none), `stops` the setting's named positions as the card shows them (empty: none), `settingName` the
        setting's name as the card letters it ("Unison", "Mode"), `canType` a Ctrl-click types its value. */
    [[nodiscard]] HintCard hintCardFor(const juce::String& text, juce::RangedAudioParameter* parameter, const juce::StringArray& stops,
                                       const juce::String& settingName, bool canType);

    /** Unison's picture: row `i` of `rows`, a zigzag as an SVG path (the drawing's: 7 apart from 6, 3 in a step from the middle). */
    [[nodiscard]] juce::String unisonRow(int i, int rows);
}
