#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    A picture of a part of the app's window as the screen shows it, the web view in it included, for the MCP server's
    screenshot (src/mcp). JUCE's createComponentSnapshot cannot see a native web view, and JUCE gives no way to its
    WebView2 object (CapturePreview), so on Windows the window draws itself into a bitmap: PrintWindow with
    PW_RENDERFULLCONTENT, as Chromium's own ui/snapshot does for windows drawn by DirectComposition. Elsewhere none.
*/
namespace coolsynth::webtrial
{
    /** `area` of `component` (its own coordinates), in the screen's pixels; invalid, with the reason, when the window
        cannot be pictured here. Message thread. */
    [[nodiscard]] juce::Image pictureOfWindow(juce::Component& component, juce::Rectangle<int> area, juce::String& error);
}
