// 0.34.0 (D664): one volume per layer and Velocity to Cutoff on every filter with a cutoff. The layer faders `volumeA`
// and `volumeB` are gone: each layer's Layer Volume (`pX.mix.level`) is the one, on the fader's feel (0 dB at the cube
// root of a half, +6 dB at the top, off at the bottom); an older project or sound file adds its fader into the level on
// load, a fader at the top bit for bit. Velocity to Cutoff moves every Ladder, SVF and Diode of the layer, never a slot
// without a cutoff. The host's names in the cards' words. Group "Parameters"; each check a UnitTest class of its own, the
// processors on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"

namespace
{
namespace r340p
{
    namespace ids = coolsynth::parameters::ids;
    namespace pv3 = coolsynth::parameters::v3;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        return synth.getValueTreeState().getParameter(id);
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* raw = synth.getValueTreeState().getRawParameterValue(id);
        return raw != nullptr ? raw->load() : -1000.0f;
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameterOf(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    int typeNamed(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& name)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameterOf(synth, prefix + ".type")))
            return choice->choices.indexOf(name);
        return -1;
    }

    void setType(SynthAudioProcessor& synth, const juce::String& prefix, int type)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameterOf(synth, prefix + ".type")))
            choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(type)));
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    std::unique_ptr<juce::XmlElement> xmlOf(const juce::MemoryBlock& block)
    {
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    juce::MemoryBlock blockOf(const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        return block;
    }

    /** The parameter state's PARAM of the id, or nullptr. */
    juce::XmlElement* paramIn(juce::XmlElement& parameterState, const juce::String& id)
    {
        for (auto* child : parameterState.getChildWithTagNameIterator("PARAM"))
            if (child->getStringAttribute("id") == id)
                return child;
        return nullptr;
    }

    /** As 0.33.0 wrote a parameter state: the layer faders beside the levels, the level in dB. */
    void makeOlder(juce::XmlElement& parameterState, float levelA, float faderA, float levelB, float faderB)
    {
        if (auto* a = paramIn(parameterState, ids::layerVolumeA))
            a->setAttribute("value", static_cast<double>(levelA));
        if (auto* b = paramIn(parameterState, ids::layerVolumeB))
            b->setAttribute("value", static_cast<double>(levelB));
        for (const auto& [id, value] : { std::pair { ids::volumeABefore0340, faderA }, std::pair { ids::volumeBBefore0340, faderB } })
        {
            auto* fader = parameterState.createNewChildElement("PARAM");
            fader->setAttribute("id", id);
            fader->setAttribute("value", static_cast<double>(value));
        }
    }

    /** A project of 0.33.0 (state version 32): Basic Saw with A's level and fader, B's level and fader as given. */
    std::unique_ptr<SynthAudioProcessor> openedOlderProject(float levelA, float faderA, float levelB, float faderB)
    {
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        auto root = xmlOf(stateOf(*source));
        if (root == nullptr)
            return nullptr;
        root->setAttribute("formatVersion", 32);
        if (auto* parameters = root->getChildByName(source->getParameterStateTypeName()))
            makeOlder(*parameters, levelA, faderA, levelB, faderB);
        auto opened = std::make_unique<SynthAudioProcessor>();
        const auto block = blockOf(*root);
        opened->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        return opened;
    }

    /** Basic Saw played offline, a note at velocity 100 for half a second; layer A's slots and Velocity to Cutoff as given. */
    std::vector<float> render(const juce::String& p1Type, const juce::String& p2Type, float p2Cutoff01, float velocityToCutoff)
    {
        constexpr double sampleRate = 48000.0;
        constexpr int block = 256;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setNonRealtime(true);
        synth->ignoreLoadForTesting(true);
        synth->setPlayConfigDetails(0, 2, sampleRate, block);
        synth->prepareToPlay(sampleRate, block);
        synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        setType(*synth, "pA.p1", typeNamed(*synth, "pA.p1", p1Type));
        setType(*synth, "pA.p2", typeNamed(*synth, "pA.p2", p2Type));
        setType(*synth, "pA.p3", 0);
        if (p2Type == "Ladder")
            if (auto* cutoff = parameterOf(*synth, "pA.p2.p1"))
                cutoff->setValueNotifyingHost(p2Cutoff01);
        setPlain(*synth, "pA.voice.env2ToP1", 0.0f);
        setPlain(*synth, "pA.voice.velToP1", velocityToCutoff);
        std::vector<float> out;
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        const int blocks = static_cast<int>(0.5 * sampleRate / block);
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            if (b == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(100)), 0);
            buffer.clear();
            synth->processBlock(buffer, midi);
            out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + block);
        }
        return out;
    }

    double rms(const std::vector<float>& x)
    {
        double sum = 0.0;
        for (const float v : x)
            sum += static_cast<double>(v) * static_cast<double>(v);
        return x.empty() ? 0.0 : std::sqrt(sum / static_cast<double>(x.size()));
    }

    /** The sum of the first differences' squares over the signal's: how much of it is high. */
    double brightness(const std::vector<float>& x)
    {
        double high = 0.0, all = 1.0e-12;
        for (std::size_t i = 1; i < x.size(); ++i)
        {
            const double d = static_cast<double>(x[i]) - static_cast<double>(x[i - 1]);
            high += d * d;
            all += static_cast<double>(x[i]) * static_cast<double>(x[i]);
        }
        return high / all;
    }

    double largestDifference(const std::vector<float>& a, const std::vector<float>& b)
    {
        double most = a.size() == b.size() ? 0.0 : 1.0;
        for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
            most = std::max(most, std::abs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
        return most;
    }
}
}

class Release0340LayerVolumeRangeTests final : public juce::UnitTest
{
public:
    Release0340LayerVolumeRangeTests() : juce::UnitTest("0.34.0: Layer Volume on the fader's feel, 0 dB at 0.794, +6 at the top, off at the bottom", "Parameters") {}

    void runTest() override
    {
        using namespace r340p;
        beginTest("The range: 20 log10(2 p^3) dB, -60 off at and below, +6 at the top; text off and x.x dB; the layer faders gone");
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (const auto* id : { ids::layerVolumeA, ids::layerVolumeB })
        {
            auto* p = parameterOf(*synth, id);
            expect(p != nullptr, id);
            if (p == nullptr)
                continue;
            const float zero = std::cbrt(0.5f);
            expectWithinAbsoluteError(p->convertTo0to1(0.0f), zero, 1.0e-4f, "0 dB at the cube root of a half");
            expectWithinAbsoluteError(p->getDefaultValue(), zero, 1.0e-4f, "the default: 0 dB");
            expectWithinAbsoluteError(p->convertFrom0to1(1.0f), 6.0f, 1.0e-4f, "+6 dB at the top");
            expectWithinAbsoluteError(p->convertFrom0to1(0.0f), -60.0f, 1.0e-4f, "off at the bottom");
            expectWithinAbsoluteError(p->convertFrom0to1(0.5f), -12.0412f, 1.0e-3f, "half way: 2 x 0.125, -12 dB");
            expectWithinAbsoluteError(p->convertFrom0to1(0.05f), -60.0f, 1.0e-4f, "below -60 dB: off");
            for (const float db : { -48.0f, -24.0f, -12.0f, -6.0f, -3.0f, 0.0f, 3.0f, 6.0f })
                expectWithinAbsoluteError(p->convertFrom0to1(p->convertTo0to1(db)), db, 2.0e-3f, "round trip at " + juce::String(db) + " dB");
            float last = -1000.0f;
            bool rising = true;
            for (int i = 0; i <= 100; ++i)
            {
                const float v = p->convertFrom0to1(static_cast<float>(i) / 100.0f);
                rising = rising && v >= last;
                last = v;
            }
            expect(rising, "never falls as the fader rises");
            expectEquals(p->getText(0.0f, 32), juce::String("off"));
            expectEquals(p->getText(p->convertTo0to1(0.0f), 32), juce::String("0.0 dB"));
            expectEquals(p->getText(1.0f, 32), juce::String("6.0 dB"));
            expectEquals(p->getText(p->convertTo0to1(-3.0f), 32), juce::String("-3.0 dB"));
        }
        expect(parameterOf(*synth, "volumeA") == nullptr && parameterOf(*synth, "volumeB") == nullptr, "no layer fader setting of its own");
        expect(parameterOf(*synth, ids::volumeFx) != nullptr && parameterOf(*synth, ids::volumeMaster) != nullptr, "FX Mix and Volume stay");
        juce::StringArray saved;
        for (const char* id : ids::savedOnMove)
            saved.add(id);
        expectEquals(saved.joinIntoString(", "), juce::String("volumeFx, volumeMaster, masterBoost"), "the settings the app saves on a move");
    }
};

static Release0340LayerVolumeRangeTests release0340LayerVolumeRangeTests;

class Release0340ProjectMigrationTests final : public juce::UnitTest
{
public:
    Release0340ProjectMigrationTests() : juce::UnitTest("0.34.0: a 0.33.0 project's layer fader added into its Layer Volume", "Parameters") {}

    void runTest() override
    {
        using namespace r340p;
        beginTest("Version 32 with A's fader at 0.5 and A's level -3 dB: A at -3 + 20 log10(0.125); B's fader at the bottom: off");
        {
            auto opened = openedOlderProject(-3.0f, 0.5f, -6.0f, 0.0f);
            expect(opened != nullptr);
            if (opened == nullptr)
                return;
            expect(opened->takeStateNotice().isEmpty(), "opened, no notice");
            const double wanted = -3.0 + 20.0 * std::log10(0.125);
            expectWithinAbsoluteError(static_cast<double>(plainOf(*opened, ids::layerVolumeA)), wanted, 2.0e-3, "A: the fader's -18.06 dB added");
            expectWithinAbsoluteError(plainOf(*opened, ids::layerVolumeB), -60.0f, 1.0e-4f, "B: the fader at the bottom, off");
            auto saved = xmlOf(stateOf(*opened));
            expect(saved != nullptr);
            if (saved != nullptr)
            {
                expectEquals(saved->getIntAttribute("formatVersion"), 34, "saved again as 0.35.0's");
                if (auto* parameters = saved->getChildByName(opened->getParameterStateTypeName()))
                    expect(paramIn(*parameters, "volumeA") == nullptr && paramIn(*parameters, "volumeB") == nullptr, "no layer fader in it");
            }
        }

        beginTest("A fader at the top changes nothing, bit for bit; a level off stays off; the sum held to +6 dB");
        {
            auto opened = openedOlderProject(-3.0f, 1.0f, 4.5f, 1.0f);
            expect(opened != nullptr);
            if (opened != nullptr)
            {
                expect(plainOf(*opened, ids::layerVolumeA) == -3.0f, "A: -3 dB as saved: " + juce::String(plainOf(*opened, ids::layerVolumeA), 7));
                expect(plainOf(*opened, ids::layerVolumeB) == 4.5f, "B: +4.5 dB as saved: " + juce::String(plainOf(*opened, ids::layerVolumeB), 7));
            }
            auto off = openedOlderProject(-60.0f, 0.9f, 6.0f, 0.95f);
            expect(off != nullptr);
            if (off != nullptr)
            {
                expectWithinAbsoluteError(plainOf(*off, ids::layerVolumeA), -60.0f, 1.0e-4f, "a level off stays off");
                const double b = 6.0 + 20.0 * std::log10(std::pow(0.95, 3.0));
                expectWithinAbsoluteError(static_cast<double>(plainOf(*off, ids::layerVolumeB)), b, 2.0e-3, "B: +6 and the fader's -1.3 dB");
            }
        }

        beginTest("A project of 0.34.0 is not converted again");
        {
            auto source = std::make_unique<SynthAudioProcessor>();
            source->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
            setPlain(*source, ids::layerVolumeA, -9.0f);
            const auto block = stateOf(*source);
            auto opened = std::make_unique<SynthAudioProcessor>();
            opened->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
            expectWithinAbsoluteError(plainOf(*opened, ids::layerVolumeA), -9.0f, 1.0e-3f, "as saved");
        }
    }
};

static Release0340ProjectMigrationTests release0340ProjectMigrationTests;

class Release0340SoundFileMigrationTests final : public juce::UnitTest
{
public:
    Release0340SoundFileMigrationTests() : juce::UnitTest("0.34.0: a sound file of 0.33.0 (version 31) converted the same way", "Parameters") {}

    void runTest() override
    {
        using namespace r340p;
        beginTest("A My Sound saved by 0.33.0 with A's fader at 0.5 and A's level -3 dB loads with A at -21.06 dB");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        auto state = source->createParameterStateXml();
        expect(state != nullptr);
        if (state == nullptr)
            return;
        makeOlder(*state, -3.0f, 0.5f, -6.0f, 1.0f);
        auto patch = coolsynth::presets::createWrappedPatchXml(*state, source->getParameterStateTypeName());
        expect(patch != nullptr);
        if (patch == nullptr)
            return;
        expectEquals(patch->getIntAttribute("formatVersion"), 33, "this version writes 33 (0.35.0)");
        patch->setAttribute("formatVersion", 31);
        const auto parsed = coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName());
        expect(parsed.succeeded() && parsed.olderVersion, "read as an older sound");
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("r340-older-sound", coolsynth::presets::defaultPatchExtension);
        expect(coolsynth::presets::writePatchFile(file, *patch).succeeded(), "written");
        auto target = std::make_unique<SynthAudioProcessor>();
        expect(target->loadMySound(file), "loaded");
        expectWithinAbsoluteError(static_cast<double>(plainOf(*target, ids::layerVolumeA)), -3.0 + 20.0 * std::log10(0.125), 2.0e-3, "A: the fader added");
        expect(plainOf(*target, ids::layerVolumeB) == -6.0f, "B, its fader at the top: as saved, bit for bit");
        (void) file.deleteFile();
    }
};

static Release0340SoundFileMigrationTests release0340SoundFileMigrationTests;

class Release0340VelocityToCutoffTests final : public juce::UnitTest
{
public:
    Release0340VelocityToCutoffTests() : juce::UnitTest("0.34.0: Velocity to Cutoff opens a Ladder in slot 2, leaves a Crusher in slot 1 alone", "Parameters") {}

    void runTest() override
    {
        using namespace r340p;
        beginTest("A Crusher in slot 1 and a closed Ladder in slot 2: Velocity to Cutoff opens the Ladder");
        {
            auto probe = std::make_unique<SynthAudioProcessor>();
            expect(typeNamed(*probe, "pA.p1", "Crusher") > 0 && typeNamed(*probe, "pA.p2", "Ladder") > 0, "Crusher and Ladder are filter slot types");
            const auto closed = render("Crusher", "Ladder", 0.15f, 0.0f);
            const auto opened = render("Crusher", "Ladder", 0.15f, 1.0f);
            expect(rms(closed) > 1.0e-4, "it plays (quietly, the Ladder nearly closed): " + juce::String(rms(closed)));
            expect(brightness(opened) > 1.5 * brightness(closed),
                   "brighter with Velocity to Cutoff: " + juce::String(brightness(opened)) + " against " + juce::String(brightness(closed)));
        }

        beginTest("A Crusher in slot 1 and nothing after it: Velocity to Cutoff changes nothing, sample for sample");
        {
            const auto without = render("Crusher", "Off", 0.0f, 0.0f);
            const auto with = render("Crusher", "Off", 0.0f, 1.0f);
            expect(rms(without) > 1.0e-3, "it plays: " + juce::String(rms(without)));
            expect(largestDifference(without, with) < 1.0e-6, "the Crusher's first setting untouched: " + juce::String(largestDifference(without, with)));
        }
    }
};

static Release0340VelocityToCutoffTests release0340VelocityToCutoffTests;

class Release0340HostNamesTests final : public juce::UnitTest
{
public:
    Release0340HostNamesTests() : juce::UnitTest("0.34.0: the host's names in the cards' words", "Parameters") {}

    void runTest() override
    {
        using namespace r340p;
        beginTest("Layer Volume, Amp Env, Filter Env, Env Amount, Layer Env, FX Mix, Arp Rotate; the layer mode's Layer");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto name = [&synth](const juce::String& id) { auto* p = parameterOf(*synth, id); return p != nullptr ? p->getName(128) : "(no " + id + ")"; };
        expectEquals(name("pA.mix.level"), juce::String("A Layer Volume"));
        expectEquals(name("pB.mix.level"), juce::String("B Layer Volume"));
        expectEquals(name("pA.mix.pan"), juce::String("A Layer Pan"));
        expectEquals(name("pA.mix.transpose"), juce::String("A Layer Transpose"));
        expectEquals(name("pA.mix.fine"), juce::String("A Layer Fine"));
        expectEquals(name("pA.env1.attack"), juce::String("A Amp Env Attack"));
        expectEquals(name("pA.env2.decay"), juce::String("A Filter Env Decay"));
        expectEquals(name("pA.env3.attack"), juce::String("A Env 3 Attack"));
        expectEquals(name("pB.genv.attack"), juce::String("B Layer Env Attack"));
        expectEquals(name("pA.voice.env2ToP1"), juce::String("A Filter Env Amount")); // 0.43.0: whose amount
        expectEquals(name("pA.voice.velToP1"), juce::String("A Velocity to Cutoff"));
        expectEquals(name("pA.voice.env2Target"), juce::String("A Filter Env Target"));
        expectEquals(name("part.detune"), juce::String("Layer Detune"));
        expectEquals(name("part.spread"), juce::String("Layer Spread"));
        expectEquals(name("part.balance"), juce::String("Layer Balance"));
        expectEquals(name(ids::volumeFx), juce::String("FX Mix"));
        expectEquals(name(ids::arpOffset), juce::String("Arp Rotate"));
        if (auto* mode = dynamic_cast<juce::AudioParameterChoice*>(parameterOf(*synth, "part.mode")))
            expectEquals(mode->choices.joinIntoString("|"), juce::String("Layer|Split|Velocity"));
        else
            expect(false, "part.mode is a choice");

        beginTest("FM2's two Fines apart: the slot's Fine and FM2's Ratio Fine");
        const int fm2 = typeNamed(*synth, "pA.g1", "FM2");
        expect(fm2 > 0, "FM2 is a source type");
        setType(*synth, "pA.g1", fm2);
        juce::StringArray names;
        for (int k = 1; k <= pv3::genericParameterCount; ++k)
            names.add(name("pA.g1.p" + juce::String(k)));
        expect(names.contains("A Source 1 Ratio Fine"), "FM2's own: " + names.joinIntoString(", "));
        expect(! names.contains("A Source 1 FM2 Fine"), "no longer named after the slot's Fine");
        expectEquals(name("pA.g1.fine"), juce::String("A Source 1 Fine"), "the slot's own Fine");

        beginTest("The Matrix in the same words: sources Amp Env, Filter Env, Layer Env; targets Amp Env Times, Filter Env Times");
        const auto sources = pv3::modSourceNames();
        expect(sources.contains("Amp Env") && sources.contains("Filter Env") && sources.contains("Env 3") && sources.contains("Layer Env"),
               sources.joinIntoString(", "));
        expect(! sources.contains("Env 1") && ! sources.contains("Layer env"), "the older words gone from the list");
        const auto targets = pv3::modDestinationNames();
        expect(targets.contains("Amp Env Times") && targets.contains("Filter Env Times") && targets.contains("Env 3 Times"), "the envelopes' Times");
        expect(targets.contains("Voice Level") && targets.contains("Voice Pitch"), "the voice's targets in the standard words (0.43.0)");
    }
};

static Release0340HostNamesTests release0340HostNamesTests;
