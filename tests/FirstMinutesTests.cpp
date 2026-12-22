// The first minutes (0.9.3, docs/design/interface-packages/WP15-ux-review-first-minutes.md): U2, no sound output said
// by the app's words; U6, a soloed layer ended by a whole load. Each test was run before its repair and seen failing.
// Group "Interface"; one UnitTest class each, the processors and editors on the heap (MSVC Debug frames).

#include <memory>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "presets/FactoryPresets.h"
#include "standalone/StandaloneAudioSupport.h"

namespace
{
    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    struct PlayingDevice final : juce::AudioIODevice
    {
        PlayingDevice() : juce::AudioIODevice("Speakers", "Windows Audio") {}
        juce::StringArray getOutputChannelNames() override { return { "Left", "Right" }; }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 128 }; }
        int getDefaultBufferSize() override { return 128; }
        juce::String open(const juce::BigInteger&, const juce::BigInteger& outputs, double, int) override
        {
            opened = true;
            active = outputs;
            return {};
        }
        void close() override { opened = false; }
        bool isOpen() override { return opened; }
        void start(juce::AudioIODeviceCallback*) override { playing = true; }
        void stop() override { playing = false; }
        bool isPlaying() override { return opened && playing; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return 128; }
        double getCurrentSampleRate() override { return 48000.0; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override { return active; }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
        bool opened = false, playing = false;
        juce::BigInteger active;
    };

    struct PlayingType final : juce::AudioIODeviceType
    {
        PlayingType() : juce::AudioIODeviceType("Windows Audio") {}
        void scanForDevices() override {}
        juce::StringArray getDeviceNames(bool inputs) const override { return inputs ? juce::StringArray() : juce::StringArray { "Speakers" }; }
        int getDefaultDeviceIndex(bool) const override { return 0; }
        int getIndexOfDevice(juce::AudioIODevice* d, bool asInput) const override { return d != nullptr && ! asInput ? 0 : -1; }
        bool hasSeparateInputsAndOutputs() const override { return true; }
        juce::AudioIODevice* createDevice(const juce::String& output, const juce::String&) override
        {
            return output.isNotEmpty() ? new PlayingDevice() : nullptr;
        }
    };
}

class NoSoundOutputTests final : public juce::UnitTest
{
public:
    NoSoundOutputTests() : juce::UnitTest("First minutes (0.9.3): no sound output is said (U2)", "Interface") {}

    void runTest() override
    {
        namespace cs = coolsynth::standalone;
        beginTest("The app's words: a device manager with no device has no output; one that plays has");
        {
            juce::AudioDeviceManager none;
            const auto words = cs::noSoundOutputWords(none);
            logMessage("no device: " + words);
            expect(words.startsWith("No audio output"), "no device: said, " + words);
            expect(cs::soundOutputWords(none) == words, "Preferences' line says the same");

            juce::AudioDeviceManager playing;
            playing.addAudioDeviceType(std::make_unique<PlayingType>());
            (void) playing.initialise(0, 2, nullptr, true);
            juce::AudioSourcePlayer silence;
            playing.addAudioCallback(&silence);
            expect(playing.getCurrentAudioDevice() != nullptr, "the stand-in device opens");
            expect(cs::noSoundOutputWords(playing).isEmpty(), "a device that plays: nothing to say, " + cs::noSoundOutputWords(playing));
            const auto named = cs::soundOutputWords(playing);
            logMessage("Preferences says: " + named);
            expect(named.contains("Speakers") && named.contains("48.0 kHz") && named.contains("128 samples"), "Preferences names the device: " + named);
            // D562: Linux's ALSA device says "not playing" after one late buffer and plays on; blocks still coming win
            auto* stub = dynamic_cast<PlayingDevice*>(playing.getCurrentAudioDevice());
            expect(stub != nullptr, "the stand-in device is ours");
            if (stub != nullptr)
            {
                stub->playing = false;
                expect(cs::noSoundOutputWords(playing).startsWith("No audio output"), "its flag says stopped, no blocks: said");
                expect(cs::noSoundOutputWords(playing, true).isEmpty(), "its flag says stopped, blocks still come: nothing to say");
                expect(cs::soundOutputWords(playing, true).contains("Speakers"), "Preferences names the device then");
                stub->playing = true;
            }
            playing.removeAudioCallback(&silence);
            playing.closeAudioDevice();
            expect(cs::noSoundOutputWords(playing).startsWith("No audio output"), "the device gone: said again");
        }
    }
};

static NoSoundOutputTests noSoundOutputTests;

class SoloShownTests final : public juce::UnitTest
{
public:
    SoloShownTests() : juce::UnitTest("First minutes (0.9.3): solo with the lid closed (U6)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A whole load ends solo, so the sound loaded is heard");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->getViewState().lidOpen = false;
        synth->getViewState().playOpen = true; // 0.32.0 (D647): the Editor hidden is the Play view
        int both = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && both < 0; ++i)
            if (SynthAudioProcessor::isCombination(i))
                both = i;
        expect(both >= 0, "a sound of both layers");
        synth->loadSound(both);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        synth->setSoloLayer(1);
        panel->frameNow();
        synth->loadSound(presetNamed("Reese"));
        expectEquals(synth->soloLayer(), -1, "no layer soloed after a whole load");
        panel->frameNow();
        expect(! panel->board().roomLine().containsIgnoreCase("solo"), "the room line without it");
        synth->setSoloLayer(0);
        synth->setCurrentProgram(both);
        expectEquals(synth->soloLayer(), -1, "a host's program change too");
    }
};

static SoloShownTests soloShownTests;
