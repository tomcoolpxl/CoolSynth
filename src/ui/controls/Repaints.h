#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    Every repaint the new panel asks for goes through here (D375, WP04), so the frame clock knows a paint should follow
    (a window closed but "showing" never paints) and tests can count what asked: with nothing changing, nothing does.
    Message thread.
*/
namespace coolsynth::controls
{
    class Repaints
    {
    public:
        /** Repaints the component and counts it. */
        void ask(juce::Component& component)
        {
            ++count;
            if (recent.size() < 256)
                recent.push_back(&component);
            if (onAsked)
                onAsked();
            component.repaint();
        }

        /** A section painted: the window is on screen. */
        void arrived() const
        {
            if (onArrived)
                onArrived();
        }

        /** Every repaint asked for so far, and the components that asked since `forget`. */
        [[nodiscard]] int asked() const noexcept { return count; }
        [[nodiscard]] const std::vector<juce::Component*>& since() const noexcept { return recent; }
        void forget() { recent.clear(); }

        std::function<void()> onAsked, onArrived;

    private:
        int count = 0;
        std::vector<juce::Component*> recent;
    };
}
