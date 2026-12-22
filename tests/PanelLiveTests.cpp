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
        beginTest("Setup"); // before the first expect: the group may run alone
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
        // the start's views: Controls, Editor and Keys shown, Play hidden
        {
            auto& view = synth->getViewState();
            if (view.playOpen)
                expect(panel->clickForMcp("view.play").startsWith("Clicked"));
            if (! view.macrosOpen)
                expect(panel->clickForMcp("view.controls").startsWith("Clicked"));
            if (view.keysFolded)
                expect(panel->clickForMcp("view.keys").startsWith("Clicked"));
            panel->frameNow();
        }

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

        synth->getViewState().selectedModulator = "env1";
        synth->getViewState().modulatorRowFolded = false;
        // 0.25.0 (D604): the Editor view left shown, as the start has it (the old lid was closed again here)
        editor.reset();
        juce::ignoreUnused(board);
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
        expect(row.knobs().size() == 2 && row.says().contains("Velocity") && row.says().contains("Cutoff"), row.says()); // 0.34.0 (D664): Loudness before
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
        expectEquals(board.getHeight(), height + 98, "the window grows by the card"); // 0.34.0 (D666): 94 and 4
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
        expectEquals(board.getHeight(), folded + 98, "the window grows by the card"); // 0.34.0 (D666): 94 and 4
        expect(panel.clickForMcp("rack.A.effects").startsWith("Clicked")); // the lane's cards unfolded again
        panel.frameNow();
        expect(! rack.laneFolded(2, false) && ! view.modulatorRowFolded);
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked")); // 0.11.0 (WP34): a chip Supersaw shows; Env 1 has none
    }
};

static PanelLiveTests panelLiveTests;

/*
    The envelope marks (WP10, chunk 5): a mark moves through the delay and the hold with the live record's progress,
    stands at the middle of the sustain while a note is held, follows the level through attack, decay and release; the
    global envelope's chip has one by the same rule.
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
    }
};

static PanelEnvelopeMarkTests panelEnvelopeMarkTests;

/* 0.10.2 (WP32 bundle 2): the chain chips' level bars from the live record's meters and their states. Fed with made-up
   records of known levels, as the other live tests are. */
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

/* 0.10.2 (WP32 bundle 3): the scope on the strip. What it asks the engine for (a chip chosen, the scope's click, the
   layer in view, the default) and read_screen. Fed with made-up records, as the other live tests are. */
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

        beginTest("read_screen on scope: the stage, who, the note, its frequency and synced or free");
        {
            expect(panel->clickForMcp("chain.A.P1").startsWith("Clicked"));
            lidShut();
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

/* 0.10.2 (WP32 bundle 4): a meter beside each of the four faders, Layer A, Layer B, Effects and Volume: their sources in
   the record, the over held 1.5 s and said, Volume's clip held 1.5 s. Fed with made-up records of known levels, as the
   other live tests are. */
class PanelFaderMeterTests final : public juce::UnitTest
{
public:
    PanelFaderMeterTests() : juce::UnitTest("Panel: the faders' meters", "Interface") {}

    using PlayStrip = coolsynth::panel::PlayStrip;

    static float at(float db) { return juce::Decibels::decibelsToGain(db); }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Setup"); // before the first expect: the group may run alone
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
        if (auto* p = synth->getValueTreeState().getParameter("pA.mix.level")) // the layer faders' settings (0.34.0)
            p->setValueNotifyingHost(0.5f);
        if (auto* p = synth->getValueTreeState().getParameter("pB.mix.level"))
            p->setValueNotifyingHost(0.92f);
        panel->frameNow();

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

        // 0.25.0 (D604): the designer's meter draws no triangle; the over is held 1.5 s and said (hint line, read_screen)
        beginTest("A layer over 0 dBFS: its over held 1.5 s and said, and nothing red (nothing clips there)");
        {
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
            const auto map0 = panel->describeForMcp();
            expect(map0.fromFirstOccurrenceOf("  fader.layerA: ", false, false).upToFirstOccurrenceOf("\n", false, false).contains("over 0 dBFS (held 1.5 s)"),
                   "read_screen says the over");
            f.meters.layerFader[1] = { at(-1.0f), at(-1.0f) };
            board.showLive(f, now += 0.03);
            panel->frameNow();
            // the over held 1.5 s
            f.meters.layerFader[0] = { at(-20.0f), at(-20.0f) };
            f.meters.effects = { at(-20.0f), at(-20.0f) };
            board.showLive(f, now = overAt + 1.4);
            expect(strip.meterOf(0).lamp && strip.meterOf(2).lamp, "still held 1.4 s on");
            board.showLive(f, now = overAt + 1.55);
            expect(! strip.meterOf(0).lamp && ! strip.meterOf(2).lamp, "let go after 1.5 s");
            if (auto* pb = synth->getValueTreeState().getParameter("pB.mix.level"))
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

        board.showLive(sv3::LiveFrame {}, now += 10.0);
        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelFaderMeterTests panelFaderMeterTests;

/* 0.10.2 (WP32 bundle 5): the compressor's dot on its card's little screen. The dot is at (the input peak, the curve's
   output there), riding the curve drawn (held within a pixel of it across the input's range); none at rest; it falls as
   the chips' bars fall; Mix moves it with the curve; a master slot's dot reads the master's meter. Fed with made-up
   records of known levels, as the other live tests are. */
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
