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
            note(component, component.getLocalBounds());
            component.repaint();
            pastItsParent(component, component.getLocalBounds());
        }

        /** Repaints one area of the component (its own coordinates) and counts it: many parts that move together asked
            as one rectangle (WP10: the glass's traces, 17 small rectangles painted 50 times slower than the one around
            them, as the software renderer clips a kept image to each). */
        void askArea(juce::Component& component, juce::Rectangle<int> area)
        {
            note(component, area);
            component.repaint(area);
            pastItsParent(component, area);
        }

        /** A section painted: the window is on screen. */
        void arrived() const
        {
            if (onArrived)
                onArrived();
        }

        /** Every repaint asked for so far, and the components that asked since `forget`, with the area each asked for in
            its own coordinates. */
        [[nodiscard]] int asked() const noexcept { return count; }
        [[nodiscard]] const std::vector<juce::Component*>& since() const noexcept { return recent; }
        [[nodiscard]] const std::vector<juce::Rectangle<int>>& areasSince() const noexcept { return recentAreas; }
        void forget()
        {
            recent.clear();
            recentAreas.clear();
        }

        std::function<void()> onAsked, onArrived;

    private:
        /** A component painted past its parent's edge (both set setPaintingIsUnclipped: the combine block's Amount,
            whose rings reach past the block's 44, 0.11.0 bundle 3): JUCE stops a child's repaint at each parent's edge,
            so the area is asked again of the first parent that clips. Not counted: the same paint. */
        static void pastItsParent(juce::Component& component, juce::Rectangle<int> area)
        {
            if (! component.isPaintingUnclipped())
                return;
            const juce::Component* from = &component;
            auto* parent = component.getParentComponent();
            while (parent != nullptr && parent->isPaintingUnclipped())
            {
                from = parent;
                parent = parent->getParentComponent();
            }
            if (parent != nullptr && from != &component)
                parent->repaint(parent->getLocalArea(&component, area));
        }

        void note(juce::Component& component, juce::Rectangle<int> area)
        {
            ++count;
            if (recent.size() < 256)
            {
                recent.push_back(&component);
                recentAreas.push_back(area);
            }
            if (onAsked)
                onAsked();
        }

        int count = 0;
        std::vector<juce::Component*> recent;
        std::vector<juce::Rectangle<int>> recentAreas;
    };
}
