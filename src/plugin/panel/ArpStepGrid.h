#pragma once

#include <array>
#include <functional>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/kit/Skin.h"

class SynthAudioProcessor;

/*
    0.33.0 (D655, D658; the drawing arp-enhanced-2 of 22 December): the enhanced Arp card's step grid, in a dark well.
    A name column 60 wide, then 16 steps of 20; from the top the step numbers, then four lanes: Notes (the filters'
    orange, a display: the note each step last played, a dot by its pitch among them, the pattern's name under the lane's
    name), Steps (the arp's blue: a small mark a step, filled on, an outline off), Velocity (the effects' green: a bar up
    from the lane's floor) and Length (the envelopes' violet: a bar from the step's start, as long as the note). The
    playing step lit through every lane, a line every four steps; the steps past Steps faint.
    The mouse draws Steps, Velocity and Length: a click on a mark switches it and a drag sets every step it crosses the
    same; a click or a drag in Velocity sets the steps crossed to the pointer's height; a click or a drag in Length sets
    the step clicked to the pointer's place across it (a step's start 0, its end 100 %). One gesture is one undo step.
*/
namespace coolsynth::panel
{
    class UiMap;

    class ArpStepGrid final : public juce::Component
    {
    public:
        ArpStepGrid(const kit::Skin&, SynthAudioProcessor&);

        /** The lanes in the grid's own pixels, top and bottom (the drawing's, 7 more in the app's taller card). */
        enum class Lane { none, notes, on, velocity, length };
        [[nodiscard]] static juce::Range<float> laneSpan(Lane);
        static constexpr float nameColumn = 60.0f, stepWidth = 20.0f;
        static constexpr int stepCount = 16;
        /** Step i's column in the grid's own pixels. */
        [[nodiscard]] static juce::Rectangle<float> stepColumn(int i, Lane);

        /** The live record's part (the step playing, the note each step last played, on a step with its own note the
            order's); `held` for tests and pictures. 0.35.0: `heldNotes` the notes held, each once, low to high (the
            Notes lane's rows; none held: the last kept). True when the rows moved. */
        bool showLive(int slot, const std::array<int, stepCount>& notes, const std::vector<int>& heldNotes = {});
        void holdLive(bool keep) { liveHeld = keep; }
        /** 0.35.0 (D672, the drawing arp-notes of 23 December): the Notes lane edits. A drag up or down on a step's block
            sets which held note it plays (1st the lowest; past the top row the 1st an octave up, past the foot the top
            note an octave down, two octaves each way; Ctrl fine), a read-out beside it; the drag is one undo step. An
            edited step is drawn pale with an orange edge, the order's own note a faint outline. A double-click gives it
            back to the order; a right-click opens the lane's menu (Clear edits). The MCP's names: "arp.notes" (the
            lane: its click opens the menu, "arp.notes.menu.clear" clears), "arp.note.1" to "arp.note.16" (a choice
            "2nd note", "3rd note +1 oct", "order"). */
        void nameParts(UiMap&);
        void unnameParts(UiMap&);
        void openNotesMenu(juce::Point<float> at);
        /** A step's note set as the mouse would, one undo step: note -1 the order's again. */
        void setStepNote(int step, int note, int octave);
        /** The Notes lane's rows now (the held notes, or the last held). */
        [[nodiscard]] int noteRows() const;
        /** The drag's read-out shown now (for pictures; empty when none). */
        [[nodiscard]] juce::String readOut() const { return readOutWords; }
        /** For pictures: the read-out of a drag on `step` shown as if dragging. */
        void showReadOut(int step);
        /** The settings read again (the parameters); true when the drawing moved. */
        bool readValues();
        /** The arp on (the grid pale while it is off). */
        void setArpOn(bool on);

        [[nodiscard]] int stepsNow() const noexcept { return steps; }
        [[nodiscard]] int playingStep() const noexcept { return slot; }
        [[nodiscard]] bool stepOn(int i) const noexcept { return on[static_cast<std::size_t>(i)]; }
        [[nodiscard]] float stepVelocity(int i) const noexcept { return velocity[static_cast<std::size_t>(i)]; }
        [[nodiscard]] float stepLength(int i) const noexcept { return length[static_cast<std::size_t>(i)]; }
        [[nodiscard]] int stepNote(int i) const noexcept { return notes[static_cast<std::size_t>(i)]; }
        /** read_screen's words: "16 steps; on 1 2 3 …; velocity 100 62 …; length …; playing step 5; notes C4 E4 …". */
        [[nodiscard]] juce::String says() const;
        /** The pattern's name under "Notes" ("Up"). */
        std::function<juce::String()> patternName;

        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseMove(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;
        void resized() override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        /** The mouse's work without a mouse, for the MCP and tests: a lane's value set at a step (on: 0 or 1; velocity and
            length 0 to 1), one undo step. */
        void setStep(Lane, int step, float value);

    private:
        [[nodiscard]] Lane laneAt(juce::Point<float>) const;
        [[nodiscard]] int stepAt(float x) const;
        void drawAt(juce::Point<float>, bool first);
        void touch(juce::RangedAudioParameter*, float value);
        void endTouches();

        const kit::Skin& skin;
        SynthAudioProcessor& synth;
        int steps = stepCount, slot = -1;
        std::array<bool, stepCount> on {};
        std::array<float, stepCount> velocity {}, length {};
        std::array<int, stepCount> notes {};
        bool arpOn = false, liveHeld = false;
        // a gesture: its lane, the on value it paints, the step it began on (Length's), the parameters it touched
        Lane dragging = Lane::none;
        bool paintOn = true;
        int dragStep = -1;
        std::set<juce::RangedAudioParameter*> touched;
        // 0.35.0: the Notes lane's edits as saved (note -1 the order's), the notes held (or last held), a note drag's
        // start (its step's value before, as a row counted from the 1st note's lowest octave) and its read-out
        std::array<int, stepCount> ownNote {}, ownOctave {};
        std::vector<int> held;
        int noteDragStart = 0, noteDragNote = -1, noteDragOctave = 0;
        float noteDragY = 0.0f;
        juce::String readOutWords;
        int readOutStep = -1;
        std::array<std::unique_ptr<juce::Component>, stepCount> noteSpots;
        std::unique_ptr<juce::Component> notesSpot;
        [[nodiscard]] float rowY(int row) const;
        [[nodiscard]] float rowStep() const;
        /** The order's note at step i as a row and an octave (from the live note and the notes held), row -1 none. */
        [[nodiscard]] std::pair<int, int> orderRow(int i) const;
        [[nodiscard]] static juce::String noteWords(int note, int octave);
        void paintNotes(juce::Graphics&) const;
    };
}
