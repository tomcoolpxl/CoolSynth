# WP08, second part: the live parts on the panel

Built by an agent (2026-11-29, commits 479f40e, 84a9e05, 78ba467): the source strip, the modulator row, live dots and the "Out" meter (`src/plugin/panel/Sources.*`, the test "Panel: the live parts", the pictures panel-live-*.png); checked from its pictures and tests only, not in the app or a host. The user's picks of D397 built after (c546292 to c57389e); its step sentence not, as it takes four lines. Not built: the little screens drawn from live values. It follows `WP08-engine-parts.md` (the engine reports what this part shows) and needs the build folder alone.
Decided in D382 (the meter, the live dots, the modulator row, Times) and D386 (what a chip draws, two lines of chips), with the sources' colours and the modulator row approved from their pages.
Where something is not decided here or drawn on those pages, build the plainest thing that works, mark it "GAP (WP08 question)" and list it in the report.

CoolSynth stays not releasable until WP10 (D375).

## What it is for

The open lid's last two bare places get their parts, and the panel starts to move with the sound.
- The source strip: every source as a chip that draws what the source really does.
- The modulator row: the chosen source's picture and every one of its settings in one line.
- Live dots on the cards' knobs, and the "Out" meter showing what leaves CoolSynth.

Judged by: the screen moves with the sound, the frame budget holds, the determinism tests pass.

## The measures

- `docs/design/mockups/coolsynth-etched-chips.html`: the strip in two lines ("Way B") and what each kind of chip draws. Approved (D386).
- `docs/design/mockups/coolsynth-etched-sources.html`: the sources' colours by family. Approved (D382). Its little lines are placeholders; the chips page replaces them.
- `docs/design/mockups/coolsynth-etched-modrow.html`: the modulator row for each kind of source. Approved as drawn (D382).
- `docs/design/mockups/coolsynth-etched-window.html`, "Lid open" and "Compact and folded": where the strip and the row sit, the chosen chip's outline, the folded row's line.
- Measure every page with one CSS pixel on one device pixel (the packages' README says how), in graphite and in silver.

## Found out first, by whoever builds it

Before building, read the code and write a short "Found out" section into this file, as the other package files have: where WP06 left the two places bare and at what heights, what `LiveState` hands the panel after the engine part, what the kit's knob can already draw of a live dot, where the lid's picture draws "Out", how `ModRoutings` says what a source moves, and what the frame clock costs today with every slot filled.

## Found out, by the builder (2026-11-29)

Where WP06 left the two places bare.
- In the editor's own coordinates (its top is the board's 324): the effects row ends at 404 (24 high folded), then bare ground; the drawing's strip starts 10 below it and its modulator row 8 below the strip, 110 high, and the editor ends 11 lower.
- Measured at one CSS pixel on one device pixel (`build/wp08-measure/`): the window's strip is 112.3 high (its upright label's length), so two lines of 122 make the open window 9.7 taller, 1084 rounded, not the 1085 that "grows by 10" would give.
- The chips page's two lines: chips 113.59 wide, 6 apart, from 73; the second line 64 below the first; the name 10 high, 42 from the chip's top.
- The modulator row's plate: padding 8 by 10, the name column 118, the picture 340 by 92 at 132 in, the knobs from 486 in, 52 apart, a thin line 9 wide after the drawn ones. The page's envelope plate is 113.3 high and its step sequencer's 139.9, against the window's 110: their words and the steps' numbers do not fit 110.

What `LiveState` hands the panel.
- `read(LiveFrame&)`, once per frame, false when nothing is new; nothing on the panel calls it yet, the board only raises and lowers "wanted".
- Per layer: the 30 sources by `ModSource` (the newest voice's, else the layer's), the six slots' values in their units after the matrix and Brightness, each envelope's stage (0 idle, 1 delay, 2 attack, 3 hold, 4 decay, 5 sustain, 6 release) and level, the LFOs' and global LFOs' phases (0 to 1), the global envelope's level only, the step's position, the inserts' values (0 to 1, after the effect routes and Space), the layer's peaks.
- For the sound: the master effects' values (0 to 1, after Space), the playing sound's peak, the main output's peak after the sum and the soft clip, and the clip's flag (a sample above 0.8).
- Ranges from the engine: 0 to 1 for the envelopes, Global Env, Velocity, Rel Velocity, Aftertouch, Mod Wheel, Expression; -1 to 1 for the LFOs, the global LFOs, Step Seq, Chaos, Drift, Key, Random, Pitch Bend.
- The LFO's "Steps" shape is a fixed staircase of 16 levels over a cycle, so it can be drawn as one cycle; sample and hold and smooth random cannot.

The knob, the meter, the routings.
- `kit::drawKnobMoving` already draws a live dot (radius 2.2, at the rings' radius, in the skin's `live`); the `Knob` control always passes none. A small knob draws none.
- The lid's picture prints "OUT" at the board's (1079, 73.5) and 2 columns of 12 cells, 15 by 5, all unlit; the drawing lights 0 to 7 green, 8 and 9 amber, 10 and 11 red; its scale is four ticks with no numbers.
- `ModRoutings::rows()` lists every routing with its layer and source (a `ModSource` number); there is no list by source, so a source's uses are the rows of the layer in view with that source. The built-in rows count (Env 1 on loudness, Env 2 and Velocity on P1, Wheel on LFO 1, Bend on pitch).
- The frame clock today, every slot filled and nothing changing: a frame's bookkeeping 16.4 us (median of 31).

## The first measure (2026-11-29)

- Every slot filled, the software renderer at 175 %, optimised Debug: three small parts far apart (a chip's place, a knob at the effects row's far end, the meter) repainted as three rectangles 1.58 ms; as the one rectangle that holds them, as macOS joins them, 45.4 ms (the test "Panel: the live parts").
- Windows repaints the three rectangles, so the live parts are built as small repaints; the Mac's joined rectangle is 45 ms a live pass and waits for the Mac's turn (D376).

## What to build

The heights.
- The strip is 122 high in place of the drawing's 112: two lines of chips, 58 each and 6 apart (D386). The open window grows by 10; `ViewState`'s numbers and the tests that hold them follow, the Matrix tab with them (it is as tall as the layer tab, D377).

The source strip.
- Its label as drawn, then nineteen chips in two lines, ten and nine, each a tenth of the room less the gaps (114), in the page's order: Env 1, Env 2, Env 3, Global Env, LFO 1, LFO 2, Global LFO 1, Global LFO 2, Step Seq, Chaos, then Drift, Velocity, Rel Velocity, Key, Random, Aftertouch, Mod Wheel, Pitch Bend, Expression.
- No chip for the macros (they are the Play strip's knobs) or for MPE Pressure and MPE Slide (D382).
- A chip is the kit's chip in its family's colour: the envelopes' for the four envelopes, the LFOs' for the LFOs, the step sequencer, Chaos and Drift, the lettering's for what the hands do.
- A source that moves nothing in the layer in view has the drawing's "off" look: its shape pale, its name pale, no coloured edge, no mark. `ModRoutings` says what a source moves.
- A click chooses a source, used or not; the chosen chip has the drawing's outline, and the modulator row shows it. The choice is view state, kept as the folds are.
- Dragging a chip onto a knob is WP09. Nothing here starts a drag.

What a chip draws (D386), from the source's settings and the live record.
- An envelope: its shape from its settings, with the time-to-width rule the Amp card's little screen has (`Screens.*`), and a mark where it is now, from its stage and level. With no note sounding the mark is gone.
- An LFO whose shape its settings fix (sine, triangle, both saws, square): one cycle of its wave, the mark at its phase.
- An LFO on a shape its settings do not fix (sample and hold, smooth random): a line at the value it has now. For the shape called steps, read what the engine does and draw the truth; if that is not plain, a line, and a gap.
- The step sequencer: its sixteen steps from the middle (a step goes from -1 to 1), the playing one in the lettering's ink.
- Everything else: a line at the value now, from the foot for a source that goes from 0 to 1, about a dashed middle for one that goes both ways. Take each source's range from the engine, not from the page.
- The mark and the lit step are in the lettering's ink, light on graphite and dark on silver, with a thin edge in the plate's colour.
- A chip's shape is redrawn when its settings change ("look again"); between that only its mark or line moves. A chip is never repainted whole for a moving mark.

The modulator row, as the approved page draws it for each kind.
- The chosen source's name and what it moves, its picture 340 wide, then every one of its settings in one line: the ones the window drawing shows first, a thin line, then the rest.
- The picture is the chip's picture large, by the same rules, with the same mark.
- "Times" is the envelope's real setting from the engine part.
- The step sequencer: sixteen bars to drag up and down, a click on a bar's top line makes that step slide, its settings beside them, as the page says.
- A source with nothing to set says so and lists what it moves.
- The row folds to its line from its arrow (`ViewState::modulatorRowFolded`); what a click on a source does while it is folded is drawn on the window page's "Compact and folded" line. If the page and the plan do not settle it, a gap.
- Knobs here are the kit's knobs, with the box, the menus and the names every card's knob has.

Live dots.
- A card's knob shows the drawing's live dot at the value the engine really uses (D382): after routings, Brightness, and for an effect's Mix after Space.
- When it shows, the user's pick (D387): only when that value differs from the knob's own, by more than a pixel of travel; equal, it is gone (over a dot on every knob that something can move, and over one on every knob).
- Compact bars and the very narrow effect cards' small knobs: nothing live in this part, unless the drawing shows it; a gap otherwise.
- A card's little screen that is drawn from its settings is drawn from the live values where the record has them, so a filter's curve moves with what moves its cutoff. Only if the frame budget holds with every slot filled; say what you measured.

The "Out" meter.
- It shows the main output's peak after the sum and the soft clip, left and right, tails of earlier sounds included, on the scale the picture prints.
- Its red cells are lit while the clip works (the engine's flag), and only then.
- The user's pick (D387): it rises at once and falls at a steady rate, with no held peak mark (over a peak mark, and over no smoothing). The rate: 20 dB in 1.7 seconds, the figure broadcast peak meters are said to use; the lead could not read the standard (IEC 60268-10) for free, so mark the number "GAP (WP08 question)" and keep it in one named constant.
- The layers' own peaks, where the picture draws them: the record's layer peaks, as they are.

Names for the MCP and the tests.
- `source.<name>` for each chip, `modrow.<setting>` for each knob of the row, `modrow.step.N`, `modrow.fold`, `meter.out`.
- `read_screen` says the chosen source, which sources the layer uses, and the meter's reading.

## First thing measured

- On Windows, before anything else is built: one frame with moving parts far apart (a mark on a chip, a dot on a knob at the other end, the meter), to see what a large repaint costs. Write the numbers into this file and build to them.

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin: the open lid with the strip and the row for an envelope, an LFO, the step sequencer and a source with nothing to set; the row folded; a chip of every kind with its mark at a set place. Read each and compare it with its page before reporting.
- Tests: the heights; every chip inside its section and no name cut; a chip's used and off look from a sound's routings; the chosen source and the row's knobs bound to that source's settings; a dragged step; the live dot's place from a made-up record, for a filter under Brightness and a Mix under Space; the meter's cells from a made-up record, red only with the clip's flag; every name inside its section.
- The frame times: at rest, with a note held on a sound with three LFOs, with every slot filled.
- The whole suite once at the end, both programs.

## Not in this part

- Dragging a source onto a knob, rings, targets that light up (WP09).
- The lid's live picture beyond its meter, the browser, the Arp and Chord box (WP10).
- Scopes of a source's sound: the record carries no audio (D382).
- The effects row's three sizes (`WP06-effects-row.md`).

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md` and `docs/design/INTERFACE_ARCHITECTURE.md` first.
- One optimised Debug build per change and only the tests the change touches. Nothing may put a window on the user's screen: the test program calls `coolsynth::diag::keepFailuresOffTheScreen()` first; never a loop that waits and kills; no app, no host, no screen control.
- Sections are opaque with one kept image, controls paint only what moves, rows and cards are pooled and never deleted inside their own click.
- Commit by path with a message file after each checked chunk, fetch, push; no heredocs; no branches. Docs and `TODO.md` item 42 in proportion.
- The report: what was built with paths and commits; the numbers measured; what could not be checked; the questions for the user, each with what it blocks.
