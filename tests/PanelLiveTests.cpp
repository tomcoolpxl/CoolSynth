// The panel's live parts (D375, interface package WP08's second part, docs/design/interface-packages/WP08-live-parts.md):
// the source strip, the modulator row, live dots and the "Out" meter. Group "Panel". The processors and editors live on
// the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <memory>
#include <typeinfo>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/TopLayout.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Skin.h"
#include "ui/kit/TopCard.h"

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::controls::Knob;

    /** A chain chip's width while the links stay 20 (D604, the share over 70), as the designer's page sizes it: his
        rows' column (the chain plate's inside, 12 of padding, less the scope's 180 and the 14 before it) holds the chips
        from the letter's 12 and 4, links of 20; with master effects the bracket's 3 + 9, a link, the columns (a link
        between two) and a link into the scope count in it too; the even share in whole pixels, at most five a row's
        (liveChipShare(5, 0), the full width). 0.32.0 (D647): every tile one width, shared evenly up to the largest
        (PlayStrip::tileLargest, 140; the designer's full width 131 went); the tiles start after the row's letter, now a
        button 20 wide, and 6 (26 from the chain's left, 16 before). */
    float liveChipShare(int longest, int masterColumns)
    {
        const auto plate = coolsynth::panel::topLayout::chainPlate();
        const float column = (plate.getRight() - 12.0f - 180.0f - 14.0f) - (plate.getX() + 12.0f);
        const float n = static_cast<float>(longest), m = static_cast<float>(masterColumns);
        const float tail = masterColumns > 0 ? 3.0f + 9.0f + 20.0f + (m - 1.0f) * 20.0f + 20.0f : 0.0f;
        return std::min(coolsynth::panel::PlayStrip::tileLargest, std::floor((column - 26.0f - (n - 1.0f) * 20.0f - tail) / (n + m)));
    }

    int presetIndex(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** A source chosen as the player does (WP29 bundle 4): its chip clicked where the modulation lane shows one, else
        "+ Add modulator" with its name, which shows its chip and chooses it. */
    juce::String chooseSource(PanelEditor& panel, const juce::String& key)
    {
        if (panel.board().map().find("source." + key) != nullptr)
            return panel.clickForMcp("source." + key);
        const auto* s = coolsynth::panel::sources::find(key);
        return panel.clickForMcp("source.add", std::nullopt, s != nullptr ? s->name : key);
    }

    /** The median of nine paints of `area` of the board, in ms, the software renderer at 175 % (as the other panel tests). */
    double boardPaintMs(juce::Component& board, const juce::RectangleList<int>& area)
    {
        std::vector<double> ms;
        for (int i = 0; i < 9; ++i)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(board.getWidth()) * 1.75f),
                              juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            g.reduceClipRegion(area);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            board.paintEntireComponent(g, false);
            ms.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
        }
        std::sort(ms.begin(), ms.end());
        return ms[ms.size() / 2];
    }

    /** Every slot of layer A filled (as "Panel: the rack, worked" fills them): three sources, three shapers, twelve effects. */
    void fillEverySlot(SynthAudioProcessor& synth)
    {
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();
        const auto fill = [&](int section, int slot, const juce::String& type)
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(model.slotsOf(section, 0)[static_cast<std::size_t>(slot)].typeId));
            if (choice != nullptr)
                model.setSlotType(0, section, slot, choice->choices.indexOf(type));
        };
        const juce::StringArray sources { "Noise", "Modal", "Chip" }, shapers { "Crusher", "Comb", "Drive" };
        const juce::StringArray effects { "Drive", "LoFi", "Phaser", "Flanger", "Chorus", "Compressor", "Pump", "Grain", "Room", "Pitch", "Stutter", "Delay" };
        for (int i = 0; i < 3; ++i)
        {
            fill(0, i, sources[i]);
            fill(1, i, shapers[i]);
        }
        for (int i = 0; i < 12; ++i)
            fill(3, i, effects[i]);
    }

    int chipIndex(const juce::String& key)
    {
        const auto& all = coolsynth::panel::sources::all();
        for (std::size_t i = 0; i < all.size(); ++i)
            if (all[i].key == key)
                return static_cast<int>(i);
        return -1;
    }

    bool shownWithin(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    /** A record made up: every source at a set place, a note sounding (the chips page's moment where it draws one). */
    sv3::LiveFrame madeUpRecord()
    {
        sv3::LiveFrame f {};
        auto& l = f.layers[0];
        const auto set = [&l](sv3::ModSource s, float v) { l.sources[static_cast<std::size_t>(s)] = v; };
        l.voices = 1;
        l.envelopeStage = { 4, 2, 5 };      // Env 1 in its decay, Env 2 in its attack, Env 3 held on its sustain
        l.envelopeLevel = { 0.8f, 0.5f, 0.5f };
        l.lfoPhase = { 0.3f, 0.7f };
        l.globalLfoPhase = { 0.2f, 0.0f };
        l.stepPosition = 5;
        set(sv3::ModSource::lfo1, 0.95f);
        set(sv3::ModSource::glfo2, -0.5f);
        set(sv3::ModSource::chaos, 0.35f);
        set(sv3::ModSource::drift, -0.15f);
        set(sv3::ModSource::velocity, 0.8f);
        set(sv3::ModSource::key, 0.25f);
        set(sv3::ModSource::noteRandom, 0.4f);
        set(sv3::ModSource::wheel, 0.35f);
        set(sv3::ModSource::bend, -0.6f);
        set(sv3::ModSource::expression, 1.0f);
        return f;
    }
}

class PanelLiveTests final : public juce::UnitTest
{
public:
    PanelLiveTests() : juce::UnitTest("Panel: the live parts", "Interface") {}

    void runTest() override
    {
        beginTest("The first measure: three moving parts far apart, repainted as three rectangles and as the one that holds them");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        synth->getViewState().selectedModulator = "env1";
        synth->getViewState().modulatorRowFolded = false;
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        // 0.25.0 (D604): the Editor view (the old lid) may start shown; shown, the cards are there
        if (! synth->getViewState().lidOpen)
            expect(panel->clickForMcp("view.editor").startsWith("Clicked"));
        expect(synth->getViewState().lidOpen, "the Editor view shown");
        firstMeasure(*synth, *panel);

        beginTest("The heights: the strip 10 under the effects, two lines of chips (122), the modulator row 8 under it; each chip in its place, every name fits");
        heights(*synth, *panel);

        beginTest("A chip's used and off look from a sound's routings");
        usedAndOff(*synth, *panel);

        beginTest("A click chooses a source, kept as the folds are; the modulator row's knobs are its settings; it folds");
        chosen(*synth, *panel);

        beginTest("The step sequencer: a step dragged and a step that slides, each one undo step");
        stepped(*synth, *panel);

        beginTest("The marks from a made-up record: where each kind's is, none for a source not used");
        marks(*synth, *panel);

        beginTest("The live dot from a made-up record: a filter under Brightness, a Mix under Space, none where they agree; (D431)");
        liveDots(*synth, *panel);

        beginTest("The meter's cells from a made-up record: up at once, down at its rate, red only with the clip's flag");
        meter(*synth, *panel);

        beginTest("The modulator row folded: a chip clicked unfolds it, the effects keep their place (WP15 E15, in place of D397's swap)");
        foldedClicks(*synth, *panel);

        beginTest("D394: a held key in the panel's orange, the key under the mouse with its foot line; the typing box, a well as wide as its text over the neighbours");
        smallStates(*synth, *panel);

        beginTest("D396: the Matrix's chosen row, a wash and an orange bar; its chosen grid knob, a ring round it (WP16) and its box");
        matrixChosen(*synth, *panel);

        beginTest("A saved sound of another version clicked in the list: its words on the hint line, the sound in work untouched");
        refusedSound(*synth, *panel);

        // WP39: compact went; Fold folds, the strip unfolds (the " · click: ..." ending is gone). 0.25.0 (D604): the
        // smaller arrow went, ".shrink" answers as Fold (under the picture, not drawn on a folded card); one "›" strip
        // 0.29.0 (D634): on the folded card the same button reads "Open ›" and gives the normal card
        beginTest("A card's Fold and its strip say what a click does now: fold, then open");
        {
            auto& map = panel->board().map();
            auto* fold = map.find("card.A.G1.fold");
            auto* grow = map.find("card.A.G1.grow");
            expect(fold != nullptr && grow != nullptr);
            expect(map.find("card.A.G1.shrink") == fold, "the smaller arrow's name answers as Fold");
            if (fold != nullptr && grow != nullptr)
            {
                const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
                // 0.11.0 (WP34 bundle 3): the card by its name, no "G1"
                expect(fold->getHelpText().startsWith("A" + dot) && ! fold->getHelpText().contains(dot + "G1 ") && fold->getHelpText().contains(dot + "Fold"),
                       fold->getHelpText());
                expect(grow->getHelpText().contains(dot + "All settings" + dot), grow->getHelpText());
                expect(panel->clickForMcp("card.A.G1.fold").startsWith("Clicked"));
                panel->frameNow();
                // 0.29.0 (D634): the folded card's button reads "Open ›" and opens it; no strip on a folded card
                expect(fold->isVisible() && fold->getTitle() == "Open" && fold->getHelpText().contains(dot + "Open"),
                       "folded: the button opens it (it folds no further): " + fold->getHelpText());
                expect(! grow->isVisible(), "folded: no strip on the folded card");
                expect(panel->clickForMcp("card.A.G1.fold").startsWith("Clicked"));
                panel->frameNow();
                expect(fold->isVisible() && fold->getHelpText().contains(dot + "Fold") && grow->getHelpText().contains(dot + "All settings" + dot),
                       "normal again: " + fold->getHelpText());
            }
        }

        beginTest("A Matrix row's line and a grid knob's line follow its amount, as its bar does");
        {
            auto& map = panel->board().map();
            auto& routings = synth->getModRoutings();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            expect(panel->clickForMcp("tab.matrix").startsWith("Clicked"));
            for (const bool grid : { false, true })
            {
                expect(panel->clickForMcp(grid ? "matrix.grid" : "matrix.list").startsWith("Clicked"));
                panel->frameNow();
                // Warmth to the Ladder's Cutoff: its amount changed as a drag changes it, without the list made anew
                coolsynth::ui::RoutingRow warmth {};
                for (const auto& r : routings.rows())
                    if (r.layer == 0 && r.kind == coolsynth::ui::RoutingRow::Kind::matrix && r.targetName.endsWith("Cutoff"))
                        warmth = r;
                routings.setAmount(warmth, -0.6f);
                panel->frameNow();
                bool found = false;
                for (const auto& e : map.all())
                {
                    // WP16: the grid's knob says it as every knob of the panel does (its hint, read as the board reads it)
                    auto* knob = grid && e.name.startsWith("matrix.cell.") ? dynamic_cast<coolsynth::controls::Knob*>(e.component) : nullptr;
                    const auto line = knob != nullptr ? knob->hint() : e.component != nullptr ? e.component->getHelpText() : juce::String();
                    if (line.contains(warmth.targetName) && (grid ? knob != nullptr && line.contains("Shift: fine")
                                                                  : line.contains("click: select") && e.name.startsWith("matrix.row.") && ! e.name.contains(".amount")))
                    {
                        found = true;
                        expect(line.contains("-60 %"), juce::String(grid ? "the knob's" : "the row's") + " line: " + line);
                    }
                }
                expect(found, grid ? "the knob" : "the row");
                expect(synth->undo(), "one undo step");
            }
            expect(panel->clickForMcp("matrix.list").startsWith("Clicked"));
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        }

        beginTest("A card's line writes an amount as the Matrix does");
        {
            synth->setCurrentProgram(presetIndex("Supersaw"));
            panel->frameNow();
            auto* cutoff = dynamic_cast<Knob*>(panel->board().map().find("card.A.P2.knob.1"));
            expect(cutoff != nullptr);
            if (cutoff != nullptr)
            {
                const auto line = cutoff->hint();
                expect(line.contains("mod: Warmth " + pv::routingAmountText(-0.35f)) && line.contains("-35 %"), line);
            }
        }

        beginTest("Every name of the strip, the row and the meter inside its section");
        namesInside(*panel);

        beginTest("Pictures: the strip and the row for each kind, folded, every chip with its mark; both themes");
        pictures(*synth, *panel);

        beginTest("The name column of every source inside the modulator row, both themes");
        nameColumns(*synth, *panel);

        beginTest("Supersaw as it loads: its used and unused chips, why each is used, a picture in both themes; the counts over the factory sounds");
        asItLoads(*synth, *panel);

        beginTest("The frame times: at rest, a note held on a sound with three LFOs, every slot filled");
        frameTimes(*synth, *panel);

        synth->getViewState().selectedModulator = "env1";
        synth->getViewState().modulatorRowFolded = false;
        // 0.25.0 (D604): the Editor view left shown, as the start has it (the old lid was closed again here)
        editor.reset();
        juce::ignoreUnused(board);
    }

    void firstMeasure(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        fillEverySlot(synth);
        panel.frameNow();
        const int editorTop = board.rack().editorTop();
        // a chip's mark at the strip's left, a knob's dot at the effects row's far right end, the "Out" meter's cells
        // 0.15.0: the modulation lane's tiles 6 in, the effects lane 158 and 10 under it. 0.25.0 (D604): the editor's top
        // is the foot of the views over it (the Controls view's pinned row), the lanes from 10 under it: the modulation
        // lane at 245, the effects at 413 (Rack::measures); Volume's meter window in the top card's faders plate
        const juce::Rectangle<int> chip { 48, editorTop + 245 + 6, 104, 44 };
        const juce::Rectangle<int> knob { 1201, editorTop + 413 + 16, 50, 50 };
        const auto meterCells = board.getLocalArea(&board.playStrip(), board.playStrip().meterOf(3).area);
        juce::RectangleList<int> three;
        three.add(chip);
        three.add(knob);
        three.add(meterCells);
        const auto joined = three.getBounds();
        boardPaintMs(board, joined); // kept images made at this scale once
        const double threeMs = boardPaintMs(board, three);
        const double joinedMs = boardPaintMs(board, joined);
        board.setShowingForTesting(true);
        double now = 50.0;
        std::vector<double> frames;
        for (int i = 0; i < 31; ++i)
        {
            now += 1.0 / 60.0;
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            board.frame(now);
            frames.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
        }
        board.setShowingForTesting(false);
        std::sort(frames.begin(), frames.end());
        logMessage("the first measure (ms, median of 9, software renderer at 175 %, every slot filled): three parts far apart repainted as three "
                   "rectangles " + juce::String(threeMs, 2) + ", as the one rectangle that holds them (" + joined.toString() + ", as macOS joins them) "
                   + juce::String(joinedMs, 2) + "; a quiet frame's bookkeeping, median of 31, " + juce::String(frames[frames.size() / 2] * 1000.0, 1) + " us");
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    void heights(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& rack = board.rack();
        const auto m = rack.measures();
        // 0.15.0 (the designer's): two lanes of 109 8 apart, the modulation lane 9 under the Filters lane, the effects 10
        // under it. 0.25.0 (D604): no tab row; the first lane 10 under the editor's top (the foot of the views over it)
        // 0.33.0: the lanes taller, their cards centred: Sources and Filters 113, the modulation lane 161 (7 in)
        expectWithinAbsoluteError(m.stripTop, 254.0f, 0.01f, "the modulation lane 10 under the Filters lane (two lanes of 113 from 10), as the lanes (D406; 0.25.1 his 10)");
        expectWithinAbsoluteError(m.modulatorTop, 311.0f, 0.01f, "the settings card under the tiles' 44, 7 in the lane (0.33.0)");
        expectWithinAbsoluteError(m.effectsTop, 425.0f, 0.01f, "the effects lane 10 under the modulation lane's 161");
        expectWithinAbsoluteError(m.laneHeight, 161.0f, 0.01f, "the lane 161 high: 7, the tiles' 44, 6, the card's 96 and 8");
        // 0.25.0 (D604): the start's views, Controls, Editor and Keys shown, Play hidden: 996 (was the open lid's 950)
        auto& view = synth.getViewState();
        if (view.playOpen)
            expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        if (! view.macrosOpen)
            expect(panel.clickForMcp("view.controls").startsWith("Clicked"));
        if (view.keysFolded)
            expect(panel.clickForMcp("view.keys").startsWith("Clicked"));
        panel.frameNow();
        const int whole = 994;
        expectEquals(board.getHeight(), whole, "Controls, Editor and Keys shown (0.25.1)");
        // the editor's top: the bar's foot (279 since 0.25.1) and the pinned row's 10 and 76 (his card)
        const int editorTop = rack.editorTop();
        expectEquals(editorTop, 265 + 86, "the editor's top under the pinned row (0.33.0: the strip's foot at 265)");
        auto& strip = rack.strip();
        expectEquals(strip.chipCount(), 20, "twenty chips, those shown in the lane (0.27.0: the Env follower)");
        int column = 0;
        for (int i = 0; i < strip.chipCount(); ++i)
        {
            if (! strip.shown(i))
                continue;
            auto& chip = strip.chip(i);
            const auto inBoard = board.getLocalArea(&chip, chip.getLocalBounds());
            expectEquals(inBoard.getX(), 98 + 110 * column, "tile " + juce::String(i) + "'s place across (0.15.0: 104 wide, 6 apart; 0.29.0: from 98, after the eye)");
            expectEquals(inBoard.getY(), editorTop + 254 + 7, "chip " + juce::String(i) + "'s line");
            expect(strip.getBounds().contains(inBoard), "inside the strip: " + inBoard.toString());
            ++column;
        }
        // every source's name fits on one line in the narrowest chip, 8 in from each side (the page's own check)
        for (const auto& s : coolsynth::panel::sources::all())
        {
            const auto nameText = coolsynth::panel::sources::lettered(s);
            const float w = coolsynth::panel::widthOf(coolsynth::panel::type::cap(), nameText);
            expect(w <= coolsynth::panel::SourceStrip::chipMin - 16.0f, nameText + " fits the narrowest chip: " + juce::String(w, 1));
        }
        // 0.29.0 (item 11): the card hidden by the Mods eye, only the tile row: the window 102 lower, and back
        expect(panel.clickForMcp("mods.eye").startsWith("Clicked"));
        expect(view.modulatorRowFolded, "hidden");
        expectEquals(board.getHeight(), whole - 102, "hidden, 102 lower");
        expectEquals(rack.modulatorRow().getHeight(), 0, "the card's section 0 high");
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(! view.modulatorRowFolded && board.getHeight() == whole, "shown again");
    }

    void usedAndOff(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& strip = panel.board().rack().strip();
        auto& routings = synth.getModRoutings();
        const auto expectUsedAsRoutings = [&](const juce::String& when)
        {
            for (int i = 0; i < strip.chipCount(); ++i)
            {
                const auto& source = coolsynth::panel::sources::all()[static_cast<std::size_t>(i)];
                bool moves = false;
                for (const auto& row : routings.rows())
                    moves = moves || (row.layer == 0 && row.source == source.id && ! row.stale && row.targetName.isNotEmpty() && row.amount != 0.0f);
                expect(strip.used(i) == moves, when + ": " + source.name + (moves ? " moves something" : " moves nothing"));
            }
        };
        panel.frameNow();
        expectUsedAsRoutings("Supersaw");
        const int chaos = chipIndex("chaos");
        expect(! strip.used(chaos), "Chaos moves nothing in Supersaw");
        // a routing from Chaos: it is used; undone, off again
        const int row = routings.add(0, static_cast<int>(sv3::ModSource::chaos), "pA.g1.p1", 0.4f);
        expect(row >= 0, "a free matrix row");
        panel.frameNow();
        expect(strip.used(chaos), "Chaos used once it moves VA's Shape");
        expect(panel.board().map().find("source.chaos") != nullptr);
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expect(! strip.used(chaos), "off again");
        // a sound with other routings: Juno Pad
        synth.setCurrentProgram(presetIndex("Juno Pad"));
        panel.frameNow();
        expectUsedAsRoutings("Juno Pad");
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    void chosen(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& view = synth.getViewState();
        auto& row = panel.board().rack().modulatorRow();
        const auto boundTo = [&](const juce::String& nameText) -> juce::String
        {
            auto* k = dynamic_cast<Knob*>(map.find(nameText));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };
        expect(chooseSource(panel, "lfo2").startsWith("Clicked"));
        expectEquals(view.selectedModulator, juce::String("lfo2"), "chosen");
        expectEquals(boundTo("modrow.shape"), juce::String("pA.lfo2.shape"));
        expectEquals(boundTo("modrow.rate"), juce::String("pA.lfo2.rate"));
        expectEquals(boundTo("modrow.oneShot"), juce::String("pA.lfo2.oneShot"));
        expect(map.find("modrow.wheelToLfo1") == nullptr, "LFO 2 has no Wheel");
        expectEquals(static_cast<int>(row.knobs().size()), 9, "nine settings");
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 10, "LFO 1's tenth, the wheel");
        expectEquals(boundTo("modrow.wheelToLfo1"), juce::String("pA.voice.wheelToLfo1"));
        expect(chooseSource(panel, "env3").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 14, "an envelope's fourteen");
        expectEquals(boundTo("modrow.times"), juce::String("pA.env3.times"), "Times, the engine part's setting");
        expect(chooseSource(panel, "genv").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 13, "the global envelope's thirteen");
        expectEquals(boundTo("modrow.trigger"), juce::String("pA.genv.trigger"));
        expect(chooseSource(panel, "chaos").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 1, "Chaos's one");
        expect(panel.clickForMcp("source.velocity").startsWith("Clicked"));
        // 0.22.0 (D591): Velocity's fixed amounts as its knobs
        expect(row.knobs().size() == 2 && row.says().contains("Loudness") && row.says().contains("Cutoff"), row.says());
        // a knob of the row turns its setting, one undo step; its name opens the knob's box (0.11.0, WP34: on Env 3, Env 2
        // has no chip now, it is the EG card)
        expect(chooseSource(panel, "env3").startsWith("Clicked"));
        if (auto* attack = dynamic_cast<Knob*>(map.find("modrow.attack")))
        {
            auto* p = attack->parameter();
            const float before = p->getValue();
            attack->setFromOutside(0.25f);
            expectWithinAbsoluteError(p->getValue(), 0.25f, 0.001f, "set");
            expect(synth.undo(), "one undo step");
            expectWithinAbsoluteError(p->getValue(), before, 1.0e-5f);
            expect(panel.clickForMcp("modrow.attack.name").startsWith("Clicked"));
            expect(panel.board().rack().box().isOpen() && panel.board().rack().box().place().setting.id == "pA.env3.attack", "its box");
            panel.board().rack().box().close();
        }
        else
            expect(false, "modrow.attack");
        // kept as the folds are
        juce::PropertiesFile::Options options;
        options.applicationName = "CoolSynthTestView";
        options.filenameSuffix = ".settings";
        options.folderName = "CoolSynthTests";
        juce::PropertiesFile file(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-view-test.settings"), options);
        coolsynth::ui::storeViewState(view, file);
        coolsynth::ui::ViewState back;
        coolsynth::ui::restoreViewState(back, file);
        expectEquals(back.selectedModulator, juce::String("env3"), "the choice comes back with the session");
        file.getFile().deleteFile();
        // read_screen says the chosen one and which are used
        const auto screen = panel.describeForMcp();
        expect(screen.contains("the chosen one Env 3") && screen.contains("used:"), screen.fromFirstOccurrenceOf("Sources of layer", true, false).substring(0, 200));
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked")); // back to a chip Supersaw uses (WP34: Env 1 has none)
    }

    void stepped(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& state = synth.getValueTreeState();
        expect(chooseSource(panel, "step").startsWith("Clicked"));
        auto* bar = dynamic_cast<coolsynth::panel::Settable*>(map.find("modrow.step.3"));
        auto* value = state.getParameter("pA.step.s3");
        auto* slide = state.getParameter("pA.step.slide3");
        expect(bar != nullptr && value != nullptr && slide != nullptr, "step 3's bar");
        if (bar == nullptr || value == nullptr || slide == nullptr)
            return;
        const float before = value->getValue();
        juce::String said;
        expect(bar->setFromOutside(0.75f, said), said);
        expectWithinAbsoluteError(value->convertFrom0to1(value->getValue()), 0.5f, 0.001f, "0.75 of its travel is 0.5");
        expect(synth.undo(), "one undo step");
        expectWithinAbsoluteError(value->getValue(), before, 1.0e-5f);
        // a drag on the bar: up 45 of its 90 is half the travel
        auto* component = map.find("modrow.step.3");
        const juce::Point<float> at { 11.0f, 46.0f };
        auto mouse = [&](juce::Point<float> p, bool dragged)
        {
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent(source, p, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, component, component, now, at, now, 1, dragged);
        };
        component->mouseDown(mouse(at, false));
        for (int i = 1; i <= 9; ++i)
            component->mouseDrag(mouse(at.translated(0.0f, -5.0f * static_cast<float>(i)), true));
        component->mouseUp(mouse(at.translated(0.0f, -45.0f), true));
        expectWithinAbsoluteError(value->getValue(), before + 0.5f, 0.002f, "dragged up half its travel");
        expect(synth.undo(), "the drag is one undo step");
        // a click on its top line: it slides; again: not
        auto* clickable = dynamic_cast<coolsynth::panel::Clickable*>(component);
        const bool slid = slide->getValue() >= 0.5f;
        clickable->click();
        expect((slide->getValue() >= 0.5f) != slid, "slides");
        expect(synth.undo(), "one undo step");
        expect((slide->getValue() >= 0.5f) == slid);
        // the step's picture on its chip has sixteen steps
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked")); // 0.11.0 (WP34): a chip Supersaw shows; Env 1 has none
    }

    void marks(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.rack().strip();
        auto& routings = synth.getModRoutings();
        // every source used, so every mark shows: a routing from each onto VA's Shape, the strip's nineteen less the
        // used ones
        for (const auto& s : coolsynth::panel::sources::all())
            if (! strip.used(chipIndex(s.key)))
                (void) routings.add(0, s.id, "pA.g1.p1", 0.1f);
        panel.frameNow();
        int used = 0;
        for (int i = 0; i < strip.chipCount(); ++i)
            used += strip.used(i) ? 1 : 0;
        expectEquals(used, 20, "every source used (0.27.0: the Env follower the twentieth)");
        board.showLive(madeUpRecord(), 10.0);
        const auto markOf = [&](const juce::String& key) { return strip.markArea(chipIndex(key)); };
        const auto chipOf = [&](const juce::String& key) { return strip.chip(chipIndex(key)).getBounds(); };
        // 0.11.0 (WP34): Env 1 has no chip (its mark is the Amp EG card's screen, "Panel: the envelope marks"); Env 3, held
        // on its sustain at 0.5: inside its chip, under the peak
        if (const auto m = markOf("env3"))
            expect(chipOf("env3").contains(*m) && m->getCentreY() > chipOf("env3").getY() + 6, "Env 3's mark on its sustain: " + m->toString());
        else
            expect(false, "Env 3's mark");
        expect(! markOf("genv").has_value(), "Global Env idle in this record (stage 0): no mark");
        // LFO 1 at 0.3 of its sine: 4 + 0.3 of the picture's width in, near its top (sin 0.6 pi = 0.95)
        if (const auto m = markOf("lfo1"))
        {
            const auto c = chipOf("lfo1");
            // WP29's chip: the shape's box 8 less than the chip, from 4 in; half its 40 high from 5 under the chip's top
            const float x = static_cast<float>(c.getX()) + 7.0f + 4.0f + (static_cast<float>(c.getWidth()) - 14.0f - 8.0f) * 0.3f; // 0.15.0: the tile's picture 7 in
            expectWithinAbsoluteError(static_cast<float>(m->getCentreX()), x, 1.5f, "LFO 1's mark at its phase");
            expectWithinAbsoluteError(static_cast<float>(m->getCentreY()), static_cast<float>(c.getY()) + 5.0f + 0.4f * (20.0f - 14.0f * 0.951f), 1.5f, "on its wave");
        }
        else
            expect(false, "LFO 1's mark");
        // a line at the value now: Velocity 0.8 from the foot, Pitch Bend -0.6 about the middle
        if (const auto m = markOf("velocity"))
            expectWithinAbsoluteError(static_cast<float>(m->getCentreY()), static_cast<float>(chipOf("velocity").getY()) + 5.0f + 0.4f * (34.0f - 28.0f * 0.8f), 1.5f, "Velocity's line");
        else
            expect(false, "Velocity's line");
        if (const auto m = markOf("bend"))
            expectWithinAbsoluteError(static_cast<float>(m->getCentreY()), static_cast<float>(chipOf("bend").getY()) + 5.0f + 0.4f * (20.0f + 14.0f * 0.6f), 1.5f, "Pitch Bend's line");
        else
            expect(false, "Pitch Bend's line");
        expect(markOf("step").has_value(), "the playing step lit");
        // no note: an envelope's mark goes
        auto quiet = madeUpRecord();
        quiet.layers[0].envelopeStage = {};
        board.showLive(quiet, 10.1);
        expect(! markOf("env3").has_value(), "no note sounding: no mark on Env 3");
        // a source not used: no mark
        while (synth.undo())
            ;
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        board.showLive(madeUpRecord(), 10.2);
        expect(! strip.used(chipIndex("env3")) && ! markOf("env3").has_value(), "Env 3 not used: no mark");
    }

    void liveDots(SynthAudioProcessor&, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& map = board.map();
        panel.frameNow();
        // P1, Supersaw's SVF: its Cutoff as the record has it, after Brightness, in its own units
        auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P1.knob.1"));
        // WP39: in the master lane (314) of Supersaw's two effects one is folded by the lane, the other shows one knob:
        // Delay's bigger arrow unfolds it, then opens it with all its settings, until its Mix shows
        // 0.32.0 (D647): the cards laid out once on the load (a card that does not fit folds); Open on a folded card opens
        // it to four knobs, the side column's › widens it or, where the row cannot, opens its full view (its knobs
        // card.M.F1.opened.knob.N, only knobs, the switches in its head): Mix found by its setting, f1.p3, wherever it shows
        Knob* mix = nullptr; // Delay's Mix
        const auto mixShown = [&map, &board]() -> Knob*
        {
            for (const auto* kind : { "card.M.F1.knob.", "card.M.F1.opened.knob." })
                for (int n = 1; n <= 24; ++n)
                    if (auto* k = dynamic_cast<Knob*>(map.find(kind + juce::String(n))); k != nullptr && shownWithin(k, &board) && k->parameter() != nullptr
                                                                                           && k->parameter()->getParameterID() == "f1.p3")
                        return k;
            return nullptr;
        };
        // the first card of the master's lane loads open at the knobs that fit (it folds only if one knob does not), so its
        // Open, which is Fold on a normal card, is clicked only while it is folded
        for (const auto* click : { "", "card.M.F1.open", "card.M.F1.grow", "card.M.F1.grow", "card.M.F1.grow" })
        {
            const juce::String name(click);
            const bool folded = panel.describeForMcp().contains("card, Delay (folded");
            if (name.isNotEmpty() && (! name.endsWith(".open") || folded))
                (void) panel.clickForMcp(name);
            panel.frameNow();
            if ((mix = mixShown()) != nullptr)
                break;
        }
        expect(cutoff != nullptr && mix != nullptr, "P1's Cutoff and F1's Mix");
        if (cutoff == nullptr || mix == nullptr)
            return;
        expect(mix->parameter()->getParameterID() == "f1.p3", mix->parameter()->getParameterID());
        auto* generic = dynamic_cast<pv::GenericSlotParameter*>(cutoff->parameter());
        expect(generic != nullptr);
        if (generic == nullptr)
            return;
        const auto& d = generic->currentDescriptor().params[0];
        auto f = madeUpRecord();
        f.layers[0].slots[3].value[0] = sv3::descriptorToUnits(d, 0.8f); // Brightness opened it to 0.8 of its travel
        f.master[0][2] = juce::jlimit(0.0f, 1.0f, mix->value() + 0.3f);  // Space widened the Mix
        board.showLive(f, 20.0);
        expect(cutoff->liveShown().has_value(), "a dot on the Cutoff");
        if (cutoff->liveShown())
            expectWithinAbsoluteError(*cutoff->liveShown(), 0.8f, 0.001f, "where Brightness puts it");
        expect(mix->liveShown().has_value(), "a dot on the Mix");
        if (mix->liveShown())
            expectWithinAbsoluteError(*mix->liveShown(), juce::jlimit(0.0f, 1.0f, mix->value() + 0.3f), 0.001f, "where Space puts it");
        // the same as the knob's own: gone; no note sounding: no dot on a source's or filter's knob
        f.master[0][2] = mix->value();
        f.layers[0].voices = 0;
        board.showLive(f, 20.1);
        expect(! mix->liveShown().has_value(), "the Mix where its knob is: no dot");
        expect(! cutoff->liveShown().has_value(), "no note: no dot on the Cutoff");
        // less than a pixel of travel apart: none
        f.master[0][2] = mix->value() + 0.005f;
        board.showLive(f, 20.2);
        expect(! mix->liveShown().has_value(), "half a pixel apart: no dot");
        (void) panel.clickForMcp("escape"); // Delay's opened card closed

        // WP39: compact went; covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
        // (D431's compact bar and a very narrow card's small knob are gone: a folded card shows no knobs)
    }

    void meter(SynthAudioProcessor&, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& play = board.playStrip();
        sv3::LiveFrame f {};
        // 0.10.2 (WP32): the straight scale, -60 to 0 dB, -6 dB marked; 0.25.0 (D604): over the designer's window's inside,
        // 87 rows from 0 (its 91 less 2 a side), -6 dB at row 87 x 6 / 60 = 8.7, so 9 (a place: his bars are one colour)
        f.outputPeakLeft = 0.52f; // -5.68 dB: just past -6 dB, row 87 x 5.68 / 60 = 8.24, so 8
        f.outputPeakRight = 0.1f; // -20 dB: row 87 x 20 / 60 = 29
        board.showLive(f, 30.0);
        expectEquals(play.meterOf(3).foot, 87, "the bars' foot: the window's inside, 87");
        expectEquals(play.meterOf(3).fillTop[0], 8, "left at -5.7 dB: filled to row 8, past -6 dB");
        expectEquals(play.meterOf(3).fillTop[1], 29, "right at -20 dB: filled to row 29");
        expectEquals(play.meterOf(3).amberFrom, 9, "-6 dB at row 9");
        expect(! play.meterClipLit(), "no clip: the clip cell dark");
        f.outputClipped = 1;
        board.showLive(f, 30.05);
        expect(play.meterClipLit(), "the clip works: red");
        // silence: it falls 20 dB in 1.7 s, so 10 dB in 0.85 s
        f = {};
        board.showLive(f, 30.05 + 0.85);
        expectWithinAbsoluteError(play.meterOf(3).levelDb[0], -15.7f, 0.05f, "-5.7 dB less 10 dB");
        expect(play.meterClipLit(), "a clip's red held 1.5 s (0.9.7): still red 0.85 s on");
        expect(play.meterSays().contains("Out (on Volume's fader):"), play.meterSays());
        expect(panel.describeForMcp().contains("meter, Out (on Volume's fader):"), "read_screen says the meter");
        f.outputPeakLeft = 0.98f; // -0.18 dB: row 87 x 0.18 / 60 = 0.25, the top (0.25.0: the bars from row 0)
        board.showLive(f, 31.0);
        expectEquals(play.meterOf(3).fillTop[0], 0, "at -0.18 dB: to the top row");
        f = {};
        board.showLive(f, 41.0);
        expectEquals(play.meterOf(3).fillTop[0], -1, "fallen to nothing");
        expect(! play.meterClipLit(), "the red dark once its 1.5 s are over");
        // silence in the DAW term, not the meter's floor (0.9.6, WP21's GAP marks): "Out: -inf dB"
        juce::Component* out = nullptr;
        for (auto* c : play.getChildren())
            if (c->getTitle() == "Out")
                out = c;
        const juce::String toFader(juce::CharPointer_UTF8(" \xc2\xb7 drag: Volume fader")); // WP33: its presses are the fader's
        expect(out != nullptr && out->getHelpText() == "Out: -inf dB" + toFader, out != nullptr ? out->getHelpText() : juce::String("no meter"));
        if (out != nullptr && out->getAccessibilityHandler() != nullptr && out->getAccessibilityHandler()->getValueInterface() != nullptr)
            expectEquals(out->getAccessibilityHandler()->getValueInterface()->getCurrentValueAsString(), juce::String("-inf dB"), "a screen reader the same");
        expect(play.meterSays().contains("left -inf dB"), "read_screen the same: " + play.meterSays());
        f.outputPeakLeft = 0.52f;
        board.showLive(f, 41.1);
        expect(out != nullptr && out->getHelpText() == "Out: -5.7 dB peak" + toFader, "a sound: its peak as before: " + (out != nullptr ? out->getHelpText() : juce::String()));
        f = {};
        board.showLive(f, 51.1);
    }

    void foldedClicks(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto& view = synth.getViewState();
        const auto boundTo = [&](const juce::String& nameText) -> juce::String
        {
            auto* k = dynamic_cast<Knob*>(map.find(nameText));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(view.modulatorRowFolded);
        const int height = board.getHeight();
        auto& effects = rack.row(2);
        // 0.29.0 (the designer's note of 20 December, item 11): a tile clicked while the card is hidden chooses its
        // source without showing the card (0.15.0 to 0.28.0 it unfolded the row, WP15 E15); the eye shows it
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
        expect(view.modulatorRowFolded, "the card stays hidden");
        expectEquals(view.selectedModulator, juce::String("lfo1"), "LFO 1 chosen");
        expectEquals(board.getHeight(), height, "the window keeps its height");
        expect(panel.clickForMcp("mods.eye").startsWith("Clicked"));
        expect(! view.modulatorRowFolded, "the eye shows the card");
        expect(effects.isVisible(), "the effects keep their place");
        expectEquals(board.getHeight(), height + 102, "the window grows by the card");
        expectEquals(boundTo("modrow.shape"), juce::String("pA.lfo1.shape"), "its knobs");
        expect(panel.describeForMcp().contains("the Mods eye, the card shown"), "read_screen: the eye, the card shown");
        // the eye hides it again; another tile chooses while it is hidden
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"), "the old fold's name reaches the eye");
        expect(view.modulatorRowFolded, "hidden again");
        expect(panel.describeForMcp().contains("the Mods eye, the card hidden"), "read_screen: the eye, the card hidden");
        // 0.11.0 (WP34): Env 3, Env 2 has no chip now (the EG card)
        expect(chooseSource(panel, "env3").startsWith("Clicked"));
        expect(view.modulatorRowFolded && view.selectedModulator == "env3", "Env 3 chosen, the card still hidden");
        expect(panel.clickForMcp("mods.eye").startsWith("Clicked"));
        expect(! view.modulatorRowFolded && boundTo("modrow.attack") == "pA.env3.attack", "Env 3 in the row");
        expect(map.find("modrow.close") == nullptr, "no ×");
        expect(panel.clickForMcp("mods.eye").startsWith("Clicked"));
        // with the effects lane's cards folded too (WP39: its strip folds its cards, the lane keeps its height)
        const int folded = board.getHeight();
        expect(panel.clickForMcp("rack.A.effects").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.getHeight(), folded, "the effects lane keeps its height");
        expect(chooseSource(panel, "lfo2").startsWith("Clicked"));
        expect(view.modulatorRowFolded, "the card stays hidden");
        expect(panel.clickForMcp("mods.eye").startsWith("Clicked"));
        expect(! view.modulatorRowFolded, "the eye shows it");
        expectEquals(board.getHeight(), folded + 102, "the window grows by the card");
        expect(panel.clickForMcp("rack.A.effects").startsWith("Clicked")); // the lane's cards unfolded again
        panel.frameNow();
        expect(! rack.laneFolded(2, false) && ! view.modulatorRowFolded);
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked")); // 0.11.0 (WP34): a chip Supersaw shows; Env 1 has none
    }

    void smallStates(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& keysRow = board.keysRow();
        juce::MidiKeyboardComponent* keyboard = nullptr;
        for (auto* c : keysRow.getChildren())
            if (auto* k = dynamic_cast<juce::MidiKeyboardComponent*>(c))
                keyboard = k;
        expect(keyboard != nullptr, "the keys");
        if (keyboard == nullptr)
            return;
        auto& state = synth.getKeyboardState();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto save = [&](const juce::Image& image, const juce::String& nameText)
        {
            const auto file = folder.getChildFile(nameText + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        };
        // C, E, G and C sharp held (as the page), the mouse on the A above
        for (const int note : { 48, 52, 55, 49 })
            state.noteOn(1, note, 0.8f);
        const auto a = keyboard->getRectangleForKey(57);
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        const auto at = a.getCentre().withY(a.getBottom() - 6.0f);
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            keyboard->mouseMove(juce::MouseEvent(source, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, keyboard, keyboard, now, at, now, 0, false));
            auto image = keyboard->createComponentSnapshot(keyboard->getLocalBounds(), true, 1.0f);
            save(image, juce::String("panel-keys-held") + (t == 0 ? "" : "-ice"));
            const auto held = keyboard->getRectangleForKey(48).getCentre().withY(static_cast<float>(keyboard->getHeight()) - 8.0f).toInt();
            const auto c = image.getPixelAt(held.x, held.y);
            // WP29: held keys in the sources' colour (Fresh's orange, Ice's pink)
            const auto want = board.skin().colours.source;
            const int off = std::abs(c.getRed() - want.getRed()) + std::abs(c.getGreen() - want.getGreen()) + std::abs(c.getBlue() - want.getBlue());
            expect(off < 60, "a held white key in the sources' colour: " + c.toDisplayString(false) + " against " + want.toDisplayString(false));
            const auto black = keyboard->getRectangleForKey(49).getCentre().toInt();
            const auto b = image.getPixelAt(black.x, black.y);
            expect(b == board.skin().colours.source, "a held black key plain orange: " + b.toDisplayString(false));
            // the key under the mouse (its foot line) is not checked here: JUCE's keyboard finds no note under a mouse moved
            // by the test program (getNoteAtPosition gives -1 inside its own bounds)
        }
        state.allNotesOff(0);
        board.setSkin(0, true);
        // the typing box: Enter on Delay's Time knob (F1), its value typed in a well as wide as its text, over the
        // neighbours' values, on the card's row
        panel.frameNow();
        auto* knob = dynamic_cast<Knob*>(board.map().find("card.M.F1.knob.1"));
        // 0.12.0 (WP38, WP39): the master effects have their own lane (314 wide): of Supersaw's two, Delay may start
        // folded by the lane there, with no knob; a click on its card unfolds it, as a player's would
        if (knob == nullptr || ! knob->canType())
        {
            (void) panel.clickForMcp("card.M.F1");
            panel.frameNow();
            knob = dynamic_cast<Knob*>(board.map().find("card.M.F1.knob.1"));
            expect(knob != nullptr && knob->canType(), "Delay expanded: its Time a whole knob");
            if (knob == nullptr)
                return;
        }
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter opens the box");
        expect(knob->typing(), "typing");
        auto* box = knob->typingEditor();
        expect(box != nullptr && box->getParentComponent() == knob->getParentComponent(), "the box lies on the card, not inside the knob");
        if (box != nullptr)
        {
            expectEquals(box->getHeight(), 15, "15 high");
            const float text = coolsynth::panel::widthOf(Knob::numberFont(), box->getText());
            expect(std::abs(static_cast<float>(box->getWidth()) - (text + 10.0f)) <= 1.0f, "as wide as its text needs: " + juce::String(box->getWidth()));
            box->setText("1/16 dotted", false);
            box->onTextChange(); // JUCE tells of a change by a posted message: called here
            expect(box->getWidth() > knob->getWidth(), "a long value: wider than the knob, over its neighbours: " + juce::String(box->getWidth()));
            expect(std::abs(box->getBounds().getCentreX() - knob->getBounds().getCentreX()) <= 1, "centred under the knob");
            box->setText("375", false);
            box->onTextChange();
            box->selectAll();
            for (int t = 0; t < 2; ++t)
            {
                board.setSkin(t, true);
                auto& card = *knob->getParentComponent();
                save(card.createComponentSnapshot(card.getLocalBounds(), true, 2.0f), juce::String("panel-typing") + (t == 0 ? "" : "-ice"));
            }
            board.setSkin(0, true);
        }
        if (box != nullptr && box->onEscapeKey)
            box->onEscapeKey();
        expect(! knob->typing(), "Escape closes it");
    }

    void matrixChosen(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& matrix = board.matrix();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"));
        const auto picture = [&] { panel.frameNow(); return matrix.createComponentSnapshot(matrix.getLocalBounds(), true, 1.0f); };
        // the changed pixels of a colour between two pictures
        const auto changedOf = [](const juce::Image& before, const juce::Image& after, juce::Colour c)
        {
            int n = 0;
            for (int y = 0; y < after.getHeight(); ++y)
                for (int x = 0; x < after.getWidth(); ++x)
                    if (const auto a = after.getPixelAt(x, y); before.getPixelAt(x, y) != a
                        && std::abs(a.getRed() - c.getRed()) + std::abs(a.getGreen() - c.getGreen()) + std::abs(a.getBlue() - c.getBlue()) < 40) // its edges are smoothed
                        ++n;
            return n;
        };
        for (const bool grid : { false, true })
        {
            expect(panel.clickForMcp(grid ? "matrix.grid" : "matrix.list").startsWith("Clicked"));
            synth.setCurrentProgram(presetIndex("Supersaw")); // nothing chosen after a load
            const auto before = picture();
            matrix.select(grid ? 1 : 0); // a load keeps the list's choice: the grid chooses another
            const auto after = picture();
            if (grid) // WP16: a ring of 20 round the chosen knob, open at the bottom, and its box
                expect(changedOf(before, after, board.skin().colours.cellRing) > 40 && matrix.boxOpen(), "the grid: the ring round the chosen knob: "
                       + juce::String(changedOf(before, after, board.skin().colours.cellRing)));
            else
                expect(changedOf(before, after, board.skin().colours.source) >= 3 * 20, "the list: the orange bar at the row's left edge: "
                       + juce::String(changedOf(before, after, board.skin().colours.source)));
            for (int t = 0; t < 2; ++t)
            {
                board.setSkin(t, true);
                panel.frameNow();
                auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
                const auto file = folder.getChildFile(juce::String("panel-matrix-chosen-") + (grid ? "grid" : "list") + (t == 0 ? "" : "-ice") + ".png");
                file.deleteFile();
                juce::FileOutputStream out(file);
                juce::PNGImageFormat().writeImageToStream(image, out);
            }
            board.setSkin(0, true);
        }
        expect(panel.clickForMcp("matrix.list").startsWith("Clicked"));
        // an amount typed: the knob's box (D394), 15 high, as wide as its text, its right edge at the bar's
        panel.frameNow();
        if (auto* bar = dynamic_cast<coolsynth::panel::Matrix::AmountBar*>(board.map().find("matrix.row.1.amount")))
        {
            expect(bar->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter opens the box");
            auto* box = dynamic_cast<juce::TextEditor*>(bar->getChildComponent(0));
            expect(bar->typing() && box != nullptr, "typing");
            if (box != nullptr)
            {
                box->selectAll();
                expectEquals(box->getHeight(), 15, "15 high");
                const float text = coolsynth::panel::widthOf(Knob::numberFont(), box->getText());
                expect(std::abs(static_cast<float>(box->getWidth()) - (text + 10.0f)) <= 1.0f, "as wide as its text needs: " + juce::String(box->getWidth()));
                expectEquals(box->getRight(), bar->getWidth(), "its right edge at the bar's");
                expect(box->findColour(juce::TextEditor::highlightColourId) == juce::Colour(232, 116, 42).withAlpha(0.5f), "selected in the panel's orange at 50 %");
                for (int t = 0; t < 2; ++t)
                {
                    board.setSkin(t, true);
                    auto& row = *bar->getParentComponent();
                    auto image = row.createComponentSnapshot(row.getLocalBounds(), true, 2.0f);
                    const auto file = folder.getChildFile(juce::String("panel-typing-matrix") + (t == 0 ? "" : "-ice") + ".png");
                    file.deleteFile();
                    juce::FileOutputStream out(file);
                    juce::PNGImageFormat().writeImageToStream(image, out);
                }
                board.setSkin(0, true);
                if (box->onEscapeKey)
                    box->onEscapeKey();
            }
            expect(! bar->typing(), "Escape closes it");
        }
        else
            expect(false, "the first row's amount");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
    }

    void refusedSound(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        auto* cutoff = synth.getValueTreeState().getParameter("pA.p2.p1");
        cutoff->setValueNotifyingHost(0.37f);
        const auto nameText = synth.getPatchName();
        const auto state = synth.getValueTreeState().copyState().createXml();
        for (const int offset : { -1, 1 })
        {
            // a saved sound as this version writes it, its format one older than the oldest loadable or one newer
            auto patch = coolsynth::presets::createWrappedPatchXml(*state, synth.getParameterStateTypeName());
            patch->setAttribute("formatVersion", offset < 0 ? coolsynth::presets::oldestLoadablePatchVersion - 1
                                                            : coolsynth::presets::patchFormatVersion + 1);
            const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-refused.cspatch");
            expect(patch->writeTo(file));
            expect(! synth.loadMySoundIntoLayer(file, 0), "refused");
            panel.frameNow();
            const auto words = offset < 0 ? juce::String("Saved with an older CoolSynth version: can't be loaded.") : juce::String("Saved with a newer CoolSynth version: can't be loaded.");
            expectEquals(board.hintLine().says(), words, "said on the hint line");
            expectEquals(synth.getPatchName(), nameText, "the sound in work kept its name");
            expectWithinAbsoluteError(cutoff->getValue(), 0.37f, 1.0e-5f, "and its settings");
            file.deleteFile();
            board.setNotice({}, 0);
        }
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    void namesInside(PanelEditor& panel)
    {
        auto& board = panel.board();
        int checked = 0;
        for (const auto& e : board.map().all())
        {
            if (! (e.name.startsWith("source.") || e.name.startsWith("modrow.") || e.name == "meter.out") || ! shownWithin(e.component, &board))
                continue;
            const coolsynth::panel::Section* section = nullptr;
            for (auto* at = e.component; at != nullptr && section == nullptr; at = at->getParentComponent())
                section = dynamic_cast<const coolsynth::panel::Section*>(at);
            expect(section != nullptr, e.name + " in a section");
            if (section == nullptr)
                continue;
            const auto area = board.getLocalArea(e.component, e.component->getLocalBounds());
            expect(! area.isEmpty() && section->getBounds().contains(area), e.name + " " + area.toString() + " inside " + section->getBounds().toString());
            ++checked;
        }
        // 0.11.0 (WP34): no Env 1 chip and its fourteen knobs in the row; at least every chip shown, the chosen source's
        // knobs and the meter, counted from the panel rather than a fixed sum
        int least = 1;
        for (const auto& s : coolsynth::panel::sources::all())
            least += shownWithin(board.map().find("source." + s.key), &board) ? 1 : 0;
        for (auto* k : board.rack().modulatorRow().knobs())
            least += shownWithin(k, &board) ? 1 : 0;
        expect(least > 1 + 1 && checked >= least, "the names checked: " + juce::String(checked) + " of at least " + juce::String(least));
        logMessage(juce::String(checked) + " names of the strip, the row and the meter checked");
    }

    void pictures(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& view = synth.getViewState();
        auto& routings = synth.getModRoutings();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::String theme;
        const auto shoot = [&](const juce::String& state)
        {
            panel.frameNow();
            board.showLive(madeUpRecord(), 50.0);
            auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + state + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid());
        };
        // every source used with set steps and LFO shapes, as the chips page's moment
        auto& state = synth.getValueTreeState();
        const float seq[] { .8f, .2f, -.4f, .6f, 0.0f, .9f, -.7f, .3f, .5f, -.2f, .7f, 0.0f, -.9f, .4f, .1f, -.5f };
        for (int i = 0; i < 16; ++i)
            if (auto* p = state.getParameter(pv::stepParameterId(pv::Part::a, "s" + juce::String(i + 1))))
                p->setValueNotifyingHost(p->convertTo0to1(seq[i]));
        const auto shape = [&](const char* lfo, int which)
        {
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(pv::lfoParameterId(pv::Part::a, lfo, "shape"))))
                p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(which)));
        };
        shape("lfo2", 1);  // triangle
        shape("glfo1", 4); // square
        shape("glfo2", 5); // S&H: a line at its value
        auto& strip = board.rack().strip();
        for (const auto& s : coolsynth::panel::sources::all())
            if (! strip.used(chipIndex(s.key)))
                (void) routings.add(0, s.id, "pA.g1.p1", 0.1f);
        for (int t = 0; t < 2; ++t)
        {
            theme = t == 0 ? juce::String() : juce::String("-ice");
            board.setSkin(t, true);
            view.modulatorRowFolded = false;
            board.viewChanged();
            // 0.11.0 (WP34): the envelope's picture on Env 3, Env 1 has no chip (it is the Amp EG card)
            for (const auto* key : { "env3", "lfo1", "step", "velocity" })
            {
                expect(chooseSource(panel, key).startsWith("Clicked"));
                shoot(juce::String("live-") + (juce::String(key) == "env3" ? "envelope" : juce::String(key) == "lfo1" ? "lfo" : juce::String(key) == "step" ? "step" : "nothing"));
            }
            expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
            expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
            shoot("live-folded");
            expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        }
        theme = {};
        board.setSkin(0, true);
        while (synth.undo())
            ;
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    void nameColumns(SynthAudioProcessor&, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& row = board.rack().modulatorRow();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            for (const auto& s : coolsynth::panel::sources::all())
            {
                if (s.key == "env1" || s.key == "env2") // 0.11.0 (WP34): no chip, not in "+ Add modulator" (the Amp EG and EG cards)
                    continue;
                expect(chooseSource(panel, s.key).startsWith("Clicked")); // WP29: + Add modulator for one without a chip
                panel.frameNow();
                const auto who = row.whoArea(), plate = row.plateArea().reduced(1.0f);
                const bool inside = who.getY() >= plate.getY() - 0.01f && who.getBottom() <= plate.getBottom() + 0.01f;
                const auto said = juce::String(t == 0 ? "graphite" : "silver") + ", " + s.name + ": " + juce::String(row.whoLines()) + " lines, "
                                  + juce::String(who.getY() - plate.getY(), 1) + " to " + juce::String(who.getBottom() - plate.getY(), 1) + " in the plate's 108";
                expect(inside, said);
                if (s.key == "step")
                    logMessage("the step sequencer's name column (D398's sentence): " + said);
            }
        }
        board.setSkin(0, true);
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked")); // 0.11.0 (WP34): a chip Supersaw shows; Env 1 has none
    }

    void asItLoads(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& routings = synth.getModRoutings();
        const auto& all = coolsynth::panel::sources::all();
        // the rule the strip uses, with or without the connections the engine always makes
        const auto usedBy = [&](bool withBuiltIn)
        {
            std::vector<bool> used(all.size(), false);
            for (const auto& row : routings.rows())
                if (row.layer == 0 && ! row.stale && row.targetName.isNotEmpty() && row.amount != 0.0f
                    && (withBuiltIn || row.kind != coolsynth::ui::RoutingRow::Kind::builtIn))
                    for (std::size_t i = 0; i < all.size(); ++i)
                        used[i] = used[i] || all[i].id == row.source;
            return used;
        };
        while (synth.undo())
            ;
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        juce::StringArray why;
        for (const auto& row : routings.rows())
            if (row.layer == 0 && ! row.stale && row.targetName.isNotEmpty() && row.amount != 0.0f)
                why.add(routings.sourceName(0, row.source) + " to " + row.targetName + (row.kind == coolsynth::ui::RoutingRow::Kind::builtIn ? " (built in)"
                        : row.kind == coolsynth::ui::RoutingRow::Kind::effectRoute ? " (an effect route)" : " (the matrix)"));
        juce::StringArray usedNames, offNames;
        auto& strip = board.rack().strip();
        for (int i = 0; i < strip.chipCount(); ++i)
            (strip.used(i) ? usedNames : offNames).add(all[static_cast<std::size_t>(i)].name);
        logMessage("Supersaw, layer A: used " + usedNames.joinIntoString(", ") + "; off " + offNames.joinIntoString(", "));
        logMessage("Supersaw, layer A, its routings: " + why.joinIntoString("; "));
        const auto expected = usedBy(true);
        for (int i = 0; i < strip.chipCount(); ++i)
            expect(strip.used(i) == expected[static_cast<std::size_t>(i)], all[static_cast<std::size_t>(i)].name);
        // the picture, as it loads: no note, the record empty
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            board.showLive(sv3::LiveFrame {}, 60.0 + t);
            auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile(juce::String("panel-live-supersaw") + (t == 0 ? "" : "-ice") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        // over the factory sounds: how many of the nineteen layer A uses, the built-in connections counted and not
        double with = 0.0, without = 0.0;
        int sounds = 0, mostWith = 0, allNineteen = 0;
        for (int p = 0; p < coolsynth::presets::getFactoryPresetCount(); ++p)
        {
            synth.setCurrentProgram(p);
            const auto a = usedBy(true), b = usedBy(false);
            const int na = static_cast<int>(std::count(a.begin(), a.end(), true)), nb = static_cast<int>(std::count(b.begin(), b.end(), true));
            with += na;
            without += nb;
            mostWith = std::max(mostWith, na);
            allNineteen += na == 19 ? 1 : 0;
            ++sounds;
        }
        logMessage("over the " + juce::String(sounds) + " factory sounds, layer A: chips used on average " + juce::String(with / sounds, 2)
                   + " of 19 with the built-in connections counted, " + juce::String(without / sounds, 2) + " without; at most " + juce::String(mostWith)
                   + "; sounds with every chip used " + juce::String(allNineteen));
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    void frameTimes(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& repaints = board.repaints();
        auto& routings = synth.getModRoutings();
        synth.prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buffer(2, 256);
        board.setShowingForTesting(true);
        double now = 100.0;
        // one frame: about 1/60 s of sound (three blocks), the frame's work, then a paint of what asked for one, the
        // software renderer at 175 %, clipped as a window's peer clips it: the asked areas in the screen's whole pixels,
        // then the scale (JUCE's HWNDComponentPeer::handlePaintMessage). Clipped after the scale instead, as this test
        // did before WP10, the list of areas becomes a path and every fill under it an edge table's: the glass's traces
        // cost four times what they cost on screen.
        const auto paintArea = [&board](const juce::RectangleList<int>& area, bool asThePeer)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(1280.0f * 1.75f), juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            if (asThePeer)
            {
                juce::RectangleList<int> pixels;
                for (const auto& r : area)
                    pixels.add((r.toFloat() * 1.75f).getSmallestIntegerContainer());
                g.reduceClipRegion(pixels);
                g.addTransform(juce::AffineTransform::scale(1.75f));
            }
            else
            {
                g.addTransform(juce::AffineTransform::scale(1.75f));
                g.reduceClipRegion(area);
            }
            const double p0 = juce::Time::getMillisecondCounterHiRes();
            board.paintEntireComponent(g, false);
            return juce::Time::getMillisecondCounterHiRes() - p0;
        };
        std::vector<double> glassPaint, oldWay; // the glass's own part of each frame (WP10: against the 3 ms a live pass); the whole as clipped before
        const auto run = [&](int frames, bool noteHeld) -> std::pair<double, double>
        {
            std::vector<double> work, paint;
            glassPaint.clear();
            oldWay.clear();
            for (int i = 0; i < frames; ++i)
            {
                for (int b = 0; b < 3; ++b)
                {
                    juce::MidiBuffer midi;
                    if (noteHeld && i == 0 && b == 0)
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                    buffer.clear();
                    synth.processBlock(buffer, midi);
                }
                repaints.forget();
                now += 1.0 / 60.0;
                const double t0 = juce::Time::getMillisecondCounterHiRes();
                board.frame(now);
                const double t1 = juce::Time::getMillisecondCounterHiRes();
                juce::RectangleList<int> dirty;
                for (std::size_t k = 0; k < repaints.since().size(); ++k)
                    if (auto* c = repaints.since()[k]; c != nullptr)
                        dirty.add(board.getLocalArea(c, repaints.areasSince()[k]));
                const double ms = dirty.isEmpty() ? 0.0 : paintArea(dirty, true);
                const double msOld = dirty.isEmpty() ? 0.0 : paintArea(dirty, false);
                juce::RectangleList<int> glassDirty; // the glass's traces: the Play strip's asks under its top bar
                for (std::size_t k = 0; k < repaints.since().size(); ++k)
                    if (auto* c = repaints.since()[k]; c == &board.playStrip() && board.getLocalArea(c, repaints.areasSince()[k]).getY() > 50)
                        glassDirty.add(board.getLocalArea(c, repaints.areasSince()[k]));
                const double glassMs = glassDirty.isEmpty() ? 0.0 : paintArea(glassDirty, true);
                if (i >= 10) // after the first frames' kept images
                {
                    work.push_back(t1 - t0);
                    paint.push_back(ms);
                    glassPaint.push_back(glassMs);
                    oldWay.push_back(msOld);
                }
                if (i >= frames - 2 && ! dirty.isEmpty()) // what asked in one of the last frames, for a cost that is out of line
                {
                    juce::String who;
                    std::map<juce::String, int> kinds;
                    for (auto* c : repaints.since())
                        if (c != nullptr)
                            ++kinds[juce::String(typeid(*c).name()).fromLastOccurrenceOf("::", false, false)];
                    for (const auto& [k, n] : kinds)
                        who << k << " " << n << "; ";
                    const auto box = dirty.getBounds();
                    logMessage("  the last frame: " + juce::String(static_cast<int>(repaints.since().size())) + " asked (" + who + "), "
                               + juce::String(dirty.getNumRectangles()) + " rectangles within " + box.toString() + ", " + juce::String(ms, 2) + " ms (clipped after the scale "
                               + juce::String(msOld, 2) + "); the glass's within " + glassDirty.getBounds().toString() + ", " + juce::String(glassMs, 2) + " ms");
                }
            }
            const auto median = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v.empty() ? 0.0 : v[v.size() / 2]; };
            return { median(work), median(paint) };
        };
        const auto all = [&](const char* what, std::pair<double, double> r)
        {
            logMessage(juce::String(what) + " (ms, median of the frames after the first ten, software renderer at 175 %): the frame's work "
                       + juce::String(r.first, 3) + ", painting what moved " + juce::String(r.second, 2));
            return r;
        };
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        const auto rest = all("at rest, Supersaw, no note", run(40, false));
        expect(rest.second < 1.0, "at rest nothing or almost nothing paints: " + juce::String(rest.second, 2));
        // three LFOs moving settings of the sound, a note held
        (void) routings.add(0, static_cast<int>(sv3::ModSource::lfo1), "pA.g1.p1", 0.3f);
        (void) routings.add(0, static_cast<int>(sv3::ModSource::lfo2), "pA.p1.p1", 0.3f);
        (void) routings.add(0, static_cast<int>(sv3::ModSource::glfo1), "pA.p2.p1", 0.3f);
        panel.frameNow();
        const auto three = all("a note held on Supersaw with three LFOs", run(90, true));
        expect(three.second < 7.5, "a live pass's painting, budget 3, failed at 7.5: " + juce::String(three.second, 2));
        fillEverySlot(synth);
        panel.frameNow();
        const auto full = all("a note held, every slot filled", run(90, true));
        const auto median = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v.empty() ? 0.0 : v[v.size() / 2]; };
        const double glassMedian = median(glassPaint);
        logMessage("  of it the glass, every block's trace moving (ms, median): " + juce::String(glassMedian, 2) + "; the whole clipped after the scale, as "
                   "before WP10: " + juce::String(median(oldWay), 2));
        expect(full.second < 7.5, "every slot filled, a live pass's painting: " + juce::String(full.second, 2));
        expect(glassMedian < 3.0, "the glass with every trace moving, against WP10's 3 ms: " + juce::String(glassMedian, 2));
        board.setShowingForTesting(false);
        synth.releaseResources();
        while (synth.undo())
            ;
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }
};

static PanelLiveTests panelLiveTests;

/* The chain of the top strip (0.10.0, WP29, in place of WP10's glass): its layout for every type at the fullest case,
   a slot switched off left out, an empty layer B's box, a click on a chip choosing it for the scope and opening its card,
   the scope's trace at its own peak and repainted only when it moved, a filter's mode on its chip's second line. */
class PanelChainTests final : public juce::UnitTest
{
public:
    PanelChainTests() : juce::UnitTest("Panel: the chain", "Interface") {}

    using PlayStrip = coolsynth::panel::PlayStrip;

    void runTest() override
    {
        beginTest("The fullest case for every type: crowded, every chip's name inside its chip, no line past the chain's room, none on the scope");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        panel->frameNow();
        everyType(*synth);

        beginTest("A slot switched off is left out, its neighbours keep their codes");
        offSlot(*synth, *panel);

        beginTest("An empty layer B: no chips on its row, its dashed box, its letter, its words on the hint line");
        emptyB(*synth, *panel);

        beginTest("A click on a chip opens the lid on its card and chooses it for the scope; a second click keeps it so, nothing unfolds");
        clicks(*synth, *panel);

        beginTest("The scope: the chosen stage's trace at its own peak, quiet or loud; not repainted when it did not move by half a pixel");
        traces(*synth, *panel);

        beginTest("A filter's mode on its chip's second line (WP29): SVF HP and Ladder LP24 on the drawn sound, following the setting");
        modes(*synth, *panel);

        while (synth->undo())
            ;
        synth->setCurrentProgram(presetIndex("Supersaw"));
        panel->frameNow();
        editor.reset();
    }

    /** The types a slot of the kind can take, the empty one left out, and the retired ones (D590), kept as Off. */
    static juce::StringArray typesOf(SynthAudioProcessor& synth, const juce::String& typeId)
    {
        juce::StringArray all;
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            for (int i = 1; i < c->choices.size(); ++i)
                if (coolsynth::parameters::v3::offersType(*c, i))
                    all.add(c->choices[i]);
        return all;
    }

    /** A layer's slots set by type name (an empty name empties the slot): sources, filters and shapers, inserts. */
    void setLayer(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        auto& model = synth.getInterfaceModel();
        const auto put = [&](int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(layer, section, slot, std::max(0, index));
        };
        for (int i = 0; i < 3; ++i)
        {
            put(0, i, sources[i]);
            put(1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(3, i, inserts[i]);
    }

    void setMaster(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        auto& model = synth.getInterfaceModel();
        for (int i = 0; i < 6; ++i)
        {
            const auto slots = model.slotsOf(3, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(6 + i)].typeId));
            expect(choice != nullptr);
            if (choice == nullptr)
                continue;
            const int index = effects[i].isEmpty() ? 0 : choice->choices.indexOf(effects[i]);
            expect(index >= 0, "the type " + effects[i]);
            model.setSlotType(0, 3, 6 + i, std::max(0, index));
        }
    }

    /** The live picture page's middle case (coolsynth-etched-live-picture.html, MIDDLE). */
    void middleCase(SynthAudioProcessor& synth)
    {
        setLayer(synth, 0, { "VA", "Noise", "" }, { "SVF", "Ladder", "" }, { "Chorus", "", "", "", "", "" });
        setLayer(synth, 1, { "Wavetable", "", "" }, { "Formant", "", "" }, { "Drive", "Phaser", "Delay", "", "", "" });
        setMaster(synth, { "Compressor", "Delay", "Reverb", "", "", "" });
    }

    /** The fullest case: every slot filled, `source`, `shaper` and `effect` in G1, P1, I1 and F1 of both layers, the
        rest as the page's FULL has them. */
    static PlayStrip::Picture fullest(const juce::String& source, const juce::String& shaper, const juce::String& effect)
    {
        PlayStrip::Picture p;
        const juce::StringArray sources { source, "FM4", "Noise" }, shapers { shaper, "Formant", "Folder" };
        const juce::StringArray inserts { effect, "Flanger", "Phaser", "Chorus", "Delay", "Reverb" };
        for (std::size_t layer = 0; layer < 2; ++layer)
        {
            auto& row = p.layers[layer];
            for (int i = 0; i < 3; ++i)
                row.push_back({ "G" + juce::String(i + 1), sources[i], 0, i });
            for (int i = 0; i < 3; ++i)
                row.push_back({ "P" + juce::String(i + 1), shapers[i], 1, 3 + i });
            row.push_back({ {}, "Amp", 3, sv3::liveTraceAmp });
            for (int i = 0; i < 6; ++i)
                row.push_back({ "I" + juce::String(i + 1), inserts[i], 2, sv3::liveTraceInsert(i) });
        }
        for (int i = 0; i < 6; ++i)
            p.effects.push_back({ "F" + juce::String(i + 1), inserts[i], 2, i });
        // 0.11.0 (WP34 bundle 3): each block's word as the panel shows it, "Saturator" and "Distortion" for Drive
        const auto worded = [](PlayStrip::Block& b)
        {
            if (b.code.isNotEmpty())
                b.word = coolsynth::ui::names::shownType(b.colour == 0 ? 0 : b.colour == 1 ? 1 : 3, b.name);
        };
        for (auto& row : p.layers)
            for (auto& b : row)
                worded(b);
        for (auto& b : p.effects)
            worded(b);
        return p;
    }

    void everyType(SynthAudioProcessor& synth)
    {
        const auto sources = typesOf(synth, "pA.g1.type"), shapers = typesOf(synth, "pA.p1.type"), effects = typesOf(synth, "pA.i1.type");
        expect(sources.size() >= 10 && shapers.size() >= 7 && effects.size() >= 14,
               "the types: " + juce::String(sources.size()) + " sources, " + juce::String(shapers.size()) + " filters and shapers, " + juce::String(effects.size()) + " effects");
        // the approved short names (WP10 chunk 2), each a type the engine has
        const std::pair<const char*, const char*> approved[] {
            { "Wavetable", "WT" }, { "String", "Str" }, { "Sample", "Smp" }, { "Ladder", "Ldr" }, { "Formant", "Form" }, { "Crusher", "Crush" }, { "Folder", "Fold" }, { "Phaser", "Pha" },
            { "Flanger", "Flng" }, { "Chorus", "Cho" }, { "Delay", "Dly" }, { "Reverb", "Rev" }, { "Compressor", "Comp" }, { "Stutter", "Stut" }
        };
        for (const auto& [type, brief] : approved)
        {
            expectEquals(PlayStrip::shortNameOf(type), juce::String(brief), juce::String("the short name of ") + type);
            expect(sources.contains(type) || shapers.contains(type) || effects.contains(type), juce::String("a type the engine has: ") + type);
        }
        for (const auto& t : { "VA", "Noise", "SVF", "Comb", "Drive", "LoFi", "EQ", "Pump", "Grain", "Room", "Pitch", "Amp" })
            expectEquals(PlayStrip::shortNameOf(t), juce::String(t), juce::String(t) + " stays whole");

        // the fullest case: 13 chips a layer and 6 master effects. 0.25.0 (D604): the rows A and B, the master's three
        // columns of two after the bracket, every chip narrowed alike (to 32, the links 1 a side); the chain's room ends
        // where the scope starts, 804 (the chain plate's 996 less 12 and the scope's 180); the chips lettered in Inter
        // SemiBold 10 (the designer's). 0.32.0 (D647): the floor is 34, the links 10 (a flag's 16)
        const auto font = coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 10.0f);
        constexpr float scopeX = 804.0f;
        float widest = 0.0f, smallest = font.getHeight();
        juce::StringArray codesOnly;
        const auto check = [&](const PlayStrip::Chain& chain, const juce::String& what)
        {
            expect(chain.crowded, what + ": crowded");
            expectEquals(static_cast<int>(chain.chips.size()), 32, what + ": every chip");
            expect(chain.bracketX > 0.0f, what + ": the bracket before the master's columns");
            for (const auto& c : chain.chips)
            {
                // 0.25.0 (D604): measured in the font as drawn: the chip's line made smaller where it must, to its room
                // (its width less the 2 edge and the pad each side, 3 on a narrowed chip)
                const float pad = 2.0f + (c.area.getWidth() > 70.0f ? 8.0f : 3.0f);
                const auto drawn = coolsynth::panel::fittedTo(font, c.shown, c.area.getWidth() - 2.0f * pad);
                smallest = std::min(smallest, drawn.getHeight());
                expect(coolsynth::panel::widthOf(drawn, c.shown) <= c.area.getWidth() - 6.0f + 0.01f,
                       what + ": " + c.card + " " + c.shown + " inside its chip, " + juce::String(coolsynth::panel::widthOf(drawn, c.shown), 1) + " in " + juce::String(c.area.getWidth(), 1));
                expect(c.area.getRight() <= scopeX + 0.01f, what + ": " + c.card + " inside the chain's room, to " + juce::String(c.area.getRight(), 1));
                if (c.row == 2)
                    expect(c.area.getX() > chain.bracketX, what + ": " + c.card + " after the bracket");
                // 0.11.0 (WP34 bundle 3): by its short name, or where that still does not fit its first three letters;
                // never its slot's code (0.25.0: its whole name where that fits)
                const auto full = c.block.code.isEmpty() ? juce::String("Amp") : c.block.word.isNotEmpty() ? c.block.word : c.block.name;
                // 0.26.0: three letters of the short name where it has one ("VCh" of Vintage Chorus's "VCho"), as the chip makes them.
                // 0.32.0 (D647): a tile under 64 (the smallest step) shows the designer's short name (designerShort:
                // "Phsr", "Flngr", "Dly"; a source by its numbered name), else, never under three letters: where its
                // first word has three or more, that word or its first three letters; else the short name with its
                // spaces taken out ("V Cho" to "VCho") or that's first three letters ("VCh")
                const auto designer = PlayStrip::designerShort(c.block.colour == 0 && c.block.numbered.isNotEmpty() ? c.block.numbered : full);
                const auto bare = designer.upToFirstOccurrenceOf(" ", false, false), joined = designer.removeCharacters(" ");
                const bool smallest = c.area.getWidth() < PlayStrip::tileMiddle;
                const bool byDesigner = smallest
                                        && (c.shown == designer
                                            || (bare.length() >= 3 ? (c.shown == bare || c.shown == bare.substring(0, 3))
                                                                   : (c.shown == joined || c.shown == joined.substring(0, 3))));
                expect(c.shown == full || byDesigner
                           || (! smallest && (c.shown == PlayStrip::shortNameOf(full) || c.shown == full.substring(0, 3) || c.shown == PlayStrip::shortNameOf(full).substring(0, 3))),
                       what + ": " + c.card + " by its short name or three letters: " + c.shown);
                expect(c.block.code.isEmpty() || c.shown != c.block.code, what + ": " + c.card + " not by its code");
                if (c.shown == full.substring(0, 3) && c.shown != PlayStrip::shortNameOf(full))
                    codesOnly.addIfNotAlreadyThere(c.card + " " + full);
                widest = std::max(widest, c.area.getRight());
            }
            expect(chain.right <= scopeX + 0.01f, what + ": the chain's end " + juce::String(chain.right, 1) + " at the scope");
        };
        for (const auto& t : sources)
            check(PlayStrip::layOutChain(fullest(t, "Ladder", "Compressor")), "the fullest case, G1 " + t);
        for (const auto& t : shapers)
            check(PlayStrip::layOutChain(fullest("Wavetable", t, "Compressor")), "the fullest case, P1 " + t);
        for (const auto& t : effects)
            check(PlayStrip::layOutChain(fullest("Wavetable", "Ladder", t)), "the fullest case, I1 and F1 " + t);
        logMessage("the fullest case: the widest line to " + juce::String(widest, 1) + "; the smallest lettering drawn " + juce::String(smallest, 2) + " of "
                   + juce::String(font.getHeight(), 2) + "; by three letters: " + codesOnly.joinIntoString(", "));

        // the drawn case (two rows, WP29's typical sound): every name whole, the master after the bracket
        PlayStrip::Picture typical;
        typical.layers[0] = { { "G1", "VA", 0, 0 }, { "G2", "Noise", 0, 1 }, { "P1", "Ladder", 1, 3 }, { {}, "Amp", 3, sv3::liveTraceAmp } };
        typical.layers[1] = { { "G1", "Wavetable", 0, 0 }, { "P1", "SVF", 1, 3 }, { {}, "Amp", 3, sv3::liveTraceAmp } };
        typical.effects = { { "F1", "Delay", 2, 0 }, { "F2", "Reverb", 2, 1 } };
        const auto two = PlayStrip::layOutChain(typical);
        // D604: four a row and a master column share the room. 0.32.0 (D647): under the largest tile (140) but over 70,
        // so not crowded (the narrow padding and the links of 10 only at 70 or less)
        expect(liveChipShare(4, 1) < PlayStrip::tileLargest && liveChipShare(4, 1) > 70.0f && ! two.crowded,
               "the typical sound under the largest tile, not narrowed: " + juce::String(two.chipWidth, 1));
        expect(two.bracketX > 0.0f && two.right <= scopeX + 0.01f, "the typical sound on two rows, to " + juce::String(two.right, 1));
        expectWithinAbsoluteError(two.link, 20.0f, 0.01f, "links of 20 while the chips stay over 70");
        // D604: four a row on A and one master column share the designer's column evenly
        expectWithinAbsoluteError(two.chipWidth, liveChipShare(4, 1), 0.01f, "the typical sound's chips the rows' even share: " + juce::String(two.chipWidth, 1));
        for (const auto& c : two.chips)
            expect(c.shown == (c.block.code.isEmpty() ? juce::String("Amp") : c.block.name), c.card + " by its whole name: " + c.shown);
    }

    static const PlayStrip::Chip* chipOf(const PlayStrip& strip, const juce::String& card)
    {
        for (const auto& c : strip.chainShown().chips)
            if (c.card == card)
                return &c;
        return nullptr;
    }

    void offSlot(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        auto& state = synth.getValueTreeState();
        middleCase(synth);
        panel.frameNow();
        expect(board.map().find("chain.A.G2") != nullptr, "G2 Noise on the chain");
        auto* g2 = state.getParameter("pA.g2.on");
        auto* i3 = state.getParameter("pB.i3.on");
        expect(g2 != nullptr && i3 != nullptr, "the slots' switches");
        if (g2 == nullptr || i3 == nullptr)
            return;
        g2->setValueNotifyingHost(0.0f);
        panel.frameNow();
        // 0.11.0 (WP34 bundle 3): the off list by names, "A · Noise"
        expect(strip.pictureShown().off.contains(juce::String(juce::CharPointer_UTF8("A \xc2\xb7 Noise"))), "A's Noise off: " + strip.pictureShown().off.joinIntoString(", "));
        expect(board.map().find("chain.A.G2") == nullptr, "G2 left out");
        expect(board.map().find("chain.A.G1") != nullptr && board.map().find("chain.A.P1") != nullptr, "the others there with their codes");
        juce::StringArray codes;
        for (const auto& c : strip.chainShown().chips)
            if (c.row == 0)
                codes.add(c.block.code.isEmpty() ? juce::String("Amp") : c.block.code);
        expectEquals(codes.joinIntoString(" "), juce::String("G1 P1 P2 Amp I1"), "layer A's chips keep their codes");
        expect(strip.pictureSays().contains(juce::String(juce::CharPointer_UTF8("off, left out: A \xc2\xb7 Noise"))), strip.pictureSays()); // 0.11.0 (WP34 bundle 3)
        i3->setValueNotifyingHost(0.0f);
        panel.frameNow();
        expect(board.map().find("chain.B.I3") == nullptr && board.map().find("chain.B.I2") != nullptr, "B's I3 left out, I2 there");
        logMessage("two slots off: " + strip.pictureSays());
        g2->setValueNotifyingHost(1.0f);
        i3->setValueNotifyingHost(1.0f);
        panel.frameNow();
        expect(board.map().find("chain.A.G2") != nullptr && strip.pictureShown().off.isEmpty(), "on again, shown again");
    }

    void emptyB(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        synth.getInterfaceModel().clearLayer(1);
        panel.frameNow();
        expect(strip.pictureShown().layers[1].empty(), "layer B empty");
        expect(strip.chainShown().empty[1] && ! strip.chainShown().empty[0], "B empty, A not");
        expect(strip.chainShown().ends[1] < 0.0f && strip.chainShown().ends[0] > 0.0f, "A's row, none in B");
        // 0.32.0 (D647, Layer B on demand): an empty layer B draws no row and no dashed box: the one layer's row alone
        // (laid out as one, its master effects after it in the row or, too full, in columns after the bracket), no row
        // rectangle for B. The chips' start: the chain plate (the face's content edge plus the card's 6) plus its 12, the
        // row's letter (a button 20 wide) and 6: 64 with the face 10 in
        const float chipsStart = coolsynth::panel::topLayout::left + coolsynth::panel::topLayout::cardPad + 12.0f + 20.0f + 6.0f;
        expect(strip.chainShown().single, "one layer: laid out as one row");
        expect(strip.chainShown().rows[1].isEmpty(), "no row for B");
        for (const auto& c : strip.chainShown().chips)
            expect(c.row != 1, "no chip on B's row");
        expect(strip.pictureSays().contains("B: empty"), strip.pictureSays());
        // the letters: A printed, B not; no dashed box
        std::vector<coolsynth::kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, 1280, coolsynth::panel::PlayStrip::height, true, juce::SoftwareImageType());
        coolsynth::kit::listDrawnParts(&list);
        {
            juce::Graphics g(image);
            strip.paintStill(g);
        }
        coolsynth::kit::listDrawnParts(nullptr);
        int letterA = 0, letterB = 0, boxes = 0;
        for (const auto& p : list)
        {
            if (p.kind == "text" && p.area.getCentreX() < chipsStart - 6.0f && p.area.getY() > 52.0f) // the row's letter, before the chips
            {
                if (p.text == "A")
                    ++letterA;
                else if (p.text == "B")
                    ++letterB;
            }
            if (p.kind == "box" && p.text == "empty")
                ++boxes;
        }
        expect(letterA >= 1 && letterB == 0, "A printed, B not: " + juce::String(letterA) + " and " + juce::String(letterB));
        expectEquals(boxes, 0, "no dashed box for an empty B (0.32.0)");
        // B's letter is a button with nothing to pick while B is empty: hidden; the navigation row offers "+ Layer B"
        auto* letterBSpot = panel.board().map().find("picture.B");
        expect(letterBSpot == nullptr || ! shownWithin(letterBSpot, &board), "B's letter hidden");
        expect(valueOf(board, "tab.layerB").contains("+ Layer B"), "the navigation row's + Layer B: " + valueOf(board, "tab.layerB"));
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        expect(! strip.pictureShown().layers[1].empty(), "Supersaw's B back");
    }

    static juce::String valueOf(coolsynth::panel::Board& board, const juce::String& nameText)
    {
        for (const auto& e : board.map().all())
            if (e.name == nameText)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    void clicks(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        auto& view = synth.getViewState();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        view.cardSizes.clear(); // WP39: no card folded by hand (compactCards went)
        board.viewChanged();
        // 0.25.0 (D604): the Editor view (the old lid) hidden; a chip's click shows it on its card. 0.32.0 (D647): Play and
        // Editor are one pair, so Play's click hides the Editor (a click on the lit Editor keeps it)
        if (view.lidOpen)
            expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        panel.frameNow();
        expect(! view.lidOpen, "the Editor hidden");
        struct Case
        {
            const char* chip;
            int tab;
            const char* card;           // the scope's stage, "card." and its code
            const char* named = nullptr; // the card's map name where it differs from its code
        };
        // 0.11.0 (WP34): the Amp card is Amp EG, card.B.AMPEG in the map (card.B.AMP an alias), its stage still B.AMP
        for (const auto& c : { Case { "chain.A.G1", 0, "card.A.G1" }, Case { "chain.B.G1", 1, "card.B.G1" }, Case { "chain.A.P2", 0, "card.A.P2" },
                               Case { "chain.B.amp", 1, "card.B.AMP", "card.B.AMPEG" }, Case { "chain.master.F2", 1, "card.M.F2" } })
        {
            const juce::String cardName = c.named != nullptr ? c.named : c.card;
            expect(board.map().find(c.chip) != nullptr, juce::String(c.chip) + " on the chain");
            const auto said = panel.clickForMcp(c.chip);
            expect(said.startsWith("Clicked"), said);
            panel.frameNow();
            expect(view.lidOpen, juce::String(c.chip) + ": the Editor shown");
            expectEquals(view.tab, c.tab, juce::String(c.chip) + ": its layer's tab (a master effect's: the layer in view)");
            expectEquals(strip.chosenStage(), juce::String(c.card).fromFirstOccurrenceOf("card.", false, false), juce::String(c.chip) + ": chosen for the scope");
            const auto card = valueOf(board, cardName);
            expect(card.isNotEmpty(), cardName + " in view");
            expect(! card.contains("(all settings"), cardName + " not opened (WP39: \"all settings\", was \"opened\"): " + card);
            logMessage(juce::String(c.chip) + " clicked: " + cardName + " " + card + "; " + strip.scopeSays());
        }
        // 0.29.0 (the designer's note, item 2): a second click on the same chip shows the output again; its card stays in
        // view, nothing unfolds or folds
        expect(panel.clickForMcp("chain.A.G1").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(strip.chosenStage(), juce::String("A.G1"), "clicked once: chosen");
        expect(panel.clickForMcp("chain.A.G1").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(strip.chosenStage(), coolsynth::panel::PlayStrip::outputCard, "clicked twice: the output again");
        expect(! valueOf(board, "card.A.G1").contains("(all settings"), "clicked twice: not opened");
        expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        panel.frameNow();
        expect(! view.lidOpen, "the Editor hidden again");
    }

    /** A made-up waveform: two cycles of a sine, its swing `swing` of 127, the trace's peak `peak`. */
    static sv3::LiveTrace wave(int swing, float peak, float phase = 0.0f)
    {
        sv3::LiveTrace t;
        t.peak = peak;
        for (int i = 0; i < sv3::liveTracePoints; ++i)
            t.points[static_cast<std::size_t>(i)] = static_cast<std::int8_t>(juce::roundToInt(static_cast<float>(swing)
                * std::sin(juce::MathConstants<float>::twoPi * (2.0f * static_cast<float>(i) / static_cast<float>(sv3::liveTracePoints) + phase))));
        return t;
    }

    /** A made-up scope (WP32): two cycles of a sine over the 192 columns, its swing `swing` of 127, the window's peak
        `peak`, the newest voice's E4. */
    static sv3::LiveScope scopeOf(int stage, int swing, float peak, float phase = 0.0f)
    {
        sv3::LiveScope s;
        s.stage = stage;
        s.who = stage >= sv3::liveScopeMaster || stage % 16 > sv3::liveTraceAmp ? 2 : 1;
        s.note = 64;
        s.hz = 329.63f;
        s.peak = peak;
        for (int c = 0; c < sv3::liveScopeColumns; ++c)
        {
            const auto at = [&](float x) { return static_cast<std::int8_t>(juce::roundToInt(static_cast<float>(swing) * std::sin(juce::MathConstants<float>::twoPi * (2.0f * x / 192.0f + phase)))); };
            const auto a = at(static_cast<float>(c)), b = at(static_cast<float>(c) + 0.9f);
            s.minMax[static_cast<std::size_t>(2 * c)] = std::min(a, b);
            s.minMax[static_cast<std::size_t>(2 * c + 1)] = std::max(a, b);
        }
        return s;
    }

    void traces(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        // every chip chosen in turn: the strip asks the engine for its stage (WP32's codes), and draws the record's scope
        // at its window's peak on the swing
        juce::StringArray seen;
        for (const auto& c : std::vector<PlayStrip::Chip>(strip.chainShown().chips))
        {
            const auto mapName = "chain." + (c.row == 2 ? juce::String("master") : juce::String(c.row == 0 ? "A" : "B")) + "." + (c.block.code.isEmpty() ? juce::String("amp") : c.block.code);
            expect(panel.clickForMcp(mapName).startsWith("Clicked"), mapName);
            const int code = c.row < 2 ? c.row * 16 + c.block.wave : sv3::liveScopeMaster + c.block.wave;
            expectEquals(strip.scopeShown().asked, code, mapName + " asked of the engine");
            sv3::LiveFrame f {};
            f.scope = scopeOf(code, 127, 0.004f); // quiet, still at its own peak
            board.showLive(f, 50.0 + 0.04 * seen.size());
            const auto peaks = strip.tracePeaks();
            expectEquals(static_cast<int>(peaks.size()), 1, "one trace, the scope's");
            if (! peaks.empty())
                expectWithinAbsoluteError(peaks[0], 1.0f, 0.01f, mapName + " " + c.block.name + " at its window's peak");
            seen.add(mapName);
        }
        logMessage("chosen in turn: " + seen.joinIntoString(", "));
        expect(panel.clickForMcp("chain.A.G1").startsWith("Clicked"));
        sv3::LiveFrame f {};
        f.scope = scopeOf(0, 127, 0.9f);
        board.showLive(f, 51.0);
        // the same record again, then one column moved by one step of 127 (a small part of a pixel): nothing repainted
        const int asked = strip.traceRepaints();
        board.showLive(f, 51.04);
        expectEquals(strip.traceRepaints(), asked, "the same trace: not repainted");
        f.scope.minMax[21] = static_cast<std::int8_t>(f.scope.minMax[21] + (f.scope.minMax[21] > 0 ? -1 : 1));
        board.showLive(f, 51.08);
        expectEquals(strip.traceRepaints(), asked, "a column moved by less than half a pixel: not repainted");
        // the layer's other traces moved: the scope reads its own block alone, not repainted
        f.layers[0].traces[2] = wave(127, 0.9f, 0.25f);
        board.showLive(f, 51.12);
        expectEquals(strip.traceRepaints(), asked, "another stage moved: not repainted");
        // the scope's window a quarter cycle on: repainted once
        f.scope = scopeOf(0, 127, 0.9f, 0.25f);
        board.showLive(f, 51.16);
        expectEquals(strip.traceRepaints(), asked + 1, "the scope moved: repainted");
        // silence: flat, at no peak
        board.showLive(sv3::LiveFrame {}, 51.2);
        for (const auto p : strip.tracePeaks())
            expectWithinAbsoluteError(p, 0.0f, 0.001f, "silent: the flat line");
        if (synth.getViewState().lidOpen)
            expect(panel.clickForMcp("view.play").startsWith("Clicked")); // 0.25.0 (D604): the Editor view, the old lid; 0.32.0: hidden by Play's click (one pair)
        panel.frameNow();
    }

    /** A slot's Mode: the setting its descriptor names "mode" with a list; null where it has none. */
    static pv::GenericSlotParameter* modeOf(SynthAudioProcessor& synth, const juce::String& slot)
    {
        for (int n = 1; n <= pv::genericParameterCount; ++n)
            if (auto* p = dynamic_cast<pv::GenericSlotParameter*>(synth.getValueTreeState().getParameter(slot + ".p" + juce::String(n))))
            {
                const auto& d = p->currentDescriptor();
                const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                if (n <= d.usedParams && one.options != nullptr && juce::String(one.id) == "mode")
                    return p;
            }
        return nullptr;
    }

    void modes(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        auto& model = synth.getInterfaceModel();
        const auto font = coolsynth::kit::cssFont(coolsynth::kit::Face::mono, 10.0f);
        const auto chipFont = coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 10.0f); // 0.25.0: the chip's one line
        // the drawn sound (coolsynth-etched-questions-10.html, S2.drawn): A G1 VA, P1 SVF in HP, P2 Ladder in LP24, Amp;
        // B G1 VA, Amp; the master's F1 Delay, F2 Reverb
        setLayer(synth, 0, { "VA", "", "" }, { "SVF", "Ladder", "" }, { "", "", "", "", "", "" });
        setLayer(synth, 1, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        setMaster(synth, { "Delay", "Reverb", "", "", "", "" });
        auto* svf = modeOf(synth, "pA.p1");
        auto* ladder = modeOf(synth, "pA.p2");
        expect(svf != nullptr && ladder != nullptr, "the SVF's and the Ladder's Mode");
        if (svf == nullptr || ladder == nullptr)
            return;
        const auto choose = [](pv::GenericSlotParameter& p, const juce::String& item) { p.setValueNotifyingHost(p.getValueForText(item)); };
        choose(*svf, "HP");
        choose(*ladder, "LP24");
        panel.frameNow();
        // D604: four on A and a master column share the designer's column, links of 20. 0.32.0 (D647): over 70, so not
        // crowded (the narrow padding only at 70 or less)
        expectWithinAbsoluteError(strip.chainShown().chipWidth, liveChipShare(4, 1), 0.01f, "the drawn sound's chips the rows' even share");
        expect(! strip.chainShown().crowded && liveChipShare(4, 1) > 70.0f, "the drawn sound on two rows, over 70: not narrowed");
        const auto* p1 = chipOf(strip, "A.P1");
        const auto* p2 = chipOf(strip, "A.P2");
        expect(p1 != nullptr && p2 != nullptr, "P1 and P2 on the chain");
        if (p1 == nullptr || p2 == nullptr)
            return;
        // 0.25.0 (D604): the designer's one-line chip, its name and its mode on the one line ("SVF · HP")
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        expectEquals(p1->shown, "SVF" + dot + "HP", "P1's name and mode");
        expectEquals(p1->detail, juce::String("HP"), "P1's mode");
        expectEquals(p2->detail, juce::String("LP24"), "P2's mode");
        expectEquals(p2->shown, "Ladder" + dot + "LP24", "P2's name and mode");
        for (const auto& c : strip.chainShown().chips)
        {
            expect(coolsynth::panel::widthOf(chipFont, c.shown) <= c.area.getWidth() - 16.0f + 0.01f, c.card + "'s line inside its chip: " + c.shown);
            // 0.25.0 (D604): a source chip is its numbered name alone ("VA 1"), as his page; no shape word
            const bool withMode = c.block.name == "SVF" || c.block.name == "Ladder";
            expect(withMode == c.detail.isNotEmpty(), c.card + " " + c.block.name + ": a mode only for the SVF and the Ladder (" + c.detail + ")");
        }
        const auto says = strip.pictureSays();
        // 0.11.0 (WP34 bundle 3): the chips by their names, no codes; 0.25.0: the mode in brackets
        expect(says.contains("SVF (HP)") && says.contains("Ladder (LP24)") && ! says.contains("P1 SVF"), "read_screen says the modes: " + says);
        logMessage("the drawn sound: " + says);

        // the mode follows the slot's setting
        choose(*svf, "BP");
        panel.frameNow();
        if (const auto* b = chipOf(strip, "A.P1"))
            expectEquals(b->detail, juce::String("BP"), "P1's mode changed: the chip follows");
        choose(*svf, "HP");
        panel.frameNow();
        if (const auto* b = chipOf(strip, "A.P1"))
            expectEquals(b->detail, juce::String("HP"), "and back");

        // every other type in a slot: no second line
        const auto put = [&](int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            const int index = choice == nullptr ? -1 : type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            if (index >= 0)
                model.setSlotType(0, section, slot, index);
        };
        const auto lines = [&](const juce::String& what)
        {
            panel.frameNow();
            for (const auto& c : strip.chainShown().chips)
            {
                const bool withMode = c.row < 2 && (c.block.name == "SVF" || c.block.name == "Ladder" || c.block.name == "VA");
                expect(withMode == c.block.mode.isNotEmpty(), what + ": " + c.card + " " + c.block.name + " (" + c.block.mode + ")");
                expect(c.detail.isEmpty() || coolsynth::panel::widthOf(font, c.detail) <= c.area.getWidth() - 16.0f + 0.01f, what + ": " + c.card + "'s line inside its chip");
            }
        };
        for (const auto& t : typesOf(synth, "pA.g1.type"))
        {
            put(0, 0, t);
            lines("G1 " + t);
        }
        put(0, 0, "VA");
        for (const auto& t : typesOf(synth, "pA.p1.type"))
        {
            put(1, 0, t);
            lines("P1 " + t);
        }
        put(1, 0, "SVF");
        for (const auto& t : typesOf(synth, "pA.i1.type"))
        {
            put(3, 0, t);
            lines("I1 " + t);
        }
        put(3, 0, "");
        panel.frameNow();
    }
};

static PanelChainTests panelChainTests;

/*
    The envelope marks (WP10, chunk 5): a mark moves through the delay and the hold with the live record's progress,
    stands at the middle of the sustain while a note is held, follows the level through attack, decay and release; the
    global envelope's chip has one by the same rule; the Amp card's little screen has one. The processor and editor live
    on the heap (MSVC Debug frames).
*/
class PanelEnvelopeMarkTests final : public juce::UnitTest
{
public:
    PanelEnvelopeMarkTests() : juce::UnitTest("Panel: the envelope marks", "Interface") {}

    void runTest() override
    {
        namespace screens = coolsynth::panel::screens;
        namespace sources = coolsynth::panel::sources;

        beginTest("The rule: delay and hold move with the progress, the sustain's middle while held, attack and decay by the level; none idle");
        {
            // a chip's box: from 4 to 108, its peak at 6 and its foot at 36 (Sources.cpp)
            const screens::Envelope e { 0.1f, 0.2f, 0.1f, 0.3f, 0.5f, 0.4f, 0.0f, 0.0f, 0.0f };
            const auto at = [&e](int stage, float level, float progress) { return screens::envelopeMark(e, stage, level, progress, 4.0f, 108.0f, 6.0f, 36.0f); };
            expect(! at(0, 0.0f, 0.0f).has_value(), "idle: no mark");
            const auto x = [&at](int stage, float level, float progress) { return at(stage, level, progress).value_or(juce::Point<float>(-100.0f, -100.0f)).x; };
            // the delay: from the start, at the foot, as far through as the progress
            expectWithinAbsoluteError(x(1, 0.0f, 0.0f), 4.0f, 1.0e-4f, "the delay starts at the start");
            const float delayEnd = x(1, 0.0f, 1.0f);
            expect(delayEnd > 4.0f + 1.0f, "the delay has its width");
            expectWithinAbsoluteError(x(1, 0.0f, 0.25f), 4.0f + (delayEnd - 4.0f) * 0.25f, 1.0e-3f, "a quarter through the delay");
            expectWithinAbsoluteError(at(1, 0.0f, 0.25f)->y, 36.0f, 1.0e-4f, "the delay at the foot");
            expectWithinAbsoluteError(x(2, 0.0f, 0.0f), delayEnd, 1.0e-3f, "the attack starts where the delay ends");
            // the hold: at the peak, as far through as the progress
            const float holdStart = x(3, 1.0f, 0.0f), holdEnd = x(3, 1.0f, 1.0f);
            expectWithinAbsoluteError(holdStart, x(2, 1.0f, 0.0f), 1.0e-3f, "the hold starts where the attack ends");
            expect(holdEnd > holdStart + 1.0f, "the hold has its width");
            expectWithinAbsoluteError(x(3, 1.0f, 0.6f), holdStart + (holdEnd - holdStart) * 0.6f, 1.0e-3f, "0.6 through the hold");
            expectWithinAbsoluteError(at(3, 1.0f, 0.6f)->y, 6.0f, 1.0e-4f, "the hold at the peak");
            // the sustain: the middle of its plateau whatever the progress, at the sustain's level
            const float sustainStart = x(4, 0.5f, 0.0f), releaseStart = x(6, 0.5f, 0.0f);
            expect(releaseStart > sustainStart + 4.0f, "the sustain has its width (a fifth)");
            expectWithinAbsoluteError(x(5, 0.5f, 0.0f), (sustainStart + releaseStart) * 0.5f, 1.0e-3f, "held: the middle of the sustain");
            expectWithinAbsoluteError(x(5, 0.5f, 0.9f), (sustainStart + releaseStart) * 0.5f, 1.0e-3f, "held: the middle, whatever the record says");
            expectWithinAbsoluteError(at(5, 0.5f, 0.0f)->y, 36.0f - 0.5f * 30.0f, 1.0e-4f, "held: at the sustain's level");
            // the attack along its level: halfway up is halfway across (no curve)
            expectWithinAbsoluteError(x(2, 0.5f, 0.0f), (delayEnd + holdStart) * 0.5f, 1.0e-3f, "mid-attack by its level");
        }

        beginTest("The global envelope's mark: the record's stage, level and progress, as a voice's");
        {
            const auto* genv = sources::find("genv");
            expect(genv != nullptr, "the Global Env chip");
            if (genv != nullptr)
            {
                sources::Settings settings;
                settings.envelope = { 0.1f, 0.2f, 0.1f, 0.3f, 0.5f, 0.4f, 0.0f, 0.0f, 0.0f };
                sv3::LiveLayer live {};
                expect(sources::markOf(*genv, settings, live, 112.0f).type == sources::Mark::Type::none, "idle: no mark");
                live.globalEnvelopeStage = 5;
                live.globalEnvelope = 0.5f;
                const auto held = sources::markOf(*genv, settings, live, 112.0f);
                const auto want = screens::envelopeMark(settings.envelope, 5, 0.5f, 0.0f, 4.0f, 108.0f, 6.0f, 36.0f);
                expect(held.type == sources::Mark::Type::dot && want.has_value() && held.at.getDistanceFrom(*want) < 1.0e-3f, "held: a dot at the middle of its sustain");
                live.globalEnvelopeStage = 3;
                live.globalEnvelope = 1.0f;
                live.globalEnvelopeProgress = 0.25f;
                const auto hold = sources::markOf(*genv, settings, live, 112.0f);
                const auto wantHold = screens::envelopeMark(settings.envelope, 3, 1.0f, 0.25f, 4.0f, 108.0f, 6.0f, 36.0f);
                expect(hold.type == sources::Mark::Type::dot && wantHold.has_value() && hold.at.getDistanceFrom(*wantHold) < 1.0e-3f, "a quarter through its hold");
            }
        }

        beginTest("On the panel: the chips' marks through delay, hold and sustain, the global envelope's chip, the Amp card's screen");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        synth->getViewState().selectedModulator = "env1";
        synth->getViewState().modulatorRowFolded = false;
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& rack = board.rack();
        auto& strip = rack.strip();
        auto& state = synth->getValueTreeState();
        // 0.25.0 (D604): the Editor view (the old lid) shown, as it may start
        if (! synth->getViewState().lidOpen)
            expect(panel->clickForMcp("view.editor").startsWith("Clicked"));
        // Env 1, Env 3 and the global envelope with every stage 200 ms, a delay and a hold to move through (each a fifth of
        // the four fifths the times share: 13 px or more on a chip, 9 on the Amp EG's glass); Env 3 and the global one used.
        // 0.11.0 (WP34): Env 1 has no chip (its mark is the Amp EG card's screen, below); the chips' rule on Env 3's chip
        const auto setUnits = [this, &state](const juce::String& id, float units)
        {
            auto* p = state.getParameter(id);
            expect(p != nullptr, "a parameter " + id);
            if (p != nullptr)
                p->setValueNotifyingHost(p->convertTo0to1(units));
        };
        for (const char* field : { "delay", "attack", "hold", "decay", "release" })
        {
            setUnits(pv::envelopeParameterId(pv::Part::a, 1, field), 200.0f);
            setUnits(pv::envelopeParameterId(pv::Part::a, 3, field), 200.0f);
            setUnits(pv::globalEnvelopeParameterId(pv::Part::a, field), 200.0f);
        }
        setUnits(pv::envelopeParameterId(pv::Part::a, 1, "sustain"), 0.5f); // the global envelope's is 1 as it comes
        setUnits(pv::envelopeParameterId(pv::Part::a, 3, "sustain"), 0.5f);
        setUnits(pv::globalEnvelopeParameterId(pv::Part::a, "sustain"), 0.5f);
        for (const char* key : { "env3", "genv" })
            if (! strip.used(chipIndex(key)))
                if (const auto* s = sources::find(key))
                    (void) synth->getModRoutings().add(0, s->id, "pA.g1.p1", 0.1f);
        panel->frameNow();
        expect(strip.used(chipIndex("env3")) && strip.used(chipIndex("genv")), "Env 3 and Global Env used");
        expect(strip.shown(chipIndex("env3")) && strip.shown(chipIndex("genv")), "their chips shown");

        double seconds = 80.0;
        const auto chipX = [&](const juce::String& key, auto set) -> float
        {
            auto f = madeUpRecord();
            set(f.layers[0]);
            board.showLive(f, seconds += 0.1);
            const auto m = strip.markArea(chipIndex(key));
            return m.has_value() ? m->toFloat().getCentreX() : -100.0f;
        };
        const auto env3 = [&](int stage, float level, float progress)
        {
            return chipX("env3", [=](sv3::LiveLayer& l) { l.envelopeStage[2] = stage; l.envelopeLevel[2] = level; l.envelopeProgress[2] = progress; });
        };
        const auto global = [&](int stage, float level, float progress)
        {
            return chipX("genv", [=](sv3::LiveLayer& l) { l.globalEnvelopeStage = stage; l.globalEnvelope = level; l.globalEnvelopeProgress = progress; });
        };
        for (const auto& [what, markAt] : { std::pair<juce::String, std::function<float(int, float, float)>> { "Env 3", env3 },
                                            std::pair<juce::String, std::function<float(int, float, float)>> { "Global Env", global } })
        {
            const float delay0 = markAt(1, 0.0f, 0.0f), delayHalf = markAt(1, 0.0f, 0.5f), delay1 = markAt(1, 0.0f, 1.0f);
            expect(delay0 > 0.0f && delay1 > delay0 + 2.0f, what + ": the mark moves through the delay: " + juce::String(delay0) + " to " + juce::String(delay1));
            expectWithinAbsoluteError(delayHalf, (delay0 + delay1) * 0.5f, 1.0f, what + ": halfway through the delay");
            const float hold0 = markAt(3, 1.0f, 0.0f), holdHalf = markAt(3, 1.0f, 0.5f), hold1 = markAt(3, 1.0f, 1.0f);
            expect(hold0 > 0.0f && hold1 > hold0 + 2.0f, what + ": the mark moves through the hold: " + juce::String(hold0) + " to " + juce::String(hold1));
            expectWithinAbsoluteError(holdHalf, (hold0 + hold1) * 0.5f, 1.0f, what + ": halfway through the hold");
            // the sustain's ends from a decay done (level 0, past the sustain: its end) and a release not begun (level 1)
            const float sustainStart = markAt(4, 0.0f, 0.0f), releaseStart = markAt(6, 1.0f, 0.0f), held = markAt(5, 0.5f, 0.0f);
            expect(releaseStart > sustainStart + 4.0f, what + ": the sustain has its width");
            expectWithinAbsoluteError(held, (sustainStart + releaseStart) * 0.5f, 1.0f, what + ": held, at the middle of the sustain");
            expect(markAt(0, 0.0f, 0.0f) < 0.0f, what + ": idle, no mark");
        }

        // the Amp card's screen: envelope 1, by the same rule, on its glass
        const auto ampMark = [&](int stage, float level, float progress)
        {
            auto f = madeUpRecord();
            f.layers[0].envelopeStage[0] = stage;
            f.layers[0].envelopeLevel[0] = level;
            f.layers[0].envelopeProgress[0] = progress;
            board.showLive(f, seconds += 0.1);
            return rack.screenMarkOf(0, 3);
        };
        const juce::Rectangle<float> glass { 9.0f, 35.0f, 68.0f, 70.0f }; // the card's little screen
        if (const auto m = ampMark(5, 0.5f, 0.0f))
        {
            expect(glass.contains(*m), "the Amp card's mark on its glass: " + m->toString());
            const auto start = ampMark(4, 0.0f, 0.0f), end = ampMark(6, 1.0f, 0.0f);
            expect(start.has_value() && end.has_value() && end->x > start->x + 2.0f, "the Amp's sustain has its width");
            if (start.has_value() && end.has_value())
                expectWithinAbsoluteError(m->x, (start->x + end->x) * 0.5f, 0.5f, "the Amp card's mark held at the middle of the sustain");
            const auto d0 = ampMark(1, 0.0f, 0.0f), dHalf = ampMark(1, 0.0f, 0.5f), d1 = ampMark(1, 0.0f, 1.0f);
            expect(d0.has_value() && dHalf.has_value() && d1.has_value() && d1->x > d0->x + 1.0f, "the Amp card's mark moves through the delay");
            if (d0.has_value() && dHalf.has_value() && d1.has_value())
                expectWithinAbsoluteError(dHalf->x, (d0->x + d1->x) * 0.5f, 0.5f, "halfway through the delay");
            expect(! ampMark(0, 0.0f, 0.0f).has_value(), "the Amp card: idle, no mark");
        }
        else
            expect(false, "the Amp card's mark while held");

        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelEnvelopeMarkTests panelEnvelopeMarkTests;

/* 0.10.2 (WP32 bundle 2): the chain chips' level bars from the live record's meters, their states, what they repaint,
   the hint line's words, the widths with "Silent", the crowded short chips and the contrast of every new colour. Fed
   with made-up records of known levels, as the other live tests are. */
class PanelLevelBarTests final : public juce::UnitTest
{
public:
    PanelLevelBarTests() : juce::UnitTest("Panel: the chips' level bars", "Interface") {}

    using PlayStrip = coolsynth::panel::PlayStrip;
    using LevelBar = coolsynth::panel::LevelBar;
    using State = LevelBar::State;

    static float voiceAt(float db) { return coolsynth::panel::levels::voiceFullScale * juce::Decibels::decibelsToGain(db); }
    static float busAt(float db) { return coolsynth::panel::levels::busFullScale * juce::Decibels::decibelsToGain(db); }

    void runTest() override
    {
        namespace lv = coolsynth::panel::levels;
        beginTest("The reference levels: -48 to +6 dB straight, -6 dB at 77.8 %; a bar rises at once, falls 20 dB in 1.7 s, holds its peak 1 s, is silent after half a second");
        {
            expectWithinAbsoluteError(lv::barFraction(-6.0f), 42.0f / 54.0f, 1.0e-5f, "-6 dB at 77.8 % of the bar");
            expectWithinAbsoluteError(lv::barFraction(-48.0f), 0.0f, 1.0e-6f, "the left end");
            expectWithinAbsoluteError(lv::barFraction(6.0f), 1.0f, 1.0e-6f, "the right end");
            expectWithinAbsoluteError(lv::dbOf(1.0f, lv::voiceFullScale), -6.02f, 0.01f, "a voice stage at 1.0: -6 dB, where amber starts (WP32)");
            LevelBar bar;
            expect(bar.state() == State::rest, "new: at rest");
            bar.show(voiceAt(-9.0f), lv::voiceFullScale, true, 0.0);
            expect(bar.state() == State::lit, "-9 dB a voice: lit");
            expectWithinAbsoluteError(bar.levelDb(), -9.0f, 0.01f, "at once");
            bar.show(voiceAt(-1.0f), lv::voiceFullScale, true, 0.1);
            expect(bar.state() == State::hard, "-1 dB: hard");
            bar.show(0.0f, lv::voiceFullScale, false, 0.95);
            expectWithinAbsoluteError(bar.levelDb(), -11.0f, 0.05f, "falls 10 dB in 0.85 s");
            expectWithinAbsoluteError(bar.peakDb(), -1.0f, 0.01f, "its peak held within the second");
            bar.show(0.0f, lv::voiceFullScale, false, 1.6);
            expectWithinAbsoluteError(bar.peakDb(), -1.0f - lv::fallDbPerSecond * 0.65f, 0.05f, "then the peak falls at the bar's rate");
            bar.show(0.0f, lv::voiceFullScale, false, 10.0);
            expect(bar.state() == State::rest, "nothing playing and fallen: at rest");
            bar.show(0.0f, lv::voiceFullScale, true, 10.1);
            bar.show(0.0f, lv::voiceFullScale, true, 10.5);
            expect(bar.state() != State::silent, "quiet for 0.4 s: not silent yet");
            bar.show(0.0f, lv::voiceFullScale, true, 10.6);
            expect(bar.state() == State::silent, "quiet for half a second while notes play: silent");
            bar.show(voiceAt(-20.0f), lv::voiceFullScale, true, 10.7);
            expect(bar.state() == State::lit, "sounding again: lit");
            expectWithinAbsoluteError(lv::dbOf(busAt(-12.0f), lv::busFullScale), -12.0f, 0.01f, "a bus stage in dBFS");
        }

        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& strip = board.playStrip();
        auto& map = board.map();
        board.setNotice({}, 0);
        // WP32's typical chain: A two VAs into a Ladder, its LoFi; B a VA into an SVF, its Chorus; the master's Delay and Reverb
        setLayer(*synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        setLayer(*synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        setMaster(*synth, { "Delay", "Reverb", "", "", "", "" });
        panel->frameNow();
        // D604: five on A and a master column share the row evenly, the chips over 70 (8 of padding). 0.32.0 (D647):
        // "crowded" is the narrow padding alone (70 or less), so a share over 70 is not crowded
        expect(! strip.chainShown().crowded && strip.chainShown().chipWidth > 70.0f
                   && std::abs(strip.chainShown().chipWidth - liveChipShare(5, 1)) < 0.01f,
               "the typical chain on two rows: " + strip.pictureSays());

        beginTest("A known sound: each chip reads its stage's state; voice stages in voice units, from the Amp on dBFS");
        // A plays; G1 at -13 dB a voice, G2 quiet, the Ladder at -1 then -3 (hot), the Amp at -12 dBFS, LoFi at -13; the
        // master's Delay at -12, its Reverb at -3 (hot); B has no voice
        sv3::LiveFrame f {};
        f.layers[0].voices = 2;
        auto& a = f.meters.layerStage[0];
        a[0] = voiceAt(-13.0f);
        a[1] = 0.0f;
        a[3] = voiceAt(-1.0f);
        a[6] = busAt(-12.0f);
        a[7] = busAt(-13.0f);
        f.meters.masterStage[0] = busAt(-12.0f);
        f.meters.masterStage[1] = busAt(-3.0f);
        double now = 200.0;
        board.showLive(f, now);
        a[3] = voiceAt(-3.0f);
        for (int i = 0; i < 3; ++i)
            board.showLive(f, now += 0.2);
        const auto expectBar = [&](const juce::String& card, State state, float level, bool voice)
        {
            const auto r = strip.barOf(card);
            expect(r.has_value(), card + ": a chip");
            if (! r.has_value())
                return;
            expect(r->state == state, card + ": " + LevelBar::nameOf(r->state) + ", wanted " + LevelBar::nameOf(state));
            expect(r->voice == voice, card + (voice ? ": a voice stage" : ": a bus stage"));
            if (state == State::lit || state == State::hard)
                expectWithinAbsoluteError(r->levelDb, level, 0.1f, card + "'s level");
        };
        expectBar("A.G1", State::lit, -13.0f, true);
        expectBar("A.G2", State::silent, 0.0f, true);
        expectBar("A.P1", State::hard, -3.0f, true);
        expectBar("A.AMP", State::lit, -12.0f, false);
        expectBar("A.I1", State::lit, -13.0f, false);
        expectBar("M.F1", State::lit, -12.0f, false);
        expectBar("M.F2", State::hard, -3.0f, false);
        for (const auto* card : { "B.G1", "B.P1", "B.AMP", "B.I1" })
            expectBar(card, State::rest, 0.0f, juce::String(card) != "B.AMP" && juce::String(card) != "B.I1");
        if (const auto p1 = strip.barOf("A.P1"))
            expectWithinAbsoluteError(p1->peakDb, -1.0f, 0.1f, "the Ladder's peak held at -1 dB");
        // 0.11.0 (WP34 bundle 3): G2 by its name, the second VA in A, "VA 2"; 0.25.0 (D604): one line, no "Silent" word,
        // its name dimmed; the only silent stage
        {
            const auto says = strip.pictureSays();
            const juce::String silentWords("(silent: dimmed)");
            expect(says.fromFirstOccurrenceOf("VA 2", false, false).upToFirstOccurrenceOf("Ladder", false, false).contains(silentWords)
                       && says.indexOf(silentWords) == says.lastIndexOf(silentWords),
                   says);
        }
        {
            const auto screen = panel->describeForMcp();
            const auto lineOf = [&](const juce::String& start) { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
            expect(lineOf("  chain.A.P1: ").contains("bar hard: level -3.0 dB a voice, peak -1.0 dB"), lineOf("  chain.A.P1: "));
            expect(lineOf("  chain.A.amp: ").contains("bar lit: level -12.0 dB, peak -12.0 dB"), lineOf("  chain.A.amp: "));
            expect(lineOf("  chain.A.G2: ").contains("bar silent"), lineOf("  chain.A.G2: "));
            expect(lineOf("  chain.B.G1: ").contains("bar rest"), lineOf("  chain.B.G1: "));
            expect(lineOf("  chain.master.F2: ").contains("bar hard: level -3.0 dB, peak -3.0 dB"), lineOf("  chain.master.F2: "));
        }

        beginTest("The hint line pointing at a chip: its level, its peak, what follows it and whether that bends (WP32's words)");
        {
            const auto hintAt = [&](const juce::String& part)
            {
                board.pointAtForTesting(map.find(part));
                return board.hintLine().says();
            };
            expectEquals(hintAt("chain.A.P1"), juce::String("Ladder: -3 dB a voice, peak -1 dB: hot. Goes on to the Amp and LoFi; nothing after it bends, "
                                                            "so it is heard as the Ladder's own drive."));
            expectEquals(hintAt("chain.A.G1"), juce::String("VA: -13 dB a voice, peak -13 dB. Goes on to the Ladder, the Amp and LoFi; the Ladder after it bends."));
            expectEquals(hintAt("chain.A.amp"), juce::String("Amp: -12 dB, peak -12 dB. Goes on to LoFi; nothing after it bends."));
            expectEquals(hintAt("chain.A.I1"), juce::String("LoFi: -13 dB, peak -13 dB. Goes on to Delay and Reverb; Delay after it bends."));
            expectEquals(hintAt("chain.master.F2"), juce::String("Reverb: -3 dB, peak -3 dB: hot. Goes on to the output; only its soft clip bends, past -1.9 dB."));
            expectEquals(hintAt("chain.A.G2"), juce::String("VA: silent, under -60 dB a voice while notes play."));
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            // 0.11.0 (WP34 bundle 3): the chip by its name, "B · SVF"
            expectEquals(hintAt("chain.B.P1"), "B" + dot + "SVF" + dot + "click: scope and edit", "at rest: its click's words");
            board.pointAtForTesting(nullptr);
        }

        beginTest("Only what moved repaints: a chip's bar rows when it moved a pixel or changed state; nothing on a frame that moved nothing");
        {
            auto& repaints = board.repaints();
            board.showLive(f, now += 0.033);
            repaints.forget();
            board.showLive(f, now += 0.033);
            int chipAreas = 0;
            for (std::size_t k = 0; k < repaints.since().size(); ++k)
                chipAreas += repaints.since()[k]->getParentComponent() == &strip && repaints.since()[k] != &strip ? 1 : 0;
            expectEquals(chipAreas, 0, "a frame of the same levels: no chip repainted");
            for (const auto* c : repaints.since())
                expect(c != &strip, "and the strip's kept image not made again");
            repaints.forget();
            a[3] = voiceAt(-20.0f); // the Ladder drops: it falls 2.4 dB, its peak held
            a[0] = voiceAt(-6.5f);  // G1 rises
            board.showLive(f, now += 0.2);
            juce::StringArray asked;
            for (std::size_t k = 0; k < repaints.since().size(); ++k)
            {
                auto* c = repaints.since()[k];
                const auto area = repaints.areasSince()[k];
                expect(c != &strip, "the strip itself not repainted");
                if (c->getParentComponent() != &strip)
                    continue;
                asked.add(c->getTitle());
                // 0.25.0 (D604): the bar at 29, 4 high, its rows 2 more each way
                expect(area.getHeight() <= 8 && area.getY() >= 27, c->getTitle() + ": its bar's rows only, " + area.toString());
            }
            expectEquals(asked.size(), 2, "the two chips that moved: " + asked.joinIntoString(", "));
            a[0] = voiceAt(-13.0f);
            a[3] = voiceAt(-3.0f);
        }

        beginTest("Notes stopping: the bars fall at the meter's rate, the ticks fall after their second, then rest and the click's words");
        {
            sv3::LiveFrame quiet {};
            const double from = now;
            const float before = strip.barOf("A.G1") ? strip.barOf("A.G1")->levelDb : 0.0f;
            board.showLive(quiet, now = from + 0.85);
            if (const auto g1 = strip.barOf("A.G1"))
                expectWithinAbsoluteError(g1->levelDb, before - 10.0f, 0.05f, "G1 10 dB lower 0.85 s on");
            expect(! strip.pictureSays().contains("silent"), "no note: nothing silent");
            board.showLive(quiet, now = from + 8.0);
            for (const auto& c : strip.chainShown().chips)
                if (const auto r = strip.barOf(c.card))
                    expect(r->state == State::rest, c.card + " at rest");
            board.pointAtForTesting(map.find("chain.A.P1"));
            expect(board.hintLine().says().endsWith("click: scope and edit"), board.hintLine().says());
            board.pointAtForTesting(nullptr);
            // no record at all (the host stopped calling): the same, by the strip's rest
            board.showLive(f, now += 0.1);
            strip.rest(now += 8.0);
            if (const auto r = strip.barOf("A.P1"))
                expect(r->state == State::rest, "rest with no record");
        }

        // 0.25.0 (D604): the designer's one-line chip has no "Silent" word (the name dims), so no chip is sized by it
        beginTest("The typical chain's chips the rows' even share (D604: five on A and one master column); the bar inside the 2 px edge and the 8 of padding, at 29, 4 high (0.25.0: the designer's 42 high chip)");
        {
            for (const auto& c : strip.chainShown().chips)
            {
                expectWithinAbsoluteError(c.area.getWidth(), liveChipShare(5, 1), 0.01f, c.card + ": " + juce::String(c.area.getWidth(), 1) + " wide");
                const auto bar = PlayStrip::barTrackArea(c.area, false);
                expectWithinAbsoluteError(bar.getY() - c.area.getY(), 29.0f, 0.01f, c.card + "'s bar at 29");
                expectWithinAbsoluteError(bar.getHeight(), 4.0f, 0.01f, "4 high");
                expectWithinAbsoluteError(bar.getX() - c.area.getX(), 10.0f, 0.01f, "10 in");
                expectWithinAbsoluteError(c.area.getRight() - bar.getRight(), 10.0f, 0.01f, "and 10 from its right");
            }
        }

        beginTest("The crowded chain's narrowed chips: the bar at 29, 4 high, 5 in (the edge and 3 of padding); their states read the same");
        {
            setLayer(*synth, 0, { "Wavetable", "FM4", "Noise" }, { "Ladder", "Formant", "Folder" }, { "Compressor", "Flanger", "Phaser", "Chorus", "Delay", "Reverb" });
            setLayer(*synth, 1, { "Sample", "Grain", "Chip" }, { "SVF", "Comb", "Crusher" }, { "Drive", "LoFi", "Stutter", "Pitch", "Room", "Compressor" });
            setMaster(*synth, { "EQ", "Compressor", "Flanger", "Stutter", "Delay", "Drive" });
            panel->frameNow();
            expect(strip.chainShown().crowded, "every slot filled: crowded");
            sv3::LiveFrame c {};
            c.layers[0].voices = c.layers[1].voices = 1;
            for (std::size_t l = 0; l < 2; ++l)
                for (std::size_t s = 0; s < 13; ++s)
                    c.meters.layerStage[l][s] = s < 6 ? voiceAt(-14.0f) : busAt(-14.0f);
            c.meters.layerStage[0][2] = 0.0f;          // A's Noise quiet
            c.meters.layerStage[1][3] = voiceAt(-2.0f); // B's SVF hot
            for (auto& m : c.meters.masterStage)
                m = busAt(-12.0f);
            c.meters.masterStage[5] = busAt(-3.0f);   // the master's Drive hot
            for (int i = 0; i < 4; ++i)
                board.showLive(c, now += 0.2);
            expectBar("A.G3", State::silent, 0.0f, true);
            expectBar("B.P1", State::hard, -2.0f, true);
            expectBar("M.F6", State::hard, -3.0f, false);
            expectBar("A.I3", State::lit, -14.0f, false);
            expect(strip.pictureSays().contains("(silent: dimmed)"), strip.pictureSays()); // 0.25.0: no dotted bar, the name dims
            for (const auto& chip : strip.chainShown().chips)
            {
                const auto bar = PlayStrip::barTrackArea(chip.area, true);
                expect(chip.area.getWidth() <= 70.0f, chip.card + " narrowed: " + juce::String(chip.area.getWidth(), 1));
                expect(std::abs(bar.getY() - chip.area.getY() - 29.0f) < 0.01f && std::abs(bar.getHeight() - 4.0f) < 0.01f
                           && std::abs(bar.getX() - chip.area.getX() - 5.0f) < 0.01f,
                       chip.card + "'s narrowed bar: " + bar.toString());
            }
            board.showLive(sv3::LiveFrame {}, now += 10.0);
        }

        beginTest("Every new colour pair at 3 to 1 or more, both looks (WP32 \"The colours added\")");
        for (const bool ice : { false, true })
        {
            const auto p = ice ? coolsynth::kit::ice() : coolsynth::kit::fresh();
            const auto look = juce::String(ice ? "Ice" : "Fresh");
            juce::StringArray said;
            const auto pair = [&](const juce::String& what, juce::Colour fg, juce::Colour bg, float least = 3.0f)
            {
                const float r = coolsynth::kit::contrastRatio(fg, bg);
                said.add(what + " " + juce::String(r, 2));
                expect(r >= least, look + ": " + what + " " + juce::String(r, 2) + " to 1");
            };
            // 0.25.0 (D604, the designer's chip): the fill grey (levelFill), all of it amber past -6 dB, the peak 2 wide in
            // the tick's white, on the track; the chip's ground the top card's well; no notch, no tinted zone, no -6 dB
            // mark, no silent dots, no "Silent" word (a silent stage's name dims)
            const auto chipGround = coolsynth::kit::topCard::coloursOf(p).wellGround;
            pair("the fill on its track", p.levelFill, p.barTrack);         // 0.25.0: check on the first run
            pair("amber past -6 dB on its track", p.barAmber, p.barTrack);  // 0.25.0: check on the first run
            pair("the peak tick on the track", p.barTick, p.barTrack);
            pair("a silent name on the chip (text)", p.wellDim, chipGround, 4.5f); // 0.25.0: check on the first run
            logMessage(look + ": " + said.joinIntoString(", "));
        }

        board.showLive(sv3::LiveFrame {}, now += 10.0);
        while (synth->undo())
            ;
        editor.reset();
    }

    /** A layer's slots set by type name (an empty name empties the slot): sources, filters and shapers, inserts. */
    void setLayer(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        auto& model = synth.getInterfaceModel();
        const auto put = [&](int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(layer, section, slot, std::max(0, index));
        };
        for (int i = 0; i < 3; ++i)
        {
            put(0, i, sources[i]);
            put(1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(3, i, inserts[i]);
    }

    void setMaster(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        auto& model = synth.getInterfaceModel();
        for (int i = 0; i < 6; ++i)
        {
            const auto slots = model.slotsOf(3, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(6 + i)].typeId));
            expect(choice != nullptr);
            if (choice == nullptr)
                continue;
            const int index = effects[i].isEmpty() ? 0 : choice->choices.indexOf(effects[i]);
            expect(index >= 0, "the type " + effects[i]);
            model.setSlotType(0, 3, 6 + i, std::max(0, index));
        }
    }
};

static PanelLevelBarTests panelLevelBarTests;

/* 0.10.2 (WP32 bundle 3): the scope on the strip. What it asks the engine for (a chip chosen, "→ Out", the layer in
   view, the default), its head, the words under its box, its 192 columns, what it repaints, read_screen and the contrast
   of its colours. Fed with made-up records, as the other live tests are. */
class PanelScopeTests final : public juce::UnitTest
{
public:
    PanelScopeTests() : juce::UnitTest("Panel: the scope", "Interface") {}

    using PlayStrip = coolsynth::panel::PlayStrip;

    static sv3::LiveScope scopeOf(int stage, int who, int note, float hz, int swing, float phase = 0.0f)
    {
        sv3::LiveScope s;
        s.stage = stage;
        s.who = who;
        s.note = note;
        s.hz = hz;
        s.peak = 0.25f;
        for (int c = 0; c < sv3::liveScopeColumns; ++c)
        {
            const auto at = [&](float x) { return static_cast<std::int8_t>(juce::roundToInt(static_cast<float>(swing) * std::sin(juce::MathConstants<float>::twoPi * (2.0f * x / 192.0f + phase)))); };
            const auto a = at(static_cast<float>(c)), b = at(static_cast<float>(c) + 0.9f);
            s.minMax[static_cast<std::size_t>(2 * c)] = std::min(a, b);
            s.minMax[static_cast<std::size_t>(2 * c + 1)] = std::max(a, b);
        }
        return s;
    }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("WP32's typical chain on the strip, layer A in view"); // before the first expect: the runner has no result yet
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& strip = board.playStrip();
        auto& map = board.map();
        auto& view = synth->getViewState();
        board.setNotice({}, 0);
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // WP32's typical chain: A two VAs into a Ladder, its LoFi; B a VA into an SVF, its Chorus; the master's Delay and Reverb
        setLayer(*synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        setLayer(*synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        setMaster(*synth, { "Delay", "Reverb", "", "", "", "" });
        panel->frameNow();
        // 0.25.0 (D604): the Editor view (the old lid) hidden; a tab shows it, as the lid opened. 0.32.0 (D647): Play and
        // Editor are one pair, so Play's click hides the Editor (a click on the lit Editor keeps it)
        const auto lidShut = [&]
        {
            if (view.lidOpen)
                expect(panel->clickForMcp("view.play").startsWith("Clicked"));
            panel->frameNow();
        };
        const auto toTab = [&](const char* tab)
        {
            if (! view.lidOpen)
                expect(panel->clickForMcp("view.editor").startsWith("Clicked"));
            expect(panel->clickForMcp(tab).startsWith("Clicked"), tab);
            lidShut();
        };
        toTab("tab.layerA");

        beginTest("Nothing chosen: the default, the newest voice after the Amp of the layer in view (WP32's settled default)");
        {
            expect(strip.chosenStage().isEmpty(), "nothing chosen: " + strip.chosenStage());
            auto r = strip.scopeShown();
            expectEquals(r.asked, -1, "the default asked");
            expectEquals(r.layer, 0, "layer A in view");
            expectEquals(r.head, "Scope" + dot + "A" + dot + "Amp");
            expectEquals(r.whoWords, juce::String("Newest voice"));
            toTab("tab.layerB");
            r = strip.scopeShown();
            expectEquals(r.layer, 1, "layer B in view");
            expectEquals(r.head, "Scope" + dot + "B" + dot + "Amp", "the head follows the layer in view");
            toTab("tab.layerA");
        }

        beginTest("A chip chosen asks for its stage: layer x 16 + G1 .. I6, 32 + the master slot; a click on the scope the main output, 48");
        {
            struct Case
            {
                const char* name;
                int code;
                const char* stage;
                const char* who;
            };
            for (const auto& c : { Case { "chain.A.G1", 0, "A \xc2\xb7 VA", "Newest voice" }, Case { "chain.A.P1", 3, "A \xc2\xb7 Ladder", "Newest voice" },
                                   Case { "chain.A.amp", 6, "A \xc2\xb7 Amp", "Newest voice" }, Case { "chain.A.I1", 7, "A \xc2\xb7 LoFi", "All voices" },
                                   Case { "chain.B.G1", 16, "B \xc2\xb7 VA", "Newest voice" }, Case { "chain.B.P1", 19, "B \xc2\xb7 SVF", "Newest voice" },
                                   Case { "chain.B.I1", 23, "B \xc2\xb7 Chorus", "All voices" }, Case { "chain.master.F1", 32, "Master \xc2\xb7 Delay", "All voices" },
                                   Case { "chain.master.F2", 33, "Master \xc2\xb7 Reverb", "All voices" } })
            {
                expect(panel->clickForMcp(c.name).startsWith("Clicked"), c.name);
                panel->frameNow();
                const auto r = strip.scopeShown();
                expectEquals(r.asked, c.code, juce::String(c.name) + " asks");
                expectEquals(r.head, "Scope" + dot + juce::String(juce::CharPointer_UTF8(c.stage)), juce::String(c.name) + "'s head");
                expectEquals(r.whoWords, juce::String(c.who), juce::String(c.name) + "'s who");
                // 0.25.0 (D604): the head is no longer drawn (its words on the hint line), so no width to fit
                logMessage(juce::String(c.name) + ": " + r.head + ", " + r.whoWords);
            }
            lidShut();
            // 0.25.0 (D604): "→ Out" left the chain; a click on the scope shows the main output
            expect(map.find("chain.out") == nullptr, "no Out on the chain");
            auto* scope = map.find("scope");
            expect(scope != nullptr && scope->isVisible(), "the scope, its click the output");
            expect(panel->clickForMcp("scope").startsWith("Clicked"), "the scope clicked");
            panel->frameNow();
            const auto r = strip.scopeShown();
            expectEquals(r.asked, sv3::liveScopeOutput, "the scope's click asks for the main output");
            expectEquals(strip.chosenStage(), PlayStrip::outputCard);
            expectEquals(r.head, "Scope" + dot + "Output");
            expectEquals(r.whoWords, juce::String("All voices"));
            expect(! view.lidOpen, "the scope's click opens no card");
            expect(valueOf(board, "scope").contains("chosen by a click on the scope"), valueOf(board, "scope"));
            // the master's effects gone: the scope's click is always there, the output stays chosen
            setMaster(*synth, { "", "", "", "", "", "" });
            panel->frameNow();
            expectEquals(strip.chosenStage(), PlayStrip::outputCard, "no master effects: the output stays chosen");
            expectEquals(strip.scopeShown().asked, sv3::liveScopeOutput, "still the main output");
            setMaster(*synth, { "Delay", "Reverb", "", "", "", "" });
            panel->frameNow();
            // the padlock (D604; 0.29.0, the designer's note, item 2): locked, it pins the module: a click on the scope or
            // on another chip leaves the scope on it, and a record still moves the trace
            expect(map.find("scope.lock") != nullptr, "the scope's padlock");
            expect(panel->clickForMcp("chain.A.P1").startsWith("Clicked"));
            lidShut();
            expect(panel->clickForMcp("scope.lock").startsWith("Clicked"));
            panel->frameNow();
            expect(strip.scopeLocked(), "locked");
            const auto chosenBefore = strip.chosenStage();
            const int askedBefore = strip.scopeShown().asked;
            expect(chosenBefore.isNotEmpty() && chosenBefore != PlayStrip::outputCard, "A's P1 chosen: " + chosenBefore);
            expect(panel->clickForMcp("scope").startsWith("Clicked"));
            panel->frameNow();
            expectEquals(strip.chosenStage(), chosenBefore, "locked: the scope's click chooses nothing");
            expect(panel->clickForMcp("chain.A.G1").startsWith("Clicked"));
            lidShut();
            expectEquals(strip.chosenStage(), chosenBefore, "locked: another chip leaves the scope on the locked module");
            expectEquals(strip.scopeShown().asked, askedBefore, "locked: the same stage asked");
            expect(valueOf(board, "scope").contains("Locked to A" + dot + "Ladder"), valueOf(board, "scope"));
            expect(valueOf(board, "scope.lock").contains("locked to A" + dot + "Ladder"), valueOf(board, "scope.lock"));
            expect(valueOf(board, "scope.lock").contains("the trace live"), valueOf(board, "scope.lock"));
            board.showLive(sv3::LiveFrame {}, 289.9);
            const int repaintsLocked = strip.traceRepaints();
            {
                sv3::LiveFrame f {};
                f.scope = scopeOf(3, 1, 64, 329.63f, 120);
                board.showLive(f, 290.0);
            }
            expect(strip.traceRepaints() > repaintsLocked, "locked: a record still moves the trace");
            expect(panel->clickForMcp("scope.lock").startsWith("Clicked"));
            panel->frameNow();
            expect(! strip.scopeLocked(), "unlocked");
            expectEquals(strip.chosenStage(), juce::String("A.G1"), "unlocked: the chosen chip on the scope again");
            board.showLive(sv3::LiveFrame {}, 290.5);
        }

        // 0.25.0 (D604): no line under the box; its words on the scope's hint line
        beginTest("The scope's words (its hint line): the note and its frequency, synced or free-running; \"on\" for all voices; at rest \"No note\"");
        {
            expect(panel->clickForMcp("chain.A.P1").startsWith("Clicked"));
            lidShut();
            sv3::LiveFrame f {};
            double now = 300.0;
            f.scope = scopeOf(3, 1, 64, 329.63f, 120);
            board.showLive(f, now += 0.04);
            auto r = strip.scopeShown();
            expect(! r.resting, "playing");
            expectEquals(r.noteWords, "E4" + dot + "329.6 Hz");
            if (auto* scope = map.find("scope"))
                expect(scope->getHelpText().contains("E4" + dot + "329.6 Hz, synced to its pitch"), "on the hint line: " + scope->getHelpText());
            expectEquals(r.syncWords, juce::String("synced to its pitch"));
            expectEquals(r.stage, 3);
            expectEquals(r.who, 1);
            f.scope = scopeOf(3, 1, 64, 0.0f, 120);
            board.showLive(f, now += 0.04);
            r = strip.scopeShown();
            expectEquals(r.noteWords, "E4" + dot + "no pitch", "a noise");
            expectEquals(r.syncWords, juce::String("free-running"));
            f.scope = scopeOf(32, 2, 64, 329.63f, 120);
            board.showLive(f, now += 0.04);
            expectEquals(strip.scopeShown().noteWords, "on E4" + dot + "329.6 Hz", "all voices");
            f.scope = {};
            board.showLive(f, now += 0.04);
            r = strip.scopeShown();
            expect(r.resting, "nothing playing: at rest");
            expectEquals(r.noteWords, juce::String("No note"));
            expect(r.syncWords.isEmpty(), "nothing at the right");
            expectWithinAbsoluteError(strip.tracePeaks()[0], 0.0f, 1.0e-6f, "the flat line");
            // no record for a while (the host stopped): at rest
            f.scope = scopeOf(3, 1, 64, 329.63f, 120);
            board.showLive(f, now += 0.04);
            strip.rest(now += 1.0);
            expect(strip.scopeShown().resting, "rest: Play a note");
            // a layer's stage while that layer sits at the bottom of its Level: flat (0.9.7, WP23)
            f.layers[0].ampLevelDb = -60.0f;
            board.showLive(f, now += 0.04);
            expectWithinAbsoluteError(strip.tracePeaks()[0], 0.0f, 1.0e-6f, "A at the bottom of its Level: flat");
            f.layers[0].ampLevelDb = 0.0f;
            board.showLive(f, now += 0.04);
            expect(strip.tracePeaks()[0] > 0.9f, "heard: drawn at the window's peak");
        }

        // 0.25.0 (D604): the designer's box, 180 by 94 at the chain plate's right (996, his card 20 to 1260), 12 in (804,
        // 80); the columns over its 176 from 2 in; no line under it (scopeLineArea went). 0.32.0 (D647): the top card 48
        // lower under the navigation row, the box at 804, 128; 0.33.0 (D651): the row in the title bar, the box at 804, 80 again
        beginTest("192 columns over the box's 176 from its left + 2 (the box 180 by 94 at 804, 80), each the record's min and max over the swing");
        {
            expectEquals(static_cast<int>(PlayStrip::scopeBoxArea().getWidth() - 2.0f * PlayStrip::scopeColumnsFrom), 176, "180 less 2 each side");
            expect(PlayStrip::scopeBoxArea() == juce::Rectangle<float>(804.0f, 80.0f, 180.0f, 94.0f), PlayStrip::scopeBoxArea().toString());
            sv3::LiveFrame f {};
            f.scope = scopeOf(3, 1, 64, 329.63f, 127);
            board.showLive(f, 400.0);
            const auto r = strip.scopeShown();
            int off = 0;
            for (std::size_t c = 0; c < r.low.size(); ++c)
                off += std::abs(r.low[c] * 127.0f - static_cast<float>(f.scope.minMax[2 * c])) > 0.01f || std::abs(r.high[c] * 127.0f - static_cast<float>(f.scope.minMax[2 * c + 1])) > 0.01f ? 1 : 0;
            expectEquals(off, 0, "every column as the record gives it");
            auto* scope = map.find("scope");
            expect(scope != nullptr);
            if (scope != nullptr)
            {
                const auto at = board.getLocalArea(scope, scope->getLocalBounds());
                // 0.25.0 (D604): the chain plate's right (the face's content edge less the faders' plate and the gaps)
                // less its 12 and the scope's 180: 804 with the face 10 in
                expect(at == juce::Rectangle<int>(804, 80, 180, 94), "the scope's box alone (no head, no line under it): " + at.toString());
            }
        }

        beginTest("Only the scope's box repaints, when its trace moved; the note's words on the hint line repaint nothing there");
        {
            auto& repaints = board.repaints();
            auto* scope = map.find("scope");
            sv3::LiveFrame f {};
            f.scope = scopeOf(3, 1, 64, 329.63f, 127);
            double now = 500.0;
            board.showLive(f, now += 0.04);
            repaints.forget();
            board.showLive(f, now += 0.04);
            const auto scopeAreas = [&]
            {
                juce::Array<juce::Rectangle<int>> areas;
                for (std::size_t k = 0; k < repaints.since().size(); ++k)
                    if (repaints.since()[k] == scope)
                        areas.add(repaints.areasSince()[k]);
                return areas;
            };
            expectEquals(scopeAreas().size(), 0, "the same record: nothing repainted");
            repaints.forget();
            f.scope = scopeOf(3, 1, 64, 329.63f, 127, 0.25f);
            board.showLive(f, now += 0.04);
            auto areas = scopeAreas();
            expectEquals(areas.size(), 1, "the trace moved: one repaint");
            if (scope != nullptr && areas.size() == 1)
                expect(board.getLocalArea(scope, areas[0]) == juce::Rectangle<int>(804, 80, 180, 94), "the box only: " + board.getLocalArea(scope, areas[0]).toString());
            repaints.forget();
            f.scope.note = 67;
            f.scope.hz = 392.0f;
            board.showLive(f, now += 0.04);
            areas = scopeAreas();
            expectEquals(areas.size(), 0, "the note changed, the trace not: nothing repainted (0.25.0: no line under the box)");
            if (scope != nullptr)
                expect(scope->getHelpText().contains("G4" + dot + "392.0 Hz"), "the note's words on the hint line: " + scope->getHelpText());
            for (const auto* c : repaints.since())
                expect(c != &strip, "the strip's kept image not made again");
        }

        beginTest("read_screen on scope: the stage, who, the note, its frequency and synced or free");
        {
            sv3::LiveFrame f {};
            f.scope = scopeOf(3, 1, 64, 329.63f, 127);
            board.showLive(f, 600.0);
            const auto line = valueOf(board, "scope");
            logMessage(line);
            for (const auto* part : { "Scope \xc2\xb7 A \xc2\xb7 Ladder", "Newest voice", "stage code 3", "note E4 (64)", "frequency 329.6 Hz", "synced to its pitch" })
                expect(line.contains(juce::String(juce::CharPointer_UTF8(part))), juce::String(juce::CharPointer_UTF8(part)) + " in: " + line);
            f.scope = scopeOf(3, 1, 64, 0.0f, 127);
            board.showLive(f, 600.04);
            expect(valueOf(board, "scope").contains("no pitch, free-running"), valueOf(board, "scope"));
            board.showLive(sv3::LiveFrame {}, 600.08);
            expect(valueOf(board, "scope").contains("nothing playing"), valueOf(board, "scope"));
            expect(valueOf(board, "scope").contains("not locked"), valueOf(board, "scope"));
            expect(panel->describeForMcp().contains("  scope.lock: "), "scope.lock in read_screen (0.25.0: chain.out went)");
        }

        // 0.25.0 (D604): the scope's ground the top card's well; the output's and the default's trace the designer's light
        // trace, a chip's its chip's lettering colour (the Amp's the well's ink); no head, no words under the box, no
        // "Play a note" on it (all on the hint line); "Locked to ..." beside the padlock
        beginTest("The scope's colours on the well: each trace at 3 to 1, its words at 4.5 to 1, both looks");
        for (const bool ice : { false, true })
        {
            const auto p = ice ? coolsynth::kit::ice() : coolsynth::kit::fresh();
            const auto look = juce::String(ice ? "Ice" : "Fresh");
            juce::StringArray said;
            const auto pair = [&](const juce::String& what, juce::Colour fg, juce::Colour bg, float least)
            {
                const float ratio = coolsynth::kit::contrastRatio(fg, bg);
                said.add(what + " " + juce::String(ratio, 2));
                expect(ratio >= least, look + ": " + what + " " + juce::String(ratio, 2) + " to 1");
            };
            const auto tc = coolsynth::kit::topCard::coloursOf(p);
            for (const auto& [kind, hue] : std::array<std::pair<const char*, juce::Colour>, 5> { { { "source", p.source }, { "filter", p.filter }, { "effect", p.effect },
                                                                                                     { "amp", p.wellInk }, { "output", p.scopeTrace } } })
                pair(juce::String("the trace (") + kind + ") on the well", hue, tc.wellGround, 3.0f); // 0.25.0: check on the first run
            pair("the flat line on the well", p.wellDim, tc.wellGround, 3.0f);                         // 0.25.0: check on the first run
            pair("\"Locked to\" beside the padlock", tc.lockShut, tc.wellGround, 4.5f);              // 0.25.0: check on the first run
            logMessage(look + ": " + said.joinIntoString(", "));
        }

        board.showLive(sv3::LiveFrame {}, 900.0);
        while (synth->undo())
            ;
        editor.reset();
    }

    static juce::String valueOf(coolsynth::panel::Board& board, const juce::String& nameText)
    {
        for (const auto& e : board.map().all())
            if (e.name == nameText)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    /** A layer's slots set by type name (an empty name empties the slot): sources, filters and shapers, inserts. */
    void setLayer(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        auto& model = synth.getInterfaceModel();
        const auto put = [&](int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, layer);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(layer, section, slot, std::max(0, index));
        };
        for (int i = 0; i < 3; ++i)
        {
            put(0, i, sources[i]);
            put(1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(3, i, inserts[i]);
    }

    void setMaster(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        auto& model = synth.getInterfaceModel();
        for (int i = 0; i < 6; ++i)
        {
            const auto slots = model.slotsOf(3, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(6 + i)].typeId));
            expect(choice != nullptr);
            if (choice == nullptr)
                continue;
            const int index = effects[i].isEmpty() ? 0 : choice->choices.indexOf(effects[i]);
            expect(index >= 0, "the type " + effects[i]);
            model.setSlotType(0, 3, 6 + i, std::max(0, index));
        }
    }
};

static PanelScopeTests panelScopeTests;

/* 0.10.2 (WP32 bundle 3): the scope stands still through the processor. A held note on a real sound, the processor's
   blocks run for a second at 48 kHz in blocks of 128, the panel's live pass 30 times a second reading the scope as drawn:
   the waveform's steepest edge (a saw's drop) stays within two columns. The same with a vibrato and an 8-voice unison
   (WP32's "What I could not check"): their movement measured and logged. */
class PanelScopeSyncTests final : public juce::UnitTest
{
public:
    PanelScopeSyncTests() : juce::UnitTest("Panel: the scope stands still through the processor", "Interface") {}

    static constexpr int cycleColumns = sv3::liveScopeColumns / 2;

    struct Measured
    {
        int frames = 0, lowest = 999, highest = -1;
        float hzLow = 1.0e9f, hzHigh = 0.0f;
        juce::String words, columns; // each frame's edge column
        std::vector<int> phases;      // each frame's edge column folded onto the cycle: the window is two cycles, 96 columns each
        /** The smallest arc of the cycle that holds every frame's edge: how far the same edge moved, whichever of its two
            copies in the window was the steeper in a frame. */
        [[nodiscard]] int movement() const
        {
            if (phases.empty())
                return 0;
            auto sorted = phases;
            std::sort(sorted.begin(), sorted.end());
            int widestGap = sorted.front() + cycleColumns - sorted.back();
            for (std::size_t i = 1; i < sorted.size(); ++i)
                widestGap = std::max(widestGap, sorted[i] - sorted[i - 1]);
            return cycleColumns - widestGap;
        }
    };

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A held saw: the edge within two columns over a second; a vibrato and an 8-voice unison measured");
        const auto plain = play({});
        logMessage("a held VA saw, E4: " + juce::String(plain.frames) + " frames read, the edge from column " + juce::String(plain.lowest) + " to "
                   + juce::String(plain.highest) + ", moved " + juce::String(plain.movement()) + " columns along the cycle; synced to " + juce::String(plain.hzLow, 2) + " .. "
                   + juce::String(plain.hzHigh, 2) + " Hz; under the box: " + plain.words + "; each frame: " + plain.columns);
        expect(plain.frames >= 25, "the scope read on each frame: " + juce::String(plain.frames));
        expect(plain.movement() <= 2, "the held note's edge within two columns: it moved " + juce::String(plain.movement()));
        expect(plain.words.contains("329.6 Hz"), "synced to E4: " + plain.words);

        for (const float rate : { 5.5f, 25.0f })
        {
            const auto vibrato = play({ { "pA.mod1.src", "Voice LFO 1" }, { "pA.mod1.dst", "Amp Pitch" } }, // the panel's words (0.31.0)
                                      { { "pA.mod1.amount", 0.5f / 48.0f }, { "pA.lfo1.rate", rate } });
            logMessage("a vibrato of +-0.5 semitone at " + juce::String(rate, 1) + " Hz: " + juce::String(vibrato.frames) + " frames, the edge from column "
                       + juce::String(vibrato.lowest) + " to " + juce::String(vibrato.highest) + ", moved " + juce::String(vibrato.movement()) + " columns along the cycle"
                       + "; synced to " + juce::String(vibrato.hzLow, 2) + " .. " + juce::String(vibrato.hzHigh, 2) + " Hz; each frame: " + vibrato.columns);
            expect(vibrato.frames >= 25, "the vibrato read");
            expect(vibrato.hzHigh > vibrato.hzLow * 1.01f, "the vibrato moves the sync's pitch");
            // 0.10.4 (TODO 66): above about 20 Hz the pitch moved between two pictures by more than the lock's reach, and
            // the window started mid-cycle (35 columns); the latest crossing now holds it (6 measured; the width still breathes
            // with the pitch, about 3 columns each way)
            expect(vibrato.movement() <= 8, "the edge stays put under the vibrato: it moved " + juce::String(vibrato.movement()));
        }
        const auto unison = play({ { "pA.play.mode", "Unison" } }, { { "pA.play.unison", 8.0f } });
        logMessage("an 8-voice unison (detune 15 cents, the default): " + juce::String(unison.frames) + " frames, the edge from column " + juce::String(unison.lowest)
                   + " to " + juce::String(unison.highest) + ", moved " + juce::String(unison.movement()) + " columns along the cycle; synced to " + juce::String(unison.hzLow, 2)
                   + " .. " + juce::String(unison.hzHigh, 2) + " Hz; each frame: " + unison.columns);
        expect(unison.frames >= 25, "the unison read");
    }

    /** E4 held on layer A alone, a VA saw straight to the Amp, the settings given by text and by value; the scope at its
        default (the newest voice after A's Amp). */
    Measured play(const std::vector<std::pair<const char*, const char*>>& texts, const std::vector<std::pair<const char*, float>>& values = {})
    {
        Measured m;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        synth->prepareToPlay(48000.0, 128);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return m;
        auto& board = panel->board();
        auto& strip = board.playStrip();
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        model.clearLayer(1);
        const auto put = [&](int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr);
            if (choice != nullptr)
                model.setSlotType(0, section, slot, std::max(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
        };
        for (int i = 0; i < 3; ++i)
        {
            put(0, i, i == 0 ? "VA" : "");
            put(1, i, "");
        }
        for (int i = 0; i < 12; ++i)
            put(3, i, "");
        // the VA's shape a saw; the play mode poly unless told; every matrix row and the macros as the preset left them
        for (int n = 1; n <= pv::genericParameterCount; ++n)
            if (auto* p = dynamic_cast<pv::GenericSlotParameter*>(state.getParameter("pA.g1.p" + juce::String(n))))
            {
                p->setValueNotifyingHost(p->getDefaultValue()); // the type's start: one voice, no stack (Supersaw's VA has its own)
                const auto& d = p->currentDescriptor();
                const auto& one = d.params[static_cast<std::size_t>(n - 1)];
                if (n <= d.usedParams && one.options != nullptr && juce::String(one.id) == "shape")
                    p->setValueNotifyingHost(p->getValueForText("Saw"));
            }
        logMessage("the VA: " + [&]
        {
            juce::StringArray said;
            for (int n = 1; n <= 8; ++n)
                if (auto* p = state.getParameter("pA.g1.p" + juce::String(n)))
                    said.add(p->getName(40) + " " + p->getCurrentValueAsText());
            return said.joinIntoString(", ");
        }());
        for (int row = 1; row <= 24; ++row)
            if (auto* p = state.getParameter("pA.mod" + juce::String(row) + ".src"))
                p->setValueNotifyingHost(p->getValueForText("Off"));
        if (auto* p = state.getParameter("pA.play.mode"))
            p->setValueNotifyingHost(p->getValueForText("Poly"));
        for (const auto& [id, text] : texts)
            if (auto* p = state.getParameter(id))
            {
                p->setValueNotifyingHost(p->getValueForText(text));
                expectEquals(p->getCurrentValueAsText(), juce::String(text), id);
            }
            else
                expect(false, juce::String("no ") + id);
        for (const auto& [id, value] : values)
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(id)))
                p->setValueNotifyingHost(p->convertTo0to1(value));
            else
                expect(false, juce::String("no ") + id);
        panel->frameNow();
        logMessage("the sound: " + strip.pictureSays());
        board.setShowingForTesting(true);
        double now = 1000.0;
        board.frame(now); // the tap wanted
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.8f), 0);
        const int blocks = juce::roundToInt(1.25 * 48000.0 / 128.0);
        double nextFrame = now;
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            synth->processBlock(buffer, midi);
            midi.clear();
            const double t = now + (b + 1) * 128.0 / 48000.0;
            if (t < nextFrame)
                continue;
            nextFrame += 1.0 / 30.0;
            board.frame(t);
            if (t - now < 0.25) // the attack and the ring's first two cycles
                continue;
            const auto r = strip.scopeShown();
            if (r.resting)
                continue;
            // the steepest step between two columns' middles, away from the box's ends; folded onto the cycle below
            int at = -1;
            float steepest = 0.0f;
            for (int c = 8; c < 184; ++c)
            {
                const auto mid = [&](int k) { return 0.5f * (r.low[static_cast<std::size_t>(k)] + r.high[static_cast<std::size_t>(k)]); };
                const float step = std::abs(mid(c) - mid(c - 1));
                if (step > steepest)
                {
                    steepest = step;
                    at = c;
                }
            }
            if (at < 0)
                continue;
            ++m.frames;
            m.lowest = std::min(m.lowest, at);
            m.highest = std::max(m.highest, at);
            m.columns << (m.columns.isEmpty() ? "" : " ") << at;
            m.phases.push_back(at % cycleColumns);
            m.hzLow = std::min(m.hzLow, r.hz);
            m.hzHigh = std::max(m.hzHigh, r.hz);
            m.words = r.noteWords + ", " + r.syncWords;
        }
        board.setShowingForTesting(false);
        editor.reset();
        synth->releaseResources();
        return m;
    }
};

static PanelScopeSyncTests panelScopeSyncTests;

/* 0.10.2 (WP32 bundle 4): a meter beside each of the four faders, Layer A, Layer B, Effects and Volume: their places, their
   sources in the record, the straight scale with amber from -6 dB, the peak tick held 1 s, the over triangle and
   Volume's clip held 1.5 s, nothing red but the clip, only the moved meters repainted, the contrast of each new colour.
   Fed with made-up records of known levels, as the other live tests are. */
class PanelFaderMeterTests final : public juce::UnitTest
{
public:
    PanelFaderMeterTests() : juce::UnitTest("Panel: the faders' meters", "Interface") {}

    using PlayStrip = coolsynth::panel::PlayStrip;

    static float at(float db) { return juce::Decibels::decibelsToGain(db); }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        // 0.25.0 (D604): each meter in the designer's window (11 by 91) 5 after its fader's box (22 wide, the groove's centre
        // 11 in it): the bars inside the window's 1 edge and 1 padding, 7 by 87, at cx + 18 and the box's top + 2
        beginTest("Each fader's meter: two bars 3 wide, 1 apart, 7 by 87 at cx + 18 and the fader's top + 2 (124 since 0.32.0, 76 before)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& strip = board.playStrip();
        auto& map = board.map();
        board.setNotice({}, 0);
        // Layer A's thumb low, clear of its top cell; Layer B's high, over its columns' top
        if (auto* p = synth->getValueTreeState().getParameter("volumeA"))
            p->setValueNotifyingHost(0.5f);
        if (auto* p = synth->getValueTreeState().getParameter("volumeB"))
            p->setValueNotifyingHost(0.92f);
        panel->frameNow();
        const auto faders = strip.knobs();
        // 0.25.0 (D604): 8 macros, the 6 sliders under the plates (the Always plate's knobs gone), the 4 faders at 14 to 17
        expectEquals(static_cast<int>(faders.size()), 18, "8 macros, 6 sliders, 4 faders");
        if (faders.size() != 18)
            return;
        for (int j = 0; j < 4; ++j)
        {
            const auto* k = faders[static_cast<std::size_t>(14 + j)];
            expect(k->fader, k->name + " a fader");
            const auto cx = board.getLocalPoint(k, k->centre()).x;
            const auto m = strip.meterOf(j);
            const auto area = board.getLocalArea(&strip, m.area);
            expectWithinAbsoluteError(static_cast<float>(area.getX()), cx + 18.0f, 1.0f, k->name + "'s meter 18 after its groove's centre");
            // 0.32.0 (D647): the top card 48 lower, under the navigation row: the plates from 112, the bars 12 in (124)
            expectEquals(area.getY(), static_cast<int>(coolsynth::panel::topLayout::platesTop) + 12, k->name + "'s bars from the window's inside top");
            expectEquals(area.getWidth(), 7, "7 wide: two bars of 3, 1 apart");
            expectEquals(area.getHeight(), 87, "the window's inside (91 less 2 each end)");
            expectEquals(m.foot, 87, "the bars to the window's inside foot");
            expectEquals(m.amberFrom, 9, "-6 dB at row 9 (87 x 6 / 60)");
        }

        beginTest("The sources: Layer A and B after their faders, Effects the effects' bus, Volume the output after the soft clip; -60 to 0 dB straight");
        sv3::LiveFrame f {};
        f.meters.layerFader[0] = { at(-12.0f), at(-13.0f) };
        f.meters.layerFader[1] = { at(-19.0f), at(-18.0f) };
        f.meters.effects = { at(-26.0f), at(-24.0f) };
        f.outputPeakLeft = at(-9.0f);
        // 0.25.0 (D604): -10.5, not -10: on the 87 rows -10 dB lies on a half row (14.5), where float rounding picks
        // either neighbour; -10.5 is 15.2
        f.outputPeakRight = at(-10.5f);
        double now = 600.0;
        board.showLive(f, now);
        const std::array<std::array<float, 2>, 4> wanted { { { -12.0f, -13.0f }, { -19.0f, -18.0f }, { -26.0f, -24.0f }, { -9.0f, -10.5f } } };
        for (int j = 0; j < 4; ++j)
            for (std::size_t c = 0; c < 2; ++c)
            {
                const auto m = strip.meterOf(j);
                expectWithinAbsoluteError(m.levelDb[c], wanted[static_cast<std::size_t>(j)][c], 0.01f, "meter " + juce::String(j) + " column " + juce::String(static_cast<int>(c)));
                expectEquals(m.fillTop[c], juce::roundToInt(87.0f * -wanted[static_cast<std::size_t>(j)][c] / 60.0f), "its fill's top row, straight in dB (0.25.0: over the 87)");
                expect(! m.lamp, "nothing over, nothing clipped");
            }

        beginTest("Moving: Layer A past -6 dB, amber above the mark; its peak tick held a second, then falling 20 dB in 1.7 s");
        {
            f.meters.layerFader[0] = { at(-2.0f), at(-3.0f) };
            board.showLive(f, now += 0.1);
            f.meters.layerFader[0] = { at(-4.0f), at(-5.0f) };
            board.showLive(f, now += 0.3);
            auto m = strip.meterOf(0);
            expectWithinAbsoluteError(m.levelDb[0], -4.0f, 0.01f, "the level at once at -4 dB");
            expectWithinAbsoluteError(m.peakDb[0], -2.0f, 0.01f, "the peak held at -2 dB");
            expect(m.fillTop[0] < m.amberFrom, "above the -6 dB row (0.25.0: one colour, the row a place): fill to row " + juce::String(m.fillTop[0]));
            expectEquals(m.tickTop[0], juce::roundToInt(87.0f * 2.0f / 60.0f) - 1, "the tick on -2 dB (0.25.0: the 87 rows, a row above the level's)");
            f.meters.layerFader[0] = { at(-30.0f), at(-30.0f) };
            board.showLive(f, now += 0.6); // 0.9 s after the peak: held
            m = strip.meterOf(0);
            expectWithinAbsoluteError(m.peakDb[0], -2.0f, 0.01f, "the peak held at 0.9 s");
            expectWithinAbsoluteError(m.levelDb[0], -4.0f - 20.0f / 1.7f * 0.6f, 0.05f, "the level falls 20 dB in 1.7 s");
            board.showLive(f, now += 0.85);
            m = strip.meterOf(0);
            expect(m.peakDb[0] < -2.0f - 5.0f, "after its second the tick falls: " + juce::String(m.peakDb[0], 1));
            for (int j = 0; j < 4; ++j)
                expect(strip.meterOf(j).tickTop[0] >= 0, "a peak tick on every meter: " + juce::String(j));
        }

        // 0.25.0 (D604): the designer's meter draws no triangle; the over is held 1.5 s and said (hint line, read_screen)
        beginTest("A layer over 0 dBFS: its over held 1.5 s and said, and nothing red (nothing clips there)");
        {
            const auto p = board.skin().colours;
            f.meters.layerFader[0] = { at(1.0f), at(-1.0f) };
            f.meters.effects = { at(0.5f), at(-2.0f) };
            board.showLive(f, now += 0.1);
            const double overAt = now;
            panel->frameNow();
            expect(strip.meterOf(0).lamp, "Layer A over: held");
            expect(strip.meterOf(2).lamp, "Effects over: held");
            expect(! strip.meterOf(1).lamp, "Layer B not over");
            expect(! strip.meterClipLit(), "Volume not clipped");
            expectEquals(strip.meterOf(0).fillTop[0], 0, "over 0 dB: the fill to the top row (0.25.0: row 0)");
            // 0.25.0 (D604): the Always plate is gone; nothing red on the faders plate, where the meters are
            const auto fadersArea = board.getLocalArea(&strip, coolsynth::panel::topLayout::fadersPlate().toNearestInt());
            const auto shot = board.createComponentSnapshot(fadersArea, true, 1.0f);
            int reds = 0;
            for (int y = 0; y < shot.getHeight(); ++y)
                for (int x = 0; x < shot.getWidth(); ++x)
                {
                    const auto c = shot.getPixelAt(x, y);
                    reds += std::abs(c.getRed() - p.red.getRed()) < 14 && std::abs(c.getGreen() - p.red.getGreen()) < 14 && std::abs(c.getBlue() - p.red.getBlue()) < 14 ? 1 : 0;
                }
            expectEquals(reds, 0, "no red pixel on the faders plate");
            const auto map0 = panel->describeForMcp();
            expect(map0.fromFirstOccurrenceOf("  fader.layerA: ", false, false).upToFirstOccurrenceOf("\n", false, false).contains("over 0 dBFS (held 1.5 s)"),
                   "read_screen says the over");
            // Layer B's cap high: 0.25.0 (D604) its meter is a window of its own, 5 after the fader's box, so no cap lies
            // on it and its bars are painted whole
            f.meters.layerFader[1] = { at(-1.0f), at(-1.0f) };
            board.showLive(f, now += 0.03);
            panel->frameNow();
            const auto* kb = faders[15];
            const auto cap = coolsynth::kit::topCard::faderCap(kb->placement->track + board.getLocalPoint(kb, juce::Point<int> {}).toFloat(), kb->value());
            const auto barsB = board.getLocalArea(&strip, strip.meterOf(1).area);
            expect(cap.getRight() < static_cast<float>(barsB.getX()), "Layer B's cap clear of its meter: cap " + cap.toString() + ", bars " + barsB.toString());
            const auto shot2 = board.createComponentSnapshot(barsB, true, 1.0f);
            const auto onBars = shot2.getPixelAt(1, juce::jlimit(0, shot2.getHeight() - 1, strip.meterOf(1).fillTop[0] + 2));
            expect(onBars.getAlpha() > 0 && onBars != p.thumb, "Layer B's bar painted at -1 dB: " + onBars.toDisplayString(true));
            // the over held 1.5 s
            f.meters.layerFader[0] = { at(-20.0f), at(-20.0f) };
            f.meters.effects = { at(-20.0f), at(-20.0f) };
            board.showLive(f, now = overAt + 1.4);
            expect(strip.meterOf(0).lamp && strip.meterOf(2).lamp, "still held 1.4 s on");
            board.showLive(f, now = overAt + 1.55);
            expect(! strip.meterOf(0).lamp && ! strip.meterOf(2).lamp, "let go after 1.5 s");
            if (auto* pb = synth->getValueTreeState().getParameter("volumeB"))
                pb->setValueNotifyingHost(0.5f);
        }

        beginTest("Volume: the output past the soft clip's knee, Clip in its value line for 1.5 s (0.25.0: no cell drawn)");
        {
            f.outputPeakLeft = at(-1.0f);
            f.outputPeakRight = at(-1.5f);
            f.outputClipped = 1;
            board.showLive(f, now += 0.1);
            const double clipAt = now;
            f.outputClipped = 0;
            f.outputPeakLeft = f.outputPeakRight = at(-12.0f);
            expect(strip.meterClipLit() && strip.meterOf(3).lamp, "red at once");
            expect(map.find("fader.volume") != nullptr && strip.meterOf(3).lamp, "Volume's lamp");
            for (const double later : { 0.5, 1.0, 1.45 })
            {
                board.showLive(f, now = clipAt + later);
                panel->frameNow();
                expect(strip.meterClipLit(), "held " + juce::String(later, 2) + " s on");
                expect(panel->describeForMcp().fromFirstOccurrenceOf("  fader.volume: ", false, false).upToFirstOccurrenceOf("\n", false, false).contains("Clip"),
                       "Clip in Volume's line " + juce::String(later, 2) + " s on");
            }
            board.showLive(f, now = clipAt + 1.55);
            panel->frameNow();
            expect(! strip.meterClipLit(), "dark after 1.5 s");
            expect(! panel->describeForMcp().fromFirstOccurrenceOf("  fader.volume: ", false, false).upToFirstOccurrenceOf("\n", false, false).contains("Clip in"),
                   "its value again");
            for (int j = 0; j < 3; ++j)
                expect(! strip.meterOf(j).lamp, "the clip lights no other meter's cell: " + juce::String(j));
        }

        beginTest("Only what moved repaints: no meter on a frame of the same levels; the one meter that moved, within its own bounds");
        {
            auto& repaints = board.repaints();
            board.showLive(f, now += 3.0);
            board.showLive(f, now += 0.033);
            repaints.forget();
            board.showLive(f, now += 0.033);
            juce::StringArray asked;
            for (const auto* c : repaints.since())
                if (c->getTitle().endsWith(" meter") || c->getTitle() == "Out")
                    asked.add(c->getTitle());
            expectEquals(asked.size(), 0, "a frame of the same levels: " + asked.joinIntoString(", "));
            repaints.forget();
            f.meters.layerFader[1] = { at(-6.0f), at(-7.0f) };
            board.showLive(f, now += 0.033);
            for (std::size_t k = 0; k < repaints.since().size(); ++k)
            {
                const auto* c = repaints.since()[k];
                if (! (c->getTitle().endsWith(" meter") || c->getTitle() == "Out"))
                    continue;
                expectEquals(c->getTitle(), juce::String("Layer B meter"), "only Layer B's meter");
                expect(c->getLocalBounds().contains(repaints.areasSince()[k]), "within its own bounds: " + repaints.areasSince()[k].toString());
                expect(c != &strip, "not the strip");
            }
        }

        beginTest("The hint line pointing at a meter: its name and peak, the over");
        {
            juce::Component* layerA = nullptr;
            for (auto* c : strip.getChildren())
                if (c->getTitle() == "Layer A meter")
                    layerA = c;
            expect(layerA != nullptr, "Layer A's meter, named");
            f.meters.layerFader[0] = { at(0.5f), at(-1.0f) };
            board.showLive(f, now += 0.1);
            if (layerA != nullptr)
                expectEquals(layerA->getHelpText(), juce::String(juce::CharPointer_UTF8("Layer A meter: 0.5 dB peak, over 0 dB \xc2\xb7 drag: Layer A fader")));
        }

        beginTest("Every new colour pair at 3 to 1 or more, both looks (WP32 \"The colours added\")");
        for (const bool ice : { false, true })
        {
            const auto p = ice ? coolsynth::kit::ice() : coolsynth::kit::fresh();
            const auto look = juce::String(ice ? "Ice" : "Fresh");
            juce::StringArray said;
            const auto pair = [&](const juce::String& what, juce::Colour fg, juce::Colour bg)
            {
                const float r = coolsynth::kit::contrastRatio(fg, bg);
                said.add(what + " " + juce::String(r, 2));
                expect(r >= 3.0f, look + ": " + what + " " + juce::String(r, 2) + " to 1");
            };
            // 0.25.0 (D604): the designer's meter window, its 135 degree glass (each of its three stops, the worst counts):
            // the bars in one colour (Volume's green, the others' grey) and the 1 px peak mark; no amber, no -6 dB mark, no
            // clip cell, no over triangle
            const auto tc = coolsynth::kit::topCard::coloursOf(p);
            const auto onGlass = [&](const juce::String& what, juce::Colour fg)
            {
                for (const auto& [stop, glass] : std::array<std::pair<const char*, juce::Colour>, 3> { { { "lit", tc.meterLit }, { "middle", tc.meterMiddle }, { "dark", tc.meterDark } } })
                    pair(what + " on the glass (" + stop + ")", fg, glass); // 0.25.0: check on the first run
            };
            onGlass("a bar's fill", tc.meterFill);
            onGlass("Volume's fill", p.volumeFill);
            onGlass("the peak mark", tc.meterPeak);
            if (ice)
                expect(tc.meterPeak == juce::Colour(0xfff4f8fa), "Ice: the peak mark his #f4f8fa: " + tc.meterPeak.toDisplayString(false));
            logMessage(look + ": " + said.joinIntoString(", ") + "; the mark on a bar's fill (not a pair WP32 sets) "
                       + juce::String(coolsynth::kit::contrastRatio(tc.meterPeak, tc.meterFill), 2));
        }

        board.showLive(sv3::LiveFrame {}, now += 10.0);
        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelFaderMeterTests panelFaderMeterTests;

/* 0.10.2 (WP32 bundle 5): the compressor's dot on its card's little screen. The dot is at (the input peak, the curve's
   output there), riding the curve drawn (held within a pixel of it across the input's range); none at rest; it falls as
   the chips' bars fall; Mix moves it with the curve; a master slot's dot reads the master's meter; the hint line's and
   read_screen's words. Fed with made-up records of known levels, as the other live tests are. */
class PanelCompressorDotTests final : public juce::UnitTest
{
public:
    PanelCompressorDotTests() : juce::UnitTest("Panel: the compressor's dot", "Interface") {}

    void runTest() override
    {
        namespace screens = coolsynth::panel::screens;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("On the curve within a pixel from -46 to 0 dB in; none at rest; over 0 dBFS at the curve's end");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& rack = board.rack();
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        if (! synth->getViewState().lidOpen)
            expect(panel->clickForMcp("view.editor").startsWith("Clicked")); // 0.25.0 (D604): the Editor view, the old lid
        expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        const auto put = [&](int slot, const juce::String& type) -> juce::String
        {
            const auto slots = model.slotsOf(3, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr && choice->choices.contains(type), type);
            if (choice == nullptr)
                return {};
            model.setSlotType(0, 3, slot, choice->choices.indexOf(type));
            return slots[static_cast<std::size_t>(slot)].typeId.upToLastOccurrenceOf(".", false, false);
        };
        const auto setUnits = [&state](const juce::String& id, float units)
        {
            if (auto* p = state.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(units));
        };
        const auto i1 = put(0, "Compressor");
        setUnits(i1 + ".p1", 0.4f); // Amount 40 %
        setUnits(i1 + ".p2", 1.0f); // Mix 100 %
        panel->frameNow();
        panel->frameNow();
        const auto placeOf = [&rack](const juce::String& code)
        {
            for (int p = 0; p < 12; ++p)
                if (rack.viewOf(2, p).code == code)
                    return p;
            return -1;
        };
        const int place = placeOf("I1");
        expect(place >= 0, "I1's card on the effects row");
        if (place < 0)
            return;
        double seconds = 5000.0;
        const auto feed = [&](float inDb, bool master = false)
        {
            sv3::LiveFrame f {};
            f.layers[0].voices = 1;
            const float gain = inDb <= -99.0f ? 0.0f : juce::Decibels::decibelsToGain(inDb);
            if (master)
                f.meters.masterCompressorIn[0] = gain;
            else
                f.meters.compressorIn[0][0] = gain;
            board.showLive(sv3::LiveFrame {}, seconds += 10.0); // the last level fallen away
            board.showLive(f, seconds += 0.05);
        };
        const auto yAt = [](const juce::Path& p, float x) -> std::optional<float>
        {
            for (juce::PathFlatteningIterator i(p, {}, 0.005f); i.next();)
                if (std::abs(i.x2 - i.x1) > 1.0e-6f && x >= std::min(i.x1, i.x2) && x <= std::max(i.x1, i.x2))
                    return i.y1 + (i.y2 - i.y1) * (x - i.x1) / (i.x2 - i.x1);
            return std::nullopt;
        };
        feed(-100.0f);
        expect(! rack.screenMarkOf(2, place).has_value(), "at rest: no dot");
        expect(rack.compressorSaysOf(2, place).contains("its screen: the curve, no input (no dot)"), rack.compressorSaysOf(2, place));
        const auto glass = rack.screenAreaOf(2, place).toFloat();
        // 0.14.0 (WP40): the designer's screen, 52 by 44 (was 96 by 70)
        expect(glass.getWidth() >= 52.0f && glass.getHeight() >= 44.0f, "the card's screen in view: " + glass.toString());
        const auto curve = rack.screenOf(2, place).line; // in the screen's 96 by 70 box
        const float sx = glass.getWidth() / screens::boxWidth, sy = glass.getHeight() / screens::boxHeight;
        float worst = 0.0f, worstX = 0.0f;
        int dots = 0;
        for (float in = -46.0f; in <= 0.01f; in += 1.0f)
        {
            feed(in);
            const auto m = rack.screenMarkOf(2, place);
            expect(m.has_value(), "a dot at " + juce::String(in) + " dB in");
            if (! m.has_value())
                continue;
            ++dots;
            const float bx = (m->x - glass.getX()) / sx, by = (m->y - glass.getY()) / sy;
            worstX = std::max(worstX, std::abs(bx - screens::compressorX(in)) * sx);
            const auto drawn = yAt(curve, bx);
            expect(drawn.has_value(), "the curve under the dot at " + juce::String(in) + " dB");
            if (drawn.has_value())
                worst = std::max(worst, std::abs(by - *drawn) * sy);
        }
        logMessage("the dot against the curve drawn, " + juce::String(dots) + " inputs from -46 to 0 dB: worst " + juce::String(worst, 3) + " px up or down, "
                   + juce::String(worstX, 3) + " px across from its input (card pixels)");
        expect(worst <= 1.0f, "the dot's height the curve's at its input, within a pixel: " + juce::String(worst, 3));
        expect(worstX <= 0.5f, "the dot across at its input: " + juce::String(worstX, 3));
        feed(3.0f);
        const auto over = rack.screenMarkOf(2, place);
        feed(0.0f);
        const auto top = rack.screenMarkOf(2, place);
        expect(over.has_value() && top.has_value() && over->getDistanceFrom(*top) < 0.01f, "over 0 dBFS: at the curve's right end");

        beginTest("WP32's words: -4 dB in at Amount 40 % is turned down 3.7 dB (threshold -9.6 dB, ratio 3:1); read_screen's input and reduction");
        feed(-4.0f);
        const auto says = rack.compressorSaysOf(2, place);
        logMessage(says);
        expect(says.contains("hint: Compressor: input peak -4 dB, turned down 3.7 dB (Amount 40 %: threshold -9.6 dB, ratio 3:1)."), says);
        expect(says.contains("its screen: input peak -4.0 dB, turned down 3.7 dB"), says);
        const auto read = panel->describeForMcp();
        expect(read.contains("input peak -4.0 dB, turned down 3.7 dB"), "read_screen gives the input and the reduction");
        feed(-22.0f);
        expect(rack.compressorSaysOf(2, place).contains("hint: Compressor: input peak -22 dB, turned down 0.0 dB"), rack.compressorSaysOf(2, place));
        feed(-100.0f);
        expect(! rack.compressorSaysOf(2, place).contains("hint: Compressor:"), "no dot: the card's own hint again");

        beginTest("It falls as the bars fall (20 dB in 1.7 s); Mix 50 % moves it up with the curve; a master slot's reads the master's meter");
        {
            feed(-10.0f);
            const auto at0 = rack.screenMarkOf(2, place);
            sv3::LiveFrame silent {};
            board.showLive(silent, seconds += 0.85);
            const auto at1 = rack.screenMarkOf(2, place);
            expect(at0.has_value() && at1.has_value(), "still a dot 0.85 s on");
            if (at0.has_value() && at1.has_value())
            {
                const float fellDb = (at0->x - at1->x) / sx / 92.0f * 48.0f;
                expectWithinAbsoluteError(fellDb, 10.0f, 1.0f, "fallen about 10 dB in 0.85 s");
            }
            board.showLive(silent, seconds += 5.0);
            expect(! rack.screenMarkOf(2, place).has_value(), "fallen away");
        }
        {
            feed(-4.0f);
            const auto full = rack.screenMarkOf(2, place);
            setUnits(i1 + ".p2", 0.5f);
            panel->frameNow();
            feed(-4.0f);
            const auto half = rack.screenMarkOf(2, place);
            expect(full.has_value() && half.has_value() && half->y < full->y - 1.0f, "Mix 50 %: less turned down, the dot higher");
            setUnits(i1 + ".p2", 1.0f);
            panel->frameNow();
        }
        {
            // the master's F1 a Compressor: its dot from masterCompressorIn, not from the layer's
            const auto slots = model.slotsOf(3, 0);
            if (slots.size() > 6)
            {
                auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[6].typeId));
                if (choice != nullptr && choice->choices.contains("Compressor"))
                {
                    model.setSlotType(0, 3, 6, choice->choices.indexOf("Compressor"));
                    setUnits(slots[6].typeId.upToLastOccurrenceOf(".", false, false) + ".p1", 0.4f);
                    panel->frameNow();
                    panel->frameNow();
                }
            }
            const int f1 = placeOf("F1");
            if (f1 >= 0 && rack.viewOf(2, f1).typeName == "Compressor")
            {
                feed(-10.0f, true);
                expect(rack.screenMarkOf(2, f1).has_value(), "the master's compressor: a dot from the master's meter");
                expect(! rack.screenMarkOf(2, place).has_value(), "layer A's I1: none, its own meter silent");
                feed(-10.0f, false);
                expect(! rack.screenMarkOf(2, f1).has_value(), "the master's: none from layer A's meter");
            }
            else
                logMessage("the master's F1 not on layer A's effects row in this layout: its dot not checked here");
        }
        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelCompressorDotTests panelCompressorDotTests;

/* 0.10.2: the frame time with every live part moving (WP32's budget, 3 ms a frame): a four-note chord on Supersaw
   through the processor, the chips' bars, the scope, the four faders' meters; lid open with a Compressor in layer A's
   I1, its dot in view; then lid closed with the sound's arp on, the pattern screen following it. Each frame as
   "Panel: the live parts" measures it: three blocks of sound, the frame's work, then a paint of what asked, the software
   renderer at 175 %, clipped as the window's peer clips it; the medians after the first ten frames, and what asked. */
class PanelLiveFrameTimeTests final : public juce::UnitTest
{
public:
    PanelLiveFrameTimeTests() : juce::UnitTest("Panel (0.10.2): the frame time with everything live", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Lid open, the compressor's dot in view; lid closed, the arp's screen following: the frame's work and its paint");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        auto& repaints = board.repaints();
        if (! synth->getViewState().lidOpen)
            expect(panel->clickForMcp("view.editor").startsWith("Clicked")); // 0.25.0 (D604): the Editor view, the old lid
        expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        {
            const auto slots = model.slotsOf(3, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[0].typeId));
            if (choice != nullptr)
                model.setSlotType(0, 3, 0, choice->choices.indexOf("Compressor"));
            if (auto* p = state.getParameter(slots[0].typeId.upToLastOccurrenceOf(".", false, false) + ".p1"))
                p->setValueNotifyingHost(p->convertTo0to1(0.4f));
        }
        panel->frameNow();
        synth->prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buffer(2, 256);
        board.setShowingForTesting(true);
        double now = 200.0;
        const auto paintArea = [&board](const juce::RectangleList<int>& area)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(1280.0f * 1.75f), juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            juce::RectangleList<int> pixels;
            for (const auto& r : area)
                pixels.add((r.toFloat() * 1.75f).getSmallestIntegerContainer());
            g.reduceClipRegion(pixels);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            const double p0 = juce::Time::getMillisecondCounterHiRes();
            board.paintEntireComponent(g, false);
            return juce::Time::getMillisecondCounterHiRes() - p0;
        };
        const auto median = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v.empty() ? 0.0 : v[v.size() / 2]; };
        std::map<juce::String, int> askedKinds;
        const auto run = [&](int frames) -> std::pair<double, double>
        {
            std::vector<double> work, paint, whole;
            askedKinds.clear();
            for (int i = 0; i < frames; ++i)
            {
                for (int b = 0; b < 3; ++b)
                {
                    juce::MidiBuffer midi;
                    if (i == 0 && b == 0)
                        for (const int note : { 48, 52, 55, 60 })
                            midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                    buffer.clear();
                    synth->processBlock(buffer, midi);
                }
                repaints.forget();
                now += 1.0 / 60.0;
                const double t0 = juce::Time::getMillisecondCounterHiRes();
                board.frame(now);
                const double t1 = juce::Time::getMillisecondCounterHiRes();
                juce::RectangleList<int> dirty;
                for (std::size_t k = 0; k < repaints.since().size(); ++k)
                    if (auto* c = repaints.since()[k]; c != nullptr)
                        dirty.add(board.getLocalArea(c, repaints.areasSince()[k]));
                const double ms = dirty.isEmpty() ? 0.0 : paintArea(dirty);
                if (i >= 10)
                {
                    work.push_back(t1 - t0);
                    paint.push_back(ms);
                    whole.push_back(t1 - t0 + ms);
                    for (auto* c : repaints.since())
                        if (c != nullptr)
                            ++askedKinds[juce::String(typeid(*c).name()).fromLastOccurrenceOf("::", false, false).fromLastOccurrenceOf(" ", false, false)];
                }
            }
            juce::String who;
            for (const auto& [k, n] : askedKinds)
                who << k << " " << juce::String(static_cast<double>(n) / static_cast<double>(std::max(1, frames - 10)), 1) << "; ";
            logMessage("  asked a frame (on average): " + who + "the frame's work and paint together, median " + juce::String(median(whole), 2) + " ms");
            return { median(work), median(paint) };
        };
        const auto report = [&](const juce::String& what, std::pair<double, double> r)
        {
            logMessage(what + " (ms, median of the frames after the first ten, software renderer at 175 %): the frame's work " + juce::String(r.first, 3)
                       + ", painting what moved " + juce::String(r.second, 2) + " (WP32's target: under 3 a frame)");
            return r;
        };
        const auto open = report("lid open: a chord on Supersaw, the bars, the scope, the meters, the compressor's dot in view", run(90));
        int place = -1;
        for (int p = 0; p < 12 && place < 0; ++p)
            if (board.rack().viewOf(2, p).code == "I1")
                place = p;
        expect(place >= 0 && board.rack().screenMarkOf(2, place).has_value(), "the compressor's dot showing while the chord plays");
        expect(open.second < 7.5, "lid open, everything live, painting: " + juce::String(open.second, 2));
        // release the chord, close the lid, the sound's arp on
        {
            juce::MidiBuffer midi;
            for (const int note : { 48, 52, 55, 60 })
                midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            buffer.clear();
            synth->processBlock(buffer, midi);
        }
        // 0.25.0 (D604): the Editor view hidden; the Play view shown with the sound's arp on. 0.29.0: no pattern screen
        // any more; the Learn lamp is the lanes' only part that moves by itself. 0.32.0 (D647): Play and Editor are one
        // pair, exactly one on: Play's click hides the Editor (a click on the lit Editor keeps it)
        expect(panel->clickForMcp("view.play").startsWith("Clicked"));
        expect(! synth->getViewState().lidOpen, "the Editor hidden");
        expect(synth->getViewState().playOpen, "the Play view shown, the arp's box in it");
        namespace ids = coolsynth::parameters::ids;
        if (auto* p = state.getParameter(ids::arpEnabled))
            p->setValueNotifyingHost(1.0f);
        if (auto* p = state.getParameter(ids::arpOctaveRange))
            p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        panel->frameNow();
        const auto closed = report("lid closed: the chord through the sound's arp, the bars, the scope, the meters", run(90));
        expect(board.arpBox().arpOnShown(), "the Arp lane shows the arp on");
        expect(closed.second < 7.5, "lid closed, everything live, painting: " + juce::String(closed.second, 2));
        board.setShowingForTesting(false);
        synth->releaseResources();
        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelLiveFrameTimeTests panelLiveFrameTimeTests;
