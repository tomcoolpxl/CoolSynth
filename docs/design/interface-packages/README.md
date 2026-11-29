# The interface packages

The new interface of D375, cut into packages that one agent can build and check on its own.
Read `docs/design/INTERFACE_ARCHITECTURE.md` before any package; it holds the rules every package follows.
The order, and what depends on what, is in `docs/design/INTERFACE_PLAN.md`.

## Rules for whoever builds a package

Read first, every time.
- `GEMINI.md`, the project's rules. They win over anything here.
- The package's own file, to its end.
- `docs/design/INTERFACE_ARCHITECTURE.md`.

Build only what the package names.
- Nothing extra, no tidying of code beside it, no new option that was not asked for.
- If a simpler way exists, say so in the report; do not take it silently.

Never decide a look, a name a player sees, a layout or a behaviour that the package does not fix.
- Leave a marked gap, finish the rest, and list it under "Questions for the user" in the report.
- This holds for colours, wording, sizes, the order of things on screen and what a click does.
- The user decides these, from a pick list with the options researched. The lead session asks, not the builder.

The approved drawings are the measure.
- `docs/design/mockups/coolsynth-styles.html`, look 5: the etched panel, as approved. Change nothing of it.
- `docs/design/mockups/coolsynth-etched-colour.html`: where colour goes, and the silver theme.
- `docs/design/mockups/coolsynth-etched-arcs.html`, the row marked as the user's pick: a knob's value band.
- `docs/design/mockups/coolsynth-etched-window.html`: the whole window in the look, in seven states and two themes, with the shadows set to "Crisp". This is the measure for sizes, shadows and everything the slice does not show.
- `docs/design/mockups/coolsynth-etched-glass.html`, "reading A": the live picture's printed glass.
- `docs/design/mockups/coolsynth-two-faces.html`: how things behave when clicked and dragged. Its clean dark look is not the look.
- Where a package needs something no drawing shows, that is a gap, not a licence.

Checks.
- One optimised Debug build per change, and only the tests the change touches (`COOLSYNTH_TEST_ONLY=<part of a test's name>`).
- A picture the package asks for is written beside the test program; read it and compare it with the drawing before reporting.
- A check that fails is reported with its output, never worked around.

The Mac waits until this version is finished (D376).
- No package builds or checks on the Mac. Keep the code portable all the same: nothing Windows-only without a plain path beside it.

Git.
- Commit on `main` and push after each checked chunk; no branches. The user wants regular commits: small checked chunks, not one at the end.
- Other sessions work in this checkout: read each file's whole diff before staging, and stage only your own lines.
- An engine change is committed and pushed in the submodule first, then the pointer here.
- No heredocs: write commit messages to a file and pass it with `-F`.

Writing.
- Text a player sees uses plain words.
- Docs: short paragraphs of one line, bullets with sub-bullets, no tables, no numbered steps, no bold lead-ins.
- Update `TODO.md` item 42 before and after the package, and `docs/architecture.md` when the engine changes.

The report at the end of a package.
- What was built, with file paths.
- What was checked and how, with the numbers measured.
- What was left out or could not be checked, plainly.
- Questions for the user, each with what it blocks.

## The packages

- `WP01-kit-and-skin.md`: the fonts, the caches, the skin and the drawing of every primitive. Built and checked (commits a869dcc, 73c7d6a).
- `WP02-live-tap.md`: the engine's live tap and the processor's live state. Built and checked (engine 371fba1, here 4357b60).
- `WP03-models.md`: the two epochs, the routings as a model, a slot's type set from outside. Built and checked (commit 3b9ed89).
- `WP04-shell.md`: the new panel in the old one's place, with the Play strip. Built and checked (commits bf6a312, d32d0b3, 75d9a7d).
- Sizes read off a drawing are measured with one CSS pixel on one device pixel (a headless browser at scale 1, or the page zoomed to 1 / devicePixelRatio and the numbers divided by that zoom), after `document.fonts.ready`. On a scaled screen a browser draws 1 pixel lines thinner and every height comes out short; WP03's first heights were wrong that way.
- `WP05-lid-and-matrix.md`: the lid opens, the three tabs, the Matrix as a list and as a grid. Built (commits 7d394d4 to 9fcdb8b) and checked in the app (b226ab3), in Live and in FL. In Bitwig, with the CLAP, the panel loads and the keys fold; the lid is not tried yet.
- `WP06-rack.md`: the layer tabs' cards. Built by an agent (commits af6e814 to f4c2471) and checked from its pictures and tests; not tried in the app or a host yet. `WP06-main-knobs.md` is the proposal of each card's four main knobs, which the user is correcting.
- `WP06-effects-row.md`: a crowded effects row, the user's own design (D382, D384): an effect's card in three sizes, the row stepping the card touched longest ago down, a pin. Built by an agent and checked from its pictures and tests; not tried in the app or a host.
- `WP07-eight-macros.md`: one set of 8 macros for the sound, and the sound's own arp and chord (D380). Built by an agent (engine 6af32b4) and checked from its picture and tests (D382); not tried in the app or a host. It changed the shared engine and the saved format.
- `WP08-engine-parts.md`: what the engine must report and hold for the live parts (D382): the output's peak after the sum and clip, effects' values after Space, "Times" for each envelope. Built by an agent (engine 4004c59) and checked from its tests; not tried in the app or a host. It changed the shared engine and the saved format once more (19 and 18).
- `WP08-live-parts.md`: the panel's live parts (D382, D386): the source strip in two lines with chips that draw what a source really does, the modulator row, live dots on the cards' knobs, the "Out" meter. Built by an agent and checked from its pictures and tests; not tried in the app or a host.
- Packages 09 to 13 are outlined in `docs/design/INTERFACE_PLAN.md` and get their own file when they are reached.

Packages share `CMakeLists.txt`, the one test program and the build folder.
Run them one after another, or give each its own clone of the repository.
