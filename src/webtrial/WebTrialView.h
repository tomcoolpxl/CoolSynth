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
        /** Tests only: the view makes no web view and loads nothing, as a web view that never starts; its notice is
            reached through stepPageStart, without a window. */
        bool withoutWebView = false;
    };

    // ---- a page that does not start ------------------------------------------------------------------------------
    /** How long a view waits, from the moment it first shows, for its page's first "ready" before it says the screen
        did not start. A warm start is ready in under a second (0.7 s in Live, D688); WebView2's first start on a
        computer, which makes its user data folder and starts its browser process, takes a few seconds on a slow
        machine; ten seconds leaves room for that, and a page that comes later still takes the notice away. */
    inline constexpr int pageStartLimitMs = 10000;

    /** The system's web view, for the notice's words. */
    enum class WebViewKind { webView2, wkWebView, webKitGtk };
    [[nodiscard]] WebViewKind thisSystemsWebView();

    /** Why a view shows its notice instead of its page. */
    enum class StartFailure
    {
        notFound, // the web view is not on this computer (JUCE's areOptionsSupported said no)
        noReady   // the web view was made but the page never said ready within pageStartLimitMs
    };

    /** The notice's words: what happened in one line, what to do on this system, and the log file. */
    [[nodiscard]] juce::String startNoticeWords(WebViewKind, StartFailure, const juce::File& logFile);

    /** The log file of this program: CoolSynth-webeditor/<program>-<process id>.txt in the temp folder. Written on a
        developer's word (logWanted), and always for a page that did not start. */
    [[nodiscard]] juce::File programLogFile();

    /** WebView2's user data folder for these options: CoolSynth-webtrial in the temp folder, shared by every view
        in every program (one browser process), unless `optionsKey` is not empty: WebView2 refuses a second process
        whose environment options differ from those of the browser process already running on a folder
        (HRESULT_FROM_WIN32(ERROR_INVALID_STATE), CreateCoreWebView2EnvironmentWithOptions), so other options get
        a folder of their own, named after them. */
    [[nodiscard]] juce::File webViewDataFolder(const juce::String& optionsKey);
    /** The environment variables WebView2 reads into its environment options (WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS,
        WEBVIEW2_BROWSER_EXECUTABLE_FOLDER, WEBVIEW2_CHANNEL_SEARCH_KIND, WEBVIEW2_RELEASE_CHANNELS), those set, as one
        string; empty when none is set. */
    [[nodiscard]] juce::String webViewOptionsKey();

    /** Tests: the view's wait for its page ends now, or its page says ready now, as the timer and the page would.
        Returns whether the view shows its notice; false for a component that is no view. Message thread. */
    enum class StartStep { waitEnds, pageReady, none };
    bool stepPageStart(juce::Component& view, StartStep);
    /** Tests: the words of the view's notice, empty when it shows none. */
    [[nodiscard]] juce::String startNoticeShown(juce::Component& view);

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
        /** Files dragged from the system's file manager at `at` (pageArea's points), as a real drag delivers them
            (docs/design/web-ui-trial.md, "Dropping a file"): the page names the card under it, which is lit while it
            takes them; `drop` lets go there (copied into your files, loaded as one undo step). `done` later, on the
            message thread, with the hint line's words and the card's picture key (empty: none). */
        virtual void dragFiles(const juce::StringArray& files, juce::Point<float> at, bool drop,
                               std::function<void(const juce::String& words, const juce::String& card)> done) = 0;
        /** The drag left the view: nothing lit. */
        virtual void dragFilesGone() = 0;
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
