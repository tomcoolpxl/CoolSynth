// 0.12.2: the fixes the owner chose (D554). The standalone app saves when the Boost moves as when a fader does; the
// Matrix lists a layer's insert effect routes under that layer's effects ("Layer A effects", the rack's words for the
// row) and only the routes to a master effect under "Master effects"; the Amp EG or EG card taken makes it the card in
// hand; a layer copy (Copy layer, Double, an octave copy) leaves the routes to master effects as they were. One
// UnitTest class each, processors on the heap (MSVC Debug frames).

#include <memory>
#include <utility>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/RouteLines.h"
#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/Modulation.h"

namespace
{
namespace fixes0122
{
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::ui::RoutingRow;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    int macro(int oneBased) { return static_cast<int>(sv3::ModSource::macro1) + oneBased - 1; }

    /** A processor on `sound`, prepared to play. */
    std::unique_ptr<SynthAudioProcessor> open(const juce::String& sound)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        return synth;
    }

    /** A layer's effect routes to a master effect, each as "source > setting = amount". */
    juce::StringArray masterRoutes(SynthAudioProcessor& synth, int layer)
    {
        juce::StringArray out;
        for (const auto& r : synth.getModRoutings().rows())
            if (r.layer == layer && r.kind == RoutingRow::Kind::effectRoute && r.targetTag.startsWith("F"))
                out.add(juce::String(r.source) + " > " + r.targetId + " = " + juce::String(r.amount, 4));
        return out;
    }

    /** The routes to a master effect (source and setting) held in both layers. */
    juce::StringArray inBothLayers(SynthAudioProcessor& synth)
    {
        juce::StringArray a, b, out;
        for (const auto& r : synth.getModRoutings().rows())
            if (r.kind == RoutingRow::Kind::effectRoute && r.targetTag.startsWith("F"))
                (r.layer == 0 ? a : b).add(juce::String(r.source) + " > " + r.targetId);
        for (const auto& route : a)
            if (b.contains(route))
                out.add(route);
        return out;
    }

    /** Layer `layer`'s insert slot 1 given a type when it has none; its first setting's id, "pA.i1.p1". */
    juce::String insertSetting(SynthAudioProcessor& synth, int layer)
    {
        const juce::String prefix = layer == 1 ? "pB.i1." : "pA.i1.";
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + "type")))
            if (type->getIndex() == 0)
                *type = 1;
        return prefix + "p1";
    }
}
}

/* Fix 1: the standalone app watches the four faders and the Boost, and saves when any of them moved. */
class StandaloneSavesBoostTests final : public juce::UnitTest
{
public:
    StandaloneSavesBoostTests() : juce::UnitTest("Fixes (0.12.2): the standalone app saves when the Boost moves", "CoolSynth") {}

    void runTest() override
    {
        beginTest("The settings saved on a move: the FX and Master faders and the Boost, each a setting; the app watches that list");
        namespace ids = coolsynth::parameters::ids;
        juce::StringArray watched;
        for (const char* id : ids::savedOnMove)
            watched.add(id);
        // 0.34.0 (D664): the layer faders move each layer's Layer Volume, the sound's own, which a sound brings
        expectEquals(watched.joinIntoString(", "), juce::String("volumeFx, volumeMaster, masterBoost"));
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (const auto& id : watched)
            expect(synth->getValueTreeState().getParameter(id) != nullptr, id + " is a setting");
        const auto app = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("src/standalone/CoolSynthStandaloneApp.cpp").loadFileAsString();
        expect(app.contains("for (const char* id : coolsynth::parameters::ids::savedOnMove)"), "the app's timer reads the list");
        expect(! app.contains("ids::volumeMaster })"), "no list of its own that leaves the Boost out");
    }
};

/* Fix 2: a layer's insert effect routes under its own group in the Matrix's lines, the master effects' routes under theirs. */
class MatrixInsertRoutesHeadingTests final : public juce::UnitTest
{
public:
    MatrixInsertRoutesHeadingTests() : juce::UnitTest("Fixes (0.12.2): the Matrix lists a layer's insert routes under its effects", "Interface") {}

    void runTest() override
    {
        namespace routes = coolsynth::ui::routes;
        beginTest("Juno Pad with an insert route in layer A: it under Layer A effects, the three master routes under Master effects");
        auto synth = fixes0122::open("Juno Pad");
        const auto insert = fixes0122::insertSetting(*synth, 0);
        expect(synth->getModRoutings().add(0, fixes0122::macro(2), insert, 0.25f) >= 0, "an insert route added: " + insert);
        int inserts = 0, masters = 0;
        int count[routes::groupTotal] {};
        for (const auto& l : routes::linesOf(synth->getModRoutings()))
        {
            if (l.group >= 0 && l.group < routes::groupTotal)
                ++count[l.group];
            if (l.row.kind != coolsynth::ui::RoutingRow::Kind::effectRoute)
                continue;
            const bool master = l.row.targetTag.startsWith("F");
            logMessage("  " + l.source + " > " + l.row.targetName + ": group " + juce::String(l.group + 1) + " " + routes::groupName(l.group));
            expectEquals(l.group, master ? 4 : (l.row.layer == 1 ? 3 : 2), l.row.targetName);
            (master ? masters : inserts) += 1;
        }
        expectEquals(inserts, 1, "the insert route");
        expectEquals(masters, 3, "Juno Pad's three master routes");
        expectEquals(count[2], 1, "Layer A effects' count");
        expectEquals(count[3], 0, "Layer B effects' count");
        expectEquals(count[4], 3, "Master effects' count");
        expectEquals(routes::groupName(2), juce::String("Layer A effects"));
        expectEquals(routes::groupName(4), juce::String("Master effects"));
    }
};

/* Fix 3: the Amp EG or EG card taken makes it the card in hand: the controller's knobs on it. */
class EnvelopeCardInHandTests final : public juce::UnitTest
{
public:
    EnvelopeCardInHandTests() : juce::UnitTest("Fixes (0.12.2): a click on the Amp EG or EG card makes it the card in hand", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        auto synth = fixes0122::open("Supersaw");
        auto& model = synth->getInterfaceModel();
        model.setHardwareConnected(true);
        for (const bool amp : { true, false })
        {
            beginTest(juce::String(amp ? "Amp EG" : "EG") + ": taken from P1 in hand, it is the card in hand");
            model.openSlot(0, 1, 0); // P1 in hand first
            model.takeEnvelopeCard(0, amp);
            const auto inHand = model.knobsCard();
            expectEquals(inHand.layer, 0, "layer A");
            expect(amp ? inHand.amp : inHand.notes, juce::String(amp ? "Amp EG" : "EG") + ": the model's card in hand (amp " + juce::String(inHand.amp ? 1 : 0)
                                                        + ", EG " + juce::String(inHand.notes ? 1 : 0) + ", section " + juce::String(inHand.section) + ")");
        }
    }
};

/* Fix 5: a layer copy leaves the routes to master effects as they were: none copied, the target's own kept. */
class LayerCopyMasterRoutesTests final : public juce::UnitTest
{
public:
    LayerCopyMasterRoutesTests() : juce::UnitTest("Fixes (0.12.2): a layer copy leaves the master effects' routes as they were", "Presets") {}

    void runTest() override
    {
        using fixes0122::masterRoutes;
        for (int how = 0; how < 3; ++how)
        {
            const juce::String name = how == 0 ? "Copy layer" : how == 1 ? "Double" : "Octave copy";
            beginTest(name + " of Juno Pad's layer A: its master routes in layer A alone, listed once, layer A's untouched");
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(juce::jmax(0, fixes0122::soundNamed("Juno Pad")));
            const auto inA = masterRoutes(*synth, 0), inB = masterRoutes(*synth, 1);
            expectEquals(inA.size(), 3, "Juno Pad's layer A holds three: " + inA.joinIntoString("; "));
            copy(*synth, how);
            expectEquals(masterRoutes(*synth, 0).joinIntoString("; "), inA.joinIntoString("; "), "layer A's master routes untouched");
            expectEquals(masterRoutes(*synth, 1).joinIntoString("; "), inB.joinIntoString("; "), "layer B's as they were");
            expect(fixes0122::inBothLayers(*synth).isEmpty(), "in both layers: " + fixes0122::inBothLayers(*synth).joinIntoString("; "));
            expect(synth->undo(), "one undo step");
        }

        beginTest("Layer B's own master routes stay where they are; layer A's insert route is copied, to a free row");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(juce::jmax(0, fixes0122::soundNamed("Juno Pad")));
            auto& routings = synth->getModRoutings();
            juce::StringArray targets;
            for (const auto& r : routings.rows())
                if (r.layer == 0 && r.kind == coolsynth::ui::RoutingRow::Kind::effectRoute && r.targetTag.startsWith("F"))
                    targets.addIfNotAlreadyThere(r.targetId);
            expectEquals(targets.size(), 3, "three master settings: " + targets.joinIntoString(", "));
            if (targets.size() < 3)
                return;
            // layer B's rows 1 to 4 to master effects, from macros 1 and 2 (layer A's are 3 and 4)
            for (const auto& [m, t] : { std::pair { 1, 0 }, std::pair { 1, 1 }, std::pair { 1, 2 }, std::pair { 2, 0 } })
                expect(routings.add(1, fixes0122::macro(m), targets[t], 0.1f * static_cast<float>(m + t)) >= 0, "B: macro " + juce::String(m) + " to " + targets[t]);
            // layer A's insert route in its row 4, where layer B holds a master route
            const auto insert = fixes0122::insertSetting(*synth, 0);
            const int row = routings.add(0, fixes0122::macro(2), insert, -0.35f);
            expect(row >= 0, "A: an insert route on " + insert);
            int insertRow = -1;
            for (const auto& r : routings.rows())
                if (r.layer == 0 && r.kind == coolsynth::ui::RoutingRow::Kind::effectRoute && r.targetId == insert)
                    insertRow = r.index;
            logMessage("  layer A's insert route in row " + juce::String(insertRow + 1));
            const auto inA = masterRoutes(*synth, 0), inB = masterRoutes(*synth, 1);
            expectEquals(inB.size(), 4, inB.joinIntoString("; "));
            synth->copyLayer(0, 1);
            expectEquals(masterRoutes(*synth, 1).joinIntoString("; "), inB.joinIntoString("; "), "layer B's own master routes kept");
            expectEquals(masterRoutes(*synth, 0).joinIntoString("; "), inA.joinIntoString("; "), "layer A's untouched");
            expect(fixes0122::inBothLayers(*synth).isEmpty(), "in both layers: " + fixes0122::inBothLayers(*synth).joinIntoString("; "));
            int copied = 0;
            for (const auto& r : routings.rows())
                if (r.layer == 1 && r.kind == coolsynth::ui::RoutingRow::Kind::effectRoute && r.targetId == "pB.i1.p1")
                {
                    ++copied;
                    expectEquals(r.source, fixes0122::macro(2), "its source");
                    expectWithinAbsoluteError(r.amount, -0.35f, 1.0e-4f, "its amount");
                    logMessage("  copied to layer B's row " + juce::String(r.index + 1));
                }
            expectEquals(copied, 1, "the insert route copied to layer B once");
        }
    }

private:
    static void copy(SynthAudioProcessor& synth, int how)
    {
        if (how == 0)
            synth.copyLayer(0, 1);
        else if (how == 1)
            synth.doubleLayer(0);
        else
            synth.octaveLayer(0, 12);
    }
};

static StandaloneSavesBoostTests standaloneSavesBoostTests;
static MatrixInsertRoutesHeadingTests matrixInsertRoutesHeadingTests;
static EnvelopeCardInHandTests envelopeCardInHandTests;
static LayerCopyMasterRoutesTests layerCopyMasterRoutesTests;
