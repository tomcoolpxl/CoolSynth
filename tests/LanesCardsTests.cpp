// The lanes and cards of 0.10.0 (WP29 bundle 3, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md):
// loaded modules only, packed left in lanes 122 high; Amp and Voices in the right-hand column; the effects lane across
// the width with the master effects after their upright sub-label; cards 84 + 52 per knob; the "+" tiles and their type
// menus; × as Clear; a drag by the head that swaps two slots; "Keep this size"; the effects' shrink rule; every factory
// sound laid out. Read through the map and the MCP's calls, as an agent reads the panel. Groups "Lanes and cards
// (0.10.0): ...". The processors and editors live on the heap (MSVC Debug frames).
// 0.11.0 (WP34, bundle 1): the Sources and Filters cards end by 918 (room 878); the right-hand column's Amp EG and EG
// cards at 954, 306 wide with their side tab, to 1260 (the Notes card gone); the Modulation lane under the Filters, the
// effects lane last (cards at 648); a card that hides settings is 14 wider for its side tab; "N more" became "N hidden".
// 0.11.1 (WP36): cards 84 + 54 per knob; the Sources and Filters cards end by 914 (room 870); Amp EG and EG at 946, 314
// wide with their side tab, to 1260.
// 0.12.0 (WP39): every filled card not folded has its 14-wide side column, whether it hides settings or not; "very
// narrow" is "folded" ("folded by the lane" when the effects' rule did it), with no small knobs; a card's line starts
// with its size, "normal" where it said "open".

#include <cmath>
#include <functional>
#include <map>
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
#include "ui/controls/Knob.h"

namespace
{
    using coolsynth::controls::Knob;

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

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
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

    void masterOf(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, 6 + i, effects[i]);
    }

    /** The drawing's typical sound (WP29): A two VAs, a Ladder, LoFi and Reverb; B a VA, an SVF, Chorus; the master's
        Delay and Reverb. */
    void typical(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        masterOf(synth, { "Delay", "Reverb", "", "", "", "" });
    }

    juce::String typeOf(SynthAudioProcessor& synth, const juce::String& typeId)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            return choice->getCurrentChoiceName();
        return {};
    }

    /** The cards' names of a layer's tab, in the rows' order. 0.11.0 (WP34): Amp EG (card.X.AMPEG) and EG for Amp and
        Notes. */
    juce::StringArray cardNames(const juce::String& l)
    {
        juce::StringArray out;
        for (const char* code : { "G1", "G2", "G3", "AMPEG", "P1", "P2", "P3", "EG", "I1", "I2", "I3", "I4", "I5", "I6" })
            out.add("card." + l + "." + code);
        for (int i = 1; i <= 6; ++i)
            out.add("card.M.F" + juce::String(i));
        return out;
    }

    /** The host's parameters as the host sees them: their IDs and names in order. */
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

class LanesPackedTests final : public juce::UnitTest
{
public:
    LanesPackedTests() : juce::UnitTest("Lanes and cards (0.10.0): the lanes and packed cards", "Interface") {}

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
        const auto area = [&](const juce::String& part)
        {
            auto* c = map.find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
        };

        beginTest("The typical sound: three lanes of 122, 8 apart, from 206; the labels at x 20, the cards from 40");
        typical(synth);
        // 0.32.0 (D647): the rows laid out as a load lays them out (no card with a size yet); Supersaw's sizes, kept since
        // its load, would hold the cards as they were
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
        // 0.11.2 (WP37): the label is the strip joined to the lane, from its left edge (20 since 0.25.0), 22 wide, the lane's height
        expectEquals(area("rack.A.sources").getX(), 20, "the Sources strip at the lane's left, x 20 (0.25.0; was 16)");
        expectEquals(area("rack.A.sources").getWidth(), 22, "22 wide");
        // 0.14.0 (WP40, D566): the designer's lanes, 109 high, under the Pinned bar (shown on a new panel). 0.25.0 (D604):
        // the strip 232, the bar 48, the pinned row 86 (Controls, shown on a new panel; 76 high and 10 of gap), Play hidden:
        // the editor's top 366, the first lane 10 under it (Board::layOut, Rack::measures)
        namespace dh = coolsynth::ui::designHeights;
        namespace tl = coolsynth::panel::topLayout;
        const int editorTop = tl::stripHeight + tl::barHeight + tl::sectionGap + tl::pinnedLaneHeight;
        const int sourcesTop = editorTop + juce::roundToInt(dh::underTabs);                                          // 375
        const int filtersTop = sourcesTop + juce::roundToInt(dh::lane + dh::sourcesToFilters);                       // 493
        const int modulationTop = filtersTop + juce::roundToInt(dh::lane + dh::filtersToModulation);                 // 611
        const int effectsTop = modulationTop + juce::roundToInt(dh::modulationLane + dh::modulationToEffects);       // 779
        // 0.33.0 (D651): the strip's foot at 265, the lanes 113 high with their cards 8 in, the modulation lane 161
        juce::ignoreUnused(filtersTop, modulationTop, effectsTop);
        expectEquals(sourcesTop, 361, "the first lane at 361 (0.33.0, the navigation row gone; 375 in 0.25.1)");
        expectEquals(area("rack.A.sources").getY(), sourcesTop, "from the lane's top (WP40: under the Pinned bar)");
        expectEquals(area("rack.A.sources").getHeight(), 113, "the lane's height (0.33.0; WP40's 109)");
        expectEquals(area("rack.A.filters").getX(), 20, "the Filters strip at x 20");
        expectEquals(area("rack.A.filters").getY(), sourcesTop + 121, "the next lane 121 lower (113 and 8)");
        expectEquals(area("rack.A.effects").getX(), 20, "the effects strip at x 20");
        // 0.11.0 (WP34, q4 C): the Modulation lane 9 under the Filters, the effects lane 10 under it (0.15.0)
        expectEquals(area("source.add").getY(), sourcesTop + 121 + 113 + 10 + 7, "the Modulation lane's tiles 7 under its top, 10 under the Filters lane");
        expectEquals(area("rack.A.effects").getY(), sourcesTop + 121 + 113 + 10 + 161 + 10, "the effects 10 under the Modulation lane's 161");
        // 0.25.0 (D604): Controls, Editor and Keys shown, Play hidden: 280 + 86 + 522 + 13 + 26 + 69
        expectEquals(panel.designHeight(), 994, "the default views: 994 (0.25.1; was 950 with the Pinned bar)");

        beginTest("Only loaded modules, packed left: the empty slots are not drawn, the cards 8 apart from x 40");
        expect(area("card.A.G3").isEmpty(), "the empty G3 not drawn");
        expect(area("card.A.P2").isEmpty() && area("card.A.P3").isEmpty(), "nor P2 and P3");
        expect(area("card.A.I3").isEmpty() && area("card.M.F3").isEmpty(), "nor I3 and F3");
        const auto g1 = area("card.A.G1"), g2 = area("card.A.G2"), p1 = area("card.A.P1");
        expectEquals(g1.getX(), 48, "G1 at the label's right + 6 (WP40; 0.25.0: 48)");
        expectEquals(g1.getY(), sourcesTop + 8, "the cards 8 under the lane's top (0.33.0)");
        // 0.11.0 (WP34): the room 878 (WP36: 870), each card keeping 14 for its side tab
        // 0.11.0 (WP34 bundle 2): the combine block between them, 5 + 44 + 3: five knobs each (WP36: 836 of 870)
        // 0.25.0 (D604, as the designer drew it): the room 840, his row 2 x 371 + 72 + 28 = 842 with the sources' "+" 2 into
        // the lane's margin (his CSS): five knobs each
        // 0.32.0 (D647): the load's layout gives the same: both at four (2 x 317 + 6), then from the left a knob more each
        // while there is room, 2 x 371 + 6 = 748 of the 840 less the "+" (26) and the combine block (66)
        expectEquals(g1.getWidth(), 80 + 54 * 5 + 21, "two VAs in 840 with the combine block: five knobs each and the side column (0.25.0, as drawn)");
        expectEquals(g2.getX(), g1.getRight() + 6 + 60 + 6, "G2 after G1's combine block (WP40: 6, 60, 6)");
        expectEquals(g2.getWidth(), g1.getWidth(), "every card of a row the same knobs");
        expectEquals(p1.getX(), 48, "P1 at 48 (0.25.0)");
        expectEquals(p1.getY(), sourcesTop + 121 + 8, "on the Filters lane, 8 in (0.33.0)");
        // 0.11.0 (WP34 bundle 2): the Env knob is a place on P1's card; WP39: its side column's 14 also when it hides nothing
        expectEquals(p1.getWidth(), 80 + 54 * 9 + 21, "the Ladder alone: all its eight settings and Env, and its side column (WP40)");

        beginTest("The \"+\" at each row's end: 22 wide, dashed, 6 after the last card (WP40)");
        const auto addSources = area("add.A.sources"), addFilters = area("add.A.filters");
        expectEquals(addSources.getX(), g2.getRight() + 6, "add.A.sources after G2");
        expectEquals(addSources.getWidth(), 22, "22 wide");
        expectEquals(addSources.getY(), sourcesTop + 8, "on the card's top");
        expectEquals(addSources.getHeight(), 97, "as high as a card");
        expectEquals(addFilters.getX(), p1.getRight() + 6, "add.A.filters after P1");
        expect(lineOf(map, "add.A.sources").isNotEmpty(), "read_screen reads it");

        // 0.11.0 (WP34, q4 C, q6 A): Amp EG and EG in the right-hand column at its x + 4 + 16 + 4, four knobs and the side
        // tab, to 1260; the Notes card gone. WP36: the column 342 at 922, the cards at 946, 84 + 54 x 4 + 14 = 314
        beginTest("Amp EG and EG in the right-hand column at x 930, 316 wide, their knob lines the Sources' and Filters' (0.25.0)");
        const auto amp = area("card.A.AMPEG"), eg = area("card.A.EG");
        expectEquals(amp.getX(), 930, "the Amp EG card at 902 + 22 + 6");
        expectEquals(amp.getWidth(), 316, "the designer's 316");
        expectEquals(amp.getRight(), 1246, "to 1246");
        expectEquals(amp.getY(), g1.getY(), "on the Sources' top");
        expectEquals(eg.getX(), 930, "the EG card under it");
        expectEquals(eg.getWidth(), 316, "the designer's 316");
        expectEquals(eg.getY(), p1.getY(), "on the Filters' top");
        expect(map.find("card.A.NOTES") == nullptr, "no Notes card");
        const auto knobAt = [&](const juce::String& part)
        {
            auto* k = dynamic_cast<Knob*>(map.find(part));
            return shownOn(k, &board) ? board.getLocalPoint(k, k->centre()) : juce::Point<float>(-1000.0f, -1000.0f);
        };
        expectWithinAbsoluteError(knobAt("card.A.AMPEG.knob.1").y, knobAt("card.A.G1.knob.1").y, 0.01f, "Amp EG's knob line is the Sources'");
        expectWithinAbsoluteError(knobAt("card.A.EG.knob.1").y, knobAt("card.A.P1.knob.1").y, 0.01f, "EG's knob line is the Filters'");

        beginTest("The effects lane across the width: the layer's effects, their \"+\", Master effects, the master's, their \"+\"");
        const auto i1 = area("card.A.I1"), i2 = area("card.A.I2"), f1 = area("card.M.F1"), f2 = area("card.M.F2");
        const auto addEffects = area("add.A.effects"), addMaster = area("add.master");
        // 0.11.0 (WP34): a card hiding settings is 14 wider for its side tab; its knobs are the width less 84 and the tab
        // (WP36: 54 a knob). WP39: every normal card has its side column's 14
        const auto knobsOf = [&](const juce::String& part)
        {
            const int w = area(part).getWidth() - 80 - 21; // WP40: 80 + 54 a knob + 21
            return w % 54 == 0 ? w / 54 : -1;
        };
        expectEquals(i1.getX(), 48, "I1 at 48 (0.25.0)");
        expectEquals(i1.getY(), sourcesTop + 121 + 113 + 10 + 161 + 10 + 7, "7 under the effects lane's top (0.33.0)");
        // two plus two: three knobs each at the even share, then the room left to the cards with most hidden (D506)
        expect(knobsOf("card.A.I1") >= 3, "two plus two: three knobs or more, the screen kept: " + juce::String(i1.getWidth()));
        expectEquals(i2.getX(), i1.getRight() + 6, "I2 after I1");
        expectEquals(addEffects.getX(), i2.getRight() + 6, "the layer's \"+\" after I2");
        expectEquals(addEffects.getWidth(), 22, "22 wide (WP40)");
        // 0.12.0 (WP38, Q7 B): the master's effects in a lane of their own under Filter env, from 946; each lane fitted
        // in its own width (two master effects: one card with a knob and one folded by the lane, PickedChangesTests)
        expectEquals(f1.getX(), 930, "F1 at the master lane's 930 (0.25.0)");
        expect(addEffects.getRight() <= 888, "the layer's \"+\" inside the layer's lane");

        expectEquals(f2.getX(), f1.getRight() + 6, "F2 after F1");
        expectEquals(addMaster.getX(), f2.getRight() + 6, "the master's \"+\" after F2");
        expect(addMaster.getRight() <= 1254, "inside the lane");

        beginTest("Every card's first four knobs at x 104.75 + 54k (Amp EG and EG 94.75) and y 36.3 in the card (WP40)");
        for (const auto& part : cardNames("A"))
        {
            const auto card = area(part);
            if (card.isEmpty())
                continue;
            // 0.12.0 (WP38, Q7 B): the master's two effects in their own lane (314) are one card with a knob and one folded
            // by the lane (58, WP39: no knob on it): the normal cards' knobs here
            if (card.getWidth() == 58)
                continue;
            for (int k = 1; k <= 4; ++k)
            {
                auto* knob = dynamic_cast<Knob*>(map.find(part + ".knob." + juce::String(k)));
                if (! shownOn(knob, &board))
                    continue;
                auto c = board.getLocalPoint(knob, knob->centre());
                const float first = part.endsWith(".AMPEG") || part.endsWith(".EG") ? 94.75f : 104.75f;
                // 0.19.0 (D582): the EG card's Target, an upright switch, the pill and its words centred 5 right of the place
                const bool upright = knob->pill && knob->pillOptions.size() > 2 && knob->placement.has_value();
                if (upright)
                    c.x = board.getLocalPoint(knob, juce::Point<float>((knob->placement->track.getX() + knob->pillWordsArea().getRight()) * 0.5f, 0.0f)).x - 5.0f;
                expectWithinAbsoluteError(c.x - static_cast<float>(card.getX()), first + 54.0f * static_cast<float>(k - 1), 0.51f, part + ".knob." + juce::String(k) + " x");
                expectWithinAbsoluteError(c.y - static_cast<float>(card.getY()), 36.3f, 0.51f, part + ".knob." + juce::String(k) + " y");
            }
        }

        beginTest("No slot tag in a card's head (G1, P2 gone, WP29); the power dot keeps its name .lamp");
        {
            std::vector<coolsynth::kit::DrawnPart> drawn;
            for (int r = 0; r < 3; ++r)
            {
                auto& row = board.rack().row(r);
                juce::Image image(juce::Image::ARGB, juce::jmax(1, row.getWidth()), juce::jmax(1, row.getHeight()), true);
                coolsynth::kit::listDrawnParts(&drawn);
                {
                    juce::Graphics g(image);
                    row.paintStill(g);
                }
                coolsynth::kit::listDrawnParts(nullptr);
            }
            int tags = 0;
            for (const auto& p : drawn)
                tags += p.kind == "tag" ? 1 : 0;
            expectEquals(tags, 0, "no tag drawn on the lanes");
        }
        expect(map.find("card.A.G1.lamp") != nullptr, "the power dot keeps its name .lamp");
    }
};

static LanesPackedTests lanesPackedTests;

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
        auto& board = panel.board();
        auto& map = board.map();
        const auto area = [&](const juce::String& part)
        {
            auto* c = map.find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
        };

        beginTest("A \"+\" opens today's type menu at the \"+\", no Off in it; a type picked fills the row's first empty slot, one undo step");
        layerOf(synth, 0, { "VA", "", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        masterOf(synth, { "Delay", "", "", "", "", "" });
        panel.frameNow();
        const auto tile = area("add.A.sources");
        expect(! tile.isEmpty(), "add.A.sources shown");
        expect(panel.clickForMcp("add.A.sources").startsWith("Clicked"), "clicked");
        auto& menu = board.menu();
        expect(menu.showing(), "its menu open");
        expectEquals(menu.spec().mapName, juce::String("add.A.sources.menu"), "named for the MCP");
        bool off = false, wavetable = false;
        for (const auto& r : menu.rows())
        {
            off = off || r.text == "Off";
            wavetable = wavetable || r.text == "Wavetable";
        }
        expect(! off, "no Off in a \"+\" menu");
        expect(wavetable, "the sources' types");
        const auto plate = menu.plateArea();
        expect(plate.getRight() > static_cast<float>(tile.getX()) - 1.0f && plate.getX() < static_cast<float>(tile.getRight()) + 1.0f
                   && (plate.getY() >= static_cast<float>(tile.getBottom()) - 1.0f || plate.getBottom() <= static_cast<float>(tile.getY()) + 1.0f),
               "at the \"+\": " + plate.toString() + " by " + tile.toString());
        expect(panel.clickForMcp("add.A.sources.menu.Wavetable").startsWith("Clicked"), "Wavetable picked");
        panel.frameNow();
        expectEquals(typeOf(synth, "pA.g2.type"), juce::String("Wavetable"), "into G2, the first empty slot");
        expect(synth.undo(), "one undo step");
        expectEquals(typeOf(synth, "pA.g2.type"), juce::String("Off"), "G2 empty again");
        // a choice by name, as the card's type takes one
        expect(panel.clickForMcp("add.A.filters", std::nullopt, "SVF").startsWith("Clicked"));
        expectEquals(typeOf(synth, "pA.p2.type"), juce::String("SVF"), "P2 the SVF");
        expect(panel.clickForMcp("add.A.effects", std::nullopt, "Chorus").startsWith("Clicked"));
        expectEquals(typeOf(synth, "pA.i2.type"), juce::String("Chorus"), "I2 the Chorus");
        expect(panel.clickForMcp("add.master", std::nullopt, "Room").startsWith("Clicked"));
        expectEquals(typeOf(synth, "f2.type"), juce::String("Room"), "F2 the Room");
        panel.frameNow();
        juce::String error;
        expect(panel.pictureForMcp("add.A.sources", 1.0f, error).isValid(), "pictured: " + error);
        expect(panel.pictureForMcp("add.master", 1.0f, error).isValid(), "pictured: " + error);

        beginTest("× on a card's head is Clear, one undo step");
        expect(map.find("card.A.P2.clear") != nullptr, "card.A.P2.clear by name");
        expect(lineOf(map, "card.A.P2.clear").isNotEmpty(), "read: " + lineOf(map, "card.A.P2.clear"));
        expect(panel.pictureForMcp("card.A.P2.clear", 2.0f, error).isValid(), "pictured: " + error);
        expect(panel.clickForMcp("card.A.P2.clear").startsWith("Clicked"));
        expectEquals(typeOf(synth, "pA.p2.type"), juce::String("Off"), "P2 cleared");
        expect(synth.undo(), "one undo step");
        expectEquals(typeOf(synth, "pA.p2.type"), juce::String("SVF"), "the SVF back");

        beginTest("An empty row: one wide \"+ Add …\" tile; an empty layer: \"+ Add a source to start Layer B\"");
        layerOf(synth, 0, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        panel.frameNow();
        expectEquals(area("add.A.filters").getWidth(), 840, "the Filters lane's whole room (0.25.0: 840, 48 to 888)");
        expect(lineOf(map, "add.A.filters").contains("Add a filter or shaper"), lineOf(map, "add.A.filters"));
        // 0.32.0 (D647): an empty layer B is never shown: its button reads "+ Layer B" and a click adds one (Init's,
        // Release0320Tests). The words of an empty layer on the sound's one layer, A, emptied
        synth.getInterfaceModel().clearLayer(1);
        panel.frameNow();
        expect(lineOf(map, "tab.layerB").contains("+ Layer B"), "an empty layer B: " + lineOf(map, "tab.layerB"));
        synth.getInterfaceModel().clearLayer(0);
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(area("add.A.sources").getWidth(), 840, "the Sources lane's whole room (0.25.0: 840, 48 to 888)");
        expect(lineOf(map, "add.A.sources").contains("Add a source to start Layer A"), lineOf(map, "add.A.sources"));
        expect(! area("add.A.effects").isEmpty() && ! area("add.master").isEmpty(), "the effects' two \"+\"");
        expect(panel.clickForMcp("add.A.sources", std::nullopt, "Noise").startsWith("Clicked"));
        expectEquals(typeOf(synth, "pA.g1.type"), juce::String("Noise"), "A's G1");
    }
};

static LanesAddClearTests lanesAddClearTests;

class LanesSwapTests final : public juce::UnitTest
{
public:
    LanesSwapTests() : juce::UnitTest("Lanes and cards (0.10.0): a drag by the head swaps two slots", "Interface") {}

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
        expect(hint.contains("Drop to swap Noise and VA"), "the hint line: " + hint);
        expect(hint.contains("the DAW's lanes and learned controls stay with the place"), "and what stays: " + hint);
        expect(panel.describeForMcp(false).contains("Swap"), "read_screen says the swap");
        expectEquals(typeOf(synth, "pA.g1.type"), juce::String("VA"), "nothing swapped yet");

        beginTest("Let go: the two slots swapped, one undo step; no host parameter's ID, name or order changed");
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

        beginTest("A drop on a card of another row swaps nothing");
        const auto refused = panel.dragForMcp("card.A.G2.drag", "card.A.P1", true);
        expectEquals(typeOf(synth, "pA.g2.type"), juce::String("Noise"), "nothing swapped: " + refused);
    }
};

static LanesSwapTests lanesSwapTests;

class LanesEffectsTests final : public juce::UnitTest
{
public:
    LanesEffectsTests() : juce::UnitTest("Lanes and cards (0.10.0): the effects' shrink rule and Keep this size", "Interface") {}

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
        auto& view = synth.getViewState();
        const auto area = [&](const juce::String& part)
        {
            auto* c = map.find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
        };
        const juce::StringArray effectCards { "card.A.I1", "card.A.I2", "card.A.I3", "card.A.I4", "card.A.I5", "card.A.I6",
                                              "card.M.F1", "card.M.F2", "card.M.F3", "card.M.F4" }; // 0.31.0: four master effects

        // 0.31.0 (D641): ten, four of them master effects, so the row keeps its two lanes (five or six master effects
        // lay it out in halves: Release0310Tests and the page's rows in PanelRackTests)
        beginTest("Ten effects fit: cards lose knobs first, then the least recently touched are folded by the lane");
        layerOf(synth, 0, { "VA", "", "" }, { "Ladder", "", "" }, { "Drive", "LoFi", "Phaser", "Flanger", "Chorus", "Compressor" });
        masterOf(synth, { "Delay", "Reverb", "EQ", "Room", "", "" });
        panel.frameNow(); // the types set are touches; the order below replaces them
        view.touchedCards = { "M.F2", "M.F1", "A.I5", "M.F3", "M.F4", "A.I3", "A.I6", "A.I1", "A.I2", "A.I4", "M.F5", "M.F6" };
        view.pinnedCards.clear();
        view.cardSizes.clear();
        board.rack().row(2).lookAgain();
        panel.frameNow();
        int slim = 0, masterSlim = 0;
        juce::Rectangle<int> last;
        for (const auto& part : effectCards)
        {
            const auto a = area(part);
            expect(! a.isEmpty(), part + " shown");
            // 0.12.0 (WP38, Q7 B): each lane its own: the layer's cards 40 to 910, the master's 946 to 1260
            const bool master = part.startsWith("card.M.");
            // WP40: the layer's cards 44 to 892, the master's 934 to 1258, 6 apart; 0.25.0 (D604): 48 to 888 and 930 to 1254
            expect(a.getX() >= (master ? 930 : 48) && a.getRight() <= (master ? 1254 : 888), part + " inside its lane: " + a.toString());
            if (! last.isEmpty())
                expect(a.getX() >= last.getRight() + 6, part + " 6 or more after the one before");
            last = a;
            // 0.12.0 (WP38): six very narrow master cards do not fit at 58 in the master's 314: they share what is left,
            // (314 - 5 x 8) / 6, 45 each
            // 0.29.0 (D634): folded 68 (was 58); the master's six still share 49
            // 0.31.0: four, beside the master's "+" (22 and its 6): (324 - 28 - 3 x 6) / 4, 69, so 68
            const int slimWidth = master ? juce::jmin(68, (324 - 28 - 3 * 6) / 4) : 68;
            if (master)
                masterSlim += a.getWidth() == slimWidth ? 1 : 0;
            else
                slim += a.getWidth() == slimWidth ? 1 : 0;
            // 0.11.0 (WP34): and 14 for the side tab on a card that hides settings; WP39: the side column's 14 on every
            // card not folded
            const int tab = 21; // WP40: 80 + 54 a knob + 21
            if (a.getWidth() != slimWidth)
                expect((a.getWidth() - 80 - tab) % 54 == 0, part + ": 80 + 54 per knob + 21 for its side column, " + juce::String(a.getWidth()));
        }
        // 0.12.0 (WP38, Q7 B): each lane by the rule in its own width. The layer's six at one knob with the tab are
        // 6 x 152 + 5 x 8 = 952 in its 870: the one touched longest ago in it, Flanger (I4), very narrow,
        // 5 x 152 + 58 + 40 = 858. The master's six do not fit even very narrow (6 x 58 + 40 = 388 of 314): all very narrow
        // (was: four of one knob and eight very narrow in the shared 1220)
        // WP40: the layer's six at one knob are 6 x 155 + 5 x 6 = 960 in its 848; one folded, 863, still too wide; two,
        // I4 and I2 (touched longest ago), 4 x 155 + 2 x 58 + 30 = 766. The master's six share its 324 at 49.
        // 0.25.0 (D604): the same in the layer's 840 (863 still past it, 766 inside). 0.29.0 (D634): folded 68, two
        // folded 4 x 155 + 2 x 68 + 30 = 786, still inside
        // 0.32.0 (D647): a row none of whose cards has a size (as a sound loads) is laid out once, the order touched no
        // part of it (effectsRow::loadLayout): every card at four knobs (or all it has), the last folding from the right
        // while that does not fit, then from the left a knob more each while there is room. Six at four knobs are 6 x 317
        // + 30 in the layer's 840: folded from I6 leftwards, I1 open. The master's four in 324 less its "+" (28): a card at
        // four is 317 already, so all four fold
        expect(slim >= 1 && slim <= 5, "the layer's lane: some folded, not all: " + juce::String(slim));
        {
            bool foldedBefore = false, fromTheRight = true;
            for (const auto* part : { "card.A.I1", "card.A.I2", "card.A.I3", "card.A.I4", "card.A.I5", "card.A.I6" })
            {
                const bool folded = area(part).getWidth() == 68;
                fromTheRight = fromTheRight && (folded || ! foldedBefore);
                foldedBefore = foldedBefore || folded;
            }
            expect(fromTheRight, "the folded cards the last of the lane, folded from the right");
        }
        expectEquals(masterSlim, 4, "the master's four all folded in its 324 (0.31.0: four; six lay the row out in halves)");
        expect(area("card.A.I6").getWidth() == 68, "the lane's last card folded first");
        expect(area("card.A.I1").getWidth() > 68, "the lane's first card open, whatever was touched");
        expect(area("add.A.effects").isEmpty() && ! area("add.master").isEmpty(), "the layer's group full: no \"+\"; the master's with four has its \"+\"");

        // 0.12.0 (WP38): in the layer's lane, where a card opened whole can fit (the master's six stay very narrow)
        beginTest("A click on a folded card unfolds it; loading a sound makes every card normal");
        expect(panel.clickForMcp("card.A.I4").startsWith("Clicked"));
        panel.frameNow();
        expect(area("card.A.I4").getWidth() > 68, "I4 whole now: " + area("card.A.I4").toString());
        view.cardSizes["A.I1"] = 2;
        synth.setCurrentProgram(juce::jmax(0, factorySound("Supersaw")));
        panel.frameNow();
        // 0.32.0 (D647): a load drops every size and lays every row out afresh, storing the sizes it gave (100 + the knobs,
        // 2 folded), so the sizes are not empty after it; the fold set before it is gone
        expect(view.cardSizes.count("A.I1") == 0 || view.cardSizes["A.I1"] != 2, "a sound loaded: I1's fold from before it gone");
        for (const auto& [key, size] : view.cardSizes)
            expect(size == 2 || (size > 100 && size <= 140), "a sound loaded: " + key + " holds a size the load gave: " + juce::String(size));

        beginTest("Keep this size: in the card's head menu, card.*.keep for card.*.pin");
        layerOf(synth, 0, { "VA", "", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        masterOf(synth, { "Delay", "Reverb", "", "", "", "" });
        view.pinnedCards.clear();
        view.cardSizes.clear();
        panel.frameNow();
        expect(map.find("card.M.F1.pin") == nullptr, "no pin");
        expect(map.find("card.M.F1.keep") != nullptr, "card.M.F1.keep by name");
        expect(lineOf(map, "card.M.F1.keep").isNotEmpty(), "read: " + lineOf(map, "card.M.F1.keep"));
        juce::String error;
        expect(panel.pictureForMcp("card.M.F1.keep", 1.0f, error).isValid(), "pictured: " + error);
        expect(panel.clickForMcp("card.M.F1.keep").startsWith("Clicked"));
        expect(view.pinnedCards.count("M.F1") > 0, "kept");
        expect(panel.clickForMcp("card.M.F1.menu").startsWith("Clicked"), "its head menu");
        bool keepRow = false;
        for (const auto& r : board.menu().rows())
            if (r.text == "Keep this size")
                keepRow = r.ticked;
        expect(keepRow, "the menu's Keep this size ticked");
        expect(panel.clickForMcp("card.M.F1.menu.Keep this size").startsWith("Clicked"), "picked again");
        expect(view.pinnedCards.count("M.F1") == 0, "let go");
    }
};

static LanesEffectsTests lanesEffectsTests;

class LanesFactoryTests final : public juce::UnitTest
{
public:
    LanesFactoryTests() : juce::UnitTest("Lanes and cards (0.10.0): every factory sound laid out", "Interface") {}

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
        const auto area = [&](const juce::String& part)
        {
            auto* c = map.find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
        };

        beginTest("Each sound's lanes on layers A and B: nothing overlaps, no name cut; the folded cards listed");
        juce::StringArray narrow;
        int overlaps = 0, cut = 0, misplaced = 0;
        juce::StringArray oldFace; // 0.25.0 (D604): the names lettered in the old 9.5 face, listed for the owner
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            const auto sound = coolsynth::presets::getFactoryPreset(i).name;
            synth.setCurrentProgram(i);
            for (const auto* tab : { "A", "B" })
            {
                expect(panel.clickForMcp(juce::String("tab.layer") + tab).startsWith("Clicked"));
                panel.frameNow();
                std::vector<std::pair<juce::String, juce::Rectangle<int>>> parts;
                for (const auto& part : cardNames(tab))
                    if (const auto a = area(part); ! a.isEmpty())
                        parts.emplace_back(part, a);
                for (const auto* add : { "sources", "filters", "effects" })
                    if (const auto a = area("add." + juce::String(tab) + "." + add); ! a.isEmpty())
                        parts.emplace_back("add." + juce::String(tab) + "." + add, a);
                if (const auto a = area("add.master"); ! a.isEmpty())
                    parts.emplace_back("add.master", a);
                for (std::size_t x = 0; x < parts.size(); ++x)
                {
                    const auto& [part, a] = parts[x];
                    for (std::size_t y = x + 1; y < parts.size(); ++y)
                        if (a.intersects(parts[y].second))
                        {
                            ++overlaps;
                            expect(false, sound + " " + tab + ": " + part + " over " + parts[y].first);
                        }
                    // 0.11.0 (WP34, q4 C): the right-hand column's cards (to 1260 with the tab); the Sources' and Filters'
                    // cards by the left lane's end. WP36: the column's cards at 946 (was 954), the left lane's end 914 (was 918)
                    const bool right = part.endsWith(".AMPEG") || part.endsWith(".EG");
                    const bool effects = part.contains(".I") || part.contains(".M.") || part.endsWith("effects") || part == "add.master";
                    // WP40: the right lane's cards from 934, the effects to 1258, the left lane's cards to 892;
                    // 0.25.0 (D604): from 930, to 1254 and to 888, the left lane's cards from 48
                    // 0.25.0 (D604, the designer's CSS: 842 in his 840): the sources' "+" alone 2 into the lane's margin, to 890
                    const bool sourcesPlus = part == "add.A.sources" || part == "add.B.sources";
                    const int end = right || effects ? 1254 : (sourcesPlus ? 890 : 888);
                    if (a.getX() < (right ? 930 : 48) || a.getRight() > end)
                    {
                        ++misplaced;
                        expect(false, sound + " " + tab + ": " + part + " outside its lane: " + a.toString());
                    }
                    if (part.startsWith("card.") && a.getWidth() == 58)
                        narrow.add(sound + ", layer " + tab + ", " + part.fromFirstOccurrenceOf("card.", false, false) + ", "
                                   + (map.find(part) != nullptr ? map.find(part)->getTitle() : juce::String()));
                    if (! part.startsWith("card."))
                        continue;
                    for (int k = 1; k <= 20; ++k)
                    {
                        auto* knob = dynamic_cast<Knob*>(map.find(part + ".knob." + juce::String(k)));
                        if (! shownOn(knob, &board) || knob->look().size < 30.0f)
                            continue;
                        // an upright switch in a knob's place (the EG card's Target, 0.19.0, D582): the designer's place,
                        // its pill 5 right of the knob's middle, held by EgTargetWheelTests (0.20.0, D588)
                        if (knob->pill)
                            continue;
                        const auto c = board.getLocalPoint(knob, knob->centre());
                        // WP36: the first four at 105 + 54k (was 52k)
                        if (k <= 4 && std::abs(c.x - static_cast<float>(a.getX()) - ((right ? 94.75f : 104.75f) + 54.0f * static_cast<float>(k - 1))) > 0.51f)
                        {
                            ++misplaced;
                            expect(false, sound + " " + tab + ": " + part + ".knob." + juce::String(k) + " off its place");
                        }
                        // WP36: a name within the 54 pitch less 2 (the shortening's threshold, 50 at the 52 pitch)
                        // 0.25.0 (D604): the name as drawn, at Inter 10 or, too wide for it, in the old 9.5 face
                        const auto lettered = knob->lettered.isNotEmpty() ? knob->lettered : knob->name;
                        const auto nameFont = coolsynth::panel::Rack::knobNameFont(lettered);
                        if (nameFont.getHeight() < Knob::nameFont().getHeight() && ! oldFace.contains(lettered))
                            oldFace.add(lettered);
                        if (coolsynth::panel::widthOf(nameFont, lettered) > 52.0f)
                        {
                            ++cut;
                            expect(false, sound + " " + tab + ": " + part + ".knob." + juce::String(k) + " \"" + lettered + "\" "
                                              + juce::String(coolsynth::panel::widthOf(nameFont, lettered), 1) + " wide at the 54 pitch");
                        }
                    }
                }
            }
        }
        logMessage("Factory sounds with a folded card (sound, layer, slot, card): " + juce::String(narrow.size()));
        for (const auto& n : narrow)
            logMessage("  folded: " + n);
        logMessage("Names in the old 9.5 face: " + oldFace.joinIntoString(", "));
        logMessage("overlaps " + juce::String(overlaps) + ", names cut " + juce::String(cut) + ", misplaced " + juce::String(misplaced));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
    }
};

static LanesFactoryTests lanesFactoryTests;

/* 0.10.1 (TODO 66, D506): the effects lane's room left after the even share goes back to the cards as knobs, to the
   card with the most settings hidden first; on every factory sound, layers A and B, no card hides a setting while a
   knob's 54 is left free at the lane's end (WP36: 54 a knob, was 52). */
class LanesLeftoverTests final : public juce::UnitTest
{
public:
    LanesLeftoverTests() : juce::UnitTest("Lanes and cards (0.10.1): the effects lane's room left goes to the cards", "Interface") {}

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
        const auto area = [&](const juce::String& part)
        {
            auto* c = map.find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
        };
        // "(normal, 2 knobs, 3 hidden, ...)": the settings a card hides; a kept or folded card is left as it is.
        // 0.11.0 (WP34): the card's line says "N hidden" where it said "N more"; its width has the side tab's 14, which the
        // knob count below drops by its whole division by 54 (WP36). WP39: "normal" where it said "open"
        const auto hiddenOf = [](const juce::String& words)
        {
            const auto inside = words.fromFirstOccurrenceOf("(", false, false).upToFirstOccurrenceOf(")", false, false);
            if (! inside.startsWith("normal") || inside.contains("size kept"))
                return 0;
            for (const auto& bit : juce::StringArray::fromTokens(inside, ",", {}))
                if (bit.trim().endsWith(" hidden"))
                    return bit.trim().getIntValue();
            return 0;
        };

        beginTest("Every factory sound, layers A and B: no setting hidden while 54 or more is left free in the effects lane");
        int lanes = 0, grown = 0, failed = 0;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            const auto sound = coolsynth::presets::getFactoryPreset(i).name;
            synth.setCurrentProgram(i);
            for (const auto* tab : { "A", "B" })
            {
                expect(panel.clickForMcp(juce::String("tab.layer") + tab).startsWith("Clicked"));
                panel.frameNow();
                // 0.12.0 (WP38, Q7 B): two lanes, each fitted in its own width: the layer's effects and "+" to 910, the
                // master's from 946 to 1260; the room left and the settings hidden counted in each lane
                for (int lane = 0; lane < 2; ++lane)
                {
                    const bool master = lane == 1;
                    int right = master ? 930 : 48, hidden = 0, knobs = 0, cards = 0; // 0.25.0 (D604): the cards from 930 and 48
                    juce::StringArray sizes;
                    for (const auto& part : cardNames(tab))
                    {
                        if (master ? ! part.contains(".M.") : ! part.contains(".I"))
                            continue;
                        const auto a = area(part);
                        if (a.isEmpty())
                            continue;
                        right = juce::jmax(right, a.getRight());
                        const auto words = lineOf(map, part);
                        hidden += hiddenOf(words);
                        ++cards;
                        const bool slim = a.getWidth() <= 58; // five or six very narrow master cards share its 314 (WP38)
                        if (! slim)
                            knobs += (a.getWidth() - 80) / 54;
                        sizes.add(part.fromLastOccurrenceOf(".", false, false) + " " + juce::String(slim ? 0 : (a.getWidth() - 80) / 54)
                                  + "+" + juce::String(hiddenOf(words)));
                    }
                    for (const auto* add : { "add.A.effects", "add.B.effects", "add.master" })
                        if (const auto a = area(add); ! a.isEmpty() && (juce::String(add) == "add.master") == master)
                            right = juce::jmax(right, a.getRight());
                    const int laneEnd = master ? 1254 : 888; // 0.25.0 (D604)
                    const int free = laneEnd - right;
                    const juce::String which = master ? " master" : " layer";
                    ++lanes;
                    grown += knobs > 4 * cards ? 1 : 0;
                    if (cards > 0 && (sound == "Fizz Melody" || (hidden > 0 && free >= 54)))
                        logMessage(sound + " " + tab + which + ": " + sizes.joinIntoString(", ") + " (knobs+hidden), free " + juce::String(free));
                    if (hidden > 0 && free >= 54)
                    {
                        ++failed;
                        expect(false, sound + " " + tab + which + ": " + juce::String(hidden) + " settings hidden with " + juce::String(free) + " px free");
                    }
                    expect(free >= 0, sound + " " + tab + which + ": inside the lane");
                }
            }
        }
        logMessage(juce::String(lanes) + " effects lanes, " + juce::String(grown) + " with cards past four knobs, " + juce::String(failed) + " leaving room unused");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
    }
};

static LanesLeftoverTests lanesLeftoverTests;
