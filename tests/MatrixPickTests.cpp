// The Matrix's routings as the user picked them (WP16 "The pick", D464/D465, docs/design/interface-packages/WP16-matrix-proposals.md):
// two routings of one pair both kept, a routing made at +25 % or by a drag in one undo step, a full layer refused, a
// routing's bypass saved and loaded. Group "Interface". The processors live on the heap and each test is a function of
// its own (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/RouteLines.h"
#include "interface/SlotClipboard.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Part.h"

#if JUCE_MSVC
 #define PICK_TEST_APART __declspec(noinline)
#else
 #define PICK_TEST_APART
#endif

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    using RowKind = coolsynth::ui::RoutingRow::Kind;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(plain));
            p->endChangeGesture();
        }
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -999.0f;
    }

    /** Layer A's first matrix row with no source, destination or amount (1 to 24), or 0. */
    int freeRowA(SynthAudioProcessor& synth)
    {
        for (int i = 1; i <= 24; ++i)
            if (plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "src")) == 0.0f && plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "dst")) == 0.0f
                && plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "amount")) == 0.0f)
                return i;
        return 0;
    }

    /** The source a layer names `name` ("Thickness", a macro by its sound's name), or -1. */
    int sourceNamed(coolsynth::ui::ModRoutings& routings, int layer, const juce::String& name)
    {
        for (int s = 0; s < routings.sourceNames().size(); ++s)
            if (routings.sourceName(layer, s) == name)
                return s;
        return -1;
    }

    /** Layer A's matrix row `index` as the model has it, if there is one. */
    std::optional<coolsynth::ui::RoutingRow> matrixRowA(coolsynth::ui::ModRoutings& routings, int index)
    {
        for (const auto& r : routings.rows())
            if (r.kind == RowKind::matrix && r.layer == 0 && r.index == index)
                return r;
        return std::nullopt;
    }

    sv3::PartSettings engineOf(SynthAudioProcessor& synth)
    {
        const auto pointers = pv::bindPartPointers(synth.getValueTreeState(), pv::Part::a);
        sv3::PartSettings settings;
        pv::readPartSettings(pointers, settings);
        return settings;
    }

    /** Layer A's matrix filled up with routings on G1's settings. */
    void fillLayerA(coolsynth::ui::ModRoutings& routings)
    {
        for (int n = 0; routings.freeRows(0, RowKind::matrix) > 0 && n < 200; ++n)
            (void) routings.add(0, 1 + n % 29, "pA.g1.p" + juce::String(1 + n / 29), 0.1f);
    }
}

class MatrixPickTests final : public juce::UnitTest
{
public:
    MatrixPickTests() : juce::UnitTest("Matrix (WP16): the routings as picked", "Interface") {}

    PICK_TEST_APART void twoRoutingsOfOnePair()
    {
        beginTest("Bug: two routings of one source and one destination are two rows of the model");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        // Supersaw's first row, Warmth on A's P2 cutoff, written again in a free row with another amount, as a file or a
        // host can bring it (the model's own add refuses a doubled row)
        const int free = freeRowA(*synth);
        expect(free > 0, "a free row in layer A");
        for (const char* field : { "src", "dst" })
            setPlain(*synth, pv::matrixParameterId(pv::Part::a, free, field), plainOf(*synth, pv::matrixParameterId(pv::Part::a, 1, field)));
        setPlain(*synth, pv::matrixParameterId(pv::Part::a, free, "amount"), -0.4f);
        int doubled = 0;
        for (const auto& r : synth->getModRoutings().rows())
            doubled += r.layer == 0 && r.kind == RowKind::matrix && (r.index == 0 || r.index == free - 1) ? 1 : 0;
        expectEquals(doubled, 2, "both rows kept");
    }

    PICK_TEST_APART void addAndFull()
    {
        beginTest("A routing made at +25 % in one undo step; a full layer refuses one and says why");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& routings = synth->getModRoutings();
        const int thickness = sourceNamed(routings, 0, "Thickness");
        expect(thickness >= 0, "Supersaw's Thickness");
        if (thickness < 0)
            return;
        expect(routings.reach(0, thickness, "pA.p2.p1") == coolsynth::ui::ModRoutings::Reach::yes, "Thickness can reach P2's cutoff");
        const auto rowsBefore = routings.rows().size();
        const int made = routings.add(0, thickness, "pA.p2.p1", 0.25f);
        expect(made >= 0, "made");
        const auto row = matrixRowA(routings, made);
        expect(row.has_value() && std::abs(row->amount - 0.25f) < 1.0e-4f, "at +25 %");
        expectEquals(routings.rows().size(), rowsBefore + 1, "one routing more");
        expect(synth->undo(), "one undo step");
        expectEquals(routings.rows().size(), rowsBefore, "undone at once");

        // layer A full: nothing made, and why
        fillLayerA(routings);
        expect(routings.reach(0, thickness, "pA.p2.p1") == coolsynth::ui::ModRoutings::Reach::full, "full");
        const auto rowsNow = routings.rows().size();
        expectEquals(routings.add(0, thickness, "pA.p2.p1", 0.25f), -1, "nothing made");
        expectEquals(routings.rows().size(), rowsNow, "nothing added");
        expectEquals(coolsynth::ui::routes::slotsFullWords(routings, 0, "pA.p2.p1"), juce::String("Layer A: all 24 mod slots in use."));
    }

    PICK_TEST_APART void madeByADrag()
    {
        beginTest("A routing made by a drag: the make and the turn one undo step; a full layer makes none");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& routings = synth->getModRoutings();
        auto& model = synth->getInterfaceModel();
        const int thickness = sourceNamed(routings, 0, "Thickness");
        expect(thickness >= 0, "Supersaw's Thickness");
        if (thickness < 0)
            return;
        const auto rowsBefore = routings.rows().size();
        juce::RangedAudioParameter* held = nullptr;
        const int made = routings.addHeld(0, thickness, "pA.p2.p1", held);
        expect(made >= 0 && held != nullptr, "made, its amount held");
        if (made < 0 || held == nullptr)
            return;
        const auto row = matrixRowA(routings, made);
        expect(row.has_value());
        if (! row.has_value())
            return;
        for (const float a : { 0.1f, 0.3f, 0.5f })
            routings.setAmount(*row, a);
        model.endDrag(*held);
        expect(! synth->gestureHeld(), "no gesture open after the drag");
        const auto turned = matrixRowA(routings, made);
        expect(turned.has_value() && std::abs(turned->amount - 0.5f) < 1.0e-3f, "turned to +50 %");
        expect(synth->undo(), "undo");
        expectEquals(routings.rows().size(), rowsBefore, "the make and the turn undone in one step");

        fillLayerA(routings);
        const auto rowsNow = routings.rows().size();
        held = nullptr;
        expectEquals(routings.addHeld(0, thickness, "pA.p2.p1", held), -1, "full: nothing made");
        expect(held == nullptr, "nothing held");
        expectEquals(routings.rows().size(), rowsNow, "nothing added");
    }

    PICK_TEST_APART void bypassMovesNothing()
    {
        beginTest("Bypass: kept, its amount kept, the engine gets 0; one undo step; a matrix row and an effect route");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& routings = synth->getModRoutings();
        const auto bypassId = pv::matrixParameterId(pv::Part::a, 1, "bypass");
        expect(synth->getValueTreeState().getParameter(bypassId) != nullptr, "a host parameter " + bypassId);
        const auto before = engineOf(*synth);
        const auto warmth = matrixRowA(routings, 0);
        expect(warmth.has_value(), "Warmth's row");
        if (! warmth.has_value())
            return;
        routings.setBypass(*warmth, true);
        const auto now = matrixRowA(routings, 0);
        expect(now.has_value() && now->bypassed, "bypassed");
        expectWithinAbsoluteError(plainOf(*synth, pv::matrixParameterId(pv::Part::a, 1, "amount")), -0.35f, 1.0e-4f, "its amount kept");
        expectEquals(engineOf(*synth).voice.matrix.count, before.voice.matrix.count - 1, "the engine has one modulation less");
        expect(synth->undo(), "one undo step");
        const auto undone = matrixRowA(routings, 0);
        expect(undone.has_value() && ! undone->bypassed, "undone");
        expectEquals(engineOf(*synth).voice.matrix.count, before.voice.matrix.count, "the engine has it again");

        // an effect route the same way
        std::optional<coolsynth::ui::RoutingRow> route;
        for (const auto& r : routings.rows())
            if (! route.has_value() && r.kind == RowKind::effectRoute && r.layer == 0 && std::abs(r.amount) > 0.0f)
                route = r;
        if (route.has_value())
        {
            const int index = route->index;
            const float amount = before.effectRoutes[static_cast<std::size_t>(index)].amount;
            expect(std::abs(amount) > 0.0f, "the route moves its effect");
            routings.setBypass(*route, true);
            expectEquals(engineOf(*synth).effectRoutes[static_cast<std::size_t>(index)].amount, 0.0f, "bypassed: nothing to the engine");
            expect(plainOf(*synth, pv::effectRouteParameterId(pv::Part::a, index + 1, "bypass")) >= 0.5f, "its host parameter on");
            expect(synth->undo());
            expectWithinAbsoluteError(engineOf(*synth).effectRoutes[static_cast<std::size_t>(index)].amount, amount, 1.0e-6f, "back");
        }
        else
            logMessage("Supersaw has no effect route of layer A with an amount: the route's part not run");
    }

    PICK_TEST_APART void bypassSavedAndCopied()
    {
        beginTest("Bypass saved with the state and loaded again; Copy with modulation carries it");
        coolsynth::ui::clip::keepInProgramForTesting();
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& routings = synth->getModRoutings();
        // a routing of a playing source on A's P2, bypassed
        int made = -1;
        for (const auto source : { sv3::ModSource::wheel, sv3::ModSource::aftertouch, sv3::ModSource::key })
            if (made < 0)
                made = routings.add(0, static_cast<int>(source), "pA.p2.p2", 0.3f);
        expect(made >= 0, "a routing on A's P2");
        coolsynth::ui::RoutingRow row {};
        for (const auto& r : routings.rows())
            if (r.kind == RowKind::matrix && r.layer == 0 && r.index == made)
                row = r;
        routings.setBypass(row, true);
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        auto again = std::make_unique<SynthAudioProcessor>();
        again->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        bool kept = false;
        for (const auto& r : again->getModRoutings().rows())
            kept = kept || (r.kind == RowKind::matrix && r.layer == 0 && r.index == made && r.bypassed);
        expect(kept, "saved and loaded bypassed");
        int othersBypassed = 0;
        for (const auto& r : again->getModRoutings().rows())
            othersBypassed += r.bypassed && ! (r.kind == RowKind::matrix && r.layer == 0 && r.index == made) ? 1 : 0;
        expectEquals(othersBypassed, 0, "and no other");

        namespace clip = coolsynth::ui::clip;
        const auto a = clip::Spot::ofCard("P2", 0), b = clip::Spot::ofCard("P2", 1);
        expect(a.has_value() && b.has_value());
        if (! a.has_value() || ! b.has_value())
            return;
        const auto text = clip::copy(*synth, *a, true);
        expect(text.contains("bypass=\"1\""), "the copy says it");
        juce::String said;
        expect(clip::paste(*synth, text, *b, said), said);
        const auto target = row.targetId.replace("pA.", "pB.");
        bool pasted = false;
        for (const auto& r : routings.rows())
            if (r.layer == 1 && r.targetId == target && r.source == row.source)
                pasted = r.bypassed;
        expect(pasted, "pasted into B's P2 bypassed: " + said);
    }

    PICK_TEST_APART void oldFilesNotBypassed()
    {
        beginTest("0.9.0's files load with every routing on, the engine's amounts as their settings (sound as before); the formats' versions");
        expectEquals(coolsynth::presets::patchFormatVersion, 33, "a saved sound's format: 33 (0.35.0: the four-band EQ; 0.34.0: one volume per layer; 0.33.0: the arp's step lanes), with a routing's bypass, a Sample by name, EG Target and Wheel (D582), Accent and Slide (D588), EG int's pitch curve (D596)");
        const auto folder = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0");
        const auto check = [this](SynthAudioProcessor& synth, const juce::String& what)
        {
            int routings = 0;
            for (const auto& r : synth.getModRoutings().rows())
            {
                ++routings;
                expect(! r.bypassed, what + ": " + r.targetName + " not bypassed");
            }
            expect(routings > 0, what + ": routings");
            for (const auto part : { pv::Part::a, pv::Part::b })
            {
                const auto pointers = pv::bindPartPointers(synth.getValueTreeState(), part);
                sv3::PartSettings settings;
                pv::readPartSettings(pointers, settings);
                int nonZero = 0;
                for (int i = 1; i <= 24; ++i)
                {
                    nonZero += plainOf(synth, pv::matrixParameterId(part, i, "amount")) != 0.0f ? 1 : 0;
                    expectEquals(plainOf(synth, pv::matrixParameterId(part, i, "bypass")), 0.0f, what + ": row " + juce::String(i) + " on");
                }
                expectEquals(settings.voice.matrix.count, nonZero, what + ": the engine has every row with an amount");
                for (std::size_t i = 0; i < settings.effectRoutes.size(); ++i)
                    expectWithinAbsoluteError(settings.effectRoutes[i].amount, plainOf(synth, pv::effectRouteParameterId(part, static_cast<int>(i) + 1, "amount")), 1.0e-6f,
                                              what + ": effect route " + juce::String(static_cast<int>(i) + 1) + " as its setting");
            }
        };
        for (const char* file : { "kalimba-conservatory.xml", "kalimba-greenhouse.xml", "reese-glass-bell-edited.xml" })
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            const auto xml = juce::parseXML(folder.getChildFile(file));
            expect(xml != nullptr, file);
            if (xml == nullptr)
                continue;
            juce::MemoryBlock block;
            juce::AudioProcessor::copyXmlToBinary(*xml, block);
            synth->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
            check(*synth, file);
        }
        auto synth = std::make_unique<SynthAudioProcessor>();
        expect(synth->loadMySound(folder.getChildFile("piano-with-a-file.cspatch")), "the saved sound loads");
        check(*synth, "piano-with-a-file.cspatch");
    }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        twoRoutingsOfOnePair();
        addAndFull();
        madeByADrag();
        bypassMovesNothing();
        bypassSavedAndCopied();
        oldFilesNotBypassed();
    }
};

static MatrixPickTests matrixPickTests;
