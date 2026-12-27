#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

class SynthAudioProcessor;
namespace coolsynth::ui { class ComputerKeys; }

/*
    The web UI trial's view (docs/design/web-ui-trial.md): a page in JUCE's WebBrowserComponent (WebView2), its bridge
    to the synth (the first pages' relays and the link, LinkBridge.h), its log and its keys. One component, shown by the
    web editor (WebEditor.h). Each view has its own bridge to its own processor.
*/
namespace coolsynth::webtrial
{
    struct ViewSettings
    {
        /** The page: "" the first page (src/webtrial/page), else src/webtrial/page-<name> when it is there, else
            page-play; built into the program, or a developer's checkout's (COOLSYNTH_WEB_PAGES). */
        juce::String page;
        /** The log: its file, emptied first or added to, and the words before each line (an instance's number). */
        juce::File logFile;
        bool freshLog = true;
        juce::String logTag;
        /** The live record's reader (LiveState::readFor): 0 the web editor's (the old panel's); 1 the other (the
            default; the second window that used it is gone). */
        int liveReader = 1;
        /** The page fitted to the view, never scrolling (shared/editor.js; fit=1 in its address): its tallest state
            scaled to the view's width and height. tall= in its address is knownPageHeight(), the floor of the page's
            own measuring. */
        bool fit = true;
        /** Called on the message thread when the page measured its tallest state anew (editorFit): the height it fits,
            the floor included, and its own measurement, CSS px at zoom 1, 1280 wide. */
        std::function<void(int tallest, int measured)> onPageHeight;
    };

    /** A developer's word, COOLSYNTH_WEB_LOG=1 in the environment: the views' and the web editor's log files, with their
        timing lines, are written. Else none is. */
    [[nodiscard]] bool logWanted();

    /** The view, its page loading. The caller drops it before the processor goes. */
    [[nodiscard]] std::unique_ptr<juce::Component> makeView(SynthAudioProcessor&, ViewSettings);

    /** A view's page as the app's MCP server reaches it (src/mcp, shared/screen.js). Message thread. */
    class PageAccess
    {
    public:
        virtual ~PageAccess() = default;
        /** Runs a script in the page; `done` later, on the message thread, with its value (a string, a number, an
            object read from its JSON) or, when the page could not run it, the reason. */
        virtual void evaluate(const juce::String& script, std::function<void(const juce::var& value, const juce::String& error)> done) = 0;
        /** The component the page fills: its place in the window is the page's (0, 0). */
        [[nodiscard]] virtual juce::Component& pageArea() = 0;
        /** The computer keys the page plays (the app's), on the synth's keyboard state. */
        [[nodiscard]] virtual coolsynth::ui::ComputerKeys& computerKeys() = 0;
    };

    /** The first view inside `within` (the app's window, an editor), or none. Here, so a program that has no view
        (the renderer, the normalizer) still links what calls it. */
    [[nodiscard]] inline PageAccess* findPage(juce::Component* within)
    {
        if (within == nullptr)
            return nullptr;
        if (auto* page = dynamic_cast<PageAccess*>(within))
            return page;
        for (auto* child : within->getChildren())
            if (auto* page = findPage(child))
                return page;
        return nullptr;
    }

    /** The Play view page's width, and the height of its tallest state as a page measured it: the largest this program
        measured, else the last program's (kept in %TEMP%/CoolSynth-webeditor/play-page-height.txt), else 0. */
    constexpr int pageWidth = 1280;
    [[nodiscard]] int knownPageHeight();
    /** A page's measurement of its tallest state (the view calls it); the largest of this program is kept. */
    void rememberPageHeight(int measured);
}
