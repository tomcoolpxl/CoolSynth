#if COOLSYNTH_WEB_TRIAL

#include "webtrial/WebEditor.h"

#include <map>
#include <process.h> // _getpid: the trial is Windows only (WebTrial.cmake)

#include "plugin/SynthAudioProcessor.h"
#include "webtrial/WebTrialView.h"

/*
    The web editor: an AudioProcessorEditor holding the trial's view (WebTrialView.h) on the Play view page. The page is
    1280 wide; the editor opens 1280 by 900 (the second window's Play view height) and keeps that shape when the host
    or the corner resizes it, and the page scales to the editor's width (fit=1, shared/editor.js: CSS zoom, so text is
    laid out again at the new size rather than a picture stretched). The log: one file per program in the temp folder,
    CoolSynth-webeditor/<program>-<process id>.txt, each line after the instance's number.
*/
namespace coolsynth::webtrial
{
    namespace
    {
        constexpr int pageWidth = 1280, pageHeight = 900;

        juce::String chosenPage()
        {
            const auto v = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_WEB_EDITOR", {}).trim().toLowerCase();
            if (v.isEmpty() || v == "0" || v == "off" || v == "no")
                return {};
            return v == "1" || v == "on" || v == "yes" ? juce::String("play") : v;
        }

        /** The log file of this program: every instance's editor writes to it. */
        juce::File logFile()
        {
            const auto program = juce::File::getSpecialLocation(juce::File::hostApplicationPath).getFileNameWithoutExtension();
            const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth-webeditor");
            (void) folder.createDirectory();
            return folder.getChildFile((program.isNotEmpty() ? program : juce::String("program")) + "-"
                                       + juce::String(static_cast<juce::int64>(_getpid())) + ".txt");
        }

        /** A number for each processor, kept while the program runs: the log's "#1", "#2". Message thread. */
        int instanceNumber(const SynthAudioProcessor& synth)
        {
            static std::map<const SynthAudioProcessor*, int> numbers;
            const auto found = numbers.find(&synth);
            if (found != numbers.end())
                return found->second;
            const int n = static_cast<int>(numbers.size()) + 1;
            numbers[&synth] = n;
            return n;
        }

        class WebEditor final : public juce::AudioProcessorEditor
        {
        public:
            WebEditor(SynthAudioProcessor& s, const juce::String& page)
                : juce::AudioProcessorEditor(s), tag("#" + juce::String(instanceNumber(s))), file(logFile())
            {
                ++opened();
                write("web editor opened (page " + page + ", " + juce::String(s.inDaw() ? "in a host: " : "the app: ")
                      + juce::PluginHostType().getHostDescription() + ", " + juce::AudioProcessor::getWrapperTypeDescription(s.wrapperType)
                      + ", processor " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(&s))
                      + ", web editors open in this program " + juce::String(opened()) + ")");
                ViewSettings settings;
                settings.page = page;
                settings.logFile = file;
                settings.freshLog = false; // several instances and reopenings add to one file
                settings.logTag = tag;
                settings.liveReader = 0;   // the panel's reader: the web editor is in its place
                settings.fitToWidth = true;
                view = makeView(s, std::move(settings));
                addAndMakeVisible(*view);
                shape.setFixedAspectRatio(static_cast<double>(pageWidth) / pageHeight);
                shape.setSizeLimits(pageWidth / 2, pageHeight / 2, pageWidth * 2, pageHeight * 2);
                setConstrainer(&shape);
                setResizable(true, true);
                setSize(pageWidth, pageHeight);
                openedAt = juce::Time::getMillisecondCounterHiRes();
            }

            ~WebEditor() override
            {
                view = nullptr; // its timer, bridge and web view stop and go here, before the editor's base
                --opened();
                write("web editor closed after " + juce::String((juce::Time::getMillisecondCounterHiRes() - openedAt) / 1000.0, 1)
                      + " s; web editors open in this program " + juce::String(opened()));
            }

            void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff0d1114)); }

            void resized() override
            {
                if (view != nullptr)
                    view->setBounds(getLocalBounds());
                const auto scale = juce::Component::getApproximateScaleFactorForComponent(this);
                write("size " + juce::String(getWidth()) + " x " + juce::String(getHeight()) + ", the page at "
                      + juce::String(100.0 * getWidth() / pageWidth, 1) + " %, screen scale " + juce::String(scale, 2));
            }

        private:
            static int& opened()
            {
                static int count = 0;
                return count;
            }

            void write(const juce::String& line)
            {
                const auto now = juce::Time::getCurrentTime();
                file.appendText(now.formatted("%H:%M:%S.") + juce::String(now.getMilliseconds()).paddedLeft('0', 3) + " " + tag + " " + line + "\n",
                                false, false, "\n");
            }

            juce::String tag;
            juce::File file;
            juce::ComponentBoundsConstrainer shape;
            std::unique_ptr<juce::Component> view;
            double openedAt = 0.0;
        };
    }

    bool webEditorChosen() { return chosenPage().isNotEmpty(); }

    juce::AudioProcessorEditor* makeEditor(SynthAudioProcessor& synth) { return new WebEditor(synth, chosenPage()); }
}

#endif
