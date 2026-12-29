#pragma once

#include <string>

/*
    A file dragged from the system's file manager onto the web editor (docs/design/web-ui-trial.md, "Dropping a file").
    The web view would take the drop itself, and its page would get the file's contents without its path; the synth
    needs the path to copy the file into your files. So the web view's own drop handling is taken off and the drop
    falls through to the JUCE window it lies in, whose view (WebTrialView.cpp, a FileDragAndDropTarget) asks the page
    only which card lies under the pointer.

    - Windows (WebView2): its windows inside the editor's window give up their OLE drop target (RevokeDragDrop); OLE
      then looks for a drop target up the parent windows and finds JUCE's (as Tauri's wry takes WebView2's drops,
      registering its own target on the same windows).
    - macOS (WKWebView): the web view stops asking for drags (unregisterDraggedTypes); AppKit then gives the drag to the
      view under it that asks, JUCE's.
    - Linux (WebKitGTK): nothing. JUCE runs the web view in a process of its own inside an XEmbed window, which the
      JUCE window cannot take a drop from; the drop stays the web view's and loads nothing.
*/
namespace coolsynth::webtrial::nativedrop
{
    /** Takes the drop from the web views inside `window` (the editor's native window: an HWND or an NSView); words for
        the view's log saying what was done. Call it again after the web view made its windows (each page's ready). */
    std::string takeFromWebView(void* window);
}
