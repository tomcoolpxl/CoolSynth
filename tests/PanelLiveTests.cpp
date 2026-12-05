// The panel's live parts (D375, interface package WP08's second part, docs/design/interface-packages/WP08-live-parts.md):
// the source strip, the modulator row, live dots and the "Out" meter. Group "Panel". The processors and editors live on
// the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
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

        beginTest("D396: the Matrix's chosen row, a wash and an orange bar; its chosen lens, a ring and its two lines in the ink");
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

        beginTest("A Matrix row's line and a lens's line follow its amount, as its bar does");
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
                    if (e.component != nullptr && e.component->getHelpText().contains(warmth.targetName) && e.component->getHelpText().contains("click: select")
                        && (grid ? e.component->getHelpText().contains("Shift: fine") : e.name.startsWith("matrix.row.") && ! e.name.contains(".amount")))
                    {
                        found = true;
                        expect(e.component->getHelpText().contains("-60 %"), juce::String(grid ? "the lens's" : "the row's") + " line: " + e.component->getHelpText());
                    }
                expect(found, grid ? "the lens" : "the row");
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
        expect(! markOf("genv").has_value(), "Global Env: no mark (the record has no stage for it)");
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
        expect(small != nullptr && shownWithin(small, &board) && small->getWidth() == 18, "F1's Mix as a small knob");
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
            if (grid)
                expect(changedOf(before, after, board.skin().colours.ink) > 40, "the grid: the ring and the two lines in the ink: "
                       + juce::String(changedOf(before, after, board.skin().colours.ink)));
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
            // a saved sound as this version writes it, its format one older or one newer
            auto patch = coolsynth::presets::createWrappedPatchXml(*state, synth.getParameterStateTypeName());
            patch->setAttribute("formatVersion", coolsynth::presets::patchFormatVersion + offset);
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
        // software renderer at 175 %
        const auto run = [&](int frames, bool noteHeld) -> std::pair<double, double>
        {
            std::vector<double> work, paint;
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
                for (auto* c : repaints.since())
                    if (c != nullptr)
                        dirty.add(board.getLocalArea(c, c->getLocalBounds()));
                double ms = 0.0;
                if (! dirty.isEmpty())
                {
                    juce::Image image(juce::Image::ARGB, juce::roundToInt(1280.0f * 1.75f), juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f), true, juce::SoftwareImageType());
                    juce::Graphics g(image);
                    g.addTransform(juce::AffineTransform::scale(1.75f));
                    g.reduceClipRegion(dirty);
                    const double p0 = juce::Time::getMillisecondCounterHiRes();
                    board.paintEntireComponent(g, false);
                    ms = juce::Time::getMillisecondCounterHiRes() - p0;
                }
                if (i >= 10) // after the first frames' kept images
                {
                    work.push_back(t1 - t0);
                    paint.push_back(ms);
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
        expect(full.second < 7.5, "every slot filled, a live pass's painting: " + juce::String(full.second, 2));
        board.setShowingForTesting(false);
        synth.releaseResources();
        while (synth.undo())
            ;
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }
};

static PanelLiveTests panelLiveTests;
