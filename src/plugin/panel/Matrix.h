#pragma once

#include <array>
#include <memory>
#include <vector>

#include "interface/ModRoutings.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The Matrix tab (D375, WP05): every routing of the sound, as a list and as a grid
    (coolsynth-etched-window.html, states "Matrix, list" and "Matrix, grid"). The rows are ModRoutings::rows(): each
    layer's matrix rows in use and its built-in rows, then the effect routes of both layers as the master effects'
    group. The list changes an amount (drag, Shift, double-click to none, the wheel, a typed value), what scales it and
    its curve, and removes a row; the grid shows the same as a pin board, a click on a lens selects its routing. Adding
    a routing comes with the source strip (WP08).

    A section like the others: everything still (the plates of the rows, their words, tags and arrows; the grid's
    lines, holes and labels) is in its kept image, and only an amount moves: a row's bar and number, a lens's size.
    The list scrolls when the rows do not fit; that remakes the kept image. Its components are kept in pools and only
    hidden when a sound has fewer rows, so none is deleted inside its own click. Message thread.
*/
namespace coolsynth::panel
{
    class Matrix final : public Section
    {
    public:
        Matrix(Context, SynthAudioProcessor&, UiMap&, std::function<void()> changed);
        ~Matrix() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        void poll() override;
        void resized() override;
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

        /** One routing as the Matrix shows it. */
        struct Line
        {
            coolsynth::ui::RoutingRow row;
            int group = 0;          // 0 layer A, 1 layer B, 2 the master effects (every effect route)
            juce::String source;    // "Warmth", "LFO 1"
            juce::String via;       // what scales it, or empty
            juce::String curve;     // "Linear"
            juce::String owner;     // "A", "B" or "M": the grid's letter over its target
            bool fixed = false;     // a connection the engine always makes
            [[nodiscard]] juce::String target() const; // "Ladder · Cutoff", "Pitch"
            [[nodiscard]] bool sameStill(const Line&) const;
        };
        [[nodiscard]] const std::vector<Line>& lines() const noexcept { return shown; }
        /** The number in a group's head: a layer's matrix rows in use, or the effect routes. */
        [[nodiscard]] int groupCount(int group) const;
        /** The routings as text under their groups, for the MCP's read_screen. */
        [[nodiscard]] juce::String says() const;
        /** As the drawing writes an amount: "-35%", "0.6%". */
        [[nodiscard]] static juce::String percent(float amount);

        [[nodiscard]] bool showsGrid() const noexcept { return shownGrid; }
        void showGrid(bool grid);
        /** The list's scroll, in design pixels, and how far it goes. */
        [[nodiscard]] int scrollOffset() const noexcept { return scroll; }
        [[nodiscard]] int maxScroll() const;
        /** Scrolls the list (or the grid) so that line `index` is in view. */
        void bringIntoView(int index);
        [[nodiscard]] int selection() const noexcept { return selected; }
        void select(int index);

        /** The MCP's ways in: an amount as 0 to 1 of its bar (0.5 none), as a knob's travel, one undo step; what scales
            a row and its curve by the choice's name. False, with the reason, when it cannot. */
        bool setAmountFromOutside(int index, float travel, juce::String& error);
        bool choose(int index, bool via, const juce::String& choice, juce::String& error);
        [[nodiscard]] juce::StringArray choicesFor(int index, bool via) const;
        /** Removes a row, one undo step. */
        void removeLine(int index);

        class AmountBar;
        class Row;
        class Cell;
        class MenuCell;

    private:
        friend class AmountBar;
        friend class Row;
        friend class Cell;
        friend class MenuCell;

        [[nodiscard]] std::vector<Line> linesNow();
        void refresh();
        void rebuild();       // the lines' still parts changed: rows, cells and names follow, the kept image is made again
        void placeRows();     // after a scroll or a resize
        void placeCells();
        void setScroll(int list, int gridX, int gridY);
        void showMenu(int index, bool via, juce::Component& near);
        [[nodiscard]] juce::RangedAudioParameter* amountParameter(int index) const;
        [[nodiscard]] juce::Colour sourceColour(int source) const;
        [[nodiscard]] juce::Colour tagColour(const juce::String& tag) const;
        [[nodiscard]] bool listShowing() const;
        void paintList(juce::Graphics&);
        void paintGrid(juce::Graphics&);
        void paintLine(juce::Graphics&, int index, float y);

        SynthAudioProcessor& synth;
        coolsynth::ui::ModRoutings& routings;
        coolsynth::ui::ViewState& view;
        UiMap& map;
        std::function<void()> changed;

        CapButton listButton, gridButton;
        std::unique_ptr<juce::Component> listArea, gridArea; // they clip what scrolls
        std::vector<std::unique_ptr<Row>> rowPool;
        std::vector<std::unique_ptr<Cell>> cellPool;
        std::vector<Line> shown;
        std::vector<int> lineY;                   // each line's top in the list's content
        std::array<int, 3> groupY {};
        int contentHeight = 0;
        int scroll = 0, gridScrollX = 0, gridScrollY = 0;
        bool shownGrid = false;
        int selected = -1;
        juce::String selectedKey;
        float wheelSum = 0.0f;

        // The grid: its sources and targets in use, and a cell per routing
        struct Pin
        {
            int line = -1, source = 0, target = 0;
        };
        juce::StringArray gridSources, gridTargets; // by name; a target as "owner|tag|target"
        std::vector<int> gridSourceLine, gridTargetLine; // the first line of each, for its colour and words
        std::vector<Pin> pins;
    };

    /** A row's amount (.amt): a bar from the middle, its handle and its number. Its ground is in the Matrix's kept
        image; it paints only what moves. A drag left or right sets it (the bar's width for the whole travel, Shift a
        quarter as fast), one undo step a drag; a double-click sets none, on the number it opens a text box (as Enter
        does); the wheel nudges. */
    class Matrix::AmountBar final : public juce::Component
    {
    public:
        AmountBar(Matrix&, int index);

        /** The line it shows; repaints when what it shows changed. */
        void show(float amount, juce::Colour colour);
        [[nodiscard]] float amount() const noexcept { return value; }
        [[nodiscard]] juce::String text() const { return Matrix::percent(value); }
        [[nodiscard]] bool typing() const noexcept { return typingBox != nullptr; }
        bool setTypedText(const juce::String&);

        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed(const juce::KeyPress&) override;
        void focusGained(FocusChangeType) override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        /** Its place in its row: the bar's ground is 238 wide, 2 in, 3 down; the number ends at 292. */
        static constexpr float groundX = 2.0f, groundY = 3.0f, groundWidth = 238.0f, groundHeight = 14.0f, numberRight = 292.0f;
        static constexpr float fineDivisor = 4.0f, wheelStep = 1.0f / 50.0f;

    private:
        void openTyping();
        void closeTyping();
        [[nodiscard]] juce::Rectangle<float> numberArea() const;

        Matrix& owner;
        const int index;
        float value = 0.0f, dragStart = 0.0f, downX = 0.0f, wheelSum = 0.0f;
        juce::Colour colour;
        bool dragging = false, painted = false;
        std::unique_ptr<juce::TextEditor> typingBox, retiredBox;
    };
}
