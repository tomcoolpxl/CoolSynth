#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The frame clock (D375, WP04; docs/design/INTERFACE_ARCHITECTURE.md "A frame"): one juce::VBlankAttachment on the
    board, so frames follow the screen. Each call hands the board its frame, `frame(secondsNow)`; the board does the
    work in the architecture's order.

    Windows closed but alive: some hosts keep an editor after its window is closed and say it is still showing (Logic,
    Live). The clock counts the time in which a repaint was asked for and no paint came; after half a second of that it
    calls the window asleep (the board lowers the live tap's "wanted" flag) and runs the frame only four times a second
    until a paint arrives. Message thread.
*/
namespace coolsynth::panel
{
    class FrameClock
    {
    public:
        FrameClock(juce::Component& board, std::function<void(double)> onFrame)
            : frame(std::move(onFrame)), attachment(&board, [this](double secondsNow) { tick(secondsNow); })
        {
        }

        /** A control asked for a repaint: a paint should follow. */
        void repaintAsked() noexcept
        {
            if (! waiting)
            {
                waiting = true;
                askedAt = -1.0;
            }
        }

        /** A paint came: the window is really on screen. */
        void paintArrived() noexcept
        {
            waiting = false;
            sleeping = false;
        }

        /** True while repaints were asked for and no paint came for half a second. */
        [[nodiscard]] bool asleep() const noexcept { return sleeping; }

        /** One tick of the clock at `secondsNow`, as the screen's frame calls it; public for tests. */
        void tick(double secondsNow)
        {
            if (waiting)
            {
                if (askedAt < 0.0)
                    askedAt = secondsNow;
                else if (secondsNow - askedAt >= 0.5)
                    sleeping = true;
            }
            if (sleeping)
            {
                if (secondsNow - lastSleepyFrame < 0.25)
                    return;
                lastSleepyFrame = secondsNow;
            }
            frame(secondsNow);
        }

    private:
        std::function<void(double)> frame;
        bool waiting = false, sleeping = false;
        double askedAt = -1.0, lastSleepyFrame = -1.0e9;
        juce::VBlankAttachment attachment; // last: it calls tick, which needs the rest
    };
}
