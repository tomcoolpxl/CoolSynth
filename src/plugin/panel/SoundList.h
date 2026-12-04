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
    component and in the map ("row.1" is the list's first row). Up and down, the wheel and a right click work it as
    the old screen did. "Into A / B" beside By room and By kind shows and sets the layer a single-layer sound loads
    into (D406). The drawing's Arp and Chord plates beside it are not in this package.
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

    private:
        void rebuildRows(const coolsynth::ui::ListView&);
        /** A row's words on the hint line (WP11): a sound loads, a room or kind opens, the rows above them by name. */
        [[nodiscard]] juce::String rowHint(const coolsynth::ui::ListView&, int row) const;
        void placeRows();
        void chooseKinds(bool byKind);

        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        std::function<void()> changed;
        std::unique_ptr<SearchField> search;
        CapButton byRoom, byKind, intoA, intoB;
        /** The head on whole pixels (D406): the search, By room and By kind 8 apart, "Into" 6 before A, A and B 8 apart,
            B ending on 487 with the list. */
        void layOutHead();
        juce::Rectangle<float> searchArea, byRoomArea, byKindArea, intoAArea, intoBArea;
        float intoX = 0.0f;
        std::vector<std::unique_ptr<Row>> rows;
        juce::String shownTitle;
        int shownCursor = -2, shownUsed = -2;
        float wheelSum = 0.0f;
    };
}
