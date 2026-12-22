#pragma once

#include <memory>
#include <vector>

#include "midi/ControllerMap.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

class SynthAudioProcessor;

/*
    The MIDI controller setup card in the etched look (D411), as docs/design/mockups/coolsynth-etched-controller.html
    draws it, measured at one CSS pixel on one device pixel (build/mockup-check/controller.py): the board dimmed and
    over it the kit's plate with the unfolded card's shadow, 760 wide, two columns as Preferences has. Left: Status,
    Controller presets (a list of known controllers and Load), Guided setup (Start…); right: MiniLab 3 driver On and
    Off, Reset (Remove all mappings…, then Remove and Cancel); under both, since 0.35.0 (D669), the learned controls, one
    row each with its range, Learn and ×, and Remove all… for them (Single control's words before). The guided setup asks for 17 places one
    by one (no pads, D404, D406; the Page button and knobs 5 to 8 since WP11 bundle 4), each step showing its place, what to do, the current mapping and what was heard, with
    Back, Skip and Done. Every function of the old card is kept (D211): every control heard is saved at once, for this
    computer. On whole pixels (D406). Message thread.
*/
namespace coolsynth::panel
{
    /** The guided setup's places in order: Browse knob, its press, the Page button, Knob 1 to 8, the four faders (Layer A,
        Layer B, Effects, Volume), Shift, Back. */
    [[nodiscard]] std::vector<coolsynth::midi::Place> guidedSteps();
    /** A step's two lines as the card letters them, its place and what to do: words a screen reader can say (WP12). */
    [[nodiscard]] juce::StringArray guidedStepLines(coolsynth::midi::Place);

    class ControllerCard final : public juce::Component, private juce::Timer
    {
    public:
        ControllerCard(Section::Context, SynthAudioProcessor&, UiMap&);
        ~ControllerCard() override;

        void show();
        void hide();
        [[nodiscard]] bool showing() const noexcept { return isVisible(); }
        /** The guided setup from its first step. */
        void startSteps();
        /** Back from the guided setup to the card (Escape, Done). */
        void endSteps();
        [[nodiscard]] bool stepping() const noexcept;

        void resized() override;
        void paint(juce::Graphics&) override;
        /** A dialog to a screen reader (WP12), "MIDI controller setup". */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return focus::dialogHandler(*this); }
        void mouseDown(const juce::MouseEvent&) override;
        /** The skin changed: its kept image made again. */
        void remake();
        [[nodiscard]] Section& plateSection() noexcept;

        // ---- For tests ----
        struct Row
        {
            juce::String label;
            int column = 0;
            juce::Rectangle<float> area;   // in the board
            juce::StringArray says;        // its lines of words as lettered
        };
        [[nodiscard]] std::vector<Row> rows() const;
        [[nodiscard]] juce::Rectangle<float> plateArea() const;      // in the board
        [[nodiscard]] juce::Rectangle<float> columnArea(int c) const; // in the board
        /** A step's words as lettered: "Step 1 of 17", its place, what to do (its lines), "Current: …", what was heard. */
        [[nodiscard]] juce::StringArray stepWords() const;
        /** Its visible button lettered `text`, or none. */
        [[nodiscard]] CapButton* capCalled(const juce::String& text) const;
        /** The known controller the list shows, or empty. */
        [[nodiscard]] juce::String chosenController() const;
        /** As a pick from the list would: true when it is one of the known controllers. */
        bool chooseController(const juce::String& name);
        /** As a control heard by the current step, for tests without a controller. */
        void hearForTesting(const juce::String& progress);
        static constexpr int stepCount = 17;

        /** 0.35.0 (D669): a learned control's row as the list letters it: the controller, what it moves, the range's two
            ends as the setting writes them, and whether its Learn listens. */
        struct LearnedRow
        {
            juce::String control, moves, low, high;
            bool listening = false;
        };
        [[nodiscard]] std::vector<LearnedRow> learnedRows() const;
        /** The rows the list has room for now, and the first in view (0-based). */
        [[nodiscard]] int learnedRowsShown() const;
        [[nodiscard]] int learnedFirstInView() const;
        /** As the wheel would: `row` (0-based) at the list's top, or as near as it goes; -1 the end. */
        void scrollLearnedTo(int row);

        class Plate;

    private:
        void timerCallback() override;
        /** Its parts' names out of the board's map (hidden, or gone). */
        void forgetNames();
        /** 0.35.0: the learned controls' rows by name (controller.learned.<n> and its parts), again after each change. */
        void nameLearnedRows();
        void forgetLearnedNames();
        int laidOutHeight = -1;

        SynthAudioProcessor& synth;
        UiMap& map;
        std::unique_ptr<Plate> plate;
        std::unique_ptr<juce::Component> plateShadow; // 0.18.0: the menus' soft shadow behind the plate (FloatShadow.h), after it so it goes first
    };
}
