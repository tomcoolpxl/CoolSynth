#include "plugin/panel/Announcer.h"

#include "plugin/panel/AnnouncerWindows.h"

namespace coolsynth::panel
{
    struct Announcer::Native
    {
        uia::NoticeWindow* window = nullptr;
        ~Native() { uia::closeNoticeWindow(window); }
    };

    Announcer::Announcer(juce::Component& w) : window(w), native(std::make_unique<Native>()) {}

    Announcer::~Announcer() = default;

    void Announcer::say(const juce::String& text, bool important)
    {
        const auto words = text.trim();
        if (words.isEmpty())
            return;
        const auto now = juce::Time::getMillisecondCounter();
        // the same words twice within 1.5 s: said once
        if (! kept.empty() && kept.back().text == words && now - kept.back().at < 1500)
            return;
        kept.push_back({ words, now, important });
        ++total;
        while (kept.size() > 32)
            kept.pop_front();
        auto* peer = window.getPeer();
        if (peer == nullptr)
            return; // no window (the tests): kept only
       #if JUCE_WINDOWS
        // a notification event through UI Automation, from the notice window under the editor's window
        auto* parent = peer->getNativeHandle();
        if (native->window != nullptr && uia::parentOf(native->window) != parent)
        {
            uia::closeNoticeWindow(native->window);
            native->window = nullptr;
        }
        if (native->window == nullptr)
            native->window = uia::openNoticeWindow(parent);
        (void) uia::raiseNotice(native->window, words.toWideCharPointer(), important);
       #else
        juce::AccessibilityHandler::postAnnouncement(words, important ? juce::AccessibilityHandler::AnnouncementPriority::high
                                                                      : juce::AccessibilityHandler::AnnouncementPriority::medium);
       #endif
    }

    juce::StringArray Announcer::recent(int count) const
    {
        juce::StringArray out;
        const auto now = juce::Time::getMillisecondCounter();
        const int from = juce::jmax(0, static_cast<int>(kept.size()) - count);
        for (int i = from; i < static_cast<int>(kept.size()); ++i)
        {
            const auto& l = kept[static_cast<std::size_t>(i)];
            out.add(juce::String(static_cast<double>(now - l.at) / 1000.0, 1) + " s ago: " + l.text + (l.important ? " (important)" : ""));
        }
        return out;
    }
}
