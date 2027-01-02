#pragma once

#include <array>
#include <optional>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

namespace coolsynth::standalone
{
    struct PersistedAudioSelection
    {
        juce::String deviceTypeName;
        juce::String outputDeviceName;
        double sampleRateHz = 0.0;
        int bufferSizeSamples = 0;

        bool isValid() const noexcept
        {
            return deviceTypeName.isNotEmpty() && sampleRateHz > 0.0 && bufferSizeSamples > 0;
        }

        bool hasNamedOutput() const noexcept
        {
            return outputDeviceName.isNotEmpty();
        }
    };

    /** The app's own settings: its audio device, the MIDI channel, multi-core, the velocity curve, the zoom. The controller setup is
        the computer's, in its own file (D211). */
    class StandaloneSettingsStore final
    {
    public:
        explicit StandaloneSettingsStore(juce::PropertySet& propertySet);

        bool hasPersistedAudioSetup() const
        {
            return propertySet.containsKey("audioSetup");
        }

        std::optional<PersistedAudioSelection> loadPersistedAudioSelection() const;

        // Editor zoom in percent; 0 means "not set yet" (fit to the display).
        int getUiScalePercent() const
        {
            return propertySet.getIntValue("uiScalePercent", 0);
        }

        void setUiScalePercent(int percent)
        {
            propertySet.setValue("uiScalePercent", percent);
        }

        // Multi-core (D164, D167): true is Auto, sounds that overlap render on several cores; false keeps all on the
        // audio thread. Auto when never set.
        bool getMultiCore() const
        {
            return propertySet.getBoolValue("multiCore", true);
        }

        void setMultiCore(bool on)
        {
            propertySet.setValue("multiCore", on);
        }

        // Quality (0.27.0): false is Standard, the default; true is High, the voices at twice Standard's rate.
        bool getHighQuality() const
        {
            return propertySet.getIntValue("quality", 0) == 1;
        }

        void setHighQuality(bool high)
        {
            propertySet.setValue("quality", high ? 1 : 0);
        }

        /** The MCP server (D225): off until the player switches it on in Prefs. */
        bool getMcpServer() const
        {
            return propertySet.getBoolValue("mcpServer", false);
        }

        void setMcpServer(bool on)
        {
            propertySet.setValue("mcpServer", on);
        }

        /** The keyboard's velocity curve (D175): 0 Soft, 1 Normal, 2 Hard. */
        int getVelocityCurve() const
        {
            return juce::jlimit(0, 2, propertySet.getIntValue("velocityCurve", 1));
        }

        void setVelocityCurve(int curve)
        {
            propertySet.setValue("velocityCurve", juce::jlimit(0, 2, curve));
        }

        /** The channel the app's MIDI inputs play on: 0 is Omni, every channel, the default; else 1 to 16. */
        int getMidiChannel() const
        {
            return juce::jlimit(0, 16, propertySet.getIntValue("midiChannel", 0));
        }

        void setMidiChannel(int channel)
        {
            propertySet.setValue("midiChannel", juce::jlimit(0, 16, channel));
        }

        /** The MIDI inputs' names seen so far (U1): a new one opens by itself, a known one keeps the player's choice. */
        juce::StringArray getKnownMidiInputs() const
        {
            return juce::StringArray::fromLines(propertySet.getValue("knownMidiInputs"));
        }

        void setKnownMidiInputs(const juce::StringArray& names)
        {
            propertySet.setValue("knownMidiInputs", names.joinIntoString("\n"));
        }

        /** The first start after 0.9.0 (0.9.6, TODO 62): a device state kept from before this start and no list of
            inputs seen, which 0.9.0 did not keep. A fresh install has neither. */
        bool upgradedWithoutInputList() const
        {
            return hadAudioSetupAtStart && ! propertySet.containsKey("knownMidiInputs");
        }

    private:
        juce::PropertySet& propertySet;
        bool hadAudioSetupAtStart = false; // read as the store is made, before the app's devices save anything
    };

    void bindStandaloneSettingsStore(StandaloneSettingsStore* store) noexcept;
    StandaloneSettingsStore* getStandaloneSettingsStore() noexcept;

    /** The environment variable COOLSYNTH_SETTINGS_FILE, a full path: a test instance's own settings file (its saved
        sound and faders, its device, its Prefs), so it neither reads nor writes the player's. Empty or not a full path:
        no file, the usual one is used. The controller setup and My Sounds keep their own places. */
    juce::File settingsFileFromEnvironment();

    /** The faders' save-on-move check (D187): true when the values moved since they were last saved. The first look
        takes the values as saved, those the app started with, so a start alone writes nothing (0.21.0: it compared
        them with values no fader has and saved the whole state a second after every start). */
    template <std::size_t Count>
    class SaveOnMove final
    {
    public:
        bool moved(const std::array<float, Count>& now) noexcept
        {
            if (! seen)
            {
                seen = true;
                saved = now;
                return false;
            }
            if (now == saved)
                return false;
            saved = now;
            return true;
        }

    private:
        bool seen = false;
        std::array<float, Count> saved {};
    };
}
