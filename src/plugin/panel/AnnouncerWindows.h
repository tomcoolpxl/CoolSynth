#pragma once

/*
    The Windows part of the Announcer (WP12): a hidden 1 by 1 child window whose own UI Automation provider raises the
    notification events. No JUCE here: AnnouncerWindows.cpp includes only the Windows headers. The functions of
    UIAutomationCore.dll are looked up when first needed, so a Windows without them (before 10 1709) says nothing.
    Message thread.
*/
namespace coolsynth::panel::uia
{
    struct NoticeWindow;

    /** A notice window under `parentHwnd` (the editor's window), or null. */
    NoticeWindow* openNoticeWindow(void* parentHwnd);
    void closeNoticeWindow(NoticeWindow*);
    /** The parent it was made under. */
    void* parentOf(const NoticeWindow*);
    /** Raises the notification; false when no client listens or the call is missing. */
    bool raiseNotice(NoticeWindow*, const wchar_t* text, bool important);
}
