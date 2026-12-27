# The new interface: architecture

This describes the C++ panel, removed in 0.36.0, and is kept as history; the screen is now a web page (`docs/design/web-ui-trial.md`).

Status: 2026-11-28, for the build of D375. Nothing is built.
Since then: built in WP01 to WP12 and released in 0.9.0; the panel was drawn anew on it in 0.10.0 to 0.10.3 (WP28 to WP32) and polished in 0.10.4 (WP33), with the same parts and rules.
The design is in `docs/research/interface-directions.md`, the look in `docs/research/interface-styles.md`, the packages in `docs/design/interface-packages/`.
Line numbers are those of 2026-11-28.

## What it has to manage

A lot moves while sound plays: about 30 knobs with value bands, rings and live dots, about 10 small drawings, 15 scopes, meters.
Several CoolSynth windows can be open in one project, on a laptop.
Three rules follow, and every later choice serves them.

- The audio never waits for the screen, and does no work for the screen while no window is open.
- Nothing is drawn that did not change. A silent, untouched CoolSynth draws nothing at all.
- What is still (plates, lettering, tick marks, knob bodies) is drawn once and kept; only what moves is drawn per frame.

## What is wrong today, measured in the code

- The panel redraws its whole area 30 times a second, changed or not (`Content::refresh`, `src/plugin/PanelEditor.cpp` 2660 to 2805).
- Nothing is opaque, nothing is kept as an image, every path is rebuilt in every paint.
- The screen's click areas are built while it paints (`Screen::paint`, 788), so tests and the MCP have to paint first.
- Every knob step is its own undo step (`InterfaceModel::setNormalised`, `src/interface/InterfaceModel.cpp` 831).
- The audio side publishes nothing about modulation; voices and loudness only while the flight log runs (`SynthAudioProcessor.cpp` 833).

## The parts

From the sound upward. Each part knows only the ones under it.

The live tap, in the engine (`external/coolsynth-engine/src/synth/v3/LiveTap.h`, new).
- One small record of what the engine just did, published once per block by the thread that rendered the playing sound.
- Read by the screen without ever blocking the writer.

The live state, in the processor (`src/plugin/LiveState.h`, new).
- Owns the tap, counts open windows, hands the newest record to the screen.

The models, on the message thread, owned by the processor so the MiniLab and the MCP work with no window open.
- `InterfaceModel` (kept): the sounds, the slots and their pages, the layers, the keyboard line, the MiniLab's screen.
- `ModRoutings` (new): the routings as rows, with named targets and "what moves this setting".
- `ViewState` (new): what is open and folded: the lid, the tab, the folded rows, the cards' sizes (folded, kept), the selected modulator.

The kit (`src/ui/kit/`, new, copied from CoolSynth 303 and 808 and made neutral).
- Fonts, shaped text, kept images, the skin (colours and measures), and the drawing of every primitive: plate, tag, lamp, little screen, knob, bar.

The controls (`src/ui/controls/`, new).
- Knob, Bar, Chip, Scope, Meter, Card: one component each, with the mouse, the keyboard, the names for screen readers.

The panel (`src/plugin/panel/`, new; `PanelEditor` becomes thin).
- The board, the Play strip, the rack, the Matrix view, the browser, the frame clock, the map of names.

## Threads and the three flows

Three threads matter: the audio thread, the engine's helper threads, the message thread (everything on screen).

The screen changes a setting.
- A knob opens one gesture on mouse down, sets values while dragged, closes it on mouse up: one undo step (the processor's gesture undo, `SynthAudioProcessor.cpp` 1770).
- A routing is added, changed or removed inside `performUndoableEdit` (1830), so the audio sees the row whole.

The screen learns that a setting changed, whoever changed it (the mouse, the host, a controller, a sound loading).
- The processor already listens to every parameter (202). That listener, which can run on any thread, only adds one to an atomic counter: the parameter epoch.
- The screen never listens to parameters. On a frame it compares the epoch with the one it saw; if it moved, it reads the values of the controls in view.
- A second counter, the structure epoch, moves when a slot's type changes or a sound loads; the screen then rebuilds the cards concerned.
  - As built it also moves whenever `InterfaceModel`'s revision does (a list row clicked, a search typed, a MiniLab step), so it means "look again": a section compares what it would show with what it shows and rebuilds only on a difference.

The screen learns what the engine is doing.
- Only through the live tap, read on a frame. No other value crosses from the audio side for drawing.

## The live tap

What it carries, per layer, for the newest sounding voice:
- the 26 modulation sources (`ModSources`, engine `Modulation.h` 23 to 73);
- the values each of the six slots was really given in the block's last sub-block: its 12 values, level, pan, pitch and amount, after the matrix, the built-in connections and Brightness (today a local in `Voice.cpp` 639 and 705);
- the voice's own offsets: pitch, loudness, pan, the two LFO rates, the three envelope times;
- the three envelopes' stages and levels, the LFOs' phases, the global envelope, the step sequencer's position;
- the six inserts' values after the effect routes (today a local in `SoundUnit.cpp` 453 to 463);
- the number of voices sounding and the layer's peak level, left and right.

And for the whole sound: the six master effects' values after the effect routes, and the output's peak level.

That is about 600 numbers, 2.4 kilobytes.

How it is written.
- Only the playing sound's unit writes (`current`, engine `EngineV3.h` 187); a sound fading out after a sound change does not.
- A unit is rendered by exactly one thread per block, the audio thread or a helper (`AudioWorkers.cpp` 167 to 174), and its two layers one after the other on that thread (`SoundUnit.cpp` 375 to 407).
- So there is one writer per block, which is what a sequence lock needs: the writer raises a counter to odd, stores the numbers, raises it to even.
- The numbers are stored as relaxed atomics, word by word, so a reader copying at the same moment is defined behaviour (the design of crill's `seqlock_object`).
- The writer never waits and never allocates.

How it is read.
- The reader copies, then checks the counter did not move and was even; otherwise it tries again, three times at most, and keeps the previous record.
- It reads at most once per frame.

When it costs nothing.
- The tap has a "wanted" flag, raised while at least one window is showing. The engine tests it once per block; when it is down, nothing is filled or stored.
- A test holds the output bit for bit the same with the tap on and off, as D313 did for the circuit watch.

Why not the circuit watch as it is.
- `CircuitWatch` holds each value as its own atomic with a keep-the-maximum write; a reader never gets one consistent set (`CircuitWatch.h` 34 to 49).
- That suits peak lights. A dot on a knob beside the ring that moves it needs both from the same block.

## A frame

One frame clock per window, a `juce::VBlankAttachment` on the board, so frames follow the screen.

On each call, in this order:
- If the window is not showing, lower the "wanted" flag and stop.
- If the structure epoch moved: rebuild the cards concerned and drop their kept images.
- If the parameter epoch moved: for each control in view, read its value; if it differs from what is shown, repaint that control's moving part.
- If 1/30 second has passed since the last live pass: read the tap; if there is a new record, move each live dot, scope and meter; repaint only those that moved by half a pixel or more.
- Run the fades of controls that asked for one.

What that gives.
- Live parts run at 30 a second.
- The knob under the mouse repaints straight from the mouse event, at the screen's own rate.
- With no note sounding and nothing changing, no component repaints.

Windows that are closed but alive.
- Some hosts keep an editor after its window is closed and say it is still showing (Logic, Live).
- The clock counts frames in which it asked for a repaint and no paint came; after half a second of that it lowers the "wanted" flag and checks four times a second until a paint arrives.

## Drawing

The board is one component at the design size, scaled by one transform, as today and as the 303 and 808 do.

Every section (the Play strip, a row of the rack, the effects row, the source strip, the modulator row, the keys) is an opaque component with one kept image.
- The image holds everything still: the plate, the etched lines, lettering, tags, tick marks, the pale value line, knob bodies and their shadows, the little screens' glass.
- It is drawn at the screen's real pixels (design size times window scale times the display's scale) and made again only when the section's layout, the skin or the scale changes.
- While the window is being dragged larger or smaller, the old image is stretched; the new one is made 120 ms after the last change.

Every control is its own component, a child of its section, and paints only what moves: the value band, the pointer, the rings, the live dot, the number, a hover light.
- When a control repaints, its section copies that rectangle from its kept image and the control draws on top.
- So the cost of a moving knob is one small copy and a few short paths.

Rules for all paint code.
- No `juce::DropShadow` and no blur while running. Shadows are stacked solid shapes, drawn into kept images only (D306: a shadow per key cost close to a millisecond).
  - Where a blurred shadow is still drawn by a control (a lane label lit, the On/Off switch's inner shade), `kit::drawPathShadow` keeps its blurred picture and blurs again only for a new path or clip (D577).
- No `setBufferedToImage` on anything that animates; on Direct2D it forces a copy from the graphics card every frame.
- Paths, gradients and images are members, made when the size changes, never inside `paint`.
- Text goes through the kit's shaped-text cache (5 µs kept against 40 to 140 µs shaped anew, measured on the 303).
- Kept images are written to again only to redraw a part that alone changed, cleared first, so its pixels are those of a picture made anew (the Matrix list's scroll, D577).
- On Windows kept images live on the graphics card without JUCE's copy in main memory (D577). A picture whose card copy was lost (`kit::contentLost`: a remote session ended, the adapter changed) is drawn anew where it is next drawn.
- A section whose still picture follows a few known states (the editor's ground: the layer in view, the other layer's box) keys its kept images by them with `showLayout`, so a tab seen before is shown without drawing it again; anything else still remakes them all.
- JUCE's own renderers stay: Direct2D on Windows, CoreGraphics on the Mac. No OpenGL.

One thing to measure on the Mac, when it comes back after this version (D376).
- macOS joins all dirty areas of a frame into one rectangle, so two dots far apart repaint everything between them.
- With kept images that large repaint is one image copy plus the moving parts, which should be cheap; the first package with moving parts measures the same large repaint on Windows before more is built on it.

## The window

- The design width is 1280. The design height follows the state: lid closed, lid open, each folded row and each compact row.
- `ViewState` gives the height; the window keeps its scale and changes its height, and the fixed shape of the resize corner is set again for the new height.
- The height asked for is never more than the screen has: if it would be, the scale is lowered first. Live and Cubase break when a plugin grows past the screen.
- A host may refuse or undo a size the plugin asks for. The board then scales to fit what it was given, centred, and nothing is cut off.
- Folded rows and folded cards are remembered per computer (a saved compact card reads as folded since 0.12.0); the lid and the tab for as long as the plugin is loaded (its window closed and opened again keeps them), not saved.

## The skin

- One `Skin` object per window, handed to all paint code by reference. No global colours: in a host, two CoolSynth windows may differ.
- It holds the colours by role, the measures of the knob and its marks, the fonts, the switch for value marks, and a revision number.
- Two palettes: graphite and silver, as picked; since 0.10.0 Fresh and Ice (`src/ui/kit/Skin.h`). Changing one raises the revision; every section drops its kept image and repaints once.
- A colour the user picked is never changed by code. The 303's contrast code (`strengthen`, 303 `ui/Theme.cpp` 516 to 548) comes along as a measure only: a test prints each lettering colour's contrast on its ground.
- The fonts are the 303's and 808's seven files, byte for byte, sized in one unit (height in design pixels).

## Reaching every control by name

- Every control registers a name in a map as it is built: `macro.1`, `A.g1.detune`, `tab.matrix`, `lid`.
- The MCP's `read_screen` prints that map with values; `click` finds the component by name. Neither needs a paint first.
- The names the listening pass uses today (`layer.A`, `chain.A.<code>`) stay as second names.
- Tests find controls through the same map, never by position among siblings.
- Each control is a real component with a title, a role and a value, so Narrator and VoiceOver see it. One large canvas would hide them: JUCE ties what a screen reader sees to components.
- The keys (WP12): `panel::focus` records where the focus is and how it came, so tests with no window read it, and `Board::regions()` gives Tab and F6 their order; `Announcer` says notices through UI Automation on Windows; `AccessTree` reads the tree as a screen reader gets it, for the tests and the MCP's `read_access`, and `KeyRouter` sends keys as the window does.

## The budget

No published budget for a plugin's interface was found; these are set from what the 303 measured (D351), in the same kind of test: the software renderer at 175 %.

- Nothing playing, nothing changing: no paint calls; a frame's bookkeeping under 20 µs.
- One knob dragged: only its rectangle repaints, under 1 ms each time.
- Supersaw playing with the lid open: under 3 ms of painting per live pass, so under a tenth of one processor core at 30 a second in the slowest renderer.
- The whole window made anew (a theme change, the end of a resize): once, and not under 40 ms as first written here. WP01 measured 20.6 ms for one slice of about a sixth of the window, most of it the board's grain and JUCE shaping each word for the first time; so about 120 ms the first time and less after, since shaped words are kept. The budget is 150 ms, and a single section made anew (a card unfolding) 30 ms.
- The tap: nothing while no window is open. While one is, 21.7 µs per block measured (D423, "V3 live tap cost", the median of five runs of the optimised Debug build, 21.3 to 23.2): every slot of both layers and the master filled, 8 voices, 48 kHz and 128 samples, 0.81 % of a core.
  - Of that about 19 µs is taking the 32 traces (the voices adding each slot's output into its trace, the rings, the snapshots 60 times a second) and 2 to 3 µs the rest of the record.
  - The traces go into the record only 60 times a second; the tap keeps the latest for the records between. The 2 µs first written here holds without the traces.
- Kept images: about 53 MB per open window at 175 % since 0.18.2 (D578), on the graphics card, past the 25 MB first set here.
  - The extra is the editor's ground kept per tab (layer A, layer B, the Matrix, about 10 MB each): a tab switch paints in 11 ms in place of 34.5.

A test measures the first four on every build of the interface's tests and fails when one is passed by half.
Those paint timings draw in software. The app draws with Direct2D on Windows, where costs differ in kind (a full paint about seven times cheaper, a blur or a clip of many rectangles dearer): for Windows the group "Panel: Direct2D costs" (`tests/PanelD2DTimingTests.cpp`) is the one to trust. It paints into Direct2D images beside software ones, waits for the graphics card, and only prints.
Measured so far (WP01, one slice): a moving knob with two rings 0.13 ms; a frame of kept still parts with the moving parts over them 3.74 ms.

## Taken from CoolSynth 303 and 808

Copied in as they are, under the namespace `coolsynth::kit`:
- the fonts and their cache (303 `ui/Theme.cpp` 13 to 56);
- shaped text (303 `ui/Text.h`);
- kept images (`drawKept`, 303 `ui/Theme.cpp` 98 to 129);
- solid shadows (808 `ui/Hardware.cpp` 27 to 51);
- the test helpers: find a component by type, click, measure a paint (303 `tests/EditorTests.cpp` 36 to 63 and 187 to 219).

Taken and changed:
- the palette becomes per window instead of one global (303 `palette()`, 808 `currentThemePointer`);
- the knob is drawn new from the approved mock-up; the 808's `drawHardwareKnob` (808 `ui/Hardware.cpp` 193 to 226) is the nearest starting point.

Not taken: the 303's and 808's knobs as they are, their theme field names, their lid views.

## Sources

- JUCE on Direct2D and kept images: https://juce.com/blog/juce-8-feature-overview-direct-2d/
- How JUCE components repaint: https://melatonin.dev/blog/how-juce-components-work/
- macOS joining dirty areas: https://forum.juce.com/t/mac-osx-painting-two-small-child-components-far-apart-invalidates-entire-area-between/46584
- Shadows behind slow Windows painting: https://forum.juce.com/t/juce-8-nightmare-windows-performance-dramatically-reduced/64872/55
- The frame callback: https://docs.juce.com/master/classjuce_1_1VBlankAttachment.html
- Editors that keep painting when closed: https://forum.juce.com/t/plugin-editors-still-redraw-even-when-closed-on-m1-logic/45268
- A sequence lock for one writer: https://raw.githubusercontent.com/crill-dev/crill/main/include/crill/seqlock_object.h
- Which thread parameter listeners run on: https://forum.juce.com/t/from-which-threads-is-apvts-listener-called-now/38326
- A plugin resizing past the screen: https://forum.juce.com/t/bug-with-calling-editor-setsize-in-vst3/67246
- Screen readers and components: https://raw.githubusercontent.com/juce-framework/JUCE/master/docs/Accessibility.md
- Tips on paint code: https://melatonin.dev/blog/big-list-of-juce-tips-and-tricks/
