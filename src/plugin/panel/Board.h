#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/panel/Announcer.h"
#include "plugin/panel/FrameClock.h"
#include "plugin/panel/Focus.h"
#include "synth/v3/LiveTap.h"
#include "interface/ModRoutings.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Repaints.h"
#include "ui/kit/Skin.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }
namespace juce { class RangedAudioParameter; }
namespace coolsynth::controls { class Knob; }

/*
    The board (D375, WP04): the new panel's root, at the design size (1280 wide, ViewState::designHeight() high),
    scaled by one transform. It owns the skin, the map of names, the frame clock and the sections: the Play strip, the
    sound list, the hint line, the keys. Its frame does the work in the architecture's order
    (docs/design/INTERFACE_ARCHITECTURE.md "A frame"). Message thread.
*/
namespace coolsynth::panel
{
    class PlayStrip;
    class SoundList;
    class Editor;
    class Matrix;
    class HintLine;
    class HintPopup;
    class KeysRow;
    class ComputerKeys;
    class Section;
    class Rack;
    class Prefs;
    class Menu;
    class ControllerCard;
    class SmallBox;
    class ArpBox;
    class Browser;
    class SaveSound;

    /** The bend range in semitones of the layer in view (D414): the tab's, or the layer tab last in view; the keys' Pitch
        strip words its bend by it (KeysRow), the web trial's keys topic too. */
    [[nodiscard]] float bendRangeInView(SynthAudioProcessor&);

    class Board final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        struct Host
        {
            std::function<void()> showPrefs;
            /** A knob's menu (WP11, D402, D448): `knob` a Knob, `head` its place ("A · P2 Ladder · Cutoff"), `place` the
                controller place its MIDI learn takes (9 the Master fader, 10 to 12 faders 1 to 3), 0 for its setting. */
            std::function<void(juce::Component& knob, const juce::String& head, int place)> knobMenu;
            std::function<void()> heightChanged;                       // a view shown or hidden (D604)
            std::function<void()> onFrame;                             // the editor's own per-frame work (a learn taken over)
            std::function<void()> takeKeys;                            // the computer's keys go to the editor (the list's keys, undo)
            std::function<void()> cancelLearn;                         // pick mode starts: a waiting MIDI learn stops (WP34 bundle 4)
            std::function<void(int knob)> clearMacro;                  // 0.29.0: a macro place's x, as its menu's Clear (one undo step)
        };

        Board(SynthAudioProcessor&, Host);
        ~Board() override;

        static constexpr int designWidth = 1280;
        [[nodiscard]] int designHeight() const;

        /** The frame clock's call: in this order, the window's showing, the structure epoch, the parameter epoch, the
            live pass (not in this package), the fades (none yet). */
        void frame(double secondsNow);
        /** The frame's work without its check that the window shows: before a picture or a read by the MCP. */
        void catchUp();
        /** The live pass's work with a record (WP08): the marks, the live dots and the meter. Public for tests, which hand
            it a record made up. */
        void showLive(const coolsynth::synth::v3::LiveFrame&, double secondsNow);

        [[nodiscard]] UiMap& map() noexcept { return names; }
        [[nodiscard]] const kit::Skin& skin() const noexcept { return look; }
        [[nodiscard]] coolsynth::controls::Repaints& repaints() noexcept { return ledger; }
        [[nodiscard]] FrameClock& clock() noexcept { return frameClock; }

        /** The theme (0 graphite, 1 silver) and the value marks: every kept image is made again. */
        void setSkin(int theme, bool valueMarks);
        /** The window's scale is changing: kept images are stretched, and made again 120 ms after the last change. */
        void scaleChanging();
        [[nodiscard]] bool resizing() const noexcept { return isTimerRunning(); }
        /** Before the window grows (the lid, the Macros strip, the keys): every section that shows has its kept picture
            made now at the board scale `boardScale` will give (the screen's own factor taken from what was painted
            last), so the first frame at the new size only copies pictures. The number made; 0 before a first paint. */
        int prepareShown(float boardScale);
        /** The milliseconds the last prepareShown took. */
        [[nodiscard]] double preparedMilliseconds() const noexcept { return preparedMs; }
        /** Tests: false leaves the pictures to the first paint, as before (the cold time to compare with). */
        bool prepareBeforeGrowing = true;

        /** A notice on the hint line, said; `important`: a refusal, said over what is being said (WP12). */
        void setNotice(const juce::String& text, int milliseconds, bool important = false);

        // ---- 0.26.0: the player's own files dropped on a Sample or Grain card, and Add files (OwnFiles.h) ----
        bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
        void fileDragEnter(const juce::StringArray& files, int x, int y) override { fileDragMove(files, x, y); }
        /** Over a card that takes them, its outline lit and the hint line's "Drop to load Voice.wav into A · Sample";
            elsewhere why not. */
        void fileDragMove(const juce::StringArray& files, int x, int y) override;
        void fileDragExit(const juce::StringArray& files) override;
        /** Copied into your files in the background ("Copying…" on the hint line), then loaded as one undo step. */
        void filesDropped(const juce::StringArray& files, int x, int y) override;
        /** The MCP's and the tests' drop: `files` dropped on the card of `layer` (0 A, 1 B), `slot` (1 to 3) as the mouse
            drops them, the copy here and now; the hint line's words. */
        juce::String dropFilesOn(int layer, int slot, const juce::StringArray& files);
        /** Add files' chosen files copied into your files, as the button's window hands them over; the Samples tab lists
            them, the first scrolled to. The MCP's way in (no window). */
        juce::String addFiles(const juce::StringArray& files);
        /** The card a drop at `at` (in the board) lands on: layer and slot, and its area; none outside the source cards. */
        [[nodiscard]] std::optional<std::pair<int, int>> sourceCardAt(juce::Point<int> at, juce::Rectangle<int>* area = nullptr);
        /** The lit outline while files hover over a card that takes them (empty: none). For tests and read_screen. */
        [[nodiscard]] juce::Rectangle<int> dropOutlineShown() const;
        /** Ctrl+Z and Ctrl+Y, and the top bar's Undo and Redo (WP15 E9, TODO 53): the step undone or redone, named on
            the hint line and to the screen reader with its layer and slot, "Undo: B · P1 Ladder · Cutoff", with "(in
            layer B)" after it when that layer is not in view; "Nothing to undo"; while a drag is held, refused until
            the mouse is let go. */
        void undoStep(bool redo);
        /** The words for the step Undo or Redo would take now, as undoStep says them; "Nothing to undo" with none. */
        [[nodiscard]] juce::String stepWords(bool redo) const;
        /** The refusal while a drag is held (an undo, a paste or a load waits for the mouse, WP15). */
        void sayHeld();
        /** The hint line while a source is dragged (WP09): what a drop does where it is; none when no drag is on. */
        void hintDrag();
        void focusSearch();
        void typeSearch(const juce::String& text);
        // 0.25.0 (D604): the bar's view switch, four views shown or hidden, each kept per computer; the window takes the
        // new height through heightChanged, the screen reader hears "Play shown", "Editor hidden"
        /** Keys: the keys and the wheels left of them shown or hidden (the hint line stays). */
        void toggleKeys();
        /** Editor (the old lid): the layer tabs' lanes or the Matrix under the bar, on the tab they had last. */
        void toggleLid();
        /** Controls: the pinned row under the bar. */
        void toggleMacros();
        /** Play: the Arp, Chord and Voices lanes. 0.32.0 (D647): Play and Editor are a pair, exactly one on; toggleLid
            and togglePlay switch to the other one. */
        void togglePlay();
        /** The pair's Editor (true) or Play (false) on, the other off. */
        void showPair(bool editor);
        /** "+ Layer B" (0.32.0): the Init layer into layer B, one undo step, Layer B picked. */
        void addLayerB();
        /** A layer's menu's Delete layer (0.32.0): one undo step; layer A picked after it. */
        void deleteLayer(int layer);
        /** A tab (0 layer A, 1 layer B, 2 Matrix): every tab is as tall as the layer tab last in view, so no tab asks
            for a new window size (D377). With the Editor view hidden, it shows it (D604). */
        void showTab(int tab);
        /** A block of the glass clicked (D415): the lid open on the layer's tab (0 A, 1 B), the card unfolded; `card` is
            its name after "card.", "A.G1", "B.AMP", "M.F2". D605: a link of the chain, "A.G2.combine": the combine
            block before G2 the card in hand (Rack::takeCombine), G2 the model's card; nothing set. */
        void openCard(int layer, const juce::String& card);

        [[nodiscard]] PlayStrip& playStrip() noexcept { return *play; }
        [[nodiscard]] SoundList& soundList() noexcept { return *list; }
        /** The last click was on the sound list: in a host its keys work it (the keeping paper), else they go to the
            host. */
        [[nodiscard]] bool listHasKeys() const noexcept { return listClicked; }
        /** A click on a part (the mouse's, or the MCP's by name): the closed list takes the arrows after one on it, and
            loses them after one anywhere else (U5, 0.9.5; in a host since 0.9.2). */
        void noteListClick(const juce::Component* clicked);
        [[nodiscard]] Editor& editor() noexcept { return *lidFace; }
        [[nodiscard]] Matrix& matrix() noexcept { return *routings; }
        [[nodiscard]] HintLine& hintLine() noexcept { return *hint; }
        /** 0.35.0 (D672): the pop-up hint at the pointer, over the dialogs and under the menus. */
        [[nodiscard]] HintPopup& hintPopup() noexcept { return *pops; }
        /** What is said through the screen reader (WP12): the notices, a sound loaded, the lid, undo. */
        [[nodiscard]] Announcer& announcer() noexcept { return *saying; }
        /** Says what `words` gives `milliseconds` from now, on the first frame after (WP12: a search's count 600 ms after
            the last key); a later call with the same `key` replaces it. Empty words say nothing. */
        void sayLater(const juce::String& key, std::function<juce::String()> words, int milliseconds);
        /** Tests: the lines waiting said now, whatever their time. */
        void sayWaitingNow();
        [[nodiscard]] KeysRow& keysRow() noexcept { return *keys; }
        /** The computer keyboard as piano keys (0.9.5, D474): its reader, the editor's keys go through it. */
        [[nodiscard]] ComputerKeys& typing() noexcept { return *typingKeys; }
        /** A key press the computer keys play now (the editor's rule): a list's letters and the like leave it alone. */
        std::function<bool(const juce::KeyPress&)> keysPlay;
        [[nodiscard]] bool playsKey(const juce::KeyPress& key) const { return keysPlay && keysPlay(key); }
        [[nodiscard]] Rack& rack() noexcept { return *cards; }
        /** The Play view's Arp, Chord and Voices lanes (D604; before, beside the sound list with the lid closed). */
        [[nodiscard]] ArpBox& arpBox() noexcept { return *arps; }
        /** Preferences (D399), over everything when shown. */
        [[nodiscard]] Prefs& prefs() noexcept { return *preferences; }
        /** The MIDI controller setup card (D411), over everything but the menus when shown. */
        [[nodiscard]] ControllerCard& controllerCard() noexcept { return *controllerSetup; }
        /** The menus (D402), over everything while one is open. */
        [[nodiscard]] Menu& menu() noexcept { return *menus; }
        /** The row menu's small boxes, Rename and Delete (WP10 chunk 6), over everything but the menus while open. */
        [[nodiscard]] SmallBox& smallBox() noexcept { return *boxes; }
        /** The sound browser (WP10 chunks 8 to 10), over Preferences, under the controller card, the small boxes and the
            menus while open. */
        [[nodiscard]] Browser& browser() noexcept { return *sounds; }
        /** Save sound (WP10 chunk 8), over the browser. */
        [[nodiscard]] SaveSound& saveSound() noexcept { return *saving; }
        /** A click on the sound's name (D604): the sound list's popup opens under it, or closes when it is open. */
        void openBrowser();
        /** The popup closed (Escape, a click outside it, the name's second click); false when it was not open. */
        bool closeSoundList();
        [[nodiscard]] bool soundListOpen() const;
        /** The full browser (D427; the name's click until 0.25.0, now the popup's Browse…): the popup, the unfolded card
            and an open menu closed. */
        void openFullBrowser();
        /** The room of the sound playing, as the top bar words it ("Workshop · Lead", "A Main Stage · B Conservatory"):
            the popup's head line. */
        [[nodiscard]] juce::String roomLine() const;
        /** A Sample or Grain card's sample clicked (D442, WP10 chunk 11): the browser opens on Samples as that card's;
            `layer` 0 A or 1 B, `slot` 1 to 3. */
        void openSamples(int layer, int slot);

        /** A rack's row compact or folded, or a layer's filled slots changed (WP06): laid out again, and the window
            takes the new height through the same path as the lid's. */
        void viewChanged();

        /** The panel's regions in the keys' order (WP12 "The focus order and the regions"), each with its controls; while a
            dialog shows, its own alone, so Tab stays inside it. */
        [[nodiscard]] std::vector<focus::Region> regions();
        /** Tab and Shift+Tab: the next or the one before of every region's controls, round from the last to the first. */
        bool tabFocus(bool forward);
        /** F6 and Shift+F6: the next or the previous region's first control, round. */
        bool jumpRegion(bool forward);
        /** The keys' focus mark (WP12), over the sections and under the menus. */
        [[nodiscard]] focus::Mark& focusMark() noexcept { return *mark; }
        /** The mark round the focused control when the keys brought the focus, the hint line with its words. */
        void placeFocusMark();
        /** True while a dialog over the panel shows (Preferences, the browser, Save sound, the controller setup, a small
            box): the keys stay in it. */
        [[nodiscard]] bool modalShowing();
        /** The topmost dialog that shows (a small box, Save sound, the controller setup, the browser, Preferences), or
            null. */
        [[nodiscard]] juce::Component* topDialog() const;
        /** A dialog that came or went (WP12), on each frame: the focus into a new one (unless it took it itself), back to
            what opened it when it goes; while one shows, the board's sections are out of the screen reader's tree. */
        void watchDialogs();

        /** Tests: a board that is not on screen counts as showing, so its frames do their work. */
        void setShowingForTesting(bool showing) noexcept { showingForTesting = showing; }
        /** The newest live record the frame read (what the live parts show now); for tests. */
        [[nodiscard]] const coolsynth::synth::v3::LiveFrame& liveForTesting() const noexcept { return live; }
        /** The control the pointer rests on (Shift+F10 and the Menu key open its menu, WP11), or null. */
        [[nodiscard]] juce::Component* pointedAt() const noexcept { return hovered.getComponent(); }
        /** Tests: the pointer resting on a control, as a mouse move onto it says. */
        void pointAtForTesting(juce::Component* c) { hoverOver(c); }
        /** The MCP's hover: the pointer resting on a control, the hint line and the outline (WP15 E14) following it, not
            the keys' focus. */
        void pointAt(juce::Component* c); // WP36: a knob under it shows its reach, as under the mouse

        /** A click on anything but a knob or a text field leaves the computer's keys with the editor. Left to JUCE, a
            click on a row or on the panel's ground hands them to the first control that takes keys: the search
            field, which then swallows a DAW's space bar and the list's own keys (seen in the app, WP04's check). */
        void mouseDown(const juce::MouseEvent&) override;
        /** The board itself is no element to a screen reader (WP12): its sections are the regions. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return createIgnoredAccessibilityHandler(*this); }
        [[nodiscard]] static bool keepsKeys(const juce::Component* clicked);
        void mouseMove(const juce::MouseEvent&) override;
        void mouseEnter(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;

    private:
        void timerCallback() override;
    public:
        /** WP31: the pin badges that show, "Cutoff 1" each (the MCP's read_screen, the tests). */
        [[nodiscard]] juce::StringArray pinBadgesShown() const;
        /** WP33's hover ring while one shows: "hover ring: knob 1 and A · P1 Ladder · Cutoff" (read_screen, the tests);
            empty with none. With q2b A (WP34 bundle 4) the way to a setting that does not show: "...; way: chain.B.G2,
            tab.layerB". */
        [[nodiscard]] const juce::String& hoverRingsShown() const noexcept { return hoverRingWords; }

        // Pick mode (0.11.0, WP34 bundle 4, q1 A): a free knob's "+" clicked; the next click on a setting pins it there
        /** Starts pick mode for knob `knob` (1 to 8), or ends it when that knob's is on: a waiting MIDI learn stops, the
            lid opens, the Pinned strip shows the place lit, every pinnable setting on screen wears a dashed ring, the hint
            line stands on "Knob 3: click a setting to pin it · Esc: cancel". */
        void startPick(int knob);
        /** Ends pick mode, nothing pinned; false when it was not on. */
        bool endPick();
        /** The knob pick mode pins to, 0 while it is off. */
        [[nodiscard]] int pickingKnob() const noexcept { return pickKnob; }
        /** True for what a click passes to during pick mode, the mode kept: the layer tabs, the lid's button, the side
            tabs, the free place itself, and the menus and dialogs over the panel. */
        [[nodiscard]] bool pickPasses(const juce::Component*) const;
        /** A click during pick mode on `part` (or null): a pinnable setting pinned (one undo step, "Fine pinned to knob 3"
            for 4 s), a setting that cannot be pinned refused ("Knob 3: Type can't be pinned", 4 s), anything else
            nothing; the mode ends each time. Returns the words said, empty for none. */
        juce::String pickClick(juce::Component* part);
        /** read_screen's line while it is on: "pick mode: knob 3 (Esc cancels), 42 settings ringed: card.A.P1.knob.1,
            ..."; empty while it is off. */
        [[nodiscard]] juce::String pickSays() const;

        // A macro selected (after 0.11.0, the owner's find: a click on a macro shows what it moves)
        /** Selects macro knob `knob` (1 to 8, a macro: not a pin, a default or a free knob), as a click on its knob or its
            name does: every knob and bar it moves in the layer in view outlined in its colour (as pointing at its name
            outlines them) until a click elsewhere, Escape or another macro's click; its place marked in the Pinned strip;
            the way to a setting it moves that does not show ringed as a pin's way (its chip, the other layer's tab, the
            card's side tab); the hint line names the count. Returns the words said, empty when it is no macro. */
        juce::String selectMacro(int knob);
        /** Lets the selected macro go; false when none was. */
        bool endMacroSelection();
        /** A drag from a macro's handle starting (q14 A): the lid opened when it is closed, so there are knobs to drop on. */
        void openLidForDrag();
        [[nodiscard]] int selectedMacro() const noexcept { return macroSelected; }
        /** The words a macro's click says: "Warmth moves 2 settings", "Warmth moves nothing yet · drag the handle onto a
            knob". */
        [[nodiscard]] juce::String macroMovesWords(int knob) const;
        /** read_screen's line while one is selected: "selected macro: knob 2 Thickness, moves 2 settings; outlined:
            card.A.P2.knob.1; way: tab.layerB"; empty while none is. */
        [[nodiscard]] juce::String selectedMacroSays() const;

        // A macro armed (WP35, q14 C): its handle clicked; a drag on any knob that can take it sets how much it moves there
        /** Arms macro knob `knob` (1 to 8, a macro), or ends it when that one is armed: pick mode and a waiting MIDI learn
            end, the lid opens, the macro is selected (its outline, its way rings), its place shows "Armed", every knob and
            bar that can take it wears a dashed ring in its colour, and the hint line stands on "Warmth armed · drag on any
            knob to set how much it moves · Esc: done". Returns the words said, empty when nothing was armed. */
        juce::String armMacro(int knob);
        /** Ends the armed state, the macro left selected and its selected line said; false when none was armed. */
        bool endArm();
        [[nodiscard]] int armedMacro() const noexcept { return armKnob; }
        /** True for what a press passes to while armed, the state kept: the layer tabs, the Matrix tab, the lid's button,
            the side tabs and arrows, the chain's chips, the macros' handles, the hint line and the keys, the menus and
            dialogs over the panel. */
        [[nodiscard]] bool armPasses(const juce::Component*) const;
        /** The setting control under `part` (a knob, a bar, a read-out) and its setting while armed; null for none. */
        juce::RangedAudioParameter* armSettingOf(juce::Component* part, juce::Component*& control) const;
        /** Why the armed macro cannot take `setting` here ("Mode takes no modulation", "Layer A: all 24 mod slots in use.");
            empty when it can (a ring) or does already (its outline). */
        [[nodiscard]] juce::String armRefusal(juce::RangedAudioParameter& setting, const juce::String& name);
        /** A press while armed on `part` that is no pass and no drag: a setting that cannot take it says why, a ringed or
            outlined one does nothing (its box never opens), anything else ends the armed state. Returns the words. */
        juce::String armPress(juce::Component* part);
        /** The amount drag on a ringed or outlined control (the cover's, the tests'): starts past 3 pixels with the
            routing made at 0 where none was; each move sets it, up more (180 px the whole way, Shift 800); let go is one
            undo step, at 0 % the routing removed with the notice and Undo. armDragStart is false (and says why) where
            the control cannot take it. */
        bool armDragStart(juce::Component* control);
        void armDragBy(float pixelsUp, bool fine);
        juce::String armDragEnd();
        [[nodiscard]] bool armDragOn() const noexcept { return armHeld != nullptr; }
        /** One amount set on a control while armed (the keys, the MCP's value), one undo step; 0 removes it. */
        juce::String armSet(juce::Component* control, float amount);
        /** The macro's routing on a control removed while armed (a double-click, Delete, the MCP's 'remove'), one undo
            step, the notice with Undo. */
        juce::String armRemove(juce::Component* control);
        /** A focused knob's key while armed: Up, Down, Right and Left set the amount (1 %, Shift 0.1 %), Delete removes. */
        bool armKey(juce::Component* control, const juce::KeyPress& key);
        /** The armed macro's amount on a control's setting, none when it moves nothing there. */
        [[nodiscard]] std::optional<float> armAmountOn(juce::Component* control);
        /** The map names of what an armed macro rings now. */
        [[nodiscard]] juce::StringArray armRingedNames() const;
        /** read_screen's line while armed: "armed macro: knob 1 Warmth (macro.1), moves 3 settings; ringed (42): ...;
            outlined: ...; way: ... (Esc, the handle again or a click on empty ground ends it)"; empty while none is. */
        [[nodiscard]] juce::String armedSays() const;
        /** The standing words while armed. */
        [[nodiscard]] juce::String armStandingWords() const;
    private:
        double preparedMs = 0.0;
        double lidClickedAt = 0.0; // a view's click, for the trace of its first paint at the new size (0 none waiting)
        /** A view shown or hidden (D604): laid out, kept per computer, the window's height following, `said` said. */
        void viewsMoved(const juce::String& said);
        int armKnob = 0;
        std::uint32_t armLoads = 0;      // the loads made when it was armed: a new load ends it
        class ArmCover;
        std::unique_ptr<ArmCover> armCover; // over every section, under the menus and dialogs, while armed
        juce::RangedAudioParameter* armHeld = nullptr; // the amount whose gesture the drag opened
        juce::String armHeldId, armHeldWords;          // the setting the drag sets and its "Warmth → A · Ladder · Cutoff"
        float armHeldAmount = 0.0f;
        bool armHeldMade = false;                      // the drag made the routing
        juce::Component::SafePointer<juce::Component> armHeldControl;
        std::vector<juce::Component::SafePointer<coolsynth::controls::Knob>> armKeyed; // knobs whose keysFirst it holds
        void followArmKeys();
        void dropArmKeys();
        [[nodiscard]] std::optional<coolsynth::ui::RoutingRow> armRowOn(const juce::String& parameterId);
        [[nodiscard]] juce::String armTargetWords(const juce::String& parameterId, const juce::String& name);
        [[nodiscard]] int armSource() const;
        int macroSelected = 0;
        juce::StringArray macroWayNames; // the ways the selected macro rings now (map names)
        /** The settings macro knob `knob` moves (its routings that act: not stale, not bypassed, an amount), each once. */
        [[nodiscard]] juce::StringArray macroTargetIds(int knob) const;
        int pickKnob = 0;
        class PickCover;
        std::unique_ptr<PickCover> pickCover; // over every section and the drag, under the menus and dialogs, while picking
        /** The settings pick mode rings now, with their map names: what shows on screen and can be pinned, not the
            eight strip knobs themselves. Board coordinates; `round` a knob's ring, else a bar's or a word's box. */
        struct PickTarget
        {
            juce::Component* part = nullptr;
            juce::Rectangle<float> area;
            bool round = true;
            juce::String name;
        };
        [[nodiscard]] std::vector<PickTarget> pickTargets() const;
        /** The setting a part stands for in pick mode, its name to `name`; `refused` true for a control that has a
            setting or a choice of its own that cannot be pinned (a card's type, a switch). */
        juce::RangedAudioParameter* pickSettingOf(juce::Component* part, juce::String& name, bool& refused) const;
        /** q2b A: the chain chip's map name of the slot holding `parameterId` ("chain.B.G2", "chain.master.F1"); empty
            for none. */
        [[nodiscard]] juce::String chipNameOf(const juce::String& parameterId) const;
        void layOut();
        void hoverOver(juce::Component*);
        /** WP33: pointing at strip knob N with a pin, or at the pinned setting's own knob, rings the other and itself:
            the strip knob while it shows, the card's parts in the layer in view that are not covered. */
        void followHoverRing(juce::Component*);
        juce::String hoverRingWords;
        /** What the source under the pointer, or under the keys' focus while the hint line follows it, moves, outlined
            (WP15 E14): a chip's, a macro name's or the modulator row's modSourceKey(); nothing over a knob or elsewhere. */
        void followOutline();
        void setWanted(bool);
        [[nodiscard]] std::vector<Section*> sections() const;

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        Host host;
        kit::Skin look;
        UiMap names;
        coolsynth::controls::Repaints ledger;
        std::unique_ptr<PlayStrip> play;
        std::unique_ptr<SoundList> list;
        std::unique_ptr<Editor> lidFace;   // the tabs; under the open lid in the list's place
        std::unique_ptr<Matrix> routings;  // the Matrix tab, laid over the editor under its tabs
        std::unique_ptr<Rack> cards;       // a layer tab's rack (WP06), its rows laid over the editor under its tabs
        std::unique_ptr<HintLine> hint;
        /** WP31's pin badge: over every section, under the boxes, the menus and the drag; the mouse's alone. */
        std::unique_ptr<juce::Component> pinBadges;
        std::unique_ptr<KeysRow> keys;
        std::unique_ptr<ComputerKeys> typingKeys; // the computer keyboard's reader (0.9.5)
        std::unique_ptr<ArpBox> arps;      // over the list's panel, and open over the hint line
        std::unique_ptr<Prefs> preferences; // over all the sections
        std::unique_ptr<Browser> sounds;    // the sound browser, over Preferences
        std::unique_ptr<juce::Component> dropOutline; // 0.26.0: the card a file hovers over, lit
        std::unique_ptr<juce::FileChooser> addChooser; // 0.26.0: Add files' window while it is open
        std::unique_ptr<SaveSound> saving;  // Save sound, over the browser
        std::unique_ptr<ControllerCard> controllerSetup; // over Preferences
        std::unique_ptr<SmallBox> boxes;    // Rename and Delete, over the card
        std::unique_ptr<Announcer> saying;
        /** A sound the player loaded (a key or a click just before): its name said, unless the focus is on its row. */
        void sayLoadedSound();
        juce::String saidSound;              // the sound's name last seen (said when the player loaded another)
        std::array<juce::String, 2> saidLayers; // each layer's sound as last seen: a load into one layer says the layer
        struct Waiting
        {
            juce::String key;
            std::function<juce::String()> words;
            juce::uint32 due = 0;
        };
        std::vector<Waiting> waiting;        // lines to say later (sayLater)
        void sayWaiting(bool all);
        void sayKnobsMoved();
        /** A fold the player opened or closed, said (WP12, TODO 56): "Effects row open", "Keys hidden". */
        void sayFolds();
        juce::StringArray foldsSeen;         // each fold's words as last seen; empty before the first frame
        juce::String cardMoreSeen;           // the card whose More settings were open at the last frame
        juce::String saidKnobs;              // where the controller's knobs were last seen (said when they move)
        std::unique_ptr<focus::Mark> mark;  // the keys' focus mark (WP12), under the menus
        std::unique_ptr<HintPopup> pops;    // 0.35.0: the pop-up hint, over the mark, under the menus
        std::unique_ptr<Menu> menus;        // over Preferences too
        juce::Component::SafePointer<juce::Component> hovered; // a list row can go while the mouse rests on it
        juce::Component::SafePointer<juce::Component> mcpPointed; // WP36: the knob the MCP's hover rests on
        juce::Component::SafePointer<juce::Component> marked;  // the control the mark is round
        // WP12 nearestAfterLoss: the focused control, its region and its place there, to hand the focus on when it goes
        juce::Component::SafePointer<juce::Component> held;
        juce::String heldRegion;
        int heldStop = -1;
        /** True when the focused control went (hidden, deleted): the focus moved to the control now in its place in
            its region, or the region's last. */
        bool passFocusOnAfterLoss(juce::Component* focused);
        struct OpenDialog
        {
            juce::Component::SafePointer<juce::Component> dialog, opener;
        };
        std::vector<OpenDialog> dialogsOpen; // the dialogs open, the lowest first, each with what held the focus before
        juce::Component::SafePointer<juce::Component> lastSeenFocus; // the focus at the last frame: a self-focusing dialog's opener
        bool sectionsHeard = true;
        bool listClicked = false;          // the last click was on the sound list (listHasKeys)
        bool hintFollowsFocus = false;     // the hint line says the focused control's words (a key moved the focus last)
        juce::String hoverShown;
        bool dragHinted = false; // the hint line shows a drag's words (WP09)
        std::uint32_t seenStructure = 0, seenParameters = 0;
        int seenScreenReads = 0; // the screens' worker's reads finished (0.9.6): the cards read their values again
        int seenControllerSetup = -1; // K5: a learn or a Remove changes the knobs' numbers on the cards
        int seenPins = -1;            // WP31: a pin made or let go: the Pinned strip, the badges, the names
        int seenModelNotice = 0;
        bool showingForTesting = false, wanted = false;
        double lastLivePass = -1.0e9;
        double lastFrameAt = -1.0e9; // when the last live record came: none for 0.25 s and the meter and glass rest (0.9.7)
        coolsynth::synth::v3::LiveFrame live {};
        FrameClock frameClock; // last: its first tick may come once the rest is made
    };

    /** A key press the computer keys play (0.9.5): a list's typed letters leave it to them. */
    inline bool playedByComputerKeys(const juce::Component& c, const juce::KeyPress& key)
    {
        const auto* board = c.findParentComponentOfClass<Board>();
        return board != nullptr && board->playsKey(key);
    }
}
