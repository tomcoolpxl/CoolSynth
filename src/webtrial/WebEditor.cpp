#include "webtrial/WebEditor.h"

#include <map>
#if defined(_WIN32)
 #include <process.h> // _getpid
#else
 #include <unistd.h> // getpid
#endif

#include "plugin/SynthAudioProcessor.h"
#include "webtrial/WebTrialView.h"

/*
    The web editor: an AudioProcessorEditor holding the trial's view (WebTrialView.h) on the Play view page. The page
    never scrolls: it scales its tallest state to fit the editor's width and height (shared/editor.js, CSS zoom, so
    text is laid out again rather than a picture stretched), the rest its background. The editor opens 1280 wide and
    as high as that tallest state was measured (knownPageHeight: earlier editors of this program, else the last
    program's), both times the kept scale (Preferences' Window size, a project's, the last corner drag's), and keeps
    that shape when the host or the corner resizes it, from half to twice; such a resize is the kept scale. Only when no
    measurement was known yet (900 guessed) does it resize itself, once, to the page's first measurement; after that a
    taller state the page meets later is fitted by the page (a smaller zoom) and kept for the next editor, never by
    resizing an open editor: hosts take an editor that resizes itself badly. The log: one file per program in the temp
    folder, CoolSynth-webeditor/<program>-<process id>.txt, each line after the instance's number.
*/
namespace coolsynth::webtrial
{
    namespace
    {
        constexpr int guessedHeight = 900; // before any page measured its tallest state

        /** The editor's first size: 1280 wide by the page's height at the kept scale (Preferences' Window size, a
            project's own, a corner drag's), both smaller if that is taller than 90 % of the main screen's free height. */
        juce::Point<int> firstSize(int pageHeight, double kept)
        {
            double scale = kept;
            if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                if (const int room = juce::roundToInt(screen->userBounds.getHeight() * 0.9f); room > 0 && pageHeight * scale > room)
                    scale = static_cast<double>(room) / pageHeight;
            scale = juce::jlimit(0.5, 2.0, scale); // the size limits
            return { juce::roundToInt(pageWidth * scale), juce::roundToInt(pageHeight * scale) };
        }

        juce::int64 processId()
        {
           #if defined(_WIN32)
            return static_cast<juce::int64>(_getpid());
           #else
            return static_cast<juce::int64>(getpid());
           #endif
        }

        /** The log file of this program: every instance's editor writes to it, on a developer's word (logWanted). */
        juce::File logFile()
        {
            if (! logWanted())
                return {};
            const auto program = juce::File::getSpecialLocation(juce::File::hostApplicationPath).getFileNameWithoutExtension();
            const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth-webeditor");
            (void) folder.createDirectory();
            return folder.getChildFile((program.isNotEmpty() ? program : juce::String("program")) + "-"
                                       + juce::String(processId()) + ".txt");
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
                : juce::AudioProcessorEditor(s), synth(s), tag("#" + juce::String(instanceNumber(s))), file(logFile())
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
                settings.liveReader = 0;   // the editor's reader, the old panel's
                settings.fit = true;
                const int known = knownPageHeight();
                guessed = known == 0;
                pageHeight = guessed ? guessedHeight : known;
                settings.onPageHeight = [this](int tallest, int) { pageMeasured(tallest); };
                view = makeView(s, std::move(settings));
                addAndMakeVisible(*view);
                shapeFor(pageHeight);
                setConstrainer(&shape);
                setResizable(true, true);
                write("first size for a page " + juce::String(pageHeight) + " px high at 1280 wide ("
                      + (guessed ? juce::String("guessed: no page measured yet") : juce::String("as pages measured it")) + "), scale "
                      + juce::String(s.keptEditorScale(), 2));
                fitToKeptScale();
                openedAt = juce::Time::getMillisecondCounterHiRes();
            }

            /** The kept scale's size (the first, or Preferences' Window size chosen): its own resize, not kept as a
                corner drag's. */
            void fitToKeptScale()
            {
                const auto size = firstSize(pageHeight, synth.keptEditorScale());
                const juce::ScopedValueSetter<bool> own(sizing, true);
                setSize(size.x, size.y);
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
                      + juce::String(100.0 * std::min(static_cast<double>(getWidth()) / pageWidth, static_cast<double>(getHeight()) / pageHeight), 1)
                      + " %, screen scale " + juce::String(scale, 2));
                // a corner drag or the host's resize: the project keeps that scale, the next editor opens at it (as
                // the old panel kept it); the editor's own sizes keep the scale asked for
                if (! sizing && getWidth() > 0)
                    synth.keepEditorScale(static_cast<double>(getWidth()) / pageWidth);
            }

        private:
            void shapeFor(int height)
            {
                shape.setFixedAspectRatio(static_cast<double>(pageWidth) / height);
                shape.setSizeLimits(pageWidth / 2, height / 2, pageWidth * 2, height * 2);
            }

            /** The page measured its tallest state: the editor takes its shape once, only when its height was guessed. */
            void pageMeasured(int tallest)
            {
                if (! guessed || resizedOnce || tallest == pageHeight)
                    return;
                resizedOnce = true;
                const double scale = static_cast<double>(getWidth()) / pageWidth;
                write("the page measured " + juce::String(tallest) + " px for its tallest state, not the guessed "
                      + juce::String(pageHeight) + ": the editor takes that shape, once");
                pageHeight = tallest;
                shapeFor(pageHeight);
                const juce::ScopedValueSetter<bool> own(sizing, true);
                setSize(getWidth(), juce::roundToInt(pageHeight * scale));
            }

            static int& opened()
            {
                static int count = 0;
                return count;
            }

            void write(const juce::String& line)
            {
                if (file == juce::File())
                    return;
                const auto now = juce::Time::getCurrentTime();
                file.appendText(now.formatted("%H:%M:%S.") + juce::String(now.getMilliseconds()).paddedLeft('0', 3) + " " + tag + " " + line + "\n",
                                false, false, "\n");
            }

            SynthAudioProcessor& synth;
            juce::String tag;
            juce::File file;
            juce::ComponentBoundsConstrainer shape;
            std::unique_ptr<juce::Component> view;
            double openedAt = 0.0;
            int pageHeight = guessedHeight;
            bool guessed = true, resizedOnce = false, sizing = false;
        };
    }

    juce::AudioProcessorEditor* makeEditor(SynthAudioProcessor& synth) { return new WebEditor(synth, "play"); }

    void fitToWindowSize(juce::Component* within)
    {
        if (within == nullptr)
            return;
        auto* editor = dynamic_cast<WebEditor*>(within);
        if (editor == nullptr)
            editor = within->findParentComponentOfClass<WebEditor>();
        if (editor != nullptr)
            editor->fitToKeptScale();
    }
}
