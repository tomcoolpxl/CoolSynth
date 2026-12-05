#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }

/*
    The sound browser (WP10 chunks 8, 9 and 10; D390, D412, D415, D417, D425, D427, D429, D430, D442): a dialog over the
    dimmed panel, as Preferences is, 16 in from the window's edges at whatever height the window has, the dialogs' edge
    (D421) on the browser's own ground (coolsynth-etched-questions-3.html ?q=1 way B, questions-5.html way C,
    questions-8.html ?q=1 way B). Opened from the sound's name (D427).

    The head: the tabs Sounds, My sounds, Samples; the search; "Into" with A and B; Close. The body: the filter columns
    Room (not on My sounds), Kind and Made with, each with its "All" row first; the table Name, Kind, Room (not on My
    sounds), Made with, Rating, with the lens and a play button before the name. Under it the hint line of whatever the
    pointer is over in the browser (D430), then the foot: the loaded sound's name, its play or stop button and its stars
    at the left, Undo and Clear layer at the right (D412, D417).

    A click or the arrow keys load a sound at once into the Into layer, as in the list (D389, D415); Enter or a
    double-click also closes it. A row's play button loads the sound for a preview and plays its kind's phrase; the
    sound in work comes back when the pointer leaves the row or the browser closes (D390, D415). A click on a star sets
    the rating, on the star a sound has clears it (D412, D415); ratings live in presets/Ratings. A right-click on a row
    opens the list's row menu without "Back" (chunk 6, D415); Rename and Delete are the list's small boxes, Rename's under
    its row and Delete's in the browser's middle (questions-3.html ?q=7 and ?q=8).

    Esc closes it (Board and the editor send the keys while it shows); a click on the dimmed panel closes it too, the
    sound in work given back from a preview (D425). The Samples tab and the browser opened from a Sample card are chunk
    11's. Its parts are in the board's map while it shows (D443): browser, browser.close, browser.tab.sounds,
    browser.tab.mine, browser.tab.samples, browser.search, browser.intoA, browser.intoB, browser.room.<name>,
    browser.kind.<name>, browser.madeWith.<name>, browser.row.N with .play, .star.K and .menu (N the row in view from
    1), browser.foot.stop, browser.foot.star.K, browser.undo, browser.clear, browser.hint, browser.showFolder.
    Message thread.
*/
namespace coolsynth::panel
{
    class Browser final : public juce::Component
    {
    public:
        enum class Tab { sounds, mine, samples };

        /** What the browser hands to the editor round the board. */
        struct Actions
        {
            std::function<void()> changed;   // a load, a filter, a rating: the panel looks again
            std::function<void()> takeKeys;  // closed with the computer's keys: back to the editor
            // The preview (chunk 10), the processor's: `preview` keeps the sound in work (once, while previews follow
            // one another), loads `sound` into the Into layer as a pick would with no undo step of its own and plays the
            // phrase of `kind`; `endPreview` stops the phrase and gives the sound in work back; `playPhrase` plays a
            // phrase on the sound as it is (the loaded sound's button); `stopPhrase` only stops the notes.
            std::function<void(int sound, const juce::String& kind)> preview;
            std::function<void()> endPreview;
            std::function<void(const juce::String& kind)> playPhrase;
            std::function<void()> stopPhrase;
            std::function<bool()> phrasePlaying;
            std::function<void()> showFolder; // My sounds empty: the My Sounds folder in the computer's file window
        };

        Browser(Section::Context, SynthAudioProcessor&, UiMap&);
        ~Browser() override;

        Actions actions;

        /** Opens on the tab and filters it had, the loaded sound's row in view. */
        void show();
        /** Closes it: a preview's sound in work back, the phrase stopped. */
        void hide();
        [[nodiscard]] bool showing() const noexcept { return isVisible(); }

        /** The board's size changed: the dialog 16 in from its edges again. */
        void resized() override;
        /** On a frame while it shows: the lenses, the play buttons, the foot, the hint line. */
        void poll();
        /** The structure moved (a load, a save, a rename): the lists and the foot read again. */
        void lookAgain();
        /** The skin changed: its kept image made again. */
        void remake();
        [[nodiscard]] Section& plateSection() noexcept;

        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        /** Up and down load the row above or below, Enter and Return close, Escape closes, Ctrl+F the search. */
        bool keyPressed(const juce::KeyPress&) override;
        void focusSearch();

        // ---- For tests and the MCP ----
        [[nodiscard]] Tab tab() const noexcept;
        void chooseTab(Tab);
        void typeSearch(const juce::String&);
        /** A filter row clicked: column 0 Room, 1 Kind, 2 Made with; an empty value is the "All" row. */
        void chooseFilter(int column, const juce::String& value);
        /** The foot's hint line as it reads now. */
        [[nodiscard]] juce::String hintText() const;
        /** The pointer over `c` (a part of the browser, or nothing): the hint line follows, and a preview whose row
            the pointer left gives the sound in work back. The mouse calls it; tests call it as the mouse would. */
        void pointTo(juce::Component* c);
        /** Whole rows the table shows (13 in the closed window, 614 high). */
        [[nodiscard]] int rowsInView() const;
        /** The names of the rows in view, top first. */
        [[nodiscard]] juce::StringArray namesShown() const;
        /** The rows the filters and the search leave. */
        [[nodiscard]] int listSize() const;
        /** The first row in view, from 0; scrolled there, kept inside the list. */
        [[nodiscard]] int firstShown() const;
        void scrollTo(int first);
        /** The sound a preview loaded (its id, as InterfaceModel's), -1 for none. */
        [[nodiscard]] int previewSound() const noexcept;
        [[nodiscard]] juce::Rectangle<float> plateArea() const; // in the board
        /** What read_screen says of it. */
        [[nodiscard]] juce::String says() const;

        static constexpr float inset = 16.0f;       // from the window's edges (questions-8.html's asDialog)
        static constexpr float rowHeight = 28.0f;

        class Plate;
        class SearchField;
        class FilterRow;
        class FilterColumn;
        class Table;
        class TableRow;
        class Foot;
        class HoverWatch;

    private:
        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        std::unique_ptr<Plate> plate;
        std::unique_ptr<HoverWatch> hoverWatch;
    };
}
