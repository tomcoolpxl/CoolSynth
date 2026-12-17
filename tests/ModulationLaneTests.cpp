// The modulation lane of 0.10.0 (WP29 bundle 4, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md,
// "The source strip and the modulator row" and "The measures"): a lane 170 high 8 under the effects lane, its upright
// label at x 20; chips of the sources in use plus Env 1, 120 by 48 from x 40, narrowing to 88, then a second line 54
// lower; a chip whose last routing goes kept until the next load; the dashed "+ Add modulator" tile with its menu in
// four groups; the modulator row's panel under the chips, its picture at x 160 and its knobs from x 512; no value of the
// row cut. Read through the map and the MCP's calls, as an agent reads the panel. Groups "Modulation lane (0.10.0):
// ...". The processors and editors live on the heap (MSVC Debug frames).
// 0.11.0 (WP34, q4 C and q6 A): the lane 8 under the Filters lane (its top 466), the effects lane 8 under it; no Env 1
// or Env 2 chip (they are the Amp EG and EG cards); the chosen chip by default the first one shown.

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
        o.synth->getViewState().macrosOpen = false;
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

    /** A routing of `key` onto the first of layer A's card knobs that takes it, at +25 %: true when one was made. */
    bool route(SynthAudioProcessor& synth, coolsynth::panel::Board& board, const juce::String& key)
    {
        const auto* s = sources::find(key);
        if (s == nullptr)
            return false;
        for (const char* card : { "card.A.G1", "card.A.P1", "card.A.G2" })
            for (int k = 1; k <= 6; ++k)
                if (auto* knob = dynamic_cast<Knob*>(board.map().find(juce::String(card) + ".knob." + juce::String(k))); knob != nullptr && knob->parameter() != nullptr)
                    if (synth.getModRoutings().add(0, s->id, knob->parameter()->getParameterID(), 0.25f) >= 0)
                        return true;
        return false;
    }

    /** The drawing's worst case's order of sources (MODS_ALL less Env 1; 0.11.0, WP34: less Env 2 too, neither has a
        chip): routed one by one until `count` chips show. */
    void useUntil(SynthAudioProcessor& synth, PanelEditor& panel, int count)
    {
        for (const char* key : { "env3", "genv", "lfo1", "lfo2", "glfo1", "step", "chaos", "velocity", "key", "random", "wheel", "bend", "glfo2",
                                 "drift", "releaseVelocity", "aftertouch", "expression" })
        {
            panel.frameNow();
            if (shownChips(panel.board()).size() >= count)
                return;
            if (! usedKeys(synth, 0).contains(key))
                (void) route(synth, panel.board(), key);
        }
        panel.frameNow();
    }

    std::vector<coolsynth::kit::DrawnPart> drawnBy(coolsynth::panel::Section& s)
    {
        std::vector<coolsynth::kit::DrawnPart> drawn;
        juce::Image image(juce::Image::ARGB, juce::jmax(1, s.getWidth()), juce::jmax(1, s.getHeight()), true);
        coolsynth::kit::listDrawnParts(&drawn);
        {
            juce::Graphics g(image);
            s.paintStill(g);
        }
        coolsynth::kit::listDrawnParts(nullptr);
        for (auto& p : drawn)
            p.area = p.area.translated(static_cast<float>(s.getX()), static_cast<float>(s.getY())); // in the board
        return drawn;
    }

    std::optional<juce::Rectangle<float>> firstOf(const std::vector<coolsynth::kit::DrawnPart>& drawn, const juce::String& kind, const juce::String& text = {})
    {
        for (const auto& p : drawn)
            if (p.kind == kind && (text.isEmpty() || p.text == text))
                return p.area;
        return std::nullopt;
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
        const auto area = [&](const juce::String& part)
        {
            auto* c = map.find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
        };

        // 0.11.0 (WP34, q6 A): Env 1's "always shown" rule went; Env 1 and Env 2 have no chip (the Amp EG and EG cards)
        beginTest("The chips: Env 1 and the sources the layer uses, in the page's order; no others");
        const auto used = usedKeys(synth, 0);
        const auto onCards = [](const juce::String& key) { return key == "env1" || key == "env2"; };
        juce::StringArray expected;
        for (const auto& s : sources::all())
            if (used.contains(s.key) && ! onCards(s.key))
                expected.add(s.key);
        logMessage("in use: " + used.joinIntoString(", ") + "; chips: " + shownChips(board).joinIntoString(", "));
        expectEquals(shownChips(board).joinIntoString(","), expected.joinIntoString(","), "the chips shown");
        expect(shownChips(board).size() < static_cast<int>(sources::all().size()), "not all nineteen");
        expectEquals(synth.getViewState().selectedModulator, expected[0], "Env 1 asked for: the first chip shown chosen (WP34)");
        const auto screen = panel.describeForMcp(true);
        juce::String notShown;
        for (const auto& s : sources::all())
            if (! expected.contains(s.key))
            {
                if (! onCards(s.key))
                    notShown = s.key;
                expect(! screen.contains("  source." + s.key + ": "), "read_screen does not list source." + s.key);
            }
        expect(notShown.isNotEmpty(), "a source without a chip");
        if (notShown.isNotEmpty())
        {
            const auto chosenBefore = synth.getViewState().selectedModulator;
            const auto answer = panel.clickForMcp("source." + notShown);
            expect(answer.startsWith("Not clicked") && answer.contains("not shown") && answer.contains("source.add"), answer);
            expectEquals(synth.getViewState().selectedModulator, chosenBefore, "nothing chosen by it");
        }
        expect(screen.contains("  source.add: "), "read_screen lists the \"+ Add modulator\" tile");

        // 0.11.0 (WP34, q4 C): the lane 8 under the Filters lane, the effects lane 8 under it, the hint line under those
        // 0.14.0 (WP40, D566): the designer's gaps, 9 over the lane and 10 under it; the Pinned bar hidden here
        beginTest("The lane: 9 under the Filters lane, 170 high, its label upright at x 16; the window 844 high");
        // 0.11.2 (WP37): a lane's label is its strip, joined to the lane: from its top to its foot
        const auto filtersLabel = area("rack.A.filters");
        const int laneTop = filtersLabel.getBottom() + 9;
        expectEquals(laneTop, 447, "the Filters lane ends at 438, the modulation lane 9 under it");
        const auto effectsLabel = area("rack.A.effects");
        expectEquals(effectsLabel.getY(), laneTop + 170 + 10, "the effects lane 10 under the modulation lane");
        const auto strip = drawnBy(board.rack().strip());
        if (const auto label = firstOf(strip, "label", "Modulation"))
        {
            expectWithinAbsoluteError(label->getX(), 16.0f, 0.01f, "the strip at the lane's left, x 16, as every lane's");
            expectWithinAbsoluteError(label->getWidth(), 22.0f, 0.01f, "22 wide");
            expectWithinAbsoluteError(label->getY(), static_cast<float>(laneTop), 0.01f, "from the lane's top");
            expectWithinAbsoluteError(label->getHeight(), 170.0f, 0.01f, "the lane's 170");
        }
        else
            expect(false, "the lane's label \"Modulation\" drawn");
        bool laneDrawn = false;
        for (const auto& p : strip)
            if (p.kind == "lane" && std::abs(p.area.getY() - static_cast<float>(laneTop)) < 0.01f)
            {
                laneDrawn = true;
                expectWithinAbsoluteError(p.area.getX(), 16.0f, 0.01f, "the lane from x 16");
                expectWithinAbsoluteError(p.area.getWidth(), 1248.0f, 0.01f, "across the width");
                expectWithinAbsoluteError(p.area.getHeight(), 170.0f, 0.01f, "170 high");
            }
        expect(laneDrawn, "the lane drawn");
        bool oldLabel = false;
        for (const auto& p : strip)
            oldLabel = oldLabel || p.text.containsIgnoreCase("Drag onto a knob");
        expect(! oldLabel, "the strip's old label is gone");
        expectEquals(panel.designHeight(), 844, "the lid open: WP40's 844, the Pinned bar hidden");
        expectEquals(board.hintLine().getY(), effectsLabel.getBottom() + 13, "the hint line 13 under the effects lane, the last (WP40)");

        beginTest("The chips 120 by 48 from x 40, 6 apart; \"+ Add modulator\" 140 wide after them");
        const auto chips = shownChips(board);
        int x = 40;
        juce::Rectangle<int> last;
        for (const auto& key : chips)
        {
            const auto a = area("source." + key);
            expectEquals(a.getX(), x, key + " x");
            expectEquals(a.getY(), laneTop + 4, key + " 4 under the lane's top");
            expectEquals(a.getWidth(), 120, key + " 120 wide");
            expectEquals(a.getHeight(), 48, key + " 48 high");
            x = a.getRight() + 6;
            last = a;
        }
        const auto add = area("source.add");
        expectEquals(add.getX(), last.getRight() + 6, "the tile 6 after the last chip");
        expectEquals(add.getY(), last.getY(), "on the chips' line");
        expectEquals(add.getWidth(), 140, "140 wide");
        expectEquals(add.getHeight(), 48, "48 high");

        beginTest("The panel under the chips: 110 high from x 40, its picture at x 160, 340 by 92, its knobs from x 512");
        const auto row = drawnBy(board.rack().modulatorRow());
        if (const auto plate = firstOf(row, "plate"))
        {
            expectWithinAbsoluteError(plate->getX(), 40.0f, 0.01f, "the panel at the cards' x");
            expectWithinAbsoluteError(plate->getWidth(), 1220.0f, 0.01f, "to 4 before the lane's end");
            expectWithinAbsoluteError(plate->getY(), static_cast<float>(laneTop + 4 + 48 + 4), 0.01f, "4 under the chips");
            expectWithinAbsoluteError(plate->getHeight(), 110.0f, 0.01f, "110 high");
            expectWithinAbsoluteError(plate->getBottom() + 4.0f, static_cast<float>(laneTop + 170), 0.01f, "4 above the lane's foot");
        }
        else
            expect(false, "the panel drawn");
        if (const auto picture = firstOf(row, "screen"))
        {
            expectWithinAbsoluteError(picture->getX(), 160.0f, 0.01f, "the picture at x 160");
            expectWithinAbsoluteError(picture->getWidth(), 340.0f, 0.01f, "340 wide");
            expectWithinAbsoluteError(picture->getHeight(), 92.0f, 0.01f, "92 high");
        }
        else
            expect(false, "the picture drawn");
        // 0.11.0 (WP34): the panel is on the first chip shown (Supersaw's LFO 1), not Env 1: its first knob
        const auto rowKnobs = board.rack().modulatorRow().knobs();
        if (auto* first = rowKnobs.empty() ? nullptr : rowKnobs.front(); shownOn(first, &board))
            expectWithinAbsoluteError(board.getLocalPoint(first, first->centre()).x, 534.0f, 0.51f, "the first knob's 44 from x 512 (" + first->name + ")");
        else
            expect(false, "the modulator row's first knob in view");

        beginTest("The chosen chip filled in its colour with a 2 px edge; a click on a chip chooses it");
        // 0.11.0 (WP34): a chip that is still in the lane (Velocity's, Supersaw uses it); Env 1's use by the amp is said on
        // read_screen's Amp env line, its card's
        expect(panel.clickForMcp("source.velocity").startsWith("Clicked"));
        expect(board.rack().strip().says().contains("the chosen one Velocity"), board.rack().strip().says());
        expect(lineOfScreen(panel.describeForMcp(true), "  source.velocity: ").contains("chosen"), "read_screen: Velocity chosen");
        {
            const auto screenNow = panel.describeForMcp(true);
            expect(screenNow.contains("Amp env: Amp EG (Env 1, ") && ! screenNow.contains("Amp env: Amp EG (Env 1, not used)"), "Env 1 shown as used by the amp");
        }
        expect(panel.clickForMcp("source." + expected[0]).startsWith("Clicked"), "the first chip chosen again");

        beginTest("The row folded: the lane 86 lower, the chips kept");
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(panel.designHeight(), 844 - 86, "folded: 110 becomes 24");
        expectEquals(shownChips(board).joinIntoString(","), expected.joinIntoString(","), "the chips as before");
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(panel.designHeight(), 844, "shown again");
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
        const auto area = [&](const juce::String& part)
        {
            auto* c = map.find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
        };

        beginTest("\"+ Add modulator\": a menu at the tile in four groups, the sources not shown; a pick shows its chip and chooses it");
        const auto before = shownChips(board);
        const int routingsBefore = static_cast<int>(synth.getModRoutings().rows().size());
        auto answer = panel.clickForMcp("source.add");
        expect(answer.startsWith("Clicked"), answer);
        auto& menu = board.menu();
        expect(menu.showing(), "its menu open");
        if (menu.showing())
        {
            const auto heads = menu.heads();
            logMessage("heads: " + heads.joinIntoString(", "));
            expectEquals(menu.spec().head, juce::String("Add a modulator to Layer A"), "its head, as the drawing's");
            for (const auto& h : heads)
                expect(h == menu.spec().head || juce::StringArray { "Envelopes", "LFOs", "Sequencers and random", "Performance" }.contains(h), "a group: " + h);
            expect(heads.contains("LFOs") && heads.contains("Performance"), "the LFOs and Performance groups");
            bool shownListed = false, envOne = false;
            for (const auto& r : menu.rows())
            {
                envOne = envOne || r.text == "Env 1" || r.text == "Env 2"; // 0.11.0 (WP34): neither is a chip to add
                for (const auto& key : before)
                    if (const auto* s = sources::find(key); s != nullptr && r.text.equalsIgnoreCase(s->name))
                        shownListed = true;
            }
            expect(! envOne && ! shownListed, "only the sources without a chip");
            const auto tile = area("source.add").toFloat();
            const auto plate = menu.plateArea();
            expect(plate.getRight() > tile.getX() - 1.0f && plate.getX() < tile.getRight() + 1.0f
                       && (plate.getY() >= tile.getBottom() - 1.0f || plate.getBottom() <= tile.getY() + 1.0f),
                   "at the tile: " + plate.toString() + " by " + tile.toString());
            expect(plate.getBottom() <= static_cast<float>(board.getHeight()), "inside the board");
        }
        expect(! before.contains("glfo2"), "Global LFO 2 not in use in Supersaw");
        answer = panel.clickForMcp("source.add.menu.Global LFO 2");
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(shownChips(board).contains("glfo2"), "its chip shown");
        expectEquals(view.selectedModulator, juce::String("glfo2"), "and chosen");
        expect(board.rack().modulatorRow().says().contains("Global LFO 2"), "the panel on it");
        expectEquals(static_cast<int>(synth.getModRoutings().rows().size()), routingsBefore, "no routing added by the pick");
        expect(! usedKeys(synth, 0).contains("glfo2"), "not in use: a drag uses it");

        beginTest("A choice by name on source.add does the same");
        answer = panel.clickForMcp("source.add", std::nullopt, "Chaos");
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(shownChips(board).contains("chaos"), "Chaos shown");
        expectEquals(view.selectedModulator, juce::String("chaos"), "and chosen");
        answer = panel.clickForMcp("source.add");
        if (board.menu().showing())
        {
            for (const auto& r : board.menu().rows())
                expect(! r.text.equalsIgnoreCase("Chaos") && ! r.text.equalsIgnoreCase("Global LFO 2"), "the shown left out: " + r.text);
            (void) panel.clickForMcp("escape");
        }

        beginTest("A drag from a chip still modulates at +25 %, one undo step");
        {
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
                expect(found, "Global LFO 2 moves it");
            }
            panel.frameNow();
            expect(usedKeys(synth, 0).contains("glfo2"), "in use now");
            (void) panel.clickForMcp("box.close");
            expect(synth.undo(), "one undo step");
            panel.frameNow();
            expectEquals(static_cast<int>(synth.getModRoutings().rows().size()), rows, "the routing gone");
            expect(shownChips(board).contains("glfo2"), "its chip stays: its last routing went");
        }

        beginTest("A chip whose last routing goes stays until the next load");
        {
            expect(! shownChips(board).contains("env3"), "Env 3 not shown");
            expect(route(synth, board, "env3"), "a routing of Env 3");
            panel.frameNow();
            expect(shownChips(board).contains("env3"), "Env 3 shown: in use");
            for (const auto& r : synth.getModRoutings().rows())
                if (r.layer == 0 && r.source == sources::find("env3")->id && r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                {
                    synth.getModRoutings().remove(r);
                    break;
                }
            panel.frameNow();
            expect(! usedKeys(synth, 0).contains("env3"), "no longer in use");
            expect(shownChips(board).contains("env3"), "its chip stays");
            // a chip the sound uses chosen, so none of those added stays as the chosen one (0.11.0, WP34: Env 1 has no chip)
            expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
            synth.setCurrentProgram(juce::jmax(0, factorySound("Supersaw")));
            panel.frameNow();
            expect(! shownChips(board).contains("env3"), "gone after the next load");
            expect(! shownChips(board).contains("glfo2") && ! shownChips(board).contains("chaos"), "and the added ones");
        }

        beginTest("13 sources in use: chips 88 wide, eleven on the first line, the rest 54 lower; the window 54 taller");
        {
            useUntil(synth, panel, 13);
            const auto chips = shownChips(board);
            logMessage("chips: " + chips.joinIntoString(", "));
            expectEquals(chips.size(), 13, "thirteen chips");
            const int top = area("source." + chips[0]).getY(); // the first line's (0.11.0, WP34: Env 1 has no chip)
            expectEquals(top, 451, "the first line 4 under the lane's top (447, WP40)");
            for (int i = 0; i < chips.size(); ++i)
            {
                const auto a = area("source." + chips[i]);
                expectEquals(a.getWidth(), 88, chips[i] + " 88 wide");
                expectEquals(a.getY(), i < 11 ? top : top + 54, chips[i] + (i < 11 ? " on the first line" : " on the second"));
                expectEquals(a.getX(), 40 + 94 * (i < 11 ? i : i - 11), chips[i] + " x");
            }
            const auto add = area("source.add");
            expectEquals(add.getY(), top + 54, "the tile on the second line");
            expectEquals(add.getX(), 40 + 94 * 2, "after the second line's chips");
            expectEquals(panel.designHeight(), 898, "WP40: 844 and 54");
            expectEquals(board.getHeight(), 898, "the board follows");
            expect(panel.clickForMcp("macros").startsWith("Clicked"));
            panel.frameNow();
            expectEquals(panel.designHeight(), 996, "with the Pinned bar: 996");
            expect(panel.clickForMcp("macros").startsWith("Clicked"));
            panel.frameNow();
            const auto row = drawnBy(board.rack().modulatorRow());
            if (const auto plate = firstOf(row, "plate"))
                expectWithinAbsoluteError(plate->getY(), static_cast<float>(top + 54 + 48 + 4), 0.01f, "the panel under the second line");
            synth.setCurrentProgram(juce::jmax(0, factorySound("Supersaw")));
            panel.frameNow();
            expectEquals(panel.designHeight(), 844, "a load: one line again");
        }
        (void) panel.clickForMcp("lid");
    }
};

static ModLaneAddKeepTests modLaneAddKeepTests;

class ModLaneValuesTests final : public juce::UnitTest
{
public:
    ModLaneValuesTests() : juce::UnitTest("Modulation lane (0.10.0): every factory sound's Env 1 values fit", "Interface") {}

    // 0.11.0 (WP34, q6 A): Env 1 has no chip; it is the Amp EG card, Env 2 the EG card. The envelopes' values are read on
    // Env 3's modulator row (the same envelope settings and texts) and on the Amp EG and EG cards, opened when they hide
    // settings. The chip chosen by default (the first shown, often an LFO) is read too, its cuts only logged: they are
    // not this test's subject (an LFO's Shape names), and are left to the lead.
    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("No value text in the modulator row cut, on every factory sound's Env 1");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& rack = board.rack();
        int cut = 0, seen = 0, otherCut = 0;
        // a knob's value: true when it fits its room; a cut one is a failure (`failing`) or a log line
        const auto fits = [&](Knob* k, const juce::String& sound, const juce::String& where, bool failing)
        {
            if (failing)
                ++seen;
            const float room = k->numberArea().getWidth();
            const float w = coolsynth::panel::widthOf(Knob::numberFont(), k->shownValue());
            const auto says = sound + ": " + where + " " + k->name + " \"" + k->shownValue() + "\" " + juce::String(w, 1) + " wide in "
                            + juce::String(room, 1) + " (the parameter's \"" + k->valueText() + "\")";
            if (w > room + 0.01f)
            {
                if (failing)
                {
                    ++cut;
                    if (cut <= 20)
                        expect(false, says);
                }
                else
                {
                    ++otherCut;
                    logMessage("cut, not an envelope: " + says);
                }
            }
            else if (failing && k->shownValue() != k->valueText())
                logMessage(sound + ": \"" + k->valueText() + "\" shown \"" + k->shownValue() + "\"");
        };
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            synth.getViewState().selectedModulator = "env1"; // as a new session has it: the lane chooses its first chip
            synth.setCurrentProgram(i);
            const auto sound = coolsynth::presets::getFactoryPreset(i).name;
            board.viewChanged();
            panel.frameNow();
            // the chip chosen as the sound loads: logged only
            for (auto* k : rack.modulatorRow().knobs())
                fits(k, sound, synth.getViewState().selectedModulator, false);
            // Env 3's row: its chip when shown, else picked from "+ Add modulator"
            const auto said = shownChips(board).contains("env3") ? panel.clickForMcp("source.env3")
                                                                  : panel.clickForMcp("source.add", std::nullopt, "Env 3");
            panel.frameNow();
            expect(said.startsWith("Clicked") && synth.getViewState().selectedModulator == "env3", sound + ": Env 3 chosen: " + said);
            for (auto* k : rack.modulatorRow().knobs())
                fits(k, sound, "Env 3", true);
            // the Amp EG and EG cards: opened by their side tab when they hide settings, else their own knobs. WP39: the
            // bigger arrow (.grow) shows on every card, dimmed when nothing hides
            for (const juce::String card : { "card.A.AMPEG", "card.A.EG" })
            {
                const auto where = card.fromLastOccurrenceOf(".", false, false) == "AMPEG" ? juce::String("Amp EG") : juce::String("EG");
                if (auto* grow = board.map().find(card + ".grow"); shownOn(grow, &board) && rack.dimmedArrow(grow).isEmpty())
                {
                    expect(panel.clickForMcp(card + ".grow").startsWith("Clicked"), sound + ": " + where + " opened");
                    panel.frameNow();
                    for (auto* k : rack.unfolded().knobs())
                        if (k->isVisible())
                            fits(k, sound, where, true);
                    rack.closeAll();
                    panel.frameNow();
                }
                else
                    for (int n = 1; n <= 14; ++n)
                        if (auto* k = dynamic_cast<Knob*>(board.map().find(card + ".knob." + juce::String(n))); shownOn(k, &board))
                            fits(k, sound, where, true);
            }
        }
        logMessage(juce::String(seen) + " envelope values read, " + juce::String(cut) + " cut; " + juce::String(otherCut) + " cut on other chips (logged)");
        expectEquals(cut, 0, "no value cut");
        expect(seen > 0, "values read");
        (void) panel.clickForMcp("lid");
    }
};

static ModLaneValuesTests modLaneValuesTests;
