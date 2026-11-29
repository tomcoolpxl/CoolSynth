#pragma once

#include <juce_core/juce_core.h>

/*
    A trace of what the panel's window does in a host (D375, WP05's trial: in Bitwig, with the CLAP, the lid did not
    open and nothing on screen said why). Off unless the file exists: make an empty
    %APPDATA%\CoolSynth\panel-trace.txt (the folder of plugin.options) and every line is appended to it with the
    time in milliseconds; delete the file to switch it off. Message thread; never called from the audio thread.
*/
namespace coolsynth::panel
{
    inline void trace(const juce::String& text)
    {
        static const juce::File file = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                           .getChildFile("CoolSynth").getChildFile("panel-trace.txt");
        if (! file.existsAsFile())
            return;
        file.appendText(juce::String(juce::Time::getMillisecondCounter()) + " " + text + "\n", false, false, "\n");
    }
}
