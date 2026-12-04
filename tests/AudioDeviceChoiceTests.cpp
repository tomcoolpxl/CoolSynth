// The app's audio device on a first start (docs/design/LATENCY.md, "The app opens WASAPI shared"): with no saved choice
// it prefers Windows Audio's low-latency mode, then its exclusive mode, then the shared one, and asks for 128 samples;
// a mode whose device does not open gives way to the next, without a dialog; a saved choice is never overridden.
// Played on stand-in device types named as JUCE's WASAPI ones, so no real device is opened.

#include <memory>

#include <juce_audio_devices/juce_audio_devices.h>

#include "standalone/SettingsStore.h"
#include "standalone/StandaloneAudioSupport.h"

namespace
{
    struct StandInDevice final : juce::AudioIODevice
    {
        StandInDevice(const juce::String& type, bool opens) : juce::AudioIODevice("Speakers", type), works(opens) {}
        juce::StringArray getOutputChannelNames() override { return { "Left", "Right" }; }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 64, 128, 256, 441, 512 }; }
        int getDefaultBufferSize() override { return 441; }
        juce::String open(const juce::BigInteger&, const juce::BigInteger& outputs, double rate, int size) override
        {
            if (! works)
                return "this mode does not open here";
            opened = true;
            active = outputs;
            sampleRate = rate > 0.0 ? rate : 48000.0;
            bufferSize = size > 0 ? size : 441;
            return {};
        }
        void close() override { opened = false; }
        bool isOpen() override { return opened; }
        void start(juce::AudioIODeviceCallback*) override {}
        void stop() override {}
        bool isPlaying() override { return opened; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return bufferSize; }
        double getCurrentSampleRate() override { return sampleRate; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override { return active; }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }

        bool works;
        bool opened = false;
        juce::BigInteger active;
        double sampleRate = 48000.0;
        int bufferSize = 441;
    };

    struct StandInType final : juce::AudioIODeviceType
    {
        StandInType(const juce::String& name, bool opens) : juce::AudioIODeviceType(name), works(opens) {}
        void scanForDevices() override {}
        juce::StringArray getDeviceNames(bool wantInputNames) const override { return wantInputNames ? juce::StringArray() : juce::StringArray { "Speakers" }; }
        int getDefaultDeviceIndex(bool) const override { return 0; }
        int getIndexOfDevice(juce::AudioIODevice* device, bool asInput) const override { return device != nullptr && ! asInput ? 0 : -1; }
        bool hasSeparateInputsAndOutputs() const override { return true; }
        juce::AudioIODevice* createDevice(const juce::String& output, const juce::String&) override
        {
            return output.isNotEmpty() ? new StandInDevice(getTypeName(), works) : nullptr;
        }
        bool works;
    };

    /** A device manager with the three WASAPI modes and DirectSound as stand-ins, the shared mode open first, as JUCE's
        standalone holder leaves it before CoolSynth chooses. */
    std::unique_ptr<juce::AudioDeviceManager> managerWith(bool lowLatencyOpens, bool exclusiveOpens, bool sharedOpens = true)
    {
        auto manager = std::make_unique<juce::AudioDeviceManager>();
        manager->addAudioDeviceType(std::make_unique<StandInType>("Windows Audio", sharedOpens));
        manager->addAudioDeviceType(std::make_unique<StandInType>("Windows Audio (Exclusive Mode)", exclusiveOpens));
        manager->addAudioDeviceType(std::make_unique<StandInType>("Windows Audio (Low Latency Mode)", lowLatencyOpens));
        manager->addAudioDeviceType(std::make_unique<StandInType>("DirectSound", true));
        (void) manager->initialise(0, 2, nullptr, true);
        return manager;
    }
}

class AudioDeviceChoiceTests final : public juce::UnitTest
{
public:
    AudioDeviceChoiceTests() : juce::UnitTest("Audio device on a first start", "Audio") {}

    void runTest() override
    {
        namespace cs = coolsynth::standalone;
        juce::PropertySet empty;
        const cs::StandaloneSettingsStore firstStart(empty);

        beginTest("a_first_start_takes_the_low_latency_mode_at_128_samples");
        {
            auto manager = managerWith(true, true);
            expectEquals(manager->getCurrentAudioDeviceType(), juce::String("Windows Audio"), "JUCE's own start");
            const auto result = cs::maybeApplyPreferredAudioBackend(*manager, &firstStart);
            expectEquals(result.activeBackendName, juce::String("Windows Audio (Low Latency Mode)"));
            expect(manager->getCurrentAudioDevice() != nullptr);
            expectEquals(manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples(), 128, "128 samples asked for");
        }

        beginTest("a_mode_that_does_not_open_gives_way_to_the_next");
        {
            auto manager = managerWith(false, true);
            const auto result = cs::maybeApplyPreferredAudioBackend(*manager, &firstStart);
            expectEquals(result.activeBackendName, juce::String("Windows Audio (Exclusive Mode)"));
            expectEquals(manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples(), 128);

            auto shared = managerWith(false, false);
            const auto last = cs::maybeApplyPreferredAudioBackend(*shared, &firstStart);
            expectEquals(last.activeBackendName, juce::String("Windows Audio"), "both fail: the shared mode");
            expect(shared->getCurrentAudioDevice() != nullptr, "and it plays");

            auto none = managerWith(false, false, false);
            const auto fallback = cs::maybeApplyPreferredAudioBackend(*none, &firstStart);
            expectEquals(fallback.activeBackendName, juce::String("DirectSound"), "no Windows Audio at all: DirectSound");
        }

        beginTest("a_saved_choice_is_never_overridden");
        {
            juce::PropertySet saved;
            saved.setValue("audioSetup", "<DEVICESETUP deviceType=\"Windows Audio\" audioOutputDeviceName=\"Speakers\" audioDeviceRate=\"44100\" audioDeviceBufferSize=\"441\"/>");
            const cs::StandaloneSettingsStore store(saved);
            auto manager = managerWith(true, true);
            const auto before = manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples();
            const auto result = cs::maybeApplyPreferredAudioBackend(*manager, &store);
            expect(result.persistedAudioSetupFound);
            expectEquals(manager->getCurrentAudioDeviceType(), juce::String("Windows Audio"), "the saved mode kept");
            expectEquals(manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples(), before, "and its size");
        }
    }
};

static AudioDeviceChoiceTests audioDeviceChoiceTests;
