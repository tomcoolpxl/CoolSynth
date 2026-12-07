# WP17, the controller's knobs: what knobs 5 to 8 hold, and how the panel shows it

Two questions after the user's try of 0.9.0 with an Arturia MiniLab 3.
In the user's words: "the first four buttons were loaded. It's not always clear to what they're mapped. Maybe we should add an option that there's a better visual view of what is now mapped, unless it's always the same." and "then there's the 5 fixed buttons which were not mapped".
The "buttons" are the MiniLab's knobs; knobs 5 to 8 did nothing.
It changes nothing in the app; nothing here was built.

The page to choose from: `docs/design/mockups/coolsynth-etched-controller-mapping.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-controller-mapping.html`.
- Every picture at the panel's true size, Graphite and Silver one under the other: at 1280 each they do not fit side by side in a 1700 wide pane.
- Drawn from the built measures in `src/plugin/panel/PlayStrip.cpp` and the kit of the etched drawings.
- `window.__test()` returns `{ ok: true, fails: [] }` at 1:1 and at 1 / device pixel ratio (1.87 in the pane).

What the reviews found: `WP15-ux-review-keeping-and-controllers.md` (K5, K8 to K14, K10 and K11 above all), `WP11-controllers.md`, TODO 59 and 61, D446, D448, D452.

## What the panel does today

With the lid closed the controller's eight knobs hold the sound's eight macros (D448).
- 139 factory sounds name four macros and 8 name none: 147 of 209 (counted in `resources/presets/*.csbank`, `macros = names=` lines).
- None of the 147 routes macros 5 to 8, so knobs 5 to 8 move a macro labelled FREE that moves nothing.
- FREE is drawn at 40 %, knob and name: 3.14 to 1 in Graphite, 2.30 in Silver, measured on the page.
- The MiniLab's screen pops up "Macro 5" where the panel says FREE.

With the lid open the knobs follow the card in focus, eight a page; the card is outlined and numbered 1 to 8 (D406, `Rack.cpp`).
- Nothing marks the macros as the controller's with the lid closed, nothing marks the faders' Always knobs, nothing marks a learned setting.

## What others do

Arturia Analog Lab with the MiniLab 3.
- Knobs 1 to 4 are the sound's macros, always titled Brightness, Timbre, Time and Movement; knobs 5 to 8 are effect levels and sends; the faders the master EQ and level.
- Sound On Sound's review: soundonsound.com/reviews/arturia-minilab-3. Its manual has a "Knobs 5-8" section (manuals.online/arturia/recording-equipment/minilab-3/user-manual/12ryc); its text could not be read.
- Analog Lab draws the controls of the controller picked in its settings at its foot, with what each holds; a generic controller gets the fewest controls. KVR forum, "Analog Lab V vs 4": kvraudio.com/forum/viewtopic.php?p=8027140. A forum report, not the manual.

Native Instruments, NKS and Komplete Kontrol.
- Eight knobs a page, each parameter's name and value over its knob on the keyboard's screen, the page as current/total, section names above.
- Touching a knob shows more over it for a moment.
- docs.native-instruments.com/online-guides/kontrol-s-mk3-manual/en/controlling-instruments-and-effects

Ableton Live and Push.
- Rack macros come first on a controller; Push pages a device in banks of 8 (WP11's sources).
- MIDI Map mode tints every mappable control; the Mapping Browser lists each mapping with its control, target and range, and deletes it. ableton.com/en/manual/midi-and-key-remote-control
- The device a control surface follows carries a hand icon in its title bar (same page; forum.ableton.com/viewtopic.php?p=1410831).

Bitwig.
- The Remote Controls pane shows the eight current controls, coloured in rainbow order to match the hardware; an unassigned slot shows an empty icon.
- With a known controller the device's own controls may take the hardware's colours.
- The footer shows each control's position and target. bitwig.com/userguide/latest/midi_controllers, bitwig.com/userguide/latest/the_window_footer

Novation Automap.
- A transparent map over the screen showing every assignment; "Autoview" shows it when a hardware control is touched and hides it after.
- prosoundweb.com, review of the Nocturn with Automap 3 Pro; Novation no longer supports Automap (support.novationmusic.com, article 206863679).

Spectrasonics Omnisphere hardware profiles.
- A supported synth's labelled knobs control the same functions in Omnisphere; moving one switches Omnisphere to the page it controls; unmapped controls are left to MIDI learn.
- support.spectrasonics.net/manual/Omnisphere2/25/en/topic/what-is-a-hardware-profile

Akai VIP.
- Multi-parameter knobs and MIDI learn of any keyboard's controls onto plug-in parameters (akaipro.com/vip; kvraudio.com/news/38452). How it shows the map on screen was not found.

Vital and u-he.
- Vital has four macro knobs; a host sees an unnamed one as "Macro N" (forum.vital.audio, "Renamed macros don't show with their edited names in Bitwig").
- u-he's macro strips were not found on a free page; their MIDI table lists every learned control (WP15's sources).

## Part 1, knobs 5 to 8 with the lid closed

### A, a free macro hands its knob to an Always knob: 5 Glide, 6 Brightness, 7 Space, 8 Volume (recommended)

Context:
- When the sound neither names nor routes macro N (the test PlayStrip's "Free" already makes), controller knob N turns the Always knob of the same place in the row's order: 5 Glide, 6 Brightness, 7 Space, 8 Volume.
- Each knob is decided alone: a sound with macros 1 to 5 gives 6 Brightness, 7 Space, 8 Volume.
- The panel keeps the free macro and its FREE; its value line says where the knob went, "→ Glide", in the dim lettering.
- FREE itself is drawn in the dim lettering at full strength, the knob still at 40 %, so it reads 4.5 to 1.

Why these four:
- They are the panel's own Always knobs, sound-wide, the same in every sound; Brightness and Space sit at 0 % in the middle, where the sound is as designed.
- They are already the host's parameters 9 to 12 after the macros, and Glide, Brightness and Space were knobs 6 to 8 until D448.
- Arturia does the same in Analog Lab with this very controller: macros on 1 to 4, fixed effect levels on 5 to 8.
- Not cutoff, resonance, attack and release of the layer in focus: with the lid closed no layer is in focus, a two-layer sound would change half, and a slot may hold a Crusher or a Folder with no cutoff.

Consequence:
- No dead knob on any sound; the hint line and the MiniLab's screen say "Glide 0.0 ms".

Side effects:
- Knob 5 means a different thing from sound to sound, as in Analog Lab; an absolute knob (MPK mini, Launchkey) jumps on its first turn after a change, the MiniLab's endless knobs do not.
- Volume is on knob 8 and on fader 4 at once.
- A player's own sound that later names macro 5 takes knob 5 back.
- Nothing saved changes; a host's automation is untouched; the lid open is not touched.

Build: small.
- The model's knob places with the lid closed, the macro row's value line, the hint words, the MiniLab's screen line, the MCP's CONTROLLER line.
- K10's test: Reese, lid closed, knob 5 moves Glide and nothing else.

### B, every factory sound gets eight macros; a free one still says Free

Context:
- Sound work only: 139 sounds need macros 5 to 8 and 8 sounds need all eight, 620 macros.
- Each a name, its routings and amounts, the loudness tool and the crackle scan at the default and both ends.
- The fullest sound, DX7 E.Piano 1, uses 18 of layer A's 24 modulation slots, so four more routings fit everywhere.

Consequence:
- Knob 5 turns a control designed for the sound.

Side effects:
- Each new macro must leave the sound as designed at its default.
- Weeks of sound design; D456 kept the sound work before the release to the init sounds.
- Players' own sounds and Init still show FREE and keep dead knobs.

Build: no code.

### C, macros only; a free one offers + Assign

Context:
- A free macro's value line reads "+ Assign", the word pattern of the empty slots ("+ Add a source").
- Turning controller knob 5 on a free macro, or a click on "+ Assign", lights macro 5 with a ring in its colour; its value line reads "Click a knob"; the hint: "Macro 5 is free: click a knob to put it on Macro 5 · Esc: cancel".
- A click on a knob adds the routing at +25 % and opens the knob's box, as a drag from the macro's name does today (WP09).

Consequence:
- The player gives a dead knob a job in two moves.

Side effects:
- It edits the sound: "(edited)", Revert takes it out, the next sound drops it unless saved.
- With the lid closed there is nothing to click (macros and Always knobs take no modulation): the lid must open first.
- The macro stays "Macro 5"; macros cannot be named yet (E16).

Build: small to medium: the listening state, the value line, the words, the controller's turn starting it.

### The recommendation

A.
- Arturia's own answer for the MiniLab 3 in Analog Lab (Sound On Sound), the review's K10, the host's own order of parameters, and no sound changes.
- It does not stop B or C later: A only acts where a macro is free, so sounds given more macros, or a player's assigned macro, take their knobs back by themselves.

## Part 2, how the panel shows what the controller holds now

Drawn with Part 1 A; with B or C knobs 5 to 8 stay on macros 5 to 8 and the marks follow them.
With the lid open the knobs follow the outlined, numbered card as built (D406); none of the three changes that.

### A, a strip that draws the controller, under the top bar

Context:
- A plate 1246 by 36 between the top bar and the live picture, on the glass's edges (x 17 to 1263), 10 under the top bar's rule.
- The controller and what its knobs follow ("MiniLab 3 / Macros", or "A · G1 · page 3/3 / 808 Snare & Clap"), then knobs 1 to 8, faders F1 to F4 and the pads, each with its badge, name and value.
- The window grows 46: 614 to 660 with the lid closed.

Consequence:
- One place shows everything, lid open or closed.

Side effects:
- It repeats what the macro row already shows with the lid closed.
- With no controller it is not drawn and the window keeps its height; so the window's height depends on a controller.
- Another controller shows only its setup's places (an MPK mini: 8 knobs, no faders); learned single settings are not in it.
- At the worst case it is full: the tightest cell's words end 1.94 before its edge.

Build: medium: a new part, the window's two heights (ViewState), the MCP, the alignment tests.

### B, the controller's numbers on the panel's own knobs (recommended)

Context:
- The badge the open card already uses (D406, `.kno`), on whatever knob the controller holds now.
- Lid closed: 1 to 4 on the macros; 5 to 8 on the knobs they hold (with Part 1 A on Glide, Brightness, Space, Volume, else on macros 5 to 8); F1 to F4 on Layer A, Layer B, Effects and Volume.
- Lid open: as built, the outlined card numbered 1 to 8; F1 to F4 stay on the Always knobs.
- No controller: no badges, the panel as today.
- Another controller: the badges come from its setup's places; an MPK mini shows 1 to 8 and no F.
- A learned single setting keeps its CC in its knob menu (built); a list of all mappings with Remove belongs in the setup card (K11), not drawn here.

Consequence:
- The answer sits on the knob itself, where the player looks; nothing new takes room.

Side effects:
- No values in one place; the MiniLab's screen and the hint line give the value while turning, as now.
- A learned single setting has no badge on the panel.

Build: small: the closed lid's badges from the same model call the outline reads; the alignment test grows by them.

### C, an overlay with everything, on Ctrl+M and while a control moves

Context:
- A floating plate (D421's edge) exactly over the live picture (17, 57, 1246 by 112): the controller drawn plainly, 8 numbered knobs, 4 numbered faders, the pads, the learned settings, each with what it holds and its value.
- It shows while a control moves and for 2 s after; Ctrl+M keeps it open; Esc or Ctrl+M closes it.
- No controller: Ctrl+M shows "No controller set up" with Set up….

Consequence:
- Everything at once, learned settings included, without room on the panel.

Side effects:
- It hides the live picture while it shows, which is when the player is turning knobs.
- One more key; hosts that keep keys for themselves may not pass Ctrl+M.

Build: medium: a floating part, its timing, the key, the MCP.

### The recommendation

B.
- It extends what is built and approved (D406's numbered outline) to the closed lid and the faders, costs no room and no height, and answers "what does knob 5 do" on the knob itself.
- Bitwig colours a device's own controls as the hardware when a known controller is connected (bitwig.com/userguide/latest/midi_controllers); Komplete Kontrol prints each name over its knob.
- K11's list of mappings in the setup card covers learned settings and is not part of any of the three.

## The measures

Read on the page by `window.__measures()`, in design pixels, the same at 1:1 and at 1 / device pixel ratio.

Lines shared:
- Part 1 A: "→ Glide" on the value baseline of "42 %" and of Glide's "0.0 ms": 0.00 and 0.00; FREE on the name baseline of WARMTH and GLIDE: 0.00 and 0.00.
- Part 2 B: every badge's top on one line, spread 0.00, 11.00 below both plates' tops; the plates' tops and bottoms 0.00 apart; the nearest knob part to a badge 8.05 away.
- The Always badges sit in the 14 px above the 44 knobs, top-left of the knob's box; Volume carries "8" and "F4" side by side.
- Part 2 A: the strip from x 17.00 to 1263.00, y 57.00 to 93.00; names' baselines spread 0.00, values' 0.00; the pads' words end 1.00 before the plate's padding.
- Part 2 C: the overlay at 17.00, 57.00, 1246.00 by 112.00, the glass's own rectangle; names' and values' baselines spread 0.00; the learned column's longest line ends 3.56 before the padding at the worst case.

Contrast, the lowest of each kind, both looks (Graphite, Silver):
- Part 1 A, "→ Glide": 4.79, 5.54; FREE at full dim strength: 11.77, 10.37.
- Part 1 C, "+ Assign": 4.79, 5.54; "Click a knob" in the ink.
- Badges, ink ground and panel lettering: 11.77, 10.37 on the plates; 13.43, 13.95 in the overlay.
- The strip and the overlay: heads 5.46, 7.46; names 13.43, 13.95; values in the amber 5.46 and 4.91 ("42 %" on Silver's plate).
- The plates are the built `plate` colour (`--card`, Skin `plate`); on Silver's `--panel` the amber would be 4.37, below 4.5.
- As built, FREE at 40 %: 3.14, 2.30, below 4.5; A and C raise it.

Overlaps: no new word or badge touches another word, a knob's body, its tick marks, its band or ring, or runs past its plate, in either look (the test's own check).

## Not checked

- Whether the MiniLab 3 starts in Arturia or DAW mode, and what Analog Lab's screen shows on knobs 5 to 8: the manual's page could not be read.
- How Push 2 and Push 3 show a Rack's macros: the forum answers disagree.
- How u-he and Akai VIP show the map on screen: no free page found.
- Nothing was tried on a MiniLab, a plain keyboard or in a host.

## Found out, by the builder

- Built as picked (D467): Part 1 A and Part 2 B, nothing of the others.
- Part 1 A: with the lid closed, a macro that moves nothing hands its knob on; an assigned macro keeps it, and nothing saved or heard changes.
  - FREE now shows at full strength in the dim colour: 5.22 to 1 in Graphite, 6.72 in Silver (3.14 and 2.30 before).
  - The value line reads "→ GLIDE" on the value's own baseline; the arrow is drawn, the faces have no arrow sign.
- Part 2 B: the badges are 11 high, at least 11 wide, 2 apart, at y 220 on the Play strip: a macro's 7 left of its centre, an Always knob's 2.
  - Measured on the PanelSnapshot pictures: every badge 0.00 from its place in x and y, in both looks; lettering 10.68 to 1 in Graphite, 9.30 in Silver.
  - A learned setting's mark reads "CC74", a MiniLab pad "P3", a note "N60"; pads get no mark on the panel, MCP says "pads: not used".
  - The badges hide with no controller set up, follow the lid and the card, and a learned mark shows on any card.
- A routing bypassed in the Matrix now draws its band pale on the card's knob too.
- Tests: "Controller: knobs 5 to 8 on a free macro (K10)", "MCP server" (the marks), "Matrix (WP16)" (the pale band), "PanelSnapshot" (panel-minilab-closed and panel-minilab-lid).
- Still not tried on a MiniLab: `docs/try-checklist.md`, "With a MiniLab 3".
