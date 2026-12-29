#pragma once

#include <functional>
#include <string>
#include <vector>

/*
    A file dragged from the system's file manager onto the web editor (docs/design/screen.md, "Dropping a file").
    The web view would take the drop itself, and its page would get the file's contents without its path; the synth
    needs the path to copy the file into your files. So the web view's own drop handling is taken off and the drop
    comes to the view (ScreenView.cpp), which asks the page only which card lies under the pointer.

    - Windows (WebView2): each of the web view's windows that belongs to this process gets a drop target of ours in
      place of WebView2's (RevokeDragDrop, then RegisterDragDrop), as Tauri's wry takes WebView2's drops. Revoking
      alone was not enough: on Windows 11 with a current WebView2 none of its windows held a target to revoke at the
      page's ready, yet the web view still takes the drag. Ours hands the files' paths and the pointer to `handler`.
    - macOS (WKWebView): the web view stops asking for drags (unregisterDraggedTypes); AppKit then gives the drag to the
      view under it that asks, JUCE's (ScreenView is a FileDragAndDropTarget). `handler` is not used.
    - Linux (WebKitGTK): nothing. JUCE runs the web view in a process of its own inside an XEmbed window, which the
      JUCE window cannot take a drop from; the drop stays the web view's and loads nothing.
*/
namespace coolsynth::screen::nativedrop
{
    enum class Phase { enter, move, leave, drop };

    /** A drag over the web view: the files' full paths (UTF-8; empty on leave), the pointer in the screen's physical
        pixels. Called on the thread that took the drop (the message thread). */
    using Handler = std::function<void(Phase, const std::vector<std::string>& files, int screenX, int screenY)>;

    /** Takes the drop from the web views inside `window` (the editor's native window: an HWND or an NSView); lines for
        the view's log saying what was done, each window and each result on Windows. Call it again after the web view
        made its windows (each page's ready): a window already ours is taken again, harmlessly. */
    std::string takeFromWebView(void* window, Handler handler);
}
