// 0.21.0 (D590, D593): the TB-303, the Kick and the three 808 kit sources left CoolSynth. Their type numbers stay, as
// silent Off types no menu offers; a sound or project saved by 0.20.0 with one loads on its stand-in (a VA saw, a VA
// sine, Off) with one line in the notice line, and the file is not written. Basic Kit and 808 Kit keep their host
// program numbers as places that load nothing. The Kit play mode stays loadable, out of the menu. The old sounds here
// are made from 0.20.0's own bank lines (Acid, Succession 808, Basic Kit, 808 Kit) at 0.20.0's value laws. Pictures
// panel-0210-*.png beside the test program. Processors and editors on the heap, each check in a member function of
// its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/RetiredSources.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "synth/v3/DiodeProcessor.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/VaGenerator.h"
#include "synth/v3/Voice.h"

#if JUCE_MSVC
 #define RETIRED_TEST_APART __declspec(noinline)
#else
 #define RETIRED_TEST_APART
#endif

namespace
{
namespace retired
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted && ! coolsynth::presets::getFactoryPreset(i).retired)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id) { return synth.getValueTreeState().getParameter(id); }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1.0f;
    }

    juce::String textOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->getCurrentValueAsText() : juce::String("(none)");
    }

    // 0.20.0's laws for its sources' settings (the engine's tag machines-last): 0 to 1 as a slot keeps them
    float logPlace(float units, float low, float high) { return std::log(units / low) / std::log(high / low); }
    float squaredPlace(float units, float low, float high) { return std::sqrt((units - low) / (high - low)); }

    // the codes before 0.31.0 ("G1 Param 2", "LFO 1"), as 0.20.0 knew its rows; the same places as the choices now
    int destination(const juce::String& name) { return pv::modDestinationCodes().indexOf(name); }
    int source(const juce::String& name) { return pv::modSourceCodes().indexOf(name); }

    /** A saved state's values as 0.20.0 wrote them, by id: units, a choice's place, a switch's 0 or 1. */
    struct OldSound
    {
        juce::String name;
        std::map<juce::String, float> values;
        void row(int slot, const juce::String& from, const juce::String& to, float amount, const juce::String& via = "Off")
        {
            const auto at = [&](const char* field) { return "pA.mod" + juce::String(slot) + "." + field; };
            values[at("src")] = static_cast<float>(source(from));
            values[at("dst")] = static_cast<float>(destination(to));
            values[at("amount")] = amount;
            values[at("via")] = static_cast<float>(source(via));
        }
    };

    /** 0.20.0's Acid (07-basement.csbank before 0.21.0): the TB-303 an octave down, P1 Off, legato, four macros. */
    OldSound acid()
    {
        OldSound s { "Acid", {} };
        auto& v = s.values;
        v["pA.g1.type"] = static_cast<float>(sv3::generatorType::tb303);
        v["pA.g1.p1"] = 0.0f;                                     // Waveform saw
        v["pA.g1.p2"] = logPlace(520.0f, 314.0f, 2394.0f);        // Cutoff 520 Hz
        v["pA.g1.p3"] = 0.85f;                                    // Resonance
        v["pA.g1.p4"] = 0.6f;                                     // Env Mod
        v["pA.g1.p5"] = logPlace(380.0f, 200.0f, 2000.0f);        // Decay 380 ms
        v["pA.g1.p6"] = 0.8f;                                     // Accent
        v["pA.g1.p7"] = squaredPlace(66.0f, 0.0f, 500.0f);        // Slide, its default 66 ms
        v["pA.g1.oct"] = -1.0f;
        v["pA.g1.level"] = 0.9f;
        v["pA.p1.type"] = 0.0f;
        v["pA.env1.attack"] = 0.5f;
        v["pA.env1.decay"] = 200.0f;
        v["pA.env1.sustain"] = 1.0f;
        v["pA.env1.release"] = 8.0f;
        v["pA.voice.env2ToP1"] = 0.2f; // left at its default
        v["pA.play.mode"] = 2.0f;      // Legato
        s.row(1, "Macro 1", "G1 Param 2", 0.3f);
        s.row(2, "Macro 2", "G1 Param 3", 0.15f);
        s.row(3, "Macro 2", "G1 Param 4", 0.3f);
        s.row(4, "Macro 3", "G1 Param 5", 0.4f);
        s.row(5, "LFO 1", "G1 Param 2", 0.15f, "Macro 4");
        s.row(6, "Macro 4", "LFO 1 Rate", 0.25f);
        return s;
    }

    /** 0.20.0's Succession 808 (10-engine-room.csbank): the Kick's 808, mono, Env 2 unused (EG int 0). */
    OldSound succession()
    {
        OldSound s { "Succession 808", {} };
        auto& v = s.values;
        v["pA.g1.type"] = static_cast<float>(sv3::generatorType::kick);
        v["pA.g1.p1"] = 0.0f;                                  // Model 808
        v["pA.g1.p2"] = logPlace(1300.0f, 50.0f, 10000.0f);    // Decay 1300 ms
        v["pA.g1.p3"] = 12.0f / 48.0f;                         // Punch 12 st
        v["pA.g1.p4"] = logPlace(6.0f, 1.0f, 500.0f);          // Punch Time 6 ms
        v["pA.g1.p12"] = 0.0f;                                 // Trigger One Shot
        v["pA.g1.oct"] = -2.0f;
        v["pA.g1.level"] = 0.9f;
        v["pA.p1.type"] = 0.0f;
        v["pA.env1.attack"] = 0.5f;
        v["pA.env1.decay"] = 1.0f;
        v["pA.env1.sustain"] = 1.0f;
        v["pA.env1.release"] = 40.0f;
        v["pA.voice.env2ToP1"] = 0.0f;
        v["pA.play.mode"] = 1.0f; // Mono
        s.row(1, "Macro 1", "G1 Param 11", 0.4f); // Tone
        s.row(2, "Macro 2", "G1 Param 3", 0.25f); // Punch
        s.row(3, "Macro 3", "G1 Param 2", 0.2f);  // Decay
        s.row(4, "Macro 4", "G1 Param 10", 0.5f); // Drive
        return s;
    }

    /** 0.20.0's 808 Kit or Basic Kit: the three kit sources in the Kit mode. */
    OldSound kit(const juce::String& name)
    {
        OldSound s { name, {} };
        auto& v = s.values;
        v["pA.g1.type"] = static_cast<float>(sv3::generatorType::drums808);
        v["pA.g2.type"] = static_cast<float>(sv3::generatorType::snareClap808);
        v["pA.g3.type"] = static_cast<float>(sv3::generatorType::metal808);
        v["pA.play.mode"] = 4.0f; // Kit
        v["pA.p1.type"] = 0.0f;
        s.row(1, "Macro 1", "G1 Param 2", 1.0f);
        return s;
    }

    /** A project's state, as 0.20.0 wrote one, holding `sound`: this version's own, with the old sound's values put in. */
    juce::MemoryBlock projectOf(const OldSound& sound)
    {
        auto maker = std::make_unique<SynthAudioProcessor>();
        maker->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        juce::MemoryBlock block;
        maker->getStateInformation(block);
        auto xml = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        if (xml == nullptr)
            return {};
        xml->setAttribute("patchName", sound.name);
        // 0.23.0: an older version's number and none of the settings added since 0.20.0's last (each step's accent), as
        // 0.20.0 wrote it; EG int's conversion to its curve knows an older state by them
        xml->setAttribute("formatVersion", 25);
        for (auto* parameters : xml->getChildIterator())
        {
            juce::Array<juce::XmlElement*> later;
            for (auto* param : parameters->getChildWithTagNameIterator("PARAM"))
            {
                if (param->getStringAttribute("id").contains(".step.accent"))
                    later.add(param);
                else if (const auto at = sound.values.find(param->getStringAttribute("id")); at != sound.values.end())
                    param->setAttribute("value", static_cast<double>(at->second));
            }
            for (auto* param : later)
                parameters->removeChildElement(param, true);
        }
        juce::MemoryBlock out;
        juce::AudioProcessor::copyXmlToBinary(*xml, out);
        return out;
    }

    std::unique_ptr<SynthAudioProcessor> opened(const OldSound& sound, juce::String& notice)
    {
        const auto project = projectOf(sound);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(project.getData(), static_cast<int>(project.getSize()));
        notice = synth->takeStateNotice();
        return synth;
    }

    float diodeUnits(SynthAudioProcessor& synth, int index)
    {
        const auto& d = sv3::DiodeProcessor::descriptor();
        return sv3::descriptorToUnits(d.params[static_cast<std::size_t>(index)], plainOf(synth, "pA.p1.p" + juce::String(index + 1)));
    }

    /** The loudest sample of C3 held 0.5 s and let go for 0.5 s, at 48 kHz. */
    float peakOf(SynthAudioProcessor& synth, int note = 48)
    {
        constexpr int block = 256;
        synth.setNonRealtime(true);
        synth.setPlayConfigDetails(0, 2, 48000.0, block);
        synth.prepareToPlay(48000.0, block);
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        float peak = 0.0f;
        for (int b = 0; b < 188; ++b)
        {
            midi.clear();
            if (b == 2)
                midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
            if (b == 96)
                midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            buffer.clear();
            synth.processBlock(buffer, midi);
            peak = std::max(peak, buffer.getMagnitude(0, block));
        }
        return peak;
    }
} // namespace retired
} // namespace

namespace sv3 = coolsynth::synth::v3;

class RetiredSourcesTests final : public juce::UnitTest
{
public:
    RetiredSourcesTests() : juce::UnitTest("Retired sources (0.21.0): old sounds load on their stand-ins", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        typesKept();
        acidLoads();
        acidWithFilterSet();
        successionLoads();
        kitsLoad();
        mySoundLoads();
        programsKept();
        kitModeKept();
    }

private:
    RETIRED_TEST_APART void typesKept()
    {
        beginTest("Type numbers 11 to 15 stay, silent Off types, offered by no menu; every other type offered");
        namespace pv = coolsynth::parameters::v3;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(retired::parameterOf(*synth, "pA.g2.type"));
        expect(type != nullptr);
        if (type == nullptr)
            return;
        expectEquals(type->choices.size(), 16, "16 places, the host's list unchanged");
        for (int t = 0; t < type->choices.size(); ++t)
        {
            const bool gone = t >= 11 && t <= 15;
            expect(pv::isRetiredSourceType(t) == gone, "type " + juce::String(t));
            expect(pv::offersType(*type, t) == ! gone, "type " + juce::String(t) + " " + type->choices[t]);
            if (gone)
                expectEquals(type->choices[t], juce::String("Off"), "type " + juce::String(t) + " named Off");
        }
        // a host that sets a retired number: the slot plays nothing
        type->setValueNotifyingHost(type->convertTo0to1(12.0f));
        expectEquals(retired::textOf(*synth, "pA.g2.type"), juce::String("Off"));
    }

    RETIRED_TEST_APART void acidLoads()
    {
        beginTest("0.20.0's Acid (the TB-303, P1 Off): a VA saw through the Diode at its cutoff, Env 2, Accent and Slide; the notice");
        juce::String notice;
        auto synth = retired::opened(retired::acid(), notice);
        logMessage("Acid as 0.20.0 saved it: " + notice);
        expectEquals(notice, juce::String("Acid used the TB-303 source, which left CoolSynth in 0.21.0; it now plays on a VA saw."));
        expectEquals(retired::textOf(*synth, "pA.g1.type"), juce::String("VA"));
        expectEquals(retired::textOf(*synth, "pA.g1.p1"), juce::String("Saw"));
        expectEquals(retired::plainOf(*synth, "pA.g1.oct"), -1.0f, "its octave kept");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.g1.level"), 0.9f, 1.0e-4f, "its level kept");
        expectEquals(retired::textOf(*synth, "pA.p1.type"), juce::String("Diode"));
        expectWithinAbsoluteError(retired::diodeUnits(*synth, 0), 520.0f, 1.0f, "the Diode's cutoff at the TB-303's 520 Hz");
        expectWithinAbsoluteError(retired::diodeUnits(*synth, 1), 0.85f, 1.0e-3f, "its resonance");
        expectWithinAbsoluteError(retired::diodeUnits(*synth, 3), 0.0f, 1.0e-4f, "no key tracking, as the TB-303's own");
        expectEquals(retired::textOf(*synth, "pA.voice.env2Target"), juce::String("Cutoff"));
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.voice.env2ToP1"), 0.42f * 0.6f, 1.0e-3f, "EG int from Env Mod");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.env2.decay"), 380.0f, 1.0f, "Env 2 falls over its Decay");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.env2.sustain"), 0.0f, 1.0e-4f);
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.voice.accent"), 0.3125f * 0.8f, 1.0e-3f, "Accent from its Accent");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.voice.slide"), 66.0f, 0.5f, "Slide from its Slide");
        // the rows: Cutoff and Resonance follow to the Diode; Env Mod and Decay bypassed
        const auto rowTo = [&](int row) { return retired::textOf(*synth, "pA.mod" + juce::String(row) + ".dst"); };
        const auto bypassed = [&](int row) { return retired::plainOf(*synth, "pA.mod" + juce::String(row) + ".bypass") > 0.5f; };
        expectEquals(rowTo(1), juce::String("Filter 1 Cutoff"), "Macro 1 on the cutoff goes to the Diode's");
        expectEquals(rowTo(2), juce::String("Filter 1 Resonance"), "Macro 2 on the resonance goes to the Diode's");
        expect(! bypassed(1) && ! bypassed(2) && ! bypassed(5) && ! bypassed(6));
        expect(bypassed(3) && bypassed(4), "Env Mod's and Decay's rows bypassed");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.mod1.amount"), 0.3f * std::log(2394.0f / 314.0f) / std::log(1000.0f), 1.0e-3f,
                                  "a cutoff row's amount to the Diode's wider range");
        const float peak = retired::peakOf(*synth);
        logMessage("Acid as 0.20.0 saved it, C3: peak " + juce::String(juce::Decibels::gainToDecibels(peak), 1) + " dBFS");
        expect(peak > 0.01f && peak < 1.5f, "it plays: " + juce::String(peak));
    }

    RETIRED_TEST_APART void acidWithFilterSet()
    {
        beginTest("A TB-303 where the player set P1: the VA saw alone, P1 and the rest kept, its own rows bypassed");
        auto sound = retired::acid();
        sound.name = "My Squelch";
        sound.values["pA.p1.type"] = static_cast<float>(sv3::processorType::ladder);
        juce::String notice;
        auto synth = retired::opened(sound, notice);
        logMessage("with P1 a Ladder: " + notice);
        expectEquals(notice, juce::String("My Squelch used the TB-303 source, which left CoolSynth in 0.21.0; it now plays on a VA saw."));
        expectEquals(retired::textOf(*synth, "pA.g1.type"), juce::String("VA"));
        expectEquals(retired::textOf(*synth, "pA.p1.type"), juce::String("Ladder"), "the player's filter kept");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.voice.accent"), 0.0f, 1.0e-4f, "Accent left off");
        for (int row = 1; row <= 5; ++row)
            expect(retired::plainOf(*synth, "pA.mod" + juce::String(row) + ".bypass") > 0.5f, "row " + juce::String(row) + " on its settings bypassed");
        expect(retired::plainOf(*synth, "pA.mod6.bypass") < 0.5f, "the LFO rate's row kept");

        beginTest("A TB-303 on its square: a VA pulse");
        auto square = retired::acid();
        square.values["pA.g1.p1"] = 1.0f;
        auto pulse = retired::opened(square, notice);
        expectEquals(retired::textOf(*pulse, "pA.g1.p1"), juce::String("Pulse"));
        expect(notice.endsWith("VA pulse."), notice);
    }

    RETIRED_TEST_APART void successionLoads()
    {
        beginTest("0.20.0's Succession 808 (the Kick): a VA sine, its punch through EG int on Target Pitch, its decay on Env 1");
        juce::String notice;
        auto synth = retired::opened(retired::succession(), notice);
        logMessage("Succession 808 as 0.20.0 saved it: " + notice);
        expectEquals(notice, juce::String("Succession 808 used the Kick source, which left CoolSynth in 0.21.0; it now plays on a VA sine."));
        expectEquals(retired::textOf(*synth, "pA.g1.type"), juce::String("VA"));
        expectEquals(retired::textOf(*synth, "pA.g1.p1"), juce::String("Sine"));
        expectEquals(retired::plainOf(*synth, "pA.g1.oct"), -2.0f);
        expectEquals(retired::textOf(*synth, "pA.voice.env2Target"), juce::String("Pitch"));
        // 12 semitones of 48: 0.25 in 0.20.0's straight line, 0.5 on 0.23.0's curve after the load's conversion
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.voice.env2ToP1"), 0.5f, 1.0e-3f, "12 semitones of 48, on the curve");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.env2.decay"), 6.0f, 0.1f, "over its Punch Time");
        expect(retired::plainOf(*synth, "pA.env2.oneShot") > 0.5f);
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.env1.decay"), 1300.0f, 2.0f, "Env 1 falls over its Decay");
        expectWithinAbsoluteError(retired::plainOf(*synth, "pA.env1.sustain"), 0.0f, 1.0e-4f);
        expect(retired::plainOf(*synth, "pA.env1.oneShot") > 0.5f, "One Shot, as its Trigger");
        for (int row = 1; row <= 4; ++row)
            expect(retired::plainOf(*synth, "pA.mod" + juce::String(row) + ".bypass") > 0.5f, "row " + juce::String(row) + " on the Kick's settings bypassed");
        const float peak = retired::peakOf(*synth);
        logMessage("Succession 808 as 0.20.0 saved it, C3: peak " + juce::String(juce::Decibels::gainToDecibels(peak), 1) + " dBFS");
        expect(peak > 0.01f && peak < 1.5f, "it plays: " + juce::String(peak));

        beginTest("A Kick in G2 beside a VA: the sine alone (0.31.0: no Pitch 2 to reach it alone); Env 2 already in use: the sine alone");
        auto two = retired::succession();
        two.values.erase("pA.g1.type");
        two.values["pA.g1.type"] = static_cast<float>(sv3::generatorType::va);
        two.values["pA.g2.type"] = static_cast<float>(sv3::generatorType::kick);
        two.values["pA.g2.p3"] = 24.0f / 48.0f;
        auto second = retired::opened(two, notice);
        expectEquals(retired::textOf(*second, "pA.g2.type"), juce::String("VA"));
        expectEquals(retired::textOf(*second, "pA.g2.p1"), juce::String("Sine"));
        expectEquals(retired::textOf(*second, "pA.voice.env2Target"), juce::String("Cutoff"), "no Target that would move the VA beside it");
        auto busy = retired::succession();
        busy.values["pA.voice.env2ToP1"] = 0.5f;
        busy.values["pA.voice.env2Target"] = 1.0f; // Env 2 already on the pitch
        auto kept = retired::opened(busy, notice);
        expectEquals(retired::textOf(*kept, "pA.g1.type"), juce::String("VA"));
        expectWithinAbsoluteError(retired::plainOf(*kept, "pA.voice.env2ToP1"), 0.7071f, 1.0e-3f,
                                  "EG int as the player set it: 24 semitones, on the curve since 0.23.0");
    }

    RETIRED_TEST_APART void kitsLoad()
    {
        for (const auto* name : { "808 Kit", "Basic Kit" })
        {
            beginTest(juce::String("0.20.0's ") + name + ": its three kit sources Off and silent, the Kit mode kept; the notice");
            juce::String notice;
            auto synth = retired::opened(retired::kit(name), notice);
            logMessage(juce::String(name) + " as 0.20.0 saved it: " + notice);
            expectEquals(notice, juce::String(name) + ": its drum-kit source left CoolSynth in 0.21.0 and is silent; drums are in CoolSynth 808.");
            for (const auto* slot : { "pA.g1.type", "pA.g2.type", "pA.g3.type" })
                expectEquals(retired::plainOf(*synth, slot), 0.0f, slot);
            expectEquals(retired::textOf(*synth, "pA.play.mode"), juce::String("Kit"), "the mode loads as it was saved");
            expect(retired::plainOf(*synth, "pA.mod1.bypass") > 0.5f);
            const float peak = retired::peakOf(*synth, 36);
            expect(peak < 1.0e-6f, "silent: " + juce::String(peak));
        }
    }

    RETIRED_TEST_APART void mySoundLoads()
    {
        beginTest("A saved sound with the TB-303, whole and into layer B: the same stand-in and notice; the file unchanged");
        using MySounds = coolsynth::presets::MySounds;
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth retired sources test");
        (void) folder.deleteRecursively();
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        auto maker = std::make_unique<SynthAudioProcessor>();
        maker->setCurrentProgram(juce::jmax(0, retired::soundNamed("Basic Saw")));
        expect(maker->saveMySound("Old Acid", true) == SynthAudioProcessor::SaveResult::saved);
        const auto file = MySounds::fileFor("Old Acid");
        // as 0.20.0 saved it: the sound file's values put back to the old Acid's
        auto root = juce::parseXML(file);
        expect(root != nullptr);
        if (root == nullptr)
            return;
        const auto sound = retired::acid();
        int put = 0;
        std::function<void(juce::XmlElement&)> walk = [&](juce::XmlElement& e)
        {
            if (e.hasTagName("PARAM"))
                if (const auto at = sound.values.find(e.getStringAttribute("id")); at != sound.values.end())
                {
                    e.setAttribute("value", static_cast<double>(at->second));
                    ++put;
                }
            for (auto* child : e.getChildIterator())
                walk(*child);
        };
        walk(*root);
        expect(put >= 20, "the old values written: " + juce::String(put));
        expect(root->writeTo(file));
        const auto bytes = file.loadFileAsString();

        auto synth = std::make_unique<SynthAudioProcessor>();
        expect(synth->loadMySound(file));
        const auto notice = synth->takeStateNotice();
        logMessage("the saved sound, whole: " + notice);
        expectEquals(notice, juce::String("Old Acid used the TB-303 source, which left CoolSynth in 0.21.0; it now plays on a VA saw."));
        expectEquals(retired::textOf(*synth, "pA.g1.type"), juce::String("VA"));
        expectEquals(retired::textOf(*synth, "pA.p1.type"), juce::String("Diode"));

        synth->setCurrentProgram(juce::jmax(0, retired::soundNamed("Basic Saw")));
        (void) synth->takeStateNotice();
        expect(synth->loadMySoundIntoLayer(file, 1));
        const auto intoB = synth->takeStateNotice();
        logMessage("the saved sound, into layer B: " + intoB);
        expect(intoB.startsWith("Old Acid used the TB-303 source"), intoB);
        expectEquals(retired::textOf(*synth, "pB.g1.type"), juce::String("VA"));
        expectEquals(file.loadFileAsString(), bytes, "the file as it was: loading never writes it");
        MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
    }

    RETIRED_TEST_APART void programsKept()
    {
        beginTest("Basic Kit, 808 Kit and Succession 808 keep their host program numbers (K17) as places that load nothing, and say why");
        namespace p = coolsynth::presets;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(retired::soundNamed("Reese"));
        const auto before = synth->getPatchName();
        for (const int program : { 14, 121 })
        {
            expect(p::getFactoryPreset(program).retired, p::getFactoryPreset(program).name);
            synth->setCurrentProgram(program);
            const auto notice = synth->takeStateNotice();
            logMessage("program " + juce::String(program) + ": " + notice);
            expectEquals(notice, p::getFactoryPreset(program).name + " left CoolSynth in 0.21.0 with the drum-kit sources it played; drums are in CoolSynth 808.");
            expectEquals(synth->getPatchName(), before, "the sound playing stays");
            expect(synth->getProgramName(program).endsWith(p::getFactoryPreset(program).name), "the host's list still names it: " + synth->getProgramName(program));
        }
        for (const int i : p::factoryShownOrder())
            expect(! p::getFactoryPreset(i).retired, "no retired place in the lists");
        expectEquals(static_cast<int>(p::factoryShownOrder().size()), p::getFactorySoundCount());
        expectEquals(p::getFactorySoundCount(), 219, "the bank's 219 sounds (207, 0.24.0's 13 in the Museum, Succession 808 gone in 0.26.0)");
        const int acid = retired::soundNamed("Acid");
        expectEquals(acid, 108, "Acid keeps its place");
        expectEquals(p::getFactoryPreset(acid).kind, juce::String("Bass"));
        // 0.26.0 (D607): Succession 808 left; its place, 135, is kept, so no later sound's number moves
        expectEquals(retired::soundNamed("Succession 808"), -1, "no sound by that name");
        expect(p::getFactoryPreset(135).retired, "program 135 kept");
        expectEquals(p::getFactoryPreset(135).name, juce::String("Succession 808"));
        expectEquals(retired::soundNamed("Odyssey Chameleon Bass"), 209, "the sounds after it where they were");
        synth->setCurrentProgram(135);
        expectEquals(synth->takeStateNotice(), juce::String("Succession 808 left CoolSynth in 0.26.0; 808 Boom is the 808 bass in Engine Room."));
        expectEquals(synth->getPatchName(), before, "the sound playing stays");
    }

    RETIRED_TEST_APART void kitModeKept()
    {
        beginTest("The Kit mode: in the parameter, out of the menu (nothing of the synth's own uses it since the kits left)");
        namespace pv = coolsynth::parameters::v3;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto* mode = retired::parameterOf(*synth, "pA.play.mode");
        expect(mode != nullptr);
        if (mode == nullptr)
            return;
        expectEquals(mode->getNumSteps(), 5, "Poly, Mono, Legato, Unison, Kit: a saved Kit still loads");
        expect(! pv::offersChoice(*mode, 4), "Kit offered by no menu");
        for (int c = 0; c < 4; ++c)
            expect(pv::offersChoice(*mode, c), "choice " + juce::String(c));
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            for (const auto& e : coolsynth::presets::getFactoryPreset(i).entries)
                if (e.parameterId.endsWith(".play.mode"))
                    expect(! e.text.equalsIgnoreCase("kit"), coolsynth::presets::getFactoryPreset(i).name + " plays in the Kit mode");
    }
};

static RetiredSourcesTests retiredSourcesTests;

class RetiredSourcesSnapshotTests final : public juce::UnitTest
{
public:
    RetiredSourcesSnapshotTests() : juce::UnitTest("PanelSnapshot (0.21.0): the source list, an old Acid's notice", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    void savePicture(coolsynth::panel::Board& board, const juce::String& name, int look)
    {
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0210-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        expect(image.isValid(), name);
    }

    RETIRED_TEST_APART void pictures(int look)
    {
        beginTest(juce::String("panel-0210-sources, -old-acid") + (look == 0 ? " (Fresh)" : " (Ice)"));
        const auto project = retired::projectOf(retired::acid());
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, retired::soundNamed("Basic Saw")));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        coolsynth::panel::focus::forgetForTesting();
        auto& board = panel->board();
        board.setSkin(look, true);
        if (! synth->getViewState().lidOpen)
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");
        panel->frameNow();
        if (auto* card = board.map().find("card.A.G1"))
        {
            board.rack().showTypeList(board.rack().viewOf(0, 0), *card);
            panel->frameNow();
            juce::StringArray rows;
            for (const auto& r : board.menu().rows())
                rows.add(r.text);
            logMessage("the source list: " + rows.joinIntoString(" | "));
            for (const auto* gone : { "Kick", "TB-303", "808 Drums", "808 Metal", "808 Snare & Clap" })
                expect(! rows.contains(gone), juce::String(gone) + " not offered");
            int offs = 0;
            for (const auto& row : rows)
                offs += row == "Off" ? 1 : 0;
            expectEquals(offs, 1, "Off once");
            savePicture(board, "sources", look);
            board.menu().close();
            panel->frameNow();
        }
        synth->setStateInformation(project.getData(), static_cast<int>(project.getSize()));
        panel->frameNow();
        savePicture(board, "old-acid", look);
    }
};

static RetiredSourcesSnapshotTests retiredSourcesSnapshotTests;
