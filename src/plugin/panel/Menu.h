#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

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

    A row may hold rows of its own (WP11's Host ›, Change type ›, Swap with ›; WP12 asks for it so): pointed at,
    clicked, or Right or Enter on it, they open on a plate beside it, the menu staying open; Left or Escape closes
    them again. A row of theirs picked hands its id back as any row's.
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
            std::vector<Item> children; // rows of its own, opened beside it (its right-hand words "›" when it has none)
            bool choice = false;        // its rows a choice: each with a lens, the ticked one lit (Change type ›)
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
            // its name in the board's map while it is open (D443, WP10 chunk 6), and each row's as "<name>.<its words>",
            // so the MCP reads, clicks and pictures it; empty: none
            juce::String mapName;
        };

        Menu(const kit::Skin&);
        ~Menu() override;

        /** Opens a menu next to `near` (a component on the board): under it, else over it, kept inside the board. Picked
            calls back with the row's id; closed with nothing picked, with 0. One menu at a time. */
        void show(Spec spec, juce::Component& near, std::function<void(int)> picked);
        /** Opens it on the board `near` lies on. */
        static void showFor(juce::Component& near, Spec spec, std::function<void(int)> picked);
        /** Opens a menu at a point of the board (WP10 chunk 6, the sound list's row menu): its top left there, or, where
            the board has no room under it, its bottom left there, upward (coolsynth-etched-questions-7.html?q=6). */
        void showAt(Spec spec, juce::Point<float> at, std::function<void(int)> picked);
        void close(int id = 0);
        [[nodiscard]] bool showing() const noexcept { return isVisible(); }
        /** What opened it (`show`'s `near`), for the focus to go back to when it closes (WP12); null after showAt. */
        [[nodiscard]] juce::Component* opener() const noexcept { return openedBy.getComponent(); }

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
        /** The open row's own rows, beside it; empty while none is open. */
        [[nodiscard]] std::vector<Shown> subRows() const;
        /** The row whose own rows are open, by its words; empty for none. */
        [[nodiscard]] juce::String openRow() const;
        /** Opens the own rows of the row with these words, as pointing at it does; false when it has none. */
        bool openRowNamed(const juce::String& text);
        [[nodiscard]] juce::Rectangle<float> subPlateArea() const; // in the board; empty while none is open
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
        void paintMain(juce::Graphics&);
        /** show() and showAt()'s shared work, with the place worked out by layOut. */
        void open(Spec spec, std::function<void(int)> picked, const std::function<void()>& place);
        /** The names in the board's map while open (Spec::mapName): the plate's and each row's; taken out on close. */
        void nameParts();
        void unnameParts();
        int rowAt(juce::Point<float> inBoard) const;
        int subRowAt(juce::Point<float> inBoard) const;
        void light(int index);
        void lightSub(int index);
        /** Opens the own rows of the placed row `index` beside it (-1 closes them); `lightFirst` lights their first. */
        void openSub(int index, bool lightFirst);
        void moveSubLight(int step);
        void nameSubParts();
        void unnameSubParts();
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
        juce::Component::SafePointer<juce::Component> openedBy;
        // the open row's own rows: which placed row, theirs placed in the board, the lit one
        int subOf = -1, subLit = -1;
        std::vector<Placed> subPlaced; // areas in the sub plate
        juce::Rectangle<float> subPlate;
        bool subChoice = false;
        std::optional<juce::Point<float>> openedAt; // showAt's point, else none
        // the map's parts (made as needed, kept, never deleted while open): the plate, and a spot on each row
        class Spot;
        std::unique_ptr<Spot> plateSpot;
        std::vector<std::unique_ptr<Spot>> rowSpots;
        std::vector<std::unique_ptr<Spot>> subSpots; // the open row's own rows' spots
        UiMap* namedIn = nullptr;
    };
}
