#if COOLSYNTH_WEB_TRIAL

#include "webtrial/HostKeys.h"

#if ! defined(_WIN32)

// Off Windows no key is posted (Windows key messages only): the page's unused keys stay with the web view.
namespace coolsynth::webtrial::hostkeys
{
    Sent post(void*, int, bool, bool, bool) { return Sent::noParent; }

    const char* describeParent(void*) { return "(host keys work on Windows only)"; }
}

#else

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>

namespace coolsynth::webtrial::hostkeys
{
    namespace
    {
        /** JUCE's getParent (juce_Windowing_windows.cpp): the parent window, never the desktop. */
        HWND parentOf(void* editorWindow)
        {
            if (editorWindow == nullptr)
                return nullptr;
            const auto p = GetAncestor(static_cast<HWND>(editorWindow), GA_PARENT);
            return p != GetDesktopWindow() ? p : nullptr;
        }
    }

    Sent post(void* editorWindow, int virtualKey, bool down, bool repeat, bool alt)
    {
        const HWND parent = parentOf(editorWindow);
        if (parent == nullptr)
            return Sent::noParent;
        if (virtualKey <= 0 || virtualKey > 0xfe)
            return Sent::noKey;
        // lParam as Windows builds it for a key message (learn.microsoft.com, WM_KEYDOWN, WM_KEYUP): the repeat count 1,
        // the scan code in bits 16 to 23, the extended key in bit 24, Alt in bit 29, the previous state in bit 30 (down
        // already: a repeat, or any key going up), the transition in bit 31 (1 going up)
        const UINT scan = MapVirtualKeyW(static_cast<UINT>(virtualKey), MAPVK_VK_TO_VSC_EX);
        LPARAM lParam = 1;
        lParam |= static_cast<LPARAM>(scan & 0xff) << 16;
        if ((scan & 0xff00) == 0xe000)
            lParam |= LPARAM(1) << 24;
        if (alt)
            lParam |= LPARAM(1) << 29;
        if (repeat || ! down)
            lParam |= LPARAM(1) << 30;
        if (! down)
            lParam |= LPARAM(1) << 31;
        // with Alt, or F10, the system key messages, as Windows sends them
        const bool system = alt || virtualKey == VK_F10;
        const UINT message = down ? (system ? WM_SYSKEYDOWN : WM_KEYDOWN) : (system ? WM_SYSKEYUP : WM_KEYUP);
        return PostMessageW(parent, message, static_cast<WPARAM>(virtualKey), lParam) ? Sent::posted : Sent::noParent;
    }

    const char* describeParent(void* editorWindow)
    {
        static thread_local char text[400];
        const HWND parent = parentOf(editorWindow);
        if (parent == nullptr)
            return "(no parent window)";
        char name[256] = {}, rootName[256] = {};
        GetClassNameA(parent, name, sizeof(name));
        const HWND root = GetAncestor(parent, GA_ROOT);
        if (root != nullptr)
            GetClassNameA(root, rootName, sizeof(rootName));
        std::snprintf(text, sizeof(text), "(parent window class \"%s\" %p, its top window class \"%s\" %p)", name,
                      static_cast<void*>(parent), rootName, static_cast<void*>(root));
        return text;
    }
}

#endif // _WIN32

#endif
