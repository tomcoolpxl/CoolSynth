#pragma once

#include <optional>
#include <vector>

#include <juce_core/juce_core.h>

class SynthAudioProcessor;

/*
    What the browser's Samples tab lists and does (WP10 chunk 11; D390, D415, D442): the samples a Sample or Grain card
    can play, which one a slot plays now, the slot a click goes to, and the choice made one undo step.

    A Sample card lists the five made samples (Glass, Choir, Strings, Air, Harp: Source "Instruments", no family), the
    library's instruments style by style (Source "Instruments", their family), then the player's files and kits (Source
    "Your files"). A Grain card lists only what Grain plays: the five made samples and the player's files, no kits.

    Recent (D442's answers): the last 20 samples and files chosen, newest first, kept across runs in recent.json beside
    ratings.json and shared by every CoolSynth, as the ratings are. A sample's rating and its place in Recent go by its
    key: "sample/Glass", "sample/Steinway Grand/Grand", "file/Drums/Kick.wav".
*/
namespace coolsynth::samples
{
    /** The card the Samples tab was opened from, or the kind of slot a click fills. */
    enum class Card { sample, grain };

    /** The Source column's three (the drawing's order). */
    inline const juce::StringArray sources { "Instruments", "Your files", "Recent" };
    /** The Family column's order, the drawing's; a family the catalogue adds later comes after them. */
    inline const juce::StringArray familyOrder { "Keys", "Strings", "Brass", "Winds", "Mallets and Bells", "Organs", "Plucked" };

    struct Choice
    {
        enum class Kind { made, instrument, file, kit };
        Kind kind = Kind::made;
        int made = -1;       // 0 to 4, SampleBank's order: Glass, Choir, Strings, Air, Harp
        int instrument = -1; // the catalogue's number
        int style = -1;      // the instrument's style
        juce::String file;   // a file's or a kit's path inside the User folder, forward slashes

        juce::String name;      // Name column: "Steinway Grand", "Glass", "Kick" (a file without its extension), "Demo Kit"
        juce::String styleName; // Style column: "Grand"; empty for a made sample, a file and a kit
        juce::String family;    // Family column: "Keys"; empty for a made sample, a file and a kit
        juce::String source;    // "Instruments" or "Your files"

        /** For ratings and Recent: "sample/Glass", "sample/Steinway Grand/Grand", "file/Drums/Kick.wav". */
        [[nodiscard]] juce::String key() const;
        /** As the card and "Undo: back to …" name it: "Steinway Grand, Grand", "Glass", "Kick", "Demo Kit". */
        [[nodiscard]] juce::String title() const;
        [[nodiscard]] bool isUserFile() const noexcept { return kind == Kind::file || kind == Kind::kit; }
        [[nodiscard]] bool sameAs(const Choice& other) const { return key() == other.key(); }
    };

    /** Everything a card of the kind can take, in the list's order: the made samples, the instruments (a Sample card:
        by the drawing's family order, then the catalogue's), the player's files and kits in natural order, a folder
        before its files (at most 2000, as the MiniLab's list). Message thread: reads the User folder. */
    [[nodiscard]] std::vector<Choice> choicesFor(Card card);
    /** The Family column's rows: familyOrder's families with an installed style, then any other with one (D446: a
        family with nothing installed is not offered). */
    [[nodiscard]] juce::StringArray installedFamilies();
    /** The player's files and kits alone (a Grain card: files only). */
    [[nodiscard]] std::vector<Choice> userFiles(Card card);
    /** Recent's rows for the card, newest first: what it can take of the last 20 chosen, gone files left out. */
    [[nodiscard]] std::vector<Choice> recentFor(Card card);
    /** The choice with this key that a card of the kind can take. */
    [[nodiscard]] std::optional<Choice> findChoice(Card card, const juce::String& key);

    /** A generator slot of a layer: layer 0 (A) or 1 (B), slot 1 to 3 (G1 to G3). */
    struct SlotRef
    {
        int layer = 0;
        int slot = 1;
        [[nodiscard]] juce::String code() const; // "A G1"
        bool operator==(const SlotRef&) const = default;
    };

    /** The card the slot is, when it is a Sample or a Grain slot. */
    [[nodiscard]] std::optional<Card> cardOf(SynthAudioProcessor& synth, SlotRef slot);
    /** True when the slot is empty (its type Off), so a click can make it a Sample slot. */
    [[nodiscard]] bool isEmptySlot(SynthAudioProcessor& synth, SlotRef slot);
    /** What a Sample or Grain slot plays now; nothing for another slot. */
    [[nodiscard]] std::optional<Choice> playing(SynthAudioProcessor& synth, SlotRef slot);

    /** Where a click on the Samples tab goes when the browser was opened from the sound's name (D442): the layer's first
        Sample or Grain slot; else its first empty generator slot, made a Sample slot by the click; else none, and the
        click changes nothing. */
    struct Target
    {
        SlotRef slot;
        Card card = Card::sample;
        bool becomesSample = false; // an empty slot: the click makes it a Sample slot first
    };
    [[nodiscard]] std::optional<Target> targetFor(SynthAudioProcessor& synth, int layer);
    /** The target of a browser opened from a card: that slot as it is. */
    [[nodiscard]] std::optional<Target> targetOfCard(SynthAudioProcessor& synth, SlotRef slot);
    /** The Sample or Grain slot whose sample (the card's knob 1, its "Sample" list) is this parameter, if any: a click on
        it opens the browser as that card's (D442). */
    [[nodiscard]] std::optional<SlotRef> slotOfSampleSetting(SynthAudioProcessor& synth, const juce::String& parameterId);

    /** The choice into the target's slot, one undo step: an empty slot made a Sample slot at its type's defaults (as a
        type chosen on the card), then the sample, its style and the file (a built-in sample lets the slot's file go).
        False, nothing changed, when the slot cannot take it (an instrument or a kit into a Grain slot) or already plays
        it. The file's levelling follows from the processor (UserFileLevel.h). A choice goes first in Recent, a preview's
        does not (toRecent false). Message thread. */
    bool apply(SynthAudioProcessor& synth, const Target& target, const Choice& choice, bool toRecent = true);
    /** The undo step's name, the slot's place by the names rule as it stands before the step: "Sample into A · Sample",
        an empty slot "Sample into B · Source 2". */
    [[nodiscard]] juce::String undoLabel(SynthAudioProcessor& synth, SlotRef slot);

    /** Recent's file: recent.json beside ratings.json (Ratings::file(), which a test may set). */
    class Recent final
    {
    public:
        static constexpr int most = 20;
        [[nodiscard]] static juce::File file();
        /** The keys, newest first, at most `most`. Reads the file each time (another CoolSynth may have written it). */
        [[nodiscard]] static juce::StringArray keys();
        /** The key to the front, the oldest beyond `most` let go; false when the file could not be written. */
        static bool chosen(const juce::String& key);
    };
}
