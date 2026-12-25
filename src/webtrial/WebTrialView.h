#pragma once

#if COOLSYNTH_WEB_TRIAL

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

class SynthAudioProcessor;

/*
    The web UI trial's view (docs/design/web-ui-trial.md): a page in JUCE's WebBrowserComponent (WebView2), its bridge
    to the synth (the first pages' relays and the link, LinkBridge.h), its log and its keys. One component, shown by the
    standalone's second window (--web-trial, WebTrialWindow.h) and by the plugin's web editor (WebEditor.h). Each view
    has its own bridge to its own processor. Compiled only with COOLSYNTH_WEB_TRIAL.
*/
namespace coolsynth::webtrial
{
    struct ViewSettings
    {
        /** The page: "" the first page (src/webtrial/page), else src/webtrial/page-<name> when it is there;
            COOLSYNTH_WEB_TRIAL_DIR wins over both. */
        juce::String page;
        /** The log: its file, emptied first or added to, and the words before each line (an instance's number). */
        juce::File logFile;
        bool freshLog = true;
        juce::String logTag;
        /** The live record's reader (LiveState::readFor): 0 the panel's, which the web editor takes in its place; 1 the
            second window's. */
        int liveReader = 1;
        /** The page scaled to the view's width (fit=1 in its address, shared/editor.js): the web editor's. */
        bool fitToWidth = false;
    };

    /** The view, its page loading. The caller drops it before the processor goes. */
    [[nodiscard]] std::unique_ptr<juce::Component> makeView(SynthAudioProcessor&, ViewSettings);
}

#endif
