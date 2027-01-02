#include "StandaloneAudioSupport.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#if JucePlugin_Build_Standalone
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace coolsynth::standalone
{
    namespace
    {
       #if JucePlugin_Build_Standalone
        juce::StandalonePluginHolder* getStandalonePluginHolder() noexcept
        {
            return juce::StandalonePluginHolder::getInstance();
        }
       #endif
    }

    bool isStandaloneRuntimeAvailable() noexcept
    {
        return juce::JUCEApplicationBase::isStandaloneApp()
            && getStandaloneAudioDeviceManager() != nullptr;
    }

    juce::AudioDeviceManager* getStandaloneAudioDeviceManager() noexcept
    {
       #if JucePlugin_Build_Standalone
        if (auto* holder = getStandalonePluginHolder())
            return &holder->deviceManager;
       #endif

        return nullptr;
    }

    juce::PropertySet* getStandaloneSettings() noexcept
    {
       #if JucePlugin_Build_Standalone
        if (auto* holder = getStandalonePluginHolder())
            return holder->settings.get();
       #endif

        return nullptr;
    }

    AudioDeviceSnapshot captureCurrentAudioDeviceSnapshot()
    {
        if (auto* deviceManager = getStandaloneAudioDeviceManager())
            return captureAudioDeviceSnapshot(*deviceManager, getStandaloneSettingsStore());

        AudioDeviceSnapshot snapshot;
        snapshot.runningInStandalone = juce::JUCEApplicationBase::isStandaloneApp();
        snapshot.statusMessage = snapshot.runningInStandalone ? "Audio device manager unavailable" : "Not running in standalone mode";
        return snapshot;
    }

    AudioDeviceSnapshot captureAudioDeviceSnapshot(const juce::AudioDeviceManager& deviceManager,
                                                   const StandaloneSettingsStore* settingsStore)
    {
        AudioDeviceSnapshot snapshot;
        snapshot.runningInStandalone = juce::JUCEApplicationBase::isStandaloneApp();
        snapshot.backendName = deviceManager.getCurrentAudioDeviceType();

        if (settingsStore != nullptr)
        {
            if (auto persisted = settingsStore->loadPersistedAudioSelection())
            {
                snapshot.persistedConfigurationFound = true;
                snapshot.persistedSelection = *persisted;
            }
        }

        if (auto* currentDevice = deviceManager.getCurrentAudioDevice())
        {
            snapshot.hasCurrentDevice = true;
            snapshot.hasActiveOutput = currentDevice->getActiveOutputChannels().countNumberOfSetBits() > 0;
            snapshot.outputDeviceName = currentDevice->getName();
            snapshot.sampleRateHz = currentDevice->getCurrentSampleRate();
            snapshot.bufferSizeSamples = currentDevice->getCurrentBufferSizeSamples();
            
            if (snapshot.persistedConfigurationFound)
            {
                snapshot.currentMatchesPersistedConfiguration = 
                    snapshot.backendName == snapshot.persistedSelection.deviceTypeName &&
                    snapshot.outputDeviceName == snapshot.persistedSelection.outputDeviceName &&
                    juce::approximatelyEqual(snapshot.sampleRateHz, snapshot.persistedSelection.sampleRateHz) &&
                    snapshot.bufferSizeSamples == snapshot.persistedSelection.bufferSizeSamples;
            }

            if (!snapshot.hasActiveOutput)
            {
                snapshot.statusMessage = "Device open with no active output channels";
            }
        }

        if (!snapshot.runningInStandalone)
        {
            snapshot.status = AudioDeviceStatus::managerUnavailable;
            snapshot.statusMessage = "Not running in standalone mode";
        }
        else if (snapshot.hasActiveOutput)
        {
            snapshot.status = (snapshot.persistedConfigurationFound && !snapshot.currentMatchesPersistedConfiguration)
                ? AudioDeviceStatus::fallbackConfigurationActive
                : AudioDeviceStatus::ready;
            
            if (snapshot.statusMessage.isEmpty())
                snapshot.statusMessage = "Ready";
        }
        else if (snapshot.persistedConfigurationFound)
        {
            snapshot.status = AudioDeviceStatus::rememberedConfigurationUnavailable;
            snapshot.statusMessage = "Remembered configuration unavailable";
        }
        else
        {
            snapshot.status = AudioDeviceStatus::noOutputDeviceAvailable;
            snapshot.statusMessage = "No output device available";
        }

        return snapshot;
    }

    BackendSelectionResult maybeApplyPreferredAudioBackend(juce::AudioDeviceManager& deviceManager,
                                                           const StandaloneSettingsStore* settingsStore)
    {
        BackendSelectionResult result;
        result.initialBackendName = deviceManager.getCurrentAudioDeviceType();

        if (settingsStore != nullptr && settingsStore->hasPersistedAudioSetup())
        {
            result.persistedAudioSetupFound = true;
            result.activeBackendName = result.initialBackendName;
            return result;
        }

        const auto& availableTypes = deviceManager.getAvailableDeviceTypes();
        const auto has = [&](const char* name)
        {
            for (auto* type : availableTypes)
                if (type->getTypeName() == name)
                    return true;
            return false;
        };
        const bool hasDirectSound = has(fallbackDirectSoundType);
        result.preferredBackendAvailable = has(wasapiLowLatencyType) || has(wasapiExclusiveType) || has(preferredWasapiSharedType);

        // Windows Audio's low-latency mode, then its exclusive mode, then the shared one (LATENCY.md); a mode whose device
        // does not open gives way to the next, without a dialog. Each asks for 128 samples; a device that refuses the
        // size keeps its own.
        for (const char* mode : { wasapiLowLatencyType, wasapiExclusiveType, preferredWasapiSharedType })
        {
            if (! has(mode))
                continue;
            if (deviceManager.getCurrentAudioDeviceType() != mode || deviceManager.getCurrentAudioDevice() == nullptr)
                deviceManager.setCurrentAudioDeviceType(mode, false);
            if (deviceManager.getCurrentAudioDevice() == nullptr)
                continue;
            auto setup = deviceManager.getAudioDeviceSetup();
            if (setup.bufferSize != preferredBufferSizeSamples)
            {
                const auto own = setup;
                setup.bufferSize = preferredBufferSizeSamples;
                if (deviceManager.setAudioDeviceSetup(setup, false).isNotEmpty() || deviceManager.getCurrentAudioDevice() == nullptr)
                    (void) deviceManager.setAudioDeviceSetup(own, false);
            }
            if (deviceManager.getCurrentAudioDevice() != nullptr)
            {
                result.preferredBackendApplied = true;
                break;
            }
        }

        if (deviceManager.getCurrentAudioDevice() == nullptr && hasDirectSound)
        {
            deviceManager.setCurrentAudioDeviceType(fallbackDirectSoundType, false);
            result.fallbackBackendApplied = deviceManager.getCurrentAudioDevice() != nullptr;
        }

        result.activeBackendName = deviceManager.getCurrentAudioDeviceType();
        return result;
    }

    namespace
    {
        juce::String pairNumbers(int first) { return juce::String(first + 1) + "/" + juce::String(first + 2); }

        /** A channel's name that says more than "Output channel 3", "Out 3" or "3". */
        bool saysMore(const juce::String& name)
        {
            auto left = name.toLowerCase();
            for (const char* word : { "output", "channel", "out" })
                left = left.replace(word, "");
            return left.removeCharacters(" 0123456789.:#-_/()[]").isNotEmpty();
        }
    }

    std::vector<OutputPair> outputPairs(juce::AudioIODevice* device)
    {
        std::vector<OutputPair> pairs;
        if (device == nullptr)
            return pairs;
        const auto names = device->getOutputChannelNames();
        if (names.size() <= 2)
            return pairs;
        for (int first = 0; first + 1 < names.size(); first += 2)
        {
            auto name = pairNumbers(first);
            if (const auto left = names[first].trim(), right = names[first + 1].trim(); saysMore(left) && saysMore(right))
                name << juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) << left << " + " << right;
            pairs.push_back({ first, name });
        }
        return pairs;
    }

    int outputPairInUse(juce::AudioIODevice* device)
    {
        if (device == nullptr)
            return -1;
        const auto on = device->getActiveOutputChannels();
        const int first = on.findNextSetBit(0);
        return first >= 0 && first % 2 == 0 && on[first + 1] && on.countNumberOfSetBits() == 2 ? first : -1;
    }

    void useOutputPair(juce::AudioDeviceManager::AudioDeviceSetup& setup, int first)
    {
        setup.useDefaultOutputChannels = false;
        setup.outputChannels.clear();
        setup.outputChannels.setRange(std::max(0, first), 2, true);
    }

    bool replaceMissingOutputPair(juce::AudioDeviceManager& deviceManager, const juce::XmlElement* saved)
    {
        auto* device = deviceManager.getCurrentAudioDevice();
        if (device == nullptr)
            return false;
        // An output past the device's last is not on (JUCE's devices leave it out): of a pair none or one is left. One
        // output alone that was chosen so stays.
        const int there = device->getOutputChannelNames().size();
        const int on = device->getActiveOutputChannels().countNumberOfSetBits();
        if (there == 0 || on >= 2)
            return false;
        const auto chosen = deviceManager.createStateXml(); // what was chosen; the setup holds only what is on
        if (on == 1)
        {
            juce::BigInteger wanted;
            if (const auto* asked = saved != nullptr ? saved : chosen.get())
                wanted.parseString(asked->getStringAttribute("audioDeviceOutChans"), 2);
            if (there < 2 || wanted.getHighestBit() < there)
                return false;
        }
        auto setup = deviceManager.getAudioDeviceSetup();
        useOutputPair(setup, 0);
        // another device than the chosen one only stands in for it: the next start looks for the chosen one again
        const bool keep = chosen == nullptr || chosen->getStringAttribute("audioOutputDeviceName") == setup.outputDeviceName;
        if (deviceManager.setAudioDeviceSetup(setup, keep).isNotEmpty())
            return false;
        device = deviceManager.getCurrentAudioDevice();
        return device != nullptr && ! device->getActiveOutputChannels().isZero();
    }

    OutputPairKeeper::OutputPairKeeper(juce::AudioDeviceManager& manager) : deviceManager(manager)
    {
        deviceManager.addChangeListener(this);
    }

    OutputPairKeeper::~OutputPairKeeper()
    {
        deviceManager.removeChangeListener(this);
    }

    void OutputPairKeeper::changeListenerCallback(juce::ChangeBroadcaster*)
    {
        auto* device = deviceManager.getCurrentAudioDevice();
        if (device == nullptr)
        {
            silent.clear();
            return;
        }
        // a device that gives no output at all was asked once: asking is a change too, and would never end
        const auto shape = device->getTypeName() + "/" + device->getName() + "/" + juce::String(device->getOutputChannelNames().size());
        if (! device->getActiveOutputChannels().isZero())
            silent.clear();
        else if (shape == silent)
            return;
        if (! replaceMissingOutputPair(deviceManager) && device == deviceManager.getCurrentAudioDevice() && device->getActiveOutputChannels().isZero())
            silent = shape;
    }

    juce::String noSoundOutputWords(juce::AudioDeviceManager& deviceManager, bool blocksArriving)
    {
        // U2: none found, none opened, one that stopped (unplugged, taken by another program) or one with no output on
        auto* device = deviceManager.getCurrentAudioDevice();
        if (device == nullptr || ! device->isOpen())
            return "No audio output: no device is open";
        // D562: blocks still asked for are the proof it plays; JUCE's ALSA device keeps "not playing" after one late buffer
        if (! device->isPlaying() && ! blocksArriving)
            return "No audio output: the device stopped";
        if (device->getActiveOutputChannels().isZero())
            return "No audio output: no output channels are on";
        return {};
    }

    juce::String soundOutputWords(juce::AudioDeviceManager& deviceManager, bool blocksArriving)
    {
        if (const auto problem = noSoundOutputWords(deviceManager, blocksArriving); problem.isNotEmpty())
            return problem;
        auto* device = deviceManager.getCurrentAudioDevice();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const int pair = outputPairInUse(device);
        return formatSampleRateHz(device->getCurrentSampleRate()) + dot + formatBufferSizeSamples(device->getCurrentBufferSizeSamples()) + dot
             + device->getTypeName() + dot + device->getName() + (pair > 0 ? dot + "outputs " + pairNumbers(pair) : juce::String());
    }

    juce::String formatSampleRateHz(double sampleRateHz)
    {
        if (sampleRateHz <= 0)
            return "-";

        if (sampleRateHz >= 1000.0)
            return juce::String (sampleRateHz / 1000.0, 1) + " kHz";

        return juce::String (std::round(sampleRateHz)) + " Hz";
    }

    juce::String formatBufferSizeSamples(int bufferSizeSamples)
    {
        if (bufferSizeSamples <= 0)
            return "-";

        return juce::String (bufferSizeSamples) + " samples";
    }
}
