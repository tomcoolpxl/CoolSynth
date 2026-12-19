#pragma once

#include <optional>

#include <juce_core/juce_core.h>

#include "plugin/SampleChoices.h"

class SynthAudioProcessor;

/*
    The player's own files taken in (0.26.0): a drop on a Sample or Grain card and the Samples tab's Add files copy them
    into your files (UserLibrary::folder(), Documents/CoolSynth/My Samples), so a sound never points at a file somewhere
    else. The app only takes files in, tries them and keeps them: the folder is the editor.

    A Sample card takes one file, a folder (its sound files, at most 64, its subfolders left out, as a kit is read) or
    several loose files, which become a new folder named after the first so they play by the card's Files. A Grain card
    takes the first file. A file already in your files is not copied. The same name with the same contents is the one
    there ("Already in your files"); the same name with other contents is copied as "Voice (2).wav", as Windows names a
    second copy. A file longer than five minutes or one that cannot be read is neither copied nor loaded. Nothing here
    opens a window.
*/
namespace coolsynth::samples::own
{
    /** WAV, AIFF or FLAC, by its extension, as the Sample list lists them. */
    [[nodiscard]] bool isSoundFile(const juce::File&);

    /** What a drop of `paths` holds that a card could take: sound files, and folders holding one. */
    [[nodiscard]] bool holdsSound(const juce::StringArray& paths);

    /** The hint line's words while `paths` hover over the panel: over a card that takes them (`place` "A · G1"), else
        why not. `card` empty: not over a Sample or Grain card. */
    [[nodiscard]] juce::String hoverWords(const juce::StringArray& paths, std::optional<Card> card, const juce::String& place);

    struct Taken
    {
        bool ok = false;
        juce::String name; // the name in your files the card takes: "Voice.wav", "Choir" (a folder)
        bool folder = false;
        juce::String said; // the hint's words: "Saved as Voice (2).wav", "Already in your files", "Cannot read Voice.wav"
    };

    /** Copies what a drop of `paths` on a card of kind `card` brings into your files, here and now (any thread), and
        names what the card should load. Nothing is loaded here. */
    [[nodiscard]] Taken take(const juce::StringArray& paths, Card card);

    /** The files Add files chose, copied into your files one by one (folders and other kinds left out). Returns the names
        they have there, in order; `said` gets the hint's words. Any thread. */
    [[nodiscard]] juce::StringArray add(const juce::StringArray& paths, juce::String& said);

    /** What `take` found loaded into the slot's card, one undo step (as a choice from the Samples tab); the words for the
        hint line. Message thread. */
    juce::String load(SynthAudioProcessor&, SlotRef slot, const Taken& taken);
}
