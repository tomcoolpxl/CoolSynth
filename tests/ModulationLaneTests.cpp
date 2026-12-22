// The modulation lane of 0.10.0 (WP29 bundle 4, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md,
// "The source strip and the modulator row"): a click on a chip chooses it; Sync, Retrigger and One shot flip by a
// click, Space and the MCP; "+ Add modulator" by name; a drag from a chip modulates. Read through the map and the MCP's
// calls, as an agent reads the panel. Groups "Modulation lane (0.10.0): ...". The processors and editors live on the
// heap (MSVC Debug frames).
// 0.11.0 (WP34, q4 C and q6 A): no Env 1 or Env 2 chip (they are the Amp EG and EG cards); the chosen chip by default
// the first one shown.
// 2026-12-22: the lane's measures, the tiles' lines, the cards' words and the factory bank's values went (the panel
// pictures show them).

#include <cmath>
#include <memory>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

namespace
{
    using coolsynth::controls::Knob;
    namespace sources = coolsynth::panel::sources;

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

    /** The editor on Supersaw, the lid open on layer A's tab, Env 1 asked for as a new sound has it (0.11.0, WP34: it has
        no chip, so the first chip shown is chosen); no panel: null. */
    Opened openLid()
    {
        Opened o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, factorySound("Supersaw")));
        o.synth->getViewState().selectedModulator = "env1";
        o.synth->getViewState().modulatorRowFolded = false;
        o.synth->getViewState().macrosOpen = false; // 0.25.0 (D604): the Controls view hidden
        o.synth->getViewState().playOpen = false;   // and the Play view
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            if (! o.synth->getViewState().lidOpen)
                (void) o.panel->clickForMcp("lid");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->board().viewChanged();
            o.panel->frameNow();
        }
        return o;
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    /** The sources a layer's routings use, as the chips' rule reads them (a routing with a destination and an amount). */
    juce::StringArray usedKeys(SynthAudioProcessor& synth, int layer)
    {
        juce::StringArray out;
        for (const auto& s : sources::all())
            for (const auto& row : synth.getModRoutings().rows())
                if (row.layer == layer && ! row.stale && row.targetName.isNotEmpty() && row.amount != 0.0f && row.source == s.id)
                {
                    out.addIfNotAlreadyThere(s.key);
                    break;
                }
        return out;
    }

    /** The chips in view, by key, in the page's order. */
    juce::StringArray shownChips(coolsynth::panel::Board& board)
    {
        juce::StringArray out;
        for (const auto& s : sources::all())
            if (shownOn(board.map().find("source." + s.key), &board))
                out.add(s.key);
        return out;
    }
}

class ModLaneMeasureTests final : public juce::UnitTest
{
public:
    ModLaneMeasureTests() : juce::UnitTest("Modulation lane (0.10.0): the lane, its chips and the panel", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor open on layer A's tab, Supersaw");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();

        beginTest("The chosen chip filled in its colour with a 2 px edge; a click on a chip chooses it");
        // the chips shown at first: the sources the layer uses, Env 1 and Env 2 left out (their cards, WP34)
        const auto used = usedKeys(synth, 0);
        juce::StringArray expected;
        for (const auto& s : sources::all())
            if (used.contains(s.key) && s.key != "env1" && s.key != "env2")
                expected.add(s.key);
        // 0.11.0 (WP34): a chip that is still in the lane (Velocity's, Supersaw uses it); Env 1's use by the amp is said on
        // read_screen's Amp env line, its card's
        expect(panel.clickForMcp("source.velocity").startsWith("Clicked"));
        expect(board.rack().strip().says().contains("the chosen one Velocity"), board.rack().strip().says());
        expect(lineOfScreen(panel.describeForMcp(true), "  source.velocity: ").contains("chosen"), "read_screen: Velocity chosen");
        {
            const auto screenNow = panel.describeForMcp(true);
            expect(screenNow.contains("Amp Env: Amp Env (Env 1, ") && ! screenNow.contains("Amp Env: Amp Env (Env 1, not used)"), "Env 1 shown as used by the amp (0.34.0 names)");
        }
        expect(panel.clickForMcp("source." + expected[0]).startsWith("Clicked"), "the first chip chosen again");

        beginTest("Sync, Retrigger and One shot: upright switches with today's settings; a click, Space and the MCP flip them, one undo step each");
        // LFO 1's card: its switches
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
        panel.frameNow();
        for (const char* field : { "sync", "retrigger", "oneShot" })
        {
            auto* k = dynamic_cast<Knob*>(map.find(juce::String("modrow.") + field));
            expect(k != nullptr && shownOn(k, &board), juce::String("modrow.") + field + " in view");
            if (k == nullptr || k->parameter() == nullptr)
                continue;
            expect(k->pill, juce::String(field) + " drawn as a switch");
            expect(k->steps == 2, "its two stops");
            auto& p = *k->parameter();
            const float before = p.getValue();
            const auto answer = panel.clickForMcp(juce::String("modrow.") + field);
            expect(answer.startsWith("Clicked") && answer.contains("flipped"), answer);
            expect((p.getValue() >= 0.5f) != (before >= 0.5f), "the MCP's click flipped it");
            expect(synth.undo(), "one undo step");
            expectWithinAbsoluteError(p.getValue(), before, 1.0e-4f, "undone");
            expect(k->keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)), "Space takes it");
            expect((p.getValue() >= 0.5f) != (before >= 0.5f), "Space flipped it");
            expect(synth.undo(), "one undo step");
            expectWithinAbsoluteError(p.getValue(), before, 1.0e-4f, "undone");
            const auto says = lineOfScreen(panel.describeForMcp(true), juce::String("  modrow.") + field + ": ");
            expect(says.contains("switch"), "read_screen says it is a switch: " + says);
            expect(k->getTitle().isNotEmpty(), "its name to a screen reader: " + k->getTitle());
            panel.frameNow();
        }
        if (auto* rate = dynamic_cast<Knob*>(map.find("modrow.rate")))
            expect(! rate->pill, "Rate stays a knob");
        (void) panel.clickForMcp("lid");
    }

    static juce::String lineOfScreen(const juce::String& screen, const juce::String& start)
    {
        for (const auto& line : juce::StringArray::fromLines(screen))
            if (line.startsWith(start))
                return line;
        return {};
    }
};

static ModLaneMeasureTests modLaneMeasureTests;

class ModLaneAddKeepTests final : public juce::UnitTest
{
public:
    ModLaneAddKeepTests() : juce::UnitTest("Modulation lane (0.10.0): + Add modulator, kept chips, the second line", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor open on layer A's tab, Supersaw");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& view = synth.getViewState();

        beginTest("A choice by name on source.add does the same");
        auto answer = panel.clickForMcp("source.add", std::nullopt, "Chaos");
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(shownChips(board).contains("chaos"), "Chaos shown");
        expectEquals(view.selectedModulator, juce::String("chaos"), "and chosen");
        answer = panel.clickForMcp("source.add");
        if (board.menu().showing())
        {
            for (const auto& r : board.menu().rows())
                expect(! r.text.equalsIgnoreCase("Chaos"), "the shown left out: " + r.text);
            (void) panel.clickForMcp("escape");
        }

        beginTest("A drag from a chip still modulates at +25 %, one undo step");
        {
            // Layer LFO 2's chip, added without a routing (Supersaw does not use it)
            expect(panel.clickForMcp("source.add", std::nullopt, "Layer LFO 2").startsWith("Clicked"), "Layer LFO 2 added");
            panel.frameNow();
            // 0.12.0 (WP38): the VA's Level is G1's fifth knob now (was the fourth, now Octave, which takes no modulation)
            auto* knob = dynamic_cast<Knob*>(map.find("card.A.G1.knob.5"));
            expect(knob != nullptr && knob->parameter() != nullptr, "G1's fifth knob, Level");
            const int rows = static_cast<int>(synth.getModRoutings().rows().size());
            answer = panel.dragForMcp("source.glfo2", "card.A.G1.knob.5");
            expect(answer.contains("Modulation added: "), answer);
            expectEquals(static_cast<int>(synth.getModRoutings().rows().size()), rows + 1, "one routing more");
            if (knob != nullptr && knob->parameter() != nullptr)
            {
                bool found = false;
                for (const auto& r : synth.getModRoutings().movers(knob->parameter()->getParameterID()))
                    if (r.source == sources::find("glfo2")->id)
                    {
                        found = true;
                        expectWithinAbsoluteError(std::abs(r.amount), 0.25f, 0.001f, "at 25 %");
                    }
                expect(found, "Layer LFO 2 moves it");
            }
            panel.frameNow();
            expect(usedKeys(synth, 0).contains("glfo2"), "in use now");
            (void) panel.clickForMcp("box.close");
            expect(synth.undo(), "one undo step");
            panel.frameNow();
            expectEquals(static_cast<int>(synth.getModRoutings().rows().size()), rows, "the routing gone");
            expect(shownChips(board).contains("glfo2"), "its chip stays: its last routing went");
        }
        (void) panel.clickForMcp("lid");
    }
};

static ModLaneAddKeepTests modLaneAddKeepTests;
