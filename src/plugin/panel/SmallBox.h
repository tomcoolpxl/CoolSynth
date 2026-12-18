#pragma once

#include <functional>
#include <memory>
#include <optional>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

/*
    The small boxes of the sound list's row menu (WP10 chunk 6, D417, D427): Rename… (coolsynth-etched-questions-3.html
    ?q=7 way B), its "Name already in use" line and its Replace step (questions-7.html ?q=3, way A's place, way B's step),
    and Delete… (questions-3.html ?q=8 way C). From the closed lid's list each sits centred over the list
    (questions-7.html ?q=2 way B). The dialogs' edge (D421).

    It covers the board while open, so the panel under it takes no click: a click beside the Delete box cancels it, the
    Rename box and its Replace step ignore one (D425). Escape closes it, Enter takes its main action. Its parts are in the
    board's map while it is open (D443): rename, rename.field, rename.Rename, rename.Cancel, rename.Name already in use;
    replace, replace.Replace, replace.Cancel; delete, delete.Delete, delete.Cancel. Message thread.
*/
namespace coolsynth::panel
{
    class SmallBox final : public juce::Component
    {
    public:
        enum class Mode { none, rename, replace, remove };

        SmallBox(const kit::Skin&, Repaints&, UiMap&);
        ~SmallBox() override;

        /** What a box does with the player's answer. */
        struct Rename
        {
            std::function<bool(const juce::String& name)> taken;                  // another saved sound has it
            std::function<bool(const juce::String& name, bool replace)> rename;   // done: true; the box closes either way
            juce::String subject { "sound" }; // what is renamed: "Rename sound", "Sound name"; a macro's (WP15 E16) "macro"
            bool allowEmpty = false;          // an empty name renames too (a macro's: its plain name back)
            int maxLength = 0;                // the most characters typed, 0 any
        };
        /** Rename… for `name`, the box's middle on `over`'s (the list, in the board). */
        void showRename(const juce::String& name, juce::Rectangle<float> over, Rename actions);
        /** Rename… for `name` with the box's top left at `topLeft` in the board (the browser: under its row,
            coolsynth-etched-questions-3.html ?q=7), kept inside the board. */
        void showRenameAt(const juce::String& name, juce::Point<float> topLeft, Rename actions);
        /** Delete… for `name`. */
        void showDelete(const juce::String& name, juce::Rectangle<float> over, std::function<void()> remove);
        /** Closes it with nothing done, as Cancel and Escape do. */
        void cancel();
        /** Enter: the main action (Rename, Replace or Delete). */
        void takeMainAction();
        /** Called after it acted or closed, for the panel to catch up. */
        std::function<void()> changed;
        /** Gives the computer's keys back to the editor when it closes with them. */
        std::function<void()> takeKeys;

        [[nodiscard]] bool showing() const noexcept { return isVisible(); }
        [[nodiscard]] Mode mode() const noexcept { return shownMode; }
        /** The plate, in the board. */
        [[nodiscard]] juce::Rectangle<float> plateArea() const noexcept { return plate; }
        [[nodiscard]] juce::TextEditor& field() noexcept;
        /** The words the Rename box's second row shows, empty when it shows none. */
        [[nodiscard]] juce::String warning() const;
        /** The board laid out anew: placed again over the same area's middle. */
        void placeAgain();

        void paint(juce::Graphics&) override;
        /** A dialog to a screen reader (WP12), "Rename sound", "Replace sound" or "Delete sound". */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return focus::dialogHandler(*this); }
        void mouseDown(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;

        // The drawing's measures (.rbox): padding 10 and 12 inside its 1 px edge, gaps 8, a well and caps 26 high, the
        // second row 7 under the first; the Delete box's name 8 before its caps plus the gap, 16 (the drawing's margin)
        // 0.17.0 (WP41): the well and the buttons 28 high, the designer's control
        static constexpr float edge = 1.0f, padY = 10.0f, padX = 12.0f, gap = 8.0f, rowHeight = 28.0f, warnGap = 7.0f, nameGap = 16.0f;

    private:
        class Field;
        class Spot;
        void open(Mode, juce::Rectangle<float> over);
        void layOut();
        void close();
        void nameParts();
        void unnameParts();
        [[nodiscard]] juce::String typed() const;
        /** What the box renames, capitalised: "Sound", "Macro". */
        [[nodiscard]] juce::String subjectWord() const;

        const kit::Skin& skin;
        Repaints& repaints;
        UiMap& map;
        Mode shownMode = Mode::none;
        juce::String soundName, replacing;
        Rename renameActions;
        std::function<void()> removeAction;
        juce::Rectangle<float> centreOn, plate, well, nameLine;
        std::optional<juce::Point<float>> placedAt; // showRenameAt's top left, else centred on centreOn
        std::unique_ptr<Field> text;
        std::unique_ptr<CapButton> main, cancelCap;
        std::unique_ptr<Spot> plateSpot, warnSpot, nameSpot;
        bool warnShown = false;
    };
}
