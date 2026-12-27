#pragma once

#include <functional>

#include <juce_core/juce_core.h>

/*
    Your files' Add files (0.26.0), the same for every editor: the system's open window (several files, WAV, AIFF,
    FLAC), on the player's click only; the files chosen copied into your files (samples::own::add). Cancel adds nothing
    and calls nothing. Message thread.
*/
namespace coolsynth::ui::addFiles
{
    /** Opens the window; `done` gets the files added (their names in your files) and the notice's words. */
    void choose(std::function<void(const juce::StringArray& added, const juce::String& said)> done);
}
