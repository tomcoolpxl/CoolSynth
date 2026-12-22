#pragma once

#include <array>
#include <functional>
#include <set>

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

        /** The live record's part (the step playing, the note each step last played); `held` for tests and pictures. */
        void showLive(int slot, const std::array<int, stepCount>& notes);
        void holdLive(bool held) { liveHeld = held; }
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
    };
}
