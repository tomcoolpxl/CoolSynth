// The 0.11.0 repair build (D524) and after: what a card's Clear, a route's Remove and a macro's Clear do to the sound,
// their notices' words and their undo. Driven through the interface's own rules (clip::clear, routes::removeFrom,
// settingMenu::clearMacro), as the page's link calls them. Groups "Repair (0.11.0): ..." and "After 0.11.0: ...". The
// processors live on the heap, each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/Notices.h"
#include "interface/RouteLines.h"
#include "interface/SettingMenu.h"
#include "interface/SlotClipboard.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Part.h"

namespace
{
namespace repairPins
{
    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    std::unique_ptr<SynthAudioProcessor> openSound(const juce::String& name)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed(name)));
        return synth;
    }
}
}

// ---- A card's Clear and a route's Remove: their notices and their undo (the owner's finds after 0.11.0) ----------------

class RepairClearUndoTests final : public juce::UnitTest
{
public:
    RepairClearUndoTests()
        : juce::UnitTest("Repair (0.11.0): a card's Clear and a route's Remove, their notices and their undo", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        cardClear();
        routeRemove();
    }

private:
    void cardClear()
    {
        auto synth = repairPins::openSound("Supersaw");
        auto& routings = synth->getModRoutings();
        namespace sv3 = coolsynth::synth::v3;
        namespace clip = coolsynth::ui::clip;

        beginTest("A card's Clear counts the modulations it took; one undo brings type, settings and modulations back");
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo1), "pA.p1.p1", 0.3f) >= 0);
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo2), "pA.p1.p1", 0.2f) >= 0);
        auto* type = synth->getValueTreeState().getParameter("pA.p1.type");
        auto* cutoff = synth->getValueTreeState().getParameter("pA.p1.p1");
        const auto spot = clip::Spot::ofPrefix("pA.p1");
        expect(type != nullptr && cutoff != nullptr && spot.has_value());
        if (type == nullptr || cutoff == nullptr || ! spot.has_value())
            return;
        cutoff->setValueNotifyingHost(0.37f);
        const auto typeBefore = type->getCurrentValueAsText();
        const auto cutoffBefore = cutoff->getValue();
        const int rowsBefore = static_cast<int>(routings.rows().size());
        const auto also = clip::clear(*synth, *spot);
        expect(also.contains("2 modulations removed"), also);
        expect(type->getCurrentValueAsText() != typeBefore, "the slot empty");
        expect(synth->undo(), "one undo step");
        expectEquals(type->getCurrentValueAsText(), typeBefore, "the type back");
        expectWithinAbsoluteError(cutoff->getValue(), cutoffBefore, 1.0e-4f, "the settings back");
        expectEquals(static_cast<int>(routings.rows().size()), rowsBefore, "the modulations back");

        beginTest("The sample file comes back with a Sample card");
        {
            auto& model = synth->getInterfaceModel();
            auto* g1 = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g1.type"));
            const auto source = clip::Spot::ofPrefix("pA.g1");
            expect(g1 != nullptr && source.has_value());
            if (g1 != nullptr && source.has_value() && g1->choices.indexOf("Sample") > 0)
            {
                model.setSlotType(0, 0, 0, g1->choices.indexOf("Sample"));
                synth->setUserFile(0, 1, "Kits/mine.wav");
                (void) clip::clear(*synth, *source);
                expectEquals(synth->getUserFile(0, 1), juce::String(), "the file let go with the card");
                expect(synth->undo());
                expectEquals(synth->getUserFile(0, 1), juce::String("Kits/mine.wav"), "the file back");
                expectEquals(g1->getCurrentValueAsText(), juce::String("Sample"), "the Sample type back");
            }
        }
    }

    void routeRemove()
    {
        auto synth = repairPins::openSound("Supersaw");
        auto& routings = synth->getModRoutings();
        namespace sv3 = coolsynth::synth::v3;
        namespace routes = coolsynth::ui::routes;
        namespace undoNotice = coolsynth::ui::undoNotice;
        const int lfo1 = static_cast<int>(sv3::ModSource::lfo1);
        const auto onCutoff = [&]
        {
            std::vector<coolsynth::ui::RoutingRow> found;
            for (const auto& r : routings.rows())
                if (r.targetId == "pA.p1.p1" && r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                    found.push_back(r);
            return found;
        };

        beginTest("A route's Remove gets a notice: \"Modulation removed: LFO 1 → ... · Undo brings it back\"");
        expectEquals(undoNotice::closing(), juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "Undo brings it back");
        expect(routings.add(0, lfo1, "pA.p1.p1", 0.3f) >= 0, "LFO 1 on the Cutoff");
        auto rows = onCutoff();
        expectEquals(static_cast<int>(rows.size()), 1);
        if (rows.size() == 1)
        {
            const auto said = routes::removeFrom(routings, rows);
            logMessage(said);
            expect(said.startsWith("Modulation removed: " + routings.sourceName(0, lfo1) + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 ")))
                       && undoNotice::offers(said),
                   said);
            expect(onCutoff().empty(), "removed");
            expect(synth->undo());
            expectEquals(static_cast<int>(onCutoff().size()), 1, "one undo brings it back");
        }

        beginTest("Remove all modulation of a setting: one notice that counts them, one undo step");
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo2), "pA.p1.p1", 0.2f) >= 0, "LFO 2 on the Cutoff");
        rows = onCutoff();
        expectEquals(static_cast<int>(rows.size()), 2);
        const auto said = routes::removeFrom(routings, rows);
        expect(said.contains("2 modulations removed from") && undoNotice::offers(said), said);
        expect(onCutoff().empty(), "both removed");
        expect(synth->undo());
        expectEquals(static_cast<int>(onCutoff().size()), 2, "both back");
    }
};

static RepairClearUndoTests repairClearUndoTests;

/** A macro's Clear (after 0.11.0): its routings, scalings, name and value gone, the place Free; one undo step back. */
class ClearMacroTests final : public juce::UnitTest
{
public:
    ClearMacroTests() : juce::UnitTest("After 0.11.0: a macro's menu's Clear", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Juno Pad opened, Swirl on knob 4, held in both layers"); // expect() before any beginTest crashes when this group runs first
        clearing();
    }

private:
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;

    struct Held
    {
        int routings = 0, scalings = 0, layersWithRoutes = 0, masterRoutes = 0;
    };

    static Held heldBy(SynthAudioProcessor& synth, int knob)
    {
        Held h;
        const int source = static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1));
        bool layer[2] {};
        for (const auto& r : synth.getModRoutings().rows())
        {
            if (r.kind == coolsynth::ui::RoutingRow::Kind::builtIn)
                continue;
            if (r.source == source)
            {
                ++h.routings;
                layer[juce::jlimit(0, 1, r.layer)] = true;
                if (r.targetId.startsWith("f"))
                    ++h.masterRoutes;
            }
            else if (r.via == source)
                ++h.scalings;
        }
        h.layersWithRoutes = (layer[0] ? 1 : 0) + (layer[1] ? 1 : 0);
        return h;
    }

    void clearing()
    {
        namespace sm = coolsynth::ui::settingMenu;
        expect(repairPins::soundNamed("Juno Pad") >= 0, "Juno Pad in the factory bank");
        auto o = repairPins::openSound("Juno Pad");
        auto& synth = *o;
        auto& model = synth.getInterfaceModel();
        const int knob = 4;
        expect(model.knobKind(knob) == Kind::macro, "Juno Pad's knob 4 a macro");
        const auto name = model.knobName(knob);
        expectEquals(name, juce::String("Swirl"));
        auto* value = synth.getValueTreeState().getParameter(coolsynth::parameters::v3::macroParameterId(knob));
        expect(value != nullptr);
        if (value == nullptr)
            return;
        value->setValueNotifyingHost(0.6f);
        // Since 0.12.1 Juno Pad holds Swirl's master routes once, in layer A; a route of its own in layer B so that Clear
        // still has both layers to empty.
        expect(synth.getModRoutings().add(1, static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1)), "pB.g1.p2", 0.3f) >= 0, "Swirl to a setting of layer B");
        const auto before = heldBy(synth, knob);
        logMessage("Swirl holds " + juce::String(before.routings) + " routings (" + juce::String(before.masterRoutes) + " to the master, in "
                   + juce::String(before.layersWithRoutes) + " layers) and " + juce::String(before.scalings) + " scalings");
        expect(before.routings > 0 && before.scalings == 2 && before.masterRoutes > 0 && before.layersWithRoutes == 2, "both layers, the master, two scalings");
        const float valueBefore = value->getValue();
        const auto rowsBefore = synth.getModRoutings().rows().size();

        beginTest("Clear only on a real macro");
        for (int k = 5; k <= 8; ++k)
            if (model.knobKind(k) != Kind::macro)
                expectEquals(sm::clearMacro(synth, k), juce::String(), "no Clear on knob " + juce::String(k));

        beginTest("Clear: every routing in both layers and the master's, the scalings, the name and the value gone, the place Free");
        const auto notice = sm::clearMacro(synth, knob);
        logMessage(notice);
        const auto after = heldBy(synth, knob);
        expectEquals(after.routings, 0, "the routings gone");
        expectEquals(after.scalings, 0, "the scalings back to None");
        expectEquals(synth.macroNames()[static_cast<std::size_t>(knob - 1)], juce::String(), "the plain name back");
        expectWithinAbsoluteError(value->convertFrom0to1(value->getValue()), 0.0f, 1.0e-6f, "the value 0");
        expect(model.knobKind(knob) == Kind::free, "the place free");
        expectEquals(model.knobName(knob), juce::String("Free"));
        const int count = before.routings + before.scalings;
        expect(notice.startsWith("Cleared Swirl: " + juce::String(count) + " modulations removed"), notice);
        expect(coolsynth::ui::undoNotice::offers(notice), "the notice offers Undo");

        beginTest("One undo brings back the name, the value, the routings and the scalings");
        expect(synth.undo());
        const auto back = heldBy(synth, knob);
        expectEquals(back.routings, before.routings);
        expectEquals(back.scalings, before.scalings);
        expectEquals(synth.getModRoutings().rows().size(), rowsBefore);
        expectEquals(model.knobName(knob), name);
        expectWithinAbsoluteError(value->getValue(), valueBefore, 1.0e-5f, "the value back");
        expect(model.knobKind(knob) == Kind::macro, "a macro again");
    }
};

static ClearMacroTests clearMacroTests;
