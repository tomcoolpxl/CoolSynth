#pragma once

#include <array>
#include <vector>

#include "plugin/panel/Parts.h"

/*
    The Chord's keys (0.10.1, WP30 bundle 4; WP24 pick 4 A, WP25's settled screen; D504): the chord as set, drawn on C
    in the Chord card's keys well. White keys from C to the top note's octave, at least 11 and at most 22; the chord's
    notes lit in the LFOs' colour, the root marked with a dot in the well's colour; Off lights none. The notes come
    from the engine's own chordShape, so a learned chord shows as the engine plays it (sorted, duplicates and notes
    over three octaves dropped). Drawn from the type, not from the notes played (WP30), so it needs no feed.
*/
namespace coolsynth::panel
{
    class ChordKeys final : public juce::Component
    {
    public:
        explicit ChordKeys(const kit::Skin&);

        /** The chord as set: its type (the engine's chordType) and the learned notes (semitones over the key, 0 for
            none). Repaints only on a change. */
        void showChord(int type, const std::array<int, 5>& learned);

        /** The semitones over C lit now, ascending (none for Off). */
        [[nodiscard]] const std::vector<int>& lit() const noexcept { return shownLit; }
        /** How many white keys are drawn: 11 to 22. */
        [[nodiscard]] int whiteKeys() const noexcept;
        /** What it shows, for the MCP and a screen reader: "chord keys: C4 E4 G4 lit, root C4, 11 white keys". */
        [[nodiscard]] juce::String says() const;

        void paint(juce::Graphics&) override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    private:
        const kit::Skin& skin;
        int shownType = -1;
        std::array<int, 5> shownLearned {};
        std::vector<int> shownLit;
    };
}
