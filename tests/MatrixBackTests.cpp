// 0.28.0 (D630, the owner's "Lit button goes back"): while the Matrix tab is open, a modulator card's Matrix button is
// lit as a small button that is on and reads "‹ Back to Layer A" (or B, the layer tab last in view); a click returns to
// that tab. On a layer tab it reads "Matrix" and opens the Matrix tab, as before. The words are measured against the
// button's 104 on every modulator kind, in Ice and Fresh; the MCP's read_screen and click reach it. Pictures
// panel-0280-matrix-back-*.png beside the test program. Processors and editors on the heap, each check in a member
// function of its own (MSVC Debug frames). No test writes the computer's settings or Documents.

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Fonts.h"

#if JUCE_MSVC
 #define MB_TEST_APART __declspec(noinline)
#else
 #define MB_TEST_APART
#endif

namespace
{
namespace mb
{
    const juce::String back(juce::CharPointer_UTF8("\xe2\x80\xb9 Back to Layer "));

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

    /** Basic Arp (it routes an LFO) in a panel of the look (1 Ice, 0 Fresh), the Editor view shown on `tab`. */
    std::unique_ptr<Opened> open(int look, int layer = 0)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->rememberHighQuality = [](bool) {}; // nothing to this computer's settings
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Arp")));
        o->synth->getViewState().macrosOpen = true;
        o->synth->getViewState().playOpen = false;
        o->synth->getViewState().modulatorRowFolded = false;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp(layer == 1 ? "tab.layerB" : "tab.layerA");
            o->panel->frameNow();
        }
        return o;
    }

    juce::String lineOf(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(not in the map)";
    }

    void savePicture(juce::UnitTest& t, PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0280-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    juce::String callTool(coolsynth::mcp::Server& server, const juce::String& name, juce::DynamicObject* args)
    {
        auto* params = new juce::DynamicObject();
        params->setProperty("name", name);
        params->setProperty("arguments", juce::var(args));
        auto* message = new juce::DynamicObject();
        message->setProperty("jsonrpc", "2.0");
        message->setProperty("id", 1);
        message->setProperty("method", "tools/call");
        message->setProperty("params", juce::var(params));
        const auto reply = server.handleMessage(juce::var(message));
        return reply["result"]["content"][0]["text"].toString();
    }

    juce::String said(juce::Rectangle<int> r) { return r.toString(); }
}
}

class MatrixBackTests final : public juce::UnitTest
{
public:
    MatrixBackTests() : juce::UnitTest("0.28.0: the Matrix button goes back", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            wordsFit(look);
        fromTheCard(0);
        fromTheCard(1);
        fromTheTab();
        throughTheMcp();
    }

private:
    MB_TEST_APART void wordsFit(int look)
    {
        beginTest(juce::String("the lit words fit the button on every modulator kind, its place unchanged") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto o = mb::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        auto& row = rack.modulatorRow();
        const auto font = coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 9.0f, 0.0f);
        float widest = 0.0f;
        for (const auto* layer : { "A", "B" })
            widest = juce::jmax(widest, coolsynth::panel::widthOf(font, mb::back + layer));
        const float room = coolsynth::panel::ModulatorRow::matrixWidth - 2.0f * 6.0f; // the small button's 6 inside each side (.cap2's padding)
        logMessage("the widest lit words: " + juce::String(widest, 1) + " px in " + juce::String(room, 0) + " of room ("
                   + juce::String(coolsynth::panel::widthOf(font, "Matrix"), 1) + " for Matrix)");
        expect(widest <= room, "the lit words fit: " + juce::String(widest, 1));
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"), "the Matrix tab");
        panel.frameNow();
        int kinds = 0;
        for (const auto& s : coolsynth::panel::sources::all())
        {
            if (s.key == "env1" || s.key == "env2")
                continue; // the Amp EG and EG cards (WP34): no tile
            rack.strip().addSource(s.key);
            panel.frameNow();
            if (row.source() == nullptr || row.source()->key != s.key)
            {
                expect(false, "the card shows " + s.key);
                continue;
            }
            ++kinds;
            const auto button = row.matrixArea();
            expect(row.matrixLit() && row.matrixWords() == mb::back + "A", s.key + ": " + row.matrixWords());
            expect(button.getWidth() == 104 && button.getHeight() == 14, s.key + ": 104 by 14 as on the layer tab: " + mb::said(button));
            expect(row.plateArea().toNearestInt().contains(button), s.key + " inside its card");
            expect(! row.whoArea().toNearestInt().intersects(button), s.key + " clear of its name");
            if (row.wordsArea().getWidth() > 0.0f)
                expect(! row.wordsArea().toNearestInt().intersects(button), s.key + " clear of what it moves");
            for (auto* k : row.knobs())
                if (k->isVisible() && k->getParentComponent() == &row)
                    expect(! k->getBounds().intersects(button), s.key + " clear of " + k->name);
            if (row.amountTrackArea().getWidth() > 0.0f)
                expect(! row.amountNameArea().toNearestInt().intersects(button) && ! row.amountTrackArea().toNearestInt().intersects(button),
                       s.key + " clear of the amount bar");
        }
        logMessage(juce::String(kinds) + " modulator kinds checked");
        expect(kinds >= 10, "every tile: " + juce::String(kinds));
    }

    MB_TEST_APART void fromTheCard(int layer)
    {
        const auto l = juce::String(layer == 1 ? "B" : "A");
        beginTest("Layer " + l + ": Matrix opens the Matrix tab, the lit button reads Back to Layer " + l + ", a click goes back");
        auto o = mb::open(1, layer);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& row = panel.board().rack().modulatorRow();
        auto& view = o->synth->getViewState();
        panel.board().rack().strip().addSource("glfo1");
        panel.frameNow();
        expectEquals(view.tab, layer, "on the layer's tab");
        expect(! row.matrixLit() && row.matrixWords() == "Matrix", "unlit, Matrix: " + row.matrixWords());
        expect(panel.board().map().find("modrow.matrix")->getHelpText().endsWith("click: its modulations in the Matrix tab"), "the hint as before");
        expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "the Matrix button clicks");
        panel.frameNow();
        expectEquals(view.tab, 2, "the Matrix tab");
        expect(row.matrixLit(), "lit");
        expectEquals(row.matrixWords(), mb::back + l);
        auto* spot = panel.board().map().find("modrow.matrix");
        expect(spot != nullptr && spot->isVisible() &&spot->getTitle() == mb::back + l, "a screen reader hears the words");
        expect(spot != nullptr && spot->getHelpText().endsWith("click: back to Layer " + l + "'s tab"), "the hint line: " + (spot != nullptr ? spot->getHelpText() : juce::String()));
        expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "the lit button clicks");
        panel.frameNow();
        expectEquals(view.tab, layer, "back on Layer " + l);
        expect(! row.matrixLit() && row.matrixWords() == "Matrix", "unlit again: " + row.matrixWords());
        // the card's other clicks stay as they were: Matrix again opens the tab
        expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "Matrix again");
        panel.frameNow();
        expectEquals(view.tab, 2, "the Matrix tab again");
        expect(panel.clickForMcp(layer == 1 ? "tab.layerA" : "tab.layerB").startsWith("Clicked"), "the other layer's tab");
        panel.frameNow();
        expectEquals(view.tab, 1 - layer, "the tabs work as ever");
    }

    MB_TEST_APART void fromTheTab()
    {
        beginTest("the Matrix opened by its own tab from Layer B: the lit button reads Back to Layer B and goes back");
        auto o = mb::open(0, 1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& row = panel.board().rack().modulatorRow();
        auto& view = o->synth->getViewState();
        panel.board().rack().strip().addSource("lfo1");
        panel.frameNow();
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"), "the Matrix tab clicks");
        panel.frameNow();
        expectEquals(view.tab, 2, "the Matrix tab");
        expect(row.matrixLit() && row.matrixWords() == mb::back + "B", row.matrixWords());
        expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "the lit button clicks");
        panel.frameNow();
        expectEquals(view.tab, 1, "back on Layer B");
        // the step sequencer's button beside its name goes back too
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"), "the Matrix tab again");
        panel.board().rack().strip().addSource("step");
        panel.frameNow();
        expect(row.source() != nullptr && row.source()->key == "step" && row.matrixLit(), "the step sequencer's lit");
        expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "its lit button clicks");
        panel.frameNow();
        expectEquals(view.tab, 1, "back on Layer B from the step sequencer");
    }

    MB_TEST_APART void throughTheMcp()
    {
        beginTest("MCP: read_screen gives the lit button's words and state; click goes back");
        auto o = mb::open(1, 0);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        juce::Component* shown = o->editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*o->synth, [shown] { return shown; }, nullptr), nullptr);
        panel.board().rack().strip().addSource("glfo1");
        panel.frameNow();
        const auto before = mb::callTool(server, "read_screen", new juce::DynamicObject());
        expect(before.contains("modrow.matrix: button, Matrix (a click opens the Matrix tab"), "unlit on the layer tab");
        auto* args = new juce::DynamicObject();
        args->setProperty("name", "modrow.matrix");
        const auto opened = mb::callTool(server, "click", args);
        expect(opened.startsWith("Clicked"), opened);
        panel.frameNow();
        expectEquals(o->synth->getViewState().tab, 2, "the Matrix tab");
        const auto screen = mb::callTool(server, "read_screen", new juce::DynamicObject());
        expect(screen.contains("modrow.matrix: button, " + mb::back + "A, lit (the Matrix tab is open; a click goes back to Layer A)"),
               "read_screen: " + mb::lineOf(panel, "modrow.matrix"));
        auto* again = new juce::DynamicObject();
        again->setProperty("name", "modrow.matrix");
        const auto back = mb::callTool(server, "click", again);
        expect(back.startsWith("Clicked"), back);
        panel.frameNow();
        expectEquals(o->synth->getViewState().tab, 0, "back on Layer A");
    }
};

static MatrixBackTests matrixBackTests;

class MatrixBackSnapshotTests final : public juce::UnitTest
{
public:
    MatrixBackSnapshotTests() : juce::UnitTest("PanelSnapshot (0.28.0): the Matrix button goes back", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    MB_TEST_APART void pictures(int look)
    {
        beginTest(juce::String("panel-0280-matrix-back-lfo, -step") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto o = mb::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        panel.board().rack().strip().addSource("glfo1");
        panel.frameNow();
        (void) panel.clickForMcp("modrow.matrix");
        panel.frameNow();
        expect(panel.board().rack().modulatorRow().matrixLit(), "lit");
        mb::savePicture(*this, panel, "matrix-back-lfo", look);
        panel.board().rack().strip().addSource("step");
        panel.frameNow();
        expect(panel.board().rack().modulatorRow().matrixLit(), "the step sequencer's lit");
        mb::savePicture(*this, panel, "matrix-back-step", look);
    }
};

static MatrixBackSnapshotTests matrixBackSnapshotTests;
