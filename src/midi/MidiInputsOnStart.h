#pragma once

#include <functional>

#include <juce_audio_devices/juce_audio_devices.h>

/*
    The app's MIDI inputs on a fresh install and when a keyboard is plugged in (U1, K9): every input CoolSynth has not
    seen before is opened, so a keyboard plays without a visit to Preferences, as Vital's standalone and Logic open every
    port (forum.vital.audio, "Stand alone should remember last MIDI input"; forum.juce.com, "Midi Input Enabled by
    default"). An input seen before keeps what the player chose for it in Audio and MIDI settings, unplugged and plugged
    back in too. Pure: the app reads the devices and applies the answer.
*/
namespace coolsynth::midi
{
    struct InputsToOpen
    {
        juce::StringArray open;  // identifiers to switch on now
        juce::StringArray known; // every input's name seen so far, to keep for the next start
    };

    /** `known`: the inputs' names seen before (empty on a fresh install). `leaveAlone`: an input another part owns or
        that plays no notes (the MiniLab's port while its driver has it, a Mackie control port): not opened, not kept.
        `upgradedWithoutList`: the first start after 0.9.0, which kept a device state and no list (0.9.6, TODO 62):
        every input present is marked seen and none opened, so only those the saved device state had on are open. */
    inline InputsToOpen inputsToOpen(const juce::Array<juce::MidiDeviceInfo>& available, const juce::StringArray& known,
                                     const std::function<bool(const juce::MidiDeviceInfo&)>& leaveAlone,
                                     bool upgradedWithoutList = false)
    {
        InputsToOpen result { {}, known };
        for (const auto& info : available)
        {
            if (leaveAlone && leaveAlone(info))
                continue;
            if (! known.contains(info.name))
            {
                if (! upgradedWithoutList)
                    result.open.add(info.identifier);
                result.known.add(info.name);
            }
        }
        return result;
    }

    /** A port of a control surface's own protocol (Mackie Control, HUI): no notes come from it. */
    inline bool isControlSurfacePort(const juce::String& name)
    {
        return name.contains("MCU") || name.contains("HUI") || name.containsIgnoreCase("Mackie");
    }
}
