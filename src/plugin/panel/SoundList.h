#pragma once

#include <memory>
#include <vector>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

namespace coolsynth::ui { class InterfaceModel; struct ListView; }

/*
    The sound list (D375, WP04): the search, the switch between rooms and kinds, and InterfaceModel's list as it is
    (browserList(), clickBrowserRow, setSearch): the rooms, a room's sounds, the kinds, what a search found, whatever a
    controller's knobs are on (D404). Each row is a
    component and in the map ("list.row.1" is the list's first row, "row.1" too). Up and down, the wheel and a right click work it as
    the old screen did. A click loads the whole sound (WP14: no hidden Into); a row's menu loads into a layer.
    0.25.0 (D604, the designer's page "Consolidate master stuff"): no lane of its own; a popup under the bar's middle
    plate, over every section as a menu is, opened and closed by a click on the sound's name (Board::openBrowser). Its
    head names the room of the sound playing; its foot's "Browse…" opens the full browser. Escape, a click outside it
    and the name's second click close it; a row's click loads and leaves it open.
*/
namespace coolsynth::panel
{
    class SoundList final : public Section
    {
    public:
        SoundList(Context, coolsynth::ui::InterfaceModel&, UiMap&, std::function<void()> changed);
        ~SoundList() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void poll() override;

        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseDown(const juce::MouseEvent&) override;
        /** Escape closes it (onClose). */
        bool keyPressed(const juce::KeyPress&) override;
        /** Only its plate takes the mouse: its soft shadow round it is see-through. */
        bool hitTest(int x, int y) override;
        /** The popup's plate in its coordinates: the middle plate's width (457) and plateHeightFor(rowsShown()) high. */
        [[nodiscard]] juce::Rectangle<float> plateArea() const;
        /** The display (a well) under the head, in its coordinates. */
        [[nodiscard]] juce::Rectangle<float> listArea() const;
        /** Its bounds on a board `boardHeight` high: the plate 4 under the bar's middle plate and as wide, with the rows
            rowsOn gives, ending 4 or more over the board's foot; moved up over the bar only where not even three rows
            fit under it (D604); its shadow's room round it, cut at the board's foot (never past the window's foot). */
        [[nodiscard]] static juce::Rectangle<int> boundsOn(int boardHeight);
        /** The rows its display holds on a board `boardHeight` high: five (visibleRows) where they fit under the bar's
            middle plate, else as many as fit there down to fewestRowsUnder (two on the 474 high board of Controls
            and Keys), else as many as fit, five at most, between the top bar's foot and the board's (D604: the popup
            never runs past the window's foot and never grows it; the rows scroll inside the display). */
        [[nodiscard]] static int rowsOn(int boardHeight);
        /** The plate's height with `rows` rows in its display: 252 with five, 196 with three. */
        [[nodiscard]] static float plateHeightFor(int rows);
        /** Laid out for a board `boardHeight` high (the board's layOut and openBrowser): its rows (rowsOn), its bounds
            (boundsOn), and the display, the rows and the foot placed again where the rows changed. */
        void fitTo(int boardHeight);
        /** The rows its display holds now (rowsOn of the board it was fitted to). */
        [[nodiscard]] int rowsShown() const noexcept { return shownRows; }
        /** The plate: 8 of padding, the room line 16, 6, the head 28, 4, the list's well 148 (five rows), 6, the foot 28, 8. */
        static constexpr float platePad = 8.0f, roomLineHeight = 16.0f, footHeight = 28.0f;
        /** 0.32.0 (D647): Init's heading 16, 4, its row 28, 12 with the hair line: 60 over the room line. */
        static constexpr float initBlock = 60.0f;
        static constexpr float plateHeight = platePad + initBlock + roomLineHeight + 6.0f + 28.0f + 4.0f + 148.0f + 6.0f + footHeight + platePad; // 312, five rows
        /** The soft shadow's room left of and over the plate (kit::softShadowArea: 40 round it, 8 down). */
        static constexpr float shadowLeft = 40.0f, shadowTop = 32.0f;

        /** The room of the sound playing, its head's line (the board's; the top bar's room words). */
        std::function<juce::String()> roomLine;
        /** "Browse…" in its foot: the full browser ("list.browse"). */
        std::function<void()> onBrowse;
        /** 0.32.0 (D647): Init at the top ("list.init"): the board loads the Init sound. */
        std::function<void()> onInit;
        /** Escape in it, or in the empty search: the board closes it. */
        std::function<void()> onClose;

        /** As if typed into the search field, at once. */
        void typeSearch(const juce::String& text);
        void focusSearch();
        [[nodiscard]] juce::TextEditor& searchField() noexcept;

        /** The list as text: its title, its rows with the cursor and what plays. */
        [[nodiscard]] juce::String says() const;

        /** The most rows the display shows (WP42's five), on a board with room for them under the name; fewer on a
            shorter board (rowsOn, rowsShown). */
        static constexpr int visibleRows = 5;
        /** The fewest rows the popup shows under the name; with less room it moves up over the bar instead. */
        static constexpr int fewestRowsUnder = 2;

        class Row;
        class SearchField;
        class MenuSpot;
        class RowsBox;
        class ScrollMark;
        class ClearCross;
        class NoHit;

        /** The names a row cuts with an ellipsis, of every row listed (in view or not): for the snapshot's list. */
        [[nodiscard]] juce::StringArray cutNames() const;
        /** A row's width: the display less 4 each side, and 6 for the scroll mark while it shows (WP30). */
        [[nodiscard]] float rowWidth() const;

        /** A sound row's menu (WP10 chunk 6, D402 look B): opened by a right-click on the row, or the MCP's click on
            "list.row.N.menu"; at the row's middle, 16 after its name's end (coolsynth-etched-questions-7.html?q=6). */
        void openMenu(int row);
        /** Brings a row (0 the first listed) into the display's view, as the wheel would, when it lies outside it: the
            MCP's picture or click of "list.row.N" on a short window (D604: every row reachable, the display scrolls). */
        void showRow(int row);
        /** The list's plate in the board, the small boxes' middle (D427). */
        [[nodiscard]] juce::Rectangle<float> listOnBoard() const;

    private:
        /** The search's count said when the typing rests (WP12). */
        void sayCountLater();
        /** Each sound row's "list.row.N.menu" in the map, again after the open menu took the name. */
        void nameOpeners();
        void rebuildRows(const coolsynth::ui::ListView&);
        /** A row's words on the hint line (WP11): a sound loads, a room or kind opens, the rows above them by name. */
        [[nodiscard]] juce::String rowHint(const coolsynth::ui::ListView&, int row) const;
        void placeRows();
        void chooseKinds(bool byKind);
        /** WP12: the list's keys on a focused row; a letter jumps to the next row starting with what was typed. */
        bool rowKey(const juce::KeyPress&);
        /** True while the keys' focus is on one of the rows (it follows the cursor as the rows are made anew). */
        [[nodiscard]] bool focusInRows() const;
        /** Only the cursor's row takes Tab (a list is one stop of the keys). */
        void rove();

        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        std::function<void()> changed;
        std::unique_ptr<SearchField> search;
        CapButton byRoom, byKind, browse;
        CapButton initRow; // 0.32.0 (D647): Init at the very top
        /** The head on whole pixels (D406): the search, By room and By kind 8 apart, By kind ending with the list. */
        void layOutHead();
        /** The head, the display and what lies on it, and the foot, placed in the plate. */
        void placeLane();
        juce::Rectangle<float> searchArea, byRoomArea, byKindArea, browseArea, initArea;
        juce::String shownRoom; // the room line as drawn in the kept image
        std::vector<std::unique_ptr<Row>> rows;
        std::unique_ptr<RowsBox> box; // the rows' parent, a list to a screen reader (WP12)
        std::unique_ptr<ScrollMark> scrollMark;    // "list.scroll" (WP30): the track and the part in view
        std::unique_ptr<ClearCross> clearCross;    // the search's × while searched
        std::unique_ptr<NoHit> noHit;              // "No sounds found" under ‹ Back
        bool shownSearched = false;                // the search well's ring drawn in the kept image
        /** A search with no hit: only ‹ Back listed. */
        [[nodiscard]] bool foundNothing() const;
        /** After a change of rows, of the first row in view or of the search: the mark, the ×, the words. */
        void placeExtras();
        juce::String typed;
        juce::uint32 typedAt = 0;
        juce::String shownTitle;
        int shownCursor = -2, shownUsed = -2;
        float wheelSum = 0.0f;
        int scrolledTo = -1; // the first row in view after the wheel scrolled (WP27 pick 1 A); -1: around the cursor
        int shownRows = visibleRows; // the rows the display holds on the board it was fitted to (rowsOn)
        [[nodiscard]] int firstShown() const;
    };
}
