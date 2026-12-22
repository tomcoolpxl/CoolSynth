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
namespace coolsynth::controls { class Knob; }

/*
    The Matrix tab (D375, WP05; the grid WP16 "The pick", D464/D465): every routing of the sound, as a grid of knobs and
    as a list. The rows are ModRoutings::rows(): each layer's matrix rows in use and its built-in rows, then the effect
    routes of each layer under its effects' group (Layer A effects, Layer B effects) and the routes to a master effect
    under Master effects (0.12.2). A layer's connections the engine always makes fold to one line,
    folded at first (D378). The grid, shown first (docs/design/mockups/coolsynth-etched-matrix-proposals.html,
    "Picked"): the sources in use across the top, the settings down the side in the list's groups, a card knob of the
    panel's own in each routing's cell bound to its amount, a sunk socket in each empty one (a double-click makes a
    routing at +25 %); a click on a knob opens its box beside the grid (Scaled by, Curve, Bypass, Show in the list,
    Remove). The list changes an amount (drag, Shift, double-click to none, the wheel, a typed value), a routing's
    source, what scales it and its curve, and removes a row. Dragging a source onto a knob comes with the source strip
    (WP08).

    A section like the others: everything still (the plates of the rows, their words, tags and arrows; the grid's
    heads, stripes, knobs' still parts, sockets and rings) is in its kept image, and only an amount moves: a row's bar
    and number, a knob's band and pointer, its dot and number (in a layer over every cell). The list and the grid
    scroll when they do not fit; that remakes the kept image. Its components are kept in pools and only hidden when a
    sound has fewer rows, so none is deleted inside its own click. Message thread.
*/
namespace coolsynth::panel
{
    /** A routing's curve as the list marks it, in its 20 by 14 (D431): the source's -1 to 1 across, what the engine's
        curve makes of it upward (sv3::applyCurve), Quantized as the drawing's stairs (0.9.7, WP23). */
    [[nodiscard]] juce::Path curveMark(int curve);

    class Matrix final : public Section
    {
    public:
        Matrix(Context, SynthAudioProcessor&, UiMap&, std::function<void()> changed);
        ~Matrix() override;

        /** 0.22.0 (D591): the section's rule at its foot, over the hint line; off when the modulation lane lies under the
            Matrix on its tab (the lanes apart by their gap alone). */
        void setFootRule(bool on);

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
            int group = 0;          // 0 layer A, 1 layer B, 2 and 3 layer A's and B's effects (their insert routes),
                                    // 4 the master effects (the routes to a master effect; 0.12.2)
            juce::String source;    // "Warmth", "LFO 1"
            juce::String via;       // what scales it, or empty
            juce::String curve;     // "Linear"
            juce::String owner;     // "A", "B" or "M": the grid's letter over its target
            bool fixed = false;     // a connection the engine always makes
            [[nodiscard]] juce::String target() const; // "Ladder · Cutoff", "Pitch"
            [[nodiscard]] bool sameStill(const Line&) const;
        };
        [[nodiscard]] const std::vector<Line>& lines() const noexcept { return shown; }
        /** The groups, in their order: "Layer A", "Layer B", "Layer A effects", "Layer B effects", "Master effects". */
        static constexpr int groupTotal = 5;
        [[nodiscard]] static juce::String groupName(int group);
        /** A group of effect routes (a layer's effects or the master effects), not of matrix rows. */
        [[nodiscard]] static constexpr bool effectGroup(int group) noexcept { return group >= 2; }
        /** The number in a group's head: a layer's matrix rows in use, or the effect routes. */
        [[nodiscard]] int groupCount(int group) const;
        /** 0.22.0: a group's head shows: the layers' always, an effects group only with a route in it. */
        [[nodiscard]] bool groupShown(int group) const { return ! effectGroup(group) || groupCount(group) > 0; }
        /** The routings as text under their groups, for the MCP's read_screen. */
        [[nodiscard]] juce::String says() const;
        /** A line's amount as its setting reads it ("-35 %"); empty for a connection the engine always makes. */
        [[nodiscard]] juce::String amountText(int line) const;

        /** The list's rows by their place from 0 (named matrix.row.N from 1): the line each shows. With a layer's
            connections the engine always makes folded, its rows are not among them (D378). -1 past the last. */
        [[nodiscard]] int lineAt(int position) const;
        [[nodiscard]] int rowsListed() const noexcept { return static_cast<int>(listed.size()); }
        /** The line a knob or a fixed connection's ring of the grid shows, or -1 for any other component (a socket). */
        [[nodiscard]] int lineOfCell(const juce::Component*) const;

        /** The grid's measures (WP16, the drawing's KG_*): its column heads from y 42, 39 high; its cells from x 213, a
            column 70 wide; its rows' window from y 82 to 10 above the tab's foot; a group's head 10 high, 8 under the
            row before it and 4 over its first row; a row 40 high, its knob's middle 20 down; the knob's box 44, its
            number 36 down it. */
        struct Grid
        {
            // WP42: in the designer's box: the heads 8 under its top, the cells from 258 (196 after the content's left, 62
            // since 0.25.0's frame of 20 to 1260) to the content's right, the rows' window to 6 over the foot line
            static constexpr int headsTop = 24, headsHeight = 39, cellsX = 258, columnWidth = 70, top = 64, bottomGap = 59;
            static constexpr int groupGap = 8, headHeight = 10, headGap = 4, rowHeight = 40, knobMiddle = 20, knob = 44;
            static constexpr float numberTop = 36.0f, numberHeight = 11.5f;
            static constexpr float socketRadius = 11.0f, printedRadius = 13.7f, dotRadius = 2.2f, ringRadius = 20.0f;
            static constexpr float fixedRadius = 7.0f, viaDot = 5.0f, bypassedOpacity = 0.4f, fullOpacity = 0.35f, fixedOpacity = 0.62f;
            static constexpr float addAmount = 0.25f; // a socket's double-click
            static constexpr int boxWidth = 300, boxGap = 16;
        };
        /** A cell of the grid: its row and column, the line it shows (-1 for a socket), and its part. */
        struct GridCell
        {
            enum class Kind { knob, socket, ring };
            Kind kind = Kind::socket;
            int row = 0, column = 0, line = -1;
            juce::Component* part = nullptr;
            bool full = false; // a socket of a layer with no free row of its kind: faded, takes nothing
        };
        /** A row of the grid: its group, the destination it moves (a line naming it) and which of that destination's
            rows it is (0 the first; a second routing of the same source and destination goes to a second row). */
        struct GridRow
        {
            int group = 0, line = -1, copy = 0, y = 0; // y: its top in the rows' window, unscrolled
        };
        /** A grid row's name as drawn (0.9.6, WP21 part 2 A): the setting beside the tag on the knob's middle line,
            whole; the type, when there is one, 12 over it from the setting's left edge in the quieter colour (the
            printed scale's in Graphite, the dim words' in Silver). Positions in the Matrix's own pixels. */
        struct GridName
        {
            juce::String tag, setting, type;
            juce::String code; // the tag's code ("G2", "AMP"): its colour by kind; the tag itself a slot's name (0.11.0, WP34 bundle 3)
            juce::Rectangle<float> tagBox;
            float settingX = 0.0f, settingMiddle = 0.0f, settingRight = 0.0f, typeMiddle = 0.0f, typeRight = 0.0f;
            juce::Colour settingColour, typeColour;
        };
        [[nodiscard]] GridName gridName(int row) const;
        static constexpr float gridTypeAbove = 12.0f;
        /** The grid's group number ("01"): the sources' orange, in Silver the grid number's darker one (WP21). */
        [[nodiscard]] juce::Colour gridGroupNumberColour() const;
        [[nodiscard]] const std::vector<GridCell>& gridCells() const noexcept { return gridCellList; }
        [[nodiscard]] const std::vector<GridRow>& gridRows() const noexcept { return gridRowList; }
        [[nodiscard]] const juce::StringArray& gridColumns() const noexcept { return gridColumnList; }
        /** A cell's knob box (Grid::knob square) in the Matrix's own coordinates, as scrolled now. */
        [[nodiscard]] juce::Rectangle<float> cellBox(int cell) const;
        /** The grid's scroll, across and down, in design pixels. */
        [[nodiscard]] juce::Point<int> gridScroll() const noexcept { return { gridScrollX, gridScrollY }; }
        /** The grid's cell the keys are on (WP12: one Tab stop), and whether its knob is taken (Enter: the arrows turn
            it until Escape). */
        [[nodiscard]] int gridCursor() const noexcept { return cursorCell; }
        [[nodiscard]] bool knobTaken() const noexcept { return taken; }
        /** The selected knob's box (WP16), open beside the grid while a routing is selected there. */
        [[nodiscard]] bool boxOpen() const;
        [[nodiscard]] juce::Rectangle<int> boxArea() const;
        /** Bypass (WP16): a routing kept but moving nothing, one undo step. */
        void setBypass(int index, bool bypassed);
        /** The grid's cell menu (WP16): Bypass, Show in the list, Remove. */
        void showCellMenu(int index, juce::Component& near);
        /** Lets the selection go: the box closes. */
        void deselect();
        /** A layer's connections the engine always makes: how many, and folding or opening them (one line, D378). */
        [[nodiscard]] int fixedCount(int layer) const;
        void toggleFixed(int layer);

        [[nodiscard]] bool showsGrid() const noexcept { return shownGrid; }
        void showGrid(bool grid);
        /** The list's scroll, in design pixels, and how far it goes. */
        [[nodiscard]] int scrollOffset() const noexcept { return scroll; }
        [[nodiscard]] int maxScroll() const;
        /** Scrolls the list (or the grid) so that line `index` is in view, its whole cell or row. */
        void bringIntoView(int index);
        [[nodiscard]] int selection() const noexcept { return selected; }
        void select(int index);

        /** The menus of a row: its source, what scales it, its curve. */
        enum class Menu { source, via, curve, target }; // 0.22.0: target, the fixed Env 2 row's (the EG card's Target)
        /** 0.22.0: line `index` is a layer's fixed Env 2 row, whose target the EG card's Target chooses (and so its menu). */
        [[nodiscard]] bool targetChoosable(int index) const;

        /** The MCP's ways in, by line: an amount as 0 to 1 of its bar (0.5 none), as a knob's travel, one undo step; a
            source, what scales a row and its curve by the choice's name. False, with the reason, when it cannot. */
        bool setAmountFromOutside(int index, float travel, juce::String& error);
        bool choose(int index, Menu, const juce::String& choice, juce::String& error);
        [[nodiscard]] juce::StringArray choicesFor(int index, Menu) const;
        /** Removes a row, one undo step. */
        void removeLine(int index);
        /** The grid's socket of column `column` on row `row` (their places in the grid) made a routing at +25 %, one undo
            step (WP16); false, with the reason, when it cannot be: "Layer A: all 24 mod slots in use." */
        bool makeAt(int column, int row, juce::String& why);
        /** As makeAt for a drag up or down from the socket (0.9.6, WP16's "adds and sets in one gesture"): the routing
            made at 0 inside a gesture on its amount, which `held` gets; the drag turns it and ends the gesture, one
            undo step. */
        bool holdAt(int column, int row, juce::String& why, juce::RangedAudioParameter*& held);
        /** The hint line's words for the grid's socket of `column` on `row` (WP11), or none where no socket is. */
        [[nodiscard]] juce::String squareHint(int column, int row) const;
        /** What a single click on the grid's socket `cell` (its index in the grid's cells) says on the hint line and to a
            screen reader, adding nothing (after 0.11.0): "Drag up or down to add a modulation · double-click: add at
            +25 %"; a faded socket's "Layer A: all 24 mod slots in use."; empty where no socket is. */
        [[nodiscard]] juce::String socketClickWords(int cell) const;
        /** The single click's words said (the hint line and the announcer, through onNotice); false where no socket is. */
        bool saySocketClick(int cell);
        /** The words a single click on an empty socket says. */
        static juce::String socketHowWords();
        /** The cell index of a socket (the MCP's matrix.cell.* name found), -1 for anything else. */
        [[nodiscard]] int socketCellOf(const juce::Component*) const;
        /** The socket's double-click, as the MCP's click with the choice "double-click": a routing at +25 %, one undo
            step; false with the reason said where it cannot be. */
        bool doubleClickSocket(const juce::Component*);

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

        /** The keys' Tab path through it (WP12): false for a control of a list row that is not the cursor's, so Tab goes
            from the cursor's row into its own amount, Source, Scaled by, Curve and Remove only. */
        [[nodiscard]] bool takesTab(juce::Component&) const;
        /** The list's row the keys' focus sits on (its place from 0, matrix.row.N from 1): the selected routing's, else
            the first; -1 with none. The grid's knob likewise (a line: the selected routing's, else the first knob's). */
        [[nodiscard]] int cursorRow() const;
        [[nodiscard]] int gridCursorLine() const;

        class AmountBar;
        class Row;
        class Socket;
        class FixedRing;
        class NumberLayer;
        class Box;
        class MenuCell;
        class Fold;

    private:
        /** A faded socket's words, for grid row `row`: "Layer A: all 24 mod slots in use." */
        [[nodiscard]] juce::String fullWords(int row) const;
        friend class AmountBar;
        friend class Row;
        friend class Socket;
        friend class FixedRing;
        friend class NumberLayer;
        friend class Box;
        friend class MenuCell;
        friend class Fold;

        [[nodiscard]] std::vector<Line> linesNow();
        void refresh();
        void rebuild();       // the lines' still parts changed: rows, cells and names follow, the kept image is made again
        void layOutList();    // which lines the list shows and where (the folds), its rows and their names
        bool makeOrHoldAt(int column, int row, juce::String& why, bool hold, juce::RangedAudioParameter*& held);
        void layOutGrid();    // the grid's columns, rows and cells, their knobs, sockets and rings and their names
        void placeRows();     // after a scroll or a resize
        void placeCells();
        void placeBox();      // the selected knob's box beside the grid, or hidden
        [[nodiscard]] int gridContentHeight() const;
        [[nodiscard]] int gridContentWidth() const;
        [[nodiscard]] int gridBottom() const;
        [[nodiscard]] int cellOfLine(int line) const;
        [[nodiscard]] bool isLine(int index) const;
        void bringCellIntoView(int cell); // scrolls the grid so the cell is in view, its number too
        /** The grid's keys on cell `cell` (WP12, the APG's grid): the arrows to the next cell that way, sockets too;
            Enter takes a knob, then the arrows turn it until Escape lets it go. True when the key was taken. */
        bool cellKey(const juce::KeyPress&, int cell);
        void moveCursorTo(int cell);
        void paintGridHeads(juce::Graphics&);
        void paintCell(juce::Graphics&, const GridCell&, juce::Point<float> knobTopLeft);
        [[nodiscard]] juce::String cellName(int cell) const;
        [[nodiscard]] float lineOpacity(int line) const;
        void setScroll(int list, int gridX, int gridY);
        void showMenu(int index, Menu, juce::Component& near);
        void paintFold(juce::Graphics&, int layer, float y);
        [[nodiscard]] juce::RangedAudioParameter* amountParameter(int index) const;
        [[nodiscard]] juce::AudioParameterChoice* targetSetting(int layer) const; // 0.22.0: a layer's env2Target
        /** 0.22.0: the fixed Env 2 row's Target set to choice `choice`, one undo step. */
        void setTarget(int index, int choice);
        [[nodiscard]] juce::Colour sourceColour(int source) const;
        /** 0.18.1: a source's name on its list well, lifted where it reads faint there (Ice's darker macros). */
        [[nodiscard]] juce::Colour wellWordsColour(int source) const;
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
        juce::String typedWords;       // letters typed within 500 ms make one search (WP12)
        juce::uint32 typedAt = 0;

        SynthAudioProcessor& synth;
        coolsynth::ui::ModRoutings& routings;
        coolsynth::ui::ViewState& view;
        UiMap& map;
        std::function<void()> changed;

        CapButton gridButton, listButton;
        juce::Rectangle<float> gridCap, listCap; // WP42: their places on the foot line (resized)
        std::unique_ptr<juce::Component> listArea, gridArea; // they clip what scrolls
        std::unique_ptr<juce::Component> cellsArea;          // inside the grid's: the cells' window, cut at the tab's right edge
        std::unique_ptr<NumberLayer> numbers;                // over every cell: the knobs' dots and numbers
        std::unique_ptr<Box> box;
        std::vector<std::unique_ptr<Row>> rowPool;
        std::vector<std::unique_ptr<coolsynth::controls::Knob>> knobPool;
        std::vector<std::unique_ptr<Socket>> socketPool;
        std::vector<std::unique_ptr<FixedRing>> ringPool;
        std::vector<Line> shown;
        std::vector<int> listed;                  // the list's rows: the line each shows
        std::vector<int> lineY;                   // each listed row's top in the list's content
        std::array<int, groupTotal> groupY {};
        std::array<int, 2> foldY { -1, -1 };      // each layer's fold line's top, or -1 with none
        // 0.32.0 (D647): with a busy sound the routes in two columns, Layer A at the left, Layer B at the right; each
        // listed row's, group's and fold's column (0 or 1)
        bool twoColumns = false;
        std::vector<int> lineColumn;
        std::array<int, groupTotal> groupColumn {};
        std::array<int, 2> foldColumn {};
    public:
        /** True while the list stands in two columns (0.32.0). */
        [[nodiscard]] bool inTwoColumns() const noexcept { return twoColumns; }
        /** A listed row's column, 0 or 1 (0.32.0). */
        [[nodiscard]] int columnOfRow(int place) const { return place >= 0 && place < static_cast<int>(lineColumn.size()) ? lineColumn[static_cast<std::size_t>(place)] : 0; }
    private:
        [[nodiscard]] int columnX(int column) const noexcept;
        [[nodiscard]] int columnWidth() const noexcept;
        std::array<std::unique_ptr<Fold>, 2> folds;
        int contentHeight = 0;
        int scroll = 0, gridScrollX = 0, gridScrollY = 0;
        bool shownGrid = false;
        bool footRule = true;
        int selected = -1;
        juce::String selectedKey;
        float wheelSum = 0.0f;

        // The grid: its columns (the sources in use, by name), its rows, a cell for each pair and each routing
        juce::StringArray gridColumnList;
        std::vector<int> columnLine;              // the first line of each column's source, for its colour and number
        std::vector<GridRow> gridRowList;
        std::vector<GridCell> gridCellList;
        std::array<int, groupTotal> gridGroupY {};         // each group head's top in the rows' window
        int gridHeight = 0;                       // the rows' content, 8 under the last
        int cursorCell = -1;
        bool taken = false;
        juce::String cursorKey;                   // the cursor's cell by its name, kept through a rebuild
        juce::String selectAfterAdd;              // a socket's new routing (keyOf), selected when it shows
        bool focusAfterAdd = false;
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

        /** Its place in its row (WP42): the track 220 wide, 12 down; the value well after it, the number in it. */
        // WP42: the designer's track 220 by 6, 12 down; his value well 68 by 20, 5 down, 12 after the track
        static constexpr float groundX = 0.0f, groundY = 12.0f, groundWidth = 220.0f, groundHeight = 6.0f;
        static constexpr float wellX = 232.0f, wellY = 5.0f, wellWidth = 68.0f, wellHeight = 20.0f;
        static constexpr float numberRight = wellX + wellWidth;
        static constexpr float fineDivisor = 4.0f, wheelStep = 1.0f / 50.0f;

    private:
        void openTyping();
        void closeTyping();
        [[nodiscard]] juce::Rectangle<float> numberArea() const;

        Matrix& owner;
        const int index;
        float value = 0.0f, dragStart = 0.0f, downX = 0.0f, wheelSum = 0.0f;
    public:
        /** Its track's width: 220, or 110 in a half-width row (0.32.0); the value after it, 12 on. */
        float track = groundWidth;
    private:
        juce::Colour colour;
        bool dragging = false, painted = false;
        juce::RangedAudioParameter* held = nullptr; // the amount whose gesture the drag opened, closed at its end (WP15)
        std::unique_ptr<juce::TextEditor> typingBox, retiredBox;
        controls::ValueEvents events;

    public:
        /** To `amount` (-1 to 1), one undo step: the screen reader's value, Home and End (WP12). */
        void setAmountTo(float amount);
        /** The value events raised (WP12): for tests. */
        [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }
    };
}
