// The layout of 0.11.0, bundle 2 (WP34, docs/design/interface-packages/WP34-redesign-release-6-layout.md): q8 A's Env
// knob, second on the first filter slot's card (D520, "The Env knob"); and a fix to bundle 1 (D522): the voice settings
// (Mode, Voices, Glide, Bend, with the arp and chord the Notes page had) get a page of their own again, on a controller
// and in the DAW's remote pages, named "Voices". Read through the map and the MCP's calls, as an agent reads the panel.
// Groups "Layout (0.11.0 b2): ...", the pictures "PanelSnapshot (0.11.0 b2): the Env knob". The processors and editors
// live on the heap (MSVC Debug frames).

#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/RemoteControlPages.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Skin.h"

namespace
{
    namespace envVoices
    {
        using coolsynth::controls::Knob;
        using coolsynth::ui::InterfaceModel;
        using coolsynth::ui::RoutingRow;
        namespace pv = coolsynth::parameters::v3;
        namespace mk = coolsynth::panel::mainKnobs;

        juce::String dot() { return juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")); }
        juce::String letterOf(int layer) { return layer == 1 ? "B" : "A"; }
        pv::Part partOf(int layer) { return layer == 1 ? pv::Part::b : pv::Part::a; }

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

        juce::String parameterOf(coolsynth::panel::Board& board, const juce::String& part)
        {
            if (auto* k = dynamic_cast<Knob*>(board.map().find(part)))
                if (auto* p = k->parameter())
                    return p->getParameterID();
            return {};
        }

        juce::String envIdOf(int layer) { return pv::voiceParameterId(partOf(layer), "env2ToP1"); }

        float plainOf(juce::RangedAudioParameter& p) { return p.convertFrom0to1(p.getValue()); }
        void setPlain(juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost(p.convertTo0to1(plain)); }

        /** The settings of a layer's first filter slot as its card stands them (Cutoff, Resonance, Mode, Drive, the rest). */
        mk::Settings p1SettingsOf(SynthAudioProcessor& synth, int layer)
        {
            const auto slots = synth.getInterfaceModel().slotsOf(1, layer);
            if (slots.empty() || slots[0].empty)
                return {};
            return mk::settingsOf(synth.getValueTreeState(), mk::Kind::filter, slots[0].typeId.upToLastOccurrenceOf(".", false, false), slots[0].typeName);
        }

        int placesOf(const mk::Settings& s)
        {
            int n = static_cast<int>(s.rest.size());
            for (const auto& m : s.main)
                n += m.id.isNotEmpty() ? 1 : 0;
            return n;
        }

        /** The Matrix's fixed row "Env 2 to P1" of a layer, as the Matrix reads it (ModRoutings' built-in rows). */
        std::optional<RoutingRow> envRowOf(coolsynth::ui::ModRoutings& routings, int layer)
        {
            for (const auto& r : routings.rows())
                if (r.kind == RoutingRow::Kind::builtIn && r.layer == layer && r.source == static_cast<int>(coolsynth::synth::v3::ModSource::env2))
                    return r;
            return std::nullopt;
        }

        /** The names of the shown card knobs bound to `parameterId`. 0.18.1: the EG card's EG int always carries a layer's Env
            (the same setting, D575); the filter cards are the ones asked about, so EG's is left out. */
        juce::StringArray carriersOf(coolsynth::panel::Board& board, const juce::String& parameterId)
        {
            juce::StringArray out;
            for (const auto& e : board.map().all())
                if (e.name.startsWith("card.") && ! e.name.contains(".EG."))
                    if (auto* k = dynamic_cast<Knob*>(e.component); k != nullptr && k->parameter() != nullptr
                                                                    && k->parameter()->getParameterID() == parameterId && shownOn(k, &board))
                        out.add(e.name);
            return out;
        }

        void addIdsOf(juce::StringArray& ids, const mk::Settings& s)
        {
            for (const auto& m : s.main)
                if (m.id.isNotEmpty())
                    ids.addIfNotAlreadyThere(m.id);
            for (const auto& r : s.rest)
                if (r.id.isNotEmpty())
                    ids.addIfNotAlreadyThere(r.id);
        }

        juce::StringArray idsOfPages(const std::vector<InterfaceModel::KnobPage>& pages)
        {
            juce::StringArray ids;
            for (const auto& page : pages)
                for (const auto& id : page.ids)
                    if (id.isNotEmpty())
                        ids.addIfNotAlreadyThere(id);
            return ids;
        }

        /** Every parameter a 0.10.3 page of 8 reached (git show 20c1847: cardsOf and knobPagesOf): each filled layer's
            filled slots as settingsOf stands them, G2's and G3's Combine and Amount, the Amp card's four (ampSettings) and
            the Notes card's (notesSettings, the sound's arp and chord since 0.29.0); the master's filled effects. */
        juce::StringArray reachedIn0103(SynthAudioProcessor& synth)
        {
            auto& model = synth.getInterfaceModel();
            auto& state = synth.getValueTreeState();
            juce::StringArray ids;
            for (int layer = 0; layer < 2; ++layer)
            {
                if (! model.layerEmpty(layer))
                {
                    addIdsOf(ids, mk::ampSettings(layer));
                    addIdsOf(ids, mk::notesSettings(layer));
                }
                const struct { int section, upTo; mk::Kind kind; } sections[] { { 0, 3, mk::Kind::source }, { 1, 3, mk::Kind::filter }, { 3, 6, mk::Kind::effect } };
                for (const auto& s : sections)
                {
                    const auto slots = model.slotsOf(s.section, layer);
                    for (int i = 0; i < juce::jmin(s.upTo, static_cast<int>(slots.size())); ++i)
                    {
                        const auto& slot = slots[static_cast<std::size_t>(i)];
                        if (slot.empty)
                            continue;
                        const auto prefix = slot.typeId.upToLastOccurrenceOf(".", false, false);
                        addIdsOf(ids, mk::settingsOf(state, s.kind, prefix, slot.typeName));
                        if (s.section == 0 && i > 0) // 0.10.3's G2 and G3 card pages: Combine and Amount, the link to the slot before
                        {
                            ids.addIfNotAlreadyThere(prefix + ".combine");
                            ids.addIfNotAlreadyThere(prefix + ".amount");
                        }
                    }
                }
            }
            const auto master = model.slotsOf(3, 0);
            for (const auto& card : model.masterCards())
                if (card.slot >= 0 && card.slot < static_cast<int>(master.size()))
                {
                    const auto& slot = master[static_cast<std::size_t>(card.slot)];
                    addIdsOf(ids, mk::settingsOf(state, mk::Kind::effect, slot.typeId.upToLastOccurrenceOf(".", false, false), slot.typeName));
                }
            return ids;
        }

        /** Every parameter some page holds now: the model's pages of each layer's cards and the master's. */
        juce::StringArray reachedNow(InterfaceModel& model)
        {
            juce::StringArray ids;
            for (int layer = 0; layer < 2; ++layer)
                for (const auto& card : model.cardsOf(layer))
                    for (const auto& id : idsOfPages(model.knobPagesOf(card)))
                        ids.addIfNotAlreadyThere(id);
            for (const auto& card : model.masterCards())
                for (const auto& id : idsOfPages(model.knobPagesOf(card)))
                    ids.addIfNotAlreadyThere(id);
            return ids;
        }

        juce::StringArray reachedInRemotePages(InterfaceModel& model)
        {
            juce::StringArray ids;
            for (const auto& page : coolsynth::plugin::remotePages(model))
                for (const auto& id : page.parameterIds)
                    if (id.isNotEmpty())
                        ids.addIfNotAlreadyThere(id);
            return ids;
        }

        juce::StringArray missing(const juce::StringArray& wanted, const juce::StringArray& have)
        {
            juce::StringArray out;
            for (const auto& id : wanted)
                if (! have.contains(id))
                    out.add(id);
            return out;
        }

        /** The browse knob turned to the layer's card named `where` ("A · Voices"), from its first card; false when the
            walk never got there. */
        bool browseTo(InterfaceModel& model, const juce::String& where)
        {
            model.openSlot(0, 0, 0);
            for (int i = 0; i < 40; ++i)
            {
                if (model.cardWhere(model.knobsCard()) == where)
                    return true;
                model.browseKnob(1);
            }
            return model.cardWhere(model.knobsCard()) == where;
        }

        juce::String voicesWhere(int layer) { return letterOf(layer) + dot() + "Voices"; }
    }
}

// ---- The Env knob (WP34 "The Env knob", q8 A, D520) --------------------------------------------------------------------

class LayoutEnvKnobTests final : public juce::UnitTest
{
public:
    LayoutEnvKnobTests() : juce::UnitTest("Layout (0.11.0 b2): the Env knob on the first filter's card", "Interface") {}

    void runTest() override
    {
        using namespace envVoices;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor open on layer A's tab, the typical sound, Env at its default");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        const auto area = [&](const juce::String& part) { return areaOf(board, part); };
        const auto envA = envIdOf(0);
        auto* env = synth.getValueTreeState().getParameter(envA);
        expect(env != nullptr, "the parameter " + envA);
        if (env == nullptr)
            return;
        typical(synth);
        // 0.32.0 (D647): the rows laid out as a load lays them out (no card with a size yet; Supersaw's would hold)
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        env->setValueNotifyingHost(env->getDefaultValue());
        panel.frameNow();
        panel.frameNow();

        beginTest("The parameter as it is: -100 to +100 %, default +20 %, the DAW's text unchanged, its name the panel's EG Int (0.30.0)");
        expectWithinAbsoluteError(env->convertFrom0to1(0.0f), -1.0f, 1.0e-6f, "-100 %");
        expectWithinAbsoluteError(env->convertFrom0to1(1.0f), 1.0f, 1.0e-6f, "+100 %");
        expectWithinAbsoluteError(env->convertFrom0to1(env->getDefaultValue()), 0.2f, 1.0e-6f, "default +20 %");
        expectEquals(env->getCurrentValueAsText(), juce::String("20 %"), "whole percent as the DAW shows it");
        expect(env->getName(128).contains("Env Amount"), "the host's name (0.34.0, D664; EG Int before): " + env->getName(128));

        // 0.34.0 (D664): Env Amount is the Filter Env card's alone, third, beside Target; the first filter's card carries no
        // Env (WP34 bundle 2's knob went). The checks below follow the knob to its one place.
        const auto envName = juce::String("card.A.EG.knob.3");
        beginTest("Env Amount third on Filter Env, beside Target (its middle + 54, WP36; the same row); drawn from the middle; none on P1");
        const auto ladder = p1SettingsOf(synth, 0);
        expectEquals(parameterOf(board, "card.A.P1.knob.1"), ladder.main[0].id, "P1's knob 1: Cutoff");
        expectEquals(parameterOf(board, "card.A.P1.knob.2"), ladder.main[1].id, "P1's knob 2: Resonance (its own order again)");
        expectEquals(parameterOf(board, "card.A.P1.knob.3"), ladder.main[2].id, "P1's knob 3: Mode");
        expectEquals(parameterOf(board, envName), envA, "Filter Env's knob 3: Env Amount");
        const auto envArea = area(envName), targetArea = area("card.A.EG.knob.4");
        expect(! envArea.isEmpty(), "Env Amount shown");
        expectEquals(targetArea.getCentreX(), envArea.getCentreX() + 54, "Target beside it (WP36): " + targetArea.toString());
        expectEquals(envArea.getCentreY(), area("card.A.EG.knob.1").getCentreY(), "on Filter Env's row");
        auto* envKnob = dynamic_cast<Knob*>(map.find(envName));
        expect(envKnob != nullptr, "a knob");
        if (envKnob != nullptr)
        {
            expectWithinAbsoluteError(envKnob->bandFrom, 0.5f, 1.0e-6f, "drawn from the middle");
            expectEquals(envKnob->name, juce::String("Env Amount"), "named Env Amount");
            logMessage("Env Amount lettered: " + (envKnob->lettered.isNotEmpty() ? envKnob->lettered : envKnob->name));
        }
        expect(carriersOf(board, envA).isEmpty(), "no filter card carries it");

        beginTest("read_screen and the hint line");
        {
            const auto said = lineOf(map, envName);
            expect(said.startsWith("knob, Env Amount") && said.contains("= 20 % (" + envA + ", how far Env 2 moves Cutoff)"), "read_screen: " + said);
            if (envKnob != nullptr)
            {
                const auto hint = envKnob->hint();
                logMessage("the Env Amount knob's hint: " + hint);
                expect(hint.startsWith("A" + dot()), hint);
                expect(hint.contains("Filter Env" + dot() + "Env Amount: +20 %") || hint.contains("Filter Env" + dot() + "Env Amount: 20 %"), hint);
                expect(hint.contains(dot() + "how far Env 2 moves Cutoff" + dot()), hint);
            }
        }

        beginTest("The knob moves pX.voice.env2ToP1; the Matrix's fixed row and Cutoff's Env 2 ring read the same");
        expect(panel.clickForMcp(envName, 0.75).startsWith("Clicked"), "set by the MCP");
        panel.frameNow();
        expectWithinAbsoluteError(plainOf(*env), 0.5f, 0.01f, "+50 %");
        {
            const auto fixed = envRowOf(rack.routings(), 0);
            expect(fixed.has_value(), "the Matrix's fixed row, Env 2 to P1");
            if (fixed.has_value())
            {
                expectWithinAbsoluteError(fixed->amount, 0.5f, 0.01f, "the fixed row reads +50 %");
                expectEquals(fixed->targetId, ladder.main[0].id, "on Cutoff");
            }
            const auto cutoffSays = lineOf(map, "card.A.P1.knob.1");
            expect(cutoffSays.contains("Filter Env fixed") && cutoffSays.contains("50 %"), "Cutoff's ring (Filter Env since 0.34.0, D664): " + cutoffSays);
            if (auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P1.knob.1")))
                expect(! cutoff->rings.empty(), "Env 2's ring on Cutoff stays");
            expect(lineOf(map, envName).contains("= 50 %"), lineOf(map, envName));
        }
        setPlain(*env, -0.3f); // from outside, as the Matrix's row or the DAW sets it
        panel.frameNow();
        {
            const auto fixed = envRowOf(rack.routings(), 0);
            expect(fixed.has_value() && std::abs(fixed->amount + 0.3f) < 0.01f, "the fixed row reads -30 %");
            expect(lineOf(map, envName).contains("= -30 %"), "the knob follows: " + lineOf(map, envName));
        }
        env->setValueNotifyingHost(env->getDefaultValue());
        panel.frameNow();

        // 0.34.0 (D664): Env no longer a place of P1's card, so the Ladder alone shows its own places only
        beginTest("The Ladder alone shows all of its own places (Env Amount not one of them, 0.34.0), its bigger arrow dimmed");
        const int places = placesOf(ladder);
        // WP39: every normal card has its 14 side column, also when it shows every setting
        expectEquals(area("card.A.P1").getWidth(), 80 + 54 * places + 21, "the Ladder's places (WP40: 80 + 54 a knob + 21) and its side column");
        expect(lineOf(map, "card.A.P1.grow").contains("dimmed"), "the bigger arrow dimmed: it hides nothing: " + lineOf(map, "card.A.P1.grow"));
        expect(lineOf(map, "card.A.P1").contains(juce::String(places) + " knobs"), lineOf(map, "card.A.P1"));

        // 0.32.0 (D647): as the worst sound loads, its Filters row laid out once: the three at four knobs do not fit, the
        // Comb folds (from the right), then from the left a knob more each while there is room, so P1 shows four or more
        // and hides the rest; its › widens it by four of its own knobs in the row, the others stepping down (the card
        // touched longest ago first), with no card raised over the rows. 0.34.0 (D664): Cutoff, Resonance, Mode first
        beginTest("The worst case: P1 shows Cutoff, Resonance, Mode first; the rest behind the ›; the › widens it; no Env on it");
        worst(synth);
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        env->setValueNotifyingHost(env->getDefaultValue());
        panel.frameNow();
        panel.frameNow();
        const int shown = (area("card.A.P1").getWidth() - 80 - 21) / 54;
        expect(shown >= 3 && shown <= places, "P1 at three knobs or more: " + lineOf(map, "card.A.P1"));
        expect(lineOf(map, "card.A.P1").contains(juce::String(shown) + " knobs"), lineOf(map, "card.A.P1"));
        expectEquals(parameterOf(board, "card.A.P1.knob.1"), ladder.main[0].id, "Cutoff");
        expectEquals(parameterOf(board, "card.A.P1.knob.2"), ladder.main[1].id, "Resonance");
        expectEquals(parameterOf(board, "card.A.P1.knob.3"), ladder.main[2].id, "Mode: the first never move");
        expect(carriersOf(board, envA).isEmpty(), "no Env on P1's card");
        if (shown < places)
        {
            expect(area("card.A.P1.knob." + juce::String(shown + 1)).isEmpty(), "the rest behind the ›");
            expect(lineOf(map, "card.A.P1.grow").startsWith("button, the bigger arrow: normal, " + juce::String(places - shown) + " hidden"), lineOf(map, "card.A.P1.grow"));
            expect(panel.clickForMcp("card.A.P1.grow").startsWith("Clicked"), "P1's ›");
            panel.frameNow();
            const int wide = juce::jmin(places, shown + 4);
            expect(rack.unfolded().source() == nullptr, "wide in its row: no full view");
            expectEquals(area("card.A.P1").getWidth(), 80 + 54 * wide + 21, "four more of its own knobs (or all it has), its side column (WP40)");
            expect(lineOf(map, "card.A.P1").contains(juce::String(wide) + " knobs"), lineOf(map, "card.A.P1"));
            expectEquals(parameterOf(board, "card.A.P1.knob.2"), ladder.main[1].id, "wide: Resonance still second");
            expect(carriersOf(board, envA).isEmpty(), "wide: still no Env");
            expect(area("card.A.P1").getRight() <= 888, "inside the lane's card room: " + area("card.A.P1").toString());
        }
        else
            logMessage("the worst row shows P1 whole now (" + juce::String(shown) + " knobs): no › to try");
        rack.closeAll();
        panel.frameNow();

        // 0.31.0 (the designer's point 8): EG int moves every Ladder, SVF and Diode of the layer, so a shaper in P1 leaves it
        // as it was, idle while the layer has no filter (was: set to 0, "Env 2 no longer moves it"). 0.34.0: on Filter Env
        beginTest("A shaper in P1: Env Amount keeps its 20 %, idle with no filter, stays on Filter Env, names what it moves");
        for (const auto* shaper : { "Crusher", "Folder", "Drive" })
        {
            const juce::String name(shaper);
            typical(synth);
            put(synth, 0, 1, 0, "Ladder");
            setPlain(*env, 0.2f);
            put(synth, 0, 1, 0, name);
            panel.frameNow();
            expectWithinAbsoluteError(plainOf(*env), 0.2f, 1.0e-6f, name + ": Env Amount kept by the change (0.31.0)");
            const auto& words = synth.getInterfaceModel().typeChangeWords();
            expect(! words.contains("Env 2"), name + ": the notice says nothing of Env 2: " + words);
            expectEquals(parameterOf(board, envName), envA, name + ": Env Amount still on Filter Env");
            const auto line = lineOf(map, envName);
            expect(line.startsWith("knob, Env Amount") && line.contains("= 20 %") && line.contains("idle: no filter, add a Ladder, SVF or Diode"), name + ": " + line);
            const auto row = envRowOf(rack.routings(), 0);
            juce::String first;
            if (auto* k1 = dynamic_cast<Knob*>(map.find("card.A.P1.knob.1")))
                first = k1->name;
            const auto moved = row.has_value() && row->targetSetting.isNotEmpty() ? row->targetSetting : first;
            logMessage(name + ": Env Amount moves " + moved + " (" + (row.has_value() ? row->targetId : juce::String("no fixed row")) + "); knob 1 is "
                       + first + " (" + parameterOf(board, "card.A.P1.knob.1") + ")");
            expect(moved.isNotEmpty(), name + ": what Env Amount moves has a name");
            expect(line.contains("how far Env 2 moves " + moved), name + ": " + line);
            if (auto* k = dynamic_cast<Knob*>(map.find(envName)))
                expect(k->hint().contains("Env Amount: ") && k->hint().contains("how far Env 2 moves " + moved), name + ": " + k->hint());
            expect(panel.clickForMcp(envName, 0.75).startsWith("Clicked"), name + ": it still turns");
            expectWithinAbsoluteError(plainOf(*env), 0.5f, 0.01f, name + ": +50 %");
        }

        // 0.34.0 (D664): no filter card carries Env, whichever slot holds a filter
        beginTest("P1 empty, a filter in P2 only, or P1 filled: no filter card carries Env; Filter Env does");
        typical(synth);
        put(synth, 0, 1, 0, "");
        put(synth, 0, 1, 1, "Ladder");
        panel.frameNow();
        {
            const auto carriers = carriersOf(board, envA);
            expect(carriers.isEmpty(), "no card carries Env: " + carriers.joinIntoString(", "));
            expect(parameterOf(board, "card.A.P2.knob.2") != envA, "not P2's second knob");
            if (! lineOf(map, "card.A.P2.grow").contains("dimmed")) // WP39: the bigger arrow opens it only when it hides settings
            {
                (void) panel.clickForMcp("card.A.P2.grow");
                panel.frameNow();
                expect(carriersOf(board, envA).isEmpty(), "nor P2's opened card");
                rack.closeAll();
            }
        }
        worst(synth);
        panel.frameNow();
        {
            const auto carriers = carriersOf(board, envA);
            expect(carriers.isEmpty(), "P1 filled: still none: " + carriers.joinIntoString(", "));
            expectEquals(parameterOf(board, envName), envA, "Filter Env's");
        }

        beginTest("Layer B's Filter Env carries B's Env Amount");
        typical(synth);
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(parameterOf(board, "card.B.EG.knob.3"), envIdOf(1), "B's Env Amount on B's Filter Env");
        expect(parameterOf(board, "card.B.P1.knob.2") != envIdOf(1), "not on B's P1");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
    }
};

static LayoutEnvKnobTests layoutEnvKnobTests;

// ---- EG's idle rule: Env 2 routed through the Env knob or any modulation reads as used ------------------------------

class LayoutEnvIdleTests final : public juce::UnitTest
{
public:
    LayoutEnvIdleTests() : juce::UnitTest("Layout (0.11.0 b2): EG idle only while Env 2 moves nothing", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        using namespace envVoices;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        auto& routings = board.rack().routings();
        auto* env = synth.getValueTreeState().getParameter(envIdOf(0));
        expect(env != nullptr);
        if (env == nullptr)
            return;
        const juce::StringArray fields { "attack", "decay", "sustain", "release" };
        const auto egId = [](const juce::String& field) { return pv::envelopeParameterId(pv::Part::a, 2, field.toRawUTF8()); };
        const auto egIdleWords = [&]
        {
            juce::StringArray out;
            for (int k = 1; k <= 4; ++k)
                if (auto* knob = dynamic_cast<Knob*>(map.find("card.A.EG.knob." + juce::String(k))); knob != nullptr && knob->idle())
                    out.add(knob->name + ": " + knob->idleWords());
            return out.joinIntoString("; ");
        };
        const auto expectUsed = [&](const juce::String& why)
        {
            panel.frameNow();
            for (int k = 0; k < fields.size(); ++k)
            {
                const auto reason = model.idleReason(egId(fields[k]));
                expect(! reason.contains("not routed"), why + ": EG's " + fields[k] + " reads \"" + reason + "\"");
            }
            expect(model.idleReason(egId("attack")).isEmpty(), why + ": Attack idle: " + model.idleReason(egId("attack")));
            if (auto* attack = dynamic_cast<Knob*>(map.find("card.A.EG.knob.1")))
                expect(! attack->idle(), why + ": the card's Attack drawn idle: " + attack->idleWords());
            expect(! lineOf(map, "card.A.EG.knob.1").contains("idle"), why + ": " + lineOf(map, "card.A.EG.knob.1"));
        };

        beginTest("Supersaw as it loads: Env 0 %, nothing else from Env 2, so EG moves nothing and reads idle");
        panel.frameNow();
        expectWithinAbsoluteError(plainOf(*env), 0.0f, 1.0e-6f, "Supersaw's env2ToP1 is 0");
        logMessage("Supersaw's EG before: " + egIdleWords() + " (the rule: " + model.idleReason(egId("attack")) + ")");
        expect(model.idleReason(egId("attack")).isNotEmpty(), "idle with Env 2 moving nothing");

        beginTest("Env not 0: EG's knobs are not idle");
        setPlain(*env, 0.5f);
        expectUsed("Env +50 %");
        setPlain(*env, -0.4f);
        expectUsed("Env -40 %");
        logMessage("Supersaw's EG with Env -40 %: " + (egIdleWords().isEmpty() ? juce::String("nothing idle") : egIdleWords()));

        beginTest("Env 0 with a modulation from Env 2: not idle");
        setPlain(*env, 0.0f);
        panel.frameNow();
        const juce::String panId = "pA.g1.pan";
        expect(routings.add(0, static_cast<int>(coolsynth::synth::v3::ModSource::env2), panId, 0.3f) >= 0, "Env 2 on VA's Pan");
        expectUsed("Env 2 on Pan");
        std::optional<RoutingRow> added;
        for (const auto& r : routings.rows())
            if (r.kind == RoutingRow::Kind::matrix && r.layer == 0 && r.targetId == panId && r.source == static_cast<int>(coolsynth::synth::v3::ModSource::env2))
                added = r;
        if (added.has_value())
            routings.remove(*added);
        panel.frameNow();
        expect(model.idleReason(egId("attack")).isNotEmpty(), "idle again with the modulation gone and Env 0");

        beginTest("A shaper in P1 with Env up: Env 2 moves its first setting, so EG is not idle");
        put(synth, 0, 1, 0, "Crusher");
        setPlain(*env, 0.5f);
        expectUsed("a Crusher in P1, Env +50 %");
        logMessage("Supersaw's EG after, Env 0 %: " + [&] { setPlain(*env, 0.0f); panel.frameNow(); return egIdleWords(); }());
    }
};

static LayoutEnvIdleTests layoutEnvIdleTests;

// ---- The voice settings' page again (D522's fix): the controller's browse order, the MiniLab's screen, the DAW -------

class LayoutVoicesPageTests final : public juce::UnitTest
{
public:
    LayoutVoicesPageTests() : juce::UnitTest("Layout (0.11.0 b2): the Voices page on a controller and in the DAW", "CoolSynth") {}

    void runTest() override
    {
        using namespace envVoices;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synthHeld = std::make_unique<SynthAudioProcessor>();
        auto& synth = *synthHeld;
        auto& model = synth.getInterfaceModel();
        auto& view = synth.getViewState();
        auto& state = synth.getValueTreeState();
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        view.lidOpen = true;
        view.tab = 0;

        beginTest("Each filled layer has a Voices card, right after EG (the Notes card's place in 0.10.3)");
        for (int layer = 0; layer < 2; ++layer)
        {
            const auto cards = model.cardsOf(layer);
            juce::StringArray wheres;
            for (const auto& c : cards)
                wheres.add(model.cardWhere(c));
            logMessage("layer " + letterOf(layer) + "'s cards: " + wheres.joinIntoString(" | "));
            const int eg = wheres.indexOf(letterOf(layer) + dot() + "Filter Env"), voices = wheres.indexOf(voicesWhere(layer)); // 0.34.0 (D664): "EG" before
            expect(voices >= 0, "a Voices card: " + wheres.joinIntoString(" | "));
            expect(eg >= 0 && voices == eg + 1, "right after EG: " + wheres.joinIntoString(" | "));
            if (voices < 0)
                continue;
            const auto pages = model.knobPagesOf(cards[static_cast<std::size_t>(voices)]);
            expect(! pages.empty(), "its pages");
            if (pages.empty())
                continue;
            for (std::size_t n = 0; n < pages.size(); ++n)
                expectEquals(pages[n].name, "Voices " + juce::String(static_cast<int>(n) + 1), "named Voices, numbered");
            const auto part = partOf(layer);
            expectEquals(pages[0].ids[0], pv::playParameterId(part, "mode"), "knob 1: Mode");
            expectEquals(pages[0].ids[1], pv::playParameterId(part, "voices"), "knob 2: Voices");
            expectEquals(pages[0].ids[2], pv::voiceParameterId(part, "glide"), "knob 3: Glide");
            expectEquals(pages[0].ids[3], pv::playParameterId(part, "bendRange"), "knob 4: Bend");
            juce::StringArray old;
            addIdsOf(old, mk::notesSettings(layer));
            const auto lost = missing(old, idsOfPages(pages));
            expect(lost.isEmpty(), "every setting of 0.10.3's Notes page: missing " + lost.joinIntoString(", "));
            juce::StringArray said;
            for (const auto& page : pages)
                said.add(page.name + ": " + juce::StringArray(page.labels.data(), static_cast<int>(page.labels.size())).joinIntoString(", "));
            logMessage("layer " + letterOf(layer) + "'s Voices pages: " + said.joinIntoString(" / "));
        }

        beginTest("The browse knob reaches it: every card of the layer in turn, then the master's effects");
        {
            juce::StringArray expected;
            for (const auto& c : model.cardsOf(0))
                expected.add(model.cardWhere(c));
            for (const auto& c : model.masterCards())
                expected.add(model.cardWhere(c));
            model.openSlot(0, 0, 0);
            juce::StringArray walked;
            for (int i = 0; i < expected.size(); ++i)
            {
                walked.add(model.cardWhere(model.knobsCard()));
                model.browseKnob(1);
            }
            expectEquals(walked.joinIntoString(" | "), expected.joinIntoString(" | "), "the walk");
            expect(walked.contains(voicesWhere(0)), "Voices among them");
        }

        beginTest("On it: the knobs hold Mode, Voices, Glide, Bend; the MiniLab's screen says Voices; its pages step; it turns");
        expect(browseTo(model, voicesWhere(0)), "the browse knob got there");
        expect(view.lidOpen, "the lid stays open");
        expectEquals(model.cardWhere(model.controllerCard()), voicesWhere(0), "the card in hand");
        expectEquals(model.controllerPage().name, juce::String("Voices 1"), "its first page");
        {
            const auto part = pv::Part::a;
            const juce::StringArray four { pv::playParameterId(part, "mode"), pv::playParameterId(part, "voices"), pv::voiceParameterId(part, "glide"),
                                           pv::playParameterId(part, "bendRange") };
            for (int k = 1; k <= 4; ++k)
            {
                auto* p = model.controllerKnobParameter(k);
                expectEquals(p != nullptr ? p->getParameterID() : juce::String(), four[k - 1], "knob " + juce::String(k));
            }
            const auto screen = model.deviceScreen();
            logMessage("the MiniLab's screen on Voices: \"" + screen.line1 + "\" / \"" + screen.line2 + "\"");
            expect(screen.line1.startsWith(voicesWhere(0)), "line 1: " + screen.line1);
            expectEquals(screen.line2, juce::String("Voices"), "line 2");
            auto* bend = state.getParameter(four[3]);
            const float before = bend != nullptr ? bend->getValue() : -1.0f;
            model.turnControllerKnob(4, before > 0.5f ? -2 : 2, false);
            expect(bend != nullptr && std::abs(bend->getValue() - before) > 1.0e-4f, "knob 4 turns Bend");
            if (model.controllerPageCount() > 1)
            {
                model.stepControllerPage(1, true);
                expectEquals(model.controllerPage().name, juce::String("Voices 2"), "its second page");
                model.stepControllerPage(-1, true);
            }
        }
        model.browseKnob(1);
        expect(model.cardWhere(model.knobsCard()) != voicesWhere(0), "on past it");
        model.browseKnob(-1);
        expectEquals(model.cardWhere(model.knobsCard()), voicesWhere(0), "and back");
        model.browseKnob(-1);
        expectEquals(model.cardWhere(model.knobsCard()), "A" + dot() + "Filter Env", "Filter Env (EG before 0.34.0) before it, still reached");

        beginTest("The DAW's remote pages: \"A · Voices\" and \"B · Voices\", the model's pages; the open one suggested");
        {
            const auto pages = coolsynth::plugin::remotePages(model);
            for (int layer = 0; layer < 2; ++layer)
            {
                juce::StringArray names, modelNames;
                std::vector<std::array<juce::String, 8>> ids, modelIds;
                for (const auto& p : pages)
                    if (p.section == voicesWhere(layer))
                    {
                        names.add(p.name);
                        ids.push_back(p.parameterIds);
                    }
                for (const auto& c : model.cardsOf(layer))
                    if (model.cardWhere(c) == voicesWhere(layer))
                        for (const auto& page : model.knobPagesOf(c))
                        {
                            modelNames.add(page.name);
                            modelIds.push_back(page.ids);
                        }
                expect(! names.isEmpty(), "a section " + voicesWhere(layer));
                expect(names.isEmpty() || names[0] == "Voices 1", names.joinIntoString(", "));
                expectEquals(names.joinIntoString(", "), modelNames.joinIntoString(", "), "the model's pages");
                expect(ids == modelIds, "the same parameters");
            }
            expect(browseTo(model, voicesWhere(0)), "on Voices");
            const int open = coolsynth::plugin::openRemotePage(model, pages);
            expect(open >= 0 && pages[static_cast<std::size_t>(open)].section == voicesWhere(0), "the host is told the Voices page");
        }

        beginTest("Nothing a 0.10.3 page reached is out of reach (Supersaw; three sources and the worst lanes)");
        const auto checkReach = [&](const juce::String& sound)
        {
            const auto old = reachedIn0103(synth);
            const auto byModel = missing(old, reachedNow(model));
            const auto byHost = missing(old, reachedInRemotePages(model));
            expect(byModel.isEmpty(), sound + ", the controller's pages miss " + byModel.joinIntoString(", "));
            expect(byHost.isEmpty(), sound + ", the DAW's pages miss " + byHost.joinIntoString(", "));
            logMessage(sound + ": " + juce::String(old.size()) + " settings 0.10.3's pages reached");
        };
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        checkReach("Supersaw");
        worst(synth);
        checkReach("the worst lanes");
    }
};

static LayoutVoicesPageTests layoutVoicesPageTests;

// ---- The Voices card in hand on the panel: no rack card outlined (the panel has no Voices card) -----------------------

class LayoutVoicesInHandTests final : public juce::UnitTest
{
public:
    LayoutVoicesInHandTests() : juce::UnitTest("Layout (0.11.0 b2): the Voices card in hand on the panel", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        using namespace envVoices;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& model = synth.getInterfaceModel();
        auto& rack = panel.board().rack();
        typical(synth);
        model.setHardwareConnected(true);
        panel.frameNow();

        beginTest("The browse knob on Voices: the lid stays open on A, no rack card is outlined, read_screen names no other card");
        expect(browseTo(model, voicesWhere(0)), "on Voices");
        panel.frameNow();
        expect(synth.getViewState().lidOpen && synth.getViewState().tab == 0, "the lid open on layer A's tab");
        for (int r = 0; r < 3; ++r)
            expect(rack.row(r).outlinedCard().isEmpty(), "row " + juce::String(r) + " outlines " + rack.row(r).outlinedCard());
        const auto screen = panel.describeForMcp(false);
        const auto outlined = screen.fromFirstOccurrenceOf("outlined in ink: ", false, false).upToFirstOccurrenceOf("\n", false, false);
        logMessage("read_screen on Voices: " + (screen.contains("outlined in ink: ") ? "outlined in ink: " + outlined : juce::String("no card outlined")));
        expect(! screen.contains("outlined in ink: ") || outlined.startsWith(voicesWhere(0)), "no other card named: " + outlined);

        beginTest("On to the next card: it is outlined again");
        model.browseKnob(1);
        panel.frameNow();
        bool any = false;
        for (int r = 0; r < 3; ++r)
            any = any || (rack.row(r).isVisible() && rack.row(r).outlinedCard().isNotEmpty());
        expect(any, "a rack card outlined past Voices: " + model.cardWhere(model.knobsCard()));
        model.setHardwareConnected(false);
    }
};

static LayoutVoicesInHandTests layoutVoicesInHandTests;

// ---- Pictures ---------------------------------------------------------------------------------------------------------

class LayoutEnvKnobSnapshotTests final : public juce::UnitTest
{
public:
    LayoutEnvKnobSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 b2): the Env knob", "CoolSynth") {}

    void runTest() override
    {
        using namespace envVoices;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The Env knob's pictures, Ice and Fresh, beside the test program");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto* env = synth.getValueTreeState().getParameter(envIdOf(0));
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::String theme;
        const auto shoot = [&](const juce::String& name)
        {
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-layout-" + name + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), name + theme);
        };
        for (int t = 0; t < 2; ++t)
        {
            theme = t == 0 ? juce::String("-fresh") : juce::String(); // Ice is the default: the plain name
            board.setSkin(t, true);
            synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
            typical(synth);
            if (env != nullptr)
                env->setValueNotifyingHost(env->getDefaultValue());
            shoot("env-knob"); // a Ladder in P1, Env at +20 %
            put(synth, 0, 1, 0, "Crusher");
            shoot("env-knob-shaper"); // a shaper in P1: Env at 0 %
            put(synth, 0, 1, 0, "");
            put(synth, 0, 1, 1, "Ladder");
            shoot("env-knob-empty-first"); // P1 empty, a filter in P2: no Env
        }
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static LayoutEnvKnobSnapshotTests layoutEnvKnobSnapshotTests;
