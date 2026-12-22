// The layout of 0.11.0, bundle 1 (WP34, docs/design/interface-packages/WP34-redesign-release-6-layout.md): q4 C's
// lanes (Amp env and Filter env in the right-hand column, the Modulation lane above the effects), q6 A's Amp EG and EG
// cards, q7 C's side tab (WP39: the side column's two arrows) and the opened card, q12 A's raised look, q5 A's tab row read-outs, the lane rule with the
// column's 14. Read through the map and the MCP's calls, as an agent reads the panel. Groups "Layout (0.11.0): ...", and
// the pictures "PanelSnapshot (0.11.0): the layout". The processors and editors live on the heap (MSVC Debug frames).
// 0.11.1 (WP36): 54 a knob; the left lane 898 from 16, its cards to 914 (870 room); the right column 342 at 922, its
// cards at 946, 314 with the tab; the opened card in rows of at most 14. 0.25.0 (D604): the left lane 874 from 20, its
// cards 48 to 888 (840 room), the opened card in rows of at most 13 to stay inside it; the right lane 358 at 902, its
// cards from 930. 0.32.0 (D647): a row laid out once as a sound loads (Rack::loadLayout), after that only clicks; the
// opened card is the full view (a head line with the switches and choices, the picture, knobs in rows of at most 12),
// reached by the › once the row cannot widen the card.

#include <cmath>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PaintTiming.h"
#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Skin.h"

namespace
{
    using coolsynth::controls::Knob;
    namespace pv = coolsynth::parameters::v3;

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

    /** The editor on Supersaw, the lid open on layer A's tab, the Pinned strip hidden; no panel: null. */
    Opened openLid()
    {
        Opened o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        o.synth->getViewState().macrosOpen = false;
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

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> areaOf(coolsynth::panel::Board& board, const juce::String& part)
    {
        auto* c = board.map().find(part);
        return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
    }

    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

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

    void masterOf(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, 6 + i, effects[i]);
    }

    /** WP29's typical sound: A two VAs, a Ladder, LoFi and Reverb; B a VA, an SVF, Chorus; the master's Delay and Reverb. */
    void typical(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        masterOf(synth, { "Delay", "Reverb", "", "", "", "" });
    }

    /** WP34's worst case: three sources, three filters, twelve effects. */
    void worst(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "Wavetable", "VA", "Sample" }, { "Ladder", "Drive", "Comb" }, { "LoFi", "Chorus", "Phaser", "Compressor", "EQ", "Drive" });
        masterOf(synth, { "Delay", "Reverb", "Room", "Pump", "Grain", "Stutter" });
    }

    /** A slot's type names, Off left out. */
    juce::StringArray typesOf(SynthAudioProcessor& synth, int section, int slot)
    {
        const auto slots = synth.getInterfaceModel().slotsOf(section, 0);
        juce::StringArray out;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            for (const auto& c : choice->choices)
                if (c != "Off")
                    out.add(c);
        return out;
    }

    juce::String parameterOf(coolsynth::panel::Board& board, const juce::String& part)
    {
        if (auto* k = dynamic_cast<Knob*>(board.map().find(part)))
            if (auto* p = k->parameter())
                return p->getParameterID();
        return {};
    }

    /** The hint line's top: the window less the keys (69) and the line (26). */
    int hintTop(PanelEditor& panel) { return panel.designHeight() - 95; }

    /** 0.32.0 (D647): a card's full view as the player reaches it: Open on a folded card, then its › until the row cannot
        widen it any more and its full view opens (Amp EG and EG at once); false when it never opens (a card showing all it
        has: its › dimmed). */
    bool openFull(PanelEditor& panel, const juce::String& card)
    {
        auto& board = panel.board();
        const auto shown = [&] { return ! areaOf(board, card + ".opened").isEmpty(); };
        if (lineOf(board.map(), card).contains("(folded"))
        {
            (void) panel.clickForMcp(card + ".open");
            panel.frameNow();
        }
        for (int i = 0; i < 8 && ! shown(); ++i)
        {
            if (lineOf(board.map(), card + ".grow").contains("dimmed"))
                break;
            (void) panel.clickForMcp(card + ".grow");
            panel.frameNow();
        }
        return shown();
    }

    bool near(juce::Colour a, juce::Colour b, int tolerance = 14)
    {
        return std::abs(a.getRed() - b.getRed()) <= tolerance && std::abs(a.getGreen() - b.getGreen()) <= tolerance
               && std::abs(a.getBlue() - b.getBlue()) <= tolerance;
    }

    juce::String hex(juce::Colour c) { return c.toDisplayString(false); }
}

class LayoutLanesTests final : public juce::UnitTest
{
public:
    LayoutLanesTests() : juce::UnitTest("Layout (0.11.0): the lanes, the right column and the side columns", "Interface") {}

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
        const auto area = [&](const juce::String& part) { return areaOf(board, part); };

        beginTest("q4 C: Sources and Filters, the Modulation lane under them, the effects last; the heights unchanged");
        typical(synth);
        // 0.32.0 (D647): the rows laid out as a load lays them out (no card with a size yet; Supersaw's would hold)
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
        // 0.11.2 (WP37): the strips joined to their lanes, from the lanes' tops
        // 0.14.0 (WP40, D566): the designer's rows, here with the Pinned bar hidden: the tab row 38 and 10, lanes of 109
        // 0.25.0 (D604): the first lane 10 under the bar (232 + 48): 289, every lane 58 lower than in 0.15.0
        // 0.33.0 (D656): the navigation in the title bar, 14 freed; the lanes 4, 4, 3 and 3 taller, their cards centred
        expectEquals(area("rack.A.sources").getY(), 275, "Sources at 275 (0.33.0)");
        expectEquals(area("rack.A.filters").getY(), 396, "Filters 121 lower (275 + 121)");
        expectEquals(area("source.add").getY(), 526, "the Modulation lane under the Filters, its tiles in");
        expectEquals(area("rack.A.effects").getY(), 690, "the effects lane 10 under the Modulation lane");
        expectEquals(panel.designHeight(), 908, "Editor and Keys shown, Controls hidden: 908 (0.25.1)");
        expect(area("card.A.I1").getBottom() <= hintTop(panel) - 8, "the effects' cards above the hint line");

        // WP36: the column 8 wider (was 334 at 930, its cards at 954, 306), so the cards keep four knobs at 54
        beginTest("0.25.0: the right lane 358 wide at 902, its cards from 930, 316 wide; no Notes card");
        const auto ampEg = area("card.A.AMPEG"), eg = area("card.A.EG");
        expectEquals(ampEg.getX(), 930, "Amp EG at 930");
        expectEquals(ampEg.getWidth(), 316, "the designer's 316");
        expectEquals(ampEg.getY(), 283, "on the Sources' card line (0.33.0: 275 + 8)");
        expectEquals(eg.getX(), 930, "EG at 930");
        expectEquals(eg.getY(), 404, "on the Filters' card line (0.33.0: 396 + 8)");
        expectEquals(eg.getWidth(), 316, "the designer's 316");
        expect(map.find("card.A.NOTES") == nullptr, "the Notes card has gone from the open lid");
        expect(map.find("card.A.AMP") != nullptr && map.find("card.A.AMP") == map.find("card.A.AMPEG"), "card.A.AMP answers as Amp EG");
        expect(lineOf(map, "card.A.AMPEG").contains("Amp EG"), lineOf(map, "card.A.AMPEG"));
        expect(lineOf(map, "card.A.EG").contains("EG"), lineOf(map, "card.A.EG"));

        // WP36: 898 wide (was 906), the cards to 914 (was 918)
        beginTest("0.25.0: the Sources' and Filters' cards end by 888: the lane 874 wide from 20, the cards from 48");
        const auto g1 = area("card.A.G1"), g2 = area("card.A.G2"), p1 = area("card.A.P1");
        expectEquals(g1.getX(), 48, "G1 at 48");
        // WP40: the combine block between them, 6 + 60 + 6: five knobs each (2 x 371 + 72 + 28 = 842 of 848)
        // 0.25.0 (D604, as the designer drew it): his row is 842 in his 840; his CSS lets the sources' "+" run 2 into the
        // lane's margin, so five knobs each, the "+" ending at 890
        expectEquals(g1.getWidth(), 80 + 54 * 5 + 21, "two VAs in 840 less the + and the combine block: five knobs each and the side column");
        expectEquals(g2.getWidth(), 80 + 54 * 5 + 21, "VA 2 the same");
        expectEquals(g2.getX(), g1.getRight() + 6 + 60 + 6, "G2 after G1's combine block");
        // 0.11.0 (WP34 bundle 2): the Env knob is a place on P1's card, so nine
        // WP39: every normal card has its 14 side column, also one showing every setting
        expectEquals(p1.getWidth(), 80 + 54 * 9 + 21, "the Ladder alone: all eight and Env, and its side column");
        expect(area("add.A.sources").getRight() <= 890, "the sources' + inside 890 (his 2 into the margin): " + area("add.A.sources").toString());
        expect(g2.getRight() <= 888 && area("add.A.filters").getRight() <= 888, "the cards and the filters' + inside 888: G2 " + g2.toString() + ", + " + area("add.A.filters").toString());

        // WP39 (D545): the side tab became the side column, two arrows' spots 14 by 20 from y 38 and 58; no band, no count
        // WP40: the designer's column, 21 wide, its arrows at 40.5 and 56.5: their spots 20 high from 28 and 48
        // 0.25.0 (D604): one "›" strip, the whole column its spot; the smaller arrow went, ".shrink" answers as Fold
        beginTest("The side column: one strip 21 wide down the card's whole height; .shrink is Fold; dimmed on a card hiding nothing");
        const auto tab = area("card.A.G1.grow"), smaller = area("card.A.G1.shrink");
        expectEquals(tab.getX(), g1.getRight() - 21, "on the card's right side");
        expectEquals(tab.getWidth(), 21, "21 wide");
        expectEquals(tab.getHeight(), g1.getHeight(), "the card's whole height");
        expectEquals(tab.getY(), g1.getY(), "from the card's top");
        expect(smaller == area("card.A.G1.fold") && ! smaller.isEmpty(), ".shrink answers as Fold under the picture: " + smaller.toString());
        expect(map.find("card.A.G1.shrink") == map.find("card.A.G1.fold"), ".shrink the alias of .fold");
        expect(lineOf(map, "card.A.G1.grow").startsWith("button, the bigger arrow: normal, ") && lineOf(map, "card.A.G1.grow").contains(" hidden"),
               lineOf(map, "card.A.G1.grow"));
        expect(map.find("card.A.G1.more") != nullptr && map.find("card.A.G1.more") == map.find("card.A.G1.grow"), ".more answers as the bigger arrow");
        expect(map.find("card.A.G1.arrow") == map.find("card.A.G1.grow"), ".arrow answers as the bigger arrow");
        expect(lineOf(map, "card.A.P1.grow").contains("dimmed"), "the Ladder showing all it has: its bigger arrow dimmed: " + lineOf(map, "card.A.P1.grow"));
        expect(! area("card.A.AMPEG.grow").isEmpty() && ! area("card.A.EG.grow").isEmpty(), "Amp EG and EG have the arrows");
        expectEquals(area("card.A.AMPEG.grow").getRight(), 1246, "Amp EG's column ends at 1246 (0.25.0)");
        if (auto* t = map.find("card.A.G1.grow"))
        {
            expect(t->getHelpText().contains("All settings") && t->getHelpText().contains(" more") && ! t->getHelpText().contains("click: open"), t->getHelpText());
        }
        expect(lineOf(map, "card.A.G1").contains("hidden"), "read_screen says hidden: " + lineOf(map, "card.A.G1"));
        expect(! lineOf(map, "card.A.G1").contains(" more"), "no \"N more\" in its line: " + lineOf(map, "card.A.G1"));

        beginTest("The column's dot: the ring colour of a modulation on a hidden setting");
        {
            auto& routings = board.rack().routings();
            // 0.12.0 (WP38, Q4 B): the VA's five in view are Shape, Semitone, Fine, Octave and Level now, so Detune, which
            // Supersaw's Macro 2 moves, is hidden: its modulations taken out first, so nothing hidden is modulated
            {
                std::vector<coolsynth::ui::RoutingRow> onDetune;
                for (const auto& r : routings.movers("pA.g1.p4"))
                    if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                        onDetune.push_back(r);
                if (! onDetune.empty())
                    routings.remove(onDetune, "Remove all");
                panel.frameNow();
            }
            expect(! shownOn(map.find("card.A.G1.grow.dot"), &board), "no dot with nothing hidden modulated");
            // Pan is hidden on a VA at five knobs (WP34's picture; 0.11.0 (WP34 bundle 2): five beside the combine block;
            // 0.25.0: four, Level hidden too; the "no dot" above holds, Supersaw's routings move nothing on G1's Level)
            const juce::String panId = "pA.g1.pan";
            expect(routings.add(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1), panId, 0.3f) >= 0, "LFO 1 on Pan");
            panel.frameNow();
            expect(shownOn(map.find("card.A.G1.grow.dot"), &board), "the dot shows");
            expect(lineOf(map, "card.A.G1.grow.dot").contains("LFO 1"), lineOf(map, "card.A.G1.grow.dot"));
            const auto dotArea = area("card.A.G1.grow.dot");
            expectEquals(dotArea.getCentreY() - g1.getY(), 84, "centred at y 84 (WP40): " + dotArea.toString());
            expect(lineOf(map, "card.A.G1.grow").contains("modulated"), lineOf(map, "card.A.G1.grow"));
        }

        // WP36: 2 at the 54 pitch (3 at 52) for the Sources, whose two combine blocks leave 782 of the 870: 3 x (84 + 54 x 3
        // + 14) + 16 = 796 does not fit, the rest behind the bigger arrow; the Filters keep 3 (3 x 260 + 16 = 796 of 870)
        // 0.32.0 (D647, the direction's "fullest sound, as loaded"): each row laid out once as the sound loads, every card
        // at four knobs, the last folding from the right while that does not fit, then from the left a knob more each while
        // there is room. Sources (708 for the cards beside the two blocks): VA and the Sample fold, Wavetable open. Filters
        // (840): the Comb folds, the Ladder and the Saturator open. Effects in the row's halves (582 each): one card at four
        // and five folded is 687, so in each half the five after the first fold and the first drops to the knobs that fit
        beginTest("The worst case as loaded: G2, G3 and P3 folded from the right, G1, P1 and P2 open with their side columns; each effects half its first card open, the rest folded");
        worst(synth);
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
        for (const auto* code : { "G1", "G2", "G3", "P1", "P2", "P3" })
        {
            const auto name = "card.A." + juce::String(code);
            const bool folded = juce::String(code) == "G2" || juce::String(code) == "G3" || juce::String(code) == "P3";
            expect(lineOf(map, name).contains(folded ? "(folded" : "(normal, "), name + ": " + lineOf(map, name));
            if (folded)
                expectEquals(area(name).getWidth(), 68, name + " folded, 68");
            else
                expect(area(name).getWidth() >= 80 + 54 * 4 + 21 && (area(name).getWidth() - 80 - 21) % 54 == 0, name + " four knobs or more and its side column: " + area(name).toString());
            expect(area(name).getRight() <= 888, name + " ends by 888: " + area(name).toString());
        }
        expect(! area("card.A.G1.grow").isEmpty() && ! area("card.A.P1.grow").isEmpty(), "the open cards hiding settings have their ›");
        // 0.12.0 (WP38, Q7 B): the layer's six and the master's six each in a lane of their own, fitted in its own width
        int whole[2] {}, slim[2] {}, right[2] {}, left[2] { 1280, 1280 };
        juce::StringArray sizes;
        for (int i = 1; i <= 12; ++i)
        {
            const auto name = i <= 6 ? "card.A.I" + juce::String(i) : "card.M.F" + juce::String(i - 6);
            const int lane = i <= 6 ? 0 : 1;
            const auto line = lineOf(map, name);
            if (line.contains("(folded"))
                ++slim[lane];
            else
                ++whole[lane];
            right[lane] = juce::jmax(right[lane], area(name).getRight());
            left[lane] = juce::jmin(left[lane], area(name).getX());
            sizes.add(name.fromLastOccurrenceOf(".", false, false) + " " + juce::String(area(name).getWidth()));
        }
        logMessage("the worst effects lanes: the layer's " + juce::String(whole[0]) + " whole, " + juce::String(slim[0]) + " folded; the master's "
                   + juce::String(whole[1]) + " whole, " + juce::String(slim[1]) + " folded; " + sizes.joinIntoString(", "));
        // WP40: the layer's six of one knob are 6 x 155 + 5 x 6 = 960 in its 848; one folded 863, still too wide; two
        // folded 766 (0.25.0: the same in 840)
        // 0.31.0 (D641, the designer's point 3): six master effects lay the row out in halves of 616, the cards 48 to 630
        // and 672 to 1254: in each half the newest card whole and five folded (155 + 5 x 68 + 5 x 6 = 525 of 582). Was:
        // the layer's four whole and two folded in its 840, the master's six folded sharing its 324
        // 0.32.0 (D647): as loaded, a card at four knobs (317) and five folded are 687, past a half's 582: the five after
        // the first fold from the right, and the first card, which never folds while one knob fits, drops a knob at a
        // time (155 + 5 x 68 + 5 x 6 = 525 at one knob): in each half its first card open at fewer than four, five folded
        expectEquals(whole[0], 1, "the layer's half: its first card open as loaded");
        expectEquals(slim[0], 5, "the five after it folded");
        expectEquals(whole[1], 1, "the master's half: its first card open as loaded");
        expectEquals(slim[1], 5, "the five after it folded");
        for (const juce::String first : { "card.A.I1", "card.M.F1" })
        {
            const auto line = lineOf(map, first);
            const int knobs = line.fromFirstOccurrenceOf("(normal, ", false, false).getIntValue();
            expect(line.contains("(normal, ") && knobs >= 1 && knobs < 4, first + " open at fewer than four knobs: " + line);
        }
        expect(left[0] >= 48 && right[0] <= 630, "the layer's inside 48 to 630: " + juce::String(left[0]) + " to " + juce::String(right[0]));
        expect(left[1] >= 672 && right[1] <= 1254, "the master's inside 672 to 1254: " + juce::String(left[1]) + " to " + juce::String(right[1]));
    }
};

static LayoutLanesTests layoutLanesTests;

class LayoutOpenedTests final : public juce::UnitTest
{
public:
    LayoutOpenedTests() : juce::UnitTest("Layout (0.11.0): the opened card", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor open on layer A's tab, the typical sound");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        typical(synth);
        // 0.32.0 (D647): the rows laid out as a load lays them out (no card with a size yet; Supersaw's would hold)
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
        const auto area = [&](const juce::String& part) { return areaOf(board, part); };

        // WP36: 84 + 54 x 14 + 14 = 854 (was 826 at 52), to 894
        // 0.25.0 (D604): rows of at most 13, what the left lane's card room (840) holds at 54 with the card's 80 and its
        // side column's 21; 14 places are two balanced rows of 7: 80 + 54 x 7 + 21 = 479, 97 + 76 + 8 = 181 high
        // 0.32.0 (D647): the old raised "all settings" card is the full view now: the › widens VA 1 in its row while the
        // row has room (VA 2, touched longest ago, stepping down); once the row cannot widen it, the › opens its full
        // view over the rows, which dim. Its head line holds the card's switches and stepped choices, × at its right;
        // below only knobs, after the picture (120 by 88 at 12, 42), in rows of at most 12, the rows balanced: 80 + 54 a
        // knob + the picture's 66 + 12 wide (or what its head needs), 142 high with one row of knobs, 208 with two
        // (Unfolded::setUp); over its card, its top on the card's, inside the left lane's card room
        beginTest("VA 1's › widens it, then opens its full view over the dimmed rows at its card's place");
        expect(panel.clickForMcp("card.A.G1.grow").startsWith("Clicked"), "the › clicked");
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "first wider in its row");
        expectEquals(area("card.A.G1").getWidth(), 80 + 54 * 9 + 21, "five knobs and four more");
        expect(openFull(panel, "card.A.G1"), "then its full view");
        const auto opened = area("card.A.G1.opened");
        const auto& full = rack.unfolded();
        const int across = full.knobsAcrossNow(), rows = full.rowsNow(), knobs = static_cast<int>(full.knobs().size());
        logMessage("VA 1's full view: " + lineOf(map, "card.A.G1.opened"));
        expectEquals(opened.getX(), 48, "at the card's x");
        expectEquals(opened.getY(), 283, "on the card's top (0.33.0: the Sources' lane at 275)");
        expect(opened.getRight() <= 888, "inside the left lane's card room: " + opened.toString());
        expectEquals(knobs + full.headWords().size(), 14, "VA's 14 places: knobs below, switches and choices in the head");
        expect(rows == (knobs + 11) / 12 && across == (knobs + rows - 1) / rows, "rows of at most 12, balanced: " + juce::String(across) + " across, " + juce::String(rows));
        expect(opened.getWidth() >= 80 + 54 * across + 66 + 12, "80 + 54 a knob + the picture's 66 + 12: " + juce::String(opened.getWidth()));
        expectEquals(juce::roundToInt(full.cardHeight()), rows == 1 ? 142 : 208, "its height (its component 12 more, for the shadow)");
        expectEquals(opened.getHeight(), juce::roundToInt(full.cardHeight()) + 12, "the component 12 more");
        expect(lineOf(map, "card.A.G1.opened").startsWith("full view, A"), lineOf(map, "card.A.G1.opened"));
        expect(lineOf(map, "card.A.G1.opened").contains(juce::String(across) + " across, " + juce::String(rows) + (rows == 1 ? " row" : " rows")), lineOf(map, "card.A.G1.opened"));
        expect(panel.describeForMcp(true).contains("opened: card.A.G1, " + juce::String(across) + " across"), "read_screen's opened line");
        const auto k1 = area("card.A.G1.opened.knob.1"), kLast = area("card.A.G1.opened.knob." + juce::String(knobs));
        expect(! k1.isEmpty() && ! kLast.isEmpty(), "its first and last knobs");
        expect(std::abs(k1.getCentreX() - (48 + 104 + 66)) <= 1, "the first knob after the picture, 104.75 + 66 in: " + k1.toString());
        expect(std::abs(kLast.getCentreX() - (48 + 104 + 66 + 54 * ((knobs - 1) % across))) <= 1, "the last on its column of 54: " + kLast.toString());
        // its × closes it; the old arrows' names (.grow, .shrink) answer as it
        const auto cross = area("card.A.G1.opened.close");
        expect(! cross.isEmpty(), "its ×");
        expect(map.find("card.A.G1.opened.grow") == map.find("card.A.G1.opened.close") && map.find("card.A.G1.opened.shrink") == map.find("card.A.G1.opened.close"),
               ".opened.grow and .opened.shrink answer as ×");
        expectEquals(cross.getRight(), opened.getRight() - 4, "× at its right end");
        if (auto* t = map.find("card.A.G1.opened.close"))
            expect(t->getHelpText().contains("Close the full view"), t->getHelpText());
        expect(map.find("card.A.G1.knob." + juce::String(knobs)) != nullptr, "the card's knob names lead to the full view's");
        const auto dim = area("card.A.G1.opened.dim");
        expect(dim.contains(area("card.A.P1")) && dim.contains(area("card.A.I1")), "the rows dimmed under it: " + dim.toString());

        beginTest("One at a time: VA 2's full view closes VA 1's, inside the lane");
        expect(openFull(panel, "card.A.G2"), "VA 2's full view");
        expect(area("card.A.G1.opened").isEmpty(), "VA 1's closed");
        const auto second = area("card.A.G2.opened");
        expect(second.getX() >= 48 && second.getRight() <= 888, "inside the lane's card edge (0.25.0: 888): " + second.toString());
        // 0.11.0 (WP34 bundle 2): Combine and Amount are on the combine block, so VA 2 has VA 1's 14
        expectEquals(second.getWidth(), opened.getWidth(), "the same rule: VA 2's 14 places as VA 1's");
        expect(lineOf(map, "card.A.G2.opened").contains(juce::String(across) + " across"), lineOf(map, "card.A.G2.opened"));

        beginTest("Closed by its ×");
        expect(panel.clickForMcp("card.A.G2.opened.close").startsWith("Clicked"));
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "closed by ×");

        beginTest("Escape: the knob's box first, then the full view");
        expect(openFull(panel, "card.A.G1"), "VA 1's full view again");
        expect(panel.clickForMcp("card.A.G1.opened.knob.1.name").startsWith("Clicked"), "a knob's box opened");
        panel.frameNow();
        expect(rack.box().isOpen(), "the box open");
        expect(o.editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape taken");
        expect(! rack.box().isOpen() && rack.unfolded().source() != nullptr, "the box closed, the full view stays");
        expect(o.editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape taken again");
        expect(rack.unfolded().source() == nullptr, "the full view closed by Escape");

        beginTest("A press outside it closes it");
        expect(openFull(panel, "card.A.G1"), "VA 1's full view again");
        rack.clickedOn(&rack.row(1));
        expect(rack.unfolded().source() == nullptr, "closed by a press on the Filters lane");

        beginTest("Raised (q12 A): the menus' ground, a light line inside and a dark one outside (Fresh)");
        board.setSkin(0, true);
        expect(openFull(panel, "card.A.G1"), "VA 1's full view again");
        {
            const auto shot = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto at = area("card.A.G1.opened");
            const auto outer = shot.getPixelAt(at.getX(), at.getY() + 60), inner = shot.getPixelAt(at.getX() + 1, at.getY() + 60);
            const auto fill = shot.getPixelAt(at.getX() + 4, at.getY() + 80); // WP40: the card 97 high
            // 0.13.0 (D560): the dark look's own neutrals (Skin.cpp derives them from the designer's)
            expect(near(outer, juce::Colour(0xff0b0f12)), "the outer line #0b0f12: " + hex(outer));
            expect(near(inner, juce::Colour(0xff9aabb6)), "the inner line #9aabb6: " + hex(inner));
            expect(near(fill, juce::Colour(0xff2a343b), 4), "the fill #2a343b: " + hex(fill));
        }
        rack.closeAll();
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());

        beginTest("An effect near the edge with the Pinned strip open: ends at 1260, above the hint line");
        if (! synth.getViewState().macrosOpen)
            (void) panel.clickForMcp("pinned");
        panel.frameNow();
        expectEquals(panel.designHeight(), 994, "994 with Controls, Editor and Keys (0.25.1, the pinned row 76 high)");
        // the master's lane (266 for cards beside its "+") holds Delay and Reverb at one knob only with one of them folded
        // by the lane: Reverb unfolded first by its bigger arrow (Delay folds), then opened by it
        if (lineOf(map, "card.M.F2").contains("(folded"))
        {
            expect(panel.clickForMcp("card.M.F2.grow").startsWith("Clicked"), "Reverb unfolded");
            panel.frameNow();
        }
        expect(lineOf(map, "card.M.F2").contains("(normal"), "Reverb a normal card: " + lineOf(map, "card.M.F2"));
        expect(panel.clickForMcp("card.M.F2.grow").startsWith("Clicked"), "Reverb's bigger arrow");
        panel.frameNow();
        expect(rack.unfolded().source() != nullptr, "Reverb opened");
        const auto reverb = area("card.M.F2.opened");
        expectEquals(reverb.getRight(), 1254, "moved left to end at 1254 (0.25.0)");
        // 0.32.0 (D647): the full view's plate above the hint line (its component's last 12, room for its shadow, are
        // not drawn on)
        const int plateBottom = reverb.getY() + juce::roundToInt(rack.unfolded().cardHeight());
        expect(plateBottom <= hintTop(panel), "above the hint line: " + reverb.toString() + ", the plate to " + juce::String(plateBottom) + " against " + juce::String(hintTop(panel)));
        rack.closeAll();
        (void) panel.clickForMcp("pinned");
        panel.frameNow();
    }
};

static LayoutOpenedTests layoutOpenedTests;

class LayoutEnvelopeCardsTests final : public juce::UnitTest
{
public:
    LayoutEnvelopeCardsTests() : juce::UnitTest("Layout (0.11.0): Amp EG and EG", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        typical(*o.synth);
        panel.frameNow();
        const auto area = [&](const juce::String& part) { return areaOf(board, part); };
        const auto part = pv::Part::a;

        beginTest("Amp EG shut: Attack, Decay, Sustain, Release of Env 1; no power dot, no x");
        const juce::StringArray adsr { "attack", "decay", "sustain", "release" };
        for (int k = 0; k < 4; ++k)
            expectEquals(parameterOf(board, "card.A.AMPEG.knob." + juce::String(k + 1)), pv::envelopeParameterId(part, 1, adsr[k].toRawUTF8()), "Amp EG knob " + juce::String(k + 1));
        expect(map.find("card.A.AMPEG.lamp") == nullptr && map.find("card.A.AMPEG.clear") == nullptr, "no power dot, no x");
        expect(lineOf(map, "card.A.AMPEG").contains("13 hidden"), lineOf(map, "card.A.AMPEG"));

        // WP36: 84 + 54 x 9 + 14 = 584 (was 566), from 1260 - 584 = 676
        // WP40: 80 + 54 x 9 + 21 = 587, from the card's right, 1250 - 587 = 663; 0.25.0 (D604): 1246 - 587 = 659
        // 0.32.0 (D647): Amp EG's › opens its full view at once (its lane cannot widen it): Loop and One Shot in its head
        // line, its 15 knobs in two rows of 8 and 7 after the picture, 80 + 54 x 8 + 66 + 12 = 590 by 208 (97 + 76 + 8 and
        // the head's 27), grown left to end at its card's 1246: 656
        // 0.33.0 (D661): the full view is the big screen, 1040 by 316 from the cards' left (206): the picture 592 by 250 with
        // its handles at the left, the knobs at the right in two rows 96 apart, columns 64 apart; the three Curve knobs left
        // it (the picture's bend handles set them)
        beginTest("Amp EG's big screen: Loop and One Shot in its head, 12 knobs in two rows of 6, 1040 by 316 at 206, 283");
        expect(panel.clickForMcp("card.A.AMPEG.grow").startsWith("Clicked"));
        panel.frameNow();
        const auto amp = area("card.A.AMPEG.opened");
        expectEquals(amp.getX(), 206, "from the cards' left");
        expectEquals(amp.getY(), 283, "on the card's top");
        expectEquals(amp.getWidth(), 1040, "the big screen's 1040");
        expectEquals(juce::roundToInt(rack.unfolded().cardHeight()), 316, "316 high");
        const juce::StringArray ampIds {
            pv::envelopeParameterId(part, 1, "delay"), pv::envelopeParameterId(part, 1, "attack"), pv::envelopeParameterId(part, 1, "hold"),
            pv::envelopeParameterId(part, 1, "decay"), pv::envelopeParameterId(part, 1, "sustain"), pv::envelopeParameterId(part, 1, "release"),
            pv::envelopeParameterId(part, 1, "times"), pv::envelopeParameterId(part, 1, "keyTime"), pv::envelopeParameterId(part, 1, "velocity"),
            pv::mixParameterId(part, "level"), pv::mixParameterId(part, "pan"), pv::mixParameterId(part, "transpose") };
        for (int k = 0; k < ampIds.size(); ++k)
            expectEquals(parameterOf(board, "card.A.AMPEG.opened.knob." + juce::String(k + 1)), ampIds[k], "Amp EG's place " + juce::String(k + 1));
        expect(map.find("card.A.AMPEG.opened.knob.13") == nullptr, "twelve knobs, no more");
        expect(! area("card.A.AMPEG.opened.head.Loop").isEmpty() && ! area("card.A.AMPEG.opened.head.OneShot").isEmpty(), "Loop and One Shot in the head line");
        expect(rack.unfolded().headWords().joinIntoString(", ").contains("Loop: ") && rack.unfolded().headWords().joinIntoString(", ").contains("One Shot: "),
               rack.unfolded().headWords().joinIntoString(", "));
        expect(map.find("card.A.AMPEG.opened.picture") != nullptr, "its picture edits");
        const auto seventh = area("card.A.AMPEG.opened.knob.7");
        expectEquals(seventh.getCentreY() - area("card.A.AMPEG.opened.knob.1").getCentreY(), 96, "the second row 96 under the first");
        expectEquals(seventh.getCentreX(), area("card.A.AMPEG.opened.knob.1").getCentreX(), "under the first column");
        expectEquals(area("card.A.AMPEG.opened.knob.2").getCentreX() - area("card.A.AMPEG.opened.knob.1").getCentreX(), 64, "columns 64 apart");
        o.panel->board().rack().closeAll();

        // WP36: 84 + 54 x 14 + 14 = 854 (was 826), from 1260 - 854 = 406
        // WP40: 80 + 54 x 14 + 21 = 857, from 1250 - 857 = 393
        // 0.18.1: EG int third makes 15, past the 14 of a row: two rows of 8 and 7, 80 + 54 x 8 + 21 = 533, from 1250 - 533
        // 0.19.0 (D582): Target fourth makes 16, two rows of 8, the same size; 0.25.0 (D604): from 1246 - 533 = 713
        // 0.32.0 (D647): EG's full view: Target, Loop and One Shot in its head line; its 13 knobs in two rows of 7 and 6,
        // 80 + 54 x 7 + 66 + 12 = 536 by 208, grown left to end at 1246: 710
        // 0.33.0 (D661): EG's big screen, its ten knobs: the stages, then Times, Key Time, Velocity and EG int under them
        beginTest("EG's big screen: Target, Loop and One Shot in its head, 10 knobs with EG int last, 1040 by 316 at 206, 404");
        expect(panel.clickForMcp("card.A.EG.grow").startsWith("Clicked"));
        panel.frameNow();
        const auto eg = area("card.A.EG.opened");
        expectEquals(eg.getX(), 206, "from the cards' left");
        expectEquals(eg.getY(), 404, "on the card's top (0.33.0: 396 + 8)");
        expectEquals(eg.getWidth(), 1040, "the big screen's 1040");
        expectEquals(juce::roundToInt(rack.unfolded().cardHeight()), 316, "316 high");
        const juce::StringArray egFields { "delay", "attack", "hold", "decay", "sustain", "release", "times", "keyTime", "velocity", "EG int" };
        for (int k = 0; k < egFields.size(); ++k)
            expectEquals(parameterOf(board, "card.A.EG.opened.knob." + juce::String(k + 1)),
                         egFields[k] == "EG int" ? pv::voiceParameterId(part, "env2ToP1") : pv::envelopeParameterId(part, 2, egFields[k].toRawUTF8()),
                         "EG's place " + juce::String(k + 1));
        expect(map.find("card.A.EG.opened.knob.11") == nullptr, "ten knobs, no more");
        const auto head = rack.unfolded().headWords().joinIntoString(", ");
        expect(head.contains("Target: ") && head.contains("Loop: ") && head.contains("One Shot: "), "its head: " + head);
        expect(! area("card.A.EG.opened.head.Target").isEmpty(), "Target in the head line");
        expect(lineOf(map, "card.A.EG.opened").contains("6 across, 2 rows"), lineOf(map, "card.A.EG.opened"));
        board.rack().closeAll();

        beginTest("read_screen: the Amp env and Filter env lines");
        const auto screen = panel.describeForMcp(true);
        expect(screen.contains("Amp env: Amp EG (Env 1"), "the Amp env line");
        expect(screen.contains("Envelope: EG (Env 2"), "the Envelope line (0.16.1: was Filter env)");
    }
};

static LayoutEnvelopeCardsTests layoutEnvelopeCardsTests;

class LayoutModulationLaneTests final : public juce::UnitTest
{
public:
    LayoutModulationLaneTests() : juce::UnitTest("Layout (0.11.0): the Modulation lane without Env 1 and Env 2", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& map = board.map();
        auto& view = o.synth->getViewState();

        beginTest("No Env 1 or Env 2 chip; asked for, they say where they are");
        expect(map.find("source.env1") == nullptr, "no Env 1 chip");
        expect(map.find("source.env2") == nullptr, "no Env 2 chip");
        const auto answer = panel.clickForMcp("source.env1");
        expect(answer.contains("Env 1 is on the Amp EG card (card.A.AMPEG)"), answer);
        const auto answer2 = panel.clickForMcp("source.env2");
        expect(answer2.contains("Env 2 is on the EG card (card.A.EG)"), answer2);

        beginTest("A new sound chooses the first chip shown");
        view.selectedModulator = "env1";
        o.synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        panel.frameNow();
        expect(view.selectedModulator != "env1" && view.selectedModulator != "env2", "not Env 1: " + view.selectedModulator);
        juce::String first;
        for (const auto& s : coolsynth::panel::sources::all())
            if (first.isEmpty() && shownOn(map.find("source." + s.key), &board))
                first = s.key;
        expectEquals(view.selectedModulator, first, "the first shown");

        beginTest("+ Add modulator lists Env 3 and Global env among the envelopes, not Env 1 or Env 2");
        expect(panel.clickForMcp("source.add").startsWith("Clicked"));
        auto& menu = board.menu();
        expect(menu.showing(), "its menu open");
        bool env1 = false, env2 = false, env3 = false, genv = false;
        for (const auto& r : menu.rows())
        {
            env1 = env1 || r.text == "Env 1";
            env2 = env2 || r.text == "Env 2";
            env3 = env3 || r.text == "Env 3";
            genv = genv || r.text == "Layer env"; // 0.16.1: the designer's name
        }
        expect(! env1 && ! env2, "no Env 1 or Env 2");
        expect(env3 || shownOn(map.find("source.env3"), &board), "Env 3 listed (or shown)");
        expect(genv || shownOn(map.find("source.genv"), &board), "Global env listed (or shown)");
        menu.close(0);
    }
};

static LayoutModulationLaneTests layoutModulationLaneTests;

class LayoutTabRowTests final : public juce::UnitTest
{
public:
    LayoutTabRowTests() : juce::UnitTest("Layout (0.11.0): the tab row's read-outs", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& map = board.map();
        auto& state = o.synth->getValueTreeState();
        const auto part = pv::Part::a;
        const auto area = [&](const juce::String& part) { return areaOf(board, part); };

        // 0.12.0 (WP38, Q5 C): Mode, Voices, Glide and Bend left the tab row for the closed lid's Voices lane
        // (closed.voices.*); 0.25.0 (D604): the bar's left plate holds only the tabs and Copy, Balance, Detune and Spread
        // are the top card's sliders; 0.29.0: Own arp went, each layer's Arp switch is on the Voices lane (closed.voices.arp);
        // 0.31.0 (D640): that switch went, the arp's Layers A, B and A+B beside the Arp lane's switch
        beginTest("No Own arp; the arp's Layers in the Arp lane; Mode, Voices, Glide and Bend on the Voices lane");
        for (const auto* name : { "tab.mode", "tab.voices", "tab.glide", "tab.bend", "tab.other", "tab.ownArp" })
            expect(map.find(name) == nullptr, juce::String(name) + " gone from the tab row");
        if (! o.synth->getViewState().playOpen)
            (void) panel.clickForMcp("view.play");
        panel.frameNow();
        expect(o.synth->getViewState().playOpen, "the Play view shown");
        expect(! area("arp.layers.ab").isEmpty(), "the arp's Layers shown");
        expect(area("lane.arp").contains(area("arp.layers.ab")), "in the Arp lane");
        expect(area("arp.on").getRight() <= area("arp.layers.ab").getX() && area("arp.layers.ab").getRight() <= area("arp.latch").getX(),
               "between Arp's switch and Hold: " + area("arp.layers.ab").toString());
        const auto spread = area("tab.spread");
        expect(! spread.isEmpty() && spread.getBottom() <= coolsynth::panel::PlayStrip::height, "Spread a slider in the top card: " + spread.toString());
        expect(lineOf(map, "closed.voices.mode").startsWith("knob, Layer A Mode = "), lineOf(map, "closed.voices.mode"));
        expect(lineOf(map, "closed.voices.voices").startsWith("knob, Layer A Voices = "), lineOf(map, "closed.voices.voices"));

        beginTest("The Voices lane's knobs set the layer's own settings");
        auto* voices = state.getParameter(pv::playParameterId(part, "voices"));
        expect(voices != nullptr);
        expect(panel.clickForMcp("closed.voices.voices", 0.0).startsWith("Clicked"), "Voices to its least");
        expectWithinAbsoluteError(voices != nullptr ? voices->getValue() : -1.0f, 0.0f, 0.001f, "Voices at its least");
        auto* bend = state.getParameter(pv::playParameterId(part, "bendRange"));
        expect(panel.clickForMcp("closed.voices.bend", 1.0).startsWith("Clicked"), "Bend to its most");
        expectWithinAbsoluteError(bend != nullptr ? bend->getValue() : -1.0f, 1.0f, 0.001f, "Bend at its most");

        beginTest("0.31.0: the Voices lane has no Arp switch; the arp's Layers in the Arp lane set which layers it plays");
        expect(map.find("closed.voices.arp") == nullptr, "closed.voices.arp gone");
        auto* layers = state.getParameter(coolsynth::parameters::ids::arpLayers);
        expect(panel.clickForMcp("arp.layers.a").startsWith("Clicked"));
        expect(layers != nullptr && juce::roundToInt(layers->convertFrom0to1(layers->getValue())) == 0, "Layers A");
        panel.frameNow();
        expect(lineOf(map, "arp.layers.a").contains("lit, the arp plays layer A"), lineOf(map, "arp.layers.a"));
        const auto screen = panel.describeForMcp(true);
        expect(screen.contains("VOICES: ") && ! screen.fromFirstOccurrenceOf("VOICES: ", false, false).upToFirstOccurrenceOf("\n", false, false).contains("Arp"),
               "the Voices line names no Arp");
        expect(panel.clickForMcp("arp.layers.ab").startsWith("Clicked"));
        (void) panel.clickForMcp("view.play");
        panel.frameNow();
    }
};

static LayoutTabRowTests layoutTabRowTests;

class LayoutTypeWalkTests final : public juce::UnitTest
{
public:
    LayoutTypeWalkTests() : juce::UnitTest("Layout (0.11.0): every type opened (the type walk)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& rack = board.rack();
        // the strip open: the lowest place an effect can reach (WP34: 834 against the hint line at 846)
        if (! synth.getViewState().macrosOpen)
            (void) panel.clickForMcp("pinned");
        panel.frameNow();
        const int hint = hintTop(panel);
        struct Walk
        {
            const char* kind;
            int section, slot;
            const char* card;
            int laneEdge;
        };
        // WP36: the left lane's cards end by 914 (was 918); rows of at most 14 (was 15). 0.25.0 (D604): the left lane's
        // cards end by 888, a layer's effects too (Unfolded::setUp), the master's by 1254; rows of at most 13
        const Walk walks[] { { "Source", 0, 0, "card.A.G1", 888 }, { "Filter", 1, 0, "card.A.P1", 888 }, { "Effect", 3, 0, "card.A.I1", 888 },
                             { "Master effect", 3, 11, "card.M.F6", 1254 } };
        for (const auto& w : walks)
        {
            beginTest(juce::String(w.kind) + "s: every type's full view in rows of at most 12, inside its lane, above the hint line");
            layerOf(synth, 0, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
            masterOf(synth, { "", "", "", "", "", "" });
            juce::StringArray lines;
            for (const auto& type : typesOf(synth, w.section, w.slot))
            {
                // the lane full of the type, so the walked card shows few knobs and its bigger arrow: three sources or
                // filters, six effects of the layer or of the master
                const int first = w.section == 3 ? (w.slot >= 6 ? 6 : 0) : 0, count = w.section == 3 ? 6 : 3;
                for (int s = first; s < first + count; ++s)
                    put(synth, 0, w.section, s, type);
                // 0.32.0 (D647): the row laid out as a sound of these loads (no card with a size yet); then the walked
                // card's full view as the player reaches it: Open where it folded, its › until the row cannot widen it
                synth.getViewState().cardSizes.clear();
                synth.getViewState().touchedCards.clear();
                panel.frameNow();
                panel.frameNow();
                const auto name = juce::String(w.card);
                if (! openFull(panel, name))
                {
                    // a card showing every setting it has: its › dimmed, no full view (the direction: the › only on a
                    // card that still hides settings)
                    const auto line = lineOf(board.map(), name);
                    lines.add(type + ": not opened (" + line.fromFirstOccurrenceOf("(", false, false).upToFirstOccurrenceOf(")", false, false) + ")");
                    expect(lineOf(board.map(), name + ".grow").contains("dimmed"), type + ": no full view only where the › is dimmed: " + lineOf(board.map(), name + ".grow"));
                    continue;
                }
                const auto opened = areaOf(board, name + ".opened");
                const auto said = lineOf(board.map(), name + ".opened");
                const int rows = said.fromFirstOccurrenceOf(" across, ", false, false).getIntValue();
                const int across = said.upToFirstOccurrenceOf(" across", false, false).fromLastOccurrenceOf(", ", false, false).getIntValue();
                lines.add(type + ": " + said.fromFirstOccurrenceOf(", ", false, false).upToFirstOccurrenceOf(" (", false, false));
                expect(! opened.isEmpty(), type + " opened");
                expect(rows >= 1 && rows <= 2, type + ": at most two rows: " + said);
                expect(across >= 1 && across <= 12, type + ": at most 12 across (0.32.0: the picture's room taken from the 840; 0.25.0's 13): " + said);
                expect(opened.getRight() <= w.laneEdge && opened.getX() >= 48, type + ": inside its lane's card room: " + opened.toString());
                // 0.32.0 (D647): the full view's plate (its component's last 12 are room for its shadow, not drawn on)
                const int plateBottom = opened.getY() + juce::roundToInt(rack.unfolded().cardHeight());
                expect(plateBottom <= hint, type + ": above the hint line at " + juce::String(hint) + ": " + opened.toString() + ", the plate to " + juce::String(plateBottom));
                rack.closeAll();
            }
            logMessage(juce::String(w.kind) + "s opened: " + lines.joinIntoString("; "));
        }
        (void) panel.clickForMcp("pinned");
        panel.frameNow();
    }
};

static LayoutTypeWalkTests layoutTypeWalkTests;

class LayoutPaintTimeTests final : public juce::UnitTest
{
public:
    LayoutPaintTimeTests() : juce::UnitTest("Layout (0.11.0): a frame's paint, the lid open and closed", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        // each half in a member function with its own editor on the heap (0.11.0 repair: MSVC Debug frames)
        const juce::ScopedJuceInitialiser_GUI gui;
        lidOpen();
        lidClosed();
    }

private:
    /** Supersaw opened on the heap with WP29's typical sound, the lid open on layer A; null without a panel. */
    std::unique_ptr<Opened> openTypical()
    {
        auto o = std::make_unique<Opened>(openLid());
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return nullptr;
        typical(*o->synth);
        o->panel->frameNow();
        return o;
    }

    void lidOpen()
    {
        auto o = openTypical();
        if (o == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        using coolsynth::tests::paintTiming::bestMs;
        using coolsynth::tests::paintTiming::medianMs;

        beginTest("The lid open: the layer tab's kept parts with one knob moving (0.10.2: 1.02 ms)");
        auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.P1.knob.1"));
        expect(knob != nullptr);
        if (knob != nullptr)
        {
            std::vector<coolsynth::panel::Section*> parts { &board.editor(), &rack.row(0), &rack.row(1), &rack.row(2) };
            // the picture's top on a whole pixel of the board at 1.75 (a multiple of 4: 0.33.0's editor starts at 265, on
            // a quarter pixel there), so each section lands where it would on the screen and its kept image is copied,
            // not resampled
            auto editorArea = board.editor().getBounds().getUnion(rack.row(2).getBounds());
            editorArea = editorArea.withTop(editorArea.getY() - editorArea.getY() % 4);
            const auto knobAt = board.getLocalPoint(knob, juce::Point<int>()) - editorArea.getPosition();
            const auto frame = [&](juce::Graphics& g)
            {
                for (auto* s : parts)
                {
                    juce::Graphics::ScopedSaveState keep(g);
                    g.setOrigin(s->getPosition() - editorArea.getPosition());
                    s->paint(g);
                }
                g.setOrigin(knobAt);
                knob->paint(g);
            };
            medianMs(editorArea.getWidth(), editorArea.getHeight(), frame);
            const double openMs = bestMs(editorArea.getWidth(), editorArea.getHeight(), frame);
            logMessage("a frame, the lid open: " + juce::String(openMs, 2) + " ms (0.10.2: 1.02)");
            expect(openMs < 7.5, "the lid open: " + juce::String(openMs, 2) + " ms, over 7.5");
            // with a card opened over the lanes (0.32.0, D647: VA 1's full view)
            expect(openFull(panel, "card.A.G1"), "VA 1's full view");
            auto& opened = rack.unfolded();
            const auto withCard = [&](juce::Graphics& g)
            {
                frame(g);
                juce::Graphics::ScopedSaveState keep(g);
                g.setOrigin(opened.getPosition() - editorArea.getPosition() - knobAt);
                opened.paint(g);
            };
            medianMs(editorArea.getWidth(), editorArea.getHeight(), withCard);
            const double cardMs = bestMs(editorArea.getWidth(), editorArea.getHeight(), withCard);
            logMessage("a frame, the lid open with VA 1 opened: " + juce::String(cardMs, 2) + " ms");
            expect(cardMs < 7.5, "with a card opened: " + juce::String(cardMs, 2) + " ms, over 7.5");
            rack.closeAll();
        }
    }

    void lidClosed()
    {
        auto o = openTypical();
        if (o == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        using coolsynth::tests::paintTiming::bestMs;
        using coolsynth::tests::paintTiming::medianMs;

        // 0.25.0 (D604): the closed lid is the Editor hidden with the Play view and Controls (the pinned row) shown
        beginTest("The lid closed: the Play strip's kept parts with one macro moving (0.10.2: 0.55 ms)");
        (void) panel.clickForMcp("view.editor");
        if (! o->synth->getViewState().playOpen)
            (void) panel.clickForMcp("view.play");
        if (! o->synth->getViewState().macrosOpen)
            (void) panel.clickForMcp("view.controls");
        panel.frameNow();
        expect(! o->synth->getViewState().lidOpen && o->synth->getViewState().playOpen && o->synth->getViewState().macrosShown(), "Editor hidden, Play and Controls shown");
        auto& strip = board.playStrip();
        auto* macro = dynamic_cast<Knob*>(board.map().find("macro.1"));
        if (macro != nullptr)
        {
            const auto at = strip.getLocalPoint(macro, juce::Point<int>());
            const auto frame = [&](juce::Graphics& g)
            {
                strip.paint(g);
                g.setOrigin(at);
                macro->paint(g);
            };
            medianMs(strip.getWidth(), strip.getHeight(), frame);
            const double closedMs = bestMs(strip.getWidth(), strip.getHeight(), frame);
            logMessage("a frame, the lid closed: " + juce::String(closedMs, 2) + " ms (0.10.2: 0.55)");
            expect(closedMs < 7.5, "the lid closed: " + juce::String(closedMs, 2) + " ms, over 7.5");
        }
    }
};

static LayoutPaintTimeTests layoutPaintTimeTests;

class LayoutIceDefaultTests final : public juce::UnitTest
{
public:
    LayoutIceDefaultTests() : juce::UnitTest("Layout (0.11.0): Ice by default", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The options file: nothing saved opens in Ice; a saved 0 in Fresh, a saved 1 in Ice");
        {
            juce::PropertySet fresh;
            expectEquals(SynthAudioProcessor::panelThemeIn(fresh), 1, "a fresh settings file: Ice");
            juce::PropertySet savedFresh;
            savedFresh.setValue("panel.theme", 0);
            expectEquals(SynthAudioProcessor::panelThemeIn(savedFresh), 0, "a saved Fresh is kept");
            juce::PropertySet savedIce;
            savedIce.setValue("panel.theme", 1);
            expectEquals(SynthAudioProcessor::panelThemeIn(savedIce), 1, "a saved Ice is kept");
        }

        beginTest("Preferences lists Ice first and ticks the look in use; read_screen says it");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        panel.showPreferences();
        panel.frameNow();
        const auto ice = board.map().find("prefs.theme.silver"), freshRow = board.map().find("prefs.theme.graphite");
        expect(ice != nullptr && freshRow != nullptr, "both rows named");
        if (ice != nullptr && freshRow != nullptr)
            expect(board.getLocalArea(ice, ice->getLocalBounds()).getX() < board.getLocalArea(freshRow, freshRow->getLocalBounds()).getX(), "Ice before Fresh");
        expect(panel.clickForMcp("prefs.theme.silver").startsWith("Clicked") && synth.panelTheme() == 1, "Ice chosen: the saved 1");
        panel.frameNow();
        expect(panel.describeForMcp().contains("prefs.theme.silver: button, Ice (chosen)"), "Ice ticked");
        expect(panel.describeForMcp().contains(", ice"), "read_screen: ice");
        expect(panel.clickForMcp("prefs.theme.graphite").startsWith("Clicked") && synth.panelTheme() == 0, "Fresh chosen: the saved 0");
        panel.frameNow();
        expect(panel.describeForMcp().contains("prefs.theme.graphite: button, Fresh (chosen)"), "Fresh ticked");
        expect(panel.describeForMcp().contains(", fresh"), "read_screen: fresh");
    }
};

static LayoutIceDefaultTests layoutIceDefaultTests;

class LayoutSnapshotTests final : public juce::UnitTest
{
public:
    LayoutSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0): the layout", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The layout's pictures, Fresh and Ice, beside the test program");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& rack = board.rack();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::String theme;
        const auto shoot = [&](const juce::String& name, float scale = 1.0f)
        {
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, scale);
            const auto file = folder.getChildFile("panel-layout-" + name + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), name);
        };
        for (int t = 0; t < 2; ++t)
        {
            theme = t == 0 ? juce::String("-fresh") : juce::String(); // 0.11.0: Ice is the default, the plain name
            board.setSkin(t, true);
            synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
            typical(synth);
            shoot("lid-open");
            (void) openFull(panel, "card.A.G1"); // 0.32.0 (D647): VA 1's full view
            shoot("source-opened");
            shoot("source-opened-125", 1.25f);
            shoot("source-opened-150", 1.5f);
            rack.closeAll();
            (void) panel.clickForMcp("card.A.AMPEG.grow");
            shoot("ampeg-opened");
            rack.closeAll();
            (void) panel.clickForMcp("card.A.EG.grow");
            shoot("eg-opened");
            rack.closeAll();
            (void) panel.clickForMcp("card.A.P1.knob.1.name");
            shoot("knob-box-raised");
            rack.closeAll();
            (void) panel.clickForMcp("add.A.sources");
            shoot("menu-raised");
            board.menu().close(0);
            // the tab row at its longest values: panel-layout-tabrow-longest, in LayoutChainFixesTests (0.11.0 b2)
            synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
            worst(synth);
            shoot("worst");
            (void) panel.clickForMcp("pinned");
            // the worst's six master effects are all folded by the lane (WP39): the typical's Reverb, unfolded by its
            // bigger arrow first where the lane folded it, then opened by it
            typical(synth);
            for (int i = 0; i < 2 && rack.unfolded().source() == nullptr; ++i)
            {
                (void) panel.clickForMcp("card.M.F2.grow");
                panel.frameNow();
            }
            shoot("effect-opened-edge");
            rack.closeAll();
            (void) panel.clickForMcp("pinned");
            // 0.25.0 (D604): the closed lid's picture is the Editor hidden with the Play view's lanes
            (void) panel.clickForMcp("view.editor");
            if (! synth.getViewState().playOpen)
                (void) panel.clickForMcp("view.play");
            shoot("lid-closed");
            (void) panel.clickForMcp("view.play");
            (void) panel.clickForMcp("view.editor");
            (void) panel.clickForMcp("tab.layerA");
        }
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static LayoutSnapshotTests layoutSnapshotTests;
