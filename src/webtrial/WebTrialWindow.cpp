#if COOLSYNTH_WEB_TRIAL

#include "webtrial/WebTrialWindow.h"

#include "webtrial/WebTrialView.h"

/*
    The second window of the standalone app (--web-trial): the trial's view (WebTrialView.h) in a window of its own
    beside the panel, its log webtrial-log.txt beside the app's exe.
*/
namespace coolsynth::webtrial
{
    namespace
    {
        class TrialWindow final : public juce::DocumentWindow
        {
        public:
            TrialWindow(SynthAudioProcessor& synth, const juce::String& page)
                : juce::DocumentWindow(page == "kit" ? "CoolSynth web trial (the strip from the prototyping kit)"
                                       : page == "play" ? "CoolSynth web trial (the Play view through the link)"
                                       : page == "link" ? "CoolSynth web trial (the strip through the link)"
                                                        : "CoolSynth web trial (the strip as a web page)",
                                       juce::Colour(0xff0d1114), juce::DocumentWindow::allButtons)
            {
                ViewSettings settings;
                settings.page = page;
                settings.logFile = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getSiblingFile("webtrial-log.txt");
                settings.freshLog = true;
                settings.liveReader = 1; // beside the panel, which reads 0
                setUsingNativeTitleBar(true);
                setContentOwned(makeView(synth, std::move(settings)).release(), false);
                setResizable(true, false);
                // the Play view: as high as its tallest state was measured (the page fits it to any size, never
                // scrolling; shared/editor.js), 900 before any page measured it
                const int tall = knownPageHeight();
                centreWithSize(pageWidth, page == "play" ? (tall > 0 ? tall : 900) : 300);
                setVisible(true);
            }
            void closeButtonPressed() override { setVisible(false); }
        };
    }

    std::unique_ptr<juce::DocumentWindow> openWindow(SynthAudioProcessor& synth, const juce::String& page)
    {
        return std::make_unique<TrialWindow>(synth, page);
    }
}

#endif
