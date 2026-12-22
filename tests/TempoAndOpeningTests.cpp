// The app's tempo with Tap and the opening (0.9.5, D474, docs/design/interface-packages/WP19-playing-without-a-keyboard-proposals.md
// Parts 2 and 3; U7's interface part, TODO 25, D235; TODO 63). Each test was run before its piece was built and seen
// failing. Group "Interface"; one UnitTest class each, the processors and editors on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/TapTempo.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/ComputerKeys.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

namespace
{
    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    juce::String valueIn(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(none)";
    }

    // the tempo the arp and the synced LFOs and delays follow with no host tempo: the app's own in the app
    float tempoParameter(SynthAudioProcessor& synth) { return synth.internalTempo(); }

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at, int clicks, juce::ModifierKeys mods = {})
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, clicks, false);
    }

    void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-ice")) + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
    }
}

class TapTempoTests final : public juce::UnitTest
{
public:
    TapTempoTests() : juce::UnitTest("Tempo (0.9.5): Tap, two taps then the last four, a pause starts again", "Interface") {}

    void runTest() override
    {
        beginTest("Two taps set it; then the average of the last four; two seconds' pause starts again; 40 to 240");
        coolsynth::ui::TapTempo tap;
        expect(! tap.tap(0.0).has_value(), "one tap sets nothing");
        expectWithinAbsoluteError(*tap.tap(500.0), 120.0, 0.001, "two taps: 120");
        expectWithinAbsoluteError(*tap.tap(900.0), 60000.0 / 450.0, 0.001, "three: their two intervals' average");
        (void) tap.tap(1300.0);
        expectWithinAbsoluteError(*tap.tap(1700.0), 150.0, 0.001, "five: the last four, 400 ms apart: 150");
        expectEquals(static_cast<int>(tap.count()), 4);
        expect(! tap.tap(3800.0).has_value(), "a pause of 2 s or more: a new run");
        expectWithinAbsoluteError(*tap.tap(3900.0), 240.0, 0.001, "100 ms apart: held at 240");
        expect(! tap.tap(6000.0).has_value());
        expectWithinAbsoluteError(*tap.tap(7900.0), 40.0, 0.001, "1.9 s apart: held at 40");
    }
};

static TapTempoTests tapTempoTests;

class AppTempoTests final : public juce::UnitTest
{
public:
    AppTempoTests() : juce::UnitTest("Tempo (0.9.5): the app's tempo with TAP, kept through loads; a host's shown", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The app: TAP left of the tempo, the tempo a value; loads keep it");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& map = board.map();
        panel->frameNow();
        auto* tap = map.find("play.tap");
        auto* tempo = map.find("tempo");
        expect(tap != nullptr && tap->isVisible(), "TAP shown");
        expect(tempo != nullptr, "the tempo");
        if (tap == nullptr || tempo == nullptr)
            return;
        logMessage("TAP at " + tap->getBounds().toString() + ", the tempo at " + tempo->getBounds().toString());
        // 0.25.0 (D604): the row after the designer's logo starts at 201, TAP first (PlayStrip.cpp's rowStart); 0.33.0
        // (D651): the navigation's recesses from 201, TAP first after the last of them, the bar's gap on
        const float navEnd = board.editor().plates().empty() ? 201.0f : board.editor().plates().back().getRight();
        expect(static_cast<float>(tap->getX()) >= navEnd && static_cast<float>(tap->getX()) <= navEnd + 12.0f,
               "TAP first after the navigation, ending at " + juce::String(navEnd) + ": " + juce::String(tap->getX()));
        expectEquals(tap->getWidth(), static_cast<int>(std::ceil(coolsynth::panel::widthOf(coolsynth::panel::type::cap(), "TAP") + 24.0f)), "Inter's TAP and 12 each side (0.15.0)");
        expectEquals(tempo->getX() - tap->getRight(), 10, "10 before the tempo (0.15.0)");
        // 0.25.0: the room line left the top bar (the sound list's popup letters it); no sound.room
        expect(tempo->getHelpText().contains("drag") && tempo->getHelpText().contains("double-click"), tempo->getHelpText());

        synth->chooseAppTempo(97.0);
        expectWithinAbsoluteError(tempoParameter(*synth), 97.0f, 0.01f, "the app tempo is the tempo");
        synth->loadSound(presetNamed("Quill Tines"));
        expectWithinAbsoluteError(tempoParameter(*synth), 97.0f, 0.01f, "a whole sound's load keeps it (Quill Tines saved 160)");
        synth->loadSound(presetNamed("Mandola Haze"));
        expectWithinAbsoluteError(tempoParameter(*synth), 97.0f, 0.01f, "a sound with its arp on keeps it too (saved 100)");
        expect(! synth->isPatchDirty(), "and the sound is not edited by it");
        expectEquals(valueIn(map, "tempo"), juce::String("value, 97.0 BPM"));

        beginTest("Tap: two taps set the tempo, then the last four");
        double now = 10000.0;
        board.playStrip().tapClockForTesting = [&now] { return now; };
        expect(panel->clickForMcp("play.tap").startsWith("Clicked"));
        now += 600.0;
        (void) panel->clickForMcp("play.tap");
        expectWithinAbsoluteError(synth->appTempo(), 100.0, 0.01, "600 ms: 100 BPM");
        now += 500.0;
        (void) panel->clickForMcp("play.tap");
        now += 500.0;
        (void) panel->clickForMcp("play.tap");
        expectWithinAbsoluteError(synth->appTempo(), 60000.0 / (1600.0 / 3.0), 0.01, "four taps: their three intervals");
        expectWithinAbsoluteError(tempoParameter(*synth), static_cast<float>(synth->appTempo()), 0.01f);

        beginTest("The tempo as a knob: drag, Shift fine, the wheel, double-click back to 120, typed");
        synth->chooseAppTempo(120.0);
        panel->frameNow();
        const auto centre = tempo->getLocalBounds().toFloat().getCentre();
        tempo->mouseDown(mouseAt(*tempo, centre, 1));
        tempo->mouseDrag(mouseAt(*tempo, centre.translated(0.0f, -20.0f), 1));
        tempo->mouseUp(mouseAt(*tempo, centre.translated(0.0f, -20.0f), 1));
        const double dragged = synth->appTempo();
        expect(dragged > 120.0, "up 20 px: faster, " + juce::String(dragged));
        tempo->mouseDown(mouseAt(*tempo, centre, 1, juce::ModifierKeys::shiftModifier));
        tempo->mouseDrag(mouseAt(*tempo, centre.translated(0.0f, -20.0f), 1, juce::ModifierKeys::shiftModifier));
        tempo->mouseUp(mouseAt(*tempo, centre.translated(0.0f, -20.0f), 1, juce::ModifierKeys::shiftModifier));
        expect(synth->appTempo() > dragged && synth->appTempo() - dragged < (dragged - 120.0) * 0.5, "Shift: finer");
        juce::MouseWheelDetails wheel {};
        wheel.deltaY = -0.35f;
        const double beforeWheel = synth->appTempo();
        tempo->mouseWheelMove(mouseAt(*tempo, centre, 0), wheel);
        expect(synth->appTempo() < beforeWheel, "the wheel toward the player: slower");
        tempo->mouseDoubleClick(mouseAt(*tempo, centre, 2));
        expectWithinAbsoluteError(synth->appTempo(), 120.0, 0.001, "double-click: 120");
        expect(tempo->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter opens the typing");
        auto* well = dynamic_cast<coolsynth::panel::TempoWell*>(tempo);
        expect(well != nullptr && well->typingBox() != nullptr, "the typing box open");
        if (auto* box = well != nullptr ? well->typingBox() : nullptr; box != nullptr)
        {
            box->setText("133.5");
            if (box->onReturnKey) // what Return does, at once (TextEditor posts it as a message)
                box->onReturnKey();
        }
        expectWithinAbsoluteError(synth->appTempo(), 133.5, 0.001, "typed 133.5");
        synth->chooseAppTempo(500.0);
        expectWithinAbsoluteError(synth->appTempo(), 240.0, 0.001, "held to 240");
        synth->chooseAppTempo(5.0);
        expectWithinAbsoluteError(synth->appTempo(), 40.0, 0.001, "and to 40");
        synth->chooseAppTempo(120.0);
        juce::String said;
        expect(panel->clickForMcp("tempo", 0.5).startsWith("Clicked"), "the MCP sets it by its travel");
        expectWithinAbsoluteError(synth->appTempo(), 140.0, 0.01, "half way: 140");
        synth->chooseAppTempo(120.0);
        shootBothLooks(*panel, "tempo-tap");

        beginTest("In a host: the host's tempo shown, no TAP, the tempo no value");
        panel->inHostForTesting = true;
        panel->frameNow();
        expect(! tap->isVisible(), "no TAP");
        expect(! tempo->getHelpText().contains("drag"), tempo->getHelpText());
        const double kept = synth->appTempo();
        tempo->mouseDown(mouseAt(*tempo, centre, 1));
        tempo->mouseDrag(mouseAt(*tempo, centre.translated(0.0f, -40.0f), 1));
        tempo->mouseUp(mouseAt(*tempo, centre.translated(0.0f, -40.0f), 1));
        expectWithinAbsoluteError(synth->appTempo(), kept, 0.001, "a drag sets nothing");
        expect(valueIn(map, "tempo").startsWith("display, "), valueIn(map, "tempo"));
        panel->inHostForTesting = false;
    }
};

static AppTempoTests appTempoTests;

class OpeningTests final : public juce::UnitTest
{
public:
    OpeningTests() : juce::UnitTest("Opening (0.9.5): the first start's line, Quill Tines first", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The start sound is Atelier's Quill Tines, RESET SOUND's too; 0.9.0's program numbers stay");
        expectEquals(juce::String(SynthAudioProcessor::startSoundName), juce::String("Quill Tines"));
        const int start = SynthAudioProcessor::startSoundIndex();
        expect(start >= 0);
        if (start >= 0)
        {
            expectEquals(coolsynth::presets::getFactoryPreset(start).category, juce::String("Atelier"));
            expectEquals(coolsynth::presets::getFactoryPreset(start).kind, juce::String("Keys"));
        }
        expectEquals(presetNamed("Reese"), 122, "Reese keeps its program number (K17)");

        beginTest("The first start: one line on the hint line and on the glass's empty layer B row, until the first note");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        synth->loadSound(start);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        board.typing().setLayout(coolsynth::panel::ComputerKeys::usLayout()); // the words name the layout's letters
        panel->frameNow();
        const auto hint = board.hintLine().says();
        expect(hint.startsWith("Play: A S D F G H J K L on your computer keys, or a MIDI keyboard"), hint);
        expect(board.playStrip().openingShown(), "the glass's line");
        expect(board.map().find("play.opening") != nullptr, "named for the MCP");
        logMessage("the glass's line: " + valueIn(board.map(), "play.opening"));
        shootBothLooks(*panel, "opening");
        synth->getKeyboardState().noteOn(1, 60, 0.8f);
        synth->getKeyboardState().noteOff(1, 60, 0.0f);
        panel->frameNow();
        expect(synth->openingDone(), "a note ends it");
        expect(! board.hintLine().says().startsWith("Play:"), board.hintLine().says());
        expect(! board.playStrip().openingShown(), "the glass's line gone");

        beginTest("A sound with layer B first: the glass keeps no line, the hint line does");
        auto second = std::make_unique<SynthAudioProcessor>();
        second->actAsAppForTesting(true);
        int both = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && both < 0; ++i)
            if (SynthAudioProcessor::isCombination(i))
                both = i;
        second->loadSound(both);
        std::unique_ptr<juce::AudioProcessorEditor> secondEditor(second->createEditorAndMakeActive());
        if (auto* p = dynamic_cast<PanelEditor*>(secondEditor.get()))
        {
            p->frameNow();
            expect(p->board().hintLine().says().startsWith("Play:"), p->board().hintLine().says());
            expect(! p->board().playStrip().openingShown(), "layer B filled: no glass line");
        }
    }
};

static OpeningTests openingTests;

class OpeningHostTests final : public juce::UnitTest
{
public:
    OpeningHostTests() : juce::UnitTest("Opening (0.9.5): nothing of it in a host", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Not the app: the hint line as before, no glass line");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        panel->frameNow();
        expectEquals(panel->board().hintLine().says(), juce::String("Point at a control to see what it does."));
        expect(! panel->board().playStrip().openingShown());
    }
};

static OpeningHostTests openingHostTests;
