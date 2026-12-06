#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The outline the keys' focus mark goes round (WP12, "The measures"): a control's own outline, in its own pixels, the
    outline's corner radius, and whether the mark lies inside it (where the next control is nearer than 4 px: a list's
    rows, a menu's, the step bars, the Matrix's cells). A control without one is outlined by its bounds. Message thread.
*/
namespace coolsynth::controls
{
    struct FocusOutline
    {
        juce::Rectangle<float> area;
        float radius = 0.0f;
        bool inside = false;
    };

    struct HasFocusOutline
    {
        virtual ~HasFocusOutline() = default;
        [[nodiscard]] virtual FocusOutline focusOutline() const = 0;
    };

    /** A control's outline: its own, else its bounds. */
    inline FocusOutline focusOutlineOf(const juce::Component& c)
    {
        if (const auto* own = dynamic_cast<const HasFocusOutline*>(&c))
            return own->focusOutline();
        return { c.getLocalBounds().toFloat(), 0.0f, false };
    }
}
