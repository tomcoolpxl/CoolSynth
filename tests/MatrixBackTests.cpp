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
}
}

class MatrixBackTests final : public juce::UnitTest
{
public:
    MatrixBackTests() : juce::UnitTest("0.28.0: the Matrix button goes back", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        fromTheCard(0);
        fromTheCard(1);
        fromTheTab();
        throughTheMcp();
    }

private:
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
        expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "the Matrix button clicks");
        panel.frameNow();
        expectEquals(view.tab, 2, "the Matrix tab");
        expect(row.matrixLit(), "lit");
        expectEquals(row.matrixWords(), mb::back + l);
        auto* spot = panel.board().map().find("modrow.matrix");
        expect(spot != nullptr && spot->isVisible() &&spot->getTitle() == mb::back + l, "a screen reader hears the words");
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
