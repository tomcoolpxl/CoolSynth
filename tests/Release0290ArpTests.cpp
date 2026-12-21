// 0.29.0: the arp and the chord, one of each for the sound. A layer's Arp switch said whether the sound's arp plays it
// (0.31.0: one choice of Layers, A, B or A+B, in its place, D640); Div in a new order with triplets and dotted values; Offset in place of Rotation; a note loop
// beside the trigger loop; Custom 1 to 3 in place of Learned, Learn writing into the custom chord chosen. Ratchet,
// Accent, New patterns and a layer's own arp and chord are gone. The checks: an older project or saved sound converts;
// sounds without the arp play bit for bit; the per-layer switch; Learn and its undo step; the bank words; when a knob
// rests; the host's list. Processors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/ArpChoices.h"
#include "synth/v3/ChordMemory.h"

#if JUCE_MSVC
 #define R290A_TEST_APART __declspec(noinline)
#else
 #define R290A_TEST_APART
#endif

namespace
{
namespace r290a
{
    namespace ids = coolsynth::parameters::ids;
    namespace pv3 = coolsynth::parameters::v3;
    namespace chordType = coolsynth::synth::v3::chordType;

    constexpr double kRate = 48000.0;
    constexpr int kBlock = 256;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id) { return synth.getValueTreeState().getParameter(id); }

    void setText(SynthAudioProcessor& synth, const juce::String& id, const juce::String& text)
    {
        if (auto* p = parameterOf(synth, id))
            p->setValueNotifyingHost(p->getValueForText(text));
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float units)
    {
        if (auto* p = parameterOf(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(units));
    }

    juce::String textOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->getCurrentValueAsText() : juce::String("(none)");
    }

    int plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* value = synth.getValueTreeState().getRawParameterValue(id);
        return value != nullptr ? juce::roundToInt(value->load()) : -1000;
    }

    std::unique_ptr<SynthAudioProcessor> prepared()
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setNonRealtime(true);
        synth->ignoreLoadForTesting(true);
        synth->setPlayConfigDetails(0, 2, kRate, kBlock);
        synth->prepareToPlay(kRate, kBlock);
        return synth;
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    /** The settings 0.29.0 added and the ones after it (0.31.0's Layers and Chord On), as an older version's state does
        not have them. */
    juce::StringArray addedIn0290()
    {
        juce::StringArray added { ids::arpOffset, ids::arpNoteSteps, ids::arpNotePulses, ids::arpLayers, pv3::soundChordParameterId("on") };
        for (int custom = 2; custom <= 3; ++custom)
            for (int note = 1; note <= 5; ++note)
                added.add(pv3::soundChordParameterId(pv3::customChordNoteField(custom, note)));
        return added;
    }

    void removeParams(juce::XmlElement& parameters, const juce::StringArray& gone)
    {
        std::vector<juce::XmlElement*> found;
        for (auto* child : parameters.getChildWithTagNameIterator("PARAM"))
            if (gone.contains(child->getStringAttribute("id")))
                found.push_back(child);
        for (auto* f : found)
            parameters.removeChildElement(f, true);
    }

    /** Sets a PARAM's saved (plain) value, adding the PARAM when the state has none of that ID. */
    void setParam(juce::XmlElement& parameters, const juce::String& id, double value)
    {
        for (auto* child : parameters.getChildWithTagNameIterator("PARAM"))
            if (child->getStringAttribute("id") == id)
            {
                child->setAttribute("value", value);
                return;
            }
        auto* added = parameters.createNewChildElement("PARAM");
        added->setAttribute("id", id);
        added->setAttribute("value", value);
    }

    /** The settings of a project saved by 0.28.0 with the arp on, Euclid 3 of 7 rotated by `rotation`. */
    void asOldArp(juce::XmlElement& parameters, int rotation)
    {
        removeParams(parameters, addedIn0290());
        setParam(parameters, ids::arpEnabled, 1.0);
        setParam(parameters, ids::arpRateDivision, 4.0); // 0.28.0's fifth Rate: 1/16T
        setParam(parameters, ids::arpRhythm, 1.0);
        setParam(parameters, ids::arpEuclideanSteps, 7.0);
        setParam(parameters, ids::arpEuclideanPulses, 3.0);
        setParam(parameters, "arpEuclideanRotation", static_cast<double>(rotation));
        setParam(parameters, "arpRatchetCount", 2.0);
        setParam(parameters, "pA.ownArp", 1.0);
        setParam(parameters, "pA.arpEnabled", 1.0);
        setParam(parameters, "pA.chord.type", 4.0);
    }

    std::vector<float> play(SynthAudioProcessor& synth, double seconds)
    {
        std::vector<float> out;
        juce::AudioBuffer<float> buffer(2, kBlock);
        juce::MidiBuffer midi;
        const int blocks = static_cast<int>(seconds * kRate / kBlock);
        const int release = static_cast<int>(0.75 * kRate / kBlock);
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            if (b == 1)
                for (const int n : { 48, 55, 60, 63 })
                    midi.addEvent(juce::MidiMessage::noteOn(1, n, static_cast<juce::uint8>(100)), 17);
            if (b == release)
                for (const int n : { 48, 55, 60, 63 })
                    midi.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            buffer.clear();
            synth.processBlock(buffer, midi);
            for (int i = 0; i < kBlock; ++i)
            {
                out.push_back(buffer.getSample(0, i));
                out.push_back(buffer.getSample(1, i));
            }
        }
        return out;
    }

    double rmsDb(const std::vector<float>& x)
    {
        double sum = 0.0;
        for (const float v : x)
            sum += static_cast<double>(v) * v;
        return 10.0 * std::log10(sum / static_cast<double>(std::max<std::size_t>(1, x.size())) + 1.0e-20);
    }

    juce::String entryText(const coolsynth::presets::BankPreset& preset, const juce::String& id)
    {
        juce::String found = "<none>";
        for (const auto& e : preset.entries)
            if (e.parameterId == id)
                found = e.text;
        return found;
    }
}
}

namespace ids = coolsynth::parameters::ids;
namespace pv3 = coolsynth::parameters::v3;
namespace chordType = coolsynth::synth::v3::chordType;

// ---- An older project or saved sound converts --------------------------------------------------------------------

class Arp0290ConversionTests final : public juce::UnitTest
{
public:
    Arp0290ConversionTests() : juce::UnitTest("0.29.0 arp: an older project and saved sound convert", "Plugin") {}

    void runTest() override
    {
        oldState();
        rotationPastHalf();
        learnedIsCustom1();
        oldSavedSound();
    }

private:
    void expectConverted(SynthAudioProcessor& synth, int offset, const juce::String& what)
    {
        expectEquals(textOf(synth, ids::arpRateDivision), juce::String("1/16T"), what + ": Rate 1/16T is Div 1/16T");
        expectEquals(plainOf(synth, ids::arpRateDivision), static_cast<int>(coolsynth::parameters::ArpRateChoice::sixteenthTriplet));
        expectEquals(plainOf(synth, ids::arpOffset), offset, what + ": Rotation as Offset");
        expectEquals(plainOf(synth, ids::arpEuclideanSteps), 7);
        expectEquals(plainOf(synth, ids::arpEuclideanPulses), 3);
        expectEquals(plainOf(synth, ids::arpNoteSteps), 7, what + ": the note loop is the trigger loop");
        expectEquals(plainOf(synth, ids::arpNotePulses), 3);
        expectEquals(textOf(synth, ids::arpEnabled), juce::String("On"));
        expectEquals(textOf(synth, ids::arpLayers), juce::String("A+B"), what + ": the arp on both layers (0.31.0's Layers)");
    }

    juce::MemoryBlock oldProject(int rotation, int chordTypeSaved)
    {
        auto maker = std::make_unique<SynthAudioProcessor>();
        maker->setCurrentProgram(juce::jmax(0, r290a::soundNamed("Moog Bass")));
        auto block = r290a::stateOf(*maker);
        auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        expect(root != nullptr);
        if (root == nullptr)
            return block;
        root->setAttribute("formatVersion", 29);
        if (auto* parameters = root->getChildByName(maker->getParameterStateTypeName()))
        {
            r290a::asOldArp(*parameters, rotation);
            if (chordTypeSaved >= 0)
            {
                r290a::setParam(*parameters, "chord.type", static_cast<double>(chordTypeSaved));
                r290a::setParam(*parameters, "chord.n1", 4.0);
                r290a::setParam(*parameters, "chord.n2", 7.0);
                r290a::setParam(*parameters, "chord.n3", 11.0);
            }
        }
        else
            expect(false, "the parameters in the state");
        block.reset();
        juce::AudioProcessor::copyXmlToBinary(*root, block);
        return block;
    }

    R290A_TEST_APART void oldState()
    {
        beginTest("A project of version 29 (0.28.0) with Euclid, Rotation 3, Ratchet and layer A's own arp loads as 0.29.0 plays it");
        const auto old = oldProject(3, -1);
        auto synth = r290a::prepared();
        synth->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expectConverted(*synth, -3, "Rotation 3 of 7");
        expect(synth->getValueTreeState().getParameter("pA.ownArp") == nullptr && synth->getValueTreeState().getParameter("arpRatchetCount") == nullptr,
               "what was removed is not read");
        // it plays: the arp on a held chord, nothing broken
        const auto out = r290a::play(*synth, 1.0);
        bool finite = true;
        for (const float v : out)
            finite = finite && std::isfinite(v);
        expect(finite, "finite samples");
        logMessage("the converted project at " + juce::String(r290a::rmsDb(out), 1) + " dB");
        expect(r290a::rmsDb(out) > -80.0, "it sounds");
    }

    R290A_TEST_APART void rotationPastHalf()
    {
        beginTest("Rotation 10 of a 12-step loop is Offset +2");
        auto maker = std::make_unique<SynthAudioProcessor>();
        auto block = r290a::stateOf(*maker);
        auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        expect(root != nullptr);
        if (root == nullptr)
            return;
        root->setAttribute("formatVersion", 29);
        if (auto* parameters = root->getChildByName(maker->getParameterStateTypeName()))
        {
            r290a::asOldArp(*parameters, 10);
            r290a::setParam(*parameters, ids::arpEuclideanSteps, 12.0);
            r290a::setParam(*parameters, ids::arpEuclideanPulses, 5.0);
        }
        block.reset();
        juce::AudioProcessor::copyXmlToBinary(*root, block);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        expectEquals(r290a::plainOf(*synth, ids::arpOffset), 2, "12 - 10");
        expectEquals(r290a::plainOf(*synth, ids::arpNoteSteps), 12);
        expectEquals(r290a::plainOf(*synth, ids::arpNotePulses), 5);
    }

    R290A_TEST_APART void learnedIsCustom1()
    {
        beginTest("A Learned chord (type 13) loads as Custom 1 with its notes");
        const auto old = oldProject(0, 13);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expectEquals(r290a::plainOf(*synth, "chord.type"), chordType::custom1);
        expectEquals(r290a::textOf(*synth, "chord.type"), juce::String("Custom 1"));
        expectEquals(r290a::plainOf(*synth, "chord.n1"), 4);
        expectEquals(r290a::plainOf(*synth, "chord.n2"), 7);
        expectEquals(r290a::plainOf(*synth, "chord.n3"), 11);
        expectEquals(r290a::plainOf(*synth, "chord.c2.n1"), 0, "Custom 2 empty");
        expectEquals(r290a::plainOf(*synth, ids::arpOffset), 0, "Rotation 0: Offset 0");
    }

    R290A_TEST_APART void oldSavedSound()
    {
        beginTest("A saved sound of version 28 (0.28.0) converts as a project does");
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynthArp0290");
        folder.createDirectory();
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, r290a::soundNamed("Moog Bass")));
        auto stateXml = source->createParameterStateXml();
        expect(stateXml != nullptr);
        if (stateXml == nullptr)
            return;
        r290a::asOldArp(*stateXml, 3);
        auto patchXml = coolsynth::presets::createWrappedPatchXml(*stateXml, source->getParameterStateTypeName());
        patchXml->setAttribute("formatVersion", 28);
        patchXml->setAttribute("name", "Old Arp");
        const auto file = folder.getChildFile("old-arp.cspatch");
        expect(coolsynth::presets::writePatchFile(file, *patchXml).succeeded());
        auto target = r290a::prepared();
        expect(target->loadMySound(file), "a sound of 28 loads");
        expectConverted(*target, -3, "the saved sound");
        folder.deleteRecursively();
    }

    static juce::String textOf(SynthAudioProcessor& s, const juce::String& id) { return r290a::textOf(s, id); }
    static int plainOf(SynthAudioProcessor& s, const juce::String& id) { return r290a::plainOf(s, id); }
};

static Arp0290ConversionTests arp0290ConversionTests;

// ---- Sounds without the arp play bit for bit ---------------------------------------------------------------------

class Arp0290BitForBitTests final : public juce::UnitTest
{
public:
    Arp0290BitForBitTests() : juce::UnitTest("0.29.0 arp: sounds without the arp play bit for bit after the conversion", "Plugin") {}

    void runTest() override
    {
        // four rooms; the arp off (Chip Bounce says "arp = off", the others name no arp) and no chord line
        for (const char* sound : { "Chip Bounce", "Basic Saw", "Cassette Keys", "Coin Pulse" })
            oneSound(sound);
    }

private:
    R290A_TEST_APART void oneSound(const juce::String& sound)
    {
        beginTest("Saved as 0.28.0 would, " + sound + " plays sample for sample as the factory sound");
        const int program = r290a::soundNamed(sound);
        expect(program >= 0, sound);
        if (program < 0)
            return;
        juce::MemoryBlock saved;
        {
            auto maker = std::make_unique<SynthAudioProcessor>();
            maker->setCurrentProgram(program);
            expectEquals(r290a::textOf(*maker, ids::arpEnabled), juce::String("Off"), sound + ": the arp off");
            expectEquals(r290a::textOf(*maker, "chord.on"), juce::String("Off"), sound + ": no chord (0.31.0: the Chord's switch)");
            saved = r290a::stateOf(*maker);
        }
        auto root = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
        expect(root != nullptr);
        if (root == nullptr)
            return;
        auto now = r290a::prepared();
        root->setAttribute("formatVersion", 29);
        if (auto* parameters = root->getChildByName(now->getParameterStateTypeName()))
            r290a::removeParams(*parameters, r290a::addedIn0290());
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*root, old);

        now->setCurrentProgram(program);
        auto before = r290a::prepared();
        before->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        (void) now->loadSampledInstrumentsNow();
        (void) before->loadSampledInstrumentsNow();
        const auto a = r290a::play(*now, 1.25);
        const auto b = r290a::play(*before, 1.25);
        int differ = 0;
        for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
            differ += a[i] != b[i] ? 1 : 0;
        logMessage(sound + ": " + juce::String(r290a::rmsDb(a), 1) + " dB, " + juce::String(differ) + " samples differ");
        expect(a.size() == b.size());
        expect(r290a::rmsDb(a) > -70.0, "it sounds");
        expectEquals(differ, 0, "bit for bit");
    }
};

static Arp0290BitForBitTests arp0290BitForBitTests;

// ---- The per-layer switch ----------------------------------------------------------------------------------------

class Arp0290LayerSwitchTests final : public juce::UnitTest
{
public:
    Arp0290LayerSwitchTests() : juce::UnitTest("0.29.0 arp: the layers it plays (0.31.0: Layers A, B, A+B)", "Plugin") {}

    void runTest() override
    {
        switchPerLayer();
        playedThrough();
    }

private:
    R290A_TEST_APART void switchPerLayer()
    {
        beginTest("Arp on, Layers B: layer A plays its keys as held, layer B arpeggiates; A+B, both arpeggiate");
        auto synth = r290a::prepared();
        synth->setCurrentProgram(juce::jmax(0, r290a::soundNamed("Sea Pad"))); // two layers
        r290a::setText(*synth, ids::arpEnabled, "On");
        r290a::setText(*synth, ids::arpLayers, "B");
        r290a::setText(*synth, ids::arpRateDivision, "1/8D");
        r290a::setText(*synth, "chord.on", "On");
        r290a::setText(*synth, "chord.type", "Minor 7");
        {
            const auto& s = synth->engineSettingsForTesting();
            expect(! s.parts[0].arp.enabled, "layer A: no arp");
            expect(s.parts[1].arp.enabled, "layer B: the arp");
            expect(s.parts[1].arp.rate == coolsynth::parameters::ArpRateChoice::eighthDotted, "Div 1/8D");
            expectEquals(s.parts[0].chord.type, chordType::minor7, "both play the sound's chord");
            expectEquals(s.parts[1].chord.type, chordType::minor7);
            expect(s.parts[0].chord.enabled && s.parts[1].chord.enabled, "the Chord's switch on in both");
        }
        r290a::setText(*synth, ids::arpLayers, "A");
        {
            const auto& s = synth->engineSettingsForTesting();
            expect(s.parts[0].arp.enabled && ! s.parts[1].arp.enabled, "Layers A: A alone");
        }
        r290a::setText(*synth, ids::arpLayers, "A+B");
        {
            const auto& s = synth->engineSettingsForTesting();
            expect(s.parts[0].arp.enabled && s.parts[1].arp.enabled, "A+B: both arpeggiate");
        }
        r290a::setText(*synth, ids::arpEnabled, "Off");
        {
            const auto& s = synth->engineSettingsForTesting();
            expect(! s.parts[0].arp.enabled && ! s.parts[1].arp.enabled, "Arp off: neither, whatever Layers says");
        }
    }

    R290A_TEST_APART void playedThrough()
    {
        beginTest("A held chord with the arp on Layers B: layer A sounds at once, as with the arp off");
        // a one-layer sound: the arp on layer B alone plays nothing, the keys of A sound as held
        std::vector<float> renders[2];
        for (const bool arpOn : { false, true })
        {
            auto synth = r290a::prepared();
            synth->setCurrentProgram(juce::jmax(0, r290a::soundNamed("Basic Saw")));
            r290a::setText(*synth, ids::arpEnabled, arpOn ? "On" : "Off");
            r290a::setText(*synth, ids::arpLayers, "B");
            renders[arpOn ? 1 : 0] = r290a::play(*synth, 1.0);
        }
        int differ = 0;
        for (std::size_t i = 0; i < std::min(renders[0].size(), renders[1].size()); ++i)
            differ += renders[0][i] != renders[1][i] ? 1 : 0;
        logMessage("Layers B, the arp on against off: " + juce::String(differ) + " samples differ");
        expectEquals(differ, 0, "the arp plays nothing on a layer it does not play");
    }
};

static Arp0290LayerSwitchTests arp0290LayerSwitchTests;

// ---- Learn writes into the custom chord chosen -------------------------------------------------------------------

class Arp0290LearnTests final : public juce::UnitTest
{
public:
    Arp0290LearnTests() : juce::UnitTest("0.29.0 chord: Learn writes into Custom 1, 2 or 3", "Plugin") {}

    void runTest() override
    {
        learnIntoCustom2();
        learnOverBuiltIn();
    }

private:
    void block(SynthAudioProcessor& synth, juce::MidiBuffer midi)
    {
        juce::AudioBuffer<float> buffer(2, r290a::kBlock);
        buffer.clear();
        synth.processBlock(buffer, midi);
        synth.flushMappedControllerEventsSync();
    }

    R290A_TEST_APART void learnIntoCustom2()
    {
        beginTest("Chord Custom 2, Learn on, a held chord: Custom 2's notes, Learn off, still Custom 2; one undo takes it back");
        auto synth = r290a::prepared();
        r290a::setText(*synth, "chord.on", "On"); // 0.31.0: Learn listens with the Chord on
        r290a::setPlain(*synth, "chord.type", static_cast<float>(chordType::custom2));
        r290a::setPlain(*synth, "chord.learn", 1.0f);
        expectEquals(r290a::textOf(*synth, "chord.type"), juce::String("Custom 2"));
        juce::MidiBuffer down, up;
        for (const int n : { 62, 66, 69, 72 })
        {
            down.addEvent(juce::MidiMessage::noteOn(1, n, static_cast<juce::uint8>(100)), 5);
            up.addEvent(juce::MidiMessage::noteOff(1, n), 5);
        }
        block(*synth, down);
        block(*synth, up);
        block(*synth, {});
        expectEquals(r290a::plainOf(*synth, "chord.c2.n1"), 4);
        expectEquals(r290a::plainOf(*synth, "chord.c2.n2"), 7);
        expectEquals(r290a::plainOf(*synth, "chord.c2.n3"), 10);
        expectEquals(r290a::plainOf(*synth, "chord.c2.n4"), 0);
        expectEquals(r290a::plainOf(*synth, "chord.n1"), 0, "Custom 1 left alone");
        expectEquals(r290a::plainOf(*synth, "chord.c3.n1"), 0, "Custom 3 left alone");
        expectEquals(r290a::plainOf(*synth, "chord.learn"), 0, "Learn off");
        expectEquals(r290a::plainOf(*synth, "chord.type"), chordType::custom2, "still Custom 2");
        logMessage("the undo step: " + synth->getUndoLabel());
        expect(synth->getUndoLabel().contains("Custom 2"), synth->getUndoLabel());
        expect(synth->undo(), "one undo step");
        expectEquals(r290a::plainOf(*synth, "chord.c2.n1"), 0, "the notes back");
        expectEquals(r290a::plainOf(*synth, "chord.c2.n3"), 0);
        expectEquals(r290a::plainOf(*synth, "chord.learn"), 1, "and Learn on");
    }

    R290A_TEST_APART void learnOverBuiltIn()
    {
        beginTest("Chord Major with Learn on: Learn goes off, nothing is written");
        auto synth = r290a::prepared();
        r290a::setText(*synth, "chord.on", "On");
        r290a::setText(*synth, "chord.type", "Major");
        r290a::setPlain(*synth, "chord.learn", 1.0f);
        juce::MidiBuffer down;
        for (const int n : { 60, 63, 67 })
            down.addEvent(juce::MidiMessage::noteOn(1, n, static_cast<juce::uint8>(100)), 5);
        block(*synth, down);
        block(*synth, {});
        expectEquals(r290a::plainOf(*synth, "chord.learn"), 0, "Learn off");
        expectEquals(r290a::textOf(*synth, "chord.type"), juce::String("Major"), "the chord kept");
        for (int custom = 1; custom <= 3; ++custom)
            for (int note = 1; note <= 5; ++note)
            {
                const auto id = pv3::soundChordParameterId(pv3::customChordNoteField(custom, note));
                expectEquals(r290a::plainOf(*synth, id), 0, id + " untouched");
            }
    }
};

static Arp0290LearnTests arp0290LearnTests;

// ---- The bank words ----------------------------------------------------------------------------------------------

class Arp0290BankTests final : public juce::UnitTest
{
public:
    Arp0290BankTests() : juce::UnitTest("0.29.0 arp: the bank words", "Plugin") {}

    void runTest() override
    {
        words();
        wrongWords();
        malletClocks();
    }

private:
    R290A_TEST_APART void words()
    {
        beginTest("arp = ... offset, noteSteps, notePulses, hold, layers=b (0.31.0); chord = type=custom2 c2n1=... turns the Chord on");
        const auto parsed = coolsynth::presets::parseBankFile(
            "[Words]\nparts = stack\narp = on rate=1/16T pattern=up offset=-3 euclid=on steps=7 pulses=3 noteSteps=5 notePulses=2 hold=on layers=b\n"
            "chord = type=custom2 strum=20 n1=3 c2n1=4 c2n2=7 c3n5=12\n", "words.csbank");
        expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
        expectEquals(static_cast<int>(parsed.presets.size()), 1);
        if (parsed.presets.empty())
            return;
        const auto& p = parsed.presets.front();
        expectEquals(r290a::entryText(p, ids::arpEnabled), juce::String("on"));
        expectEquals(r290a::entryText(p, ids::arpRateDivision), juce::String("1/16T"));
        expectEquals(r290a::entryText(p, ids::arpOffset), juce::String("-3"));
        expectEquals(r290a::entryText(p, ids::arpRhythm), juce::String("on"));
        expectEquals(r290a::entryText(p, ids::arpEuclideanSteps), juce::String("7"));
        expectEquals(r290a::entryText(p, ids::arpEuclideanPulses), juce::String("3"));
        expectEquals(r290a::entryText(p, ids::arpNoteSteps), juce::String("5"));
        expectEquals(r290a::entryText(p, ids::arpNotePulses), juce::String("2"));
        expectEquals(r290a::entryText(p, ids::arpLatch), juce::String("on"), "hold is Arp Hold");
        expectEquals(r290a::entryText(p, ids::arpLayers), juce::String("b"), "layers=b: the arp's Layers");
        expectEquals(r290a::entryText(p, "chord.type"), juce::String("custom2"));
        expectEquals(r290a::entryText(p, "chord.on"), juce::String("on"), "a chord type turns the Chord on");
        const auto off = coolsynth::presets::parseBankFile("[Off]\nchord = type=off strum=10\n", "off.csbank");
        expect(off.errors.isEmpty() && ! off.presets.empty(), off.errors.joinIntoString("\n"));
        if (! off.presets.empty())
        {
            expectEquals(r290a::entryText(off.presets.front(), "chord.on"), juce::String("off"), "type=off: the Chord switch off");
            expectEquals(r290a::entryText(off.presets.front(), "chord.type"), juce::String("<none>"), "the type at its first choice");
        }
        expectEquals(r290a::entryText(p, "chord.strum"), juce::String("20"));
        expectEquals(r290a::entryText(p, "chord.n1"), juce::String("3"));
        expectEquals(r290a::entryText(p, "chord.c2.n1"), juce::String("4"));
        expectEquals(r290a::entryText(p, "chord.c2.n2"), juce::String("7"));
        expectEquals(r290a::entryText(p, "chord.c3.n5"), juce::String("12"));
    }

    R290A_TEST_APART void wrongWords()
    {
        beginTest("Words of what was removed are errors: a layer's chord, a layer's arp settings, ratchet, rotation, c4n1");
        const auto parsed = coolsynth::presets::parseBankFile(
            "[Wrong]\nparts = stack\na.chord = type=fifth\nb.arp = on\narp = on ratchet=2\narp = on rotation=1\nchord = c4n1=2\n",
            "wrong.csbank");
        logMessage(parsed.errors.joinIntoString(" | "));
        expectEquals(parsed.errors.size(), 5, parsed.errors.joinIntoString("\n"));
        bool layerChord = false;
        for (const auto& e : parsed.errors)
            layerChord = layerChord || e.contains("a layer has no chord of its own");
        expect(layerChord, "a.chord named");
    }

    R290A_TEST_APART void malletClocks()
    {
        beginTest("Mallet Clocks loads with its two loops: Euclid 5 of 8, the note loop 3 of 7");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const int program = r290a::soundNamed("Mallet Clocks");
        expect(program >= 0);
        synth->setCurrentProgram(juce::jmax(0, program));
        expectEquals(r290a::textOf(*synth, ids::arpEnabled), juce::String("On"));
        expectEquals(r290a::textOf(*synth, ids::arpRateDivision), juce::String("1/16"));
        expectEquals(r290a::textOf(*synth, ids::arpRhythm), juce::String("On"));
        expectEquals(r290a::plainOf(*synth, ids::arpEuclideanSteps), 8);
        expectEquals(r290a::plainOf(*synth, ids::arpEuclideanPulses), 5);
        expectEquals(r290a::plainOf(*synth, ids::arpNoteSteps), 7);
        expectEquals(r290a::plainOf(*synth, ids::arpNotePulses), 3);
        expectEquals(r290a::plainOf(*synth, ids::arpOffset), 0);
    }
};

static Arp0290BankTests arp0290BankTests;

// ---- When an arp or chord knob rests -----------------------------------------------------------------------------

class Arp0290IdleTests final : public juce::UnitTest
{
public:
    Arp0290IdleTests() : juce::UnitTest("0.29.0 arp: when an arp or chord knob rests", "Plugin") {}

    void runTest() override
    {
        arpReasons();
        chordReasons();
    }

private:
    R290A_TEST_APART void arpReasons()
    {
        beginTest("Arp off, the arp's layer empty (0.31.0), Euclid off, both loops full, Mode Kit");
        auto synth = r290a::prepared();
        auto& model = synth->getInterfaceModel();
        synth->setCurrentProgram(juce::jmax(0, r290a::soundNamed("Moog Bass"))); // layer B empty
        r290a::setText(*synth, ids::arpEnabled, "Off");
        expectEquals(model.idleOf(ids::arpRateDivision).reason, juce::String("arp off"));
        expect(model.idleOf(ids::arpEnabled).reason.isEmpty(), "the switch itself acts");

        r290a::setText(*synth, ids::arpEnabled, "On");
        r290a::setText(*synth, ids::arpLayers, "B");
        expectEquals(model.idleOf(ids::arpRateDivision).reason, juce::String("layer B empty"), "the arp on the empty layer alone");
        expect(model.idleOf(ids::arpLayers).reason.isEmpty(), "Layers itself acts");
        r290a::setText(*synth, ids::arpLayers, "A+B");
        expect(model.idleOf(ids::arpRateDivision).reason.isEmpty(), model.idleOf(ids::arpRateDivision).reason);

        r290a::setText(*synth, ids::arpRhythm, "Off");
        for (const char* id : { ids::arpOffset, ids::arpEuclideanSteps, ids::arpEuclideanPulses, ids::arpNoteSteps, ids::arpNotePulses })
            expectEquals(model.idleOf(id).reason, juce::String("Euclid off"), id);
        r290a::setText(*synth, ids::arpRhythm, "On");
        for (const char* id : { ids::arpEuclideanSteps, ids::arpEuclideanPulses, ids::arpNoteSteps, ids::arpNotePulses })
            r290a::setPlain(*synth, id, 8.0f);
        expectEquals(model.idleOf(ids::arpOffset).reason, juce::String("both loops full"));
        r290a::setPlain(*synth, ids::arpNotePulses, 3.0f);
        expect(model.idleOf(ids::arpOffset).reason.isEmpty(), "one loop with rests: Offset acts");

        r290a::setText(*synth, pv3::playParameterId(pv3::Part::a, "mode"), "Kit");
        expectEquals(model.idleOf(ids::arpGate).reason, juce::String("Mode Kit"));

        // 0.31.0: with two layers playing, any Layers plays something: no rest
        auto pad = r290a::prepared();
        auto& padModel = pad->getInterfaceModel();
        pad->setCurrentProgram(juce::jmax(0, r290a::soundNamed("Sea Pad"))); // two layers
        r290a::setText(*pad, ids::arpEnabled, "On");
        for (const char* layers : { "A", "B", "A+B" })
        {
            r290a::setText(*pad, ids::arpLayers, layers);
            expect(padModel.idleOf(ids::arpPattern).reason.isEmpty(), juce::String("Layers ") + layers + ": " + padModel.idleOf(ids::arpPattern).reason);
        }
    }

    R290A_TEST_APART void chordReasons()
    {
        beginTest("A custom chord's notes rest unless it is chosen; Learn rests on a built-in chord; Strum with the Chord off");
        auto synth = r290a::prepared();
        auto& model = synth->getInterfaceModel();
        r290a::setText(*synth, "chord.on", "On");
        r290a::setText(*synth, "chord.type", "Major");
        expectEquals(model.idleOf("chord.n1").reason, juce::String("Chord Major"));
        expectEquals(model.idleOf("chord.c2.n1").reason, juce::String("Chord Major"));
        expect(model.idleOf("chord.learn").reason.isNotEmpty(), "Learn rests on Major");
        expect(model.idleOf("chord.strum").reason.isEmpty(), "Strum acts");
        r290a::setPlain(*synth, "chord.type", static_cast<float>(chordType::custom2));
        expect(model.idleOf("chord.c2.n1").reason.isEmpty(), "Custom 2's notes act");
        expectEquals(model.idleOf("chord.n1").reason, juce::String("Chord Custom 2"), "Custom 1's rest");
        expectEquals(model.idleOf("chord.c3.n5").reason, juce::String("Chord Custom 2"));
        expect(model.idleOf("chord.learn").reason.isEmpty(), "Learn acts on a custom chord");
        r290a::setText(*synth, "chord.on", "Off"); // 0.31.0: the Chord's switch
        expectEquals(model.idleOf("chord.strum").reason, juce::String("Chord off"));
        expectEquals(model.idleOf("chord.type").reason, juce::String("Chord off"), "the Chord knob rests with its switch off");
        expectEquals(model.idleOf("chord.c2.n1").reason, juce::String("Chord off"));
    }
};

static Arp0290IdleTests arp0290IdleTests;

// ---- The host's list ---------------------------------------------------------------------------------------------

class Arp0290HostListTests final : public juce::UnitTest
{
public:
    Arp0290HostListTests() : juce::UnitTest("0.29.0 arp: the host's list", "Plugin") {}

    void runTest() override
    {
        count();
        noRemovedIds();
    }

private:
    R290A_TEST_APART void count()
    {
        beginTest("As many host parameters as the 0.9.5 list holds");
        juce::StringArray lines;
        lines.addLines(juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/host-parameters-0.9.5.txt").loadFileAsString());
        lines.removeEmptyStrings();
        int settings = 0;
        for (const auto& line : lines)
            if (! line.startsWith("program"))
                ++settings;
        expect(settings > 1000, "the list read");
        auto synth = std::make_unique<SynthAudioProcessor>();
        expectEquals(synth->getParameters().size(), settings);
    }

    R290A_TEST_APART void noRemovedIds()
    {
        beginTest("No layer's arp or chord, no Own arp, Ratchet, Accent, Rotation or New patterns in the list; 0.31.0: no layer's Arp switch");
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (auto* parameter : synth->getParameters())
        {
            auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter);
            expect(withId != nullptr);
            if (withId == nullptr)
                continue;
            const auto id = withId->paramID;
            expect(! id.startsWith("pA.arp") && ! id.startsWith("pB.arp"), id);
            expect(! id.startsWith("pA.chord.") && ! id.startsWith("pB.chord."), id);
            expect(! id.containsIgnoreCase("ownArp"), id);
            expect(! id.containsIgnoreCase("ratchet"), id);
            expect(! id.containsIgnoreCase("arpAccent"), id);
            expect(! (id.startsWith("arp") && id.containsIgnoreCase("accent")), id);
            expect(! id.containsIgnoreCase("rotation"), id);
            expect(! id.containsIgnoreCase("newPatterns"), id);
        }
        for (const char* id : { ids::arpOffset, ids::arpNoteSteps, ids::arpNotePulses, ids::arpLayers, "chord.on", "chord.c2.n1", "chord.c3.n5", "chord.learn" })
            expect(r290a::parameterOf(*synth, id) != nullptr, id);
    }
};

static Arp0290HostListTests arp0290HostListTests;
