# WP34: the redesign's sixth release, the layout

The specification of D518's and D519's answers (2026-12-12), short, as the owner asked.
- The question pages are the drawing: `docs/design/mockups/questions-2026-12-12/qN.html`, each with `qN-fresh.png` and `qN-ice.png`. Build the option named below; where a page contradicts a later answer or this document, this document holds.
- What no question page draws is on `docs/design/mockups/coolsynth-redesign-r6.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-redesign-r6.html`, `?look=fresh` or `?look=ice`; pictures `coolsynth-redesign-r6-fresh.png` and `-ice.png`. Its code is in `docs/design/mockups/redesign-r6/` (copies of the question pages' libraries, and `r6.js`).
- No engine change, no sound change, no format change: no parameter is added; Env is the existing `pX.voice.env2ToP1`.
- Replaces WP33's grown card and its fork 3; WP33's other parts are listed under "WP33 and WP31".

## The twelve answers, what is built

- q1, A and C: a click on a free "+" in the Pinned strip starts pick mode; a free "+" can also be dragged onto a setting. The right-click menu stays. Knobs 5 to 8 showing their default have no "+" and keep the menu only. Details under "Pick mode and the drag".
- q2b, A: no jump. While the pointer is on a pinned knob, ring the module's chip in the chain, the other layer's tab (lid open, other layer in view), and the card's side tab when the setting is hidden. The side tab wears the pin's square all the time (r6 section 1).
- q3, C: a combine block between two source cards, with the on/off dot, the mode (a click steps) and Amount; the chain shows the mode in place of "+". Narrowed to 44 wide (fork 1; r6 section 4).
- q4, C: the layout. "Amp env" lane with the Amp EG card beside Sources, "Filter env" with the EG card beside Filters, Modulation above the effects, the effects last, the Notes card out of the open lid. Right column 334 at x 930, cards 954 to 1246, tab to 1260; Sources and Filters lanes 906 (16 to 922), cards 40 to 918.
- q5, A: Mode, Voices, Glide, Bend and Own arp as read-outs in the tab row after Spread, for the layer in view; the Layer B box shrinks to 112. As q5's picture; no change.
- q6, A: the whole envelope on its card, opened by the side tab; Env 1 and Env 2 leave the Modulation lane and are still picked with "Modulate with ›". Env 3 and Global env keep their chips and panel. Contents settled in r6 section 3.
- q7, C: the side tab on every card that hides settings, in place of "N more" (r6 sections 1 and 2).
- q8, A: an "Env" knob second on the first filter slot's card, beside Cutoff (r6 section 5).
- q9, the owner's: the effect Drive is shown as "Distortion" ("Dist" in the crowded chain), the per-voice shaper Drive as "Saturator" ("Sat" in the crowded chain). Shown words only.
- q10, A: names instead of slot codes on the whole panel; the DAW's parameter names, the DAW's remote control pages and the MiniLab's screen stay.
- q11, not asked: the Sources "+" menu stays one flat list (D518, the lead's).
- q12, A: an opened card is raised; the same two lines go on every part that lies over the panel (r6 sections 2 and 6).

## The old parts and where they go

From the code as of 39184c1 (0.10.4's fixes included). Each old part, then where it goes.

The card head (Rack.cpp 1589 to 1645, painted 2323 to 2356):
- The ▾ / ▸ arrow by the name: stays (compact on Sources and Filters, very narrow on effects).
- The name and its type list, the power dot, the ×, the grip (5 px drag swaps cards), the slot menu: stay.
- "N more" and "+N": go; the count moves to the side tab's top.
- "Less" on the unfolded card: goes; the opened card's tab, pointing back ("‹"), closes it.
- "Off · " before the count: goes with "N more"; the hollow power dot, the name in the off colour and the pale knobs still show it; the hint and read_screen still say "off".
- The dot by "N more" (largest modulation on a hidden setting): moves to the side tab, under the pin square.
- "Own arp" on the Notes card's head: moves to the tab row (q5); its dead spot on the unfolded Notes card (no click spot there today) goes with the card.

The unfolded card (`Unfolded`, Rack.cpp 3304 to 3661): goes, replaced by the opened card.
- Its rule (the card's own width, rows of `knobsShown`) goes; 0.10.4 never built WP33's fork 3 or grown card, so both are dropped, not undone.
- Its 1 px hair edge (under 3 to 1 against 12 of 24 colours, D519) goes for q12 A's two lines.
- Its closers stay and Escape is added: "Less" becomes the tab; a press outside; `closeAll` (lid, tab change, Pinned, browser, chain chip); compacting; very narrow; Clear; a type change; Show in the Matrix.
- Its screen-reader words "A · VA 2 more settings open / closed" and the F6 region "More settings": stay, on the opened card.

The compact card (54 high, four bars): stays as today; no side tab (it never had "N more"). q2b's ring on a hidden pinned setting goes on its ▸.

The very narrow effect card (58 by 114): stays; no side tab; a click opens it whole, as today. q2b's ring lights its outline (D517).

The Amp card: becomes the Amp EG card. Its Level, Pan, Pitch and Velocity move behind the tab; its screen (Env 1's picture with the stage mark) stays; "Env 1" in dim after the name stays. Its click that opened Home's Amp page goes (the tab opens the card).

The Notes card: goes from the open lid.
- Mode, Voices, Glide, Bend and Own arp: the tab row (q5).
- Rate, Pattern, Octaves, Gate, Swing, Chord, Strum: stay on the lid closed (Arp and Chord), which already follow the layer last open; with Own arp on they are the layer's own, as today.
- Its idle rules (Own arp off, arp off, Mode Kit, Chord Off, Voices outside Poly, Glide in Kit) move with the settings to the tab row's read-outs and the lid closed.

The envelope panel (ModulatorRow, Sources.cpp 1689 on): stays for Env 3, Global env, the LFOs and the rest. For Env 1 and Env 2 its contents move to the Amp EG and EG cards.
- "1 destination in Layer A" moves to the opened card's head, in dim after the name: "Env 1 · 1 destination". "Not used" when nothing; the targets stay in the hint.
- "Per voice. Always controls level." goes from the plate; the hint keeps it.
- The 340 by 92 picture stays for the chips that remain. On Amp EG and EG the card's 68 by 70 screen draws the envelope as the Amp card does today, Loop as a 1 px line, One Shot dashed (Screens.h 57 to 66).

The Modulation lane's chips: Env 1 and Env 2 go; the rest stays.
- Shown first: the chips the rules show today (used, kept, chosen), in today's order without Env 1 and Env 2. Env 1's "always shown" rule goes.
- The chosen chip by default: the first one shown (today "env1"). With none shown, nothing is chosen and the panel shows its folded line " Modulator: click a source to edit".
- "+ Add modulator": the Envelopes column lists Env 3 and Global env only.
- "Modulate with ›" (the knob menu): lists Env 1 and Env 2 first, as today.
- The Matrix: a click on an Env 1 routing's source opens the source menu, as today; nothing chooses a chip from the Matrix today, so nothing changes. "Show in the Matrix ›" unchanged.
- An empty Layer B: Amp EG and EG still show (as Amp and Notes do today); Sources and Filters keep their wide "+" tiles; no Env knob (no P1).

The tab row (Editor.cpp): Balance, Detune, Spread stay. The Layer B box shrinks to 112: "Layer B", its chain lettered to fit, "Edit" (q5). Its hint and `tab.other` stay.

The Pinned strip (PlayStrip.cpp): places, kinds, menus, notices stay. The free "+" gains pick mode and the drag; its hint changes (below). "Pin to knob ›" in every setting's menu stays.

The "+" tiles and their menus: stay, with the q9 words ("Saturator" under Shapers, "Distortion" among the effects).

The chain (PlayStrip.cpp 2093 to 2324): the "+" before a source becomes the combine mode's word while the mode is not Off; the crowded form's last step, slot codes, becomes the first three letters (q10).

The hint line, notices, the knob's box, menu heads, Matrix tags: words per q10 and q9 (lists below). The knob's box and the menus take the two lines (q12 A).

Idle rules (IdleRules.cpp): stay; their words name empty slots per q10 ("Filter 1 empty · add a filter"); the combine rules move to the block.

The closed lid (ClosedLid.h): unchanged; heights unchanged.

The MiniLab's card in hand: follows the selection, as today; the frame and number circles go on the card. Its screen words stay ("A · Ladder 1/2", "G1 VA"). Amp EG and EG can be the card in hand: their first 8 settings, as any card.

Keyboard and screen readers: the side tab takes the "More" spot's role (fold "More settings", expanded while open; Return or Space); the block is a group "Combine, VA 2 with VA 1" with the dot (toggle "On"), the mode (combo box "Mode") and Amount (slider); the five new tab-row read-outs are sliders as Balance, Own arp a toggle.

## The side tab

- 14 wide, the card's height (114), on the card's right side; the card's right corners square, the tab's 6 round.
- Plate: Fresh `btn` #1d2026, Ice `floatGround` #eef3f6. A 1 px edge all round: Fresh `off` #8b8d92, Ice `btnEdge` #5d6d78.
  - Against the card and every lane colour: Fresh at least 4.51 (Filters lane), Ice at least 3.27 (the lanes). The plate alone is 1.11 (Fresh) and 1.14 (Ice) against the card, which is why the edge carries it.
- From the top, centred on the tab:
  - The count of hidden settings, Plex 600 9 in dim, y 6 to 18 (Fresh 6.62, Ice 7.79 on the plate).
  - The sign, a chevron 5 by 9, 1.6 wide in the ink, its middle on the knob row (y 58, offset 0): "›" shut, "‹" on an opened card (13.09 and 13.10).
  - The pin square, 13 by 13 at y 80 (the knob names' top, offset 0), filled with the plate: the lowest knob number pinned among the hidden settings.
  - The modulation dot, 5 across with a 1 px edge in the plate, centred at y 101: the ring colour of the largest modulation on a hidden setting.
- q2b's ring: 2 px in the ink inside the edge; the square and the dot are drawn over it.
- No tab on a card that hides nothing; its 14 stay empty at the lane's end.
- Target: 14 by 114. The 24 px circle round its middle starts where the last knob's 48 box ends (cardW − 5): 0 apart, so WCAG 2.5.8's spacing exception holds.
- Hint: "A · VA 2 · 11 more · mod: Pan · changed: Detune · pinned: Fine on knob 3 · click: open"; on the opened card "A · VA 2 · click: close".
- The lane room: every card that could show a tab keeps 14 (Sources and Filters: space = 878 − 48 when there is a "+" − 14 per card − 44 per combine block; effects: `effectsRow::fit`'s space − 14 per card; a very narrow card or one hiding nothing gives its 14 back).
  - Worst case, measured: Sources 3 + 3 + 3, Filters 3 + 3 + 3, effects 4 cards of one knob and 8 very narrow, as built in 0.11.0 (this line said 3 and 9 and left out the 14 a very narrow card gives back; today 12, 12, and 5 with 7 very narrow; D518 said this).
- WP33's lane-room rule (fork 1, the room left to the card showing fewest) stands, applied after the 14.

## The opened card

- Every setting the card has, in rows of at most 15, the rows balanced: rows = ceil(places / 15), across = ceil(places / rows).
  - 15 because 84 + 52 × 15 + 14 = 878, the Sources lane's card room.
  - One row up to 15 places (826 wide at 14); two rows from 16 (8 + 8, 514 by 198; 17 is 9 + 8, 566 by 198). Rows 76 apart, the second 8 lower, a hair line at 113 between, as today's unfolded card.
  - Every effect (at most 12 places) opens in one row, at most 722 wide.
  - Why one row first: a one-row card covers only its own lane (0 px into the lane below); EG in one row ends 12 above the Modulation lane, where q6's two rows of 9 covered 7 of the lane's knobs.
- Place: its top on the card's top. A Sources, Filters or effects card grows right from its left edge and moves left to end at its lane's card edge (918, or 1260 in the effects). Amp EG and EG grow left, ending at 1260.
- The lowest it reaches: an effect with the Pinned strip open, foot 834, the hint line at 846 (12 clear); nothing reaches past the hint line, so no lift and no scroll.
- One at a time: opening a card closes any other opened card and the knob's box (as `Rack::unfold` today).
- Closes on: its tab, Escape (in `closeCards` after the knob's box, before Save), a press outside it and outside the knob's box, and today's `closeAll` and slot-change closers.
- Raised (q12 A), both looks:
  - Fill one step lighter, the menus' ground: Fresh #23262c, Ice #eef3f6.
  - A 1 px line inside: Fresh #d8d5cc, Ice #1f2a31; a 1 px line outside it: Fresh #0b0c0e, Ice #f4f8fa.
  - The float shadow as today (two copies 5 and 11 down, `floatNear`, `floatFar`).
  - The edge against all it lies over, the better of the two lines: Fresh at least 5.89 (off words), Ice at least 4.32 (the sources' arc) in r6's list; D519's list gives 4.27.
- The card's head shows the name and, on Amp EG and EG, the dim "Env 1 · 1 destination" / "Env 2 · 1 destination".

## Amp EG and EG

- Shut: Attack, Decay, Sustain, Release, the envelope screen, "Amp EG" (or "EG") with "Env 1" (or "Env 2") in dim; no power dot, no ×, no slot menu (as the Amp card).
- Amp EG opened, 17 places in two rows of 9 and 8, 566 by 198 at (694, 210):
  - Attack, Decay, Sustain, Release, Level, Pan, Pitch, Velocity, Times;
  - Delay, Hold, Atk Curve, Dec Curve, Rel Curve, Key Time, Loop, One Shot.
  - Velocity is `pX.env1.velocity` (Env 1's own); Level `pX.mix.level`, Pan `pX.mix.pan`, Pitch `pX.mix.transpose`.
- EG opened, 14 places in one row, 826 by 114 at (434, 340): Attack, Decay, Sustain, Release, Velocity, Times, Delay, Hold, Atk Curve, Dec Curve, Rel Curve, Key Time, Loop, One Shot. No Amount (q8).
- Loop and One Shot are knobs as on today's panel (Off / On).
- WP33's envelope point drags stay on the modulator panel's picture, so they serve Env 3 and Global env only; Amp EG's and EG's 68 by 70 screens take no drag in this release (into REVISIT).

## The combine block

- 44 by 114 in the card colour, between two source cards: 5 after the left card's tab (or the card), 3 before the next card. Combine and Amount leave G2's and G3's card places.
- Head line: the on/off dot at (4, 9), drawn as a power dot; the mode in a well 25 by 16 at (16, 6), Archivo Semi Condensed 600 10, centred.
- Amount, a 44 knob, its middle at y 58, its words at 80 and 92 (offset 0 against the cards).
- States, from `pX.gN.combine` (Off, Sync, Ring, FM, AM, Live):
  - Off: dot hollow, the word "Off" in `wellDim`, Amount pale; the chain shows "+".
  - Sync and Live: Amount pale, its hint "idle: Sync takes no amount · choose Ring, FM or AM".
  - Ring, FM, AM: all live.
  - A mode the type does not use (after a type change, a Noise left on Sync): the word and Amount pale; hint "idle: Noise has no Sync · click: Ring".
- The dot: Off ↔ the mode last set this session for that slot (after a load, the type's first mode). One undo step.
- The word: a click steps through the modes the type uses, never Off: VA, Chip: Sync, Ring, FM, AM; FM2, FM4, Wavetable: Ring, FM, AM; Grain: Ring, AM, Live; the rest: Ring, AM. The wheel steps too. Right-click: the menu lists Off and those modes. One undo step.
- Every type uses Ring and AM, so every source after the first can be combined; G1 has no block. If G2 is empty and G3 filled, no block is drawn and the stored mode stays, idle.
- Off stays as a block: measured, the faint "+" join instead (14 in a 22 gap) keeps the same knobs (two sources 5 and 5, three 3, 3, 3), and the block not moving the cards when switched on is worth more.
- The chain: the mode's word where the "+" is, no arrow, 600 11 at full size, 600 10 crowded; width 3 + word + 3 ("Sync" 29, the "+" 14).
- Words, colours: the mode on the well Fresh 15.29, Ice 13.89; pale 7.73 and 7.78.
- Amount can be pinned and modulated as any knob; Combine can be pinned (a choice, as `canPin` allows).
- Hint on the word: "A · VA 2 · Combine: Sync with VA 1 · click: Ring · right-click: menu".

## The Env knob

- `pX.voice.env2ToP1`, −100 to +100 %, default +20 %, whole percent as the DAW shows it; drawn from the middle.
- Second on P1's card (Cutoff's middle + 52, the same row; offset 0 against EG's row); it moves P1's first setting whatever type P1 holds.
- With a shaper in P1 it reads 0 % (a change to Crusher, Folder or Saturator sets it to 0 today, with the notice "Env 2 no longer moves it") and moves Drive, Bits or Fold.
- P1 empty, or a filter in P2 only: no card carries Env (Env 2 moves nothing, its fixed row leaves the Matrix as today).
- Env 2's ring on Cutoff stays; the Matrix's fixed row is the same parameter, so it stays in step.
- At the worst case P1 shows Cutoff, Env, Resonance; Mode goes behind the tab.
- Hint: "A · Ladder · Env: +20 % · how far Env 2 moves Cutoff · drag · Shift: fine · double-click: reset · right-click: menu".
- The knob's box for Env: as any setting; the box of Cutoff keeps its fixed Env 2 row ("fixed").

## The tab row's read-outs

- As q5 A draws them: Mode (Poly, Mono, Legato, Unison, Kit), Voices (1 to 16), Glide ("999 ms", "5.00 s"), Bend (0 to 24), then the Own arp lens switch (64 wide); the wells 22 high as Balance's.
- Behaviour as Balance's: drag 180 px for the travel, Shift 720, the wheel, double-click resets, Ctrl-click or Return types a value, right-click opens the knob menu (with Pin to knob ›). Mode's click also opens its list of five.
- Hints: "Layer A · Mode: Poly · drag · Shift: fine · double-click: reset · right-click: menu", with the idle words where a rule applies ("idle: Mode Kit").

## Pick mode and the drag

- A press on a free "+" that moves 5 px is a drag (the macro grip's `PressDrag` threshold); released before, it is a click.
- The click: pick mode.
  - The place lit (q1 A: a 1.5 ink edge, ink at 10 % Fresh, 14 % Ice); the lid opens if closed; every setting you can pin on screen gets a dashed ink ring (3 and 2.6).
  - Hint, standing: "Knob 3: click a setting to pin it · Esc: cancel".
  - A click on a pinnable setting pins it (one undo step, the notice "Fine pinned to knob 3") and ends the mode.
  - Layer tabs, the lid button and side tabs work during the mode and keep it, so a hidden setting can be reached.
  - Any other click, Escape, or a second click on the lit place ends it; a click on a control that cannot be pinned also says why: "Knob 3: Type can't be pinned" (4000 ms).
  - Starting pick mode cancels a waiting MIDI learn and the other way round; Escape closes pick mode first.
- The drag: the drag ghost as the macro's (22 high, at least 74 wide) reading "Knob 3", in the ink; the dotted line from the place; the pinnable setting under the pointer lit (the 2.6 ring); release on it pins; release elsewhere does nothing; Escape cancels.
- The free "+"'s hint: "Knob 3 is free · click: pick a setting · drag onto a setting: pin it · right-click: menu".
- A default on 5 to 8 has no "+" and keeps the menu only; a free 5 to 8 (its default pinned elsewhere) acts as 1 to 4.

## The words (q9, q10)

The rule: "<layer> · <name as the card shows it> · <setting>".
- The layer: "A", "B", or "Master" for the master's effects.
- The name: the type's shown name, numbered "VA 2" only when its group holds two or more of the type, in slot order (as `Rack::viewOf` does today). Groups: a layer's sources, a layer's filters and shapers, a layer's effects, the master's effects.
- A Grain effect in a layer that also has a Grain source: "A · Grain FX · Size" in these words; the card and chain keep "Grain". Measured: Grain is the only type in two groups now that Drive is renamed.
- An empty slot: "A · Source 2", "A · Filter 1", "A · Effect 3", "Master · Effect 2".
- The numbering moves into shared code (`src/interface`), since the Matrix data, the clipboard, undo names and `cardWhere` compute words there.

Strings that change, old then new (the places the inventory found):
- `CardView::where()`, Rack.cpp 317: "A · G1 VA" → "A · VA"; "Master · F2 Reverb" → "Master · Reverb 2". It feeds the hints at 1893, 1907 to 1911, 2031 to 2038, 2197, 2208, 2461, 3204, 3420, 3494 to 3498, 3618.
- The empty card's help and title, 2043: "G2: empty", "G2, empty" → "Source 2: empty".
- read_screen `says()`, 2514 and 2526: "G1 VA (open, 4 knobs …)" → "VA (open, 4 knobs, 11 hidden …)".
- The accessible title, 2542: "A · P2 Ladder" → "A · Ladder".
- The knob's box head, 4323 to 4337: "DETUNE  B · G2 VA" → "DETUNE  B · VA 2". `KnobBox::lookAgain` (4309) compares slots, not words.
- The knob menu's head, 4838: "A · P2 Ladder · Cutoff" → "A · Ladder · Cutoff".
- `describe()`, 5229 to 5244: "A · P2 Ladder · Cutoff: 12.0 kHz · mod: …" → "A · Ladder · Cutoff: 12.0 kHz · mod: …".
- The type list head, 5344: "G2 · Type" → "Source 2 · Type"; "Drive · Type" → "Saturator · Type".
- The type change notice, 5368: "A · G1 Wavetable: your file let go" → "A · Wavetable: your file let go".
- "Swap with ›" rows, 5472: "B · P1 Ladder" → "B · Ladder"; "Master · F2 (empty)" → "Master · Effect 2 (empty)".
- The slot menu head, 5477; the notices 5527, 5531, 5535, 6173: "Copied A · P2 Ladder with 1 modulation" → "Copied A · Ladder with 1 modulation"; "Cleared A · G1 VA" → "Cleared A · VA".
- The drag notice, 6563: "Swapped A · G1 VA and A · G2 Noise" → "Swapped A · VA and A · Noise".
- `cardWhere` (InterfaceModel.cpp 2322): kept for the DAW's remote control pages; a new panel wording for the notice "Knobs: A · Ladder, page 2 of 3" and read_screen's "outlined in ink".
- The undo name, InterfaceModel.cpp 1661: "Type G1" → "Type VA"; `stepNameOf` (SynthAudioProcessor.cpp 4283): "B · P1 Ladder · Cutoff" → "B · Ladder · Cutoff", the "A · " lead kept for `layerOfStep`.
- `pinTagOf`, `settingWhere`, `pinRowWords`: "Replace Macro 3 · A Ladder" stays in form; numbered names where two of a type.
- ModRoutings.cpp 56 to 109 `slotLabel` and `targetName`: "A · G1 VA · Detune" → "A · VA · Detune"; "Master · F2 Reverb · Damping" → "Master · Reverb 2 · Damping". `t.tag` and the MCP cell names keep the codes.
- Matrix.cpp 2851 and 2984: the tag box shows the name ("Ladder", "VA 2") coloured by the slot's kind, not by the code's first letter; the grid's type line above is dropped (it would repeat). The box head 760: "M · F2 Reverb" → "Master · Reverb 2". Refusals 2475 to 2501 follow `targetName`.
- SlotClipboard.cpp 340 to 360, 569 to 737: "Pasted A · P2 Ladder into B · P1" → "Pasted A · Ladder into B · Filter 1"; "Paste: B · P1 takes no Drive" → "Paste: B · Filter 1 takes no Distortion"; undo "Swap A · G1 and B · G2" → "Swap A · VA and B · Source 2".
- The chain, PlayStrip.cpp: chip titles and hints 2347 ("A · G1 Sample · click: scope and edit" → "A · Sample · click: scope and edit"); `pictureSays` 2587 ("A: G1 VA (Saw under it) + G2 Noise" → "A: VA (Saw under it) Sync Noise"); the off list 2101 ("A G2 Noise" → "A · Noise"); `placeWordsOf` 1741 ("Knob 1 · A · P1 Ladder · Cutoff" → "Knob 1 · A · Ladder · Cutoff"); `macroMoves` 2707 ("A · P2 Ladder Cutoff +40 %" → "A · Ladder Cutoff +40 %").
- The crowded chain's last step, 2262: slot codes → the chip's first three letters ("Sam", "Wav"), widest first. Measured, the fullest sound fits without it (606 of 612).
- Browser.cpp 912 to 1526: "For A · G1 Sample" → "For A · Sample"; "For A · G2 (empty)" → "For A · Source 2 (empty)".
- IdleRules.cpp: "P1 empty · add a filter to P1" → "Filter 1 empty · add a filter"; "G1 off · turn on G1" → "VA off · turn it on"; "no master effects · add an effect to F1" → "no master effects · add one".
- The Drive words: the card head, chain chip, the "+" menus, the type list and "Change type ›" rows, Editor.cpp 645's Layer B summary, the effects fold hint (Rack.cpp 3008 "Effects: Distortion, Reverb"), the chain's "bends" hint (PlayStrip.cpp 1563), pin tags, MCP `.type` words: the effect "Distortion", the shaper "Saturator". The crowded chain: "Dist", "Sat" (whole words leave line A 2 chips short of room; measured 606 against 612 with the short forms).
- MCP `set_slot_type` accepts the shown and the stored name.

Untouched: parameter IDs; the stored type names ("Drive" in banks and pins, V3BankTests 76); type choice strings as the DAW's value text; DAW parameter names (HostNamesTests), including "A P1 G3 To Cutoff" and its card name "G3 > Cut"; the remote control pages' names and ids; the MiniLab's screen and `trail()`; MCP map keys built from codes (`card.A.G1`, `chain.A.P1`, `matrix.cell.*`); sound files; the engine.

## Panel sizes

- 1280 wide. Lid open: 869 high, 941 with the Pinned strip (as today; q4 C keeps them). Lid closed: 539, 467 without the strip (unchanged).
- The hint line: 774 lid open (846 with the strip), 444 lid closed. Nothing drawn reaches past it (lowest opened card 834 against 846).

## MCP and read_screen

- `card.A.G2.arrow`: "side tab, 11 hidden (a click opens the card), pinned: Fine on knob 3, modulated: Pan (LFO 1)"; `.arrow.pin`, `.arrow.dot`. `.more` answers as an alias for one release (`map.addAlias`).
- `card.A.G2.opened`: "opened card, A · VA 2, 826 by 114 at 40, 210, 14 across, 1 row (its tab, Escape or a click outside closes it)"; its parts `card.A.G2.opened.knob.N`, `.opened.arrow`.
- `card.A.AMPEG` and `card.A.EG`: "card, Amp EG (Env 1): Attack 8.0 ms, Decay 500 ms, Sustain 90 %, Release 420 ms, 13 hidden"; `card.A.AMP` answers as an alias for one release; `card.A.NOTES` goes.
- `card.A.G2.combine`: "combine block, Sync with VA 1 (a click on .mode steps to Ring)"; `.combine.power`, `.combine.mode`, `.combine.amount` with its rings.
- `card.A.P1.knob.2`: "knob, Env = 20 % (pA.voice.env2ToP1, how far Env 2 moves Cutoff)"; P1's other knobs move up one number.
- `tab.mode`, `tab.voices`, `tab.glide`, `tab.bend`, `tab.ownArp`, worded as `tab.balance`.
- `macro.3.pick`: "free place, a click starts pick mode (the next click on a setting pins it)"; the drag tool from `macro.3` onto a knob pins.
- `chain.A.G2.join`: "join, Sync (VA 2 synced to VA 1)".
- `source.env1` and `source.env2` go; asked for, they say "Env 1 is on the Amp EG card (card.A.AMPEG)".
- read_screen, the rack block:
  - "Sources: Wavetable (3 knobs, 8 hidden), [Sync, Amount 50 % idle], VA (3, 11 hidden; pinned Fine on knob 3; Pan modulated), [Ring 40 %], Sample (3, 9 hidden); add.A.sources +".
  - "Amp env: Amp EG (Env 1, 1 destination): Attack 8.0 ms, Decay 500 ms, Sustain 90 %, Release 420 ms, 13 hidden".
  - "opened: card.A.G2, 14 across, 1 row, 826 by 114 at 40, 210" (replaces "unfolded: …", whose wording was wrong under 4 knobs).
  - "pick mode: knob 3 (Esc cancels), 42 settings ringed".
- read_screen, the editor line adds "Mode Poly, Voices 16, Glide 0.0 ms, Bend 2, Own arp off".

## Tests, failing first

- Panel: every card that hides settings has a tab with the right count, square and dot; a card hiding nothing has none; the worst lanes show 3, 3, 3 and 3, 3, 3 knobs.
- Panel: the opened card's size and place by the rule for every type of every kind (a walk of all types: rows of at most 15, inside its lane, above the hint line with and without the strip); one at a time; its tab, Escape (after the knob's box) and a press outside close it.
- Panel: Amp EG opens 17 in 9 and 8; EG 14 in one row; their settings are Env 1's and Env 2's parameters.
- Panel: the Modulation lane shows no Env 1 or Env 2 chip; "Add modulator" lists Env 3 and Global env; a new sound chooses the first chip shown.
- Panel: the block's dot, word, wheel and menu set `pX.gN.combine` as stated, one undo step each; Sync and Live leave Amount idle; no block before G1, none before G3 when G2 is empty.
- Panel: Env is P1's second knob, moves `env2ToP1`, reads 0 % after a change to a shaper; no Env on P2.
- Panel: the tab row's five read-outs drag, wheel, double-click, type and menu as Balance; Own arp toggles `pA.ownArp`.
- Pins: a click on a free "+" starts pick mode (place lit, rings shown), a click on Cutoff pins it, Escape cancels, a click on a type list cancels with its words; the drag from "+" onto Cutoff pins; under 5 px it is a click; MIDI learn and pick mode cancel each other.
- Pins: pointing at a pinned hidden setting's knob rings the chain chip, the other layer's tab and the side tab; the tab wears the square with no pointer.
- Words: the hint, box, menu heads, notices, Matrix tags and undo names per the list above (the tests the inventory names: EditingUndoTests 139 to 183, PanelTests 537 to 1194, PanelRackTests 638 to 3278, PanelLiveTests, InterfaceModelTests 1853 to 3399, MacrosSaveWheelsTests 55 to 87, PanelModelTests, SlotClipboardTests 111 to 145, IdleKnobsTests 542, MatrixPickTests, PanelLidTests, KnobStatesTests 901, McpServerTests 461 to 3456, TopStripTests 172, PanelKeysTests 1415 and 1643, StateRepairsTests 176); HostNamesTests, V3BankTests 76 and the MiniLab tests (InterfaceModelTests 981, 988) unchanged and passing.
- Chain: the fullest sound's crowded lines fit with "Sat", "Dist" and the mode words, no codes; a sound with Combine Off reads "+".
- MCP server: every name above exists while its part shows; read_screen's lines.
- PanelSnapshot, each with its `-ice` twin: `panel-tabs-worst`, `panel-card-opened`, `panel-card-opened-edge`, `panel-ampeg-opened`, `panel-eg-opened`, `panel-combine`, `panel-env-knob`, `panel-tabrow-voices`, `panel-pick-mode`, `panel-knob-box-raised`.

## WP33 and WP31

- The grown card and its large screen: go (the opened card replaces them).
- Fork 3, the unfolded card's width: goes (0.10.4 did not build it).
- The drags: the Wavetable screen drag stands (a still press selects the card, as today, since the screen no longer grows a card); the filter point and the sample marks lived on the large screen and go with it (into REVISIT, for a later screen); the envelope points stand on the modulator panel's picture (Env 3, Global env); the LFO trace stands.
- The pins' hover ring and hint order: built in 0.10.4 (D517); they stand. The fader square: not built; stands, in bundle 4.
- The meters passing presses: stands, bundle 4.
- Fork 1, the lane's room left: stands, after the 14.
- Fork 2, the amber rule: stands, untouched by this package.
- WP31's pins: unchanged; q1 adds pick mode and the drag beside the menu.

## Forks

### Fork 1: how wide is the combine block?

- A, recommended: 44, 5 after the tab and 3 before the next card.
  - Why: with q7's tabs, three sources keep 3 knobs a card (9 in the lane); 44 holds a 44 knob, the dot and a 25 wide well ("Sync" 20.7 wide).
  - Consequence: the mode word is in 600 10, tighter than q3's well of 32.
  - Side effects: the Amount knob's outer ring (45.6 across) passes the block's edge by 0.8 into the gaps.
- B: 60, as q3 C drew it.
  - Consequence: three sources show 2 knobs a card (878 − 3 × 14 − 2 × 8 − 2 × 68 = 684, 228 a card); two sources 5 and 5 either way.
  - Side effects: none; it is the picture the owner saw.
- No reference has a block between two oscillators with an amount; Twin 3 has a ring button between oscillators 1 and 2 with no amount, and Sync as a knob on the oscillator (fabfilter.com/help/twin/using/oscillators). One synth is an example, not evidence: the recommendation stands on the knob count.

## Settled, with the number that decided it

- The tab's edge: Fresh `off`, Ice `btnEdge`, at least 4.51 and 3.27; the plate alone 1.11 (q7's report) fails.
- Rows of at most 15: 878, the lane's room; one-row cards cover 0 px of the next lane.
- EG in one row: 12 clear of the Modulation lane, against 7 knobs covered by two rows.
- The lowest float 834 against the hint line 846: no lift or scroll needed.
- Off keeps the block: the faint "+" join keeps no more knobs (5, 5 and 3, 3, 3 either way).
- The chain's mode word without an arrow: the fullest crowded line 606 with it, 622 with q3's arrow, room 612.
- "Sat" and "Dist" in the crowded chain: whole words leave 2 chips short.
- Raised lines on every floating box: today's box edge is 1.42 at worst on Fresh (under 3 on all 6 lanes and cards); raised, 10.21.
- Pick mode keeps the tabs and side tabs working: a hidden setting can only be reached through them.
- Not taken: a tab on compact and very narrow cards (they never had "N more"); a tab that always shows (a card hiding nothing would carry a dead control); a Grain FX rename on cards (the lane already tells the two apart, only the hint's words need it).

## Where a picked answer did not fit, or collided

- q3 C with q7 C: with tabs, q3's 60 block leaves three sources 2 knobs each (6 in the lane, against 9 without blocks); fork 1.
- q3 A's "Sync →" with q9: the fullest crowded line is 622 with the arrow, over the 612; without the arrow 606.
- q9's "Dist" alone does not make the crowded chain fit: the combine words add 33 to line A (with "Drive" twice it is 616 against 612); "Sat", "Dist" and words without arrows together fit.
- q6 drew EG with Amount (15 places, two rows of 9); q8 moved Amount to the filter card: EG has 14, one row.
- q8 A with q7 C: at the worst case P1 shows Cutoff, Env, Resonance; Mode goes behind the tab.
- q4's picture rings the Ladder's Cutoff with a macro's ring, not Env 2's.
- q10 with the DAW: `cardWhere` also names the DAW's remote control pages and their ids; it stays, and the panel gets its own wording.
- q12 A's fill is the menus' ground already: the knob's box and menus change only their lines.

## Bundles

Four bundles, each one optimised Debug build, one test run and one commit, in this order:
- Bundle 1, the layout and the cards: q4 C's lanes, q6 A (Amp EG, EG, the Modulation lane without Env 1 and Env 2), q7 C (the side tab, the opened card's rule, Escape), q12 A on every floating box, q5 A's tab row, the lane-room rule with the 14.
  - First: it sets every card's width and place; the others take room in it.
  - Tests: Panel (rack, modulation lane, tab row, Escape), MCP server, PanelSnapshot (tabs-worst, card-opened, card-opened-edge, ampeg-opened, eg-opened, tabrow-voices, knob-box-raised).
- Bundle 2, the source and filter parts: q3 C's block and the chain's words, q8 A's Env knob.
  - After 1: the block takes lane room next to the tabs; Env adds a place to P1 the tab counts.
  - Tests: Panel (block, Env), the chain (TopStripTests), MCP server, PanelSnapshot (combine, env-knob).
- Bundle 3, the words: q10 and q9 everywhere, the crowded chain's last step, the Matrix tags, empty-slot words.
  - After 2: the block's and Env's hints use the names; the string tests are many, so they change once.
  - Tests: the word tests listed above, HostNamesTests and V3BankTests unchanged.
- Bundle 4, the pins: q1 A and C (pick mode, the drag), q2b A (chip, tab and side-tab rings, the square), WP33's fader square and the meters passing presses.
  - After 1 and 3: the side tab must exist; the hints use the new words.
  - Tests: Pins, Panel (hints, faders), MCP server, PanelSnapshot (pick-mode, pins-hover-strip, faders-badge).

## The sources checked online

- WCAG 2.2, 1.4.11 non-text contrast (3 to 1 for what identifies a control) and 2.5.8 target size (24 px, or the spacing exception): https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast.html, https://www.w3.org/WAI/WCAG22/Understanding/target-size-minimum.html
- A raised surface: Windows 11 gives a flyout a 1 px stroke with its shadow (https://learn.microsoft.com/en-us/windows/apps/design/signature-experiences/layering); Fluent 2 builds elevation from two shadows (https://fluent2.microsoft.design/elevation); Material 3 makes a raised surface lighter in a dark theme (https://developer.android.com/jetpack/compose/themes/material3).
- A device's extra view behind an arrow in its title bar: Ableton (https://www.ableton.com/en/manual/working-with-instruments-and-effects/); Cubase's sections open by an arrow left of the header (steinberg.help, the Inspector).
- Pick mode: Ableton's Map mode lights every mappable parameter, a click maps, Map again ends it (https://www.ableton.com/en/manual/instrument-drum-and-effect-racks/); Bitwig's routing button flashes and shades possible targets (https://www.bitwig.com/userguide/latest/the_unified_modulation_system/); Phase Plant's "+" then drag (https://kilohearts.com/docs/modulation).
- Combining oscillators: Twin 3's ring button between oscillators and its Sync knob (https://www.fabfilter.com/help/twin/using/oscillators).
- An envelope amount beside Cutoff, bipolar: Hive 2's "Mod Env" (u-he Hive user guide, read from search snippets only); Diva's cutoff modulation knob with Env 2 by default (kvraudio.com forum, unverified against the manual).
- The words: Ableton's Saturator, a waveshaper (https://www.ableton.com/en/manual/live-audio-effect-reference/); Bitwig's Distortion and Saturator devices (https://www.bitwig.com/userguide/latest/destruction).

## Could not check

- The tab's edge and the two lines in the real JUCE drawing at 125 and 150 % scale. Plan: bundle 1's PanelSnapshots at those scales, measured at 1:1.
- Each type's real place count against the rule of 15: the drawing's lists are approximations (sources have p1 to p12 plus their fixed settings). Plan: bundle 1's type walk prints the rows and widths for every type and fails past two rows or the hint line.
- The question pages are not committed (the owner's folder); the builder needs them as the drawing. Plan: the lead commits them, or the builder works in this checkout.
- Whether the tab is found without being told: a hands check with the owner after bundle 1.
