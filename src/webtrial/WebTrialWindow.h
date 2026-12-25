#pragma once

#if COOLSYNTH_WEB_TRIAL

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

class SynthAudioProcessor;

/*
    The web UI trial (docs/design/web-ui-trial.md): the top strip as a web page in JUCE's WebBrowserComponent (WebView2),
    in a second window of the standalone app started with --web-trial. Compiled only with COOLSYNTH_WEB_TRIAL. Its page
    is read from src/webtrial/page, src/webtrial/page-kit with --web-trial=kit, or COOLSYNTH_WEB_TRIAL_DIR, and loads
    again by itself when a file there changes.
*/
namespace coolsynth::webtrial
{
    /** The trial's window, shown; the caller keeps it and drops it before the processor goes. page "kit" shows the kit
        version (src/webtrial/page-kit, from --web-trial=kit), "link" the page that talks through the link
        (src/webtrial/page-link, LinkBridge.h), another name src/webtrial/page-<name> when it is there, anything else
        the first page. */
    [[nodiscard]] std::unique_ptr<juce::DocumentWindow> openWindow(SynthAudioProcessor&, const juce::String& page = {});
}

#endif
