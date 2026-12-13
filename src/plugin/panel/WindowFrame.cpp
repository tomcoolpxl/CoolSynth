#include "plugin/panel/WindowFrame.h"

#if defined(_WIN32)

 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>

namespace coolsynth::panel::windowFrame
{
    namespace
    {
        // dwmapi.dll's DwmSetWindowAttribute, looked up at run time as the screen reader's calls are (no link change)
        using SetAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);

        SetAttribute setAttribute()
        {
            static const SetAttribute call = []() -> SetAttribute
            {
                auto* dll = LoadLibraryW(L"dwmapi.dll");
                return dll != nullptr ? reinterpret_cast<SetAttribute>(reinterpret_cast<void*>(GetProcAddress(dll, "DwmSetWindowAttribute"))) : nullptr;
            }();
            return call;
        }
    }

    bool setColours(void* nativeHandle, juce::Colour ground)
    {
        auto* hwnd = static_cast<HWND>(nativeHandle);
        auto call = setAttribute();
        if (hwnd == nullptr || call == nullptr || ! IsWindow(hwnd))
            return false;
        const COLORREF colour = RGB(ground.getRed(), ground.getGreen(), ground.getBlue());
        constexpr DWORD darkMode = 20, borderColour = 34, captionColour = 35;
        const BOOL dark = ground.getPerceivedBrightness() < 0.5f ? TRUE : FALSE;
        (void) call(hwnd, darkMode, &dark, sizeof(dark)); // Windows 10 2004 and later; refused before, no harm
        const bool border = SUCCEEDED(call(hwnd, borderColour, &colour, sizeof(colour)));
        const bool caption = SUCCEEDED(call(hwnd, captionColour, &colour, sizeof(colour)));
        return border && caption;
    }

    bool paintNow(void* nativeHandle)
    {
        auto* hwnd = static_cast<HWND>(nativeHandle);
        if (hwnd == nullptr || ! IsWindow(hwnd) || ! IsWindowVisible(hwnd))
            return false;
        SendMessageW(hwnd, WM_SHOWWINDOW, TRUE, 0);
        return true;
    }
}

#else

namespace coolsynth::panel::windowFrame
{
    bool setColours(void*, juce::Colour) { return false; }
    bool paintNow(void*) { return false; }
}

#endif
