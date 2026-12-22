// The new panel's models (D375, WP03): the routings as rows with named targets, the two epochs, bindings, and the
// drag, nudge and reset calls as undo steps. The processors live on the heap (MSVC Debug stack frames).

#include <cmath>
#include <memory>
#include <thread>
#include <vector>

#include <juce_core/juce_core.h>

#include "interface/Binding.h"
#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/Modulation.h"

namespace
{
    using coolsynth::ui::RoutingRow;
    namespace sv3 = coolsynth::synth::v3;

    int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** "A | P2 Ladder | Cutoff" with the panel's middle dots. */
    juce::String named(const juce::String& bars) { return bars.replace(" | ", juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "))); }

    int src(sv3::ModSource s) { return static_cast<int>(s); }

    std::vector<float> allValues(SynthAudioProcessor& synth)
    {
        std::vector<float> values;
        for (auto* p : synth.getParameters())
            values.push_back(p->getValue());
        return values;
    }

    /** Undoes every step there is; how many there were. */
    int undoSteps(SynthAudioProcessor& synth)
    {
        int steps = 0;
        while (synth.undo())
            ++steps;
        return steps;
    }

    juce::String describe(const RoutingRow& row)
    {
        const char* kind = row.kind == RoutingRow::Kind::matrix ? "matrix" : row.kind == RoutingRow::Kind::effectRoute ? "route" : "built-in";
        return juce::String(kind) + " " + juce::String(row.layer) + "/" + juce::String(row.index) + " src " + juce::String(row.source)
               + " via " + juce::String(row.via) + " amount " + juce::String(row.amount, 3) + " -> '" + row.targetName + "' ("
               + row.targetId + ")" + (row.stale ? " stale" : "");
    }
}

class RoutingsTests final : public juce::UnitTest
{
public:
    RoutingsTests() : juce::UnitTest("Routings", "CoolSynth") {}

    void runTest() override
    {
        beginTest("A bank sound's routings come out as rows with named targets");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            const auto rows = synth->getModRoutings().rows();
            for (const auto& row : rows)
                logMessage("  " + describe(row));
            // 0.11.0 (WP34 bundle 3): the targets by the slots' names, "A · Ladder · Cutoff", "Master · Reverb · Size";
            // the row's tag keeps the code
            bool warmth = false;
            for (const auto& row : rows)
                if (row.kind == RoutingRow::Kind::matrix && row.layer == 0 && row.targetName == named("A | Ladder | Cutoff"))
                    warmth = row.source == src(sv3::ModSource::macro1) && std::abs(row.amount + 0.35f) < 1.0e-4f && ! row.stale
                             && row.targetId == "pA.p2.p1";
            expect(warmth, "A | Ladder | Cutoff from macro 1 at -0.35");
            expectEquals(synth->macroNames()[0], juce::String("Warmth"));
            expectEquals(synth->getModRoutings().sourceNames()[src(sv3::ModSource::macro1)], juce::String("Macro 1"));

            juce::StringArray routes;
            for (const auto& row : rows)
                if (row.kind == RoutingRow::Kind::effectRoute)
                {
                    routes.add(row.targetName);
                    expect(! row.stale, row.targetName);
                }
            expectEquals(routes.size(), 3);
            expect(routes.contains(named("Master | Reverb | Damping")), routes.joinIntoString(", "));
            expect(routes.contains(named("Master | Reverb | Size")), routes.joinIntoString(", "));
            expect(routes.contains(named("Master | Delay | Feedback")), routes.joinIntoString(", "));
        }

        beginTest("A routing's amount reads as a percentage in the setting itself, and reads typed text back (D378)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            auto& state = synth->getValueTreeState();
            for (const char* id : { "pA.mod1.amount", "pB.mod24.amount", "pA.fx1.amount", "pB.fx8.amount" })
            {
                auto* p = state.getParameter(id);
                expect(p != nullptr, id);
                if (p == nullptr)
                    continue;
                const auto text = [p](float amount) { return p->getText(p->convertTo0to1(amount), 64); };
                expectEquals(text(-0.35f), juce::String("-35 %"), id);
                expectEquals(text(0.15f), juce::String("15 %"));
                expectEquals(text(0.006f), juce::String("0.6 %"), "one decimal under 1 %, as the drawing's 0.6");
                expectEquals(text(-0.004f), juce::String("-0.4 %"));
                expectEquals(text(0.0f), juce::String("0 %"));
                expectEquals(text(-0.0001f), juce::String("0 %"), "never -0 %");
                expectEquals(text(1.0f), juce::String("100 %"));
                expectEquals(text(0.0996f), juce::String("10 %"));
                const auto read = [p](const juce::String& typed) { return p->convertFrom0to1(p->getValueForText(typed)); };
                expectWithinAbsoluteError(read("-35 %"), -0.35f, 1.0e-5f, "-35 %");
                expectWithinAbsoluteError(read("-35"), -0.35f, 1.0e-5f, "a bare -35 is -35 %");
                expectWithinAbsoluteError(read("15%"), 0.15f, 1.0e-5f);
                expectWithinAbsoluteError(read("0.6 %"), 0.006f, 1.0e-5f);
                expectWithinAbsoluteError(read("250"), 1.0f, 1.0e-5f, "held to the travel");
                // text only: the range and the default are as before
                expectEquals(p->getNormalisableRange().start, -1.0f);
                expectEquals(p->getNormalisableRange().end, 1.0f);
                expectWithinAbsoluteError(p->convertFrom0to1(p->getDefaultValue()), 0.0f, 1.0e-6f);
            }
            expectEquals(state.getParameter("pA.mod1.amount")->getCurrentValueAsText(), juce::String("-35 %"), "Supersaw's Warmth");
            expectEquals(coolsynth::parameters::v3::routingAmountText(0.15f), juce::String("15 %"));
            // tenths under 5 %, as the drawing has them, without ".0" on a whole number
            expectEquals(coolsynth::parameters::v3::routingAmountText(0.025f), juce::String("2.5 %"));
            expectEquals(coolsynth::parameters::v3::routingAmountText(-0.002f), juce::String("-0.2 %"));
            expectEquals(coolsynth::parameters::v3::routingAmountText(0.02f), juce::String("2 %"));
            expectEquals(coolsynth::parameters::v3::routingAmountText(0.0496f), juce::String("5 %"));
            expectEquals(coolsynth::parameters::v3::routingAmountText(0.064f), juce::String("6 %"));
            expectEquals(coolsynth::parameters::v3::routingAmountText(-0.0004f), juce::String("0 %"));
            // the layer's pan reads with two decimals, as the window drawing's Amp card (WP06), and reads typed text back
            auto* layerPan = state.getParameter(coolsynth::parameters::v3::mixParameterId(coolsynth::parameters::v3::Part::a, "pan"));
            expectEquals(layerPan->getText(0.5f, 64), juce::String("0.00"));
            expectEquals(layerPan->getText(0.375f, 64), juce::String("-0.25"));
            expectWithinAbsoluteError(layerPan->getValueForText("-0.25"), 0.375f, 1.0e-4f);
            // a source's own Pan and Fine (WP06): two decimals, and cents with one
            auto* pan = state.getParameter("pA.g1.pan");
            auto* fine = state.getParameter("pA.g1.fine");
            expectEquals(pan->getText(0.5f, 64), juce::String("0.00"));
            expectEquals(pan->getText(0.6f, 64), juce::String("0.20"));
            expectWithinAbsoluteError(pan->getValueForText("0.2"), 0.6f, 1.0e-4f);
            expectEquals(fine->getText(0.5f, 64), juce::String("0.0 ct"));
            expectEquals(fine->getText(0.625f, 64), juce::String("12.5 ct"));
            expectEquals(fine->getText(0.4999f, 64), juce::String("0.0 ct"), "never -0.0");
            expectWithinAbsoluteError(fine->getValueForText("12.5 ct"), 0.625f, 1.0e-4f);
        }

        beginTest("A row's target apart, as the Matrix draws it: the tag, the type, the setting (WP05)");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            auto& routings = synth->getModRoutings();
            const auto apart = [&](const juce::String& target)
            {
                for (const auto& row : routings.rows())
                    if (row.targetName == named(target))
                        return row.targetTag + "/" + row.targetType + "/" + row.targetSetting;
                return juce::String("no row on " + target);
            };
            // 0.11.0 (WP34 bundle 3): the whole name by the slot's name; the tag still the code, the type the stored one
            expectEquals(apart("A | Ladder | Cutoff"), juce::String("P2/Ladder/Cutoff"));
            expectEquals(apart("A | VA | Detune"), juce::String("G1/VA/Detune"));
            expectEquals(apart("A | Env 1 | Times"), juce::String("ENV/Env 1/Times"));
            expectEquals(apart("A | Amp | Pitch"), juce::String("AMP//Pitch"));
            expectEquals(apart("A | Amp | Level"), juce::String("AMP//Level"));
            expectEquals(apart("A | Voice LFO 1 | Rate"), juce::String("LFO/Voice LFO 1/Rate")); // 0.22.0: Voice LFO
            expectEquals(apart("A | Voice LFO 1 | Depth"), juce::String("LFO/Voice LFO 1/Depth"));
            expectEquals(apart("Master | Reverb | Damping"), juce::String("F2/Reverb/Damping"));
            expectEquals(apart("B | VA | Shape"), juce::String("G1/VA/Shape"));
            // every row's name is still its owner, the tag and type, the setting
            for (const auto& row : routings.rows())
                if (row.targetTag.isNotEmpty())
                    expect(row.targetName.endsWith(row.targetSetting) && row.targetName.contains(row.targetType), row.targetName);

            expectEquals(routings.sourceName(0, src(sv3::ModSource::macro1)), juce::String("Warmth"), "a macro by its sound's name");
            expectEquals(routings.sourceName(1, src(sv3::ModSource::macro3)), juce::String("Tail"), "the sound's names, in layer B too (D380)");
            expectEquals(routings.sourceName(1, src(sv3::ModSource::macro5)), juce::String("Macro 5"), "a knob without a name: the engine's");
            expectEquals(routings.sourceName(0, src(sv3::ModSource::lfo1)), juce::String("Voice LFO 1"));
            expectEquals(routings.sourceName(0, src(sv3::ModSource::velocity)), juce::String("Velocity"));
            synth->setCurrentProgram(presetIndex("Basic Saw"));
            expectEquals(routings.sourceName(0, src(sv3::ModSource::macro2)), synth->macroNames()[1].isNotEmpty() ? synth->macroNames()[1] : juce::String("Macro 2"),
                         "a sound without a name for it: the engine's");
        }

        beginTest("The built-in rows are there, in order, after each layer's matrix rows");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Reese"));
            const auto& rows = synth->getModRoutings().rows();
            for (int layer = 0; layer < 2; ++layer)
            {
                std::vector<int> sources;
                int firstBuiltIn = -1, lastMatrix = -1;
                for (int i = 0; i < static_cast<int>(rows.size()); ++i)
                {
                    const auto& row = rows[static_cast<std::size_t>(i)];
                    if (row.layer != layer)
                        continue;
                    if (row.kind == RoutingRow::Kind::builtIn)
                    {
                        sources.push_back(row.source);
                        expectEquals(row.index, -1);
                        if (firstBuiltIn < 0)
                            firstBuiltIn = i;
                    }
                    else if (row.kind == RoutingRow::Kind::matrix)
                        lastMatrix = i;
                }
                const std::vector<int> expected { src(sv3::ModSource::env1), src(sv3::ModSource::env2), src(sv3::ModSource::velocity),
                                                  src(sv3::ModSource::velocity), src(sv3::ModSource::wheel), src(sv3::ModSource::wheel), // 0.22.0: Layer LFO 1 at 0 too
                                                  src(sv3::ModSource::bend) };
                if (layer == 0)
                    expect(sources == expected, "envelope 1, envelope 2, velocity twice, the wheel twice, bend");
                else
                {
                    // Reese's layer B is empty: an empty layer makes no sound, so nothing is "always made" in it
                    expect(synth->getInterfaceModel().layerEmpty(1), "Reese has one layer");
                    expect(sources.empty(), "an empty layer lists no built-in connection");
                    continue;
                }
                expect(lastMatrix < firstBuiltIn, "after the layer's matrix rows");
            }
            {
                // Supersaw's layer B is a VA straight into the amp: no P1, so nothing is "always made" to one
                auto other = std::make_unique<SynthAudioProcessor>();
                other->setCurrentProgram(presetIndex("Supersaw"));
                int builtInB = 0;
                for (const auto& row : other->getModRoutings().rows())
                    if (row.kind == RoutingRow::Kind::builtIn)
                    {
                        expect(! row.stale, "no built-in row to a slot that is Off: " + row.targetName);
                        builtInB += row.layer == 1 ? 1 : 0;
                    }
                expectEquals(builtInB, 5, "layer B: envelope 1, velocity, the wheel twice (0.22.0), bend");
            }
            int env2 = 0;
            for (const auto& row : rows)
                if (row.kind == RoutingRow::Kind::builtIn && row.layer == 0 && row.source == src(sv3::ModSource::env2))
                {
                    ++env2;
                    expectEquals(row.targetId, juce::String("pA.p1.p1"));
                    expectEquals(row.targetName, named("A | Ladder | Cutoff"));
                    expectWithinAbsoluteError(row.amount, 0.06f, 1.0e-4f); // Reese's env2ToP1
                }
            expectEquals(env2, 1);
        }

        beginTest("add then undo leaves every parameter as it was; a layer with 24 rows used has none free");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto& routings = synth->getModRoutings();
            expectEquals(routings.freeRows(0, RoutingRow::Kind::matrix), 24);
            expectEquals(routings.freeRows(0, RoutingRow::Kind::effectRoute), 8);
            const auto before = allValues(*synth);
            const int row = routings.add(0, src(sv3::ModSource::macro1), "pA.p1.p1", 0.5f);
            expectEquals(row, 0);
            expect(allValues(*synth) != before);
            int added = 0;
            for (const auto& mover : routings.movers("pA.p1.p1"))
                added += mover.kind == RoutingRow::Kind::matrix && mover.index == 0 && mover.source == src(sv3::ModSource::macro1) ? 1 : 0;
            expectEquals(added, 1);
            expectEquals(undoSteps(*synth), 1);
            expect(allValues(*synth) == before, "every parameter back");

            for (int i = 0; i < 24; ++i) // 24 sources: one row a source and setting (WP09)
                expectEquals(routings.add(0, 1 + i, "pA.g1.p1", 0.1f), i);
            expectEquals(routings.freeRows(0, RoutingRow::Kind::matrix), 0);
            expectEquals(routings.add(0, src(sv3::ModSource::lfo1), "pA.g1.p2", 0.1f), -1);
            expectEquals(routings.freeRows(1, RoutingRow::Kind::matrix), 24);
            // the other layer has its own; its G1 is empty in a new sound, so its Amp's Pan (WP09: a dead setting takes no row)
            expectEquals(routings.add(1, src(sv3::ModSource::lfo1), "pB.mix.pan", 0.1f), 0);

            // remove clears all five; built-in rows cannot be removed
            const auto rows = routings.rows();
            routings.remove(rows.front());
            expectEquals(routings.freeRows(0, RoutingRow::Kind::matrix), 1);
            const auto count = routings.rows().size();
            for (const auto& r : routings.rows())
                if (r.kind == RoutingRow::Kind::builtIn)
                {
                    routings.remove(r);
                    break;
                }
            expectEquals(routings.rows().size(), count);
        }

        beginTest("Reach (WP09, D415): a voice's source on an effect route, a doubled row, a dead setting make no row; the Amp's Level and Pan take one");
        {
            using Reach = coolsynth::ui::ModRoutings::Reach;
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto& routings = synth->getModRoutings();
            auto& state = synth->getValueTreeState();
            auto* insertType = state.getParameter("pA.i1.type");
            insertType->setValueNotifyingHost(insertType->getValueForText("Pitch"));
            auto* masterType = state.getParameter("f1.type");
            masterType->setValueNotifyingHost(masterType->convertTo0to1(static_cast<float>(sv3::insertType::reverb)));
            const auto rowsNow = [&] { return routings.rows().size(); };

            // an effect route takes only a part-wide source: Env 1 and LFO 1 never, Global LFO 1 and the macros do
            expect(routings.reach(0, src(sv3::ModSource::env1), "pA.i1.p1") == Reach::cannot, "Env 1 on an insert");
            expect(routings.reach(0, src(sv3::ModSource::lfo1), "f1.p1") == Reach::cannot, "LFO 1 on a master effect");
            expect(routings.reach(0, src(sv3::ModSource::glfo1), "pA.i1.p1") == Reach::yes, "Global LFO 1 on an insert");
            expect(routings.reach(1, src(sv3::ModSource::macro2), "f1.p1") == Reach::yes, "a macro on a master effect from B");
            const auto before = rowsNow();
            expectEquals(routings.add(0, src(sv3::ModSource::env1), "pA.i1.p1", 0.25f), -1);
            expectEquals(rowsNow(), before, "no dead row");
            // a matrix setting takes every source; none is no source
            expect(routings.reach(0, src(sv3::ModSource::env1), "pA.g1.p1") == Reach::yes);
            expect(routings.reach(0, 0, "pA.g1.p1") == Reach::cannot, "no source");
            expect(routings.reach(0, src(sv3::ModSource::lfo1), "pA.env1.attack") == Reach::cannot, "a setting no row reaches");
            expect(routings.reach(0, src(sv3::ModSource::lfo1), "pB.g1.p1") == Reach::cannot, "another layer's setting");
            // the same source on the same setting: already, no second row; a master effect's in either layer
            expect(routings.add(0, src(sv3::ModSource::lfo1), "pA.g1.p1", 0.25f) >= 0);
            expect(routings.reach(0, src(sv3::ModSource::lfo1), "pA.g1.p1") == Reach::already);
            expectEquals(routings.add(0, src(sv3::ModSource::lfo1), "pA.g1.p1", 0.25f), -1);
            expect(routings.add(0, src(sv3::ModSource::glfo2), "f1.p1", 0.25f) >= 0);
            expect(routings.reach(1, src(sv3::ModSource::glfo2), "f1.p1") == Reach::already, "the master's routes are both layers'");
            // a fixed connection counts: Env 2 already moves P1's first value
            expect(routings.reach(0, src(sv3::ModSource::env2), "pA.p1.p1") == Reach::already, "Env 2 to Cutoff is fixed");
            // the Amp card's Level and Pan (D427): "A · Amp · Level"; its Pitch takes none
            expect(routings.canBeMoved("pA.mix.level") && routings.canBeMoved("pA.mix.pan") && ! routings.canBeMoved("pA.mix.transpose"));
            expect(routings.add(0, src(sv3::ModSource::lfo1), "pA.mix.level", 0.25f) >= 0);
            const auto onLevel = routings.movers("pA.mix.level");
            expectEquals(static_cast<int>(onLevel.size()), 1, "the fixed Env 1 and Velocity to loudness ring no knob (D425)");
            if (! onLevel.empty())
                expectEquals(onLevel.front().targetName, juce::String(juce::CharPointer_UTF8("A \xc2\xb7 Amp \xc2\xb7 Level")));
            // a full layer is full, for a setting it could otherwise take
            for (int n = 0; routings.freeRows(0, RoutingRow::Kind::matrix) > 0 && n < 120; ++n)
                (void) routings.add(0, 1 + n % 29, "pA.g1.p" + juce::String(2 + n / 29), 0.1f);
            expectEquals(routings.freeRows(0, RoutingRow::Kind::matrix), 0);
            expect(routings.reach(0, src(sv3::ModSource::env3), "pA.p1.p2") == Reach::full);
        }

        beginTest("A slot whose type changes turns the rows on its settings stale, kept, when the new type has no such setting; the panel's Change type takes them away");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            auto& model = synth->getInterfaceModel();
            auto& routings = synth->getModRoutings();
            int detune = -1;
            juce::String detuneId;
            for (const auto& row : routings.rows())
                if (row.kind == RoutingRow::Kind::matrix && row.targetName == named("A | VA | Detune"))
                {
                    detune = row.index;
                    detuneId = row.targetId;
                    expect(! row.stale);
                }
            expect(detune >= 0, "Supersaw's Thickness on G1's Detune");
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g1.type"));
            const int va = type->getIndex();
            int staleType = -1;
            for (int t = 1; t < type->choices.size() && staleType < 0; ++t)
            {
                if (t == va)
                    continue;
                // the type written as a loaded sound or a host writes it: the panel's Change type takes the rows away
                // (WP15 E3, below), so a stale row comes only this way
                type->beginChangeGesture();
                type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(t)));
                type->endChangeGesture();
                expectEquals(type->getIndex(), t);
                for (const auto& row : routings.rows())
                    if (row.kind == RoutingRow::Kind::matrix && row.layer == 0 && row.index == detune && row.stale)
                    {
                        staleType = t;
                        logMessage("  G1 as " + type->choices[t] + ": '" + row.targetName + "' stale");
                        expectEquals(row.targetId, detuneId); // kept, pointing where it did
                    }
            }
            expect(staleType > 0, "a generator type without that setting");
            expect(! routings.canBeMoved(detuneId));
            type->beginChangeGesture();
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(va)));
            type->endChangeGesture();
            for (const auto& row : routings.rows())
                if (row.kind == RoutingRow::Kind::matrix && row.layer == 0 && row.index == detune)
                    expect(! row.stale && row.targetName == named("A | VA | Detune"), row.targetName);
            expect(routings.canBeMoved(detuneId));
            // the panel's Change type takes the slot's rows away in its own step (WP15 E3); Undo brings them back
            model.setSlotType(0, 0, 0, staleType);
            bool kept = false;
            for (const auto& row : routings.rows())
                kept = kept || (row.kind == RoutingRow::Kind::matrix && row.layer == 0 && row.index == detune);
            expect(! kept, "Change type removed the row");
            expect(synth->undo());
            kept = false;
            for (const auto& row : routings.rows())
                kept = kept || (row.kind == RoutingRow::Kind::matrix && row.layer == 0 && row.index == detune && ! row.stale);
            expect(kept, "Undo brought it back on the VA");
        }

        beginTest("movers of a filter's cutoff lists the macro and envelope 2's built-in row");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Reese"));
            auto& routings = synth->getModRoutings();
            const auto movers = routings.movers("pA.p1.p1");
            bool macro = false, envelope = false;
            for (const auto& row : movers)
            {
                logMessage("  " + describe(row));
                macro = macro || (row.kind == RoutingRow::Kind::matrix && row.source == src(sv3::ModSource::macro1));
                envelope = envelope || (row.kind == RoutingRow::Kind::builtIn && row.source == src(sv3::ModSource::env2));
            }
            expect(macro, "Bite (macro 1)");
            expect(envelope, "envelope 2, built in");
            expect(routings.canBeMoved("pA.p1.p1"));
            expect(routings.canBeMoved("pA.lfo1.rate"));
            expect(! routings.canBeMoved("pA.env1.attack"));
            expect(! routings.canBeMoved("macro1"));
        }
    }
};

static RoutingsTests routingsTests;

class EpochsAndBindingsTests final : public juce::UnitTest
{
public:
    EpochsAndBindingsTests() : juce::UnitTest("Epochs and bindings", "CoolSynth") {}

    void runTest() override
    {
        beginTest("A parameter set from another thread raises the parameter epoch; nothing else does");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto* resonance = synth->getValueTreeState().getParameter("pA.p1.p2");
            auto& model = synth->getInterfaceModel();
            const auto parameters = synth->parameterEpoch(), structure = synth->structureEpoch();
            // reading changes nothing
            (void) synth->getModRoutings().rows();
            expect(synth->parameterEpoch() == parameters, "the routings read");
            coolsynth::ui::Binding binding { resonance };
            (void) binding.refresh();
            expect(synth->parameterEpoch() == parameters, "a binding read");
            (void) model.knob(1);
            expect(synth->parameterEpoch() == parameters, "a knob read");
            expect(synth->structureEpoch() == structure, "nothing read moves the structure epoch");
            std::thread other([resonance] { resonance->setValueNotifyingHost(0.8f); });
            other.join();
            expect(synth->parameterEpoch() != parameters, "the parameter epoch rose");
            // As int: JUCE's String has no << for a plain unsigned int on Linux (std::uint32_t there).
            expectEquals(static_cast<int>(synth->structureEpoch()), static_cast<int>(structure));
        }

        beginTest("A slot's type change and a sound load raise the structure epoch");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto& model = synth->getInterfaceModel();
            auto structure = synth->structureEpoch();
            model.setSlotType(0, 0, 1, 1); // G2 from Off to the first type
            expect(synth->structureEpoch() != structure, "a type set from outside");
            structure = synth->structureEpoch();
            synth->getValueTreeState().getParameter("pA.p1.type")->setValueNotifyingHost(0.0f); // as a host would
            expect(synth->structureEpoch() != structure, "a type set by the host");
            structure = synth->structureEpoch();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            expect(synth->structureEpoch() != structure, "a factory sound");
            structure = synth->structureEpoch();
            synth->loadSoundIntoLayer(presetIndex("Reese"), 1);
            expect(synth->structureEpoch() != structure, "a sound into a layer");
            juce::MemoryBlock saved;
            synth->getStateInformation(saved);
            structure = synth->structureEpoch();
            synth->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
            expect(synth->structureEpoch() != structure, "a saved state");
            structure = synth->structureEpoch();
            synth->emptyLayer(1);
            expect(synth->structureEpoch() != structure, "a layer emptied");
        }

        beginTest("A drag of a hundred values is one undo step; ten nudges within 300 ms are one; two a second apart are two");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto& model = synth->getInterfaceModel();
            auto* cutoff = synth->getValueTreeState().getParameter("pA.p1.p1");
            const float start = cutoff->getValue();
            model.beginDrag(*cutoff);
            for (int i = 1; i <= 100; ++i)
                model.dragTo(*cutoff, static_cast<float>(i) / 100.0f);
            model.endDrag(*cutoff);
            expectEquals(cutoff->getValue(), 1.0f);
            expectEquals(undoSteps(*synth), 1);
            expectEquals(cutoff->getValue(), start);

            for (int i = 0; i < 10; ++i)
                model.nudge(*cutoff, 0.01f);
            expectWithinAbsoluteError(cutoff->getValue(), start + 0.1f, 1.0e-4f);
            expectEquals(undoSteps(*synth), 1);
            expectEquals(cutoff->getValue(), start);

            model.nudge(*cutoff, 0.01f);
            juce::Thread::sleep(1000);
            model.nudge(*cutoff, 0.01f);
            expectEquals(undoSteps(*synth), 2);

            // a nudge after a drag of the same setting is a step of its own
            model.beginDrag(*cutoff);
            model.dragTo(*cutoff, 0.2f);
            model.endDrag(*cutoff);
            model.nudge(*cutoff, 0.01f);
            expectEquals(undoSteps(*synth), 2);

            model.dragTo(*cutoff, 0.9f); // outside a gesture: no step
            expect(! synth->canUndo());
            model.resetToDefault(*cutoff);
            expectEquals(cutoff->getValue(), cutoff->getDefaultValue());
            expectEquals(undoSteps(*synth), 1);
            expectEquals(cutoff->getValue(), 0.9f);

            // a routing's amount dragged is one step too
            auto& routings = synth->getModRoutings();
            expectEquals(routings.add(0, src(sv3::ModSource::macro1), "pA.p1.p1", 0.1f), 0);
            const auto row = routings.rows().front();
            auto* amount = synth->getValueTreeState().getParameter("pA.mod1.amount");
            model.beginDrag(*amount);
            for (int i = 0; i < 50; ++i)
                routings.setAmount(row, 0.1f + static_cast<float>(i) / 100.0f);
            model.endDrag(*amount);
            expectWithinAbsoluteError(amount->convertFrom0to1(amount->getValue()), 0.59f, 1.0e-4f);
            expectEquals(undoSteps(*synth), 2); // the add and the drag
        }

        beginTest("Binding::refresh is true once after a change and false after that");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            auto* cutoff = synth->getValueTreeState().getParameter("pA.p1.p1");
            coolsynth::ui::Binding binding { cutoff };
            expect(binding.refresh(), "the first read");
            expect(binding.text.isNotEmpty());
            expect(! binding.refresh());
            cutoff->setValueNotifyingHost(0.25f);
            expect(binding.refresh());
            expectEquals(binding.shown, 0.25f);
            expectEquals(binding.text, cutoff->getText(0.25f, 1024));
            expect(! binding.refresh());
            expect(! binding.refresh());
            coolsynth::ui::Binding none;
            expect(! none.refresh());
        }

        beginTest("The view's heights are the whole-window drawing's");
        {
            // 0.25.0 (D604): the four views stacked under the bar (designHeights): the bar 279 (0.25.1), Controls 86 (10 and his
            // pinned card's 76), Play 202, Editor 523, the hint line 38, the keys 68 or the band's 6.
            coolsynth::ui::ViewState view;
            expectEquals(view.designHeight(), 994, "at first: Controls, Editor and Keys on layer A (D604)");
            view.playOpen = true;
            expectEquals(view.designHeight(), 1222, "all four views shown (0.29.0: Play 214; 0.33.0: 228, the navigation row's 14 gone)");
            view.playOpen = false;
            // the Matrix is as tall as the layer tab last in view (D377); the drawing's 1028 and 974 are its example's
            view.showTab(2);
            expectEquals(view.designHeight(), 994, "the Matrix as a list, nothing folded");
            view.matrixAsGrid = true;
            expectEquals(view.designHeight(), 994, "the Matrix as a grid, nothing folded");
            // WP39: compact went and the effects row no longer folds to a line; a card folded (cardSizes 2) leaves its
            // lane's height alone, so only the modulator row and the keys take height off. The drawing's layer A: G1, P1
            // and P2 filled, the master's F1 and F2, every one folded
            view.showTab(0);
            view.filledCards[0] = { "A.G1", "A.P1", "A.P2", "M.F1", "M.F2" };
            view.filledCards[1] = { "B.G1", "M.F1", "M.F2" };
            view.modulatorRowFolded = view.keysFolded = true;
            for (const auto& card : { "A.G1", "A.P1", "A.P2", "M.F1", "M.F2" })
                view.cardSizes[card] = 2;
            // 0.29.0 (D634): the settings card hidden by the Mods eye takes 102 off (72 before)
            expectEquals(view.designHeight(), 830, "cards folded, the settings card hidden and Keys off: 994 less 102 and 62; the lanes keep their 109 (0.25.1)");
            view.showTab(2);
            expectEquals(view.designHeight(), 830, "the Matrix after layer A: layer A's height");
            // layer B's lanes the same height (WP39: no layer is lower for its cards' sizes), and the Matrix after it
            view.showTab(1);
            expectEquals(view.designHeight(), 830, "layer B: the same height");
            view.showTab(2);
            expectEquals(view.designHeight(), 830, "the Matrix after layer B");
            expectEquals(view.lastLayerTab, 1);
            view.lidOpen = false;
            // 0.33.0 (D651): the strip 14 lower, the navigation in the title bar
            expectEquals(view.designHeight(), 395, "Editor off, Controls on, Keys off (D604)");
            view.keysFolded = false;
            expectEquals(view.designHeight(), 457, "Controls and Keys only (D604)");
            view.macrosOpen = false;
            view.keysFolded = true;
            expectEquals(view.designHeight(), 309, "no view shown (D604)");
            view.playOpen = true;
            expectEquals(view.designHeight(), 537, "Play alone (D604; 0.29.0: 12 more)");
        }
    }
};

static EpochsAndBindingsTests epochsAndBindingsTests;
