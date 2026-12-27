// 0.35.0, the loose ends (the drawing docs/design/mockups/loose-ends-2026-12-23): a card moved along its lane takes its
// new place (a source's Combine with it, the first source's Combine Off, its modulations with it, one undo step).
// Behaviour and real faults only (the owner: no checks that pin a pixel). Processors on the heap, each group a class
// of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/SlotClipboard.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
namespace loose
{
    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameter(SynthAudioProcessor& synth, const juce::String& id)
    {
        return dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id));
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameter(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = parameter(synth, id))
            return p->convertFrom0to1(p->getValue());
        return -1000.0f;
    }

    juce::String typeOf(SynthAudioProcessor& synth, const juce::String& typeId)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            return choice->getCurrentChoiceName();
        return {};
    }

    /** A slot set by type name (empty: emptied); the master's are layer 0, section 3, slots 6 to 11. */
    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** The three sources of layer A by type. */
    void sources(SynthAudioProcessor& synth, const juce::StringArray& types)
    {
        for (int i = 0; i < 3; ++i)
            put(synth, 0, 0, i, types[i]);
    }

    /** The slot at `prefix` ("pA.g3") moved to place `place` (1 to 3) of its lane, as a card's drag does. */
    bool move(SynthAudioProcessor& synth, const juce::String& prefix, int place, juce::String& said)
    {
        const auto spot = coolsynth::ui::clip::Spot::ofPrefix(prefix);
        return spot.has_value() && coolsynth::ui::clip::move(synth, *spot, place, said);
    }
} // namespace loose
} // namespace

// ---- A card moved along its lane takes its place ---------------------------------------------------------------------

class LooseReorderTests final : public juce::UnitTest
{
public:
    LooseReorderTests() : juce::UnitTest("Release 0.35.0 loose: a card moved along its lane takes its place, one undo step", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto owned = std::make_unique<SynthAudioProcessor>();
        auto& synth = *owned;
        synth.setCurrentProgram(juce::jmax(0, loose::soundNamed("Basic Saw")));
        loose::sources(synth, { "VA", "Noise", "FM4" });
        loose::setPlain(synth, "pA.g1.combine", 0.0f);
        loose::setPlain(synth, "pA.g2.combine", 1.0f);
        loose::setPlain(synth, "pA.g2.amount", 0.3f);
        loose::setPlain(synth, "pA.g2.level", 0.25f);
        loose::setPlain(synth, "pA.g3.combine", 2.0f);
        expect(loose::typeOf(synth, "pA.g3.type") == "FM4", "FM4 in source 3: " + loose::typeOf(synth, "pA.g3.type"));
        dropped(synth);
        ontoAPlace(synth);
        wiring(synth);
    }

private:
    /** Layer A's matrix rows ending in `destination` ("G2 Level") with `amount`. */
    static int routesTo(SynthAudioProcessor& synth, const juce::String& destination, float amount)
    {
        namespace pv = coolsynth::parameters::v3;
        const int dst = pv::modDestinationCodes().indexOf(destination);
        int found = 0;
        for (int i = 1; i <= coolsynth::synth::v3::matrixSlotCount; ++i)
            if (juce::roundToInt(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "dst"))) == dst
                && std::abs(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "amount")) - amount) < 1.0e-3f)
                ++found;
        return found;
    }

    void wiring(SynthAudioProcessor& synth)
    {
        beginTest("A move keeps the wiring: a route on G2's Level follows its module to place 1, one undo step puts it back");
        namespace pv = coolsynth::parameters::v3;
        const auto moved = loose::typeOf(synth, "pA.g2.type");
        int free = -1;
        for (int i = 1; i <= coolsynth::synth::v3::matrixSlotCount && free < 0; ++i)
            if (juce::roundToInt(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "src"))) == 0
                && juce::roundToInt(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "dst"))) == 0)
                free = i;
        expect(free > 0, "a free matrix row");
        if (free < 0)
            return;
        synth.performUndoableEdit("Add modulation", [&]
        {
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, free, "src"), 12.0f); // LFO 1
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, free, "dst"), static_cast<float>(pv::modDestinationCodes().indexOf("G2 Level")));
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, free, "amount"), 0.45f);
        });
        expectEquals(routesTo(synth, "G2 Level", 0.45f), 1, "the route on G2's Level");
        juce::String said;
        expect(loose::move(synth, "pA.g2", 1, said), "moved: " + said);
        expectEquals(loose::typeOf(synth, "pA.g1.type"), moved, "the module in place 1");
        expectEquals(routesTo(synth, "G1 Level", 0.45f), 1, "its route followed it to G1's Level");
        expectEquals(routesTo(synth, "G2 Level", 0.45f), 0, "none left on G2's Level");
        expect(synth.undo(), "one undo step");
        expectEquals(loose::typeOf(synth, "pA.g2.type"), moved);
        expectEquals(routesTo(synth, "G2 Level", 0.45f), 1, "the route back on G2's Level");
    }

    void dropped(SynthAudioProcessor& synth)
    {
        beginTest("Moved before the first: the order after, Combine with its source, the first Combine Off, one undo step");
        juce::String said;
        expect(loose::move(synth, "pA.g3", 1, said), "moved: " + said);
        expectEquals(loose::typeOf(synth, "pA.g1.type"), juce::String("FM4"));
        expectEquals(loose::typeOf(synth, "pA.g2.type"), juce::String("VA"));
        expectEquals(loose::typeOf(synth, "pA.g3.type"), juce::String("Noise"));
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g1.combine")), 0, "the first source's Combine Off");
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g3.combine")), 1, "Noise's Combine went with it");
        expectWithinAbsoluteError(loose::plainOf(synth, "pA.g3.amount"), 0.3f, 1.0e-3f, "and its Amount");
        expectWithinAbsoluteError(loose::plainOf(synth, "pA.g3.level"), 0.25f, 1.0e-3f, "and its Level");
        expect(synth.undo(), "one undo step");
        expectEquals(loose::typeOf(synth, "pA.g1.type"), juce::String("VA"));
        expectEquals(loose::typeOf(synth, "pA.g2.type"), juce::String("Noise"));
        expectEquals(loose::typeOf(synth, "pA.g3.type"), juce::String("FM4"));
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g3.combine")), 2, "FM4's Combine back");
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g2.combine")), 1, "Noise's back");
    }

    void ontoAPlace(SynthAudioProcessor& synth)
    {
        beginTest("Onto a card of the lane: it takes that place, the cards between one along");
        juce::String said;
        expect(loose::move(synth, "pA.g1", 3, said), "moved: " + said);
        expectEquals(loose::typeOf(synth, "pA.g1.type"), juce::String("Noise"));
        expectEquals(loose::typeOf(synth, "pA.g2.type"), juce::String("FM4"));
        expectEquals(loose::typeOf(synth, "pA.g3.type"), juce::String("VA"));
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g1.combine")), 0, "the new first source's Combine Off");
    }
};

static LooseReorderTests looseReorderTests;
