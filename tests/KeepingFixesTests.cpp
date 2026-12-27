// Keeping (0.9.3, TODO 60 and the keeping paper's host preset field): a saved sound whose library instrument is not
// installed is named so; a project's saved sound whose file is gone keeps the file's path, so the project finds it
// again when it comes back; after a saved sound loads, the host's preset field names it, not the last factory sound.
// Each test was run before its repair and seen failing. One UnitTest class each, the processors on the heap.

#include <cmath>
#include <memory>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "parameters/v3/SlotParameters.h"
#include "interface/Pictures.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/UserLibrary.h"

namespace
{
    int factoryNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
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

    /** A folder of the test's own for My Sounds, gone again at the end. */
    struct OwnMySounds
    {
        juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth keeping 093 test");
        OwnMySounds()
        {
            (void) folder.deleteRecursively();
            coolsynth::presets::MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        }
        ~OwnMySounds()
        {
            coolsynth::presets::MySounds::setFolderForTesting({});
            (void) folder.deleteRecursively();
        }
    };
}

class SavedSoundNotInstalledTests final : public juce::UnitTest
{
public:
    SavedSoundNotInstalledTests() : juce::UnitTest("Keeping (0.9.3): a saved sound whose instrument is not installed is named so (TODO 60)", "CoolSynth") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        const OwnMySounds own;
        beginTest("A saved Steinway Grand with no library: its file names the missing instrument");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(factoryNamed("Steinway Grand"));
        expect(synth->saveMySound("My Steinway", false) == SynthAudioProcessor::SaveResult::saved, "saved");
        synth->setCurrentProgram(factoryNamed("Reese"));
        expect(synth->saveMySound("My Reese", false) == SynthAudioProcessor::SaveResult::saved, "saved");
        auto& library = sv3::SampleLibrary::instance();
        const auto root = library.root();
        const auto nowhere = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth no library 093");
        (void) nowhere.createDirectory();
        library.setRoot(nowhere);
        const auto steinwayFile = coolsynth::presets::MySounds::fileFor("My Steinway");
        if (const auto xml = juce::parseXML(steinwayFile))
            expectEquals(SynthAudioProcessor::missingInstrumentIn(*xml), juce::String("Steinway Grand"), "the instrument named from the file");
        if (const auto xml = juce::parseXML(coolsynth::presets::MySounds::fileFor("My Reese")))
            expectEquals(SynthAudioProcessor::missingInstrumentIn(*xml), juce::String(), "a saved sound with no instrument");
        library.setRoot(root);
        (void) nowhere.deleteRecursively();
    }
};

static SavedSoundNotInstalledTests savedSoundNotInstalledTests;

class MissingFileKeptTests final : public juce::UnitTest
{
public:
    MissingFileKeptTests() : juce::UnitTest("Keeping (0.9.3): a project keeps a missing saved sound's path (TODO 60)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const OwnMySounds own;
        beginTest("The file gone: named (file missing), its path saved again; the file back: found, named as saved");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(factoryNamed("Reese"));
        expect(synth->saveMySound("Kept Path", false) == SynthAudioProcessor::SaveResult::saved);
        const auto file = coolsynth::presets::MySounds::fileFor("Kept Path");
        expect(synth->loadMySound(file), "loaded whole");
        const auto first = stateOf(*synth);
        const auto away = file.getSiblingFile("Kept Path.away");
        expect(file.moveFileTo(away), "the file moved away");

        auto missing = std::make_unique<SynthAudioProcessor>();
        missing->setStateInformation(first.getData(), static_cast<int>(first.getSize()));
        expectEquals(missing->getPatchName(), juce::String("Kept Path (file missing)"));
        const auto second = stateOf(*missing);
        const auto xml = xmlOf(second);
        expect(xml != nullptr);
        if (xml != nullptr)
        {
            expectEquals(xml->getStringAttribute("mySound"), file.getFullPathName(), "the whole sound's path kept");
            expectEquals(xml->getStringAttribute("layerAFile"), file.getFullPathName(), "layer A's path kept");
        }

        expect(away.moveFileTo(file), "the file back");
        auto found = std::make_unique<SynthAudioProcessor>();
        found->setStateInformation(second.getData(), static_cast<int>(second.getSize()));
        expectEquals(found->getPatchName(), juce::String("Kept Path"), "named as saved again");
        expect(found->layerSound(0).mySound == file, "layer A plays the file again");
        expectEquals(found->layerSound(0).name, juce::String("Kept Path"));

        beginTest("A saved sound in layer B whose file is gone keeps its path too");
        synth->setCurrentProgram(factoryNamed("Moog Bass"));
        expect(synth->loadMySoundIntoLayer(file, 1));
        const auto two = stateOf(*synth);
        expect(file.moveFileTo(away));
        auto b = std::make_unique<SynthAudioProcessor>();
        b->setStateInformation(two.getData(), static_cast<int>(two.getSize()));
        expectEquals(b->layerSound(1).name, juce::String("Kept Path (file missing)"));
        if (const auto x = xmlOf(stateOf(*b)))
            expectEquals(x->getStringAttribute("layerBFile"), file.getFullPathName(), "layer B's path kept");
        (void) away.moveFileTo(file);
    }
};

static MissingFileKeptTests missingFileKeptTests;

class HostPresetFieldTests final : public juce::UnitTest
{
public:
    HostPresetFieldTests() : juce::UnitTest("Keeping (0.9.3): the host's preset field after a saved sound loads", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        const OwnMySounds own;
        beginTest("A saved sound: the host's program is the list's last, named for it; the factory's numbers unmoved");
        struct Host final : juce::AudioProcessorListener
        {
            int programs = 0;
            void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
            void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& details) override
            {
                if (details.programChanged)
                    ++programs;
            }
        };
        const int factory = coolsynth::presets::getFactoryPresetCount();
        auto synth = std::make_unique<SynthAudioProcessor>();
        Host host;
        synth->addListener(&host);
        synth->setCurrentProgram(factoryNamed("Reese"));
        (void) synth->tellHostOfProgram();
        expect(synth->saveMySound("Field Test", false) == SynthAudioProcessor::SaveResult::saved);
        expect(synth->loadMySound(coolsynth::presets::MySounds::fileFor("Field Test")));
        expect(synth->tellHostOfProgram(), "the host told of the saved sound");
        logMessage("programs " + juce::String(synth->getNumPrograms()) + ", current " + juce::String(synth->getCurrentProgram())
                   + " named " + synth->getProgramName(synth->getCurrentProgram()));
        expect(synth->getProgramName(synth->getCurrentProgram()).contains("Field Test"),
               "the field names the saved sound: " + synth->getProgramName(synth->getCurrentProgram()));
        expect(! synth->getProgramName(synth->getCurrentProgram()).contains("Reese"), "not the last factory sound");
        expect(synth->getProgramName(factoryNamed("Reese")).contains("Reese"), "the factory's numbers stay theirs (K17)");

        beginTest("The host choosing the saved sound's entry loads nothing and is told the program back");
        synth->setCurrentProgram(factoryNamed("Supersaw"));
        (void) synth->tellHostOfProgram();
        const int told = host.programs;
        synth->setCurrentProgram(factory); // the list's last, chosen in the host while a factory sound plays
        expectEquals(synth->getPatchName(), juce::String("Supersaw"), "nothing loaded");
        expect(synth->tellHostOfProgram() && host.programs == told + 1, "the host told its field is Supersaw still");
        expectEquals(synth->getCurrentProgram(), factoryNamed("Supersaw"));
        synth->removeListener(&host);
    }
};

static HostPresetFieldTests hostPresetFieldTests;

// K15 (0.9.6, WP21): a Sample slot whose own file is not there is named missing by the processor, with its path.
class MissingFileMarkTests final : public juce::UnitTest
{
public:
    MissingFileMarkTests() : juce::UnitTest("Keeping (0.9.6): a missing sample file is named missing, with its path (K15)", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A file not there: the processor names its path; put back, nothing missing");
        auto synth = std::make_unique<SynthAudioProcessor>();
        namespace pv3 = coolsynth::parameters::v3;
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(
                pv3::typeParameterId({ pv3::Part::a, pv3::SlotKind::generator, 1 }))))
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
        const juce::String nameText = "CoolSynth K15 test/gone.wav";
        const auto path = coolsynth::synth::v3::UserLibrary::instance().folder().getChildFile(nameText);
        path.getParentDirectory().deleteRecursively();
        synth->setUserFile(0, 1, nameText);
        expectEquals(synth->missingUserFile(0, 1), path.getFullPathName(), "the processor names the path");
        synth->followMissingFiles(true); // the processor's once-a-second look, as its timer makes it

        // put back: nothing missing
        path.getParentDirectory().createDirectory();
        juce::AudioBuffer<float> one(1, 4410);
        one.clear();
        if (auto out = path.createOutputStream())
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> stream(out.release());
            auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(44100.0).withNumChannels(1).withBitsPerSample(16));
            if (writer != nullptr)
                (void) writer->writeFromAudioSampleBuffer(one, 0, one.getNumSamples());
        }
        expect(synth->missingUserFile(0, 1).isEmpty(), "found: nothing missing");
        synth->followMissingFiles(true); // the processor's once-a-second look, now
        path.getParentDirectory().deleteRecursively();
        synth->setUserFile(0, 1, {});
        synth.reset();
    }
};

static MissingFileMarkTests missingFileMarkTests;

/** 0.9.6, TODO 45: the SVF's screen draws its own low-pass and its Character. */
class SvfScreenTests final : public juce::UnitTest
{
public:
    SvfScreenTests() : juce::UnitTest("Keeping (0.9.6): the SVF's own screen (TODO 45)", "CoolSynth") {}

    void runTest() override
    {
        namespace screens = coolsynth::ui::screens;
        beginTest("The SVF's low-pass its own 12 dB slope, not the ladder's LP24; a SID Character moves its screen");
        const auto yAt = [](const juce::Path& p, float x)
        {
            float best = 1.0e9f, y = 0.0f;
            for (juce::Path::Iterator i(p); i.next();)
            {
                using It = juce::Path::Iterator;
                const auto end = i.elementType == It::cubicTo ? juce::Point<float>(i.x3, i.y3)
                               : i.elementType == It::quadraticTo ? juce::Point<float>(i.x2, i.y2) : juce::Point<float>(i.x1, i.y1);
                if (i.elementType != It::closePath)
                    if (const float d = std::abs(end.x - x); d < best)
                    {
                        best = d;
                        y = end.y;
                    }
            }
            return y;
        };
        const float place = 0.6f, r = 0.1f;
        const auto svf = screens::filter("LP", place, r, 0.0f, false), ladder = screens::filter("LP", place, r, 0.0f, true);
        // past the corner: 12 dB an octave against 24, the SVF's line higher (less far down)
        // the corner where the screens put a cutoff (cornerOf); both are their real responses since 0.9.7 (WP23)
        const float corner = 34.0f + (place - screens::example::svfCutoff) * 33.0f / (screens::example::ladderCutoff - screens::example::svfCutoff);
        logMessage("10 units past the corner (two octaves): SVF y " + juce::String(yAt(svf, corner + 10.0f), 1) + ", ladder y " + juce::String(yAt(ladder, corner + 10.0f), 1));
        expect(yAt(svf, corner + 10.0f) < yAt(ladder, corner + 10.0f) - 5.0f, "the SVF falls slower");
        const auto clean = screens::filter("LP", 1.0f, r, 0.0f, false, 0, 0.5f);
        const auto sid8580 = screens::filter("LP", 1.0f, r, 0.0f, false, 2, 0.5f);
        const auto sid6581 = screens::filter("LP", 0.5f, 0.6f, 0.0f, false, 1, 0.5f);
        expect(! (clean == sid8580), "the 8580 holds its cutoff under 12.5 kHz: its picture differs at the top");
        expect(! (screens::filter("LP", 0.5f, 0.6f, 0.0f, false, 0, 0.5f) == sid6581), "the 6581's curve and steps");
        expect(yAt(sid8580, 69.0f) > yAt(clean, 69.0f), "the 8580 darker at the top"); // x 69: 16 kHz, under half the rate (both are 0 there, 0.9.7)
    }
};

static SvfScreenTests svfScreenTests;
