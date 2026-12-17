#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/PanelEditor.h"
#include "plugin/panel/Focus.h"
#include "presets/MySounds.h"
#include "ui/controls/SettingValue.h"

/*
    The same start for every test group, whichever group ran before it (TODO 62, the "Sound runs" shards): what one
    group's panel leaves behind in the program is forgotten before the next. Found: the focus recorded and whether the
    last input came by the keys (an MCP key press in "MCP server" made a menu opened in "Panel: menus" light its first
    row before any key, so its keys missed by one), Space as Hold, a knob's first key only showing the mark, the
    modifier keys a test set, the keyboard focus of a window gone; and every editor gets a screen of its own.
*/
namespace coolsynth::testing
{
    inline void startFromKnownState()
    {
        coolsynth::panel::focus::forgetForTesting();
        coolsynth::controls::keyOnlyShowsMark() = false;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        juce::Component::unfocusAllComponents();
        // a screen of its own, the same on every machine: a work area 1400 high, room for the open lid's 1082 at scale 1
        // (the runner's small display shrank the windows of "Loading (0.9.2)": three quarters read 1, 960 wide read 861)
        PanelEditor::screenForEveryEditorForTesting = 1400;
        // My Sounds in an empty folder of the tests' own (0.15.0): a group never reads the sounds of the computer's user
        // (the sound list's rows moved with them); a group that sets its own folder sets it again
        const auto mySounds = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth tests empty My Sounds");
        (void) mySounds.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(mySounds);
    }
}
