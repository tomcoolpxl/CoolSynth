#pragma once

#include "SettingsStore.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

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

    /** Why the app cannot be heard (U2): "No audio output: no device is open" when no device is open, "... the device
        stopped" when one is open and not playing, "... no output channels are on" when none is active;
        empty while a device plays on an output. blocksArriving: the app's sound blocks are still asked for, so the device
        plays whatever its own flag says (D562: JUCE's ALSA device says "not playing" for good after one late buffer). */
    juce::String noSoundOutputWords(juce::AudioDeviceManager& deviceManager, bool blocksArriving = false);
    /** The device in use as Preferences names it (U2): "48.0 kHz · 128 samples · Windows Audio · Speakers", or
        noSoundOutputWords. */
    juce::String soundOutputWords(juce::AudioDeviceManager& deviceManager, bool blocksArriving = false);

    juce::String formatSampleRateHz(double sampleRateHz);
    juce::String formatBufferSizeSamples(int bufferSizeSamples);
}
