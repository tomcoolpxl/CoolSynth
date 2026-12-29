#include "webtrial/NativeDrop.h"

// Kept in its own file so windows.h and the Objective-C runtime meet no JUCE header (as HostKeys.cpp).

#if defined(_WIN32)

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <ole2.h>

#include <cstring>

#if defined(_MSC_VER)
 #pragma comment(lib, "ole32.lib")
#endif

namespace coolsynth::webtrial::nativedrop
{
    namespace
    {
        struct Seen
        {
            int windows = 0, taken = 0;
        };

        /** JUCE names its window classes "JUCE_" and a number (juce_Windowing_windows.cpp): a JUCE window keeps its own
            drop target. */
        bool isJuceWindow(HWND hwnd)
        {
            char name[64] {};
            GetClassNameA(hwnd, name, static_cast<int>(sizeof(name)));
            return std::strncmp(name, "JUCE_", 5) == 0;
        }

        BOOL CALLBACK takeOne(HWND hwnd, LPARAM seen)
        {
            auto& s = *reinterpret_cast<Seen*>(seen);
            if (isJuceWindow(hwnd))
                return TRUE;
            ++s.windows;
            // a window of WebView2's own browser process refuses (another process's); the one in this process that
            // took drops gives its target up
            if (RevokeDragDrop(hwnd) == S_OK)
                ++s.taken;
            return TRUE;
        }
    }

    std::string takeFromWebView(void* window)
    {
        if (window == nullptr)
            return "file drops: no window yet";
        Seen seen;
        EnumChildWindows(static_cast<HWND>(window), takeOne, reinterpret_cast<LPARAM>(&seen));
        return "file drops: the web view's drop target taken off " + std::to_string(seen.taken) + " of its "
               + std::to_string(seen.windows) + " windows (none: taken before, or WebView2 took none here)";
    }
}

#elif defined(__APPLE__)

#include <objc/message.h>
#include <objc/runtime.h>

namespace coolsynth::webtrial::nativedrop
{
    namespace
    {
        /** The WKWebViews in `view` and its subviews, each told to stop asking for drags; how many. */
        int unregisterIn(id view, Class webView)
        {
            if (view == nullptr)
                return 0;
            if (reinterpret_cast<BOOL (*)(id, SEL, Class)>(objc_msgSend)(view, sel_registerName("isKindOfClass:"), webView))
            {
                reinterpret_cast<void (*)(id, SEL)>(objc_msgSend)(view, sel_registerName("unregisterDraggedTypes"));
                return 1;
            }
            int n = 0;
            const id subviews = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(view, sel_registerName("subviews"));
            const auto count = reinterpret_cast<unsigned long (*)(id, SEL)>(objc_msgSend)(subviews, sel_registerName("count"));
            for (unsigned long i = 0; i < count; ++i)
                n += unregisterIn(reinterpret_cast<id (*)(id, SEL, unsigned long)>(objc_msgSend)(subviews, sel_registerName("objectAtIndex:"), i), webView);
            return n;
        }
    }

    std::string takeFromWebView(void* window)
    {
        const Class webView = objc_getClass("WKWebView");
        if (window == nullptr || webView == nullptr)
            return "file drops: no window or no WKWebView yet";
        const int n = unregisterIn(static_cast<id>(window), webView);
        return "file drops: " + std::to_string(n) + " web view(s) stopped taking drags";
    }
}

#else

namespace coolsynth::webtrial::nativedrop
{
    std::string takeFromWebView(void*)
    {
        return "file drops: not on this system (WebKitGTK runs in a process of its own; the drop stays the web view's)";
    }
}

#endif
