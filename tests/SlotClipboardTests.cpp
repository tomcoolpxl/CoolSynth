// Copy, Paste, Swap, Reset and Clear of a slot, a modulator and a layer (WP11 bundle 2, SlotClipboard.h), with no window:
// the clipboard's text, what fits where, each change one undo step, modulations brought and following their slot,
// a copy pasted into another CoolSynth.

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/SettingMenu.h"
#include "interface/SlotClipboard.h"
#include "presets/SampleKeys.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
    namespace clip = coolsynth::ui::clip;
    namespace pv = coolsynth::parameters::v3;
    using Spot = clip::Spot;
    using Kind = Spot::Kind;

    int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    juce::RangedAudioParameter& param(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        jassert(p != nullptr);
        return *p;
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto& p = param(synth, id);
        return p.convertFrom0to1(p.getValue());
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float value)
    {
        auto& p = param(synth, id);
        p.setValueNotifyingHost(p.convertTo0to1(value));
    }

    juce::String typeName(SynthAudioProcessor& synth, const Spot& s)
    {
        auto* t = dynamic_cast<juce::AudioParameterChoice*>(&param(synth, s.prefix() + ".type"));
        return t != nullptr ? t->getCurrentChoiceName() : juce::String();
    }

    void setType(SynthAudioProcessor& synth, const Spot& s, const juce::String& name)
    {
        auto* t = dynamic_cast<juce::AudioParameterChoice*>(&param(synth, s.prefix() + ".type"));
        jassert(t != nullptr && t->choices.contains(name));
        t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(t->choices.indexOf(name))));
    }

    /** The matrix rows of a layer that end in `destination` ("P2 Param 1"), as "source amount". */
    juce::StringArray matrixRowsTo(SynthAudioProcessor& synth, int layer, const juce::String& destination)
    {
        juce::StringArray out;
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        const int dst = pv::modDestinationCodes().indexOf(destination); // the code (0.31.0: the choice reads the panel's words)
        for (int i = 1; i <= coolsynth::synth::v3::matrixSlotCount; ++i)
            if (juce::roundToInt(plainOf(synth, pv::matrixParameterId(part, i, "dst"))) == dst)
                out.add(juce::String(juce::roundToInt(plainOf(synth, pv::matrixParameterId(part, i, "src")))) + " "
                        + juce::String(plainOf(synth, pv::matrixParameterId(part, i, "amount")), 2));
        return out;
    }

    /** Writes a matrix row into the layer's first free row; inside one undo step. */
    void addRow(SynthAudioProcessor& synth, int layer, int source, const juce::String& destination, float amount)
    {
        const auto part = layer == 1 ? pv::Part::b : pv::Part::a;
        for (int i = 1; i <= coolsynth::synth::v3::matrixSlotCount; ++i)
            if (juce::roundToInt(plainOf(synth, pv::matrixParameterId(part, i, "src"))) == 0
                && juce::roundToInt(plainOf(synth, pv::matrixParameterId(part, i, "dst"))) == 0)
            {
                synth.performUndoableEdit("Add modulation", [&]
                {
                    setPlain(synth, pv::matrixParameterId(part, i, "src"), static_cast<float>(source));
                    setPlain(synth, pv::matrixParameterId(part, i, "dst"), static_cast<float>(pv::modDestinationCodes().indexOf(destination)));
                    setPlain(synth, pv::matrixParameterId(part, i, "amount"), amount);
                });
                return;
            }
    }
}

class SlotClipboardTests final : public juce::UnitTest
{
public:
    SlotClipboardTests() : juce::UnitTest("Slot clipboard", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        clip::keepInProgramForTesting();
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        const Spot aP2 { Kind::filter, 0, 2 }, bP1 { Kind::filter, 1, 1 }, bP3 { Kind::filter, 1, 3 }, aG1 { Kind::source, 0, 1 };

        beginTest("A slot's names, its partners for a swap (D448: the same kind in both layers)");
        expectEquals(aP2.prefix(), juce::String("pA.p2"));
        expectEquals(aP2.label(), juce::String(juce::CharPointer_UTF8("A \xc2\xb7 P2")));
        expectEquals(Spot { Kind::master, 1, 2 }.prefix(), juce::String("f2"));
        expectEquals(Spot { Kind::master, 1, 2 }.label(), juce::String(juce::CharPointer_UTF8("Master \xc2\xb7 F2")));
        expectEquals(Spot { Kind::globalLfo, 1, 2 }.prefix(), juce::String("pB.glfo2"));
        expect(Spot::ofCard("P2", 0) == aP2 && ! Spot::ofCard("AMP", 0).has_value());
        expect(Spot::ofSource("lfo1", 1).has_value() && Spot::ofSource("lfo1", 1)->prefix() == "pB.lfo1" && ! Spot::ofSource("velocity", 0).has_value());
        expectEquals(static_cast<int>(clip::swapPartners(aP2).size()), 5, "A.P1, A.P3, B.P1 to B.P3");
        expectEquals(static_cast<int>(clip::swapPartners(Spot { Kind::insert, 0, 1 }).size()), 17, "the layers' other inserts and the master's six");
        expectEquals(static_cast<int>(clip::swapPartners(Spot { Kind::master, 0, 3 }).size()), 17, "the layers' twelve inserts and the master's other five");
        expect(clip::swapPartners(Spot { Kind::lfo, 0, 1 }).empty(), "a modulator does not swap");

        beginTest("Copy with modulation: the slot as text, its type by name, the rows that end in it; it fits a slot of its kind only");
        setType(*synth, aP2, "Ladder");
        setPlain(*synth, "pA.p2.p1", 0.37f);
        addRow(*synth, 0, 3, "P2 Param 1", 0.4f);
        const auto aRows = matrixRowsTo(*synth, 0, "P2 Param 1"); // the sound's own (Supersaw has one) and this one
        expect(aRows.contains("3 0.40"), aRows.joinIntoString(", "));
        const auto copied = clip::copy(*synth, aP2, true);
        expect(copied.contains("what=\"filter or shaper\"") && copied.contains("type=\"Ladder\""), copied.substring(0, 200));
        int routes = 0;
        for (int at = copied.indexOf("<ROUTE"); at >= 0; at = copied.indexOf(at + 1, "<ROUTE"))
            ++routes;
        expectEquals(routes, aRows.size(), "each routing that ends in it");
        expect(! clip::copy(*synth, aP2, false).contains("<ROUTE"), "Copy alone brings none");
        expectEquals(clip::familyOf(copied), juce::String("filter or shaper"));
        expect(clip::fits(*synth, copied, bP1) && ! clip::fits(*synth, copied, aG1) && ! clip::fits(*synth, copied, Spot { Kind::insert, 0, 1 }));
        expect(clip::familyOf("hello").isEmpty() && ! clip::fits(*synth, "hello", bP1), "no CoolSynth copy");
        expect(! clip::fits(*synth, copied.replace("version=\"", "version=\"9"), bP1), "another version's copy is refused (D375)");

        beginTest("Paste into the other layer: type, values and the routing there, one undo step");
        const int stepsBefore = synth->canUndo() ? 1 : 0;
        juce::ignoreUnused(stepsBefore);
        juce::String said;
        expect(clip::paste(*synth, copied, bP1, said), said);
        // 0.11.0 (WP34 bundle 3): by the slots' names; B.P1 was empty, "Filter 1"
        expectEquals(said, juce::String(juce::CharPointer_UTF8("Pasted A \xc2\xb7 Ladder into B \xc2\xb7 Filter 1")));
        expectEquals(typeName(*synth, bP1), juce::String("Ladder"));
        expectWithinAbsoluteError(plainOf(*synth, "pB.p1.p1"), 0.37f, 1.0e-4f);
        expectEquals(matrixRowsTo(*synth, 1, "P1 Param 1").joinIntoString(", "), aRows.joinIntoString(", "), "the routings, in layer B's matrix");
        expect(synth->undo(), "one step");
        expect(typeName(*synth, bP1) != "Ladder" || plainOf(*synth, "pB.p1.p1") != 0.37f, "undone");
        expect(matrixRowsTo(*synth, 1, "P1 Param 1").isEmpty(), "the routing undone with it");
        expect(! clip::paste(*synth, copied, aG1, said) && said.contains("a filter or shaper, not a source"), said);

        beginTest("A copy pastes into another CoolSynth (D235)");
        {
            auto other = std::make_unique<SynthAudioProcessor>();
            other->setCurrentProgram(presetIndex("Supersaw"));
            expect(clip::paste(*other, copied, bP3, said), said);
            expectEquals(typeName(*other, bP3), juce::String("Ladder"));
            expectWithinAbsoluteError(plainOf(*other, "pB.p3.p1"), 0.37f, 1.0e-4f);
            expectEquals(matrixRowsTo(*other, 1, "P3 Param 1").size(), aRows.size());
        }

        beginTest("Swap: types, values and routings follow their slot, across the layers, one undo step");
        setType(*synth, bP3, "SVF");
        setPlain(*synth, "pB.p3.p1", 0.81f);
        expect(clip::swap(*synth, aP2, bP3, said), said);
        expect(said.startsWith("Swapped"), said);
        expectEquals(typeName(*synth, aP2), juce::String("SVF"));
        expectEquals(typeName(*synth, bP3), juce::String("Ladder"));
        expectWithinAbsoluteError(plainOf(*synth, "pA.p2.p1"), 0.81f, 1.0e-4f);
        expectWithinAbsoluteError(plainOf(*synth, "pB.p3.p1"), 0.37f, 1.0e-4f);
        expect(matrixRowsTo(*synth, 0, "P2 Param 1").isEmpty(), "the routing left A.P2");
        expectEquals(matrixRowsTo(*synth, 1, "P3 Param 1").joinIntoString(", "), aRows.joinIntoString(", "), "and followed Ladder to B.P3");
        expect(synth->undo());
        expectEquals(typeName(*synth, aP2), juce::String("Ladder"), "one step back");
        expectEquals(matrixRowsTo(*synth, 0, "P2 Param 1").size(), aRows.size());
        expect(! clip::swap(*synth, aP2, aG1, said), "not across kinds");

        beginTest("Reset: the type's defaults, the type kept; Clear: the slot Off; each one step");
        clip::reset(*synth, aP2);
        expectEquals(typeName(*synth, aP2), juce::String("Ladder"));
        if (auto* p1 = dynamic_cast<pv::GenericSlotParameter*>(&param(*synth, "pA.p2.p1")))
            expectWithinAbsoluteError(static_cast<juce::RangedAudioParameter*>(p1)->getValue(), p1->currentTypeDefault(), 1.0e-5f, "Ladder's own start");
        expect(synth->undo());
        expectWithinAbsoluteError(plainOf(*synth, "pA.p2.p1"), 0.37f, 1.0e-4f, "Reset undone");
        clip::clear(*synth, aP2);
        expectEquals(typeName(*synth, aP2), juce::String("Off"));
        expect(synth->undo() && typeName(*synth, aP2) == "Ladder", "Clear undone");

        beginTest("A modulator: Copy, Paste into another of its kind, Reset; not into another kind");
        const Spot aLfo1 { Kind::lfo, 0, 1 }, bLfo2 { Kind::lfo, 1, 2 }, bGlfo1 { Kind::globalLfo, 1, 1 }, aEnv2 { Kind::envelope, 0, 2 };
        setPlain(*synth, pv::lfoParameterId(pv::Part::a, "lfo1", "rate"), 3.25f);
        const auto lfo = clip::copy(*synth, aLfo1, true);
        expect(! lfo.contains("<ROUTE"), "a modulator's copy has no routings");
        expect(clip::fits(*synth, lfo, bLfo2) && clip::fits(*synth, lfo, bGlfo1) && ! clip::fits(*synth, lfo, aEnv2), "LFOs with LFOs");
        expect(clip::paste(*synth, lfo, bLfo2, said), said);
        expectWithinAbsoluteError(plainOf(*synth, pv::lfoParameterId(pv::Part::b, "lfo2", "rate")), 3.25f, 1.0e-3f);
        clip::reset(*synth, aLfo1);
        auto& rate = param(*synth, pv::lfoParameterId(pv::Part::a, "lfo1", "rate"));
        expectWithinAbsoluteError(rate.getValue(), rate.getDefaultValue(), 1.0e-5f, "Reset: its defaults");

        beginTest("Copy layer and Paste into layer B: every setting, the layer's name, one undo step");
        const auto layerText = clip::copyLayer(*synth, 0);
        expectEquals(clip::familyOf(layerText), juce::String("layer"));
        expect(! clip::fits(*synth, layerText, bP1), "a layer does not paste into a slot");
        expect(clip::pasteLayer(*synth, layerText, 1, said), said);
        expectEquals(typeName(*synth, Spot { Kind::source, 1, 1 }), typeName(*synth, aG1));
        expectEquals(typeName(*synth, bP1), typeName(*synth, Spot { Kind::filter, 0, 1 }));
        expectWithinAbsoluteError(plainOf(*synth, "pB.mix.level"), plainOf(*synth, "pA.mix.level"), 1.0e-4f);
        expectEquals(synth->layerSound(1).name, synth->layerSound(0).name, "the tab names the pasted sound");
        expect(synth->undo(), "one step");
        expect(! clip::pasteLayer(*synth, copied, 1, said) && said.contains("no layer"), said);

        beginTest("An effect pastes between a layer's slot and the master's where the type fits");
        const Spot aI1 { Kind::insert, 0, 1 }, f1 { Kind::master, 0, 1 };
        auto* insertTypes = dynamic_cast<juce::AudioParameterChoice*>(&param(*synth, aI1.prefix() + ".type"));
        auto* masterTypes = dynamic_cast<juce::AudioParameterChoice*>(&param(*synth, f1.prefix() + ".type"));
        juce::String common;
        for (int i = 1; insertTypes != nullptr && masterTypes != nullptr && i < insertTypes->choices.size() && common.isEmpty(); ++i)
            if (masterTypes->choices.contains(insertTypes->choices[i]))
                common = insertTypes->choices[i];
        expect(common.isNotEmpty(), "a type both take");
        if (common.isNotEmpty())
        {
            setType(*synth, aI1, common);
            expect(clip::paste(*synth, clip::copy(*synth, aI1, false), f1, said), said);
            expectEquals(typeName(*synth, f1), common);
        }

        beginTest("0.9.6 (TODO 62): a Sample slot's copy carries its instrument by name: pasted after an instrument came mid-list, the same instrument");
        {
            namespace keys = coolsynth::presets::sampleKeys;
            const auto list = keys::listNow();
            expect(list.size() > 4, "the instruments' list");
            const Spot aG2 { Kind::source, 0, 2 }, bG2 { Kind::source, 1, 2 };
            setType(*synth, aG2, "Sample");
            const juce::String wanted = list[list.size() - 2];
            if (auto* first = synth->getValueTreeState().getParameter(aG2.prefix() + ".p1"))
                first->setValueNotifyingHost(keys::fractionOf(wanted).value_or(0.0f));
            const auto copiedSample = clip::copy(*synth, aG2, false);
            expect(copiedSample.contains("sample=\"" + wanted + "\""), copiedSample.substring(0, 300));
            const auto layerCopy = clip::copyLayer(*synth, 0);
            // a later list: an instrument added near the start moves every fraction after it
            auto later = list;
            later.insert(1, "A New Instrument");
            keys::useListForTesting(later);
            setType(*synth, bG2, "Sample");
            expect(clip::paste(*synth, copiedSample, bG2, said), said);
            if (auto* first = synth->getValueTreeState().getParameter(bG2.prefix() + ".p1"))
                expectEquals(keys::nameAt(first->getValue()), wanted, "the same instrument by name");
            expect(clip::pasteLayer(*synth, layerCopy, 1, said), said);
            if (auto* first = synth->getValueTreeState().getParameter(bG2.prefix() + ".p1"))
                expectEquals(keys::nameAt(first->getValue()), wanted, "a layer's paste the same");
            keys::useListForTesting(std::nullopt);
        }
    }
};

static SlotClipboardTests slotClipboardTests;

class LockThroughSoundChangesTests final : public juce::UnitTest
{
public:
    LockThroughSoundChangesTests() : juce::UnitTest("Lock through sound changes", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        const int start = presetIndex("Supersaw");
        synth->setCurrentProgram(start);
        const Spot aP1 { Kind::filter, 0, 1 };
        const auto startType = typeName(*synth, aP1);
        // two other sounds: one whose P1 is the same type as Supersaw's, one whose is another
        int sameType = -1, otherType = -1;
        {
            auto scratch = std::make_unique<SynthAudioProcessor>();
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && (sameType < 0 || otherType < 0); ++i)
                if (i != start)
                {
                    scratch->setCurrentProgram(i);
                    const auto t = typeName(*scratch, aP1);
                    if (t == startType && sameType < 0 && plainOf(*scratch, "pA.p1.p1") != 0.123f)
                        sameType = i;
                    else if (t != startType && t != "Off" && otherType < 0)
                        otherType = i;
                }
        }
        beginTest("A locked setting keeps its value through a whole load and a load into its layer; the rest load");
        expect(sameType >= 0 && otherType >= 0, "two sounds to load");
        setPlain(*synth, "macro1", 0.77f);
        setPlain(*synth, "pA.p1.p1", 0.123f);
        synth->setLocked("macro1", true);
        synth->setLocked("pA.p1.p1", true);
        expect(synth->isLocked("macro1") && synth->isLocked("pA.p1.p1") && ! synth->isLocked("macro2"));
        expectEquals(synth->lockedSettings().joinIntoString(" "), juce::String("macro1 pA.p1.p1"));
        synth->setCurrentProgram(sameType); // the DAW's program, load_preset
        expectWithinAbsoluteError(plainOf(*synth, "macro1"), 0.77f, 1.0e-4f, "the macro kept");
        expectWithinAbsoluteError(plainOf(*synth, "pA.p1.p1"), 0.123f, 1.0e-4f, "P1's setting kept: the same type");
        synth->loadSoundIntoLayer(otherType, 0); // the list and the browser, into the layer
        expectWithinAbsoluteError(plainOf(*synth, "macro1"), 0.77f, 1.0e-4f, "the macro kept through a load into the layer");
        expect(std::abs(plainOf(*synth, "pA.p1.p1") - 0.123f) > 1.0e-4f || typeName(*synth, aP1) == startType,
               "another type in P1: its first setting is another thing, not kept");
        // the lock waits for its type (WP15 E7): no padlock on the other type's setting, the lock kept for the Ladder's return
        expect(typeName(*synth, aP1) == startType ? synth->isLocked("pA.p1.p1") : synth->lockedOnType("pA.p1.p1") == startType,
               "the lock stays for when the type comes back");
        expect(synth->undo(), "the load is one undo step");
        expectWithinAbsoluteError(plainOf(*synth, "macro1"), 0.77f, 1.0e-4f);

        beginTest("Locks are kept with the project, read back; a state without them has none");
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        {
            auto again = std::make_unique<SynthAudioProcessor>();
            again->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expectEquals(again->lockedSettings().joinIntoString(" "), juce::String("macro1 pA.p1.p1"), "read back");
            again->setLocked("macro1", false);
            again->setLocked("pA.p1.p1", false);
            juce::MemoryBlock none;
            again->getStateInformation(none);
            expect(! none.toString().contains("locks="), "no locks: not written");
            synth->setStateInformation(none.getData(), static_cast<int>(none.getSize()));
            expect(synth->lockedSettings().isEmpty(), "a state without locks has none");
            synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expect(synth->isLocked("macro1"), "and its own back");
        }

        beginTest("Lock Arp and Hold, on the menus of both and no other: one step locks the two, the next unlocks them (D719)");
        {
            namespace sm = coolsynth::ui::settingMenu;
            for (const auto* id : { "arpEnabled", "arpLatch" })
                synth->setLocked(id, false);
            const auto others = synth->lockedSettings();
            juce::String said;
            const auto menuOf = [&](const juce::String& id)
            {
                sm::Opener opener;
                opener.parameter = &param(*synth, id);
                opener.head = opener.label = opener.parameter->getName(64);
                opener.notice = [&](const juce::String& words, int) { said = words; };
                return sm::build(*synth, opener);
            };
            const auto wordsOf = [&](const juce::String& id) -> juce::String
            {
                const auto built = menuOf(id);
                for (const auto& column : built.spec.columns)
                    for (std::size_t i = 0; i < column.items.size(); ++i)
                        if (column.items[i].id == sm::Row::lockArpHold)
                            return i > 0 && column.items[i - 1].id == sm::Row::lock ? column.items[i].text : juce::String("not under Lock");
                return {};
            };
            const auto locked = [&] { return synth->isLocked("arpEnabled") && synth->isLocked("arpLatch"); };
            for (const auto* id : { "arpEnabled", "arpLatch" })
            {
                expectEquals(wordsOf(id), juce::String("Lock Arp and Hold"));
                synth->setLocked("arpLatch", true);
                expectEquals(wordsOf(id), juce::String("Lock Arp and Hold"), "one of them locked");
                menuOf(id).picked(sm::Row::lockArpHold);
                expect(locked(), "both locked");
                expectEquals(said, juce::String("Arp and Hold: locked, they keep their values when a sound loads"));
                expectEquals(wordsOf(id), juce::String("Unlock Arp and Hold"));
                menuOf(id).picked(sm::Row::lockArpHold);
                expect(! synth->isLocked("arpEnabled") && ! synth->isLocked("arpLatch"), "both unlocked");
                expectEquals(said, juce::String("Arp and Hold: unlocked"));
            }
            expect(synth->lockedSettings() == others, "no other lock touched");
            for (const auto* id : { "arpOctaveRange", "macro1", "pA.g1.level" })
                expectEquals(wordsOf(id), juce::String(), id);
        }

        beginTest("Reset lets go of every lock");
        synth->resetSound();
        expect(synth->lockedSettings().isEmpty(), "Reset: none locked");
    }
};

static LockThroughSoundChangesTests lockThroughSoundChangesTests;
