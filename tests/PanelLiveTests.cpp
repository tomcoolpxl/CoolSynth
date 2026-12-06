// The panel's live parts (D375, interface package WP08's second part, docs/design/interface-packages/WP08-live-parts.md):
// the source strip, the modulator row, live dots and the "Out" meter. Group "Panel". The processors and editors live on
// the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <typeinfo>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::controls::Knob;

    int presetIndex(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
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
        const juce::StringArray sources { "Noise", "Modal", "Kick" }, shapers { "Crusher", "Comb", "Drive" };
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
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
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

        beginTest("The live dot from a made-up record: a filter under Brightness, a Mix under Space, none where they agree; on a compact bar and a small knob too (D431)");
        liveDots(*synth, *panel);

        beginTest("The meter's cells from a made-up record: up at once, down at its rate, red only with the clip's flag");
        meter(*synth, *panel);

        beginTest("The modulator row folded: a chip's settings where the effects are, back by the same chip or the ×; with the effects folded too, the row unfolds");
        foldedClicks(*synth, *panel);

        beginTest("D394: a held key in the panel's orange, the key under the mouse with its foot line; the typing box, a well as wide as its text over the neighbours");
        smallStates(*synth, *panel);

        beginTest("D396: the Matrix's chosen row, a wash and an orange bar; its chosen grid knob, a ring round it (WP16) and its box");
        matrixChosen(*synth, *panel);

        beginTest("A saved sound of another version clicked in the list: its words on the hint line, the sound in work untouched");
        refusedSound(*synth, *panel);

        beginTest("A card's arrow says what a click does now: compact, then open");
        {
            auto& map = panel->board().map();
            auto* arrow = map.find("card.A.G1.compact");
            expect(arrow != nullptr);
            if (arrow != nullptr)
            {
                const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
                expect(arrow->getHelpText().startsWith("A" + dot + "G1 ") && arrow->getHelpText().endsWith(dot + "click: collapse"), arrow->getHelpText());
                expect(panel->clickForMcp("card.A.G1.compact").startsWith("Clicked"));
                panel->frameNow();
                expect(map.find("card.A.G1.compact")->getHelpText().endsWith(dot + "click: expand"), "compact: its arrow expands it");
                expect(panel->clickForMcp("card.A.G1.compact").startsWith("Clicked"));
                panel->frameNow();
                expect(map.find("card.A.G1.compact")->getHelpText().endsWith(dot + "click: collapse"), "open again");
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
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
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
        const juce::Rectangle<int> chip { 73, editorTop + 414, 114, 40 };
        const juce::Rectangle<int> knob { 1205, editorTop + 290 + 26, 50, 50 };
        const juce::Rectangle<int> meterCells { 1074, 57 + 20, 45, 86 };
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
        const int editorTop = rack.editorTop();
        const auto m = rack.measures();
        expectWithinAbsoluteError(m.stripTop, 412.0f, 0.01f, "the strip 8 under the effects row (404), as the rows (D406)");
        expectWithinAbsoluteError(m.modulatorTop, 542.0f, 0.01f, "the modulator row 8 under the strip's 122");
        expectEquals(board.getHeight(), 1082, "the open lid");
        auto& strip = rack.strip();
        expectEquals(strip.chipCount(), 19, "nineteen chips");
        for (int i = 0; i < strip.chipCount(); ++i)
        {
            auto& chip = strip.chip(i);
            const auto inBoard = board.getLocalArea(&chip, chip.getLocalBounds());
            const int line = i < 10 ? 0 : 1, column = i - line * 10;
            const float x = coolsynth::panel::SourceStrip::chipX(column); // on the rack's lines, whole widths (D406)
            expectWithinAbsoluteError(static_cast<float>(inBoard.getX()), x, 0.5f, "chip " + juce::String(i) + "'s place across");
            expectWithinAbsoluteError(inBoard.getY(), editorTop + 412 + 64 * line, 1, "chip " + juce::String(i) + "'s line");
            expect(strip.getBounds().contains(inBoard), "inside the strip: " + inBoard.toString());
            // its name fits on one line, 3 from each side (the page's own check)
            const auto name = coolsynth::panel::sources::all()[static_cast<std::size_t>(i)].name.toUpperCase();
            const float w = coolsynth::panel::widthOf(coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 10.0f, 0.08f), name);
            expect(w <= coolsynth::panel::SourceStrip::chipWidth(column) - 6.0f, name + " fits its chip: " + juce::String(w, 1));
        }
        expectWithinAbsoluteError(coolsynth::panel::SourceStrip::chipX(9) + coolsynth::panel::SourceStrip::chipWidth(9), 1263.0f, 0.01f, "the chips from 71 to the right line, 1263 (D406)");
        // the row folded: its line of 24, the window 86 lower, and back
        auto& view = synth.getViewState();
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(view.modulatorRowFolded, "folded");
        expectEquals(board.getHeight(), 1082 - 86, "folded, 86 lower");
        expectEquals(rack.modulatorRow().getHeight(), 24 + 6);
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(! view.modulatorRowFolded && board.getHeight() == 1082, "shown again");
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
        const auto boundTo = [&](const juce::String& name) -> juce::String
        {
            auto* k = dynamic_cast<Knob*>(map.find(name));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };
        expect(panel.clickForMcp("source.lfo2").startsWith("Clicked"));
        expectEquals(view.selectedModulator, juce::String("lfo2"), "chosen");
        expectEquals(boundTo("modrow.shape"), juce::String("pA.lfo2.shape"));
        expectEquals(boundTo("modrow.rate"), juce::String("pA.lfo2.rate"));
        expectEquals(boundTo("modrow.oneShot"), juce::String("pA.lfo2.oneShot"));
        expect(map.find("modrow.wheelToLfo1") == nullptr, "LFO 2 has no Wheel");
        expectEquals(static_cast<int>(row.knobs().size()), 9, "nine settings");
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 10, "LFO 1's tenth, the wheel");
        expectEquals(boundTo("modrow.wheelToLfo1"), juce::String("pA.voice.wheelToLfo1"));
        expect(panel.clickForMcp("source.env3").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 14, "an envelope's fourteen");
        expectEquals(boundTo("modrow.times"), juce::String("pA.env3.times"), "Times, the engine part's setting");
        expect(panel.clickForMcp("source.genv").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 13, "the global envelope's thirteen");
        expectEquals(boundTo("modrow.trigger"), juce::String("pA.genv.trigger"));
        expect(panel.clickForMcp("source.chaos").startsWith("Clicked"));
        expectEquals(static_cast<int>(row.knobs().size()), 1, "Chaos's one");
        expect(panel.clickForMcp("source.velocity").startsWith("Clicked"));
        expect(row.knobs().empty() && row.says().contains("nothing to set"), row.says());
        // a knob of the row turns its setting, one undo step; its name opens the knob's box
        expect(panel.clickForMcp("source.env2").startsWith("Clicked"));
        if (auto* attack = dynamic_cast<Knob*>(map.find("modrow.attack")))
        {
            auto* p = attack->parameter();
            const float before = p->getValue();
            attack->setFromOutside(0.25f);
            expectWithinAbsoluteError(p->getValue(), 0.25f, 0.001f, "set");
            expect(synth.undo(), "one undo step");
            expectWithinAbsoluteError(p->getValue(), before, 1.0e-5f);
            expect(panel.clickForMcp("modrow.attack.name").startsWith("Clicked"));
            expect(panel.board().rack().box().isOpen() && panel.board().rack().box().place().setting.id == "pA.env2.attack", "its box");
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
        expectEquals(back.selectedModulator, juce::String("env2"), "the choice comes back with the session");
        file.getFile().deleteFile();
        // read_screen says the chosen one and which are used
        const auto screen = panel.describeForMcp();
        expect(screen.contains("the chosen one Env 2") && screen.contains("used:"), screen.fromFirstOccurrenceOf("Sources of layer", true, false).substring(0, 200));
        expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
    }

    void stepped(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& state = synth.getValueTreeState();
        expect(panel.clickForMcp("source.step").startsWith("Clicked"));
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
        expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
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
        expectEquals(used, 19, "every source used");
        board.showLive(madeUpRecord(), 10.0);
        const auto markOf = [&](const juce::String& key) { return strip.markArea(chipIndex(key)); };
        const auto chipOf = [&](const juce::String& key) { return strip.chip(chipIndex(key)).getBounds(); };
        // Env 1 in its decay at 0.8: on its decay, under the peak
        if (const auto m = markOf("env1"))
            expect(chipOf("env1").contains(*m) && m->getCentreY() > chipOf("env1").getY() + 6, "Env 1's mark on its decay: " + m->toString());
        else
            expect(false, "Env 1's mark");
        expect(! markOf("genv").has_value(), "Global Env idle in this record (stage 0): no mark");
        // LFO 1 at 0.3 of its sine: 4 + 0.3 of the picture's width in, near its top (sin 0.6 pi = 0.95)
        if (const auto m = markOf("lfo1"))
        {
            const auto c = chipOf("lfo1");
            const float x = static_cast<float>(c.getX()) + 1.0f + 4.0f + (coolsynth::panel::SourceStrip::chipWidth(0) - 2.0f - 8.0f) * 0.3f;
            expectWithinAbsoluteError(static_cast<float>(m->getCentreX()), x, 1.5f, "LFO 1's mark at its phase");
            expectWithinAbsoluteError(static_cast<float>(m->getCentreY()), static_cast<float>(c.getY()) + 1.0f + 20.0f - 14.0f * 0.951f, 1.5f, "on its wave");
        }
        else
            expect(false, "LFO 1's mark");
        // a line at the value now: Velocity 0.8 from the foot, Pitch Bend -0.6 about the middle
        if (const auto m = markOf("velocity"))
            expectWithinAbsoluteError(static_cast<float>(m->getCentreY()), static_cast<float>(chipOf("velocity").getY()) + 1.0f + 34.0f - 28.0f * 0.8f, 1.5f, "Velocity's line");
        else
            expect(false, "Velocity's line");
        if (const auto m = markOf("bend"))
            expectWithinAbsoluteError(static_cast<float>(m->getCentreY()), static_cast<float>(chipOf("bend").getY()) + 1.0f + 20.0f + 14.0f * 0.6f, 1.5f, "Pitch Bend's line");
        else
            expect(false, "Pitch Bend's line");
        expect(markOf("step").has_value(), "the playing step lit");
        // no note: an envelope's mark goes
        auto quiet = madeUpRecord();
        quiet.layers[0].envelopeStage = {};
        board.showLive(quiet, 10.1);
        expect(! markOf("env1").has_value(), "no note sounding: no mark on Env 1");
        // a source not used: no mark
        while (synth.undo())
            ;
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        board.showLive(madeUpRecord(), 10.2);
        expect(! strip.used(chipIndex("env3")) && ! markOf("env3").has_value(), "Env 3 not used: no mark");
    }

    void liveDots(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& map = board.map();
        panel.frameNow();
        // P1, Supersaw's SVF: its Cutoff as the record has it, after Brightness, in its own units
        auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P1.knob.1"));
        auto* mix = dynamic_cast<Knob*>(map.find("card.M.F1.knob.3")); // Delay's Mix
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

        // D431: a compact bar and a very narrow card's small knob show the dot as a knob does. P1 compact, F1 very narrow
        auto& view = synth.getViewState();
        view.compactCards.insert("A.P1");
        view.cardSizes["M.F1"] = 2;
        board.viewChanged();
        board.rack().row(2).lookAgain();
        panel.frameNow();
        auto* bar = map.find("card.A.P1.bar.1"); // the Cutoff's bar
        auto* small = dynamic_cast<Knob*>(map.find("card.M.F1.knob.3")); // Delay's Mix, small
        expect(bar != nullptr && shownWithin(bar, &board), "P1's Cutoff as a compact bar");
        expect(small != nullptr && shownWithin(small, &board) && small->box().getWidth() == 18, "F1's Mix as a small knob");
        if (bar == nullptr || small == nullptr)
            return;
        // the bar's dot: 4.4 across at its place along the inside (0.8, or 0.2 where the Cutoff is past the middle), its
        // foot on the inside's foot, in the live ink; read off its picture
        const float at = cutoff->value() < 0.5f ? 0.8f : 0.2f;
        const auto liveInk = board.rack().skin().colours.live;
        const auto dotPixel = [bar](float along)
        {
            const auto image = bar->createComponentSnapshot(bar->getLocalBounds(), true, 1.0f);
            const float x = 1.0f + (static_cast<float>(bar->getWidth()) - 2.0f) * along;
            return image.getPixelAt(static_cast<int>(std::floor(x)), bar->getHeight() - 4);
        };
        const auto inkLike = [](juce::Colour a, juce::Colour b)
        {
            return std::abs(a.getRed() - b.getRed()) <= 8 && std::abs(a.getGreen() - b.getGreen()) <= 8 && std::abs(a.getBlue() - b.getBlue()) <= 8;
        };
        f = madeUpRecord();
        f.layers[0].slots[3].value[0] = sv3::descriptorToUnits(d, at);
        f.master[0][2] = juce::jlimit(0.0f, 1.0f, small->value() + 0.3f);
        board.showLive(f, 20.3);
        expect(inkLike(dotPixel(at), liveInk), "a dot on the Cutoff's bar at " + juce::String(at) + ": " + dotPixel(at).toDisplayString(true));
        expect(small->liveShown().has_value(), "a dot on the small Mix");
        if (small->liveShown())
            expectWithinAbsoluteError(*small->liveShown(), juce::jlimit(0.0f, 1.0f, small->value() + 0.3f), 0.001f, "where Space puts it");
        // a picture of both, beside the test program, both themes
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            board.showLive(f, 20.4 + 0.1 * t);
            auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile(juce::String("panel-live-compact") + (t == 0 ? "" : "-silver") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
        // no note: no dot on the bar; the small Mix where its knob is: none
        f.layers[0].voices = 0;
        f.master[0][2] = small->value();
        board.showLive(f, 20.7);
        expect(! inkLike(dotPixel(at), liveInk), "no note: no dot on the Cutoff's bar");
        expect(! small->liveShown().has_value(), "the small Mix where its knob is: no dot");
        view.compactCards.erase("A.P1");
        view.cardSizes.erase("M.F1");
        board.viewChanged();
        board.rack().row(2).lookAgain();
        panel.frameNow();
    }

    void meter(SynthAudioProcessor&, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& play = board.playStrip();
        sv3::LiveFrame f {};
        f.outputPeakLeft = 0.52f; // -5.7 dB: lit up to the cell of -6 dB, the eighth (D397's scale)
        f.outputPeakRight = 0.1f; // -20 dB
        board.showLive(f, 30.0);
        expectEquals(play.meterCells()[0], 8, "left at -5.7 dB: eight cells");
        expectEquals(play.meterCells()[1], 4, "right at -20 dB: four cells (-60, -48, -36, -24)");
        expect(! play.meterClipLit(), "no clip: the red cells dark");
        f.outputClipped = 1;
        board.showLive(f, 30.05);
        expect(play.meterClipLit(), "the clip works: red");
        // silence: it falls 20 dB in 1.7 s, so 10 dB in 0.85 s
        f = {};
        board.showLive(f, 30.05 + 0.85);
        expectEquals(play.meterCells()[0], 5, "-5.7 dB less 10 dB: five cells (to -18)");
        expect(! play.meterClipLit(), "the red cells only with the flag");
        expect(play.meterSays().contains("Out:"), play.meterSays());
        expect(panel.describeForMcp().contains("meter, Out:"), "read_screen says the meter");
        f.outputPeakLeft = 0.95f; // -0.45 dB: all ten
        board.showLive(f, 31.0);
        expectEquals(play.meterCells()[0], 10, "at -0.45 dB: all ten");
        f = {};
        board.showLive(f, 41.0);
        expectEquals(play.meterCells()[0], 0, "fallen to nothing");
    }

    void foldedClicks(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto& view = synth.getViewState();
        const auto boundTo = [&](const juce::String& name) -> juce::String
        {
            auto* k = dynamic_cast<Knob*>(map.find(name));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(view.modulatorRowFolded);
        const int height = board.getHeight();
        auto& effects = rack.row(2);
        auto& inPlace = rack.modulatorRowInEffects();
        // a chip clicked: its settings take the effects row's place, the window as tall
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
        expect(rack.settingsInEffects() && inPlace.isVisible() && ! effects.isVisible(), "LFO 1's settings where the effects are");
        expectEquals(inPlace.getY(), effects.getY(), "in the effects row's place");
        expectEquals(board.getHeight(), height, "the window keeps its height");
        expect(view.modulatorRowFolded, "the row stays folded, its line as drawn");
        expectEquals(boundTo("modrow.shape"), juce::String("pA.lfo1.shape"), "its knobs");
        if (auto* shape = map.find("modrow.shape"))
            expect(shownWithin(shape, &board) && inPlace.getBounds().contains(board.getLocalArea(shape, shape->getLocalBounds())), "inside the row in the effects' place");
        expect(panel.describeForMcp().contains("in the effects' place"), "read_screen says where it is");
        // another chip: it stays, with that source; the same chip again: the effects come back
        expect(panel.clickForMcp("source.env2").startsWith("Clicked"));
        expect(rack.settingsInEffects() && boundTo("modrow.attack") == "pA.env2.attack", "Env 2 in its place");
        expect(panel.clickForMcp("source.env2").startsWith("Clicked"));
        expect(! rack.settingsInEffects() && ! inPlace.isVisible() && effects.isVisible(), "the same chip again: the effects back");
        // the row's own arrow beside the source's name (D398); no ×
        expect(panel.clickForMcp("source.chaos").startsWith("Clicked"));
        expect(rack.settingsInEffects(), "Chaos in its place");
        expect(map.find("modrow.close") == nullptr, "no ×");
        expect(panel.clickForMcp("modrow.arrow").startsWith("Clicked"));
        expect(! rack.settingsInEffects() && effects.isVisible(), "the arrow gives the effects their place back");
        // an envelope's row: nothing over its last knob
        expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
        if (auto* last = map.find("modrow.oneShot"))
        {
            const auto knobArea = inPlace.getLocalArea(last, last->getLocalBounds());
            for (auto* c : inPlace.getChildren())
                if (c != last && c->isVisible() && board.map().nameOf(*c).isNotEmpty() && ! board.map().nameOf(*c).startsWith("modrow.oneShot"))
                    expect(! c->getBounds().intersects(knobArea.reduced(4, 0)), board.map().nameOf(*c) + " over One Shot");
        }
        else
            expect(false, "One Shot in the effects' place");
        expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
        expect(! rack.settingsInEffects(), "the same chip again");
        // a picture of the row in the effects' place, both themes
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            board.showLive(madeUpRecord(), 70.0 + t);
            auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile(juce::String("panel-live-in-effects") + (t == 0 ? "" : "-silver") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        expect(panel.clickForMcp("modrow.arrow").startsWith("Clicked"));
        // with the effects row folded too, a click unfolds the modulator row
        expect(panel.clickForMcp("rack.A.effects").startsWith("Clicked"));
        expect(view.effectsFolded);
        const int both = board.getHeight();
        expect(panel.clickForMcp("source.lfo2").startsWith("Clicked"));
        expect(! view.modulatorRowFolded && ! rack.settingsInEffects(), "the row unfolds");
        expectEquals(board.getHeight(), both + 86, "the window grows by the row");
        expect(panel.clickForMcp("rack.A.effects").startsWith("Clicked"));
        expect(! view.effectsFolded && ! view.modulatorRowFolded);
        expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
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
        const auto save = [&](const juce::Image& image, const juce::String& name)
        {
            const auto file = folder.getChildFile(name + ".png");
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
            save(image, juce::String("panel-keys-held") + (t == 0 ? "" : "-silver"));
            const auto held = keyboard->getRectangleForKey(48).getCentre().withY(static_cast<float>(keyboard->getHeight()) - 8.0f).toInt();
            const auto c = image.getPixelAt(held.x, held.y);
            expect(c.getRed() > 200 && c.getGreen() > 90 && c.getGreen() < 170 && c.getBlue() < 90, "a held white key in the orange: " + c.toDisplayString(false));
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
        expect(knob != nullptr);
        if (knob == nullptr)
            return;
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
                save(card.createComponentSnapshot(card.getLocalBounds(), true, 2.0f), juce::String("panel-typing") + (t == 0 ? "" : "-silver"));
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
                const auto file = folder.getChildFile(juce::String("panel-matrix-chosen-") + (grid ? "grid" : "list") + (t == 0 ? "" : "-silver") + ".png");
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
                    const auto file = folder.getChildFile(juce::String("panel-typing-matrix") + (t == 0 ? "" : "-silver") + ".png");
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
        const auto name = synth.getPatchName();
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
            expectEquals(synth.getPatchName(), name, "the sound in work kept its name");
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
        expect(checked >= 19 + 14 + 1, "the names checked: " + juce::String(checked));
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
            theme = t == 0 ? juce::String() : juce::String("-silver");
            board.setSkin(t, true);
            view.modulatorRowFolded = false;
            board.viewChanged();
            for (const auto* key : { "env1", "lfo1", "step", "velocity" })
            {
                expect(panel.clickForMcp("source." + juce::String(key)).startsWith("Clicked"));
                shoot(juce::String("live-") + (juce::String(key) == "env1" ? "envelope" : juce::String(key) == "lfo1" ? "lfo" : juce::String(key) == "step" ? "step" : "nothing"));
            }
            expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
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

    void nameColumns(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& row = board.rack().modulatorRow();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            for (const auto& s : coolsynth::panel::sources::all())
            {
                expect(panel.clickForMcp("source." + s.key).startsWith("Clicked"));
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
        expect(panel.clickForMcp("source.env1").startsWith("Clicked"));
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
            const auto file = folder.getChildFile(juce::String("panel-live-supersaw") + (t == 0 ? "" : "-silver") + ".png");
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

/* The glass of the Play strip (WP10 chunks 2 and 3): its layout for every type at the fullest case, the shared ground,
   a slot switched off left out, an empty layer B's line, a click on a block opening its card, every trace at its own
   peak and repainted only when it moved. */
class PanelGlassTests final : public juce::UnitTest
{
public:
    PanelGlassTests() : juce::UnitTest("Panel: the glass", "Interface") {}

    using PlayStrip = coolsynth::panel::PlayStrip;

    void runTest() override
    {
        beginTest("The layout at the fullest case for every type: one block width, the full name, the short name or the tag alone, no name outside its block");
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

        beginTest("The shared ground only with two sources or more, as far before the first as after the last");
        grounds(*synth, *panel);

        beginTest("A slot switched off is left out, its neighbours keep their codes, the others take the width");
        offSlot(*synth, *panel);

        beginTest("An empty layer B keeps its line and its letter");
        emptyB(*synth, *panel);

        beginTest("A click on a block opens the lid on its card");
        clicks(*synth, *panel);

        beginTest("Every trace at its own peak, quiet or loud; a trace that did not move by half a pixel is not repainted");
        traces(*synth, *panel);

        beginTest("A filter's mode after its name (D442 view 2): SVF · HP and Ladder · LP24 on the drawn sound, the mode the first to go, no other type with words");
        modes(*synth, *panel);

        while (synth->undo())
            ;
        synth->setCurrentProgram(presetIndex("Supersaw"));
        panel->frameNow();
        editor.reset();
    }

    /** The types a slot of the kind can take, the empty one left out. */
    static juce::StringArray typesOf(SynthAudioProcessor& synth, const juce::String& typeId)
    {
        juce::StringArray all;
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            for (int i = 1; i < c->choices.size(); ++i)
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
        return p;
    }

    void everyType(SynthAudioProcessor& synth)
    {
        using M = PlayStrip::Measures;
        const auto sources = typesOf(synth, "pA.g1.type"), shapers = typesOf(synth, "pA.p1.type"), effects = typesOf(synth, "pA.i1.type");
        expect(sources.size() >= 15 && shapers.size() >= 7 && effects.size() >= 14,
               "the types: " + juce::String(sources.size()) + " sources, " + juce::String(shapers.size()) + " filters and shapers, " + juce::String(effects.size()) + " effects");
        // the approved short names (WP10 chunk 2), each a type the engine has
        const std::pair<const char*, const char*> approved[] {
            { "Wavetable", "WT" }, { "String", "Str" }, { "Sample", "Smp" }, { "TB-303", "303" }, { "808 Drums", "808" }, { "808 Metal", "808" },
            { "808 Snare & Clap", "808" }, { "Ladder", "Ldr" }, { "Formant", "Form" }, { "Crusher", "Crush" }, { "Folder", "Fold" }, { "Phaser", "Pha" },
            { "Flanger", "Flng" }, { "Chorus", "Cho" }, { "Delay", "Dly" }, { "Reverb", "Rev" }, { "Compressor", "Comp" }, { "Stutter", "Stut" }
        };
        for (const auto& [type, brief] : approved)
        {
            expectEquals(PlayStrip::shortNameOf(type), juce::String(brief), juce::String("the short name of ") + type);
            expect(sources.contains(type) || shapers.contains(type) || effects.contains(type), juce::String("a type the engine has: ") + type);
        }
        for (const auto& t : { "VA", "Noise", "SVF", "Comb", "Drive", "LoFi", "EQ", "Pump", "Grain", "Room", "Pitch", "Amp" })
            expectEquals(PlayStrip::shortNameOf(t), juce::String(t), juce::String(t) + " stays whole");

        // the fullest case: 13 blocks a layer and 6 master effects share the room
        const float fullWidth = (M::meterX - (M::firstX + M::toJoint + M::toEffects + M::toMeter) - 12.0f * M::gap - 5.0f * M::gap) / 19.0f;
        const auto font = coolsynth::panel::type::glassName();
        const auto check =[&](const PlayStrip::Glass& glass, const juce::String& what)
        {
            expectWithinAbsoluteError(glass.w, fullWidth, 0.01f, what + ": one block width");
            expectEquals(static_cast<int>(glass.blocks.size()), 32, what + ": every block");
            for (const auto& b : glass.blocks)
            {
                expectWithinAbsoluteError(b.w, glass.w, 0.001f, what + ": " + b.block.code + " as wide as every block");
                if (b.block.code.isNotEmpty())
                    expect(b.tagWidth <= b.w, what + ": " + b.block.code + "'s tag inside its block, " + juce::String(b.tagWidth, 1) + " in " + juce::String(b.w, 1));
                expect(b.shown.isEmpty() || b.nameX + coolsynth::panel::widthOf(font, b.shown) <= b.x + b.w + 0.01f,
                       what + ": " + b.block.code + " " + b.shown + " inside its block");
                const auto full = b.block.name.toUpperCase(), brief = PlayStrip::shortNameOf(b.block.name).toUpperCase();
                expect(b.form == 0 ? b.shown == full : b.form == 1 ? b.shown == brief : b.shown.isEmpty(), what + ": " + b.block.code + "'s name as its form says");
                const float room = b.x + b.w - b.nameX;
                if (b.form > 0)
                    expect(coolsynth::panel::widthOf(font, full) > room, what + ": " + b.block.name + " shown short only when it does not fit");
                if (b.form > 1)
                    expect(coolsynth::panel::widthOf(font, brief) > room, what + ": " + b.block.name + " its tag alone only when its short name does not fit");
            }
            // the meter as the rule spans it: the last effect's end and 42
            const auto& last = glass.blocks.back();
            expectWithinAbsoluteError(last.x + last.w + M::toMeter, M::meterX, 0.01f, what + ": the meter after the last effect");
        };
        for (const auto& t : sources)
            check(PlayStrip::layOut(fullest(t, "Ladder", "Compressor")), "the fullest case, G1 " + t);
        for (const auto& t : shapers)
            check(PlayStrip::layOut(fullest("Wavetable", t, "Compressor")), "the fullest case, P1 " + t);
        for (const auto& t : effects)
            check(PlayStrip::layOut(fullest("Wavetable", "Ladder", t)), "the fullest case, I1 and F1 " + t);
        logMessage("the fullest case: block width " + juce::String(fullWidth, 2) + ", room for a name "
                   + juce::String(fullWidth - (2.0f * 6.0f + 7.0f + 6.0f), 2) + " after a tag");

        // each type's name at the block widths of the fullest, the middle (834 / 9) and the drawn case (918 / 6), for the
        // report: what it shows and what each name needs
        juce::StringArray lines;
        const auto logType = [&](const juce::String& type, const juce::String& code)
        {
            juce::String line = type + " (" + code + "):";
            for (const float w : { fullWidth, 834.0f / 9.0f, 918.0f / 6.0f })
            {
                const float tagEnd = code.isEmpty() ? 0.0f : static_cast<float>(code.length()) * 6.0f + 7.0f + 6.0f, room = w - tagEnd;
                const auto full = type.toUpperCase(), brief = PlayStrip::shortNameOf(type).toUpperCase();
                const float needFull = coolsynth::panel::widthOf(font, full), needBrief = coolsynth::panel::widthOf(font, brief);
                line << " at " << juce::String(w, 1) << " room " << juce::String(room, 1) << ": "
                     << (needFull <= room ? full : needBrief <= room ? brief : juce::String("tag alone"))
                     << " (" << full << " " << juce::String(needFull, 1) << ", " << brief << " " << juce::String(needBrief, 1) << ");";
            }
            lines.add(line);
        };
        for (const auto& t : sources)
            logType(t, "G1");
        for (const auto& t : shapers)
            logType(t, "P1");
        for (const auto& t : effects)
            logType(t, "I1");
        logType("Amp", {});
        logMessage("each type's name on the glass:\n" + lines.joinIntoString("\n"));
    }

    void grounds(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        const auto source = [](int i, const juce::String& type) { return PlayStrip::Block { "G" + juce::String(i + 1), type, 0, i }; };
        const PlayStrip::Block amp { {}, "Amp", 3, sv3::liveTraceAmp };
        for (int n = 1; n <= 3; ++n)
        {
            PlayStrip::Picture p;
            for (int i = 0; i < n; ++i)
                p.layers[0].push_back(source(i, "VA"));
            p.layers[0].push_back(amp);
            p.layers[1] = { source(0, "VA"), source(1, "Noise"), amp };
            p.effects.push_back({ "F1", "Reverb", 2, 0 });
            const auto glass = PlayStrip::layOut(p);
            expectEquals(static_cast<int>(glass.grounds.size()), n >= 2 ? 2 : 1, juce::String(n) + " sources in A, two in B: the grounds");
            for (std::size_t r = 0; r < 2; ++r)
            {
                std::vector<PlayStrip::Laid> sources;
                for (const auto& b : glass.blocks)
                    if (b.row == static_cast<int>(r) && b.block.colour == 0)
                        sources.push_back(b);
                if (sources.size() < 2)
                    continue;
                const auto& g = glass.grounds[r == 1 && n >= 2 ? 1 : 0]; // A's first when it has one
                const float before = sources.front().x - g.getX(), after = g.getRight() - (sources.back().x + sources.back().w);
                expectWithinAbsoluteError(before, 9.0f, 0.001f, "the ground 9 before the first source");
                expectWithinAbsoluteError(after, 9.0f, 0.001f, "the ground 9 after the last source");
                for (std::size_t i = 0; i + 1 < sources.size(); ++i)
                    expect(sources[i].after == PlayStrip::Laid::After::plus, "a + between sources, no arrow");
            }
        }
        // the panel: the middle case has two sources in A and one in B
        middleCase(synth);
        panel.frameNow();
        const auto& shown = panel.board().playStrip().glassShown();
        expectEquals(static_cast<int>(shown.grounds.size()), 1, "the middle case: A's two sources on a ground, B's one on none");
        if (! shown.grounds.empty())
            expect(shown.grounds.front().getY() < PlayStrip::Measures::rowB, "the ground on row A");
        logMessage(panel.board().playStrip().pictureSays());
    }

    void offSlot(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        auto& state = synth.getValueTreeState();
        middleCase(synth);
        panel.frameNow();
        const float before = strip.glassShown().w;
        expect(board.map().find("glass.A.G2") != nullptr, "G2 Noise on the glass");
        auto* g2 = state.getParameter("pA.g2.on");
        auto* i3 = state.getParameter("pB.i3.on");
        expect(g2 != nullptr && i3 != nullptr, "the slots' switches");
        if (g2 == nullptr || i3 == nullptr)
            return;
        g2->setValueNotifyingHost(0.0f);
        panel.frameNow();
        expect(strip.pictureShown().off.contains("A G2 Noise"), "A G2 Noise off: " + strip.pictureShown().off.joinIntoString(", "));
        expect(board.map().find("glass.A.G2") == nullptr, "G2 left out");
        expect(board.map().find("glass.A.G1") != nullptr && board.map().find("glass.A.P1") != nullptr, "the others there with their codes");
        juce::StringArray codes;
        for (const auto& b : strip.glassShown().blocks)
            if (b.row == 0)
                codes.add(b.block.code.isEmpty() ? juce::String("Amp") : b.block.code);
        expectEquals(codes.joinIntoString(" "), juce::String("G1 P1 P2 Amp I1"), "layer A's blocks keep their codes");
        expect(strip.glassShown().grounds.empty(), "one source left in A: no ground");
        expect(strip.pictureSays().contains("off, left out: A G2 Noise"), strip.pictureSays());
        expectWithinAbsoluteError(strip.glassShown().w, before, 0.001f, "B the longer line still: the width as before");
        // B's I3 off too: both lines five blocks, the blocks wider
        i3->setValueNotifyingHost(0.0f);
        panel.frameNow();
        expect(strip.glassShown().w > before + 10.0f, "the others take the width: " + juce::String(before, 2) + " to " + juce::String(strip.glassShown().w, 2));
        logMessage("two slots off: " + strip.pictureSays());
        g2->setValueNotifyingHost(1.0f);
        i3->setValueNotifyingHost(1.0f);
        panel.frameNow();
        expect(board.map().find("glass.A.G2") != nullptr && strip.pictureShown().off.isEmpty(), "on again, shown again");
        expectWithinAbsoluteError(strip.glassShown().w, before, 0.001f, "and the width as before");
    }

    void emptyB(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        synth.getInterfaceModel().clearLayer(1);
        panel.frameNow();
        expect(strip.pictureShown().layers[1].empty(), "layer B empty");
        expect(strip.glassShown().ends[1] < 0.0f && strip.glassShown().ends[0] > 0.0f, "A's line, none in B");
        for (const auto& b : strip.glassShown().blocks)
            expect(b.row != 1, "no block on B's line");
        expect(strip.pictureSays().contains("B: empty"), strip.pictureSays());
        // the letters, both printed (D417 way B), and their words on the hint line
        std::vector<coolsynth::kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, 1280, coolsynth::panel::PlayStrip::height, true, juce::SoftwareImageType());
        coolsynth::kit::listDrawnParts(&list);
        {
            juce::Graphics g(image);
            strip.paintStill(g);
        }
        coolsynth::kit::listDrawnParts(nullptr);
        const auto glass = PlayStrip::glassBounds();
        int letters = 0;
        for (const auto& p : list)
            if (p.kind == "text" && (p.text == "A" || p.text == "B") && glass.contains(p.area.getCentre()))
                ++letters;
        expectEquals(letters, 4, "A and B printed, each with its shadow");
        bool emptyWords = false;
        for (auto* c : strip.getChildren())
            emptyWords = emptyWords || c->getHelpText() == "Layer B: empty";
        expect(emptyWords, "Layer B: empty, on the hint line");
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        expect(! strip.pictureShown().layers[1].empty(), "Supersaw's B back");
    }

    static juce::String valueOf(coolsynth::panel::Board& board, const juce::String& name)
    {
        for (const auto& e : board.map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    void clicks(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& view = synth.getViewState();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        view.effectsFolded = false;
        view.compactCards.clear();
        board.viewChanged();
        if (view.lidOpen)
            expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(! view.lidOpen, "the lid closed");
        struct Case
        {
            const char* block;
            int tab;
            const char* card;
        };
        for (const auto& c : { Case { "glass.A.G1", 0, "card.A.G1" }, Case { "glass.B.G1", 1, "card.B.G1" }, Case { "glass.A.P2", 0, "card.A.P2" },
                               Case { "glass.B.amp", 1, "card.B.AMP" }, Case { "glass.master.F2", 0, "card.M.F2" } })
        {
            expect(board.map().find(c.block) != nullptr, juce::String(c.block) + " on the glass");
            const auto said = panel.clickForMcp(c.block);
            expect(said.startsWith("Clicked"), said);
            panel.frameNow();
            expect(view.lidOpen, juce::String(c.block) + ": the lid open");
            expectEquals(view.tab, c.tab, juce::String(c.block) + ": its layer's tab");
            const auto card = valueOf(board, c.card);
            expect(card.isNotEmpty(), juce::String(c.card) + " in view");
            logMessage(juce::String(c.block) + " clicked: " + c.card + " " + card);
            if (juce::String(c.card) == "card.A.G1" || juce::String(c.card) == "card.B.G1") // VA has settings beyond its four
                expect(card.contains("(unfolded"), juce::String(c.card) + " unfolded: " + card);
        }
        // a second click on the same block unfolds it again, not folds it
        expect(panel.clickForMcp("glass.A.G1").startsWith("Clicked"));
        panel.frameNow();
        expect(panel.clickForMcp("glass.A.G1").startsWith("Clicked"));
        panel.frameNow();
        expect(valueOf(board, "card.A.G1").contains("(unfolded"), "clicked twice: still unfolded");
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(! view.lidOpen);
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

    void traces(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        sv3::LiveFrame f {};
        for (std::size_t layer = 0; layer < 2; ++layer)
            for (std::size_t i = 0; i < f.layers[layer].traces.size(); ++i)
                f.layers[layer].traces[i] = i % 2 == 0 ? wave(127, 0.9f) : wave(12, 0.01f); // loud and quiet blocks side by side
        for (std::size_t i = 0; i < f.masterTraces.size(); ++i)
            f.masterTraces[i] = i % 2 == 0 ? wave(9, 0.004f) : wave(127, 0.7f);
        board.showLive(f, 50.0);
        const auto peaks = strip.tracePeaks();
        expectEquals(static_cast<int>(peaks.size()), static_cast<int>(strip.glassShown().blocks.size()), "a trace for every block");
        for (std::size_t i = 0; i < peaks.size(); ++i)
            expectWithinAbsoluteError(peaks[i], 0.85f, 0.01f, strip.glassShown().blocks[i].block.code + " " + strip.glassShown().blocks[i].block.name + " at its own peak");
        // the same record again, then one point moved by one step of 127 (a small part of a pixel): nothing repainted
        const int asked = strip.traceRepaints();
        board.showLive(f, 50.04);
        expectEquals(strip.traceRepaints(), asked, "the same traces: none repainted");
        f.layers[0].traces[0].points[10] = static_cast<std::int8_t>(f.layers[0].traces[0].points[10] + (f.layers[0].traces[0].points[10] > 0 ? -1 : 1));
        board.showLive(f, 50.08);
        expectEquals(strip.traceRepaints(), asked, "a point moved by less than half a pixel: none repainted");
        // G1's trace half a cycle on: it alone repainted
        f.layers[0].traces[0] = wave(127, 0.9f, 0.25f);
        board.showLive(f, 50.12);
        expectEquals(strip.traceRepaints(), asked + 1, "G1 moved: it alone repainted");
        // silence: flat, at no peak
        board.showLive(sv3::LiveFrame {}, 50.16);
        for (const auto p : strip.tracePeaks())
            expectWithinAbsoluteError(p, 0.0f, 0.001f, "silent: the flat line");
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

    /** The items of a Mode's list, as the engine's descriptor has them. */
    static juce::StringArray itemsOf(const pv::GenericSlotParameter& p)
    {
        const auto& d = p.currentDescriptor();
        for (int n = 0; n < d.usedParams; ++n)
        {
            const auto& one = d.params[static_cast<std::size_t>(n)];
            if (one.options != nullptr && juce::String(one.id) == "mode")
                return juce::StringArray::fromTokens(one.options, "|", {});
        }
        return {};
    }

    void modes(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& strip = board.playStrip();
        auto& model = synth.getInterfaceModel();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const auto middleDot = dot.trim();
        const auto font = coolsynth::panel::type::glassName();
        const auto need = [&font](const juce::String& text) { return coolsynth::panel::widthOf(font, text); };
        const auto blockOf = [&strip](int row, const juce::String& code)
        {
            for (const auto& b : strip.glassShown().blocks)
                if (b.row == row && b.block.code == code)
                    return std::optional<PlayStrip::Laid>(b);
            return std::optional<PlayStrip::Laid>();
        };
        const auto inside = [&](const PlayStrip::Laid& b, const juce::String& what)
        {
            expect(b.shown.isEmpty() || b.nameX + need(b.shown) <= b.x + b.w + 0.01f,
                   what + ": " + b.block.code + " " + b.shown + " inside its block, " + juce::String(need(b.shown), 1) + " in " + juce::String(b.x + b.w - b.nameX, 1));
        };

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
        // an item chosen by its name, as the card's list has it
        const auto choose = [](pv::GenericSlotParameter& p, const juce::String& item) { p.setValueNotifyingHost(p.getValueForText(item)); };
        choose(*svf, "HP");
        choose(*ladder, "LP24");
        expectEquals(svf->getCurrentValueAsText(), juce::String("HP"), "the SVF in HP");
        expectEquals(ladder->getCurrentValueAsText(), juce::String("LP24"), "the Ladder in LP24");
        panel.frameNow();
        expectWithinAbsoluteError(strip.glassShown().w, 918.0f / 6.0f, 0.01f, "the drawn sound's block width");
        const auto p1 = blockOf(0, "P1"), p2 = blockOf(0, "P2");
        expect(p1.has_value() && p2.has_value(), "P1 and P2 on the glass");
        if (! p1.has_value() || ! p2.has_value())
            return;
        expectEquals(p1->shown, ("SVF" + dot + "HP").toUpperCase(), "P1: its name and mode");
        expectEquals(p2->shown, ("Ladder" + dot + "LP24").toUpperCase(), "P2: its name and mode");
        expect(p1->withMode && p2->withMode, "both with their modes");
        for (const auto& b : strip.glassShown().blocks)
        {
            inside(b, "the drawn sound");
            if (b.block.code != "P1" && b.block.code != "P2")
                expect(b.block.mode.isEmpty() && ! b.withMode && ! b.shown.contains(middleDot), "the drawn sound: " + b.block.code + " " + b.block.name + ", its name alone: " + b.shown);
        }
        const auto says = strip.pictureSays();
        expect(says.contains("P1 SVF" + dot + "HP") && says.contains("P2 Ladder" + dot + "LP24"), "read_screen says the modes: " + says);
        expect(valueOf(board, "glass.A.P1").contains(("SVF" + dot + "HP").toUpperCase()), valueOf(board, "glass.A.P1"));
        logMessage("the drawn sound: " + says + "; P1 " + p1->shown + " needs " + juce::String(need(p1->shown), 1) + " of " + juce::String(p1->x + p1->w - p1->nameX, 1)
                   + ", P2 " + p2->shown + " " + juce::String(need(p2->shown), 1) + " of " + juce::String(p2->x + p2->w - p2->nameX, 1));

        // the mode follows the slot's setting, as a switch does
        choose(*svf, "BP");
        panel.frameNow();
        if (const auto b = blockOf(0, "P1"))
            expectEquals(b->shown, ("SVF" + dot + "BP").toUpperCase(), "P1's mode changed: the glass follows");
        choose(*svf, "HP");
        panel.frameNow();
        if (const auto b = blockOf(0, "P1"))
            expectEquals(b->shown, ("SVF" + dot + "HP").toUpperCase(), "and back");

        // every item of both lists, at every block width from the widest to the fullest case's: the name with its mode
        // where that fits, else the name alone, else the short name, else the tag alone; narrower, never more words;
        // never outside its block; no other block with words
        const std::vector<std::pair<juce::String, juce::StringArray>> lists { { "SVF", itemsOf(*svf) }, { "Ladder", itemsOf(*ladder) } };
        const float drawnRoom = 918.0f / 6.0f - 25.0f, middleRoom = 834.0f / 9.0f - 25.0f; // a block's width less "P1"'s tag and its gap
        juce::StringArray needs;
        for (const auto& [type, list] : lists)
        {
            expect(list.size() >= 4, type + "'s Mode list: " + list.joinIntoString("|"));
            for (const auto& item : list)
            {
                const auto named = (type + dot + item).toUpperCase(), full = type.toUpperCase(), brief = PlayStrip::shortNameOf(type).toUpperCase();
                std::vector<std::pair<float, int>> seen; // a block width and what P1 showed: 0 name and mode, 1 name, 2 short name, 3 tag alone
                for (int effects = 1; effects <= 6; ++effects)
                    for (int blocks = 3; blocks <= 13; ++blocks)
                    {
                        PlayStrip::Picture p;
                        p.layers[0].push_back({ "G1", "VA", 0, 0 });
                        PlayStrip::Block filter { "P1", type, 1, 3 };
                        filter.mode = item;
                        p.layers[0].push_back(filter);
                        p.layers[0].push_back({ {}, "Amp", 3, sv3::liveTraceAmp });
                        for (int i = 0; i < blocks - 3; ++i)
                            p.layers[0].push_back({ "I" + juce::String(i + 1), "Drive", 2, sv3::liveTraceInsert(std::min(i, 5)) });
                        for (int i = 0; i < effects; ++i)
                            p.effects.push_back({ "F" + juce::String(i + 1), "Delay", 2, i });
                        const auto glass = PlayStrip::layOut(p);
                        const auto at = type + " " + item + " at " + juce::String(glass.w, 1);
                        for (const auto& b : glass.blocks)
                        {
                            inside(b, at);
                            if (b.block.code != "P1")
                            {
                                expect(! b.withMode && ! b.shown.contains(middleDot), at + ": only the filter has words, not " + b.block.code + " " + b.shown);
                                continue;
                            }
                            const float room = b.x + b.w - b.nameX;
                            const int want = need(named) <= room ? 0 : need(full) <= room ? 1 : need(brief) <= room ? 2 : 3;
                            const int got = b.withMode ? 0 : b.form == 0 ? 1 : b.form == 1 ? 2 : 3;
                            expectEquals(got, want, at + ": " + b.shown);
                            expect(got != 0 || b.shown == named, at + ": " + b.shown);
                            seen.emplace_back(glass.w, got);
                        }
                    }
                std::sort(seen.begin(), seen.end(), [](const auto& a, const auto& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
                for (std::size_t i = 1; i < seen.size(); ++i)
                    expect(seen[i].second >= seen[i - 1].second, type + " " + item + ": at " + juce::String(seen[i].first, 1) + " more words than at " + juce::String(seen[i - 1].first, 1));
                // the fullest case: the mode gone first, then the name
                auto fullestCase = fullest("Wavetable", type, "Compressor");
                for (auto& row : fullestCase.layers)
                    row[3].mode = item; // P1, after the three sources
                for (const auto& b : PlayStrip::layOut(fullestCase).blocks)
                    if (b.block.code == "P1")
                        expect(! b.withMode, "the fullest case: " + type + " " + item + " without its mode, " + (b.shown.isEmpty() ? juce::String("its tag alone") : b.shown));
                needs.add(named + " needs " + juce::String(need(named), 1) + (need(named) <= drawnRoom ? "" : ", too wide for the drawn sound's " + juce::String(drawnRoom, 1))
                          + (need(named) <= middleRoom ? ", fits the middle case's " : ", not the middle case's ") + juce::String(middleRoom, 1));
            }
        }
        logMessage("each mode's room on the glass (after P1's tag):\n" + needs.joinIntoString("\n"));

        // every other type in a slot, the live picture's: its name alone, no words after it; the SVF and the Ladder with
        // their modes
        const auto put = [&](int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            const int index = choice == nullptr ? -1 : type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            if (index >= 0)
                model.setSlotType(0, section, slot, index);
        };
        const auto noWords = [&](const juce::String& what)
        {
            panel.frameNow();
            for (const auto& b : strip.glassShown().blocks)
            {
                const bool filter = b.row < 2 && (b.block.name == "SVF" || b.block.name == "Ladder");
                expect(filter ? b.block.mode.isNotEmpty() : b.block.mode.isEmpty() && ! b.withMode, what + ": " + b.block.code + " " + b.block.name + " (" + b.block.mode + ")");
                expect(b.withMode || ! b.shown.contains(middleDot), what + ": " + b.block.code + " " + b.shown);
                inside(b, what);
            }
        };
        for (const auto& t : typesOf(synth, "pA.g1.type"))
        {
            put(0, 0, t);
            noWords("G1 " + t);
        }
        put(0, 0, "VA");
        for (const auto& t : typesOf(synth, "pA.p1.type"))
        {
            put(1, 0, t);
            noWords("P1 " + t);
        }
        put(1, 0, "SVF");
        for (const auto& t : typesOf(synth, "pA.i1.type"))
        {
            put(3, 0, t);
            noWords("I1 " + t);
        }
        put(3, 0, "");
        for (const auto& t : typesOf(synth, model.slotsOf(3, 0)[6].typeId))
        {
            put(3, 6, t);
            noWords("F1 " + t);
        }
        put(3, 6, "Delay");
        panel.frameNow();
    }
};

static PanelGlassTests panelGlassTests;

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
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        // Env 1 and the global envelope with every stage 200 ms, a delay and a hold to move through (each a fifth of the
        // four fifths the times share: 13 px or more on a chip, 9 on the Amp's glass), and both used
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
            setUnits(pv::globalEnvelopeParameterId(pv::Part::a, field), 200.0f);
        }
        setUnits(pv::envelopeParameterId(pv::Part::a, 1, "sustain"), 0.5f); // the global envelope's is 1 as it comes
        setUnits(pv::globalEnvelopeParameterId(pv::Part::a, "sustain"), 0.5f);
        for (const char* key : { "env1", "genv" })
            if (! strip.used(chipIndex(key)))
                if (const auto* s = sources::find(key))
                    (void) synth->getModRoutings().add(0, s->id, "pA.g1.p1", 0.1f);
        panel->frameNow();
        expect(strip.used(chipIndex("env1")) && strip.used(chipIndex("genv")), "Env 1 and Global Env used");

        double seconds = 80.0;
        const auto chipX = [&](const juce::String& key, auto set) -> float
        {
            auto f = madeUpRecord();
            set(f.layers[0]);
            board.showLive(f, seconds += 0.1);
            const auto m = strip.markArea(chipIndex(key));
            return m.has_value() ? m->toFloat().getCentreX() : -100.0f;
        };
        const auto env1 = [&](int stage, float level, float progress)
        {
            return chipX("env1", [=](sv3::LiveLayer& l) { l.envelopeStage[0] = stage; l.envelopeLevel[0] = level; l.envelopeProgress[0] = progress; });
        };
        const auto global = [&](int stage, float level, float progress)
        {
            return chipX("genv", [=](sv3::LiveLayer& l) { l.globalEnvelopeStage = stage; l.globalEnvelope = level; l.globalEnvelopeProgress = progress; });
        };
        for (const auto& [what, markAt] : { std::pair<juce::String, std::function<float(int, float, float)>> { "Env 1", env1 },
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

        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelEnvelopeMarkTests panelEnvelopeMarkTests;
