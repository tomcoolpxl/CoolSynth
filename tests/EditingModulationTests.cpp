// The editing review's bundle 2 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md): modulation belongs
// to the setting. Change type, Paste and Clear take away the routings that end in the slot and say how many; Swap and
// Copy with modulation carry a routing across layers only where its source means the same there, and count the rest;
// a layer copy leaves no macro name on a knob that moves nothing; a modulation is removed in one step. Group
// "Interface". The processors and the editor live on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/SlotClipboard.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define MODULATION_TEST_APART __declspec(noinline)
#else
 #define MODULATION_TEST_APART
#endif

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    namespace clip = coolsynth::ui::clip;
    using RowKind = coolsynth::ui::RoutingRow::Kind;
    using Spot = clip::Spot;

    int sourceOf(sv3::ModSource s) { return static_cast<int>(s); }

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        return synth.getValueTreeState().getParameter(id);
    }

    int typeIndexOf(SynthAudioProcessor& synth, const juce::String& typeId, const juce::String& name)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameterOf(synth, typeId)))
            return choice->choices.indexOf(name, true);
        return -1;
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameterOf(synth, id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(plain));
            p->endChangeGesture();
        }
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -999.0f;
    }

    /** The matrix rows and effect routes (not the fixed connections) whose target starts with `start` ("pA.p1."). */
    int rowsOn(SynthAudioProcessor& synth, const juce::String& start, int layer = -1)
    {
        int n = 0;
        for (const auto& row : synth.getModRoutings().rows())
            if (row.kind != RowKind::builtIn && row.targetId.startsWith(start) && (layer < 0 || row.layer == layer))
                ++n;
        return n;
    }

    /** The first of a slot's settings a source can be routed to in a layer, or empty. */
    juce::String reachable(SynthAudioProcessor& synth, int layer, int source, const juce::String& prefix)
    {
        for (int i = 1; i <= pv::genericParameterCount; ++i)
            if (const auto id = prefix + ".p" + juce::String(i); synth.getModRoutings().reach(layer, source, id) == coolsynth::ui::ModRoutings::Reach::yes)
                return id;
        return {};
    }

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** An effect route written straight into a layer's free route, as a loaded sound would bring it. */
    void writeRoute(SynthAudioProcessor& synth, int layer, int route, int source, const juce::String& destination, float amount)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        setPlain(synth, pv::effectRouteParameterId(part, route, "src"), static_cast<float>(source));
        setPlain(synth, pv::effectRouteParameterId(part, route, "dst"), static_cast<float>(pv::effectDestinationCodes().indexOf(destination)));
        setPlain(synth, pv::effectRouteParameterId(part, route, "amount"), amount);
    }
}

class EditingModulationTests final : public juce::UnitTest
{
public:
    EditingModulationTests() : juce::UnitTest("Editing (WP15 bundle 2): modulation belongs to the setting", "Interface") {}

    MODULATION_TEST_APART void changeTypeTakesTheRowsAway()
    {
        beginTest("E3: Change type takes away the routings that end in the slot, says how many, and Undo brings them back");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        auto& routings = synth->getModRoutings();
        const int ladder = typeIndexOf(*synth, "pA.p1.type", "Ladder"), comb = typeIndexOf(*synth, "pA.p1.type", "Comb"),
                  svf = typeIndexOf(*synth, "pA.p1.type", "SVF"), drive = typeIndexOf(*synth, "pA.p1.type", "Drive");
        expect(ladder > 0 && comb > 0 && svf > 0 && drive > 0, "the filter and shaper types");
        model.setSlotType(0, 1, 0, ladder);
        expect(routings.add(0, sourceOf(sv3::ModSource::lfo1), "pA.p1.p1", 0.5f) >= 0, "LFO 1 to the Ladder's Cutoff");
        expectEquals(rowsOn(*synth, "pA.p1."), 1);
        model.setSlotType(0, 1, 0, comb);
        expectEquals(rowsOn(*synth, "pA.p1."), 0, "E3: LFO 1 does not move on to the Comb's first setting");
        expect(model.typeChangeWords().contains("1 modulation removed"), "E3: the notice says it: " + model.typeChangeWords());
        expect(synth->undo(), "one undo step");
        expectEquals(rowsOn(*synth, "pA.p1."), 1, "Undo brings the routing back with the Ladder");
        expectEquals(parameterOf(*synth, "pA.p1.type")->getCurrentValueAsText(), juce::String("Ladder"));

        beginTest("E3: the fixed Env Amount and Velocity to Cutoff stay when the first filter becomes no filter (0.34.0, D664)");
        setPlain(*synth, pv::voiceParameterId(pv::Part::a, "env2ToP1"), 0.3f);
        setPlain(*synth, pv::voiceParameterId(pv::Part::a, "velToP1"), 0.2f);
        model.setSlotType(0, 1, 0, svf);
        expectWithinAbsoluteError(plainOf(*synth, pv::voiceParameterId(pv::Part::a, "env2ToP1")), 0.3f, 1.0e-4f, "Ladder to SVF: still a cutoff");
        model.setSlotType(0, 1, 0, drive);
        // 0.31.0 (the designer's point 8): Env Amount moves every Ladder, SVF and Diode of the layer and passes the Drive by:
        // it stays; 0.34.0 (D664): Velocity to Cutoff too (it was set to 0 here before)
        expectWithinAbsoluteError(plainOf(*synth, pv::voiceParameterId(pv::Part::a, "env2ToP1")), 0.3f, 1.0e-4f, "0.31.0: Env Amount stays, for the layer's other filters");
        expectWithinAbsoluteError(plainOf(*synth, pv::voiceParameterId(pv::Part::a, "velToP1")), 0.2f, 1.0e-4f, "0.34.0: Velocity to Cutoff stays too");
        expect(! model.typeChangeWords().contains("no longer move"), "0.34.0: no fixed connection goes, so the notice names none: " + model.typeChangeWords());
        expect(synth->undo(), "one undo step");
        expectEquals(parameterOf(*synth, "pA.p1.type")->getCurrentValueAsText(), juce::String("SVF"), "Undo brings the SVF back");
        expectWithinAbsoluteError(plainOf(*synth, pv::voiceParameterId(pv::Part::a, "velToP1")), 0.2f, 1.0e-4f, "Velocity to Cutoff as it was");
    }

    MODULATION_TEST_APART void pasteAndClearTakeTheRowsAway()
    {
        beginTest("E3: Paste of another type and Clear take away the routings that end in the slot, and say so");
        clip::keepInProgramForTesting();
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        auto& routings = synth->getModRoutings();
        const int ladder = typeIndexOf(*synth, "pA.p1.type", "Ladder"), comb = typeIndexOf(*synth, "pA.p1.type", "Comb");
        model.setSlotType(1, 1, 0, comb);
        const auto combCopy = clip::copy(*synth, Spot { Spot::Kind::filter, 1, 1 }, false);
        model.setSlotType(0, 1, 0, ladder);
        expect(routings.add(0, sourceOf(sv3::ModSource::lfo1), "pA.p1.p1", 0.5f) >= 0);
        juce::String said;
        expect(clip::paste(*synth, combCopy, Spot { Spot::Kind::filter, 0, 1 }, said), said);
        expectEquals(rowsOn(*synth, "pA.p1."), 0, "E3: a Comb pasted over the Ladder takes no LFO 1 on its first setting");
        expect(said.contains("1 modulation removed"), "E3: said: " + said);
        // a Ladder pasted over a Ladder keeps the routing: it still means the Cutoff
        expect(synth->undo());
        const auto ladderCopy = clip::copy(*synth, Spot { Spot::Kind::filter, 0, 1 }, false);
        expect(clip::paste(*synth, ladderCopy, Spot { Spot::Kind::filter, 0, 1 }, said), said);
        expectEquals(rowsOn(*synth, "pA.p1."), 1, "the same type pasted: the routing still means the same setting");
        const auto cleared = clip::clear(*synth, Spot { Spot::Kind::filter, 0, 1 });
        expectEquals(rowsOn(*synth, "pA.p1."), 0, "E3: Clear takes the routing away, so no next type wakes it");
        expect(cleared.contains("1 modulation removed"), "E3: Clear says it: " + cleared);
    }

    MODULATION_TEST_APART void swapAcrossLayers()
    {
        beginTest("E5: Swap across layers keeps a routing only where its source means the same there, and counts the rest");
        clip::keepInProgramForTesting();
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        auto& routings = synth->getModRoutings();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        const int va = typeIndexOf(*synth, "pA.g1.type", "VA");
        model.setSlotType(0, 0, 0, va); // nothing when it is a VA already
        model.setSlotType(1, 0, 0, va);
        for (int i = 1; i <= 24; ++i) // layer A's rows emptied, so the counts are this test's own
            for (const char* field : { "src", "dst", "amount" })
                setPlain(*synth, pv::matrixParameterId(pv::Part::a, i, field), 0.0f);
        const auto lfoTarget = reachable(*synth, 0, sourceOf(sv3::ModSource::lfo1), "pA.g1");
        expect(lfoTarget.isNotEmpty(), "a VA setting LFO 1 reaches");
        expect(routings.add(0, sourceOf(sv3::ModSource::lfo1), lfoTarget, 0.4f) >= 0, "LFO 1 on A·G1");
        const auto macroTarget = reachable(*synth, 0, sourceOf(sv3::ModSource::macro1), "pA.g1");
        expect(macroTarget.isNotEmpty() && routings.add(0, sourceOf(sv3::ModSource::macro1), macroTarget, 0.3f) >= 0, "Macro 1 on A·G1");
        const int bBefore = rowsOn(*synth, "pB.g1.", 1);
        juce::String said;
        expect(clip::swap(*synth, Spot { Spot::Kind::source, 0, 1 }, Spot { Spot::Kind::source, 1, 1 }, said), said);
        int lfoInB = 0, macroInB = 0;
        for (const auto& row : routings.rows())
            if (row.layer == 1 && row.targetId.startsWith("pB.g1."))
            {
                lfoInB += row.source == sourceOf(sv3::ModSource::lfo1) ? 1 : 0;
                macroInB += row.source == sourceOf(sv3::ModSource::macro1) ? 1 : 0;
            }
        expectEquals(lfoInB, 0, "E5: A's LFO 1 is not B's: the row is not moved by number onto B's LFO 1");
        expectEquals(macroInB, 1, "E5: the sound's Macro 1 means the same in B: its row goes with the slot");
        expect(said.contains("1 modulation left out"), "E5: the one left out is counted: " + said);
        juce::ignoreUnused(bBefore);

        beginTest("E5: a master effect swapped with an insert counts the route it cannot keep, never drops it unsaid");
        const int delayF = typeIndexOf(*synth, "f2.type", "Delay"), delayI = typeIndexOf(*synth, "pA.i3.type", "Delay");
        expect(delayF > 0 && delayI > 0, "a Delay for both");
        setPlain(*synth, "f2.type", static_cast<float>(delayF));
        setPlain(*synth, "pA.i3.type", static_cast<float>(delayI));
        for (int i = 1; i <= 8; ++i)
            for (int layer = 0; layer < 2; ++layer)
                for (const char* field : { "src", "dst", "amount" })
                    setPlain(*synth, pv::effectRouteParameterId(layer == 1 ? pv::Part::b : pv::Part::a, i, field), 0.0f);
        auto* f2Setting = dynamic_cast<pv::GenericSlotParameter*>(parameterOf(*synth, "f2.p3"));
        expect(f2Setting != nullptr && f2Setting->isUsedByCurrentType(), "the Delay's third setting");
        const juce::String destination = "F2 Param 3"; // as a route names it, by number
        writeRoute(*synth, 0, 1, sourceOf(sv3::ModSource::glfo1), destination, 0.3f);
        writeRoute(*synth, 1, 1, sourceOf(sv3::ModSource::glfo1), destination, 0.3f);
        expectEquals(rowsOn(*synth, "f2."), 2, "a route in each layer, as two loaded layers bring them");
        expect(clip::swap(*synth, Spot { Spot::Kind::master, 0, 2 }, Spot { Spot::Kind::insert, 0, 3 }, said), said);
        expectEquals(rowsOn(*synth, "pA.i3."), 1, "A's route goes with the Delay into A·I3");
        expect(said.contains("1 modulation left out"), "E5: B's Global LFO 1 is not A's: counted, not taken for A's: " + said);

        beginTest("E5: G2's Combine and its Amount stay with the place in a swap");
        const int fm = pv::combineModeNames.indexOf("FM");
        setPlain(*synth, "pA.g2.type", static_cast<float>(va));
        setPlain(*synth, "pA.g2.combine", static_cast<float>(fm));
        setPlain(*synth, "pA.g2.amount", 0.7f);
        expect(clip::swap(*synth, Spot { Spot::Kind::source, 0, 1 }, Spot { Spot::Kind::source, 0, 2 }, said), said);
        expectEquals(parameterOf(*synth, "pA.g2.combine")->getCurrentValueAsText(), juce::String("FM"), "E5: G2 still takes FM from G1");
        expectWithinAbsoluteError(plainOf(*synth, "pA.g2.amount"), 0.7f, 1.0e-4f, "E5: and its Amount");
        expectEquals(parameterOf(*synth, "pA.g1.combine")->getCurrentValueAsText(), juce::String("Off"), "E5: G1 combines with nothing");
    }

    MODULATION_TEST_APART void layerCopiesLeaveNoDeadNames()
    {
        beginTest("E6: Copy to layer, Double and Paste into layer leave no macro name on a knob that moves nothing");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const int moog = presetNamed("Moog Bass"), glass = presetNamed("Glass Bell");
        expect(moog >= 0 && glass >= 0, "the review's two sounds");
        const auto deadNames = [&synth]
        {
            juce::StringArray dead;
            for (int k = 0; k < 8; ++k)
                if (synth->macroNames()[static_cast<std::size_t>(k)].isNotEmpty() && ! synth->layerReadsMacro(0, k) && ! synth->layerReadsMacro(1, k))
                    dead.add("macro " + juce::String(k + 1) + " " + synth->macroNames()[static_cast<std::size_t>(k)]);
            return dead.joinIntoString(", ");
        };
        const auto loadPair = [&]
        {
            synth->setCurrentProgram(moog);
            synth->loadSoundIntoLayer(glass, 1);
        };
        loadPair();
        expectEquals(deadNames(), juce::String(), "both sounds loaded: each name moves something");
        synth->copyLayer(0, 1);
        expectEquals(deadNames(), juce::String(), "E6: after Copy A to B no name sits on a knob that moves nothing");
        loadPair();
        synth->doubleLayer(0);
        expectEquals(deadNames(), juce::String(), "E6: after Double");
        loadPair();
        synth->octaveLayer(0, -12);
        expectEquals(deadNames(), juce::String(), "E6: after Octave");
        loadPair();
        juce::String said;
        const auto layerCopy = clip::copyLayer(*synth, 0);
        expect(clip::pasteLayer(*synth, layerCopy, 1, said), said);
        expectEquals(deadNames(), juce::String(), "E6: after Paste into layer B");
        for (int k = 0; k < 8; ++k)
            expect(std::isnan(synth->heldMacro(1, k)), "E6: the pasted layer holds no macro of the sound before: the knob moves its rows");
    }

    void runTest() override
    {
        changeTypeTakesTheRowsAway();
        pasteAndClearTakeTheRowsAway();
        swapAcrossLayers();
        layerCopiesLeaveNoDeadNames();
    }
};

static EditingModulationTests editingModulationTests;
