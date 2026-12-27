#pragma once

#include <juce_core/juce_core.h>

/*
    How the interface's controls answer the hands, the same in every editor: a knob's drag and wheel, the tempo's well,
    and the hint line's words over a control.
*/
namespace coolsynth::ui::controlRules
{
    /** A knob's design pixels for its whole range: 180, or 800 with Shift. */
    inline constexpr float dragPixels = 180.0f, fineDragPixels = 800.0f;
    /** A knob's share of its range a wheel notch. */
    inline constexpr float wheelStep = 1.0f / 50.0f;

    /** The tempo's well: its range and its reset in BPM, its wheel's BPM a notch (with Shift the fine one). */
    namespace tempo
    {
        inline constexpr double lowest = 40.0, highest = 240.0, reset = 120.0;
        inline constexpr double wheelStep = 1.0, fineWheelStep = 0.1;
    }

    /** A control's hint line from its parts: the setting's words (name and value, or a describe's), its idle words (empty
        when not idle), "locked" or where a lock waits (empty for neither), and whether a right-click opens its menu. A
        switch, which a click moves rather than a drag, gives the position a click goes to (`clickTo`, "LP12"): its line
        says that click in place of the drag's words. */
    [[nodiscard]] inline juce::String hintLine(const juce::String& says, const juce::String& idleWords, bool locked, const juce::String& waiting, bool menu,
                                               const juce::String& clickTo = {})
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // idle: the reason and the step right after the value, before the mouse words (WP26 pick 1 A)
        auto text = says + (idleWords.isNotEmpty() ? dot + "idle: " + idleWords : juce::String())
                    + (locked ? dot + "locked" : waiting.isNotEmpty() ? dot + waiting : juce::String())
                    + (clickTo.isNotEmpty() ? dot + "click: " + clickTo : dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset");
        if (menu)
            text << dot << "right-click: menu";
        return text;
    }
}
