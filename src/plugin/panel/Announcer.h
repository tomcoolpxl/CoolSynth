#pragma once

#include <deque>

#include <juce_gui_basics/juce_gui_basics.h>

/*
    What is said (WP12, "What is said"): a line said through the screen reader, apart from where its focus is.

    On Windows a UI Automation notification event (UiaRaiseNotificationEvent, Windows 10 1709 and later) from a provider
    of its own on a hidden 1 by 1 child window of the editor's window, kind Other, activity "panel.notice", processing
    MostRecent (ImportantMostRecent for a refusal or an error), nothing when no client listens (AnnouncerWindows.cpp).
    JUCE's own postAnnouncement speaks through SAPI on Windows, not through the screen reader, so it is used only on the
    Mac and elsewhere (VoiceOver's own request). The same words twice within 1.5 s are said once.

    Every line is also kept, with its time, the last 32: the tests read them, and the MCP's read_screen prints the last
    eight as its SAID block. With no window (the tests) nothing goes out; the lines are still kept. Message thread.
*/
namespace coolsynth::panel
{
    class Announcer
    {
    public:
        struct Line
        {
            juce::String text;
            juce::uint32 at = 0; // juce::Time::getMillisecondCounter()
            bool important = false;
        };

        /** `window`: the component whose window the notices come from (the editor). */
        explicit Announcer(juce::Component& window);
        ~Announcer();

        /** Says `text` (empty: nothing). `important`: a refusal or an error. */
        void say(const juce::String& text, bool important = false);

        [[nodiscard]] const std::deque<Line>& lines() const noexcept { return kept; }
        /** The last `count` lines, oldest first, each "12.3 s ago: words". */
        [[nodiscard]] juce::StringArray recent(int count) const;
        [[nodiscard]] int count() const noexcept { return total; }

    private:
        juce::Component& window;
        std::deque<Line> kept;
        int total = 0;
        struct Native;
        std::unique_ptr<Native> native;
    };
}
