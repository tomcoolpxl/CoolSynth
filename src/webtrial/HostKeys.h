#pragma once

#if COOLSYNTH_WEB_TRIAL

/*
    The web editor's keys to the host (docs/design/web-ui-trial.md, "The web editor in the plugin"): a key the page does
    not use is posted to the host's window as a Windows key message, as JUCE's own window does with a key a C++ editor
    leaves unused (juce_Windowing_windows.cpp, HWNDComponentPeer::forwardMessageToParent: PostMessage to the parent
    window, GetAncestor GA_PARENT, not the desktop). The focus stays where it is. Windows only, kept in its own file so
    windows.h meets no JUCE header; elsewhere post sends nothing (Sent::noParent). Compiled only with COOLSYNTH_WEB_TRIAL.
*/
namespace coolsynth::webtrial::hostkeys
{
    enum class Sent { posted, noParent, noKey };

    /** A key going down or up, posted to the parent of the editor's window (its peer's native handle). virtualKey is a
        Windows virtual key code, the page's KeyboardEvent.keyCode (Chromium on Windows gives the virtual key there). */
    Sent post(void* editorWindow, int virtualKey, bool down, bool repeat, bool alt);

    /** The parent window's class name and handle, for the log ("Ableton Live Window Class", ...). */
    const char* describeParent(void* editorWindow);
}

#endif
