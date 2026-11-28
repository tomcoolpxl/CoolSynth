# WP04: the shell

Built and checked by the lead session (commits bf6a312, d32d0b3, 75d9a7d).

What was built beyond the wording below, and what the check changed.
- The kit gained what the whole-window drawing has and the kit lacked: `cssFont`, `drawCap`, `drawWell`, `drawLens`, a value band from the middle, and the window's own colours in the palette.
- `Repaints` (`src/ui/controls/Repaints.h`): every repaint the panel asks for goes through it, so the clock knows a paint should follow and tests can count.
- `InterfaceModel::stepSound` for the buttons before and after the sound's name; the theme and the value marks are kept per computer by the processor.
- The check found the heights of WP03 short (measured on a scaled screen): the board is 614 high with the lid closed, 546 with the keys folded, and every section sits where the drawing has it. Only the 0.34 of the knobs' section is dropped, so from the list down things sit 1 pixel higher than a browser's picture of the drawing.
- The check found a pointer to the list row under the mouse that could outlive the row, and a row deleted inside its own click; both are fixed, with a test.
- The check found that the MCP could open Preferences and then reach nothing in it; the card's controls now have names while it shows (`prefs.close`, `prefs.theme.silver`, `prefs.valueMarks.off` and the like, `controller.close`), and `escape` closes a card.
- The user's picks after the check (D377): Brightness and Space read "0 %" at their middle, everywhere; the buttons before and after the sound's name stay in the room, as built.
- Tried in the running app through the MCP by the lead session: reading the screen, clicking rows and buttons, a knob set by value, pictures of the whole window and of named parts, notes played, a sound loaded and a value set from outside with the panel following.
- Tried with the mouse in the app's window by the lead session, at 175 %: the hint line under the mouse, a drag (75 design pixels gave 42 %), the wheel, a typed value, Ctrl+Z, the learn menu, a row clicked, the window made larger (it keeps its shape and stays sharp), the keys folded, silver.
  - Found there and fixed: a click on a row or on the panel's ground handed the computer's keys to the search field. The board now gives them to the editor unless the click is on a knob or in a text field.
- Not tried: any host (WP05 tries four), a screen reader, and `tools/uia-check.ps1`.
- Not moved, because what they tested is gone: the test of the Pitch and Mod strips, and the pictures of the old screen's sections.

The measure for everything it draws is `docs/design/mockups/coolsynth-etched-window.html`, its state "Lid closed". The browser in that drawing comes in WP10.
Where the drawing does not show something, do not draw it yourself: list it as a question.

This is the package that removes the MiniLab drawing. From its first commit until WP10, CoolSynth is not releasable (D375).

## What it is for

The new panel in the old one's place, small but whole: it opens, sounds can be chosen, the Play strip's knobs work with the mouse, undo works, the window resizes, and every tool that reached the old panel reaches the new one.
Everything else is added to it by later packages.

## Read first

- `docs/design/INTERFACE_ARCHITECTURE.md`, all of it.
- `docs/design/mockups/coolsynth-etched-window.html` for the look and the sizes (serve it with the `mockups` entry of `.claude/launch.json`; it reads its neighbours over http), and `docs/design/mockups/coolsynth-two-faces.html` for behaviour.
- `src/plugin/PanelEditor.h` and `.cpp`: what goes (`Knob` 145, `Pad` 395, `Screen` 508, `Content` 2003, the layer screen 3124 to 3327) and what stays (`FlatKeyboard` 361, `PrefsCard` 1194, `ControllerCard` 1552, `showLearnMenu` 2225, `learn` 2283, `showOptions` 3462, `askToSaveSound` 3505, `keyPressed` 3406).
- `src/mcp/CoolSynthTools.cpp` 31 to 41 and 417 to 532; `tools/listening-pass/server.py` 71 to 76.
- `tests/InterfaceModelTests.cpp` 933 to 1084 and 1534 to 1573; `tests/McpServerTests.cpp` 159 to 185; `tests/V3BankTests.cpp` 208 to 218; `tools/uia-check.ps1`.
- WP01's kit and WP03's models, as built.
  - The kit is linked into the test program only; this package links it into the plugin.
  - The structure epoch as WP03 built it also rises when the model's lists move (a row clicked, a search typed, a MiniLab step). Take it as "look again": each section compares what it would show with what it shows, and makes its kept image again only when that differs. Building everything anew on every rise would break the budget.
  - `ViewState` lives in the processor (`getViewState`); its heights are the whole-window drawing's (614 with the lid closed, 68 less with the keys folded; this line first said 610, see above).
  - The kit's off lamp lacks the faint dark ring the drawing gives an unlit lens (`.lens` in `coolsynth-etched-window.html`: a 1 pixel inner ring, black at 40 %). Add it to `drawLamp` here, where unlit lenses first appear.

## What to build

New folder `src/plugin/panel/`.

The frame clock, `FrameClock.h`.
- One `juce::VBlankAttachment` on the board.
- It calls the board's `frame(double secondsNow)`; the board does the work in the order the architecture gives.
- The live pass (reading the tap) is not in this package; leave its place marked.
- The check for a window that is closed but still "showing" is in this package.

The map of names, `UiMap.h`.

```cpp
class UiMap
{
public:
    void add(const juce::String& name, juce::Component&, std::function<juce::String()> valueText = {});
    void addAlias(const juce::String& alias, const juce::String& name);
    void remove(juce::Component&);
    [[nodiscard]] juce::Component* find(const juce::String& name) const;
    /** Every name with its value, in the order added, for the MCP's read_screen. */
    [[nodiscard]] juce::String describe() const;
};
```

The knob, `src/ui/controls/Knob.h`, `.cpp`.
- A component that paints only what moves, with WP01's `drawKnobMoving`; its still part is drawn by its section into the section's kept image.
- It holds a `Binding` and the list of its rings (empty until a later package).
- The mouse: drag up and down, 180 design pixels for the whole range, 800 with Shift; double-click resets; the wheel nudges by one fiftieth; these go through WP03's `beginDrag`, `dragTo`, `endDrag`, `nudge`, `resetToDefault`.
- A typed value: Enter or a double-click on the number opens a small text box over it; Enter sets, Escape leaves.
- It repaints itself straight from mouse events; from a frame only when its `Binding` says the value changed.
- A title, the slider role and a value for screen readers (`juce::AccessibilityHandler` with a value interface).
- A right click calls the existing learn menu for now.

Sections. Each is an opaque component with one kept image (WP01's `KeptImages`), made again when its layout, the skin's revision or the pixel scale changes, and 120 ms after the last resize.
- `PlayStrip`: the sound's name with the buttons before and after it, the room and kind, the tempo, the processor load, Prefs; the live picture's glass with everything that is printed on it (the layer letters, the tags and names of the sound's blocks, the scale, the amber arrows, "Out"), its patches of screen left unlit for now; eight macro knobs, of which the first four are today's four macros of the layer in view and the last four are shown without a setting; the smaller row with Glide, Brightness, Space and Volume; the lid's button, which does nothing yet.
- `SoundList`: the rooms and their sounds, the switch to kinds, the search, from `InterfaceModel`'s lists as they are (`list()`, `clickListRow`, `setSearch`). Rows are components and are in the map.
- `KeysRow`: the existing `FlatKeyboard`, the keyboard line, and its fold arrow from `ViewState`.
- The hint line: one line of text naming what is under the mouse and how to work it, from each control's help text.

`Board`: the root, at the design size, scaled by one transform; it owns the skin, the map, the clock and the sections.

`PanelEditor` becomes thin.
- It owns the board, keeps `showOptions`, `askToSaveSound`, the learn menu, the Prefs and controller cards, the key presses (Ctrl+Z, Ctrl+Y, Ctrl+F, the pad numbers go away).
- The window's size: the design width is 1280 and the height `ViewState::designHeight()`; the resize corner keeps the shape; the size is never more than the screen has.
- `describeForMcp`, `clickForMcp` and `pictureForMcp` keep their names and work through the map. `layer.A` and `chain.A.<code>` stay as second names for what they meant, as far as it exists in this package; list those that have nothing to point at yet.
- Prefs gains two rows: the theme (graphite, silver) and "Value marks on knobs".

The MiniLab.
- Its driver keeps its eleven calls of the model and keeps working. Its drawn panel is gone; say in the report what a MiniLab owner now sees and can still do.

Removed.
- From `PanelEditor.cpp`: the old `Knob`, `Pad`, `Screen`, `Content`, the strips, the layer screen, the 30 Hz refresh.
- From `InterfaceModel`: nothing. The MiniLab still uses its navigation.

## What must stay untouched

- The sound, the parameters, the saved format.
- The standalone app's Prefs pages other than the two new rows.
- The MCP server itself (`src/mcp/McpServer.*`).

## Checks

Tests moved to the new panel, each still testing what it tested.
- "PanelSnapshot": the pictures `panel-play.png`, `panel-list.png`, `panel-search.png`, `panel-prefs.png`, in both themes. Read them and compare with the approved mock-up.
- "Browsing with the mouse and keys": through the map, not by position among children.
- "MCP server": `read_screen` names every control with its value without a paint first; `click` on a sound's row loads it.
- `tools/uia-check.ps1` lists the Play strip's knobs by name.

The MCP, asked for by the user while this package was being built ("make sure it can do MCP", "especially useful for screenshots and sound"): the lead session checks the panel through it.
- Every tool in `src/mcp/CoolSynthTools.cpp` does on the new panel what it did on the old one.
- `read_screen` names every control and row in the map with its value, and what the Play strip and the hint line say.
- `click` reaches every clickable name in the map; with a value on a knob's name it sets the knob as one undo step.
- `screenshot` gives the whole window, or a section or any name in the map enlarged, or 'x,y,w,h' in the design size; a value set through the MCP a moment before is in the picture.
- The sound tools (`play`, `get_sound`, `list_parameters`, `set_values`, `set_slot_type`, `list_presets`, `load_preset`, `list_files`, `set_file`, `read_log`) work as before, and the panel follows what they change.
- The tools' descriptions are rewritten for the new panel's names and areas; the tool names and `src/mcp/McpServer.*` stay.
- Tests in "MCP server": `read_screen` names every name in the map; a click with a value sets a macro knob and one undo puts it back; a click on the keys' fold arrow folds the keys; a picture of a named section has that section's size; after `set_values` and `load_preset` the picture and the text have changed; an unknown name gives the error answer.

New tests, group "Panel".
- One drag of a macro knob is one undo step; Ctrl+Z puts it back.
- Double-click resets; a typed "50" sets a percentage knob to half.
- With nothing changing, twenty frames cause no paint call.
- Setting one parameter from outside repaints only the knob bound to it.
- The cost, software renderer at 175 %: one knob's repaint under 1 ms; a frame of the Play strip's kept still parts with one knob moving under 5 ms. Fail at half as much again; report the numbers.
  - The whole window made anew is printed, not failed on: the architecture's budget for it is 150 ms, from what WP01 measured.
- The window asked to be taller than the screen comes out no taller than the screen.

By hand, in the app and in two hosts (Live and Reaper if they are installed; say which were used): the panel opens, a sound loads from the list, a macro knob is heard, the window resizes, undo works. Report what could not be tried.

## Done when

- The build and the touched tests pass, and the whole suite is run once at the end of the package.
- The pictures match the approved mock-up to the eye, and every difference is listed.
- `docs/interface-v3.md` is marked at its top as the old panel's specification.
- `TODO.md` item 42 says what works and what does not until the next packages.

## Questions this package hands back, not answers

- What the four macro knobs without a setting show until WP07.
- Which of the old MCP names have nothing to point at.
- What the MiniLab's pads and main knob should do now that the panel has no sections to follow.
- Anything in the approved mock-up that the kit cannot draw as it is.

What came back.
- The four macro knobs without a setting are the drawing's own faint "Free" knobs; WP07 gives them settings.
- Old MCP names with nothing to point at: `screen.N`, `card.1` to `card.4`, `pad.1` to `pad.8`, `knob.1` to `knob.8`, `hold`, `octave.down`, `octave.up`, `fader.1` to `fader.4`, `strip.pitch`, `strip.mod`, and the picture areas "main screen", "layer screen", "knobs", "faders", "pads", "keys", "left". `layer.A`, `layer.B` and `chain.A.<code>` still work the model.
- A MiniLab owner sees the new panel follow the macros, Glide, Brightness, Space and the list; the sections and pages the MiniLab steps into show on its own screen only, and the panel's list is empty meanwhile. What its pads and main knob should do is WP11's question.
- The kit could draw everything in the lid-closed state once it had the caps, wells and lenses.
- The rest is in `docs/design/INTERFACE_PLAN.md` under "What a package settles", each with its package; every place in the code is marked "GAP (WP04 question)".
