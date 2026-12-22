// The layout of 0.11.0, bundle 2 (WP34, docs/design/interface-packages/WP34-redesign-release-6-layout.md): EG's idle rule
// with q8 A's Env knob (D520, "The Env knob"); and a fix to bundle 1 (D522): the voice settings (Mode, Voices, Glide,
// Bend, with the arp and chord the Notes page had) get a page of their own again, on a controller and in the DAW's remote
// pages, named "Voices". Read through the map and the model, as an agent reads the panel.
// Groups "Layout (0.11.0 b2): ...". The processors and editors live on the heap (MSVC Debug frames).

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

        /** WP34's worst case: three sources, three filters, twelve effects. */
        void worst(SynthAudioProcessor& synth)
        {
            layerOf(synth, 0, { "Wavetable", "VA", "Sample" }, { "Ladder", "Drive", "Comb" }, { "LoFi", "Chorus", "Phaser", "Compressor", "EQ", "Drive" });
            masterOf(synth, { "Delay", "Reverb", "Room", "Pump", "Grain", "Stutter" });
        }

        juce::String envIdOf(int layer) { return pv::voiceParameterId(partOf(layer), "env2ToP1"); }

        float plainOf(juce::RangedAudioParameter& p) { return p.convertFrom0to1(p.getValue()); }
        void setPlain(juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost(p.convertTo0to1(plain)); }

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
