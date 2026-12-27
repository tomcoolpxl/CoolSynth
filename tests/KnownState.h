#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "presets/MySounds.h"

/*
    The same start for every test group, whichever group ran before it (TODO 62, the "Sound runs" shards): what one
    group leaves behind in the program is forgotten before the next. The modifier keys a test set, the keyboard focus
    of a window gone, and My Sounds in an empty folder.
*/
namespace coolsynth::testing
{
    inline void startFromKnownState()
    {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        juce::Component::unfocusAllComponents();
        // My Sounds in an empty folder of the tests' own (0.15.0): a group never reads the sounds of the computer's user
        // (the sound list's rows moved with them); a group that sets its own folder sets it again
        const auto mySounds = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth tests empty My Sounds");
        (void) mySounds.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(mySounds);
    }
}
