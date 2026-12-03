#pragma once

#include <functional>
#include <vector>

#include "plugin/panel/Parts.h"

/*
    The panel's menus in the etched look (D402, look B of docs/design/mockups/coolsynth-etched-menus.html, measured at
    one CSS pixel on one device pixel in build/wp11-menus-measure/): the kit's plate with the unfolded card's shadow,
    the sound list's rows 22 high, the row under the mouse with the list's wash, a head line in the small lettering,
    thin separators, a dim row that is not available, right-hand text. In a choice menu every row has a lens and the
    current one's is lit. A long menu stands in columns side by side, with a head each where it has groups.

    The panel's own component, not JUCE's PopupMenu with a look: it lies on the board, so it is scaled with it and
    stays inside the window, and is drawn with the kit's lettering and shadows. It works as JUCE's menus did: the
    arrows move the lit row (left and right to the next column), Enter or Return picks it, Escape or a click outside
    closes it with nothing picked, a mouse button let go on a row picks it. Message thread.
*/
namespace coolsynth::panel
{
    class Menu final : public juce::Component
    {
    public:
        struct Item
        {
            enum class Kind { row, separator };
            Kind kind = Kind::row;
            juce::String text, right; // right: a shortcut or a submenu's arrow
            int id = 0;               // handed back when picked; 0 is never a row's
            bool enabled = true, ticked = false;
            bool lens = false;        // a lens before its words, lit while ticked, in a menu that is not a choice (D404: Solo)
        };

        struct Column
        {
            juce::String head; // empty: none
            std::vector<Item> items;
        };

        struct Spec
        {
            juce::String head;          // the menu's head line, empty for none (a column's own heads stand instead)
            bool choice = false;        // every row with a lens, the ticked one lit
            std::vector<Column> columns; // one, or a group each side by side
            std::vector<Item> above;     // rows across the whole menu above its groups (D405: Scaled by's "None")
        };

        Menu(const kit::Skin&);
        ~Menu() override;

        /** Opens a menu next to `near` (a component on the board): under it, else over it, kept inside the board. Picked
            calls back with the row's id; closed with nothing picked, with 0. One menu at a time. */
        void show(Spec spec, juce::Component& near, std::function<void(int)> picked);
        /** Opens it on the board `near` lies on. */
        static void showFor(juce::Component& near, Spec spec, std::function<void(int)> picked);
        void close(int id = 0);
        [[nodiscard]] bool showing() const noexcept { return isVisible(); }

        void paint(juce::Graphics&) override;
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;
        void focusLost(FocusChangeType) override;

        // ---- For tests ----
        struct Shown
        {
            juce::String text, right;
            int id = 0, column = 0;
            bool enabled = true, ticked = false, lit = false;
            juce::Rectangle<float> area; // in the board
        };
        [[nodiscard]] std::vector<Shown> rows() const;
        [[nodiscard]] juce::StringArray heads() const;
        [[nodiscard]] juce::Rectangle<float> plateArea() const; // in the board
        [[nodiscard]] const Spec& spec() const noexcept { return shownSpec; }

        static constexpr float rowHeight = 22.0f;
        /** A column never holds more rows (D405): a longer list stands in columns side by side (a Sample's list). */
        static constexpr int maxRowsInColumn = 20;

    private:
        struct Placed
        {
            const Item* item = nullptr;
            int column = 0;
            juce::Rectangle<float> area; // in the plate
        };
        void layOut(juce::Rectangle<float> near);
        int rowAt(juce::Point<float> inBoard) const;
        void light(int index);
        void moveLight(int step, bool acrossColumns);
        juce::Rectangle<int> rowRepaintArea(int index) const;

        const kit::Skin& skin;
        Spec shownSpec;
        std::function<void(int)> onPicked;
        std::vector<Placed> placed;
        std::vector<juce::Rectangle<float>> columnAreas; // in the plate
        std::vector<float> headLines;                     // each column's head's middle, in the plate
        juce::Rectangle<float> plate;                     // in the board
        float headBottom = 0.0f;
        float aboveBottom = 0.0f;                         // where the rows above the groups end, in the plate; 0: none
        int lit = -1;
        bool downInside = false;
    };
}
