#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "plugin/SampleChoices.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }

/*
    The sound browser (WP10 chunks 8, 9 and 10; D390, D412, D415, D417, D425, D427, D429, D430, D442): a dialog over the
    dimmed panel, as Preferences is, 16 in from the window's edges at whatever height the window has, the dialogs' edge
    (D421) on the browser's own ground (coolsynth-etched-questions-3.html ?q=1 way B, questions-5.html way C,
    questions-8.html ?q=1 way B). Opened from the sound's name (D427).

    The head: the tabs Sounds, My sounds, Samples; the search; the layers' lines; "Load into" with Whole, A and B; Close. The body: the filter columns
    Room (not on My sounds), Kind and Made with, each with its "All" row first; the table Name, Kind, Room (not on My
    sounds), Made with, Rating, with the lens and a play button before the name. Under it the hint line of whatever the
    pointer is over in the browser (D430), then the foot: the loaded sound's name, its play or stop button and its stars
    at the left, the locked settings (which a load keeps), Undo and Clear layer at the right (D412, D417, WP14).

    A click or the arrow keys load a sound at once (D389, D415): the whole sound, or into layer A or B when Load into
    says so, which goes back to Whole each time the browser closes (WP14); Enter or a
    double-click also closes it; a click on the loaded sound's row does nothing, so an edit stays (WP14). A row's play
    button auditions the sound: it is put in for the moment and plays its kind's phrase, while the head, the foot, the
    top bar and the rows' marks stay on the sound loaded; the sound loaded comes back on a second play, another row's
    play, Escape, a click on a row (which loads) or the browser closing, not when the pointer leaves (WP14). The head
    names both layers with their rooms ("A  Reese · Main Stage", "B  empty"); a loaded row has its layers' letters
    where its lens is; a sound whose library instrument is not installed is greyed and its hint says so (WP14). The
    browser's own line shows the panel's notices and "Loading …" (WP14 F8). A click on a star sets
    the rating, on the star a sound has clears it (D412, D415); ratings live in presets/Ratings. A right-click on a row
    opens the list's row menu without "Back" (chunk 6, D415); Rename and Delete are the list's small boxes, Rename's under
    its row and Delete's in the browser's middle (questions-3.html ?q=7 and ?q=8).

    Esc closes it (Board and the editor send the keys while it shows); a click on the dimmed panel closes it too, the
    sound in work given back from a preview (D425).

    The Samples tab (WP10 chunk 11; D390, D442; questions-10.html): the columns Source (Instruments, Your files, Recent;
    no "All" row) and Family, the table Name, Style, Family, Rating. Opened from a Sample or Grain card's sample (its
    knob 1), the browser is that card's: "For A · G1 Sample" after the tabs, no Load into; a click on a sample puts it in
    the slot, one undo step; the foot holds the slot's sample, its play button (C3 for a second) and its stars, and at
    the right only "Undo: back to …", what the slot played when the browser became the card's (hidden when it was
    empty). Opened from the sound's name, the head says "For A · G1 Sample" too, the slot a click fills, with "Into" A
    and B (no Whole): a click on a sample goes into that layer's first Sample or Grain card,
    else its first empty slot made a Sample, and the browser becomes that card's; with neither, nothing changes. From a
    card, a click on a row of Sounds or My sounds loads into the card's layer and the browser is the sound's again. A
    sample's play button puts it in the slot for a preview, as a sound's does. A sample's row has no menu.

    Its parts are in the board's map while it shows (D443): browser, browser.close, browser.tab.sounds,
    browser.tab.mine, browser.tab.samples, browser.search, browser.layerA, browser.layerB, browser.locks, browser.intoWhole
    (not from a card nor on Samples), browser.intoA, browser.intoB (not from a card), browser.for (from a card and on Samples), browser.room.<name>, browser.kind.<name>, browser.madeWith.<name>, browser.source.<name>,
    browser.family.<name>, browser.row.N with .play, .star.K and .menu (N the row in view from 1), browser.foot.stop,
    browser.foot.star.K, browser.undo, browser.clear (not from a card), browser.hint, browser.showFolder.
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
            // one another), loads `sound` as a click would (whole, or into Load into's layer) with no undo step of its own and plays the
            // phrase of `kind`; `endPreview` stops the phrase and gives the sound in work back; `playPhrase` plays a
            // phrase on the sound as it is (the loaded sound's button); `stopPhrase` only stops the notes.
            std::function<void(int sound, const juce::String& kind)> preview;
            std::function<void()> endPreview;
            std::function<void(const juce::String& kind)> playPhrase;
            std::function<void()> stopPhrase;
            std::function<bool()> phrasePlaying;
            std::function<void()> showFolder; // My sounds empty: the My Sounds folder in the computer's file window
            std::function<void()> addFiles;   // 0.26.0: Your files' Add files: the system's open window, on a click only
            // The Samples tab's preview (chunk 11): `previewSample` keeps the sound in work as `preview` does, puts the
            // sample in the target's slot with no undo step of its own and plays C3 for a second; `playSampleNote`
            // plays that note on the sound as it is.
            std::function<void(const coolsynth::samples::Target&, const coolsynth::samples::Choice&)> previewSample;
            std::function<void()> playSampleNote;
        };

        Browser(Section::Context, SynthAudioProcessor&, UiMap&);
        ~Browser() override;

        Actions actions;

        /** Opens on the tab and filters it had, the loaded sound's row in view: the sound's browser (from its name). */
        void show();
        /** Opens on Samples as the browser of the Sample or Grain card in `layer` (0 A, 1 B), `slot` (1 to 3), the
            slot's sample in view (D442). */
        void showForCard(int layer, int slot);
        /** Closes it: a preview's sound in work back, the phrase stopped. */
        void hide();
        /** Escape (WP14): a ▶ audition ends, the sound loaded back; with none, it closes. */
        void escape();
        /** The panel's notice or "Loading …" while it stands, empty when none (WP14 F8): the browser's own line shows it
            over the hover's words, since the browser covers the panel's hint line. The board sets it on every frame. */
        void setNotice(const juce::String& text);
        /** The head's line for layer 0 (A) or 1 (B), as it reads now: "A  Reese · Main Stage", "B  empty" (WP14). */
        [[nodiscard]] juce::String layerLineText(int layer) const;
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
        /** A dialog to a screen reader (WP12), "Sound browser" or "Samples for A · G1". */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return focus::dialogHandler(*this); }
        void mouseDown(const juce::MouseEvent&) override;
        /** Up and down load the row above or below, Enter and Return close, Escape closes, Ctrl+F the search. */
        bool keyPressed(const juce::KeyPress&) override;
        void focusSearch();
        /** Where the keys' focus goes when it opens (WP12): the list's cursor row, else its first row in view, else the
            browser itself. */
        [[nodiscard]] juce::Component& focusTarget();

        // ---- For tests and the MCP ----
        [[nodiscard]] Tab tab() const noexcept;
        void chooseTab(Tab);
        void typeSearch(const juce::String&);
        /** A filter row clicked: column 0 Room, 1 Kind, 2 Made with, 3 Source, 4 Family; an empty value is the "All"
            row (Source has none). */
        void chooseFilter(int column, const juce::String& value);
        /** The foot's hint line as it reads now. */
        [[nodiscard]] juce::String hintText() const;
        /** The pointer over `c` (a part of the browser, or nothing): the hint line follows (an audition goes on, WP14).
            The mouse calls it; tests call it as the mouse would. */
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
        /** 0.26.0: the Samples tab's row of one of your files (its name there) scrolled into view, after Add files. */
        void showFile(const juce::String& name);
        /** The sound a preview loaded (its id, as InterfaceModel's), -1 for none. */
        [[nodiscard]] int previewSound() const noexcept;
        [[nodiscard]] juce::Rectangle<float> plateArea() const; // in the board
        /** The table head's lettered columns as painted, left to right, each word with its left in the board: NAME, then
            KIND, ROOM and MADE WITH on Sounds (no ROOM on My sounds), STYLE and FAMILY on Samples, then RATING. For the
            alignment checks: a row's cells start where their heads do. */
        [[nodiscard]] std::vector<std::pair<juce::String, float>> headColumns() const;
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
        void open();

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        std::unique_ptr<Plate> plate;
        std::unique_ptr<HoverWatch> hoverWatch;
    };
}
