#pragma once

#include <vector>

#include "plugin/panel/ArpPattern.h"
#include "plugin/panel/Parts.h"

/*
    The Arp's pattern screen (0.10.1, WP30 bundle 3; WP24 pick 4 A, WP25 parts 4 and 5; D504): the pattern as set, from
    the panel's settings, one whole cycle in pages of 16 steps turned by hand with a page mark ("2/6"); higher notes
    higher, the gate as length, swing shifting the late steps, a ratchet splitting a step, an accent 2 taller, a
    Euclidean rest empty, Random and Random Walk as the range each step can play. "Arp off" while the arp is off.

    0.10.1 knew neither the notes held nor the step playing (D504: no engine change), so it drew the pattern on C E G
    and said so at its foot. 0.10.2 feeds both from the live record (follow(), from ArpBox::showLive), and nothing else
    changes: setNotes() with the notes the arp walks (held or latched, in press order) and setPosition() with the slot
    playing, which lights that step and turns the page to it. Nothing held: C E G as before, no step.
*/
namespace coolsynth::panel
{
    class ArpScreen final : public juce::Component, public Clickable
    {
    public:
        explicit ArpScreen(const kit::Skin&);

        /** Its repaints go through the board's ledger (counted, the frame clock told), as the other live parts'. */
        void useRepaints(Repaints& r) noexcept { ledger = &r; }

        /** The pattern as set: the arp's settings (arppattern::fromParameters) and whether it plays. Repaints only on
            a change. */
        void showSettings(const arppattern::Settings&, bool arpOn);

        /** 0.10.2's feed: the notes the arp walks, held or latched, in press order (as the engine has them); empty
            draws the example C E G. */
        void setNotes(std::vector<int> notes);
        /** 0.10.2's feed: the slot of pattern().steps playing (the engine's position in its run), or -1 for none. The
            step lights in amber with a mark above it, and the page turns to it. */
        void setPosition(int slot);
        /** 0.10.2's feed from the live record (LiveArp): the notes the arp walks, then the slot of its step just played
            (arppattern::playingSlot from the picks since its walk started and the Euclidean slot just played). Empty
            notes: the example, no step. */
        void follow(std::vector<int> notesNow, int steps, int euclidStep);

        /** Its pages of 16 steps: the one in view (from 0), how many; turned by a click (the next, round) or by `by`. */
        [[nodiscard]] int page() const noexcept { return shownPage; }
        [[nodiscard]] int pages() const;
        void turnPage(int by);

        [[nodiscard]] const arppattern::Pattern& pattern() const noexcept { return made; }
        [[nodiscard]] bool arpOn() const noexcept { return on; }
        [[nodiscard]] int position() const noexcept { return playing; }
        /** The notes it draws the pattern on (empty: the example C E G). */
        [[nodiscard]] const std::vector<int>& notesHeld() const noexcept { return notes; }
        /** What it shows as words, for read_screen and the screen reader. */
        [[nodiscard]] juce::String says() const;
        /** The hint line's words: says() with its first letter a capital, as every hint starts with a name. */
        [[nodiscard]] juce::String hintWords() const { const auto w = says(); return w.substring(0, 1).toUpperCase() + w.substring(1); }
        /** The page mark's words, "2/6", or empty with one page. */
        [[nodiscard]] juce::String pageMark() const;

        void click() override { turnPage(1); }
        void mouseUp(const juce::MouseEvent&) override;
        void paint(juce::Graphics&) override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        static constexpr float firstStep = 6.0f; // WP30's X0
        /** A step's width (WP30's SW): the screen's sixteen steps across its width, 6 in each side; 14.5 on the full
            Arp's 244, 11 on the narrow Arp's 188 (WP38). */
        [[nodiscard]] float stepWidth() const noexcept { return (static_cast<float>(getWidth()) - 2.0f * firstStep) / static_cast<float>(arppattern::slotsPerPage); }

    private:
        void rebuild();
        void askPaint();

        const kit::Skin& skin;
        Repaints* ledger = nullptr;
        arppattern::Settings settings;
        bool on = false, shown = false;
        std::vector<int> notes;
        arppattern::Pattern made;
        int shownPage = 0, playing = -1;
        int firstPick = 0; // the pattern's first pick under a Euclidean rhythm, where the engine's walk met it
        int swingPhase = 0; // 1: its first played slot swung, from the engine's walk count (arppattern::swingPhaseAt)
    };
}
