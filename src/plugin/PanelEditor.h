#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "plugin/panel/Menu.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; struct Idle; }
namespace coolsynth::panel { class Board; }

/** The knob menu's words (PanelEditor::showKnobMenu), in one place so the web trial's link serves the same for the
    rows it can do. */
namespace coolsynth::panel::knobMenuWords
{
    inline juce::String reset() { return "Reset"; }
    inline juce::String resetClick() { return "Double-click"; }
    inline juce::String enterValue() { return "Enter value" + juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")); }
    inline juce::String pin() { return "Pin to knob"; }
    inline juce::String unpinFrom(int knob) { return "Unpin from knob " + juce::String(knob); }
    inline juce::String lock(bool locked) { return locked ? "Unlock" : "Lock through sound changes"; }
}

/*
    The panel (D375, docs/design/INTERFACE_ARCHITECTURE.md, interface package WP04): a thin editor round the board,
    which holds the new panel at its design size (1280 wide, ViewState::designHeight() high) and is scaled to the
    window as one. The editor keeps what lies over or beside the board: Preferences and the controller setup as cards,
    the learn menu, Options and Save sound, the keys (Ctrl+Z, Ctrl+Y, Ctrl+F; up and down, Enter, Escape and
    Backspace work the sound list), and the window's size: the resize corner keeps the shape, and the window is never
    taller than the screen.
*/
class PanelEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PanelEditor(SynthAudioProcessor& processor);
    ~PanelEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    /** 0.18.4: in the app's own window, a holder a pixel wider or taller than the editor (JUCE rounds the window's place
        and size to the scale apart, which can add one) is taken whole, so no line of the window's ground shows. */
    void parentSizeChanged() override;
    bool keyPressed(const juce::KeyPress& key) override;
    /** The window's content to a screen reader (WP12): a group named "CoolSynth" holding the regions. */
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
    }

    /** An idle knob's step done, as its menu's first row does (WP26 pick 2 A): the model's action as one undo step, or
        "Choose a sound for B…": the sound browser opened on Sounds, loading into that layer. False with no action. */
    bool wake(const coolsynth::ui::Idle& idle);
    /** Opens the controller setup's card (D211), as Prefs' Controller button does; or at its first step. */
    void showControllerSetup(bool stepByStep = false);
    /** Opens Preferences, as the Prefs button does (Escape closes it). */
    void showPreferences();
    /** Types into the sound list's search field (D373): the list becomes the sounds whose names hold it. */
    void typeSearch(const juce::String& text);

    /** For the app's MCP server (D227), message thread, through the board's map of names, with no paint needed: the
        panel as text with every name, what it is and its value; a click by one of those names (with `value`, 0 to 1,
        a knob or a routing's amount is set to it as one drag; with `choice`, a routing's "scaled by" or curve takes
        that choice by its name); a picture of a section or a named control ("playStrip", "macro.1"), or of
        "x,y,w,h" in the design's pixels, `zoom` (1 to 3) times its size. */
    /** `withNames` false: without the list of every name, as the answer to a click. */
    [[nodiscard]] juce::String describeForMcp(bool withNames = true);
    [[nodiscard]] juce::String clickForMcp(const juce::String& name, std::optional<double> value = {}, const juce::String& choice = {});
    [[nodiscard]] juce::Image pictureForMcp(const juce::String& area, float zoom, juce::String& error);
    /** A sound list row asked for by name ("list.row.N...") scrolled into the popup's view first (0.25.0, D604). */
    void bringListRowIntoView(const juce::String& name);
    /** A source dragged onto a knob (WP09, D443): `from` a chip (source.env2) or a macro's name (macro.1.name), `onto`
        a knob's or a bar's name or "nothing"; `drop` false leaves it in the air over its target (read_screen and
        screenshot show it; the next drag or "escape" ends it). `from` a knob's ring (card.A.P2.knob.1.ring.1) with
        `amount` (-1 to 1): its modulation dragged to that amount, one undo step. */
    [[nodiscard]] juce::String dragForMcp(const juce::String& from, const juce::String& onto, bool drop = true, std::optional<double> amount = {});
    /** The board's frame work now, without waiting for the screen: a value set a moment ago is drawn in a picture. */
    void frameNow();
    /** The MCP's `keys` tool (WP12): key presses ("Tab", "Shift+F10", "Return") sent to the panel as the window sends
        them, never to the system; first the focus on `from` (a name) when given. One line a key, the focus after it. */
    [[nodiscard]] juce::String keysForMcp(const juce::StringArray& keys, const juce::String& from = {});
    /** The MCP's `hover` tool (WP15 E14): the pointer rests on a part by name, as the mouse does: the hint line says its
        words, and a chip's, the modulator row's or a macro name's targets are outlined (read_screen's OUTLINE line). */
    [[nodiscard]] juce::String hoverForMcp(const juce::String& name);
    /** read_screen's FOCUS line (WP12): the focused part's name in the map and its element as a screen reader gets it. */
    [[nodiscard]] juce::String focusSays();
    /** The Menu key, as the window reads it (WP11, D447; WP12). */
    bool pressMenuKey();
    /** The MCP's `computer_keys` (0.9.5, D443): the computer keys held, by their US names ("A", ";", "Space"), as the
        keyboard would hold them; an empty list lets every one go and reads the real keyboard again. `hold` sets Hold.
        One line: the keys, the octave, the velocity, Hold and the notes sounding. */
    [[nodiscard]] juce::String computerKeysForMcp(const juce::StringArray& held, std::optional<bool> hold = {}, std::optional<bool> on = {});
    /** read_screen's KEYS line: whether the computer keys play, their layout, octave, velocity and Hold. */
    [[nodiscard]] juce::String computerKeysSay();
    /** The computer keys play now: the app (not a host), switched on. */
    [[nodiscard]] bool computerKeysPlay() const;
    /** The MCP's `read_access` (WP12): the panel, or one named part and what it holds, as a screen reader gets it, one
        element a line. */
    [[nodiscard]] juce::String accessForMcp(const juce::String& name = {});

    /** A knob's menu (WP11 bundle 1), as its right click opens it: `head` its place, `place` the controller place its MIDI
        learn takes (9 to 12, the faders), 0 for its setting. */
    void showKnobMenu(juce::Component& knob, const juce::String& head, int place);
    /** Shift+F10 and the Menu key (WP11, D447): the menu of the control under the pointer; false when none has one. */
    bool openMenuUnderPointer();
    /** Shift+F10 and the Menu key (WP12): the focused control's menu beside it; with the editor's own focus, the
        pointer's (openMenuUnderPointer). */
    bool openMenuForKeys();
    /** A control's menu, as its right click opens it (a knob's straight away); false when it is not on the board. */
    bool openMenuOf(juce::Component* control);
    bool keyStateChanged(bool isKeyDown) override;
    /** Tests: a made-up host's menu for a setting, in place of the host's (the app has none). */
    std::function<juce::PopupMenu(const juce::RangedAudioParameter&)> hostMenuForTesting;
    /** Tests: the keys as in a host (a test's processor has no wrapper): Ctrl+Z with nothing to undo and the list's
        keys not meant for it go to the host. */
    bool inHostForTesting = false;
    /** Tests: whether the window has the keyboard's focus (a test's editor has no window): false lets the computer keys go. */
    std::optional<bool> windowActiveForTesting;

    /** The knob menu's rows' ids; the host's rows from knobRowHostFirst on. */
    enum KnobRow { knobRowReset = 1, knobRowType, knobRowLearn, knobRowForget, knobRowSetup, knobRowLock, knobRowHost, knobRowModulate, knobRowRemoveAll,
                   knobRowRename /* a macro's Rename… (WP15 E16) */,
                   knobRowWake /* an idle knob's first row, its step done ("Turn on Arp", WP26 pick 2 A) */,
                   knobRowPin /* Pin to knob › (WP31) */, knobRowUnpin /* Unpin from knob N, the strip's Unpin Cutoff */, knobRowClear /* a macro's Clear (after 0.11.0) */,
                   knobRowRemoveModulation /* Remove modulation, greyed or with its rows (0.25.1, D619) */,
                   knobRowPinFirst = 20 /* Pin to knob ›'s rows: 20 plus the knob, 0 to 7 */,
                   knobRowHostFirst = 100,
                   knobRowRemoveFirst = 200 /* a modulation's Remove (WP15 E13): 200 plus its place in the list */,
                   knobRowModFirst = 300 /* Modulate with ›'s rows: 300 plus the source (WP12) */ };

    [[nodiscard]] coolsynth::panel::Board& board() noexcept { return *panelBoard; }

    static constexpr int designWidth = 1280;
    [[nodiscard]] int designHeight() const;

    /** The tallest the window may be: the height of the screen's work area it is on (or the main screen's), less the
        app window's own frame (U4: its title bar, so the keys never end under the taskbar). */
    [[nodiscard]] int screenHeight() const;
    /** Tests (U4): a screen whose work area is this high, and an app window's frame this tall, above and under the
        editor together; -1 the real one. */
    std::optional<int> screenForTesting;
    int frameForTesting = -1;
    /** Tests: the screen every editor has from its first fit on, unless screenForTesting says otherwise; so a test's
        window does not depend on the display of the machine it runs on (TODO 62, the "Sound runs" runner's small one). */
    static inline std::optional<int> screenForEveryEditorForTesting;
    /** WINDOW SIZE's second line (0.10.1): the sizes whose closed lid is taller than the screen's room, and whether the
        open lid at the scale in use is fitted: "Too large here: 150, 200. The open lid is fitted."; empty where all fit. */
    [[nodiscard]] static juce::String windowSizeWords(int screen, int closedHeight, int openHeight, double scale);
    /** Where the app's window goes so that it and its frame stay inside the screen's work area (U4): the window's new
        top-left. `window` its area on the screen without its frame, `frameTop` and `frameBottom` the frame round it; the
        title bar stays in view when the window cannot fit whole. */
    [[nodiscard]] static juce::Point<int> placeOnScreen(juce::Rectangle<int> window, int frameTop, int frameBottom, juce::Rectangle<int> area);

    /** The app's own window takes the panel's ground in the look in use (the green flash, after 0.11.0): its background
        colour, and on Windows 11 its caption and border colours (DwmSetWindowAttribute); set when the editor is put in
        it and when the look changes. A host's window is never touched. The colour set, none when no window was. */
    std::optional<juce::Colour> followWindowGround();
    /** The colour followWindowGround gives a window: the panel's ground (the frame) in the look in use. */
    [[nodiscard]] juce::Colour windowGround() const;
    /** Tests: the editor's window is taken as the app's own, as the standalone's is. */
    bool ownsWindowForTesting = false;
    /** Tests (0.16.1): how many fits asked for the app's window to be placed on the screen again (keepOnScreen); a fit
        that changes neither the size nor the design height asks nothing. */
    int placeAsksForTesting = 0;
    /** Tests (0.35.0): how many fits grew the app's window and moved it up in the same step. */
    int oneStepMovesForTesting = 0;
    /** Tests (0.18.4): how many times the editor took its holder's extra pixel (parentSizeChanged). */
    int holderGivesForTesting = 0;
    /** Tests (D579): every editor made from now on behaves as the standalone's does (its window's frame counted, the
        window placed on the screen after a fit, the window taken as its own), for a test that puts it in a window like
        the app's, never shown. */
    static inline bool appForTesting = false;
    void parentHierarchyChanged() override;
    /** A macro's menu's Clear (after 0.11.0): knob `knob` (1 to 8), a real macro, emptied in one undo step; its notice
        ("Cleared Swirl: 6 modulations removed"), empty when it is no macro. */
    juce::String clearMacro(int knob);

private:
    /** The app's own window grown (the lid, the Macros strip, the keys): painted whole at once (JUCE's Direct2D context
        paints synchronously on the window's own WM_SHOWWINDOW), only for an opaque window on the screen that is ours;
        true when asked. */
    bool paintGrownWindowNow();
    /** The window is the app's own (the standalone's, or a test's), not a host's. */
    [[nodiscard]] juce::ResizableWindow* ownWindow() const;

    /** The host's rows for a setting, flat, their actions kept in hostActions. */
    std::vector<coolsynth::panel::Menu::Item> hostRows(juce::RangedAudioParameter&);
    void learn(int place, const juce::String& parameterId, const juce::String& settingLabel);
    /** A macro's Rename… (WP15 E16): the Rename box under its knob's name, its name to start from; an empty name gives
        its plain name back. `macro` 0 to 7. */
    void renameMacro(int macro, juce::Component& knob);
    bool cancelLearning();
    bool closeCards();
    void everyFrame();
    void fitToDesign();
    /** The size fitToDesign asks for now: the player's scale, never taller than the screen has room for, as a window
        on whole screen pixels holds it (wholePixelSize). */
    [[nodiscard]] juce::Point<int> fittedSize() const;
    /** 0.18.4: the size nearest `width` by `height` (the design height `designH`, at most `maxHeight` high) whose app
        window comes to whole screen pixels at its scale, so the window's own painting reaches its last row and column
        (at 175 % a window 1562 wide is 2733.5 pixels, and the system gives it 2734: the last column was never
        painted, a dark line at the right and bottom edges). The size as given in a host or before the window is known. */
    [[nodiscard]] juce::Point<int> wholePixelSize(int width, int height, int designH, int maxHeight) const;
    void keepOnScreen();
    /** 0.35.0: the app's own window grown to hold the editor at `width` by `height` and, when its foot would leave the
        work area, moved up by just that much, its bounds set once. False (nothing done) in a host, or when it fits. */
    bool growWindowInOneStep(int width, int height);
    /** The app window's frame round the editor, top and bottom (U4); none in a host, which frames its own window. */
    [[nodiscard]] juce::BorderSize<int> windowFrame() const;
    [[nodiscard]] bool inHost() const noexcept;
    /** A key newly down may start a note: no Ctrl or Alt, no text field, menu, small box, browser or Save box has the keys. */
    [[nodiscard]] bool computerKeysMayStart() const;
    void chooseComputerKeys(bool on);

    SynthAudioProcessor& synth;
    coolsynth::ui::InterfaceModel& model;
    std::unique_ptr<coolsynth::panel::Board> panelBoard;
    bool learningHere = false;   // a right click's Learn is listening (D211)
    bool otherLearnSaid = false; // a learn in another CoolSynth window said on this one's hint line (WP26 C13)
    int learnToken = 0;          // and which learning it is (review of D211)
    int shownHeight = 0;         // the design height the window was last fitted to
    bool fitting = false;
    bool fittedOnce = false;     // 0.16.1: fitToDesign ran once (the window placed on the screen then)
    int fittedHeight = 0;        // 0.16.1: the design height of the last fit
    /** 0.18.4: the panel's shape, as JUCE's, with a pixel of give when the window hands the editor its content's size (no
        edge dragged): the system's pixels and JUCE's rounding of the window's place can leave that content a pixel wider or
        taller than the shape's own rounding; the editor then takes it whole, and no line of the window's ground shows. */
    struct ShapeWithGive final : juce::ComponentBoundsConstrainer
    {
        void checkBounds(juce::Rectangle<int>& bounds, const juce::Rectangle<int>& previous, const juce::Rectangle<int>& limits, bool top, bool left,
                         bool bottom, bool right) override;
    };
    ShapeWithGive shape;
    bool forceFit = false;       // 0.18.4: the next fit sets its size even when it is within a pixel of the size now
    bool holderCheckPending = false; // 0.18.4: parentSizeChanged's look at the holder, a moment later, is on its way
    juce::Point<int> wholeAsked; // 0.18.4: the size keepOnScreen last asked for whole pixels, asked once only
    bool menuKeyHeld = false;    // the Menu key down: one menu a press
    int lettersRead = 0;         // frames since the computer keys' letters were read again
    std::vector<std::function<void()>> hostActions; // the open knob menu's host rows
    static constexpr int menuKeyCode = 0x5D | 0x10000; // VK_APPS with JUCE's extendedKeyModifier: read as it is
    static inline int shownSetupNotice = 0; // the controller setup's last notice shown, by any panel in this program
};
