// The lanes and cards of 0.10.0 (WP29 bundle 3, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md):
// × as Clear and a drag by the head that moves a card along its lane (a swap until 0.35.0). Read through the map and the MCP's calls, as an agent reads
// the panel. Groups "Lanes and cards (0.10.0): ...". The processors and editors live on the heap (MSVC Debug frames).
// 2026-12-22: the layout, shrink-rule and factory-layout groups went (the panel pictures show them).

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

namespace
{
    int factorySound(const juce::String& wanted)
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

    /** The editor on Supersaw, the lid open on layer A's tab; no panel: null. */
    Opened openLid()
    {
        Opened o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, factorySound("Supersaw")));
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            if (! o.synth->getViewState().lidOpen)
                (void) o.panel->clickForMcp("lid");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->frameNow();
        }
        return o;
    }

    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& part)
    {
        for (const auto& e : map.all())
            if (e.name == part)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    /** A slot of a layer, or of the master (layer 0, section 3, slots 6 to 11), set by type name (empty: emptied). */
    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** A layer's three sources, three filters and shapers and six effects by type. */
    void layerOf(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        for (int i = 0; i < 3; ++i)
        {
            put(synth, layer, 0, i, sources[i]);
            put(synth, layer, 1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(synth, layer, 3, i, inserts[i]);
    }

    juce::String typeOf(SynthAudioProcessor& synth, const juce::String& typeId)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            return choice->getCurrentChoiceName();
        return {};
    }

    /** The host's parameters by ID in order, with their names when `names` (a slot's setting names follow its type,
        K16, so a swap of two types swaps those names as a type picked from the list does). */
    juce::StringArray hostParameters(SynthAudioProcessor& synth, bool names = true)
    {
        juce::StringArray out;
        for (auto* p : synth.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                out.add(ranged->getParameterID() + (names ? "=" + ranged->getName(64) : juce::String()));
        return out;
    }
}

class LanesAddClearTests final : public juce::UnitTest
{
public:
    LanesAddClearTests() : juce::UnitTest("Lanes and cards (0.10.0): the + tiles, the type menus and Clear", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor open on layer A's tab");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& map = panel.board().map();

        beginTest("× on a card's head is Clear, one undo step");
        layerOf(synth, 0, { "VA", "", "" }, { "Ladder", "SVF", "" }, { "LoFi", "", "", "", "", "" });
        panel.frameNow();
        juce::String error;
        expect(map.find("card.A.P2.clear") != nullptr, "card.A.P2.clear by name");
        expect(lineOf(map, "card.A.P2.clear").isNotEmpty(), "read: " + lineOf(map, "card.A.P2.clear"));
        expect(panel.pictureForMcp("card.A.P2.clear", 2.0f, error).isValid(), "pictured: " + error);
        expect(panel.clickForMcp("card.A.P2.clear").startsWith("Clicked"));
        expectEquals(typeOf(synth, "pA.p2.type"), juce::String("Off"), "P2 cleared");
        expect(synth.undo(), "one undo step");
        expectEquals(typeOf(synth, "pA.p2.type"), juce::String("SVF"), "the SVF back");
    }
};

static LanesAddClearTests lanesAddClearTests;

class LanesSwapTests final : public juce::UnitTest
{
public:
    LanesSwapTests() : juce::UnitTest("Lanes and cards (0.10.0; 0.35.0): a drag by the head moves a card along its lane", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor open on layer A's tab");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& state = synth.getValueTreeState();

        beginTest("In the air: the hint line says what a drop does and what stays with the place");
        layerOf(synth, 0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        panel.frameNow();
        if (auto* p = state.getParameter("pA.g2.p2"))
            p->setValueNotifyingHost(0.83f);
        if (auto* p = state.getParameter("pA.g1.p2"))
            p->setValueNotifyingHost(0.12f);
        // the knobs' host names as the plugin's 100 Hz timer settles them after the slots changed (WP31: an undo step
        // settles them at once, so the names before must be the settled ones too; no timer runs in the test program)
        synth.followMacroNames();
        const auto before = hostParameters(synth), beforeIds = hostParameters(synth, false);
        const float g1Before = state.getParameter("pA.g1.p2")->getValue(), g2Before = state.getParameter("pA.g2.p2")->getValue();
        expect(map.find("card.A.G2.drag") != nullptr, "card.A.G2.drag by name");
        expect(lineOf(map, "card.A.G2.drag").isNotEmpty(), "read: " + lineOf(map, "card.A.G2.drag"));
        juce::String error;
        expect(panel.pictureForMcp("card.A.G2.drag", 1.0f, error).isValid(), "pictured: " + error);
        const auto air = panel.dragForMcp("card.A.G2.drag", "card.A.G1", false);
        expect(air.startsWith("In the air"), air);
        const auto hint = board.hintLine().says();
        // 0.35.0: a drag along the lane moves the card (it swapped before); onto its neighbour: the two change places
        expect(hint.contains("Drop to move Noise before VA"), "the hint line: " + hint);
        expect(hint.contains("the DAW's lanes and learned controls stay with the place"), "and what stays: " + hint);
        expect(panel.describeForMcp(false).contains("insertion line"), "read_screen says the insertion line");
        expectEquals(typeOf(synth, "pA.g1.type"), juce::String("VA"), "nothing moved yet");

        beginTest("Let go: the card moved before its neighbour, one undo step; no host parameter's ID, name or order changed");
        (void) panel.clickForMcp("escape");
        const auto dropped = panel.dragForMcp("card.A.G2.drag", "card.A.G1", true);
        expect(dropped.startsWith("Dragged"), dropped);
        panel.frameNow();
        expectEquals(typeOf(synth, "pA.g1.type"), juce::String("Noise"), "G1 the Noise now");
        expectEquals(typeOf(synth, "pA.g2.type"), juce::String("VA"), "G2 the VA");
        expectWithinAbsoluteError(state.getParameter("pA.g1.p2")->getValue(), g2Before, 1.0e-4f, "G2's setting is G1's now");
        expectWithinAbsoluteError(state.getParameter("pA.g2.p2")->getValue(), g1Before, 1.0e-4f, "and G1's G2's");
        expect(hostParameters(synth, false) == beforeIds, "the host's parameters' IDs and order as they were");
        expect(! board.rack().dragOn(), "the drag over");
        expect(synth.undo(), "one undo step");
        expectEquals(typeOf(synth, "pA.g1.type"), juce::String("VA"), "G1 the VA again");
        expectEquals(typeOf(synth, "pA.g2.type"), juce::String("Noise"), "G2 the Noise again");
        const auto after = hostParameters(synth);
        expect(after == before, "undone: every host name as it was");
        if (after != before) // which names moved, for the log
            for (int i = 0; i < juce::jmin(before.size(), after.size()); ++i)
                if (before[i] != after[i])
                    logMessage("  host name before \"" + before[i] + "\", after the undo \"" + after[i] + "\"");

        beginTest("A drop on a card of another row moves nothing");
        const auto refused = panel.dragForMcp("card.A.G2.drag", "card.A.P1", true);
        expectEquals(typeOf(synth, "pA.g2.type"), juce::String("Noise"), "nothing moved: " + refused);
    }
};

static LanesSwapTests lanesSwapTests;
