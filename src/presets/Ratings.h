#pragma once

#include <juce_core/juce_core.h>

/*
    The browser's star ratings (WP10 chunk 9; D390, D412, D415): one to five stars a sound, none by default, kept in
    Documents\CoolSynth\ratings.json beside My Sounds, for the factory's sounds and the player's own, and shared by the
    app and the plugins: the file is read again whenever another CoolSynth changed it, and written whole at each change
    (to a file beside it first, then moved over it). A rating follows a renamed sound. Message thread only.

    The file: { "ratings": { "factory/Main Stage/Supersaw": 3, "mine/Reese Wide": 4 } }. A factory sound is known by
    its room and name (the bank has two Kalimbas and two Marimbas, in different rooms), the player's own by its name,
    which is its file's.
*/
namespace coolsynth::presets
{
    class Ratings final
    {
    public:
        static constexpr int maxStars = 5;

        /** Documents\CoolSynth\ratings.json: beside the My Sounds folder (MySounds::folder()), or the file a test set. */
        [[nodiscard]] static juce::File file();
        /** Tests: keep the ratings somewhere else (an empty file goes back to the real one). */
        static void setFileForTesting(const juce::File& file);

        [[nodiscard]] static juce::String factoryKey(const juce::String& room, const juce::String& name);
        [[nodiscard]] static juce::String mineKey(const juce::String& name);

        /** 0 (none) to 5. */
        [[nodiscard]] static int stars(const juce::String& key);
        /** Sets a sound's stars, 0 clearing them, and writes the file; false when it could not be written. */
        static bool setStars(const juce::String& key, int stars);
        /** A saved sound renamed: its stars go with it (none clears the new name's). False when the file could not be
            written. */
        static bool renamed(const juce::String& fromKey, const juce::String& toKey);
        /** What a click on star `clicked` (1 to 5) leaves: those stars, or none when the sound already has them (D415). */
        [[nodiscard]] static int afterClick(int now, int clicked) noexcept { return now == clicked ? 0 : clicked; }

        /** Tests: forget what was read, so the next call reads the file. */
        static void forgetForTesting();
    };
}
