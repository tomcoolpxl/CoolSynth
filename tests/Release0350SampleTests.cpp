// 0.35.0, the Sample's big screen (D667, the drawing docs/design/mockups/sample-screen-2026-12-23): a click on the Sample
// card's picture opens it; its flags move Start, End and the loop (Snap to zero puts them on a zero crossing), a drag one
// undo step; a selection's bar sets Start and End or the loop, or zooms; Zoom and Fit change only the view; nothing
// changes the recording. Behaviour and real faults only; the pictures "PanelSnapshot (0.35.0 sample)" write
// panel-0350-sample-*.png beside the test program. Processors and editors on the heap, each group a class of its own
// (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SampleScreen.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/SampleGenerator.h"
#include "synth/v3/Samples.h"
#include "synth/v3/UserLibrary.h"

#if JUCE_MSVC
 #define R350S_TEST_APART __declspec(noinline)
#else
 #define R350S_TEST_APART
#endif

namespace
{
namespace r350s
{
    using coolsynth::panel::sampleScreen::SampleEditor;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    juce::RangedAudioParameter* parameter(SynthAudioProcessor& synth, const juce::String& id)
    {
        return dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id));
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameter(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameter(synth, id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1000.0f;
    }

    /** A Sample slot's setting in the type's units (the generic settings hold 0 to 1): Sample, Slices, Count. */
    void setUnits(SynthAudioProcessor& synth, const juce::String& id, int param, float units)
    {
        namespace sv3 = coolsynth::synth::v3;
        if (auto* p = parameter(synth, id))
            p->setValueNotifyingHost(sv3::unitsToNormalised(sv3::SampleGenerator::descriptor().params[static_cast<std::size_t>(param)], units));
    }

    /** A panel of the look (1 Ice, 0 Fresh) on Basic Saw, its first source a Sample (`sample`: Glass 0 ... Harp 4). */
    std::unique_ptr<Opened> open(int look, int sample = 1)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        auto& model = o->synth->getInterfaceModel();
        const auto slots = model.slotsOf(0, 0);
        if (! slots.empty())
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(o->synth->getValueTreeState().getParameter(slots.front().typeId)))
                model.setSlotType(0, 0, 0, juce::jmax(0, choice->choices.indexOf("Sample")));
        setUnits(*o->synth, "pA.g1.p1", coolsynth::synth::v3::SampleGenerator::sample, static_cast<float>(sample));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = true;
        view.playOpen = false;
        view.lidOpen = true;
        view.keysFolded = false;
        view.showTab(0);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    juce::String click(PanelEditor& panel, const juce::String& name, std::optional<double> value = {}, const juce::String& choice = {})
    {
        const auto said = panel.clickForMcp(name, value, choice);
        panel.frameNow();
        return said;
    }

    /** The big screen opened by a click on the card's picture; its editor, or null. */
    SampleEditor* openBig(PanelEditor& panel)
    {
        (void) click(panel, "card.A.G1.picture");
        auto& full = panel.board().rack().unfolded();
        return full.isBig() ? dynamic_cast<SampleEditor*>(full.bigEditor()) : nullptr;
    }

    /** Whether a frame lies on a zero crossing of the recording's both sides together. */
    bool onZeroCrossing(const coolsynth::panel::sampleScreen::Recording& r, int f)
    {
        const auto sign = [&r](int at) { return r.mono(at) < 0.0f; };
        if (r.mono(f) == 0.0f)
            return true;
        return (f > 0 && sign(f - 1) != sign(f)) || (f + 1 < r.frames && sign(f) != sign(f + 1));
    }

    double bankSum(int sample)
    {
        namespace sv3 = coolsynth::synth::v3;
        const float* d = sv3::SampleBank::instance().data(sample, 0);
        double sum = 0.0;
        for (int f = 0; f < sv3::SampleBank::length; ++f)
            sum += static_cast<double>(d[f]) * static_cast<double>((f % 97) + 1);
        return sum;
    }

    void savePicture(PanelEditor& panel, const juce::String& state, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0350-sample-" + state + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
    }

    /** A mono 24-bit WAV of eight struck tones, a quarter second apart. */
    void writeHits(const juce::File& file)
    {
        constexpr double rate = 48000.0;
        constexpr int each = 12000;
        juce::AudioBuffer<float> buffer(1, 8 * each);
        buffer.clear();
        for (int hit = 0; hit < 8; ++hit)
            for (int i = 0; i < each; ++i)
                buffer.setSample(0, hit * each + i, 0.6f * std::exp(-static_cast<float>(i) / 2400.0f)
                                                       * std::sin(2.0f * juce::MathConstants<float>::pi * static_cast<float>((220 + 40 * hit) * i / rate)));
        file.deleteFile();
        file.getParentDirectory().createDirectory();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(rate).withNumChannels(1).withBitsPerSample(24));
        if (writer != nullptr)
            writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
    }
}
}

class Release0350SampleFlagTests final : public juce::UnitTest
{
public:
    Release0350SampleFlagTests() : juce::UnitTest("0.35.0: the Sample's big screen, its flags", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone
        const juce::ScopedJuceInitialiser_GUI gui;
        opens();
        startFlag();
    }

private:
    R350S_TEST_APART void opens()
    {
        beginTest("A click on the Sample card's picture opens its big screen: the recording, its flags, Snap on");
        auto o = r350s::open(1);
        if (o->panel == nullptr)
            return;
        auto* editor = r350s::openBig(*o->panel);
        expect(editor != nullptr, "the Sample's own big screen");
        if (editor == nullptr)
            return;
        expect(editor->recording() != nullptr && editor->recording()->generated, "the generated Choir read at once");
        expect(editor->snaps(), "Snap to zero on by default");
        expect(editor->handles().size() == 5, "Start, End, Loop start, Loop end and the fade handle (Loop on): " + juce::String(static_cast<int>(editor->handles().size())));
        auto& map = o->panel->board().map();
        for (const auto* part : { ".start", ".end", ".loopstart", ".loopend", ".fade", ".overview", ".snap", ".fit", ".setstartend", ".setloop", ".zoom" })
            expect(map.find("card.A.G1.opened.picture" + juce::String(part)) != nullptr, juce::String("named: ") + part);
        expect(r350s::click(*o->panel, "card.A.G1.opened.picture.snap", 0.0).contains("off") && ! editor->snaps(), "Snap off by its name");
    }

    R350S_TEST_APART void startFlag()
    {
        beginTest("The Start flag dragged sets Start, on a zero crossing with Snap; one undo step");
        auto o = r350s::open(1);
        if (o->panel == nullptr)
            return;
        auto& synth = *o->synth;
        auto* editor = r350s::openBig(*o->panel);
        if (editor == nullptr || editor->recording() == nullptr)
        {
            expect(false, "no big screen");
            return;
        }
        const auto& rec = *editor->recording();
        const float before = r350s::plainOf(synth, "pA.g1.p2");
        expect(r350s::click(*o->panel, "card.A.G1.opened.picture.start", 0.3).startsWith("Clicked"), "Start dragged");
        const float start = r350s::plainOf(synth, "pA.g1.p2");
        expectWithinAbsoluteError(start, 0.3f, 0.01f, "Start near 30 %");
        const int frame = static_cast<int>(std::lround(static_cast<double>(start) * rec.frames));
        expect(r350s::onZeroCrossing(rec, frame), "on a zero crossing: frame " + juce::String(frame));
        expect(synth.undo(), "undo");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p2"), before, 1.0e-5f, "Start back on one undo");
        // Snap off: where it was dragged
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.snap", 0.0);
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.start", 0.3);
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p2"), 0.3f, 1.0e-3f, "Snap off: Start where it was let go");
        // End and the loop's flags, the fade's handle
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.end", 0.8);
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.end"), 0.8f, 1.0e-3f, "End");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.loopstart", 0.4);
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.loopend", 0.7);
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p4"), 0.4f, 1.0e-3f, "Loop Start");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p5"), 0.7f, 1.0e-3f, "Loop End");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.fade", 0.5);
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p6"), 0.5f, 0.01f, "Loop Fade from its handle");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.loop", 0.1);
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p4"), 0.1f, 1.0e-3f, "the loop moved: its start");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p5"), 0.4f, 2.0e-3f, "its length kept");
        // the mouse: Start's flag taken by its tag, 15 px right of its line, dragged 100 px: the line follows, kept 15 px
        // from the pointer; one undo step
        const float startBefore = r350s::plainOf(synth, "pA.g1.p2");
        const auto hs = editor->handles();
        if (hs.empty())
            return;
        const auto at = hs.front().at;
        const auto event = [editor](juce::Point<float> p, bool dragged)
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),
                                    1.0f, 0.0f, 0.0f, 0.0f, 0.0f, editor, editor, now, p, now, 1, dragged);
        };
        const juce::Point<float> press { at.x + 15.0f, at.y };
        editor->mouseDown(event(press, false));
        editor->mouseDrag(event(press + juce::Point<float>(100.0f, 0.0f), true));
        editor->mouseUp(event(press + juce::Point<float>(100.0f, 0.0f), true));
        const double expected = editor->placeAt(at.x + 100.0f);
        expectWithinAbsoluteError(static_cast<double>(r350s::plainOf(synth, "pA.g1.p2")), expected, 0.005, "Start 100 px on, by its tag");
        expect(synth.undo(), "undo");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p2"), startBefore, 1.0e-5f, "back on one undo");
    }
};

class Release0350SampleSelectionTests final : public juce::UnitTest
{
public:
    Release0350SampleSelectionTests() : juce::UnitTest("0.35.0: the Sample's big screen, a selection and the view", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        selection();
        view();
    }

private:
    R350S_TEST_APART void selection()
    {
        beginTest("A selection: Set start and end, Set loop, each one undo step");
        auto o = r350s::open(1);
        if (o->panel == nullptr)
            return;
        auto& synth = *o->synth;
        auto* editor = r350s::openBig(*o->panel);
        if (editor == nullptr)
        {
            expect(false, "no big screen");
            return;
        }
        const float start = r350s::plainOf(synth, "pA.g1.p2"), end = r350s::plainOf(synth, "pA.g1.end");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.select", {}, "0.2 0.5");
        expect(editor->barShown(), "the bar under a selection");
        expect(r350s::click(*o->panel, "card.A.G1.opened.picture.setstartend").startsWith("Clicked"), "Set start and end");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p2"), 0.2f, 0.01f, "Start at the selection's start");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.end"), 0.5f, 0.01f, "End at its end");
        expect(synth.undo(), "undo");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p2"), start, 1.0e-5f, "Start back");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.end"), end, 1.0e-5f, "End back on the same undo");
        // Set loop: Loop Start and Loop End, Loop on
        r350s::setPlain(synth, "pA.g1.p3", 0.0f);
        o->panel->frameNow();
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.select", {}, "0.25 0.6");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.setloop");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p4"), 0.25f, 0.01f, "Loop Start");
        expectWithinAbsoluteError(r350s::plainOf(synth, "pA.g1.p5"), 0.6f, 0.01f, "Loop End");
        expect(r350s::plainOf(synth, "pA.g1.p3") >= 0.5f, "Loop on");
        expect(synth.undo(), "undo");
        expect(r350s::plainOf(synth, "pA.g1.p3") < 0.5f, "Loop off again on one undo");
    }

    R350S_TEST_APART void view()
    {
        beginTest("Zoom to selection, the wheel and Fit change the view only; the recording untouched");
        auto o = r350s::open(1);
        if (o->panel == nullptr)
            return;
        auto& synth = *o->synth;
        const double sum = r350s::bankSum(1);
        auto* editor = r350s::openBig(*o->panel);
        if (editor == nullptr)
        {
            expect(false, "no big screen");
            return;
        }
        juce::StringArray ids { "pA.g1.p2", "pA.g1.end", "pA.g1.p3", "pA.g1.p4", "pA.g1.p5", "pA.g1.p6" };
        std::vector<float> before;
        for (const auto& id : ids)
            before.push_back(r350s::plainOf(synth, id));
        const auto steps = synth.getUndoLabel();
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.select", {}, "0.3 0.45");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.zoom");
        expectWithinAbsoluteError(editor->view().first, 0.3, 1.0e-6, "the view from the selection's start");
        expectWithinAbsoluteError(editor->view().second, 0.45, 1.0e-6, "to its end");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.wheel", 2.0, "0.35");
        expect(editor->view().second - editor->view().first < 0.15, "the wheel zooms in");
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.fit");
        expect(editor->view().first == 0.0 && editor->view().second == 1.0, "Fit: the whole recording");
        for (std::size_t i = 0; i < before.size(); ++i)
            expectEquals(r350s::plainOf(synth, ids[static_cast<int>(i)]), before[i], ids[static_cast<int>(i)] + " unchanged");
        expectEquals(synth.getUndoLabel(), steps, "no undo step");
        expectEquals(r350s::bankSum(1), sum, "the recording's frames as they were");
    }
};

class Release0350SampleSnapshotTests final : public juce::UnitTest
{
public:
    Release0350SampleSnapshotTests() : juce::UnitTest("PanelSnapshot (0.35.0 sample)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        pictures(1);
        pictures(0);
        sliced();
    }

private:
    R350S_TEST_APART void pictures(int look)
    {
        beginTest(juce::String("The big screen with a factory sample, a selection, zoomed: ") + (look == 1 ? "Ice" : "Fresh"));
        auto o = r350s::open(look);
        if (o->panel == nullptr)
            return;
        auto* editor = r350s::openBig(*o->panel);
        expect(editor != nullptr);
        if (editor == nullptr)
            return;
        editor->showPlace(0.31f); // a note sounding: its play line
        r350s::savePicture(*o->panel, "big", look);
        if (look == 0)
            return;
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.select", {}, "0.18 0.42");
        r350s::savePicture(*o->panel, "selection", look);
        (void) r350s::click(*o->panel, "card.A.G1.opened.picture.zoom");
        r350s::savePicture(*o->panel, "zoomed", look);
    }

    R350S_TEST_APART void sliced()
    {
        beginTest("A user file sliced, Equal, eight: its slices with their keys; the file untouched");
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth sample screen test");
        (void) root.deleteRecursively();
        const auto user = root.getChildFile("User");
        user.createDirectory();
        const auto file = user.getChildFile("Hits.wav");
        r350s::writeHits(file);
        juce::MemoryBlock written;
        (void) file.loadFileAsData(written);
        coolsynth::synth::v3::UserLibrary::instance().setFolder(user);
        {
            auto o = r350s::open(1);
            if (o->panel != nullptr)
            {
                auto& synth = *o->synth;
                synth.setUserFile(0, 1, "Hits.wav");
                r350s::setUnits(synth, "pA.g1.p9", coolsynth::synth::v3::SampleGenerator::slices, 1.0f); // Slices Equal
                r350s::setUnits(synth, "pA.g1.p10", coolsynth::synth::v3::SampleGenerator::count, 6.0f); // Count 8
                r350s::setPlain(synth, "pA.g1.p3", 0.0f);  // Loop off
                o->panel->frameNow();
                auto* editor = r350s::openBig(*o->panel);
                expect(editor != nullptr, "its big screen");
                if (editor != nullptr)
                {
                    expect(editor->waitForRecording(10000), "the file read");
                    o->panel->frameNow();
                    const auto said = editor->says();
                    expect(said.contains("8 slices") && said.contains("C3 at"), said.fromFirstOccurrenceOf("; Loop", false, false).upToFirstOccurrenceOf(" (.start", false, false));
                    r350s::savePicture(*o->panel, "sliced", 1);
                }
            }
        }
        juce::MemoryBlock after;
        (void) file.loadFileAsData(after);
        expect(written.getSize() > 0 && after == written, "the file as it was written");
        coolsynth::synth::v3::UserLibrary::instance().setFolder(juce::File());
        (void) root.deleteRecursively();
    }
};

static Release0350SampleFlagTests release0350SampleFlagTests;
static Release0350SampleSelectionTests release0350SampleSelectionTests;
static Release0350SampleSnapshotTests release0350SampleSnapshotTests;
