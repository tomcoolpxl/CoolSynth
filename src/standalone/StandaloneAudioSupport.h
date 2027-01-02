#pragma once

#include "SettingsStore.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

#include <vector>

namespace coolsynth::standalone
{
    inline constexpr char preferredWasapiSharedType[] = "Windows Audio";
    // A first start, with no saved choice, tries these in turn and asks for 128 samples (docs/design/LATENCY.md): the
    // shared mode runs at the device's own period whatever size is asked, about 10 ms.
    inline constexpr char wasapiLowLatencyType[] = "Windows Audio (Low Latency Mode)";
    inline constexpr char wasapiExclusiveType[] = "Windows Audio (Exclusive Mode)";
    inline constexpr int preferredBufferSizeSamples = 128;
    inline constexpr char fallbackDirectSoundType[] = "DirectSound";
    inline constexpr char audioSetupPropertyKey[] = "audioSetup";

    enum class AudioDeviceStatus
    {
        managerUnavailable,
        noOutputDeviceAvailable,
        ready,
        fallbackConfigurationActive,
        rememberedConfigurationUnavailable,
    };

    struct AudioDeviceSnapshot
    {
        bool runningInStandalone = false;
        bool hasCurrentDevice = false;
        bool hasActiveOutput = false;
        bool persistedConfigurationFound = false;
        bool currentMatchesPersistedConfiguration = false;
        AudioDeviceStatus status = AudioDeviceStatus::managerUnavailable;

        juce::String backendName;
        juce::String outputDeviceName;
        double sampleRateHz = 0.0;
        int bufferSizeSamples = 0;

        PersistedAudioSelection persistedSelection;
        juce::String statusMessage;
    };

    struct BackendSelectionResult
    {
        bool persistedAudioSetupFound = false;
        bool preferredBackendAvailable = false;
        bool preferredBackendApplied = false;
        bool fallbackBackendApplied = false;
        juce::String initialBackendName;
        juce::String activeBackendName;
    };

    bool isStandaloneRuntimeAvailable() noexcept;
    juce::AudioDeviceManager* getStandaloneAudioDeviceManager() noexcept;
    juce::PropertySet* getStandaloneSettings() noexcept;

    AudioDeviceSnapshot captureCurrentAudioDeviceSnapshot();
    AudioDeviceSnapshot captureAudioDeviceSnapshot(const juce::AudioDeviceManager& deviceManager,
                                                   const StandaloneSettingsStore* settingsStore = nullptr);

    BackendSelectionResult maybeApplyPreferredAudioBackend(juce::AudioDeviceManager& deviceManager,
                                                           const StandaloneSettingsStore* settingsStore);

    /** A stereo pair of the device's outputs: its first channel, counted from 0, and its name, "3/4", with the device's
        own names where they say more than a number ("3/4 · Phones L + Phones R"). */
    struct OutputPair
    {
        int first = 0;
        juce::String name;
    };
    /** The pairs to choose from: none for a device with one or two outputs; an odd last output is in no pair. */
    std::vector<OutputPair> outputPairs(juce::AudioIODevice* device);
    /** The pair the device plays on, by its first channel from 0; -1 when it plays on anything else. */
    int outputPairInUse(juce::AudioIODevice* device);
    /** Exactly these two outputs on, and no others. JUCE hands the sound only the outputs that are on, so the synth's
        left and right go to them whatever their numbers. Always set outright, never left to JUCE's default: its count
        of default outputs follows the last setup, and one left with no output on would stay silent. */
    void useOutputPair(juce::AudioDeviceManager::AudioDeviceSetup& setup, int first);
    /** A chosen pair the device does not have gives way to the first pair, and so does a setup with no output on. True
        when it did. Outputs chosen otherwise, one alone or four, stay while the device has them. At the start give the
        saved setup it was opened from: by then the manager knows only the outputs that came on. */
    bool replaceMissingOutputPair(juce::AudioDeviceManager& deviceManager, const juce::XmlElement* saved = nullptr);

    /** replaceMissingOutputPair at every change of the device while the app runs: reopened with fewer outputs, or
        unplugged and another in its place. Made and gone on the message thread, before the device manager goes. */
    class OutputPairKeeper final : private juce::ChangeListener
    {
    public:
        explicit OutputPairKeeper(juce::AudioDeviceManager& manager);
        ~OutputPairKeeper() override;

    private:
        void changeListenerCallback(juce::ChangeBroadcaster*) override;

        juce::AudioDeviceManager& deviceManager;
        juce::String silent; // the device that gave no output on its first pair either
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OutputPairKeeper)
    };

    /** Why the app cannot be heard (U2): "No audio output: no device is open" when no device is open, "... the device
        stopped" when one is open and not playing, "... no output channels are on" when none is active;
        empty while a device plays on an output. blocksArriving: the app's sound blocks are still asked for, so the device
        plays whatever its own flag says (D562: JUCE's ALSA device says "not playing" for good after one late buffer). */
    juce::String noSoundOutputWords(juce::AudioDeviceManager& deviceManager, bool blocksArriving = false);
    /** The device in use as Preferences names it (U2): "48.0 kHz · 128 samples · Windows Audio · Speakers", with
        " · outputs 3/4" after it when it plays on another pair than the first, or noSoundOutputWords. */
    juce::String soundOutputWords(juce::AudioDeviceManager& deviceManager, bool blocksArriving = false);

    juce::String formatSampleRateHz(double sampleRateHz);
    juce::String formatBufferSizeSamples(int bufferSizeSamples);
}
