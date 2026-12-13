#pragma once

#include <juce_graphics/juce_graphics.h>

/*
    The app's own window and the system (the green flash, after 0.11.0): Windows only, nothing elsewhere. Never used on a
    host's window.
*/
namespace coolsynth::panel::windowFrame
{
    /** Windows 11: the window's caption and border colours (DWMWA_CAPTION_COLOR 35, DWMWA_BORDER_COLOR 34), and dark
        mode for its caption buttons (DWMWA_USE_IMMERSIVE_DARK_MODE 20) when the colour is dark; false where the system has
        no such attributes (an older Windows) or the call failed. `nativeHandle` the window's HWND. */
    bool setColours(void* nativeHandle, juce::Colour ground);

    /** The window's own WM_SHOWWINDOW sent to it: JUCE's Direct2D context answers it with a full paint at once
        (handleShowWindow), not at the next screen refresh. False where not on Windows. */
    bool paintNow(void* nativeHandle);
}
