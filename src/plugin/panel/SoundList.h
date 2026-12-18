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
    the old screen did. A click loads the whole sound (WP14: no hidden Into); a row's menu loads into a layer. The Arp
    and Chord lanes beside it are ArpBox (0.10.1, WP30).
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
        /** Only the Sounds lane takes the mouse (0.10.1): the section is the lanes' ground from the strip to the hint
            line, the Arp, Chord and Macros lying over the rest. */
        bool hitTest(int x, int y) override;
        /** The Sounds lane in its coordinates (WP30: 16, 8, 192 high; WP38: 398 wide with the Arp on, 678 with it off). */
        [[nodiscard]] juce::Rectangle<float> laneArea() const;
        /** The display (a well) under the head, in its coordinates. */
        [[nodiscard]] juce::Rectangle<float> listArea() const;
        /** WP38: the Arp in view on or off; the lane narrows or widens, everything in it placed again at once. */
        void setArpOn(bool on);
        /** WP42: the Pinned bar shown or hidden moves the lanes' top; the lane and its parts follow. */
        void setPinnedShown(bool shown);
        [[nodiscard]] bool arpOnShown() const noexcept { return arpOn; }

        /** As if typed into the search field, at once. */
        void typeSearch(const juce::String& text);
        void focusSearch();
        [[nodiscard]] juce::TextEditor& searchField() noexcept;

        /** The list as text: its title, its rows with the cursor and what plays. */
        [[nodiscard]] juce::String says() const;

        static constexpr int height = 195;
        static constexpr int visibleRows = 5;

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
        CapButton byRoom, byKind;
        /** The head on whole pixels (D406): the search, By room and By kind 8 apart, By kind ending on 487 with the list. */
        void layOutHead();
        /** The head, the display and what lies on it, placed in the lane as wide as it is now (WP38). */
        void placeLane();
        bool arpOn = false; // WP38: the Arp in view on, the lane 244 wide; off, 524 (WP42)
        bool pinnedShown = true; // WP42: the Pinned bar over the lanes
        juce::Rectangle<float> searchArea, byRoomArea, byKindArea;
        std::vector<std::unique_ptr<Row>> rows;
        std::unique_ptr<RowsBox> box; // the rows' parent, a list to a screen reader (WP12)
        std::unique_ptr<juce::Component> laneSpot; // "lane.sounds" for the MCP: no mouse, no keys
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
        [[nodiscard]] int firstShown() const;
    };
}
