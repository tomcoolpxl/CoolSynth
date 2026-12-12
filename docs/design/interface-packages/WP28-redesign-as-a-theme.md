# WP28: the redesign as a theme, checked against the code

The user: "I also want to do a redesign that is a theme ... check out what's possible and how to implement this."
The material is another session's design project, extracted untracked at `docs/design/mockups/simplified-layout/` (six artboards and a clickable prototype); that session worked from screenshots and never saw the code.
Later the user added, on a friend's proposal: "macro redesign: I want this". The designer then updated the project with pinned parameters in place of macros, and the user decided: each of the eight performance knobs is a pin (one setting) or a macro (several, as today).
Nothing built or run; the code read at `584af6e` (0.9.7 bundle 8) with the 0.9.7 builder's uncommitted edits, the engine at its pointer.

The page: http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-redesign-picks.html (the mock-up server, port 47650), `?part=1` to `?part=16` for one part.
One picture per part, 1300 wide: `docs/design/mockups/coolsynth-redesign-part1.png` to `-part16.png`.
Stills of every artboard and of the prototype's states: `docs/design/mockups/coolsynth-redesign-*.png` (list under "The stills").

## The verdict

Everything the prototype draws can be built on today's model; nothing in it changes the host's parameter IDs, and only the pins add to the saved format (one key per pinned knob).
- "Slot position doesn't matter" is true for the sources' mix and for empty slots, and false in five places in the engine (Combine, G3's shake, P1's fixed connections, Live grain, effect order); so packing must be a matter of drawing, and a drag must be today's Swap.
- The level bars need a small engine addition (a peak per stage per block); a scope of the newest voice needs a new per-voice tap, a scope of the chosen stage with all voices needs nothing new.
- A "theme" in today's code is a palette only; the prototype is a new panel. Building it as a second, selectable panel would double every later feature; building it as the panel, in stages, would not.

What it costs: about six UI releases, one of them with small engine work, and no sound work: the factory macros stay as they are.
What I would do first: "Only what is used" on today's look, one release with no engine and no format change: empty slots, unused modulator chips and duplicate "+" tiles go, one "+" per row stays. It answers the complaint ("the panel shows everything that could exist") before any new look exists.
Nothing decided for 0.9.7, 0.9.8 or 0.9.9 needs to wait or be dropped; WP25's four held points can be asked now.

## The design project's update

The zip was exported before the designer's last change. The current version was read once from the shared design project (its version `1797035786-df6c`) and the changed file written to `docs/design/mockups/simplified-layout-2/` (untracked, as the first folder), its head pointing at the first folder's `_runtime` scripts.
It renders at http://localhost:47650/CoolSynth/docs/design/mockups/simplified-layout-2/Prototype.dc.html (checked: every state below clicked and shot).
- Changed: `Prototype.dc.html` only, 719 lines to 841.
- The same in content: Main, Fresh, Ice, IceClosed, IceClosedCompact and the empty Artboard; each differs from the zip's copy only in its head (the project loads one `./support.js`, the zip three `_runtime` scripts: 101 bytes). `canvas.json` lists the same seven boards in the editor's own format instead of the export's.
- The designer's note with it: pinned parameters in place of macros, because a macro is always several settings at once; a right-click on a setting assigns it with a little menu; still basic in look; the pinned strip looks very chaotic; for later.

What changed in the prototype, exactly:
- The macro strip (eight knobs, "Glow, Thick, Swell, Breathe" twice, all at 0 %) is gone. In its place a strip "Pinned" with eight numbered places.
  - A filled place: a 48 px knob in its section's colour with its number, the setting's name, its value, a dark tag with the place ("A · Ladder") in the section's colour, and × to unpin. A click on the knob opens the lid on that card.
  - An empty place: a 40 px dashed box with its number and "+". A click on it opens the lid and waits for a knob, every knob ringed, the hint line saying "Click a knob to pin it to slot 4." with Cancel.
  - The sound starts with four pins: 1 A Ladder Cutoff, 2 A VA 1 Detune, 3 A Lo-Fi Mix, 5 B Ladder Cutoff; 4, 6, 7 and 8 empty.
  - The button reads "Pinned (4)" or "Hide pinned"; the strip shows with the lid closed and hides with it open, each remembered on its own.
- Every knob on the cards, on the Amp and Notes cards and on the modulator's panel is now a button. A click or a right-click opens a centred box, "Pin A · Ladder · Resonance", listing the eight places by what they hold, each with "Pin here", "Replace" or "Pinned here", the first empty one lit; Unpin when the setting is pinned; Cancel.
- A pinned setting's own knob carries its place's number as a badge.
- The Always knobs, the faders, the Arp and Chord knobs, the tab row's read-outs and the Matrix's amounts cannot be pinned.
- A pin follows its module, not the place: modules got fixed ids; removing a module drops its pins and leaves their places empty; a setting pinned again moves from its old place; pinning marks the sound "(edited)"; Revert restores the pins.
- The hint line's resting text adds "Click a knob to pin it."
- Nothing else changed: the chain, the scope, Always and the faders, the tabs, the lanes and their menus, the Matrix, the modulators, the Arp and Chord lanes and the keys are as in the zip.

What it touches here: the macro section, now "Pinned parameters and macros"; Parts 8 to 16 (the macro parts asked again, as the user decided the first fork); the prototype's stills, all shot again from the new file, with four new ones; the strip's height (86 px with the pins, 95 with the macros). The rest of the paper stands.

## What a "theme" can be in this code

Today a look is a palette.
- `kit::Palette` (`src/ui/kit/Skin.h:15-69`) holds about 90 colours and a few alphas; `graphite()` and `silver()` fill it (`Skin.cpp:56-190`), and the parts that are the same in both are set once (`windowParts`, `Skin.cpp:19-47`).
- The choice is an integer, `SynthAudioProcessor::panelTheme()` (`SynthAudioProcessor.h:503`), read in `Board.cpp:35` and `:825`, offered in Preferences as `{ "Graphite", "Silver" }` (`Prefs.cpp:124`).
- The drawing is shared: one function per part in `src/ui/kit/Draw.h` (plate, tag, lamp, screen, knob still and moving, bar, chip, cap, well, lens, pin), all taking the `Skin`.
- Measures are not in the look: the card is 292 by 114 (`Skin.h:80-85`), knobs are 58 on the macro strip and 44 elsewhere (`Knob.h:50`), the heights are in `ViewState.h:27-51`.
- About 280 drawing calls sit in the panel's own parts beside the kit (Matrix 58, Rack 45, Sources 38, PlayStrip 35, Browser 26, KeysRow 20, Menu 16).
- Capitals are made at drawing time in 124 places (`toUpperCase()` in `src/plugin/panel` and `src/ui`), so sentence case is a change in 124 places, not one switch.

Model and view are well apart, which is what makes a new panel possible at all.
- `src/interface/InterfaceModel.h` holds the logic without drawing, used alike by the panel, the MiniLab and the MCP server (`InterfaceModel.h:15-20`): slots, codes, type changes, the controller's card and pages, faders with pickup, the sound list, the MiniLab's screen, `idleReason`.
- `ViewState.h` holds only what is open or folded, and the window's height.
- The MiniLab driver never reads the view; it calls the model (`MiniLab3Driver.cpp:335-366`), which reads the lid and the tab only.
- `src/plugin/panel/` draws and owns the components: Rack 5,679 lines, PlayStrip 2,100, Sources 1,760, Board 1,103, Matrix 3,105, Browser 2,841.

The four meanings, with what each takes:
- A third colour look on today's panel.
  - A third `Palette` function, a third entry in Preferences, the contrast checks.
  - Part of one release; nothing else moves.
  - Answers nothing of the complaint: every slot, chip and macro stays in view.
- A look that also swaps the drawing of knobs, plates and type.
  - A style in the `Skin` and a second branch in each `Draw.cpp` function (547 lines), the 280 direct calls restyled, the 124 capitals made conditional; the measures stay.
  - One to two releases; every panel picture and alignment test twice from then on (`PanelAlignmentTests`, the PanelSnapshot pictures already come in two looks).
  - Answers nothing of the complaint either.
- A second panel layout beside today's, on the same model.
  - The model, the MiniLab, the MCP tools, the controllers, the Knob, the menus, the hint line, the knob's box, the browser and Save sound are reused.
  - New: the board, the rack, the source tiles, the top strip, the lid-closed face, the focus order (`Focus.cpp`), the screen-reader tree (`AccessTree.cpp`), the MCP part names of the new parts.
  - Six to eight releases; then every later panel feature is built, drawn, named for the MCP and tested twice, for as long as both exist.
- The new layout replacing today's, in stages.
  - The same new parts as above, built as the panel; each stage leaves one panel that works.
  - About six releases (order below); no doubled upkeep.

Settled where one answer is sensible: the looks stay palettes in every meaning, so Graphite and Silver or their successors (Part 2) cost a palette each once the drawing is new.

## Each element of the prototype against the engine and the code

### Slot position and packing

What the engine does (`external/coolsynth-engine`):
- Per layer: G1 to G3 sources, P1 to P3 filters and shapers, I1 to I6 inserts; F1 to F6 master effects for the sound (`Voice.h:131-132`, `Inserts.h:40,44`, `SoundUnit.h:36-41`).
- The sources are summed, each with its own level and pan (`Voice.cpp:859-875`).
- P1, P2, P3 run in series in slot order on the mix (`Voice.cpp:896-915`); no serial, parallel or split switch.
- An empty processor or effect slot passes the sound untouched (`OffModules.h:34-46`, `Inserts.h:32`): a gap changes nothing there.
- Effects run in series: I1 to I6 per layer (`SoundUnit.cpp:573-606`), then F1 to F6 on the wet bus (`SoundUnit.cpp:691-724`).

Where position matters all the same:
- Combine (Sync, Ring, FM, AM, Live) on G2 and G3 reads the slot directly above (`Voice.cpp:855`, `Module.h:72-74`); G1's is off.
  - An empty slot above hands on an empty link; Sync and FM then do nothing, but Ring scales the slot by (1 − amount) and AM by (1 − 0.5 amount) (`VaGenerator.h:195-198`, `:316-329`): an empty G2 under a G3 on Ring makes G3 quieter.
- G3's signal shakes every processor that uses it, the Ladder's "shake" (`Voice.cpp:907`, `LadderProcessor.h:143`).
- The fixed Env 2 and Velocity connections land on P1's first setting (`Voice.cpp:746-747`, `ModRoutings.cpp:326-328`).
- The first Grain set to Live records the source before it (`Voice.cpp:689-693`).
- The effects' order is heard.

What a slot is outside the engine:
- Every setting's ID is its place: `pA.g1.type`, `pA.p2.p1`, `f1.p3` (`SlotParameters.h:12-19`); 474 of the 1,475 host parameters carry a place (`tests/data/host-parameters-0.9.5.txt`).
- Host names are made from the ID, as "A P2 Cutoff" (`SlotParameters.cpp:77-102`).
- Modulation routings store their target as a number that encodes the place (`ModMatrix.h:52-93`, `EffectRoutes.h:28-44`).
- MIDI learn stores the parameter ID, per computer (`ControllerMap.h:68-81`).
- The MCP addresses slots as `pA.g1` and `card.A.G1` (`CoolSynthTools.cpp:224-237`, `Rack.h:97`).
- Compact, size and pin are kept by code, "A.G1" (`ViewState.h:60`, `:74-76`).

So:
- Packing left is possible as drawing only: no saved sound, ID, routing or learned control changes.
- Dragging to reorder is possible as today's Swap: `clip::swap` moves types, settings, files and routings, keeps Combine with the place, drops the fixed P1 connections when needed, one undo step (`SlotClipboard.cpp:650-715`). A DAW lane and a learned control stay on the place, so after a drag they move the other module; that must be said on the hint line.
- Moving modules independent of slots is not possible without new IDs, which the rule "IDs never move" forbids.
- With packing, a gap must not hide a Combine that reads it: settled, "+" fills the first empty slot, so gaps arise only when a module is removed; a Combine with an empty slot above is drawn idle with its reason (WP26's rule, `InterfaceModel::idleReason`).
- An engine change would make it cleaner: Ring and AM with an empty link act as Off. It changes the sound of a saved sound with that combination (none checked); left to the engine's owner, parked as a question for the sound track.

### Per-stage level bars

What the engine reports today (`LiveTap.h`, `LiveTrace.h`, `Part.cpp:563-581`):
- One live record per block, through a seqlock, read by the board at 30 Hz (`LiveTap.h:109-157`, `Board.cpp:333-345`).
- 32 traces: 13 per layer (G1 to G3, P1 to P3, Amp, I1 to I6) and 6 master; each 128 points of about two cycles, scaled to its own peak, all voices summed, after the slot's level and the voice's amp.
- Levels: each trace's own peak over its window; each layer's peak after its inserts (before its level and pan, `SoundUnit.cpp:628-639`); the sound's peak before the soft clip (`SoundUnit.cpp:798-813`); the output's peak after it (`EngineV3.cpp:712-723`).

A peak in dB per stage per block is possible with a small change: a max-abs on the buses that already exist, 4 to 8 bytes a stage in the record; estimated at a few hundred nanoseconds to 2 µs a block (filling the whole record measured 20.4 µs, `DECISIONS_LOG.md:9129`).
- The G and P buses are sampled without a filter, so a peak there can miss values between samples.
- The meters need WP23's hold between frames, as the OUT meter got (`LiveState.h:38-45`).

Where clipping can happen:
- The path is float throughout; nothing clips inside the chain (`EngineV3.cpp:691-708`).
- Saturation by design: the Ladder's input, the SVF's drive, the shapers, the Drive effect, the Delay's and the Pitch insert's feedback.
- The only output stage is a DC blocker and a soft clip, linear to 0.8 (−1.94 dBFS), then a tanh knee (`EngineV3.h:188-196`); the OUT meter's red means past that knee (`LiveState.h:33-34`).
- So, settled: red only on the output's meter; amber from −6 dB on a stage means "driving what follows hard", and the hint line names what follows and whether it saturates (a Ladder, a shaper, Drive) or not (a Delay, which only passes it on).

The four faders' meters:
- Layer A and B: today's per-layer peak is taken before the layer's level, so it would not follow its own fader; a post-fader peak is a small addition.
- Effects: the wet bus after F6 has no peak today; a small addition.
- Volume: the output meter exists (`LiveState::holdOutput`).

### One scope of the newest voice at a chosen stage

- Today there is no per-voice audio tap and no tap at a chosen stage; only knob values, envelopes and LFOs come from the newest voice (`Part.cpp:224-238`).
- The glass is all voices summed, framed on the lowest note, triggered at a rising zero crossing.
- Possible as is: one scope showing the chosen stage's existing trace (all voices of that stage) or the output.
- Possible with an engine change: the newest voice at a chosen stage, synced to its pitch; a stage index sent to the audio thread, one voice's samples copied at that stage, framed on that voice's period. Medium size; the engine is shared with the other products, so its owner reviews it.

### Module names in place of slot codes

Where the codes are made:
- `Spot::code` (`SlotClipboard.cpp:340-355`), the model's codes (`InterfaceModel.cpp:801-839`), `cardWhere` (`:2103-2116`), the MiniLab's screen (`:2679`, `:2714-2728`), `ViewState::rowCards` (`ViewState.h:90-107`), `ModRoutings` names ("A · G1 VA · Detune", `ModRoutings.cpp:60-62`), host names (`SlotParameters.cpp:77-102`, `:414-416`), the Matrix's choice names ("G1 Param 3", `PartParameters.cpp:412-470`), the browser's lines (`Browser.cpp:918`, `:1515`, `:1526`), the MCP's names and descriptions (`CoolSynthTools.cpp:172-174`, `:692`, `:767`), the glass (`PlayStrip.cpp:1507`).
- Counts of whole-word codes: about 315 in 38 source files, about 1,310 in 38 test files, about 1,825 in 210 docs (some false positives, as the fader badges F1 to F4).
- CLAP remote pages are named "A · P2 Ladder" and their IDs hash the name (`RemoteControlPages.cpp:25`): a rename moves Bitwig's place on the page list.

Possible with a change, in the drawing and the model's words only.
- Settled: the MCP keeps its addresses by place (`card.A.P2`): they are addresses, not words on the screen, and some 1,300 test lines use them; `read_screen` adds the shown name beside each.
- Settled: a name is the type's, with a number when a row holds two of a type ("VA 1", "VA 2"), as drawn; the prototype renumbers when one is removed ("VA 2" becomes "VA"), which is harmless on the panel and a reason against renaming DAW lanes (Part 5).

### Modulators, menus, layers and macros

- Modulator tiles only when used: possible with a change. "In use" exists (`SourceStrip::used`, `Sources.cpp:836-848`, `ModRoutings::movers`); the strip shows 19 chips today (`Sources.h:17-21`). Env 1 stays (it drives the amp); a chip whose last routing is removed stays until the next load (a set kept in the view).
- "+ Add modulator" with the four groups: possible with a change; the groups exist in "Modulate with ›" (`PanelEditor.cpp:686-735`).
- "Modulate with…" on a knob's right-click: exists.
- The "+" menus per row: exist as the type lists of an empty slot; the prototype's effect menu lists 5 of the 14 effects, the builder lists all.
- An empty row as one thin line, an empty layer as one button: possible with a change; `ViewState` already knows which slots are filled.
- The eight knobs' strip hidden by default: possible as drawn; Part 16 asks when. The MiniLab's knobs and a DAW's first eight parameters do not depend on what the panel shows (`InterfaceModel.cpp:2058-2062`, `host-parameters-0.9.5.txt` lines 1-8).
- The four faders with meters: all four parameters exist, `volumeA`, `volumeB`, `volumeFx`, `volumeMaster` with `masterBoost` (`ParameterIDs.h:120-127`); today they are knobs on the Always strip (`PlayStrip.cpp:1107-1113`). Possible with a change; the meters as above.
- Glide, Brightness and Space stay knobs: as today.
- The right-hand column (Amp, Voices, master effects): possible with a change; the Amp and Notes cards exist, the master effects are a row today.
- The master effects drawn as chips without knobs: settled, they stay cards with knobs; the prototype only draws their names.
- The collapsing Arp and Chord lanes: possible with a change; the Arp box exists (`ArpBox.cpp`).
- The two-column sound list: possible with a change; today 5 rows of 28 in 195 (`SoundList.h:42-43`), the compact drawing shows 6.
- The cards' little screens shown only with two modules or fewer in a row: settled against it, the screens stay on every card: 0.9.7 and 0.9.8 make them true and draggable (D484, D486), and a reading drawing that comes and goes would undo that.
- The modulator row's large picture drawn at 280 by 60: settled, it stays 340 by 92, the size WP25's envelope drag is measured for.

### The window

- Today: 1280 wide, 614 high with the lid closed (546 with the keys folded), 1082 with it open (`ViewState.h:27-51`); the corner scales it continuously from 0.5 (`PanelEditor.cpp:212-238`); 0.9.9 adds a WINDOW SIZE row from 75 to 200 % (D483).
- The prototype at 1280 wide: 423 high with the lid closed (509 with the pinned strip), 848 with it open (934 with it), keys included; the artboards 510 (compact) and 560 (lid closed).
- So the open panel is about 230 px shorter than today's, the closed one about 190 shorter; at 75 % the open one is 636 high.
- The prototype's lettering is 10 to 11 px at 100 %, today's 9 to 9.5: about the same at 75 % (7.5 px), which WP22 already judged small.

### Readability of the Fusion-style scheme (Ice)

Measured from the files' own colours (WCAG 2 ratio, `contrastRatio` in `Skin.cpp:50-54`; 4.5 to 1 for small text, 3 to 1 for signs).
All text passes: dark slate on the faceplate 10.1, on a lane 8.9, on a card 11.5; the grey labels 5.3 on a lane; the off value 4.9; the chip names in their section colours on the dark wells 5.1 (sources' pink) to 16.3; the section tabs' lettering 5.6 to 11.5.
Where it fails:
- A level bar's amber against its normal grey fill is 1.22 to 1: "driving hard" rests on hue alone (and on length); the peak tick against the fill is 2.24.
- The power dot: on is a filled dot in the section colour, off an empty ring; the fill against the card is 2.65 (sources), 1.85 (filters), 1.51 (effects): on and off differ too little in the effects.
- The chosen chip's edge against its lane: 1.18 (effects) to 2.07 (sources); it reads only against the dark chip inside it.
- The arcs against the card: 1.20 (Amp's white) to 2.65 (sources); against their own dark track they pass (3.6 to 11.4), so a value reads, but an arc at its end looks cut.
- The unchosen tab against the faceplate 1.14, a card against its lane 1.28, a lane against the faceplate 1.13: the "tinted lanes" are seen by their shadows only.
- The fader's thumb against its lane 1.47 (its edge #4a5a65 carries it).
Fresh, measured the same way: the off lettering 3.37 fails; the arcs' dark track against the card 1.30; the rest passes.
These go to the look's release (R5 below) as repairs: a darker amber or a second sign (the bar's end notched) for "hard", the peak tick dark on light, on and off as filled against hollow with a dark ring, the chosen chip with a dark outer ring as the prototype's modulator tiles have.

## What the prototype leaves out

Every part of today's panel (`docs/interface-v3.md`), marked kept, changed, gone or not drawn.
- The top bar: COOLSYNTH, ‹ ›, the sound's name, the room line, ARP, the tempo, voices and CPU, PANIC, PREFS kept; REVERT changed (always shown, today only while edited); SAVE gone; TAP, Undo and Redo, the browser behind the name, the CPU's click not drawn.
- The glass: changed to the chain and one scope; MISSING and NO AUDIO, the master effects' line after both layers, a click opening the lid not drawn.
- The OUT meter: changed to the Volume fader's single meter; the two columns, the clip cells and the 1.5 s hold not drawn.
- Macros: changed to pins only, behind "Pinned (4)" with the lid open; macros beside pins, FREE, the drag dots, Rename, their colours not drawn.
- Always: kept, changed (four faders); the 0 dB mark and the +12 dB boost not drawn.
- The sound list: kept, changed (two columns in the compact drawing); its menu (load into a layer, rename, delete, show in folder), the Undo and Clear layer rows, the lit row's layers (A, B, AB) not drawn.
- The Arp and Chord box: kept as lanes; LATCH, LEARN, "Sets both layers" kept; "10 more" drawn as words only; a layer's own arp, the pattern drawing (0.9.8) not drawn.
- The tabs: kept; SOLO and MUTED, the tab's menu (copy, swap, double, octave, solo, clear, paste) not drawn; BALANCE, DETUNE and SPREAD changed to read-outs (today bars that turn).
- Cards: kept, changed (names, a power dot, × to remove); the slot tag gone; compact cards, the type list on the name, "N more" unfolding, the slot menu (change type, copy, paste, swap, reset, clear), the sample's name and Missing, NORMALIZE not drawn.
- The effects row's whole, narrow and very narrow cards, pins and shrinking: gone; the prototype shows fewer knobs per card instead.
- The source strip: changed to tiles in use and a "+" menu; dragging a tile onto a knob is said but not drawn.
- The modulator row: kept; envelopes' further settings (Times, Delay, Hold, the curves, Loop), the step sequencer's 16 steps, its menu and folding not drawn.
- Knobs: kept in look only; turning, the modulation rings, "+N", the moving arc and dot, the padlock, the value arcs' switch not drawn.
- The knob's box, drag to modulate and its lit rings, the Matrix's grid, its layer groups, Scaled by, fixed connections and bypass: not drawn (the Matrix is drawn as a plain list).
- The browser with Samples, Save sound, Preferences, the controller setup and guided setup, the controller badges, the MIDI learn mark: not drawn.
- The hint line: kept; its notices, the computer keys' KEYS, OCTAVE, VELOCITY and HOLD not drawn.
- The keys: kept; PITCH and MOD, the computer keys' letters, the keyboard's range line, WP25's zone lines not drawn.
- "8 more" and the other "N more": drawn as words only.
Settled: whatever is not drawn is kept as today and drawn in the new look by its release; nothing of it is removed by the redesign, the prototype simply did not reach it. SAVE goes back in the top bar (today's place).

## Named in the other discussion and not settled there

- Arp in three places (the top bar's ARP, the Arp lane, the Notes card's arp knobs): the top bar's is a switch, the lane the sound's arp, the Notes card's a layer's own arp; all three are different controls and stay, the Notes card's words say whose arp it is (as today, "Sound's arp, both layers").
- Glide in two (Always and the Notes card): the Always Glide is the layer in view's (WP27 finding 5); it stays, its hint names the layer.
- Five level stages (a source's Level, the Amp's Level, the layer's mix level, the layer fader, Volume): all five are real and different; the chain's bars show where each acts.
- Drive as a filter-slot type and as an effect: different places in the chain (per voice before the Amp, or after); D489 names the effect Distortion and the rest Drive, which settles the words.
- Two sound browsers (the list and the browser): the list plays, the browser searches and holds the samples; both stay.
- The words Lid, Rooms, Always, Made with: kept; they are the panel's and the docs' words since 0.9.0. The other session's Vital comparison is not carried over.

## Pinned parameters and macros

The user's decision, on the friend's proposal and the designer's update: each of the eight performance knobs is either a pin or a macro.
- A pin holds one setting, set by right-click "Pin to knob N", and shows that setting's own name and value.
- A macro holds several settings, as today.
- The eight stay the first eight host parameters and the MiniLab's eight knobs.
- Saved sounds and factory sounds keep their macros untouched.
- Not taken: pins only, with no macros; a second strip of pins beside the macros.
So the earlier fork "how a macro moves its one destination" and its neighbours are gone; what remains is how a pin works. Parts 8 to 16 ask it.

What a macro is today, which a pin sits beside:
- `macro1` to `macro8`, sound-wide, 0 to 1, default 0, shown in percent (`PartParameters.cpp:551-587`); smoothed 10 ms in the engine (`Part.cpp:612`, `:636-641`).
- A modulation source: each routing is a matrix row (`pX.modN`, 24 a layer) or an effect route (`pX.fxN`, 8 a layer) with source, destination, amount (−1 to +1), Scaled by and curve (`PartParameters.cpp:212-249`); the row adds curve(macro) × amount to the knob's own value and clamps (`ModMatrix.h:12-19`, `:222`).
- Not every setting takes a row: `ModRoutings::rowKindFor` is false where "none reaches it" (`ModRoutings.h:60-61`).
- The name is the sound's own, `soundMacroNames`, saved with the sound and in the bank's `macros = names=...` line (`SynthAudioProcessor.cpp:2860-2876`, `BankFile.cpp:650-664`); Rename up to 12 characters (`PanelEditor.cpp:867-894`).
- The host's first eight parameters are the macros' proxies, `MacroParameter`, named "1 Warmth" or "Macro 1" through `setSoundName` and `followMacroNames` (`PartParameters.cpp:568-587`, `PartParameters.h:122-134`); the CLAP's Macros page comes first.
- The MiniLab: knobs 1 to 8 hold the macros with the lid closed; a free macro 5 to 8 hands its knob to Glide, Brightness, Space or Volume (D467, `InterfaceModel::macroHandedTo`, `InterfaceModel.cpp:2045-2053`), free meaning no name and no row reading it (`macroIsFree`, `:2031-2043`).
- MIDI learn already turns one setting from a hardware knob over its whole range, a list setting step by step (`moveSettingFromController`, `InterfaceModel.cpp:1606-1628`); a pin is that, per sound and on the eight knobs.

The factory sounds' macros (209 sounds, 1,672 places; a script that mirrors `BankFile.cpp`'s parser, the same setting in both layers counted once):
- 661 move nothing.
- 574 move one setting and scale nothing.
- 155 move two settings, 41 three to six.
- 148 only scale another routing (Scaled by), 93 move a setting and also scale one.
- So 1,011 macros are in use, 289 of them doing more than one thing (two or more settings, or a setting and a scaling).
- Of the 574 one-setting macros, 4 move it at full depth (±1); 479 move it by less than half its range around the sound's own value. A factory macro is almost never a pin in disguise, which is why keeping them untouched costs nothing and turning them into pins would change the sounds.
- Knobs 5 to 8: 612 of their 836 places move nothing directly; knobs 1 to 4 are mostly used (the earlier count, 809 with no direct row, is the 661 plus the 148 that only scale).

What a pin takes, if it is the setting itself, both ways (Part 8 A):
- Saved per sound, per knob: the setting's parameter ID (as `a.p2.p1`) and, for a slot's setting, the slot's type when pinned; a new key in the bank's macros line (`macros = pin3=a.p2.p1`) and a new attribute beside the names in the sound's state.
  - Today's bank parser rejects an unknown key in that line ("'macros' has no setting", `BankFile.cpp:666-672`), so a sound with pins read by 0.9.7 reports an error for that line; whether it then loads without the pins is not checked (below).
- The engine: unchanged. The pinned knob writes the setting as the mouse does; the setting's own smoothing applies; no routing, no matrix row used.
- The proxy `macroN` mirrors the setting's normalised value both ways: turning knob N sets the setting, turning the setting (mouse, MiniLab, its own DAW lane, MIDI learn) sets knob N; a guard keeps the two from calling each other in a loop.
  - The proxy's 0 to 1 is the setting's own normalised value, so a DAW lane drawn on knob N has the setting's own curve (a cutoff lane is exponential in Hz as the cutoff's own is).
  - Its text is the setting's ("1.69 kHz"), its host name "1 Cutoff" through the existing `setSoundName` path; a rename (as today's Rename) overrides the name, as Ableton's and Bitwig's do.
  - On loading a sound, knob N takes the setting's saved value, not a saved macro value.
- A list setting (Mode, Wave, Unison) steps over the knob's turn, as a learned knob does.
- One setting, one knob: pinning a setting already pinned moves it (as the prototype does). The same setting in both layers is two settings, so it is a macro.
- Any host parameter can be pinned but the eight knobs themselves; the prototype leaves out the Always knobs, the faders and the Arp's, which Part 14 needs.
- The slot swap (`clip::swap`) carries a slot's pins with it, as it carries the slot's routings today (`SlotClipboard.cpp:694-715`, "each slot's modulations follow it"); a slot's copy does not take the pin.
- Pinning, unpinning and replacing are one undo step each and mark the sound edited.
- The MiniLab: a pinned knob turns the setting through the learned knob's path above; its screen shows the setting as the open card's knobs do today ("A · Ladder" and "Cutoff 1.69 kHz"; under Part 5 A the place's name). The badges (D467 B) mark the setting's own knob with the controller's number while the lid is closed.
- The MCP: `read_screen` lists each of the eight as a pin with its target's ID, name and value, or as a macro with its name and its rows; `control` on knob N moves the setting.
- Unpin: × on the strip's knob, "Unpin from knob 3" in the setting's own right-click menu, or Unpin in the menu of knob 3; the knob becomes free (and shows its default, Part 14 A).

What the alternative takes (Part 8 B, a routing at full depth):
- A row macroN → setting at +1, the setting's own value handed to the macro and its base set to its minimum.
- Only settings a row reaches (not Mode, Wave or the other list settings, as far as `rowKindFor` says); whether +1 spans the whole range differs per destination (a cutoff row is in octaves) and is not checked for each.
- Not both ways: the card's knob then sits at its minimum with a full ring, and turning it moves the base, not the pin; a row of the 24 is used per pin.

Why the designer's strip looks chaotic, measured on the new prototype's stills (`coolsynth-redesign-prototype-closed-pinned.png`, `-open-pinned.png`, `-pin-unpinned-removed.png`):
- Widths: a pin is up to 200 px wide and an empty place 40 px, so knobs do not stand where their number is; removing pin 2 moves knobs 3 and 5 about 155 px left, while the MiniLab's knobs never move.
- Unpin marks: each × sits at the end of a pin's 200 px, at a different distance from its knob.
- Words: the setting's name alone ("Cutoff" twice) needs the coloured tag to tell A's from B's; three or four tag colours side by side in dark wells.
- Units: kHz, ct and % side by side; that is right (every reference shows a pinned setting's own unit) and is not the chaos.
- Sizes: the 48 px knob beside the cards' 32 px, the number on a black badge at the knob's corner and in the empty boxes.
- No grouping: free places sit between pins, with no "free" look of their own.
- With macros beside pins (not drawn by the designer) a macro would need its own second line ("3 settings") at the same width.
- So Part 10 A: eight equal columns at fixed places, the knob, one name line, the value in the setting's own unit, a grey second line for the place ("A Ladder") or "Macro · 3 settings", free knobs as a quiet "+" at the same width.

How others show such a strip:
- Bitwig's Remote Controls, the closest: eight a page (nine on request), each one parameter, assigned by clicking the slot's icon and then the parameter; its name is the parameter's until renamed (a double-click); a knob, button or list by the parameter's kind (https://www.bitwig.com/userguide/latest/midi_controllers). A per-slot range is not mentioned there.
- Ableton Live's rack macros: "By default, the Macro Control will take its name and units from the device parameter it is controlling"; each mapping has a minimum and maximum; several mappings make a macro of many (https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/). Users report a macro with several mappings falls back to 0 to 127 (https://forum.ableton.com/viewtopic.php?p=1825023, a 2024 thread).
- Serum 2: eight named macros, each dragged onto several knobs with an amount each (https://www.musicradar.com/music-tech/plugins/a-copy-of-serum-might-be-the-smartest-investment-any-budding-producer-makes-xfer-serum-2-review).
- Pigments: four named macros with several targets (https://www.soundonsound.com/reviews/arturia-pigments-4).
- Phase Plant: eight macros always in view, each a source with many targets (https://kilohearts.com/docs/phase_plant).
- So the pair this decision makes, a one-setting knob that is the setting and a many-setting knob that adds, is Bitwig's remote controls beside Serum's or Phase Plant's macros; Ableton's macro is both in one, by its number of mappings.

Settled with one sensible answer:
- Eight knobs, each a pin, a macro or free; the order is the knob's number, never re-packed.
- A pin's name is the setting's, renamable as a macro is.
- A pin is not a modulation source: it cannot be Scaled by of a routing; a knob with Scaled-by rows is a macro (171 factory sounds, 257 rows, untouched).
- Older saved sounds and the factory sounds load as saved, macros and all.
- When the strip is in view: Part 16 (the earlier Part 14, unchanged, and the new prototype now does its recommended option).

The forks are Parts 8 to 16 below.

## What it means for the work decided and running

0.9.7, "the screens tell the truth" (being built):
- The screen repairs (envelope curves, filter responses, ring ranges, drives, the Crusher, tails), the thin second filter curve, the moving wave, the compressor's dot, the Loop, One Shot, Delay and Fade marks: carry over unchanged; the new cards draw the same screens (`Screens.cpp`), and the screens stay on every card (settled above).
- The glass's traces repaired: carry over into the one scope (Part 4 A or B) or are replaced (Part 4 C).
- The OUT meter catching every block: carries over unchanged into the Volume meter.
- Nothing in 0.9.7 should wait.

0.9.8, the Arp box's drawing, the growing card, the drags (D486, D487, D490):
- The Arp box's pattern screen and the Chord plate's keyboard: carry over with changes; their drawing is the same, their place moves to the Arp and Chord lanes in the closed-lid release.
- The growing card (a click on a card's screen grows it downward with a 274 by 142 screen): carries over with changes; in the new panel the card is wider and grows over the lanes below; the rule "inside the window's foot" (WP25) holds there too.
- The envelope's drag on the modulator row's large picture: carries over unchanged (the picture keeps its size, settled above).
- The sample's marks and the filter's point in the grown card, the Wavetable's Position drag: carry over unchanged.
- WP25's four held points (D490), exactly:
  - Part 1, a card unfolded and grown at once: the question stands in the new panel, which keeps "N more" and the screens; its recommended answer (one at a time) does not depend on the layout; only the heights quoted for B and C would be measured again. It can be asked now.
  - Parts 4 and 5, long arp patterns and Random in the Arp box's drawing: about the drawing's content, not its place; they can be asked now.
  - Part 7, the zone lines under the keys: the prototype keeps today's keys; it can be asked now.
- So 0.9.8 should not wait.

0.9.9, the polish (WP22, D483):
- The WINDOW SIZE row: carries over unchanged.
- One meaning per colour, said on the hint line: the rule carries over; the lamp and lens details (the ARP switch's lamp, Silver's darker unlit lamps, the lit lamps' rim) are replaced by the new look's switches and dots later. Cheap; build them, the panel lives four or more releases yet.
- Idle knobs at 40 %: the rule carries over; the new drawing draws its own idle knob.
- Velocity by click height, MANUAL and F1, hover against notices, the Matrix's long names and rows, "20.0 kHz", Back in the menus: carry over unchanged.
- U13, the glass's click words, and U15's Arp box moved 14 px up: replaced by the chain strip and the Arp lane later; words and a move, cheap; build them.
- So 0.9.9 needs no trimming.

WP26, the knobs that do nothing (D489):
- Pale with a reason wherever a mode decides, and for an LFO, envelope or named macro that nothing reads: carries over unchanged (`InterfaceModel::idleReason` is the model's). With tiles only for sources in use, "not routed" mostly leaves the modulator strip but stays for Env 1 and for a tile kept until the next load.
- The reason and the step on the hint line, the step first in the knob's menu, the controller's dead knob said on the MiniLab and the hint line, an idle knob that still turns: carry over unchanged.
- A card place with no setting stays empty: carries over with changes in the new cards, which spread their knobs.

WP27, the panel's state (D489):
- The wheel in the sound list scrolls and the lit row stays on the sound playing: carries over unchanged.
- The chosen source chip filled in its own colour: carries over; the new tiles draw it in their look (the prototype rings the chosen tile instead; the user's pick wins).
- A waiting MIDI learn as an amber ring and a LEARN tag; the knob's box beside the knob with a tail: carry over unchanged.
- The findings that belong to the etched look (2 identical ink frames, 8 Silver's tab, 9 one orange wash, 10 lens and lamp, 17 one filled ink box, 18 one dashed edge, 19 the orange cap): replaced by the new look, and a check list for its release so it does not repeat them; finding 6 (main and lesser by measure) is measured again then.
- The others carry over.

The sound track (the library release, the drawable LFO, distortion): untouched; the drawable LFO's editor sits in the modulator row's large picture, which stays; the factory macros stay as they are, so nothing joins this track unless Part 15 B or C is picked.

## The order of releases

Each usable on its own; the UI track's builder, no sound test unless named.

R1, only what is used, on today's look.
- Changes: empty source and filter slots are not drawn; one "+" at a row's end fills the first empty slot; an empty row is one thin line ("+ Add a filter or shaper"); an empty layer B is one button ("Add a source to start Layer B"); the effects row's empty tiles go for one "+"; the source strip shows only the sources in use, Env 1, and "+ Add modulator" with Envelopes, LFOs, Sequencers and random, Performance; a source whose last routing goes stays until the next load; loaded cards pack left in slot order; a drag on a card's head swaps slots (Part 6 A), with the hint "the DAW's lanes and learned controls stay with the place".
- Engine: none. Saved format: none.
- Proof: the PanelSnapshot pictures for an empty, a half and a full row in both looks; Rack and Sources tests for positions and the "+" target; MCP `read_screen` lists only drawn cards and the new `row.A.filters.add`; `click` on the "+" fills the first empty slot; the Swap's own tests.
- Risks: the effects row's sizing rules with fewer cards; tests that click an empty slot's "+ ADD" by its old name; a Combine over a gap (drawn idle, WP26).

R2, names for codes.
- Changes: the cards, the glass, the Matrix, the hint line, the menus, the knob's box head, the browser's "FOR A · G2", the MiniLab's second line; the host names per Part 5; MCP addresses unchanged, `read_screen` adds the names.
- Engine: none.
- Proof: `HostNamesTests` against `host-parameters-0.9.5.txt` (IDs and, under Part 5 A, names unchanged); the MiniLab screen tests; the MCP's names; about 38 test files' words.
- Risks: the many tests that read words; CLAP page names (Bitwig) under Part 5 B.

R3, the chain strip, its meters and one scope.
- Changes: the glass becomes a chain per layer with the master effects after both, a level bar per chip (−48 to +6 dB, peak held a second, amber from −6, the hint naming what follows), one scope per Part 4; the four volumes as faders with meters; a click on a chip chooses the scope's stage and, with the lid open, shows its card.
- Engine: a peak per stage per block, a post-fader peak per layer, the wet bus's peak; under Part 4 B a per-voice tap. Small; reviewed by the engine's owner, since the engine is shared.
- Proof: `LiveStateTests` with a known sine through a known chain (each stage's dB within 0.5 dB), a short peak caught, the host stopped; `PanelLiveTests`; MCP `read_screen` gives each chip's level; the frame time measured on the "Sound runs" Release build.
- Risks: the G and P buses' sampling misses peaks between samples (a stated tolerance); the record grows by a few hundred bytes.

R4, pins beside macros (Parts 8 to 15).
- Changes: a knob is a pin, a macro or free; "Pin to knob ›" per Part 13; the strip per Part 10 on today's look; replacing per Part 11; a slot's type change per Part 12; free knobs 5 to 8 per Part 14.
- Engine: none under Part 8 A (the setting is written as the mouse writes it). Saved format: a pin key per knob in the sound's state and the bank's macros line.
- Host: the eight proxies mirror a pinned setting both ways; names "1 Cutoff"; what records per Part 9.
- Sound work: none under Part 15 A.
- Proof: a pin's round trip through save, the bank line and the host state; both-way mirroring with no loop; a type change and a swap with a pin; the MiniLab's knob and screen on a pin; `read_screen` and `control` on a pin; the host's lane under Part 9 in the Hosted VST3 test; `MacrosSaveWheelsTests`, `EditingModulationTests` for undo.
- Risks: an older version reading a sound with pins (below); hosts that do not show a parameter set without a host edit (Part 9 A).

R5, the new panel with the lid open.
- Changes: the new drawing (flat arc knobs, rounded plates without outlines, sentence case in the 124 places), a colour per section with tinted lanes, the right-hand column (Amp, Voices, master effects), cards using the freed width for more knobs (the first four where they are), the looks per Part 2 with the contrast repairs above.
- Engine: none.
- Proof: every PanelSnapshot picture again; `PanelAlignmentTests` rewritten for the new lines; the WP27 look findings as a check list; contrast measured with `contrastRatio` over the real palettes; the screen-reader tree and the focus order walked by `PanelAccessTests`.
- Risks: the largest release; it may need to be two (the rack, then the strip and the Matrix's restyle).

R6, the new panel with the lid closed.
- Changes: per Part 3 (compact Arp and Chord lanes, the list in two columns); the eight knobs per Part 16; the Arp lane carries 0.9.8's pattern drawing.
- Proof: `PanelArpBoxTests`, `PanelSoundListTests`, PanelSnapshot pictures, the MiniLab's lid rules.

The most effect on "it shows everything" for the least: R1, with or without any new look.

## The pick lists

Each part on the page shows only its options.

### Part 1: what "a redesign that is a theme" becomes

The question: today a theme is a palette on one panel; the prototype changes the layout and the parts; which of the four is built?

A, recommended: the new panel replaces today's, in stages.
- Context: one panel, as every reference does; u-he's skins can change a layout, but each skin is then its own panel to keep up (https://u-he.com/PatchLib/skins.html); Pigments' themes are a dark and a light colour scheme only (https://www.soundonsound.com/reviews/arturia-pigments-6).
- Consequence: about six releases (R1 to R6), each usable; the complaint answered in the first.
- Side effects: no doubled upkeep; engine work only in R3 (small); no saved format change; the tests of the replaced parts rewritten once.

B: a second panel, picked in Preferences.
- Context: as u-he's layout-changing skins.
- Consequence: today's panel stays for who prefers it.
- Side effects: six to eight releases, then every later panel feature, MCP name and test twice; the MiniLab and the model shared.

C: today's layout with a new drawing of knobs, plates and type.
- Context: a style switch in the kit.
- Consequence: the panel looks fresher and still shows every slot.
- Side effects: one to two releases; the panel pictures in four looks.

D: a third colour look on today's panel.
- Context: as Pigments' themes.
- Consequence: Ice's colours on the etched panel.
- Side effects: part of one release; nothing of the complaint answered.

### Part 2: which look the new panel wears

The question: the other session drew the new panel in today's colours (Main), dark with a colour per section (Fresh) and pale Fusion-style (Ice); today there is one dark and one light look.

A, recommended: Fresh and Ice, as the dark and the light look, replacing Graphite and Silver.
- Context: today's pair of a dark and a light look, kept; Pigments keeps the same pair (SOS above).
- Consequence: both colour schemes the user saw last, each with its contrast repairs (Ice's amber, dots, chosen edges; Fresh's off lettering).
- Side effects: a palette each in R5; the panel pictures in two looks as today.

B: Ice only.
- Consequence: one pale look; no dark panel for a dark room.
- Side effects: one palette; the pictures once.

C: Fresh only.
- Consequence: one dark look, closest to Graphite.
- Side effects: as B.

D: today's colours on the new drawing (Main, with Silver as its light twin).
- Consequence: the etched panel's orange and greys, the new layout.
- Side effects: two palettes, as A.

### Part 3: the panel with the lid closed

The question: today the lid closed shows the glass, macros, Always, a five-row sound list and the Arp and Chord box, 614 high; which arrangement?

A, recommended: compact, Arp and Chord narrow while off, the list in two columns.
- Context: Twin 3 collapses its sources and can keep only one open (https://www.fabfilter.com/help/twin/using/modulation).
- Consequence: six rows of sounds; an Arp or Chord switched on widens sideways; 510 high in the artboard.
- Side effects: in R6; 0.9.8's pattern drawing sits in the widened Arp lane.

B: as drawn, the Arp and Chord lanes always open.
- Consequence: five rows in one column; the Arp's knobs always in view; 560 high.
- Side effects: as A.

C: today's arrangement, redrawn.
- Consequence: as now, 614 high.
- Side effects: the least work in R6.

### Part 4: the strip at the top

The question: today's glass draws each slot's own trace, all voices summed, framed on the lowest note, with its tag; what replaces it?

A, recommended: the chain with level bars and one scope showing the chosen stage's trace, all voices.
- Context: Hive 2's large scope shows the output or any modulation (https://u-he.com/products/hive/); Phase Plant draws a scope per generator (https://kilohearts.com/docs/phase_plant); none of the core five draws a level per module (unconfirmed for all five).
- Consequence: one picture instead of 32; the trace data exists.
- Side effects: R3; engine: the peaks only.

B: the chain with level bars and one scope of the newest voice at the chosen stage, synced to its pitch, as drawn.
- Context: Bitwig Grid's oscilloscope shows the last voice or the sum (https://bitwig.com/userguide/latest/grid_modules).
- Consequence: a clean single cycle while chords play.
- Side effects: R3 grows by a per-voice tap in the shared engine (medium).

C: the chain with level bars, no scope.
- Consequence: the smallest; no waveform outside the cards.
- Side effects: R3 without the scope.

D: keep the glass, with names in place of tags.
- Consequence: a trace per slot as now; no level bars.
- Side effects: R2 only.

### Part 5: slot codes or names

The question: every slot carries its code today (the card, the glass, the Matrix, the MiniLab, the DAW lane "A P2 Cutoff"); what replaces them?

A, recommended: names on the panel and the MiniLab; the DAW keeps the place in its lane names.
- Context: 0.9.6 named the lanes by place so a project reads the same (D485); Bitwig's remote controls show the parameter's name (https://www.bitwig.com/userguide/latest/midi_controllers).
- Consequence: the panel says "Ladder", the lane still "A P2 Cutoff", the hint line and the knob's box add the place for who needs it.
- Side effects: R2; host names and CLAP pages unchanged.

B: names everywhere, the DAW too ("A Ladder Cutoff").
- Consequence: one word everywhere; a lane renames when a type changes or a twin is removed.
- Side effects: R2 plus `HostNamesTests` rewritten; Bitwig's pages lose their place on a rename.

C: names with the code beside them, as today.
- Consequence: nothing changes.
- Side effects: none.

### Part 6: hiding empty slots and moving modules

The question: in the engine the filters and effects run in slot order and an empty slot passes the sound, but Combine, P1's fixed connections and the host's parameters belong to the place; how are slots shown and moved?

A, recommended: only loaded modules, packed left; a drag swaps two slots.
- Context: Phase Plant and Serum 2 drag modules to reorder (https://www.kilohearts.com/docs/host_plugins, https://www.edmprod.com/serum-2-guide/); Twin 3 keeps a fixed order (https://www.fabfilter.com/help/twin/using/fxsection).
- Consequence: the order changes by hand; a DAW lane or a learned control on the place then moves the other module, said on the hint line.
- Side effects: R1; the drag reuses `clip::swap`, one undo step; no format change.

B: only loaded modules, no drag.
- Consequence: the order changes by the menu's "Swap with ›" as today.
- Side effects: R1, smaller.

C: every slot drawn, as today.
- Consequence: the complaint stands.
- Side effects: none.

### Part 7: what goes first

The question: 0.9.7 is being built, 0.9.8 and 0.9.9 are planned on today's panel; where does the redesign go?

A, recommended: 0.9.7, 0.9.8, 0.9.9 as planned, then R1 (only what is used) on today's look, R2, R3, R4, R5, R6.
- Consequence: the complaint answered in the first redesign release; nothing decided is dropped.
- Side effects: 0.9.8's drawings move house once (R5, R6).

B: the redesign right after 0.9.7, with 0.9.8 and 0.9.9 rebuilt into it.
- Consequence: nothing drawn twice.
- Side effects: the growing card and the drags wait about four releases.

C: the new look first (R5, R6), then R1 to R4.
- Consequence: the look changes before what it shows; the largest release first.
- Side effects: R5 built on today's every-slot rows, then rebuilt for R1.

### Part 8: how a pin drives its setting

The question: a pin is the setting over its whole range, both ways; today's macro instead adds an amount around the setting's own value; what carries it?

A, recommended: a pointer, both ways.
- Context: a learned hardware knob (`moveSettingFromController`); Bitwig's remote controls (link above).
- Consequence: knob N and the setting's own knob always read the same; list settings step; the DAW lane has the setting's own curve.
- Side effects: no engine change, no matrix row; a new pin key per knob in the saved sound and the bank line; a mirror with a loop guard between the proxy and the setting; host names through the existing path.

B: a routing at full depth, the setting's value handed to the macro.
- Context: today's macro, with the amount at +1.
- Consequence: only settings a row reaches; the card's knob sits at its minimum with a full ring; turning it does not move the pin.
- Side effects: no new saved field; a matrix row per pin; ranges unequal per destination.

C: a pointer, one way.
- Consequence: knob N sets the setting, the setting's own knob does not move knob N's host value or the MiniLab's pickup; the strip still reads the setting.
- Side effects: as A without the mirror; a stale host value after a mouse turn.

### Part 9: what the host records when a pinned knob moves

The question: knob N is a host parameter and the setting has its own; when either is turned, which lane records?

A, recommended: what was touched records, the other follows without a host edit.
- Context: a learned control writes the setting it is learned to, one lane.
- Consequence: turning knob N records "1 Cutoff"; turning the card's knob records "A P2 Cutoff"; both lanes in one project fight at playback (the later write wins), as two learned controllers would.
- Side effects: the follower is set without notifying the host; whether every host then shows its value is not checked (below).

B: always the setting's own lane; knob N never records while pinned.
- Consequence: one lane per setting whatever was turned; a DAW's lane for knob N stays flat while the knob moves.
- Side effects: the host's knob 1 on a controller surface moves the setting without a lane of its own.

C: both lanes record.
- Consequence: two lanes of the same move; playback doubles.
- Side effects: none to build; confusing projects.

### Part 10: how the strip shows which knob is a pin and which a macro

The question: the designer calls the pinned strip chaotic: pins 200 px wide beside 40 px free places, coloured place tags, "Cutoff" twice; macros are not drawn yet.

A, recommended: eight equal columns at fixed places; name, value in its own unit, a grey second line with the place or "Macro · 3 settings"; free as a quiet "+".
- Context: Bitwig's eight equal remote controls with the parameter's name; Ableton's single-mapping macro with the parameter's unit (links above).
- Consequence: knob N stands where the MiniLab's knob N is; pins and macros read the same way; the strip keeps the name Macros.
- Side effects: R6 drawing; the hint says the rest ("Pin: A · Ladder · Cutoff, right-click to unpin").

B: the designer's look tidied: equal widths, the coloured place tags kept, the strip named Pinned.
- Consequence: the section colour says where; a macro needs a tag of its own.
- Side effects: as A; four tag colours on the strip.

C: one look for both, the place only on the hint line.
- Consequence: the quietest; a pin and a macro look alike until pointed at.
- Side effects: as A.

### Part 11: pinning onto a knob that already holds something

The question: the knob chosen may be free, a pin or a macro with up to six routings and Scaled-by uses.

A, recommended: replace, the menu row saying what goes ("Replace Swell, macro, 3 settings"); one undo step.
- Context: the new prototype replaces in one click (its "Replace" rows); none of the references' pages read says what an occupied slot does.
- Consequence: no box; the routings of a replaced macro go with it and come back with Undo.
- Side effects: R4; Undo carries the rows and the name.

B: replace a free knob or a pin at once, ask before replacing a macro.
- Consequence: a box only when sound design would be lost.
- Side effects: R4 plus a box and its MCP name.

C: refuse: only free knobs and pins are offered; a macro is cleared first.
- Consequence: nothing lost by a slip; one more step for who wants it.
- Side effects: R4.

### Part 12: a pin whose slot changes type or empties

The question: a pin on "A · Ladder · Cutoff"; the slot becomes a Formant or is cleared (the host parameter stays, its meaning changes: `GenericSlotParameter::isUsedByCurrentType`).

A, recommended: the pin goes, the knob turns free (its default under Part 14 A); Undo brings back the type and the pin.
- Context: the prototype drops a removed module's pin and leaves its place empty (`-prototype-pin-unpinned-removed.png`).
- Consequence: a knob never turns a setting the player did not choose.
- Side effects: R4; the type change's own undo step includes the pin.

B: the pin stays on the place and follows whatever the new type has there.
- Consequence: knob 1 becomes the Formant's Vowel without a word.
- Side effects: nothing to build.

C: the pin waits, drawn "Ladder gone", until the type comes back.
- Consequence: the knob is dead until then.
- Side effects: a third state to draw and save.

### Part 13: how a setting is pinned

The question: the designer's right-click opens a centred box of eight rows; the strip's free "+" also starts a pick.

A, recommended: "Pin to knob ›" in the setting's right-click menu, the eight listed by their present names ("1 Cutoff · A Ladder", "2 Swell · macro", "5 Glide · free").
- Context: today's knob menu has "Modulate with ›" the same way; Bitwig's click on the slot, then the parameter.
- Consequence: one line more in an existing menu; "Unpin from knob 3" in the same place.
- Side effects: R4, small.

B: the designer's box, eight rows with "Pin here", "Replace" and "Pinned here".
- Consequence: the whole strip in view while choosing; a box over the panel.
- Side effects: R4 plus a box.

C: the menu, plus the strip's free "+" then a click on a setting.
- Consequence: two ways; the second a mode with the hint line's Cancel.
- Side effects: R4 plus the mode, its MCP name and tests.

### Part 14: free knobs 5 to 8 (D467)

The question: today a free macro 5 to 8 hands the MiniLab's knob to Glide, Brightness, Space or Volume; those are pins in all but name.

A, recommended: a free knob shows its default pin, everywhere: knobs 5 to 8 are Glide, Brightness, Space and Volume on the strip, the MiniLab and the host's lanes until something is pinned or a macro is made there.
- Context: Analog Lab's fixed controls on the MiniLab's knobs 5 to 8 (D467's source).
- Consequence: no dead knob; Unpin returns to the default; knobs 1 to 4 free show "+".
- Side effects: R4; a project that automated a free "Macro 5" now moves Glide (it moved nothing before).

B: defaults on the MiniLab and the strip only; the host's lanes 5 to 8 stay still while free.
- Consequence: as today for a DAW.
- Side effects: R4; the strip shows a knob the host does not move.

C: no defaults; a free knob is "+".
- Consequence: D467's dead knobs come back.
- Side effects: undoes D467.

### Part 15: whether a factory sound may ship pins

The question: the factory sounds keep their macros; 612 of the 836 places on knobs 5 to 8 move nothing.

A, recommended: no pins in factory sounds; their free knobs show the defaults (Part 14 A).
- Consequence: the library unchanged; pins are the player's.
- Side effects: none in the sound track.

B: new and reworked factory sounds may ship pins.
- Consequence: a sound can offer its key setting directly from now on.
- Side effects: the bank's pin key used by the sound track; the bank tests count pins.

C: the sound track adds pins to free knobs across the bank.
- Consequence: every sound offers more on knobs 5 to 8.
- Side effects: sound work across up to 209 sounds; D467's defaults rarely seen.

### Part 16: when the eight knobs are in view

The question: today they are always in view; the new prototype shows the strip with the lid closed and hides it with the lid open, behind "Pinned (4)".

A, recommended: in view with the lid closed, behind a button with it open (as the new prototype does).
- Context: Phase Plant keeps its eight macros always in view (link above).
- Consequence: the panel shows what the controller's knobs hold; open, the strip costs 86 px when asked for.
- Side effects: R6.

B: always in view, as today.
- Consequence: the open panel is 86 px taller (942 in the prototype).
- Side effects: none.

C: behind the button everywhere.
- Consequence: the knobs one performs with are a click away.
- Side effects: R6.

## How others solve it, for the forks

The core five: Serum 2, Phase Plant, Pigments, Hive and Diva, Twin 3; per part the two or three best regarded; each with a free source. The other session's Vital comparison is not used.
- Themes: Pigments has a dark and a light theme, colour only (https://www.soundonsound.com/reviews/arturia-pigments-6); u-he's skins may change the layout and size, chosen per instance (https://u-he.com/PatchLib/skins.html); Serum 2's skins are user files, recolouring only as far as seen (https://caskaudio.itch.io/darker-default-serum-2-skin); none found for Phase Plant or Twin 3.
- Showing only what is used: Phase Plant starts blank and adds generators, effects and modulators from dashed areas, "a smart choice" (https://www.musicradar.com/reviews/kilohearts-phase-plant); Twin 3 adds oscillators with "+" and sources from a "+" menu, its six effects fixed (https://www.fabfilter.com/help/twin/using/oscillators); Pigments always shows its engine slots with switches (https://www.edmprod.com/arturia-pigments-synth/).
- Reordering: Phase Plant drags modules by their title, also across lanes (https://www.kilohearts.com/docs/host_plugins); Serum's effect rack is reordered "with a swift mouse drag" (https://www.soundonsound.com/reviews/xfer-records-serum); Hive's effect list drags up and down (https://u-he.com/products/hive/); Twin 3's order is fixed but for Drive.
- Levels and scope: no core product confirmed with a level per module; Hive 2's scope shows the output or any modulation (https://www.gearnews.com/u-he-hive-2-sleeker-sexier-with-modular-style-modulation-sequencing-and-scoping); Bitwig Grid's scope picks the last voice or the sum (https://bitwig.com/userguide/latest/grid_modules).
- Modulators: Twin 3 adds sources from "+" and starts them folded (https://www.fabfilter.com/help/twin/using/modulation); Phase Plant adds modulators in a lane (https://www.kilohearts.com/docs/modulation); Pigments' drag-to-modulate called "so intuitive" (https://musicradar.com/news/guide-arturia-pigments-4).
- Macros: Phase Plant eight in view (https://kilohearts.com/docs/phase_plant); Serum 2 eight (https://www.musicradar.com/music-tech/plugins/a-copy-of-serum-might-be-the-smartest-investment-any-budding-producer-makes-xfer-serum-2-review); Pigments four, Arturia staff on eight: "not in the current planning" (https://forum.arturia.com/t/feature-request-at-least-8-macros-please/7930).
- Faders: Serum 2's Mix view gives each oscillator a small channel strip (MusicRadar above); meters there unconfirmed.
- Closed views: Pigments' Play view puts the essential controls on one screen (https://musicradar.com/news/guide-arturia-pigments-4); Twin 3's sources collapse, one open at a time (above).

## The stills

Each at its artboard's own size, headless Chrome, device scale 1:
- `coolsynth-redesign-main.png` (1280 by 1000), `-fresh.png` (912), `-ice.png` (930), `-ice-closed.png` (560), `-ice-closed-compact.png` (510).
- The prototype, cut to its content: all shot again from the updated prototype: `-prototype-closed.png` (431, the strip hidden), `-prototype-closed-arp-chord-on.png`, `-prototype-closed-pinned.png` (517, the starting state), `-prototype-open.png` (856), `-prototype-open-chip.png` (Ladder chosen, the scope on it), `-prototype-open-pinned.png` (942), `-prototype-open-add-filter.png` (the "+" menu), `-prototype-open-add-modulator.png`, `-prototype-open-layer-b.png`, `-prototype-open-removed.png` (VA 2 and Reverb removed: the row packs, "VA 1" becomes "VA"), `-prototype-matrix.png`; new: `-prototype-pin-menu.png` (right-click on Resonance), `-prototype-pin-pick.png` (a click on free place 4: every knob ringed), `-prototype-pin-unpinned-removed.png` (VA 1 removed: pin 2 goes, knobs 3 and 5 shift left).
- The zip's `-prototype-closed-macros.png` and `-prototype-open-macros.png` showed the old macro strip and are removed.
- Today's panel from the PanelSnapshot test, for comparison: `-today-lid.png` (1082) and `-today-closed.png` (614).
- `Artboard-ne1v.dc.html` is an empty 800 by 600 page; no still.

The prototype as clicked: every button reacts (lid, tabs, chips, Arp and Chord, Pinned, every knob's pin box, the free places, the "+" menus and their items, ×, the power dots, Revert, ‹ ›, the keys); the knobs do not turn, the faders move without effect; a module removed renumbers its twin; the Notes card is always outlined (a prototype slip); the master effects' "+" adds a chip without knobs.

## The check

`window.__test()` on the page, at 1:1 in headless Chrome: ok, no fails, on the whole page and on each `?part=`.
It checks that every still loaded, that no option's label, picture or caption overlaps another option's, that nothing is wider than its option and that no drawing is cut at its foot.

## What I could not check

- The per-stage peak's cost is an estimate (a few hundred nanoseconds to 2 µs a block). The R3 builder measures it on the "Sound runs" Release build, as WP22 settled for the drag's frame time.
- That nothing limits after the engine's soft clip rests on reading `SynthAudioProcessor.cpp`. The R3 builder checks it with the MCP's `play` at full level with +12 dB boost and reads the loudest sample.
- That Ring and AM over an empty slot make a source quieter is read from the code. The R1 builder renders G2 empty and G3 on Ring through the MCP's `play` against Combine Off, and reports the level.
- The macro counts come from a script that mirrors the bank parser, checked by hand on four sounds. The R4 builder writes a test that loads every factory sound through the real loader and counts each macro's destinations with `ModRoutings`.
- Whether 0.9.7 loads a sound with a pin key and only reports that line, or refuses the sound: `BankFile.cpp` reports an error for an unknown macros key; what the loader does after is not read. The R4 builder loads such a sound in a test against the 0.9.7 parser and says which; the same for the host state.
- Whether hosts show a parameter's new value when the plug-in sets it without a host edit (Part 9 A), and whether they record it: the R4 builder runs the Hosted VST3 test with automation, and the user checks REAPER and Bitwig by hand with the try checklist, write mode on.
- Whether a routing at +1 spans each destination's whole range (Part 8 B only): the R4 builder lists the matrix's destination scales, if B is picked.
- The new prototype's widths and the 155 px shift are read from its stills at 1:1, not measured by computed style. Enough for the finding; the R6 builder measures its own strip.
- The pinned strip's dim ring colours were not measured for contrast; the R6 builder runs `contrastRatio` over them with the rest of the look.
- The designer's prototype draws pins only; a macro beside pins is drawn only in the pick page's small drawings. The designer or the lead draws the mixed strip before R4.
- The slot-code counts include false positives. The R2 builder's own search gives the real list.
- The prototype's lettering is Inter and JetBrains Mono from Google Fonts; the panel's is Archivo and IBM Plex Mono. The R5 builder measures every label with the panel's own fonts before the layout is fixed.
- The new panel's heights (848 open, 423 closed, 86 more with the pinned strip) are the prototype's HTML, not the JUCE panel. The R5 and R6 builders measure them in `ViewState`.
- Fresh's contrast was measured on the colours I read from its file, not every pair. The R5 builder runs `contrastRatio` over the chosen palettes for every word and sign, as WP22's check did.
- The prototype does not draw the knob's turning, the rings, the knob's box, the browser, Save sound, Preferences, the controllers or the menus. The lead or the designer draws the new look of each before R5 starts, from today's parts listed above.
- Behaviours of other products marked unconfirmed: Serum 2's full manual (a PDF guide, not opened under the no-download rule), skins changing Serum 2's layout, themes in Phase Plant and Twin 3, a per-module level in any core product, a per-slot range in Bitwig's remote controls, one parameter per Komplete Kontrol knob. The user opens the Serum 2 guide in the browser if wanted; the rest stays marked.
- Whether DAWs handle renamed lanes well (Part 5 B only): REAPER, Bitwig and Ableton on the try checklist, by the user, if B is picked.
- Today's panel pictures are the 0.9.7 builder's test output and may predate its last bundle; the lead can shoot them again with the PanelSnapshot test.
