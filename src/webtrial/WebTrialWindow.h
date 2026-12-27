#pragma once

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

class SynthAudioProcessor;

/*
    The web UI trial (docs/design/web-ui-trial.md): the top strip as a web page in JUCE's WebBrowserComponent (WebView2),
    in a second window of the standalone app started with --web-trial. Its page is the Play view's built into the
    program, or with COOLSYNTH_WEB_PAGES naming a checkout src/webtrial/page, page-kit (--web-trial=kit) or another
    page-<name> from its disk, loaded again by itself when a file there changes.
*/
namespace coolsynth::webtrial
{
    /** The trial's window, shown; the caller keeps it and drops it before the processor goes. page "kit" shows the kit
        version (src/webtrial/page-kit, from --web-trial=kit), "link" the page that talks through the link
        (src/webtrial/page-link, LinkBridge.h), another name src/webtrial/page-<name> when it is there, anything else
        the first page. */
    [[nodiscard]] std::unique_ptr<juce::DocumentWindow> openWindow(SynthAudioProcessor&, const juce::String& page = {});
}
