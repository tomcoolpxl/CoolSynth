#pragma once

#include <array>
#include <memory>
#include <vector>

#include "interface/ModRoutings.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/SettingValue.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The Matrix tab (D375, WP05): every routing of the sound, as a list and as a grid
    (coolsynth-etched-window.html, states "Matrix, list" and "Matrix, grid"). The rows are ModRoutings::rows(): each
    layer's matrix rows in use and its built-in rows, then the effect routes of both layers as the master effects'
    group. A layer's connections the engine always makes fold to one line, folded at first (D378). The list changes an
    amount (drag, Shift, double-click to none, the wheel, a typed value), a routing's source, what scales it and its
    curve, and removes a row; the grid shows the same as a pin board: a click on a lens selects its routing, a drag up
    or down changes its amount, a double-click on an empty square makes one at 50 % (D378). Dragging a source onto a
    knob comes with the source strip (WP08).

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
        /** A line's amount as its setting reads it ("-35 %"); empty for a connection the engine always makes. */
        [[nodiscard]] juce::String amountText(int line) const;

        /** The list's rows, numbered as matrix.row.N (from 0): the line each shows. With a layer's connections the engine
            always makes folded, its rows are not among them (D378). -1 past the last. */
        [[nodiscard]] int lineAt(int position) const;
        [[nodiscard]] int rowsListed() const noexcept { return static_cast<int>(listed.size()); }
        /** The line a lens of the grid shows, or -1 when the component is none of them. */
        [[nodiscard]] int lineOfCell(const juce::Component*) const;
        /** A layer's connections the engine always makes: how many, and folding or opening them (one line, D378). */
        [[nodiscard]] int fixedCount(int layer) const;
        void toggleFixed(int layer);

        [[nodiscard]] bool showsGrid() const noexcept { return shownGrid; }
        void showGrid(bool grid);
        /** The list's scroll, in design pixels, and how far it goes. */
        [[nodiscard]] int scrollOffset() const noexcept { return scroll; }
        [[nodiscard]] int maxScroll() const;
        /** Scrolls the list (or the grid) so that line `index` is in view. */
        void bringIntoView(int index);
        [[nodiscard]] int selection() const noexcept { return selected; }
        void select(int index);

        /** The menus of a row: its source, what scales it, its curve. */
        enum class Menu { source, via, curve };

        /** The MCP's ways in, by line: an amount as 0 to 1 of its bar (0.5 none), as a knob's travel, one undo step; a
            source, what scales a row and its curve by the choice's name. False, with the reason, when it cannot. */
        bool setAmountFromOutside(int index, float travel, juce::String& error);
        bool choose(int index, Menu, const juce::String& choice, juce::String& error);
        [[nodiscard]] juce::StringArray choicesFor(int index, Menu) const;
        /** Removes a row, one undo step. */
        void removeLine(int index);
        /** The grid's empty square of source `source` and target `target` (their places in the grid) made a routing
            at 50 %, one undo step (D378); false, with the reason said on the hint line, when it cannot be. */
        bool makeAt(int source, int target, juce::String& why);
        /** The hint line's words for the grid's empty square of `source` and `target` (WP11), or none where no empty
            square is. */
        [[nodiscard]] juce::String squareHint(int source, int target) const;

        /** A row's curve as it is lettered (D442): "Exp" and "Log" where the whole word would come nearer the remove
            button than a bar's name comes to its value (curveNear, Rack.cpp's nameGap); every other curve, and these where
            they fit, whole. The menu, the hint line and the host keep the whole names. */
        [[nodiscard]] static juce::String curveLettered(const juce::String& curve);
        /** How far a curve's lettered word (as curveLettered gives it) ends before the remove button, in design pixels;
            below 0 it runs under it. For tests. */
        [[nodiscard]] static float curveGap(const juce::String& lettered);
        static constexpr float curveNear = 1.95f;

        /** What the hint line should say for a while (the board shows it). */
        std::function<void(const juce::String&)> onNotice;

        void mouseDoubleClick(const juce::MouseEvent&) override;
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;

        /** The keys' Tab path through it (WP12): false for a control of a list row that is not the cursor's, so Tab goes
            from the cursor's row into its own amount, Source, Scaled by, Curve and Remove only. */
        [[nodiscard]] bool takesTab(juce::Component&) const;
        /** The list's row the keys' focus sits on (its place, matrix.row.N from 0): the selected routing's, else the
            first; -1 with none. The grid's lens likewise (a line: the selected routing's lens, else the first). */
        [[nodiscard]] int cursorRow() const;
        [[nodiscard]] int gridCursorLine() const;

        class AmountBar;
        class Row;
        class Cell;
        class MenuCell;
        class Fold;

    private:
        friend class AmountBar;
        friend class Row;
        friend class Cell;
        friend class MenuCell;
        friend class Fold;

        [[nodiscard]] std::vector<Line> linesNow();
        void refresh();
        void rebuild();       // the lines' still parts changed: rows, cells and names follow, the kept image is made again
        void layOutList();    // which lines the list shows and where (the folds), its rows and their names
        void placeRows();     // after a scroll or a resize
        void placeCells();
        void setScroll(int list, int gridX, int gridY);
        void showMenu(int index, Menu, juce::Component& near);
        void paintFold(juce::Graphics&, int layer, float y);
        [[nodiscard]] juce::RangedAudioParameter* amountParameter(int index) const;
        [[nodiscard]] juce::Colour sourceColour(int source) const;
        [[nodiscard]] juce::Colour tagColour(const juce::String& tag) const;
        [[nodiscard]] bool listShowing() const;
        void paintList(juce::Graphics&);
        void paintGrid(juce::Graphics&);
        void paintLine(juce::Graphics&, int place, float y); // place: the row's place in the list
        /** WP12: the list's and the grid's Tab stops, names and descriptions as the routings are now. */
        void updateStops();
        /** The list's keys on row `place` (WP12, the APG's listbox): Up, Down, Page keys, Home, End and a typed letter
            select another routing and move the focus onto its row. */
        bool listKey(const juce::KeyPress&, int place);
        /** The grid's arrows on the lens of pin `pin`: the focus to the next lens that way. */
        bool gridKey(const juce::KeyPress&, int pin);
        juce::String typedWords;       // letters typed within 500 ms make one search (WP12)
        juce::uint32 typedAt = 0;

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
        std::vector<int> listed;                  // the list's rows: the line each shows
        std::vector<int> lineY;                   // each listed row's top in the list's content
        std::array<int, 3> groupY {};
        std::array<int, 2> foldY { -1, -1 };      // each layer's fold line's top, or -1 with none
        std::array<std::unique_ptr<Fold>, 2> folds;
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
        does); the wheel nudges. `index` is its row's place in the list (matrix.row.N), not the line's. */
    class Matrix::AmountBar final : public juce::Component
    {
    public:
        AmountBar(Matrix&, int index);

        /** The line it shows; repaints when what it shows changed. */
        void show(float amount, juce::Colour colour);
        [[nodiscard]] float amount() const noexcept { return value; }
        /** The number it shows: the amount's setting's own text (D378). */
        [[nodiscard]] juce::String text() const;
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
        controls::ValueEvents events;

    public:
        /** To `amount` (-1 to 1), one undo step: the screen reader's value, Home and End (WP12). */
        void setAmountTo(float amount);
        /** The value events raised (WP12): for tests. */
        [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }
    };
}
