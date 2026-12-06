#pragma once

#include <functional>

#include <juce_core/juce_core.h>

/*
    The player's own sounds (decision D180): one .cspatch file per sound in Documents\CoolSynth\My Sounds,
    the sound's name the file's name. The browser shows them as the room "My Sounds", first in Home.
    Message thread only.
*/
namespace coolsynth::presets
{
    class MySounds final
    {
    public:
        /** Documents\CoolSynth\My Sounds, or the folder a test set. Not created until a sound is saved. */
        [[nodiscard]] static juce::File folder();
        /** Tests: keep the sounds somewhere else (an empty file goes back to the real folder). */
        static void setFolderForTesting(const juce::File& folder);

        /** The saved sounds, by name, A to Z. */
        [[nodiscard]] static juce::Array<juce::File> list();
        /** A name a file may have: what Windows forbids taken out, at most 60 letters; empty if nothing is left. */
        [[nodiscard]] static juce::String cleanName(const juce::String& name);
        /** The file a sound of this (clean) name lives in. */
        [[nodiscard]] static juce::File fileFor(const juce::String& name);
        /** The name Save sound proposes for a sound named `name` (K7): itself, or when a factory sound has that name
            "Supersaw 2", the first number no factory sound and no saved sound has, so a saved sound is never taken for a
            factory one when its file is missing. */
        [[nodiscard]] static juce::String proposedName(const juce::String& name);

        /** Renames a saved sound (WP10 chunk 6, D417): the name inside the file becomes `name`, then the file moves to
            `to` (a change of case alone included). A file already at `to` is replaced: move it to the Bin first. */
        static bool rename(const juce::File& from, const juce::File& to, const juce::String& name);
        /** Moves a file to the Recycle Bin (the Trash on the Mac), never deleting it for good (D425). False when it
            could not; the file stays. */
        static bool moveToBin(const juce::File& file);
        /** Tests: what stands in for the Recycle Bin (a move into a folder of the test's, or a failure); an empty
            function gives the real Bin back. */
        static void setBinForTesting(std::function<bool(const juce::File&)> bin);
    };
}
