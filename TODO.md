# TODO

Open work only. What is done, and why, is in `DECISIONS_LOG.md` and the git history; decisions taken while the
owner was away are there too, each with every option.

## UX review of 2026-12-21

From `docs/design/ux-review-2026-12-21.md` (the expert player's seat); nothing is built until the owner names it for a release.
- Critical: Layer Mode, the split note, Key and Vel ranges and Velocity Split have no control on the panel, only host lanes.
- Moderate: the Euclid loops' steps and a learned chord's notes are shown nowhere (the screens left with D636).
- Moderate: Sample Start, End and loop are knobs over a 52 by 44 picture; no wide waveform with markers.
- Moderate: on small screens the fitted panel shrinks 10 px text; nothing scrolls.
- Moderate: learned MIDI controls have no list; only a count and Remove all.

Found while 0.30.0 was made (D638), not built:
- A pinned knob's host name follows its setting's rename; Bitwig and Live at load are said not to follow renames, so its lane may keep the old name until the project is reopened.
- The panel model's internal slot labels (`Gen 1`, `Shaper 1`, `Insert 1`, `Master 1`) and the type list's title `TYPE G1` still carry the old words; nothing on screen was found to show them.
- The MCP server's get_sound reply still names slots by their codes in its JSON keys (kept: tools read them).
- The engine map picture (`tools/site/build_engine_map.py`) does not show the host's modulation yet.

For 0.36.0, from the owner (22 December):
- Foldable strips: every lane of the Synth view (Sources, Filters, Mods, Fx and the others) folds and unfolds from a small eye icon at the bottom of its vertical name strip. The Mods lane's own eye panel (the tile with the eye and the arrow at the lane's left) goes; the lane's strip takes its job.
- The old checks that 0.35.1 broke on purpose (the Editor's word, a layer tab keeping the Matrix open) were deleted on 26 December; the tests that only left the Matrix by a layer tab now leave it by Synth.

Found while 0.35.0 was made, not built:
- The pop-up hint lacks the line on what a control does ("Where the filter starts to cut the highs."), which the drawing the owner called "very good" had as its second line: the build reuses the existing help texts, which have no such sentence. It needs one written line per setting; seen by the lead on `panel-0350-hints-knob.png`.
- The Voice LFO card's target reads "Amp Pitch": the Matrix's voice targets still carry the "Amp" names the audit (D663) marked as clashing with the layer's settings; seen on the same picture.
- A source card moved by a drag takes its Matrix routes along, but slot-numbered settings stay by number: the Ladder's "Src 3 > Cut" still means source 3 after a move.
- MIDI learn of Pitch bend and Aftertouch, drawn as new on `hints-midi-2026-12-23/` and marked "Not decided" there.
- The Sample's big screen: no right-click "Type a value" on a flag; the loop flags and Set loop work on library samples only (a recording plays its own loop).
- The arp's pattern screen (full view) does not show edited notes; the enhanced view's Notes lane does.
- The EQ card's small picture always opens the big screen; the drawing's rule of editing on the card while the points are 8 px apart is not built.
- The pop-up hint's place tag reads as the hint line does ("A · Ladder"), not the drawing's "A · P1 Ladder"; the SVF's Notch and combined modes have no hint picture.
- A learned control's range is dragged, not typed.

Found while 0.31.0 was made, not built:
- A retired Kick in source slot 2 beside another source loads with no pitch drop: Pitch 2, which reached slot 2 alone, is gone (`src/plugin/RetiredSources.cpp`).
- The live tap's record grew by 32 bytes for the envelope peaks; the engine's "record costs little" timing check read 67 us a block here once against its 60, and passed on the next run (a local timing check; watch it on GitHub).
- The kit's Mods card hair line is not checked against the app's 68 (the kit draws it from kit.css).

Left out of 0.32.0 on purpose (the owner's direction of 22 December), not built:
- A narrower window.
- Copy, Paste and the rest on the card's head (see the designer's wish below) and Tremolo stay where they are listed below.

Found while 0.32.0 was made, not built:
- A one-layer chain too full for its master effects in its row puts them in columns of two after the bracket, as with two layers, so no tile drops under 34; the drawing has no such case.
- Two master effects as loaded: at four knobs each they do not fit their half of the row (317 against about 296), so the second folds; worth a look with the designer whether the master half should start at three knobs.
- A card that already shows all its settings has its › dimmed, so its full view (the picture large) cannot be reached from it.
- Switches and choices that do not fit on a full view's head line are left out of it; none of today's cards reaches that, but a long type name could.
- Keep this size is still in the code (the slot menu, `Rack::toggleKeep`, the last pass of `hold`) though 0.32.0's clicks replaced it; take it out or give it a place.
- A lone effect's "folded by the lane" words can still show after a lane's "unfold all".
- Space on a folded card's Open in the keys test left the card folded once (PanelKeysTests): check the Open button's key press.

After 0.31.0: the designer's and the owner's wishes from their talk of 2026-12-21 (nothing decided; the owner names the list):
- Dynamic sizing of the cards: the panel is often half empty (most sounds have an empty layer B, the Voices row stands beside a lot of empty room). A design question of its own: research how other synths size and fill, then the designer's drawing.
- A place for Voices: its row in the Play view has much empty room beside it.
- Which layer is shown must be visible at a glance; today only the small Layer A / Layer B button says it. The owner: "always searching".
- The Init sound within easy reach; today it is a sound named Init in the Workshop bank.
- Copy and paste of a module is hard to find: it exists (the slot's right-click menu, Ctrl+C and Ctrl+V, `src/interface/SlotClipboard.h`), the designer did not find it and asks for it "at the top, in a right click", Paste showing when the copied module is of the same kind. The owner (2026-12-22): the same as Bitwig, a right-click on the card's head starting with Cut, Copy, Paste, Duplicate, Delete; Paste is offered only in the places where it makes sense; check first what today's paste does where the place does not fit (a filter onto a source). For the release after the layout one.
- A Tremolo effect: there is none (an LFO on Level does it today).
- The view buttons (the eye, Controls, Play, Editor, Keys) are unclear, the owner: one cannot see which is pressed or what they do; they are drawn as one joined strip, which reads as a choice of one, while each shows or hides a part and several are on at once. And the window grows and shrinks with no feedback. On the options page `docs/design/mockups/layers-2026-12-21/` as its fifth part; the owner's idea for the feedback: the window takes its new size in one step, then the part slides open inside it (closing: slides shut, then the window shrinks), so no host has to animate a resize.
- Layers: the owner's direction is D643 (B on demand, a lit layer button, no colour per layer, no side by side); the options page above decides the rest.
- Ranked down by both: MPE (nobody needs it), microtuning (too much work for now).
- A drawable modulator, moved up by the owner on 2026-12-22 ("we need to design the mod graphic thing"): the design job after 0.32.0, drawn on the new full view. Notes from the look at Bitwig 5 (Curves, Segments), Serum and Phase Plant: a small picture of the shape on the modulator's card, the large editor as the card's full view; points on a grid that can be made finer or switched off; double-click adds or removes a point, drag moves it, a handle or Alt-drag bends a line; tools to stamp steps and triangles; a looping shape (as an LFO) and a one-shot with a sustain point (as an envelope). The step modulator's grid exists; free points and bent lines are new in the engine and on the panel. The owner's choice (2026-12-22, D648): the editor works as Serum's LFO editor does: double-click adds a point or removes one, drag moves it, a handle in the middle of a line bends it, Shift draws steps on the grid, the grid size is typed. The owner: the same editing works on the card's small picture and in the full view; only where the small picture is too small to grab a point does it send you to the full view. Which knobs it replaces: only Shape (kept as a row of ready-made shapes to start from); Rate, Sync and Division, Delay, Fade, Phase, Retrigger and One shot stay, as Serum keeps Rate, Rise, Delay, Smooth and its mode beside a drawn shape, because those are turned, modulated and automated. The owner: not only the LFO. One shared way of editing a picture with the mouse, built once: the envelopes' points and curves, the step modulator's steps, a filter's cutoff and resonance on its curve, the EQ's bands; later perhaps the arp's pattern and the wavetable position. The knobs stay beside it where they are modulated or learned. The owner: each such part has a small screen on its card and a big screen in its full view, and the big screen is designed properly for its job per kind of part (envelope, LFO shape, filter curve, EQ), not one generic large view; shared are the mouse moves and keys, the head line and the close. 0.32.0's full views are the plain frame these replace.
- The arp against Bitwig's Arpeggiator (the owner asked on 2026-12-22; from Bitwig's manual, which is brief; ask the designer what he uses of it). Missing, the big one: values per step (velocity, note length, pitch offset), which make the arp a small sequencer; they would be seen on the Play view's step lights and edited on the arp's big screen with the shared mouse drawing. Smaller: 17 note orders against our fewer; three octave behaviours (stacked, flattened, the whole pattern per octave); one Randomize for velocity, timing and length; timing in milliseconds; MPE passed through. Ours and not theirs: Euclid with its trigger and note loops, Swing, Offset, the layers choice. From its screen, for the arp's big screen (described from knowledge of the device, not from a picture; ask for a screenshot): the lanes stacked on one step grid (pitch offset, velocity, length, and our Euclid rhythm as one more lane), drawn by dragging; the grid's end dragged to set the length; one scale knob per lane, to modulate and learn; the playing step lit, the same light as the Play view's step lights; the ordinary settings in a column at the side. From Serum 2's arp (from a tutorial; Phase Plant has no arp): a Pattern choice that opens a grid of steps against the held chord's notes, where one clicks which note plays on which step, with expression and glide per note; this is our kept pattern screen made clickable, "your own pattern" as one more Pattern choice. NOT DECIDED: the owner is still choosing which of these features and which of the two synths to follow; all of the above is what was seen, not a plan, and nothing is designed or built from it until he says. The lead's suggestion only: Serum's note grid on top, Bitwig's lanes under it, our Euclid rhythm as the lane of which steps play, no piano roll.
- The arp and the chord shown in the Play view (the owner, 2026-12-22, after the options in `docs/design/mockups/play-view-2026-12-22/`, none of which he took). His words in short: the chord's screen under the rows is useless since the chord shows on the keys; the Chord card's wide view is the old chord screen with Learn (in 0.32.0). For the arp he likes Bitwig's lanes: from the bottom note length, velocity, step skip, and above them the notes as dots as ours had them; "something similar", better looking, and he will show what he means. It is a new state of a card, a tall view in its own row that makes the row about twice as high ("a big view, but in a slot"); when the arp is shown so, its knob row goes and the controls sit inside the arp's screen; the Arp's normal card carries few knobs, all of them is the wide view. First design job after 0.32.0; wait for what he shows; needs velocity and length per step in the engine. The owner asked whether the tall view is only an arp exception: other candidates are the step modulator, the drawable LFO and the envelopes, a sample's waveform with its markers, a wavetable, the EQ's curve. Settled by the owner (2026-12-22): it is very different from the full view. The full view has completely everything and lies over the rows; this is "an enhanced view" that is there all the time, in its row. Call it the enhanced view. A first drawing is in `docs/design/mockups/arp-enhanced-2026-12-22/` (not committed); the owner: "enough to work on for a later iteration after 0.32"; its Voices row is not aligned with the rows above; the left half is today's knobs moved inside, where Gate beside a length per step and the Euclid knobs beside clickable steps overlap in meaning. The owner on the drawing: "very monotonous", give the lanes their own colours, the notes orange; the step on/off blocks are "enormous", make them a thin row of small marks; grabbing a velocity or length bar should give a small close-up to set it exactly, to design then. Settled for 0.33.0 (D655): the notes are a display only. The owner (2026-12-22): the Arp button stays in the title bar "for sure"; the card's Arp switch mirrors it. The owner asked how one gets to the enhanced view. The lead's proposal for the second drawing, not decided: an arrow points the way the card grows: › at the right edge for wider (as 0.32.0), a ⌄ at the bottom edge for taller, the enhanced view (⌃ to go back), only on cards that have one; no own mark for the full view (the owner: "it's already too many little tiny things"), the › keeps opening it after widening as in 0.32.0; the owner: one must always get back: ⌃ returns to the state before (normal or wide), Fold and › work from the enhanced view too, no state is a dead end, a folded card reopens as it was left; the drawing shows each state's way back; the enhanced view stays open once opened and is remembered with the sound.
- For 0.33.0, the owner (2026-12-22), one of its points: the navigation (Layer A, Layer B, Matrix, Play, Editor, Controls, Keys) moves into the title bar next to the logo, in a dark style that suits the bar, the bar's other parts shifting; the sound's name with its arrows moves to the right into the line of Balance, Detune, Spread, Glide, Brightness and Space, the sliders shifting; Save and Revert either as buttons by the volume faders, made less high, or inside the sound list as a richer drop-down. It frees the navigation row's height. Open: the buttons' dark style, where the name sits among the sliders, where Save and Revert go; draw before building. 0.32.0 keeps the row under the title bar. The owner's simpler way for the name (2026-12-22): the name box is left-aligned with the scope, so the six sliders close up to the left under the chain and the name box, Save and Revert move straight up into that line, under the scope and the faders, unchanged in form; measure whether six sliders still read in the narrower width. The owner on the layers in the title bar: the picked layer must be highly visible there, more than the other buttons; if all the bar's lights have one colour the layers drown, "especially in the dark, I'm scared"; the layers are the special ones, the other buttons' look can be thought about apart. The button in the bar and the picked row's plate on the strip should read as one thing. He is not convinced of the blue and knows no better colour yet: try a few candidates on the dark bar and the strip together, both looks, when the bar is drawn (done: the pale blue stays, D652). The owner read the small light on a layer's button as on/off for the layer; as specified it means picked, and a layer has no on/off today (it exists or not; its fader silences it). Open for 0.33.0, his to say: a real on/off per layer (hear A alone without losing B), by the small light on the button and the letter on the strip and in the right-click menu, with the filled blue button meaning picked; needs a setting per layer in the engine. The title bar's buttons sit in recessed groups as in the direction drawing (the owner's correction). Settled since (D653, D656, D657): the strip's bar with the sound's block under the faders and six wide sliders, names centred beneath at the pinned row's size. Also for 0.33.0 (the owner asked why the rows have a light): the strip's rows lose the lit letter of 0.32.0, its lamp and box; plain letters A and B, the picked one in full ink on the blue plate, a click on a row still picks it. The sound block's buttons in 0.33.0, the lead's choice on the owner's word ("up to you for 0.33, and we'll fix it later"; not drawn): the dark face of the name box and the title bar's buttons, light lettering, no outline, Save lit while the sound is edited. For the designer's corrections: the form of the sound block's buttons (arrows, Init, Save, Revert); the owner found the first ones not button-like, the raised ones "old Mac buttons", and left it.
- For 0.34.0 (the owner, 2026-12-22: "For 0.34, you can also put editable notes in the ARP"; and on the note orders: "No, the 17 things as well. Put it for the next release"): the arp gets all the note orders Bitwig's Arpeggiator has (17 patterns by its manual; check the list when it is built), added to the Pattern choice beside our own; list both, add what is missing. Together with it, the owner: the notes on the enhanced view's grid become clickable, an own pattern as one more Pattern choice (which held note plays on each step, as Serum 2 has; display only in 0.33.0, D655); needs rules for more or fewer held notes than the pattern has rows.
- Parked by the 0.33.0 builder (2026-12-22): the prototyping kit draws the Arp card's normal view only, not the enhanced view nor the folded one (the app's pictures panel-0330-arp-enhanced and -arp-folded show them); the factory bank file has no keys for the arp's step lanes, so every factory sound plays all 16 steps on at full velocity and length, as before; a card's right-click menu opened through the MCP server opens at the panel's top left, not at the card; at 175 % the Matrix and the modulation lane meet on a quarter pixel (723), where the margin reads a level or two darker for one row (0B0F11 on 0D1114; the editor's top at 265 since the navigation row went), measured, not seen.
- Parked by the 0.33.0 builder, editing on the picture (2026-12-22): the factory bank file has no keys for an LFO's drawn shape or Smooth (a bank sound loads them at their defaults); the big screens keep the full views' head line at 34 where the drawing has its hair at 38; the typed grid goes to 16 steps a cycle where the drawing said 32, as the shape has 16 lines at most.
- From the designer (2026-12-22, by message: "what do pan and pitch do on an envelope?"): on the Amp EG card the layer's Level, Pan and Pitch (the layer's transpose) stand under "Output" and read as envelope settings. For his corrections: name the card or the group so they read as the layer's (for example "Layer" for the group, or the card "Amp" with the envelope as its part), or move them.
- For 0.34.0, with the Layer card (D663): the audit of 2026-12-22 for settings under the wrong card or name, read from the code, not seen on screen; other synths from memory. Placement: Level, Pan, Pitch (`mix.*`) and the missing Fine go to the Layer card; the layer's fader and Level are two volumes in a row, keep one; Glide leaves the strip's bar (it is the picked layer's, and also on Voices); Env amount (`voice.env2ToP1`) is on the EG card as "EG int" and on Filter 1's card as "Env" even when filter 1 is a Crusher or Comb and it moves only filter 2 or 3: one place, on the EG card beside Target; the arp's Offset acts only with Euclid on: into the Euclid group as "Rotate"; Voices' Mode offers Unison but Unison Voices, Detune and Spread have no control. Names: the host's "Amp Level, Amp Pan, Amp Pitch" for the layer's settings clash with the Matrix targets of the same names, which are the voice's: "Layer Volume, Pan, Transpose"; "Velocity to Cutoff" (`velToP1`) moves filter 1's first knob whatever its type and never filters 2 and 3: make it follow every cutoff as the EG does, or name it for what it is; the bar's "Detune" and "Spread" are between the layers: "Layer Detune", "Layer Spread" as the host has them; the "FX send" fader is a dry/wet balance: "FX Mix"; `env1.velocity` is "Velocity" on Amp EG and "Loudness" on the Velocity card; `wheelToLfo1` is "Wheel" on the LFO and "Voice LFO" on the Mod wheel card; the envelopes are "Amp EG", "EG", "Env 1", "Env 2", "Env 3", "Layer env" by turns: one scheme; the EG full view's "Filter" heading over EG int and Target (Target can be Pitch); the full views' curves, Loop and One Shot under no heading, Velocity under "Scaling"; FM2 shows "Fine" twice; "Src 3 > Cut" is filter FM; the SVF's "Curve" is the SID's; pins drop their card's name so two read "Attack"; "Threshold" is the accent's; the arp's "Div" is its rate. Host settings with no control: `voice.glideMode`, `glideDown`, `drift`; `play.priority`, `unison`, `unisonDetune`, `unisonSpread`, `voiceSpread`, `glideLegato`; `mix.fine`, `mix.fx`, the key and velocity ranges; `part.mode`, `velSplit`, `velFade`; `masterGainDb`.
- For 0.34.0, the owner on the height page (2026-12-23): "Low row and tightened (Recommended)": the strip's bar becomes one low row of about 28 px and the slack goes as listed on `docs/design/mockups/layer-lane-height-2026-12-23/` (the fullest two-layer panel 987 px). In the row, by his words: Brightness and Space stay at the left ("if that's the only two, then let's keep them there for now"); the sound's name box right-aligned and as wide as the faders' plate, previous and next glued to it in dark as before 0.33.0; Init, Save and Revert left of it, "maybe in a little recess". Balance, Layer Detune and Layer Spread go to the Layers card, Glide to the layer's Voices card. Being drawn: `low-row-2026-12-23/`. His complaint there: the one-layer drawing showed the strip's tall tiles as empty boxes; the real panel shows pictures in them at three tiles; what the build shows at the narrowest tall tiles is being read from the code, and an empty tall tile there is a fault to fix in 0.34.0. One layer: the question was not answered; the lead's fill-in is the short lane with Output and Voices.
- For 0.34.0, the owner (2026-12-22): the version number to be seen somewhere, not on the panel itself; automatic, the real version (`BuildInfo.cpp` has it from the build's one version). Decided by the owner ("Okay, let's do that"): a click on the logo opens a small About box with the version, and the settings dialog repeats it at its bottom; in the plugin and the standalone alike, and readable through the MCP server.
- For 0.34.0, the owner (2026-12-22, "there's still stuff missing"): editing on the picture for the EQ (drag a band's point: sideways frequency, up and down gain, as Bitwig's EQ+) and for the step modulator (draw the steps' heights with the mouse, as the arp's velocity lane), with the gestures 0.33.0 builds (D661).
- For 0.34.0, the owner (2026-12-22): pop-up hints at the pointer, appearing after a short wait, in place of the hint line at the bottom ("I hate it that the hint line is somewhere else and I have to go scan for it"); a hint can hold more than one line (what it does, its range, what modulates it). Corrected by the owner (2026-12-22): the fixed hint line STAYS, the pop-ups come in addition, and a small button in the hint line switches the pop-ups on and off ("pop-ups will annoy advanced users"); the lead's fill-in: at the line's right end, lit while on, kept on this computer, on at first start. Goes with the parked help entry as the last line of every right-click menu. The owner: hints and help can hold small graphics, screenshots or other small things, not only text (for example a small picture of what the control changes).
- Parked by the 0.34.0 builder (D673): Velocity to Cutoff now raises a high-pass Ladder's cutoff too, so Clav Keys (and Tine Clav, with a high-pass second filter) get thinner at high velocity; re-levelled, not re-voiced. Ask the owner whether a high-pass should open downwards or be left out.
- Parked by the 0.34.0 builder: when the host changes the Mode while the one-layer big screen (the low row's More) is open, its Unison group follows only when it is opened again.
- The owner on the panel's big screens (2026-12-26): the big screen added for many components is wrong in many cases ("complete garbage"), right in a few. It is not a reference for the web UI trial and is not carried over to the page; each big screen is to be designed for its job before any is built there. His reason: not every component warrants one; where it holds the same knobs as the wide view it adds almost nothing. Only a component with something the card cannot hold gets one (the arp, the samplers, a picture to edit).
- Parked by the web UI trial's builder (2026-12-26): a blended value's short form (Saw>Pls 40%, 66 px) is wider than a knob's value line (56 px page, 58 px panel) and is cut on both; choose a shorter form in mainKnobs::shortForm.
- Parked by the 0.34.0 builder: GEMINI.md's versions sentence has none for 0.31.0 to 0.33.0; the engine map says 220 factory presets where the README says 219.
- The web UI trial's window sizing (2026-12-26): the owner picked "one size, the page fills it" but has comments and wants it worked on separately; nothing built. The black band under the Play view's keyboard stays until then. See D679 when logged.
- The web UI trial's Synth view against the C++ panel, read from both sides' code (2026-12-27); function the panel has and the page lacks, to build, the owner decides the order:
  - Built on the stand-in (2026-12-27): Fold and Open, the empty lanes' words, the Mods card (amount bar and its menu, its words without a route, Matrix, the power dot, one row), "+ Add modulator", a tile dragged onto a knob with the hint's "can't modulate", the rings' rest dot and reach, the mix block between two sources, the full slot menu, a card dragged by its head along its lane.
  - Left of those: "1 of 2" under the amount bar (it needs 99.5 of the Mods card's 94; the panel's knob top 10 against the page's head foot 20.5), the Matrix view showing only the chosen source's routes, "Open ›" lettered on a folded card (the page's folded card is its lamp and name; a click on it opens it), the 6 px driven dot on a folded card, the live dot on rings, the slot menu's keys and the effects' "Keep this size", the lifted card's picture (its name follows the pointer), the Amount knob's pale state at Off, Sync and Live (the synth's idle words, where it serves them).
  - C++ must serve for them: in the modulators topic each modulator's `source` (its sources::all id, the routes' source), its `idleWords` (Sources.cpp unusedWords), and per layer `addable` (columns of `{ head, items: [{ key, name }] }`, SourceStrip::addable in its four groups), with the added sources kept until the next load; actions `modulator.show { layer, key }` (SourceStrip::addSource), `route.add { source, id }` (the link's modulateWith code without route.made) and `route.reach { layer, source }` answering `{ ids }` (ModRoutings::reach for each setting); for the player's fold kept per computer as the panel's, a field in the view topic such as `folded: [slot codes]` and `view.set { card, folded }` writing ViewState cardSizes; for the live dot, each modulated setting's value in use per tick.
  - C++ must serve for the mix block, the slot menu and the drag: in the chain topic a source's `combine { setting, amount, modes }` where the slot right before holds a source (Rack.cpp blockBefore, combine::modesOf); `slot.menu { slot }` answering `{ head, rows: [{ key, name, dim, note, more, rows }] }` as Rack::showSlotMenu builds them (rule rows `{ rule: true }`), `slot.do { slot, key }` running its pick (clip::copy, paste, duplicate, cut, delete, copyAcross, reset, swap; "swap:<slot>" for a Swap with row) and saying its notice; `slot.move { slot, to }` (clip::move).
  - The big card and what opens it.
  - Look differences are the owner's pick per part, both shown: the Mods tiles' own curve in the source's colour, the fill under a picture's line, the Layer cards' pictures (need link data).
- Combining rows in the web UI trial (the owner's idea, 2026-12-26, he is still thinking): lanes share a row to free height for the rest, only in their drawn order, never unrelated lanes side by side. The page already has the means (`movesTo`, used for Chord on the Arp row; the Synth view's pairs). Wait for his word; the four comparison sounds in the stand-in are what he looks at first.
- Collapsing rows into a shelf in the Synth view (the owner's idea, 2026-12-26, not decided): a small upward chevron at the top of each row's title collapses the whole row; the collapsed rows' titles lie side by side in one strip, in the drawn order, each with a down chevron that brings its row back. This frees height on demand. Open and for a later talk with him: how the freed room is filled (a row's sizes: tiny, normal, perhaps a taller special view that may be what the big card becomes), and how this sits with the eye on a lane's title and with combining rows. Not for the Play view, which stays fixed. Sketch first.
- A sketch mode for the web UI trial's kit (the owner's idea, 2026-12-26), after the token layer: a labelled block part at the kit's real sizes and spacing tokens, and a window frame at the true shape with the real title bar, shown through the existing compare page, so directions are sketched in minutes before one is built in the real page. No editor, no layout language. First use: the Play view directions (`docs/design/mockups/play-directions-2026-12-26`, untracked).
  - The owner wants it as the standing way of working, in three steps: sketch (labelled blocks at true size), mock-up (the real page with the kit's real parts on the stand-in's made-up data, no C++), build (C++ serves the data, checked in the app). Each step only after the cheaper one is approved.
- The C++ facts generator serves the lanes' old heights (2026-12-27, the web UI trial): `designHeights::lane` 109 and `modulationLane` 158, from before 0.34.0. It must serve what the panel draws: `lane` 102 (ViewState.h tightLane), `modulationLane` 150 (tightModulationLane), and add `layerLane` 99 and `laneTopPad` 4 (Rack.cpp). The stand-in serves those now (shared/link-fake.js); in the app the page keeps 109 lanes until then.
- The web UI trial's Layer lane pictures as the panel draws them (2026-12-27, the look pass): Rack.cpp 1684-1770 paintLayer fills shapes in two colours, which the served lines (one-colour polylines, pictures.js) cannot carry. The pictures topic must serve per card: Output its level and pan (0 to 1); Range the layer's low and high key and low and high velocity; Voices the voices playing, the play mode and the Unison count; Layers both layers' key ranges, the layer mode and the velocity split. Then pictures.js draws the bars, dots, lit keys, the split line and the letters A and B.
- Not built in the same pass, for want of served data: the line over the player's keyboard range on the keys (KeysRow.cpp 1197-1209), the computer keys' letters on the keys (54-68) and a chain chip's quiet state (PlayStrip.cpp 4277).
- Redo the prototype pull-request flow with the designer after the kit and layout decisions (the owner, 2026-12-26): what he delivers (a sketch or mock-up page from the kit's parts, not a canvas export), his look kept in designer.css, what a pull request is checked for, an approved mock-up as the gate for a build. To be settled with the owner by pick lists.

## The owner's selection (D596, D597), the open list's head

Your own recordings are in 0.26.0 (D621). Left open:
- Parked from the writer's spec: a drop on the Wavetable card and on a source's "+" tile; Tune Auto for each file of
  a folder; reading note names of packs that call middle C "C3" (Serum 2, Logic).
- While a drop copies, "Copying…" is on the hint line, not in the card's name; the hovered card's name is not
  dimmed to the file's; files added with Add files are scrolled to but not lit; a drop is not added to Recent.
- The Add files button's system window and a real drag from Explorer or Finder have had no hands-on check.

Found while 0.26.0 was made (D621), not built:
- At a host block of 1 sample, an effect value moved by a fast LFO steps at each 32-sample piece in the effects that
  ramp across a block (Flanger, LoFi Mix, EQ, Pump, Grain Mix, Room Mix, Vintage Chorus Depth and Mix: -61 to
  -67 dBFS above 3 kHz, against -98 to -107 at a block of 64; Chorus and Delay, smoothed by time, show no step).
- Acid's second phrase keeps bursts above 15 kHz (-51 to -59 dB) from its resonant Diode with accent, before and
  after the 0.26.0 high-pass.

Left open by 0.26.0's runs (D623, D625):
- After a macro's click the hint line now and then showed its resting words on GitHub's machine in place of
  "Warmth moves 3 settings" (`tests/RepairPinsShadowTests.cpp`, macroClick). 0.28.0 logs it instead of failing
  (D630). Read without a cause found: HintLine::setNotice and poll (the 5 s are counted from the first frame that
  shows it), Board::catchUp, selectMacro, clickForMcp, hoverOver and hintDrag. Only three things empty a notice
  there: the 5 s running out, a drag starting, and PanelEditor::everyFrame when the program-wide ControllerSetup's
  "learn listening elsewhere" turns off (setNotice({}, 1)); the last is shared by every test in the process, so an
  earlier test's learn ending in that frame would fit. Next: the log line now names what it said instead
  (saysWhat); read it after a miss.
- The app test program runs in GitHub's Release build only inside the Sound runs; a UI release runs none, so a
  fault that only that build has (D623's filler bytes, in releases from 0.23.0 to 0.25.1) is seen late. An idea for
  the owner: the four app parts alone on GitHub before a UI release's tag, about 8 minutes each.
- The test program's exit prints the C runtime's leak dump: 9 blocks of 24 bytes without names, chained like
  JUCE's own per-thread list; not proven, and not known since when.
- The app test program printed a JUCE leak dump of nine 24-byte blocks at exit in 0.29.0's whole run, not traced: look at it with the next release.
- A hardware fader has precedence: its first touch takes the setting to the fader's place (the owner's rule, 2026-12-20). Under -60 dB a layer is switched off while Volume reads a number such as -63.7 dB; reading Off there is an idea, not decided.
- The own-recordings test group plays dropped files only with Tune Off: add a render with Tune Auto.
- A test instance started with COOLSYNTH_SETTINGS_FILE still seems to write the player's
  %APPDATA%/CoolSynth/plugin.options (its file time changed at 23:35 on 2026-12-19 while only such an instance ran):
  check, and bring it under the same rule.

Left open by 0.28.0's End (D630):
- A modulated End likely shows no moving dot on its knob: End is not in the live record. Add it there if the dot is wanted.
- End's idle rule misses a folder on Keymap whose files name no notes (it plays as Kit, each file to its own end).
- Nobody has heard End, nor seen its mark on the card's small screen at its own size.

Parked by the owner (2026-12-21), with the designer's note of 20 December: the arp's pattern screen (`ArpScreen`) and the Chord card's small keyboard left the panel in 0.29.0; their code and tests stay in the repository, unused. The designer is not asked to draw a place for them. The owner's idea for later: a view for a player who wants to see chords and the arp's pattern, perhaps a beginner's view, switched on in the settings. Later: delete them or bring them back; nothing to build until he names it.
- `ArpScreen` (through `ArpPattern`) still reads the old Euclid rotation inside; it knows neither Offset nor the note loop. Bring it up to date if it comes back.

Left open by 0.29.0's arp, chords and Play row (D636):
- The full levelling and click runs ("Sound runs" on GitHub) on the final tree, before the tag.
- A project saved with 0.28.0 opened in a real DAW: the automation lanes that need reconnecting by hand, as the release note says.
- The README's `screenshot-lid.png` still shows the old Play with the pattern screen: shoot it again by the README rules.

Left open by 0.27.0 (D626), built but not tagged:
- On the Mac the app test program fails in three places, none in the release's files: 'Ctrl+Z undid the load' (Playing without a keyboard (0.9.5), letters with Ctrl); the Prototyping facts' settings.json and FACTS.md read differently than the committed ones; '0.18.2: the faster panel, the same pixels', a Matrix list notch redrawn in place, 9583 pixels differ, three checks. The Mac's tests had not run for weeks.
- The Audio Unit is built and checked only on GitHub's Mac: auval passed there ("AU VALIDATION SUCCEEDED", aumu Csyn
  Tcpx; macos.yml run 50555272696 on 524b3ab8). Still the owner's Mac: whether Logic, GarageBand and MainStage list and play the
  unsigned Audio Unit, its programs in Logic's menu, its automation lanes.
- Nobody has played Quality High or the envelope follower by ear; the tests measure level, folding and clicks.
- With a follower moving a filter's cutoff, blocks of 17 and 256 differ in the last bits (under -120 dB), as they
  already did with a layer LFO on a cutoff: twelve modules restart a cut cell's ramp step from where it stopped
  (Module.h, rampLength). A step kept per cell would make any block bit for bit, but changes every saved sound's last
  bits at Standard: the owner's call (D626).
- FM and the sync lead fold no less at High than at Standard in the test's measure: FM holds its index under folding
  already, the sync lead's detuned voices sit off the harmonics. A measure that tells them apart is still to find.
- The Env follower's Input prints "This" and "Other" under its knob (the words are 60 and 66 wide, the knob 56); the
  hint line, the menu and read_screen keep "This layer" and "Other layer".

Left open by 0.25.0 (D617):
- The older prototype `prototypes/2026-12-13-simplified-layout` carries 11 part names that no longer exist.
- An opened card has rows of at most 13 knobs: check against the designer's next drawing.
- At 13 chips a row and three master effects the chain gives up its 14 px gap before the scope: ask the designer
  whether the gap or the 32 px chips give way.

Left open by 0.25.1 (D620):
- The two installer runs (over a 0.3.0 library, and fresh) are not done: an installer asks for administrator
  rights, the owner's hands.
- The keys against the designer's page: the key bed's corner is 4 where his is 6, the white keys keep a 2 px
  rounding, the black keys sit where JUCE places them and he draws them centred. The owner's choice, with a picture.
- The view switch sits at his places rounded to whole pixels (the alignment tests ask whole pixels).
- At 1.00 with the window at 150 % on a 1.75 screen the window comes out 1902 by 1477, about 1 % under 150 %.
- Nobody has played the new keys by hand.

Missing against the reference synths (read 2026-12-19, `build/research/gaps-2026-12-19.md`; at least two of Serum 2,
Pigments, Phase Plant, Diva, Hive, Twin 3, Alchemy and Ableton's Wavetable have each), nothing scheduled:
- MPE; microtuning with scale files and MTS-ESP.
- Drawable LFO shapes or an MSEG; parallel filter routing and routing per source; spectral or additive resynthesis.
- Simpler here than there: 4 factory wavetables without an editor or warp modes; effects in one row without
  parallel lanes or sidechain; 16 voices shared by both layers; no free tags or favourites filter in the browser.

Found in 0.23.0 (D596, D597), not built:
- Acid's first 20 ms sit 13 % off centre (under 20 Hz -14 dB of its first 100 ms; Basic Saw -31). Without its Diode
  it reads -22 dB, at Resonance 0 -21, so the resonant Diode adds most of it. The TB-303 has its coupling
  capacitors' high-pass of about 8 Hz in series with the ladder, raised with the resonance (Stinchcombe, as
  summarised on learningmodular.com and Patreon's "Patch ideas I learned while studying the TB-303"). Adding it to
  the Diode's LP changes every Diode sound and its bit-identity with 0.22.0's saves: a sound run and the owner's ear first.
- The MiniLab 3's Tap button (CC 109, after Ableton Live 12's MiniLab_3 script) has not been pressed on a device:
  a hands check.
- Filter Type automation by name: void. VST3 cannot remap a lane when a choice list grows (Steinberg forum topic
  201754), and CLAP already plays plain indices; the release note names the lanes that shift.
- A layer's load keeps the other layer's notes only when nothing else changes: a load that moves the kept layer's
  macros or the master effects ends the whole sound as before (the old unit kept for the other layer would double
  its CPU and its arp).
- The voice cost table (`VoiceCost.h`) gives the Diode 0.64 whatever its Mode; BP and HP cost about 1.4 times LP's
  filter time (16 saws through it: LP 0.14, BP 0.21, HP 0.19 ms a block over the saws alone, a loaded machine).
  A mode-aware cost, or 0.9 for all three, after a quiet measurement.
- The levelling tool's asks (Rain Chime -1, Spiral FM -0.5, Sea Pad +0.5 dB) were void in 0.23.0: alone with
  `--only` and four threads each keeps its master (-19.8, -20.2, -20.2 LUFS).
- The test program's child once hung at its own exit after every test had passed (the bank-wide guard alone, all
  cores busy): the main thread in ExitProcess, two pool threads in LdrShutdownThread, one new thread stuck in
  LdrInitializeThunk, the loader lock. Seen once in four runs. The supervisor's timeout is in 0.25.0 (D604); the
  thread started at exit is not found yet.

The recorded instruments' new packs (`build/library-0.24.0/upload`, never clean that folder): the installers and
download scripts take them since 0.25.1. Not done: a run of the installers once over a 0.3.0 library and once fresh.

Found in 0.24.0 (D596, D597), not built:
- The 13 new Museum sounds have had no side-by-side against a recording, as the older Museum sounds have; the owner's
  ear first, and a fit against a recording where one is approved.
- Tuba's low note (29, velocity 100) still rises 0.9 dB through its loop's join under the new crossfade (1.5 before);
  the other seven looped zones measured are within 0.71 dB either way.
- A resonant SVF swept open in 2 to 5 ms by its envelope (Odyssey Chameleon Bass at Resonance 0.7) flags as a click
  at the note's start; 14 ms is clean. An aside for the engine's click work, not a fault of the sound as written.
- A synced S&H on a free-running clock steps the filter at the very moment a stolen voice fades on a beat (2600
  Sample & Hold, 1.58x in the stolen-voice check): the sound starts its clock at each key since. An LFO lag (the
  2600's own lag processor) would let a free-running S&H stay; the engine has none.

Found while 0.25.0 was made (D604 to D606), not built:
- The block between two sources (the app's "combine", the designer's pink block): no well-regarded synth checked on
  2026-12-19 has a free-standing block there. Most put the setting on the source that is changed and name its source
  in words (Serum's "FM from B", Pigments' modulator switch, Diva's knobs on the oscillator); only FabFilter Twin 3
  has a button between two oscillators, for ring mod alone. Nothing on ours says which source acts on which, and
  "combine" is our own word. A design question for the owner and the designer: a control on the second source's
  card that names the first ("Sync to VA 1"), or his block with a direction on it.
- Open from D607: Odyssey Chameleon Bass's two bursts above 15 kHz (the resonant SVF swept open in 2 to 5 ms, above).
  The Oberheim sounds' stereo width stays as released, the owner's choice.
- The designer's title picture in the README: it has white letters on a transparent ground, so it needs a dark band
  behind it or a dark-lettered version from him; the owner will look whether it suits.
- A website for CoolSynth, the owner's plan for a later stage; a title wider than about 1,200 pixels there wants a
  larger or a vector export from the designer.
- Parked: a sound list that stays open in Play; the kit's light look file still drawing a round blue fader thumb.

Postponed, kept:
- F1 help and a manual link; beat sync in the app; the MiniLab's knob move arriving twice.
- A help entry as the last line of every right-click menu that opens a small help screen for the thing clicked (the
  owner's idea, 2026-12-19, parked by him).
- The hands-only tries; checks in a real DAW; everything for the Mac and Linux.
- The two timing-test items; profiling the heaviest sound; speed and memory, with kept pictures per tile.
- The instrument that bounces silent when it never fits the memory plan.
- Link or clock out, the guided setup's picture, loop points on a Sample card's picture, dragging an envelope's points.
- Behind everything else: the Pitch effect's Tune mode and formant.

Ideas worth a look (each with what would settle it):
- Factory sounds that ship with pinned knobs: a list of which would gain.
- The scope showing the whole unison stack: a wide sound shown both ways.
- An even share of room between effect cards: a picture of Fizz Melody.
- No rest dot for the connections the engine always makes: a look at a card.
- A notice that leaves the words for the control under the pointer: a picture during a notice.
- A chip click with the Editor hidden that does not grow the window: the owner's look.
- Endless knobs on a plain keyboard turning lists one step a click: a try with an MPK or a Launchkey.
- Fewer kept units for quick sound changes: a memory measurement.

Out: the six deep presets; distortion circuits, the amp and the cabinets.

## Controllers (D216, `docs/design/CONTROLLERS.md`)

Done on 2026-11-19, tested by the suite, not yet in a DAW: C1 (the README), C2 (the first eight parameters as the
panel's Home, the user's choice; gestures were already right), C3 (the duplicate-note filter), and of C4 the exact
drop, the channel-1 hint, the ready setup for both programs, the disconnect, the device-change notifications and the
busy-port fallback.

C4. The FL script linking by itself (D246). Found in FL on 2026-11-21: the first time FL learns the MiniLab's
    hardware ID (its answer to an identity request), it moves the MiniLab to a script that claims that ID, even from
    a script chosen by hand, and Arturia's own script claims it. Ours now claims the same ID besides the port name.
    Seen: ours stays linked across restarts and repeated ID answers; a choice stored in FL (generic, Arturia's, ours)
    is never changed at startup. Not seen: the first ID with both scripts claiming it, as FL keeps the learned ID
    where it could not be found (not in its registry keys or files) and the MiniLab's other ports do not answer. To
    check on a fresh FL (a new Windows account or a clean computer). Also to try: FL's own "Forward CCs to current
    plugin Port 10" script, which hands knobs to a plugin on port 10 without putting the controller on a port.
    Ableton (D247): Live now loads our control surface by itself, seen on 2026-11-21 with the slot emptied. Not seen:
    a MiniLab on product 0x220B (without Arturia's driver, likely on the Mac), where Live's own MiniLab_3 claims it
    too; of two user scripts Live took the first by name, and ours sorts before MiniLab_3, but whether Live's own
    scripts share that order is not known. The pads with the output port set: checked by the user's hands. The
    script now arms the selected MIDI track by itself, as Live's own controller scripts do.
    Macro names in hosts (D248): follow the sound in Live (VST3), FL (CLAP) and Bitwig (CLAP); Zrythm reads them
    once. Not seen: a reopened project in Live (needs a Live that saves), FL's VST3, Reaper, Cubase.
    Bitwig (D249): our own controller script takes the pads; with Bitwig's own MiniLab 3 script they launched and
    recorded clips. Not seen: which one Bitwig sets up by itself on a computer that never had its own.
C5. The CLAP build with remote control pages: done on 2026-11-19 on JUCE 9; seen in Bitwig on 2026-11-21 (every
    page listed, the open page following the panel). The Arp page's knobs read "Layer A ..." there: the arp's
    parameters were then named "A Arp Rate" and so on, like "A Glide"; since 0.29.0 the one arp's are "Arp Div" and
    so on (not looked at again in Bitwig, the user's choice).
    - clap-juce-extensions in `external/`, pinned at 6bde108 (2026-11-06, with its JUCE 9 support); the CLAP is
      `build/CoolSynth_artefacts/<config>/CLAP/CoolSynth.clap`.
    - The pages (`src/plugin/RemoteControlPages`): one per panel page, its four knobs, then Glide, Brightness, Space
      and the master volume; the host is told the open page, and told again when a slot's type or the layer changes
      the pages. An empty slot has no page.
    - The installer puts it in `C:\Program Files\Common Files\CLAP` (its own tick box); the release has a CLAP zip.
C6. Test per DAW: done on 2026-11-20 and 21 in Ableton Live and FL Studio (`docs/test-pass.md`): the duplicate
    filter, the stopped host's tempo, the layer menu at the panel, the MiniLab replugged, the MiniLab in FL with our
    script, the guided setup (C7), the panel at 175 % in both DAWs and at 125 and 150 % as drawn. Bitwig on
    2026-11-21: the CLAP pages, the macro names, the MiniLab with our script (D249). Left, for want of a host: which
    hosts call `IMidiMapping` (a logging build, Reaper above all).
C7. The guided controller setup, redesigned with the real interface (the user, 2026-11-21: it works, the flow is
    wrong). Back and Next on every step. Ask first what the controller has and what the player wants: a row of four
    knobs, a page knob, faders, pads (explain what the pads do here; they may not want them). Say what each control
    is for: knob 5 turns the pages, the most important for getting around the panel. Show a small drawing of the
    panel with the control being asked for marked (a red ring), and say where to look on the controller ("a row of
    four knobs"). The user chose on 2026-11-19 to do this later, after
    the coding left (D217). To try a build in a DAW without a release, make a
    test installer from the Debug build (from `installer`):
    `iscc /DAppVersion=0.3.0 /DBuildDir=..\build\CoolSynth_artefacts\Debug /O<folder> CoolSynth.iss`.

## JUCE, platforms and the next release

J1. JUCE 9.0.5: done on 2026-11-19 (D217). Everything builds, the CLAP too, and the full suite passes (562 s).
J1b. The JUCE 9 review round (D217): done. Fixed: the Save dialog's replace question (off the deprecated
    `showOkCancelBox`), a saved sound's path from a Mac project, CoolSynth letting go of a MiniLab as soon as its
    port is gone, the layer menu tied to the panel, the editor made the JUCE 9 way. Windows MIDI Services stays
    Windows' own, the user's choice. Left: the hardware and DAW checks, under C6.
J2. macOS, done by the user in a Claude Code session on their Mac. The plan, the Windows-only code and the user's
    choices (D234): `docs/design/MACOS.md`; the research: `docs/research/macos.md`. Apple Silicon only, macOS 13 or
    newer, AUv2, VST3 and CLAP, an unsigned .pkg into the user's `~/Library`, the instruments in `~/Music/CoolSynth`
    downloaded by the installer, sse2neon, Clang's default floating point, the audio-thread watch ported with
    fishhook, GitHub's Mac runner. CoreMIDI shares ports, so the MiniLab is never busy but its notes can arrive twice
    (the duplicate filter); its port names must be checked against `ml::isDawPort`.
    Done (D272): the first build (app, VST3, CLAP, both test programs), the three folders and plugin.options, the
    whole test suite passing, the audio-thread watch (fishhook), the unsigned .pkg (`installer/macos/package.py`), CI
    on every push (`macos.yml`) and the Mac in the release (`release.yml`). AUv2, with auval in the release's Mac
    job, since 0.27.0 (D624). Left, in MACOS.md's order: every room
    against Windows renders; pluginval and clap-validator; Logic, GarageBand, MainStage, FL Studio, Reaper,
    Bitwig (Ableton's VST3 loads, plays and shows its panel); sse2neon and the helper threads in the audio workgroup; the voice cap's costs on the Mac;
    the MiniLab; the knobs' wheel step with a Mac mouse and trackpad; the installer on a clean account.
    Paused on 2026-11-25 (D367) and back the same day (D369): CI on every push again, the Mac in the release, 0.7.0's
    Mac files attached. sse2neon and the helpers in the workgroup are built and wait in a `git stash` in both
    repositories on the user's Mac: with the helpers on, the suite hung in the click test "An instrument read in the
    background while an earlier sound rings"; find why before they land.
    Postponed on 2026-11-28 (D376) until everything of this version, the new interface (42), is finished. A release
    before then is for Windows only; whether it carries the app, the VST3 or both is decided when CoolSynth is
    releasable again. No Mac builds or checks are part of the interface packages; the code stays portable.
    CI: `macos.yml` by hand only, `release.yml`'s Mac job off (commit 03c7328 shows what comes back). At the next
    release the README's ".pkg for a Mac" line must say what that release carries.
J4. Linux, the user's computer since 2026-12-03 (D408). The findings, the build and the order:
    `docs/design/LINUX.md`. Builds with Clang (`cmake --preset linux`) and GCC; both full suites pass. Done: the MCP
    server's SIGPIPE, the library in `~/.local/share/CoolSynth`, the logs in `~/.local/state/CoolSynth`, the
    audio-thread watch, the helper threads (SCHED_RR 20) and the locked sample memory. In the releases since 0.13.1
    (D564): the app played through PipeWire with the MiniLab; the AUR package waits for the user's account. Left:
    the plugins in Bitwig or Reaper and every room against Windows renders; `coolsynth-instruments` (D565) is in 0.13.1;
    in the next release, the README's Linux line updated then; the
    instruments downloaded here and their tests; `CpuLayout::detect` and the flight log's memory reading
    (`/sys/devices/system/cpu`, `/proc/self/statm`); the wheel step; the 158 JUCE debug assertions and the leaked `ThreadPool` at the end of the main suite, against a Windows run.
J5. Since D584 a tag builds no test code on the Mac and Linux: their test builds are by hand only, `macos.yml` and `linux.yml` with Run CTest ticked.
J6. winget: postponed by the owner (2026-12-21). It needs a manifest pull request to Microsoft's `winget-pkgs` per release, `wingetcreate update --submit` in `release.yml`, and a token of the owner's as a repository secret.
J7. Homebrew is not used: a cask's download is quarantined, and casks that fail Gatekeeper (unsigned, not notarised) are disabled in Homebrew's main repository from September 2026 (https://brew.sh/2025/11/12/homebrew-5.0.0). The Mac's one line is `installer/macos/get.sh` instead.

## Sounds and effects

5. Next from the research on the user's reference artists (`docs/research/sound-references.md`): the Pitch effect's
   Tune mode and formant control. The stutter effect is built (D220); its three draft presets in Night Bus (Cut-Up
   Chords, Wheel Stutter, Glitch Pad) passed the user's ear on 2026-11-20.
6. The Museum: a hoover of our own is in since 0.24.0 (Alpha Juno Hoover, from published descriptions). The
   factory tone "What the" is decoded from Roland's bulk dump with the manual's table
   (`resources/museum-candidates/sources/alpha-juno-what-the.txt`); a candidate converted from these numbers (D104)
   and the user's side-by-side are still open. The Juno-106 patches still have no
   free factory data (Roland sells its 128 for its own plugin; the dump format is documented, ST-Log, June 1989).
7. The wine glasses as a source for the Grain generator.
21. The ARP and Oberheim sounds (D229): the SVF's SEM morph is built (D233), and 0.24.0 has twelve of our own in the
    Museum, built from published descriptions. Left: fitting them against reference recordings the user approves, as
    every older Museum sound was; how is in `docs/overnight-2026-11-20.md`.
22. Six deep presets in the rooms (D229), made with the user one at a time (D235): I propose a sound with its idea
    and settings, the user hears it, we adjust, then the next.

## Engine

- The levelling tool (Debug, `--only Tuba` with `COOLSYNTH_LIBRARY` on the v0.24.0 packs) printed its line and then hung on two threads without writing its CSV; stopped after 10 minutes, the next runs ended normally (D623). Look at its exit if it happens again.
- For the 303 and 808 sessions (CoolSynth 0.21.0, D590, D593), no hurry from our side:
  - The engine repository is CoolSynth's engine only now. The 303, 808 and 909 code left its `main`; the last
    commit that holds it is tagged `machines-last`.
  - Each app carries its own engine. Your pinned engine commits keep building untouched.
  - Copy what your app uses from `machines-last` into your own engine first. The files, app by app, are in
    `docs/engine-handover-2026-12.md`.
  - Do not move your submodule pointer past `machines-last` before you have your copy: past it the TB-303, the
    Kick and the 808 kit's sources, the kit costs and the circuit watch are gone.
  - CoolSynth 303's `THIRD_PARTY_NOTICES.txt` has a stray Open303 line for the engine's `Tb303Generator.h`,
    which the 303 app does not compile.
19. Determinism and a processing budget (D222, D224, `docs/research/determinism-and-budget.md`): built on
    2026-11-19 as the user chose. Every preset renders the same bits fresh and after a reset, live and bounced;
    bouncing waits for sounds to load and never fades for load; the arps' New Patterns switch; the test build
    watches the heap, locks, waits, sleeps and files in audio blocks; the worst-case cost test, the voice cap shown
    on the screen and the live emergency. Postponed by the owner on 2026-12-13 (D554), still open. ~~Set aside by the
    user for 0.7.0 (2026-11-25): Succession 808 after a reset
    differs from a fresh render from sample 18, by 0.0047 (the Kick's 808 circuit; likely solver state D341 to D347
    left behind); the determinism test skips its reset checks until it is fixed.~~ Overtaken in 0.21.0 (D590):
    Succession 808 plays CoolSynth's own parts and the determinism test checks its reset again. Left: the user's hands on the cap and the emergency (a heavy preset, a
    slow block size), and multi-core by layer if a single sound ever needs more than its share.
38. From the audit after 0.7.0 (D371), not picked yet: ~~the 909 fallback (D365's snap in `SlotParameters.cpp` acts
    only when the slot is already a Kick, and a loaded state sets `p1` before `type`, so a saved 909 Kick loading
    into another slot probably still plays the 909; no test covers it)~~ (overtaken: since WP14 F9 a slot's type is
    written before its settings, tested in `tests/LoadingReviewTests.cpp`; D553); Windows CI on push (only the Mac runs on
    push); the D368 entry claimed but never written; ~~`docs/architecture.md:84` still offers the TR-909; TODO 36 still
    says the 303 circuit replaces Open303 (D365 kept it)~~ (overtaken: the 909 and the TB-303 left CoolSynth in 0.21.0, D590).
39. The engine's test program crashed once at exit after the beat sync's last network test (two apps on the
    loopback): heap corruption before and after a freed block (2026-11-28, CoolSynth's Debug build, D371). Not
    repeated in two runs. A teardown race in the beat sync's network threads is the likely place; the 303 and the
    808 tear it down at every quit.
40. The 303's knobs, measured on the way to D372 (the user heard nothing in those recordings, so notes only): the
    app applies a knob's new value at once each block, no slew but VOLUME's; RESONANCE stepped moves the output by a
    small DC step at once (a pot jumped through its wiper's DC), CUTOFF and ENV MOD change smoothly. With the Devil
    Fish on, the app's note onsets carried a broadband click some 40 dB above the stock voice's at the same pattern,
    and the output came 17 dB louder, peaking at full scale.
23. Profile the heaviest sound there can be and optimise (`docs/research/profiling.md`). The user's choices (D235):
    Windows Performance Recorder and Analyzer, CPU first, before the Mac port so the Mac has a Windows baseline.
    A patch that fills everything (both layers, every slot at its costliest, sixteen voices, every effect slot),
    run by the test program calling `Part` and `InsertSlot` directly; faster without changing the sound, checked
    bit for bit.
11. Streaming from disk, for libraries bigger than the memory. Not chosen on 2026-11-19 (D215).
12. Not chosen on 2026-11-19 (D215). The recorder: the Play and Record pads (Stop ends every sound since D212). Its memory rules:
    `docs/sample-memory-and-tracks.md` (D162).
14. If the saw's -79 dB alias floor at A7 ever shows in a mix: a 6-point (quintic B-spline) BLEP, about another
    25 dB for two more samples of latency.
- For the 303 and 808 sessions: the engine's D588 commit (CoolSynth 0.20.0) adds DiodeProcessor (processor type 8, last in
  ProcessorTypes) and VoiceSettings::accentAmount, accentThreshold and slideSeconds (`Voice.h`, `Voice.cpp`, `Part.h`,
  `Part.cpp`); Part::kitNoteOn takes the settings now. A ProcessorTypes switch or a processor-type count needs the Diode.
  - At their defaults (accent 0, slide 0) a voice and a part play as before, sample for sample (V3DiodeAccentSlideTests),
    so moving the pointer changes no sound of theirs; a settings reader that copies VoiceSettings whole needs nothing.
- For the 303 and 808 sessions: engine f1b9ced (CoolSynth D582, 0.19.0, released inside 0.20.0) adds VoiceSettings::env2Target and
  wheelToGlfo1 (`Voice.h`, `Voice.cpp`, `Part.cpp`), both off by default.
  - At their defaults (Target on the cutoff, the wheel on Global LFO 1 at 0) a voice and a part play as before, bit for
    bit, so moving the pointer changes no sound of theirs; a settings reader that copies VoiceSettings whole needs nothing.

## Interface and code

- Found while building 0.22.0, not built:
  - Compare (the sound as saved against the edit) left out of 0.22.0 whole: it needs rules first for a save, an edit
    and Undo while comparing.
  - CLAP preset discovery left out of 0.22.0: clap-juce-extensions 0.26 has no preset-discovery factory, so it needs
    a change to the wrapper or a newer one.

24. Your own sounds (`docs/research/own-sounds.md`). The user's choice (D235): a full browser, filter columns,
    ratings, audio preview, My Sounds in the DAW's program list and CLAP preset discovery, one browser for sounds
    and samples (with 26 and 27). Mostly the real interface; the file work (Save versus Save as, an edited mark,
    Compare, metadata in the file) can come first.
28. Started on 2026-11-19 (D225): the app's MCP server, switched on in Prefs, registered with Claude Code. The
    `controller` tool (WP11, 0f69c70) sends a CC, a note or an endless knob's step on any channel into the
    controller input and says what it reached; `play`'s `controllers` moves the mod wheel; saving a sound goes
    through `saveSound.*`. Left: perhaps the plugins.
    The user's request: an MCP server in CoolSynth, so Claude can read and set the running
    app's settings (parameters, the slots' files, presets), read the flight log and play notes while guiding a test,
    instead of closing the app to edit its saved state. Off by default, this computer only (localhost), probably the
    app and test builds only. Check online how others expose a running program to MCP (a local HTTP or stdio server,
    JUCE examples, security), then options to choose from.
25. Tempo (`docs/research/tempo.md`). The user's choices (D235): a tempo set in the app with tap (a click, a pad,
    the MiniLab's Tap button) and the info row showing the tempo used (fixed); MIDI clock in with an Auto mode
    (its own tempo until clock arrives, the last tempo kept when it stops) following the tempo and the beat
    (Start, Stop, Continue, Song Position) as a DAW's transport does, the transport part switchable in Prefs; the
    tempo is the app's, kept through sound changes, a sound marked to bring its own (a format change). No clock
    out or Link for now: they wait for the app's own transport (item 12). In a DAW the host's tempo still wins.
    - ~~The app's tempo with Tap, kept through sound changes, the host's in a DAW~~: built in 0.9.5 as D474 option A
      picked (TAP 8 before the top bar's tempo, which works as a knob; kept on this computer); "Tempo (0.9.5)" and
      "MCP server (0.9.5): TAP ..." hold it. ~~Left: the MiniLab's Tap button, MIDI clock in, the per-sound tempo
      flag~~: built in 0.23.0 (D596, D597); the Tap button's hands check is in the head list.
30. Left CoolSynth with the Kick in 0.21.0 (D590, D593); what is open below belongs to CoolSynth 808. The Succession bass drum. The Kick generator is built (D232) and Succession 808 drafted in Engine Room. The
    user changed the night's choice (D235): Werner's full circuit model of the 808 in wave digital filters. Built
    (D236): the full circuit with its envelope generator, our own root for every element (chowdsp_wdf not needed),
    the resonator's capacitors scaled with the key, within 2.5 % of ngspice renders and close to Fischer's
    recordings; Succession 808 levelled again. The user's ears passed the 808, the 909, Modern and Succession 808
    (2026-11-21, "amazingly good"). Left from D236: oversampling for the hardest Shape. The 909 is its circuit too
    (D237, built D238): the whole drum from the service notes, within 1 % of ngspice stage by stage, R8 read to -15 V (D239), checked against shoreline and
    mw909 (D240): Q8 a PNP switch and R495 give the real click, the triangle fitted near 4.9 V the real pitch and
    harmonics. Everything 909 parked by the user (2026-11-25): its cost pass and price (postponed until after the
    whole 808 in D241, kept in D250; its 33.3 % price stands) and its open items below. The largest saving found: since Q8 is a PNP the click circuit never comes to rest (its C11 test),
    though Q8 and Q9 are back at rest by 50 ms. Open: H2 6 dB over the real units', the noise clock, and a 909 hit
    after a reset differs from a fresh one from its first sample (found 2026-11-21 by `V3KickTests`; no preset uses
    the 909, so the determinism tests do not see it). For those checks, a third 909 the user found (2026-11-22): one
    unit's long takes per voice in a REAPER session from 2020, the kick also as its own accented take, knob settings
    not noted; filed (local, not in git) at `tools/references/tr909-reaper/TR909Sampled.7z`. The 808's
    gaps against two real units closed (D251, `docs/research/kick-808-recordings.md`): the trigger stage as drawn,
    the standard 1N4148, the voice's amp opening at once for the circuits, Decay down to VR6 = 0, Punch Time's glide
    (a bend beside Q43), C39 and the TONE taper fitted, made cheaper, Succession 808 kept and levelled. Left open
    there: both ends of TONE about 1 dB darker than the units, Audiorealism's slower and shallower sigh, Fischer's
    DECAY 0 shorter than the circuit's floor. Whether a model is right is measured, not asked of the user.
32. Left CoolSynth with the TB-303 source in 0.21.0 (D590, D593); what is open below belongs to CoolSynth 303. The TB-303 (D241, D242): built as a generator, rewritten from Open303 (the user's choice over our own circuit),
    accent on at velocity 100, slide by legato notes at the 303's 22 ms; the Acid preset on it (its hidden default
    Ladder taken out on 2026-11-21, so the 303 plays alone). Checked against
    published figures: Stinchcombe's filter response within 0.1 dB, the slide's RC, the square's duty, no
    self-oscillation. The user's ear passed Acid, its accent and its slide (2026-11-21). Left: a check against a
    real 303's recordings when an owner's turn up;
    whether the 303's own step sequencer (accent and slide per step) comes into the layer's.
    Its code made cheaper (the user, 2026-11-21), after the whole 808 (the 909's pass parked): priced at 1.36 % a
    voice but never optimised. First bit for bit (the quarter-band filter's 12 states by a ring index, not shifted
    each core sample; work fixed within a block lifted out), then whether a polyphase half-band in place of the
    twelfth-order elliptic is worth its slightly different sound.
33. Left CoolSynth with the 808 kit's sources in 0.21.0 (D590, D593); what is open below belongs to CoolSynth 808. The whole TR-808 (D241, D250), resumed after 0.5.0: all sixteen sounds from its eleven circuits, aimed at
    house use, each its full circuit as the bass drum is (ngspice stage by stage, then Fischer's recordings);
    researched: `docs/research/tr-808-voices.md`. Three family generators that fill one layer's three slots:
    808 Drums (bass drum, toms and congas, rim shot and claves), 808 Snare & Clap (snare, clap, maracas), 808 Metal
    (cowbell, cymbal and hats on six running oscillators). Each instrument at its General MIDI key, one circuit
    each, struck while it rings; the closed hat cuts the open.
    The bass drum's gaps: done (D251). 808 Drums: built (D252, D253), the Kit play mode, the toms and congas and the
    rim shot and claves as their circuits, within 2 % of ngspice (the rim shot 4 to 7 %) and of both units' pitch
    and decay (`docs/research/808-drums.md`). Left open there: at full accent every voice runs 1.1 to 4.5 dB over
    page 14's accented amplitude, the toms' pitch drop larger than Audiorealism's accented hits; no recording at a
    known accent level to judge it by; kept as drawn (the user, D253). 808 Metal: built (D254, D255), the cowbell,
    cymbal, open and closed hat on one bank of six oscillators, their envelopes within 3 % of ngspice and their
    spectra within about 1 dB (`docs/research/808-metal.md`); the cowbell tuned as both units (554 and 825 Hz).
    Left open there: the open hat rings 6 to 32 % longer than both units, waiting for the accent check below;
    unaccented every voice is some 20 to 35 % under page 14's amplitude. The accent check, the user's idea: done
    (D258, `docs/research/808-accent.md`): both sets struck at 4.5 to 5 V, a real 808's top accent (808 From Mars,
    page 14's ratios) at 11.5 V here, now the Accent knob's top in all four 808 generators; no earlier fit was a level
    effect. The open hat's decay fitted to both units (C60 8 uF, R134 82 kOhm), the clap's tail (C139 39 nF), the
    claves' low thump fixed (their own rest), the unaccented trigger raised to 4.7 V (where the units' read, and
    the rim shot's decay with them), IC20 fitted to both units' rim shot and claves pitch (R312 1.07 kOhm; the 1.7
    kHz ring's first 5 ms stay some 5 dB slow). Found and fixed: the overload rule cut whole Kit voices; it now
    takes a kit's quietest ringing drum, and CoolSynthRender renders offline (D258). 808 Snare & Clap:
    built (D256, D257), the snare as changed (173 and 334 Hz, as both units, no fit), the clap's four claps from
    IC23 and its reverb, the maracas; within 4 % of ngspice (the switching nodes by their envelopes) and of both
    units' timing and spectra (`docs/research/808-snare-clap.md`), with C140, C144, TM3 and IC21 as the user chose.
    Left open there: the clap's late tail 4 to 12 dB under both units after 120 ms (above); the accented snare's
    2.8 dB over page 14 settled by the accent's top. The stock 808 Kit in Studio 1982: done (D260), every knob at
    12 o'clock and every Level full as page 14 measures, its macros Tone, Tune, Decay and Accent starting halfway.
    Found there: the whole kit's worst block 92 % of real time at 48 kHz in the Debug build during a dense fill (35 %
    on average), so live a fill may shed its quietest drum: the 808 kits' strike blocks to be made cheaper. Done
    (D262): the solver's analysis on plain pointers (the same bits, a sixth of the time) and the hats and cymbal on
    their tails 0.25 ms after the trigger, as the user chose; what a strike still adds is its pulse on the full
    circuits. Sixteen drums ringing at once stay over a block, struck or not (the overload rule's case).
    Each voice designed with the user (options) before it is built. The 808 Metal at 96 kHz: done (D259), the voices
    near 96 kHz at any host, so it costs there what it does at 48 kHz (29 % of real time, was 46); its five VCAs kept
    running and its cowbell at 100 nV, as the user chose. Then the 303's code made cheaper (32); everything 909 is
    parked (30, the user, 2026-11-25).
34. ~~Parked (the user, 2026-11-21): in the app, the computer's keyboard plays the piano keys, for people without a
    MIDI keyboard. The notes only, not the panel's navigation. The usual layout: a row of letters for the white
    keys, the row above for the black ones, keys for the octave and the velocity (Ableton's computer MIDI
    keyboard, Mixcraft's and Cherry Audio's Musical Typing Keyboard). Typed keys have no velocity, and many
    computer keyboards take only about three keys at once. It must stay clear of the keys the panel already uses
    (the arrows, Enter, Escape, Backspace, 1 to 8 for the pads), and in a DAW the host's own typing keyboard plays.
    To be designed with the user (options) before it is built.~~ Built in 0.9.5 as D474 option A picked (Live's layout,
    read by place, AZERTY too); "Playing without a keyboard (0.9.5)" and "MCP server (0.9.5)" hold it.
35. CoolSynth 808 (D263, D264): decided as a standalone app first, on the mockup's panel and Under the Lid, the
    engine moved to its own repository for both apps. Now: the specification `docs/design/COOLSYNTH_808.md`
    is approved; the engine is its own repository, `coolsynth-engine` (D265). The sequencer is built there (D266,
    `src/synth/StepSequencer`, its playback; the app's recording, chain keys, clock and handing it edits come with
    the app). The app is built overnight (D267): `tomcoolpxl/CoolSynth808` at `E:\github\CoolSynth808`, the panel,
    lanes, Under the Lid's board, projects, undo, MIDI clock in and out, recording, MIDI drag and a library of 56
    beats, tested offline. A MIDI controller works on it with CoolSynth's controller layer, ported (D268), on a
    first scheme after the user's sketch. A code review of it all is done and fixed (D269); from it, the engine
    now holds one layer for the 808 (D270: 150 MB instead of 707), and the controller has its own MIDI input
    (D271), still to be tried with a real controller beside a second MIDI source. The controller scheme stays as
    built and the library is a shelf with audition, rename and the Recycle Bin (D273); an audition comes in on the
    next bar line (D274). The whole library is heard by ear and okay, two beats fixed (D276), and 22 starter beats
    for modern genres are added (D277). Waiting on the user: their review of the app, and the controller input with
    hardware. The history below is the mockups' round.
    The 808 engine as a plugin of its own. Chosen: the 1980 sequencer plus a length and
    shuffle per drum, MIDI drag, per-step locks, flams and sub-steps, chance and conditions; a panel whose step row
    opens into a lane per drum, and Under the Lid (the live circuit, with the classic mods as trimmers) as the
    second view; own colours, four themes for the vector panel. Mockups: `docs/design/mockups/coolsynth-808.html`
    holds the vector panel, its lanes and two tries at Under the Lid in the four themes (no sound; its scope traces
    and currents are drawn, not the engine's): the first as boxes per stage, the second, asked for by the user, the
    whole board as one reduced schematic with the current moving on its wires and their voltage as a tint. The
    user chose the second to refine, with each drum complete on a click: the bass drum is drawn from its netlist
    with rails, ngspice's own currents and voltages on every wire (`tools/kick808/mockup_currents.py`), a time bar
    and a check of the drawing against the netlist. Every other drum is drawn the same way now (D278), each its own sheet (from
    `tools/tr808/*.cir`, each needing its own recording); the reduced board plays from the recordings too (D280). The realistic panel is still to draw. A UX and UI review is written (D283, `docs/design/COOLSYNTH_808_REVIEW.md`); three layouts follow as mockup views in the app.
    The name checked by the user and the line that says whose mark TR-808 is in the README; unsigned, as CoolSynth;
    the theme Charcoal (D366). The release itself after the 303's (D363).
    Since then (D307 to D329): themes, the own Options window, the panel and Under the Lid live from the engine,
    Lift the Lid with the CPU board, every sheet live in real time, the CPU sheet, the VST3 (tried in FL Studio),
    learnable drum notes. Parked, the user's asides and what was left, so none is lost (2026-11-24):
    Done 2026-11-25 (D357): the VST3 in Ableton Live and Bitwig, the Release build measured, the export's drum files
    from one render, the Load key's "01", FL's MIDI CC stand-ins kept.
36. CoolSynth 303 (D275): a third app, `tomcoolpxl/CoolSynth303`, the TB-303 as its circuit in `coolsynth-engine`
    on the 808's solver; the plan is `docs/design/COOLSYNTH_303.md`. The stock 1982 circuit, each stage within a few
    percent of ngspice, then the trimmers fitted to Din Sync's real unit (`tools/references/tb303-dinsync`, local)
    and the published figures; the BA662 as its transistors; the gate as Schmidt measured. It replaces the Open303
    generator (TODO 32) in CoolSynth once it passes. The netlists in the engine's `tools/tb303`: the VCO and the
    VCF are done and calibrated by page 7 (`docs/research/tb-303-circuit.md`, its netlists section; R110 and R111
    corrected to 22k). The envelope, the VCA (the BA662 as its transistors) and the whole voice (`voice.cir`) are
    done; against Din Sync's unit, with TM3 fitted at 0.35, each knob alone matches within about 1 to 3 dB and the
    accent's loudness within 1 dB after its first 25 ms; the square too, with C11 fitted at 0.82 uF; all 25 sets
    mostly within 1 dB but for set B's resonance at a quarter turn (open); the rail is 11.85 V, not 12. How it runs
    (D279): the VCO's circuits with the reset as an exact event and a polyBLEP; the filter's resonance loop in one
    solve; 192 kHz, then aliasing and cost measured and put to the user. The filter runs in the engine
    (`Tb303Filter.h`) within 1.5 to 5 % of ngspice, at about 40 % of one core at 192 kHz with the chord method
    (D281); it runs on a core of its own beside the other tracks. The VCO runs too (`Tb303Oscillator.h`, D290):
    pitch within 0.1 cent of ngspice, the saw's and square's harmonics within 0.3 dB, the square's shaper at 4x
    (aliases 72 dB down at the top note), about 25 % of a core. The envelope and the VCA run too
    (`Tb303Envelope.h`, `Tb303Vca.h`, D293): the VCA's output within 0.6 % of ngspice's. The voice runs at 96 kHz
    (D294, the user's choice), every stage as accurate as at 192 kHz, about 73 % of one core. The whole voice is
    wired (`Tb303Voice.h`, D295): within 0.01 cents and about 0.5 dB of `voice.cir`, and as close to Din Sync's unit
    as `voice.cir` itself. Next: the voice played by the step sequencer in CoolSynth (in place of Open303), then the
    app. The filter's gap against `vcf.cir`: done (D360), 0.4 to 1.1 % now (the 2N3904 stand-in's
    base recombination and Q21's Miller capacitance); Din Sync's row B left as the recording's cutoff knob. The accent:
    the 303's output stage built (D362), the recordings' flattened accents explained. Next: a validation report of all
    25 sets. Asides from D362: Under the Lid does not draw the output stage yet (and its stored recording predates it);
    the accent 0.7 dB loud at mid ACCENT, A5 and B5 at three quarters 2.5 to 3 dB quiet. The user's A/B against the
    real unit (2026-11-25, five sets): "very very very close"; set A1 the real one a bit sharper; C2's first moment
    differs (the note's start, D324; leave it unless clear). From the validation report (2026-11-25), parked by the
    user: the real note falls faster with ENV MOD high and CUTOFF low (10 dB in 86 to 148 ms, ours 117 to 425); ACCENT
    at a quarter turn adds up to 1.6 dB of accent where the real one adds almost none; the loudest saw accents (full
    ACCENT, rows D and E) 1 dB under the unit since D362's clipping (the 16k load fit). Done: the CUTOFF and ENV MOD
    knob curves (D364), the library's 12 sounds set anew so each plays as before. Released: 0.1.0 (2026-11-25,
    without CLAP); CLAP built since (D367, de961ae), for the next release. Asides: the 303 gives a DAW no parameters
    at all (VST3 and CLAP), so nothing can be automated from the host; its installer has fixed types (everything, app,
    VST3, CLAP), where CoolSynth's lets each box be ticked. Aside: a player's own saved sounds,
    the panel's default and Init still sit on the new curve (brighter at mid turns than before D364). Set C2's
    resonance at a quarter turn: closed by D324's track (within 1.3 dB). Asides found there: the accent's loudness
    over a plain note runs 1 to 3 dB above the real unit in rows C and E (E2 at 25 %: +6.6 dB against +3.6); the
    voice's 0.3 to 0.7 dB loudness gap against `voice.cir` in 5 ms blocks is not the filter's, cause not found. The interface:
    three layouts as mockups for the user to choose from (D296, D299, `docs/design/mockups/coolsynth-303-layouts.html`;
    the frame in `docs/research/tb-303-app.md`); the charcoal with the keyboard as buttons or a piano (2.1, 2.2, D300); its keyboard is the piano (D301); 2.3 spans three octaves, the step panel down to its locks (D302). The app's first working version on 2.3, in
    `tomcoolpxl/CoolSynth303` (D304); then MIDI clock in, Mods (the trimmers), Drag MIDI and a VST3 run by the host's
    transport (D305); the Devil Fish, on or off in the Mods panel (D309); Under the Lid, the whole voice live (D310).
    The listening pass against Din Sync's unit (D324): the note's start, RESONANCE's track and its loop fitted.
    Done on 2026-11-24: the MCP server (D332, port 47633); the Release build optimised as a whole (no faster for the
    303, kept to match the 808), AVX2 left out; the output's soft saturation (the user's pick); the Devil Fish swept
    through the server (D336): clean, Filter FM's direction turned over to brighten as Whittle's; a start-up crash
    fixed on the way. The library (D338): 30 original lines and 12 sounds on a shelf, built; the user judges them by
    feel. Tried in FL Studio: it loads and plays; Drag MIDI unproven (the user may try it by hand); playback
    started with a 118 % load spike. The rest's settle taken out of the note's first block (D340); left, each note's
    attack (85 to 90 % of a block, the first after rest some 105 %) on a steady 75 %. The user's pick: both, the
    same sound made faster first (the gate's edge, then the steady hot spots), then an accuracy setting as the
    808's. Done so far (D341): the solver's products the same bits and faster, the follower warm-started, the voice
    76 % to some 62 %. The research is in `docs/research/solver-speed.md`; the user picked all four offered (the
    explicit inverse, low-rank updates at the attack, a 1-ulp SIMD exp, SIMD across voices), each to be measured
    against the 10 pV reference, and warned that CoolSynth already has some parallelism. The user's rule: never
    throw a speed-up away; one that costs accuracy becomes a level of the accuracy setting, for all three apps; SIMD
    across voices (the same bits) goes in whenever it works. Done (D345): the -90.5 dB found against the reference
    was the pitch circuit's 100 nV (a 0.0005-cent drift); every 303 circuit now at 10 nV (-128.5 dB rms), the chord
    method's kept inverse on; the app plays the first line at 57.5 % of a core (74 % that morning). Done (D347): SIMD
    across voices, the same bytes, for the 808's toms (no shipped preset plays a circuit in several voices): only 3 to
    4 % off two or three toms, the Newton solve being most of a sample; the Newton solve in lanes left for later.
    Done (D346): low-rank updates at the attack, in Best (the first block from rest 8.9 ms to 7.85, as accurate);
    the 1-ulp SIMD exp built as a bench and kept, not used (0.7 % of the voice). Done (D349): the accuracy setting, Best
    and Light (the host's rate and 1 uV with the pitch at 10 nV: the app's first line 57 % to 33 % of a core, the
    top 1 to 3.5 dB down from 8 to 16 kHz), app-wide, offline renders at Best; in an options window of
    the 303's own as the 808's (Audio, MIDI, Panel, Export a placeholder; Host in a plugin). Done (D355): the WAV
    export on that page, as the 808's (pattern or chain, times, cut, ring or seamless loop, the dry voice as an
    option, the app's rate or 96 kHz); not yet tried in the running app or a DAW. Done (D359):
    one Rate key at 96 kHz; the 808's MIDI output keeper ported; the 303 and the 808 together by MIDI clock through a
    Windows MIDI Services loopback, measured, the follower in both apps now playing with its leader instead of a block
    behind; beside a busy program the 808 stutters (left as it is, written in both READMEs). Asides: the 303's MCP
    `playing` reads false while it follows a clock; its MIDI output's help promises the sequencer's notes, but only the
    clock goes out. For the 808 and CoolSynth: the chord method on their circuits (they use
    plain Newton), measured against their own tight references (the 808 done, D356: slower and less accurate there, left
    off; the measuring found its bass drum off at 100 nV, every 808 circuit now at 1 nV; CoolSynth's own circuits left). The Devil Fish further by ear if the user wants (it
    is ours, the name stays). The look (D348): the app found a bit bland; seven mockups on one page
    (`docs/design/mockups/coolsynth-303-redesign.html`): the app now, a redesign, the 808's four skins, and an
    all-silver TB-303 face with the 808's knobs; the layout kept. The user picked 2, the redesign, one look (no skins
    yet). Built in the app as mockup 2, straight from the mockup; checked on screen, the Mods panel too. Then (D350)
    its wonky spots fixed, and three layouts of the lower half mocked up (`coolsynth-303-relayout.html`); the user picked B, the inspector column, built. A press drawn as fast as the 808's (D351); the tagline and developer notes gone; a hint line and hover lights (D353). Themes (D352: Graphite, Silver, Steel, Olive) in the app, chosen in Options; an Init key; the library's audition fixed, ties drawn with their note (D354). Hover lights and hint lines in the dialogs too. Parked: the DSP load past 100 % now and then on the Devil Fish sounds (the user: later); the 808's library had the same audition fault as the 303's (D354): fixed in the 808 the same way (2026-11-25).


37. The beat sync (D361): in the engine, the 303 and the 808. Left: CoolSynth's own app (its standalone, through the
    same play-head path; its arps and synced LFOs follow); the Mac path compiled and tried; how close the sound lines
    up with a DAW (a cable loop from the outputs back in, or the user's sanity listen); the measurement's method (the
    plain median, or the quickest round trips).

41. A colleague's feedback (2026-11-28; they play FL Studio from a Novation Circuit, no keyboard controller): all
    six picks are built and tested (D373). Left, for hands, ears and eyes:
    - The colleague's answer: whether the keys stay on CoolSynth in FL with the Circuit's program-change sending
      off (or the channel's "Receive notes from"), and whether layer A is still lost then. If it is, a program
      change may be reaching CoolSynth (JUCE's VST3 program parameter calls `setCurrentProgram`): the test in FL
      through a loopback port and ignoring program changes were offered and not picked.
    - The kinds of the 139 sounds, given without hearing them: the user's review of `docs/sound-kinds.md`.
    - By hand in the app and in a DAW: a line built under Latch with a key twice; the Pitch and Mod strips dragged
      with the mouse; the search box typed in (Ctrl+F, Enter, Escape) with FL's typing keyboard on; the reverb's
      seconds on the MiniLab's screen.
    - Found on the way, not asked for: a saved sound of layer B alone still loads whole and empties A; ~~the arp's
      Ratchet, Ratchet Chance, Accent, Rhythm, Euclidean and New Patterns are on no panel page though the README
      names them~~ (0.29.0: Euclid is on Play; Ratchet, Accent and New Patterns are gone); on layer B the Layers page starts on "Copy B to A" and runs at one press; "Empty layer" cannot be
      undone and the player has no undo; ~~the strips do not follow a hardware wheel~~ (0.9.5: "Wheels (0.9.5)").

43. Faults found by the factory bank's review (`docs/research/factory-bank-faults.md`, D424), none fixed. Its
    library points (mono loss, abrupt one-shot ends) postponed by the owner on 2026-12-13 (D554), still open:
    - A host bounce does not wait for a library instrument that is missing or still short of memory: that layer
      bounces silent. The app shows a memory warning and the instrument stays missing until a restart.
    - The renderer prints "not installed" whatever the library's real reason is (here: too little sample memory
      with several renders at once). Batch renders: cap `COOLSYNTH_SAMPLE_MEMORY_MB` or run fewer at once.
    - Fixed (D426, 2026-12-04): FM4's blocker runs for every carrier, and the main output has a 5 Hz DC blocker
      before its soft clip. Under 10 Hz: DX7 E.PIANO 1's held C4 23 % to 0.2 %, Ladder Chords 9.4 % to 0.03 %,
      Prophet-5 Sync II 28.5 % to 0.16 %; the loudest 400 ms within 0.08 LU, 808 Boom's phrase 0.16 LU quieter
      over its whole length. Left over:
      - The 808's separated drums (D343) skip it, as they skip the clip: a separated drum keeps what the main
        loses under 5 Hz.
      - After it the levelling tool would lower Power-Up, Neon Brass and 808 Kit (gone since 0.21.0) 0.5 dB each (their test chords
        0.31 to 0.34 dB over -7.94 dBFS, peaks up 0.07 to 0.13 dB). Not applied: the brief named only the range
        rule, which no sound breaks.
      - The tool also asks Rain Chime -1, Spiral FM -0.5 and Sea Pad +0.5 dB for loudness, which D426 did not
        move (their renders' loudness changed under 0.01 LU).
    - The library's Tuba, Wine Glasses, Marimba, Recorders and Balafon have one channel 0.85 to 1.8 ms behind the
      other and lose 2 to 8 dB in mono: to line up when the library is packed, after the user has heard it.
    - Fixed (D426, 2026-12-04): Rust Bass got darker the harder it was played (the folder's brightness dips
      between 9 and 15 dB of drive). Its fold starts at 16 now: 108, 109 and 148 Hz at velocity 30, 80 and 127,
      was 67, 60 and 46.

44. Asked for by the user while answering the question views (D427), not now:
    - Going back to the sound as loaded with one click: decided, a Revert button in the top bar (D430); to build
      with package 10.

45. Found by the builder of D421, D423 and D426 (2026-12-04), not done:
    - The live tap's traces cost about 19 us of a tap-on block's 21.7; under 2 us needs the capture redrawn, not
      only the copy (`INTERFACE_ARCHITECTURE.md`).
    - The "Interface kit" frame timing depends on the machine's load: 5.75 and 6.18 ms in two loaded runs of
      five, 3.7 otherwise, against its 5 ms limit.
    - Warning C4458 at `SampleGenerator.h:343` (`backwards` hides a member).
    - CoolSynthRender with a sampled instrument sometimes writes its file and then does not exit, with several
      renders at once; batch scripts have to stop it themselves.
    - ~~A Wavetable card playing a user's own table still draws the factory frame.~~ It draws the table's own frame (0.9.6 bundle 7).
    - `Matrix::sourceColour` is private, so the rack cannot share it.
    - ~~The SVF's character modes are not shown on the screens, and its LP draws the ladder's LP24 curve.~~ The SVF draws its own response and its SID characters (0.9.6 bundle 6); its Clean HP stays for item 65.
    - Dialog shadows: the drawing's page uses 4 and 9 px, the app's float shadow 5 and 11; the app's was kept.
    - The unfolded card keeps the plate's edge (it is a card, not a box), and the typing box stays a set-in well;
      neither has the D421 box edge.
    - MSBuild left objects from before an engine header change in place (`PanelModelTests.obj` and some 150 others
      in the test programs and the plugin's shared code): "Routings" crashed on a processor of the old layout.
      Deleting the older objects fixed it. It happened again after a build that failed with C1060 (out of heap):
      the next build took that build's objects for current (`PanelTests.obj`, `Editor.obj`, `Screens.obj`), and
      Preferences, the live tap and a heap check failed. After a failed build, delete the objects older than the
      changed header.
46. Left by the same builder at the end of its batch (2026-12-04, D434), not done:
    - 808: the drums on their own outputs skip the main output's 5 Hz DC blocker (engine 7830345). For the 808
      session to decide whether those outputs need one.
    - Folded Reese, a key held 2 s and struck again while ringing: one click at 4.0 s, there before and after the
      re-attack fix. Given to the click-fix builder (`docs/design/interface-packages/ENGINE-CLICK-FIXES.md`).
    - The renders for D426's bank comparison came from a renderer with a few stale interface objects; its audio
      code was fresh. Not repeated.
47. Found by the builder who landed the bank (2026-12-04, D428, D432), not done. The click backlog, postponed by
    the owner on 2026-12-13 (D554), still open:
    - Basic Sine at 14 ms: its four-note chord from silence keeps one tick (-79 dBFS above 3 kHz) up to a 40 ms
      attack, clean from 50; its phrase and single notes are clean at 14.
    - TX81Z LatelyBass: a click at 1.2576 s of its phrase, a key struck again while ringing, 7.6 ms after the
      note-on, -43 dBFS above 3 kHz; any attack up to 20 ms keeps it. Traced (item 48): not the envelopes, the
      sound's own operator 4 feedback edge.
    - DX7 BASS 1 kept its 1 ms attack: it measures clean on today's engine.
    - Table Singer's Bright darkens the sound either way (its resonance leaves the table's top as the cutoff
      opens); left as it is.
    - The click scan of the landed bank (one phrase per sound) flags 21 sounds, all already in the click papers:
      the Atelier's Slap String, FM Scream, Dulcimer Rain and Mallet Clocks (SID Squelch is clean now), and Basic
      Arp, Dusty Mallet, Rust Bass, Moog Bass, 808 Kit, Pure Sub, 808 Boom, Wobble, FM Knock, Donk, Succession
      808, Euclid Pulse, Kalimba, TX81Z LatelyBass, Washed Poly, Tine Clav and Square Grit
      (`build/bank-land/scan.json`).
    - The app's tests fail on landed sounds in five groups (the full run of 2026-12-04, `build/bank-land/ctest.log`),
      all the Atelier's but Bowed Haze; none was loosened, each waits for a decision:
      - Settled (D436): SID Squelch +5.3, Vowel Whistle +7.9 and Hollow Bloom +7.3 dB with all macros up are louder
        by choice; the test names them.
      - Tamed (the click-fix builder): all macros turned full up at once while a chord rings clicked in Bowed Haze
        (1.56x), the Night Bus sound whose macro 4 the repairs turned down (its i2 amount 0.4 to 0.25). No engine
        step: its own roughness 20 ms into the chord, made rougher by Under (macro 2, the octave-down shifter) and
        Grit (macro 4, the drive) together. Grit now drives to 0.45 at full, not 0.5 (1.44x).
      - Tamed the same way: a note's start with the Time macro full up was rougher than the sound's own in FM Scream
        2.53x, Tine Weather 1.56x and Folded Wood 1.73x, each the sound's own (more FM index, a harder mallet, a
        coarser crusher). Each takes a line on its macro 3 (FM Scream less env3 on the index, Tine Weather a softer
        mallet, Folded Wood less crusher mix): 1.18x, 1.17x and 1.29x.
      - All four render the same samples at rest, with and without effects.
      - Fixed (engine 97e74b2): determinism after a reset. Mallet Clocks went on with the kalimba's next take (the
        layer's take count was never set back), Iron Choir's Chip noise kept the level it last put out.
      - The rack's compact bars: Sympathetic Ghost's layer A bar 1 has an empty name that reaches the sample's name
        "Steinway Grand".
    - The same run ended with a memory-leak dump of six 24-byte blocks after the last panel group; not known
      whether it is new.
48. Found by the click-fix builder (2026-12-04, `docs/design/interface-packages/ENGINE-CLICK-FIXES.md`, D430,
    D432, D433), not done; postponed by the owner on 2026-12-13 (D554), still open:
    - TX81Z LatelyBass's click 7.6 ms into a key struck again (1.2576 s of bank-land's phrase): operator 4's
      strong feedback turns its sine saw-like, with an edge once a cycle, and env3 holds the feedback up just as
      the edge comes. Struck 5 ms later the edge stays at 1.258 s; without the feedback routes there is
      none. The sound's own, -42.5 dBFS above 3 kHz with chunk "Envelope restarts" built (-43.0 before): bank work.
    - Folded Reese's click at 4.0 s (item 46) did not show on the batch's phrase, bank-land's Bass phrase, the
      reese brief's phrase or a key held 2 or 3 s and struck again, at engine 05465dc or after chunk 1; the phrase
      that found it is not on disk.
    - The rack's compact bars: Sympathetic Ghost's bar 1 has no room left for its name because the bar always
      letters the value whole (`Rack.cpp`, `lettered()`, the user's pick) and "Steinway Grand" is wider than the
      bar; a look or words choice (cut the value, a smaller face, a wider bar), left failing.
    - A glide set in the sound moves the pitch once a 32-sample sub-block at host blocks of 32 and over: a two-octave
      2 ms glide on a 110 Hz sine is -66.6 dBFS above 3 kHz there, -79.9 at a block of 1, where the chunk "Pitch
      moves" now slides at -79.9. Not in the paper; the same cut of the sub-block while it glides would fix it.
      Done: the second run cut the sub-block while it glides; its cells now count from the glide's start (TODO 49).
    - Note-start DC as built leaves a 220 Hz sine's first four cycles at -2.9 % (Tube 24) and -3.5 % (Folder
      Symmetry 0.5) of the peak, the 10 Hz blocker's own -1.7 % on the sine's first half-cycle included. Settling
      the odd part's DC fast too would reach -1.0 and -1.9 %, but on a pulse or a saw the even and odd parts' DC
      partly cancel: Reed Bark's start below 20 Hz rose from -35 to -30 dBFS that way, so it was left out.
      The Folder's start is reworked (TODO 49), the Tube's as built.
    - Seen while testing "Controller smoothing", for the paper's later chunks: at host blocks of 32 and over a pan
      route steps once a voice sub-block (-60.9 dBFS above 3 kHz against -86.9 at a block of 1, "Values held per
      sub-block"), an effect route once a 32-sample piece (-59.2 against -89.0, "Effect values without a ramp").
      Done in the second run: the pan ramps per sample (engine a31238f), an effect's values across each piece.
    - The app's "Panel: the live parts" group, run alone, passed every test and then stayed idle without exiting.
    - Factory one-shot zones still ending loud, now faded over their last 10 ms: 90 of 1324 end above -60 dBFS, the
      loudest -47.3 (Old Upright 31, FM Keys 35, Tubular Bells 16, the Cellos' pizzicato 5, Tubular Glock 2, Hand
      Chimes 1); of 890 looped zones, which reach their end only with Loop off, 39. To trim when the library is packed.
    - The app suite's stand-in instrument is a bare sine at full level from its first frame; under the Time macro's
      0.17 ms attack its start measured 6.7 times its own once the end fade took away the step at its end that had
      hidden it. Named, not judged, in that one check; the installed recordings measured 0.11 to 1.04 times
      (`build/click-fixes/tools/attack_start.py`). A stand-in that starts as a recording does would let it be judged.
    - Melting Carillon and Rolling Tines slide their bar's material while it rings; since chunk "Modal" the ring keeps
      the strike's level instead of following the slide (Melting Carillon's loudest 400 ms 0.63 dB up through its
      echo, Rolling Tines 0.2 dB): the sounds' designers may want to hear them.
    - The levelling tool after the batch (D153, not applied): no sound newly breaks the rule. It asks Sea Pad +0.5 dB
      (unchanged by the batch, asked before it) and, in the whole-bank run only, Dulcimer Rain -0.5 (its random
      arpeggio at -19.74 LUFS there; alone, three runs, -20.1 and no change). Within the tool's 0.5 dB rounding it
      leaves six presets' full-velocity range peak up to 0.25 dB over -2 dBFS (Mallet Clocks -1.75) and nine test
      chords up to 0.24 dB over -7.94 (Wire Hymn -7.70). CSV in `build/click-fixes/levels/`.

49. Found by the builder of the click fixes' second run (2026-12-05, `docs/design/interface-packages/ENGINE-CLICK-FIXES.md`,
    D438, D439), not done; postponed by the owner on 2026-12-13 (D554), still open:
    - FM4's wave change leaves the new wave's DC to its 5 Hz blocker (D426).
    - Ladder to SVF: a fresh SVF from rest, -96.9 dBFS, under the -90 floor.
    - The paper's shimmer test (40 dB in 10 s) cannot be met; the test asks a falling tail instead.
    - BlockRamp chosen over the paper's 20 ms one-pole for the flanger and the effects' values. Since TODO 49's
      leftovers a value the host moves glides a fixed 20 ms first; the routes keep BlockRamp and their depth.
    - EQ High at a block of 64 passes on the -90 floor only (-90.9; -106.9 at a block of 1).
    - The Pitch insert at a block of 1 (-61.6) is worse than at 64 (-70.4).
    - BD Level moving re-analyses the 808 bass drum's circuit every 2 samples (cost).
    - SVF drive stepping from driven to undriven at 0 dB (already there).
    - The Delay mode test measures above 3 kHz against the steady echoes, not the paper's largest step.
    - A gliding note's start moves more with the host's block now: Laser Lead at a block of 17 against 256, -32.5 dB
      in a 10 ms frame, before -58.5. A per-sample pitch ramp in every generator would keep the sub-block whole.
      Done: the glide's cells count from its start and are powers of two; Laser Lead at a block of 16 -32.0 to
      -71.0 dB, at 100 -40.7 to -59.4. At 17 its notes' starts stay at -32.2, as before the click fixes (item 50).
    - SampleGenerator.h C4458 (in TODO 45 already); CircuitWatch.h C4100 in the app test build.
    - Where the paper did not hold in Kill fades: the fade runs after the output DC blocker, which forgets on every
      silent sample (before it, the blocker's own tail went on past the fade, -81.0 dBFS above 3 kHz on a -18 dBFS
      sine); the cut unit fades by a raised cosine from its level, as the unit fade is linear (-86.1 against -104.6).
    - Stop's and the host bypass's 10 ms fade crosses into the next host block at blocks under 480 samples; the Stop
      legato test reads silence from the fade's end, not from the next block.
    - Bundle 3's first build ran out of compiler heap and MSBuild's CL task died in the app tests' project, whose
      dependency records then missed changed headers (a crash in ModRoutings::sourceName from stale objects); the WSL
      machine held 17.6 GB of the commit. Objects older than the changed headers were deleted by hand (TODO 45).
    - Layer mix moves pass the -90 floor narrowly: Solo's -100 dB on a 110 Hz sine reads -90.7 dBFS above 3 kHz at
      every block size (a linear 20 ms ramp's corners).
    - "Hosted VST3" run alone prints six 24-byte blocks leaked at exit (the plugin hosted in the test); the full app
      run of 2026-12-05 02:53 ended with the same kind of dump. Not looked into.
    - The sweep again found the Note-start DC chunk (D437, kept as built) giving a hard-driven Folder a low thump at
      every fresh note: Folder drive 30, Symmetry 1, into a ladder opens with a negative pulse 1 to 4 ms in, 3.6 to
      6.6 times the body, below 20 Hz -70.8 to -52.7 dBFS (the detector misses it, -99 above 3 kHz); at Symmetry 0.5
      each fresh note's start is about 8 dB brighter above 3 kHz (-73.7 to -65.9). In the bank only Rust Bass gains
      two small flags (-84.8, -88.0). c4 is clean, c5f has it (build/click-sweep/run_extra.txt).
      Done: the Folder's start is a weighted running mean over 20 ms; over the grid of drive and Symmetry the worst
      pulse 5.39 to 1.66 times the body and the worst thump 53.4 to 13.5 %, with a trade at drive 18 to 24 (item 50).
    - The sweep again: an arp's first step now plays at the key instead of the next grid line (64 flags moved by 7 ms;
      the bank's arps moved 25 to 150 ms). Which chunk moved it, and whether it was meant, is not traced.
      Done: no chunk moved it; D416 did (engine 080ef00, the key restarts the arp's clock when nothing is held),
      before the click fixes, and the first sweep's renderer was older. Meant, so left as it is.
    - The sweep's dropout test can no longer fire: the output DC blocker leaves gaps just off zero (LoFi 4-bit at -64
      dBFS, the Stutter at -60 to -89), so its 1,984 to 0 dropouts is not a fix; detect.py would need a near-zero
      rule. Done: a still run under -40 dBFS, alone within 50 ms; it finds a made 3 ms cut, exact or through the
      blocker, and on the bank only Basic Pulse's two equal pulses cancelling, there since the reference.
    - FM2's legato jump (-50.4 dBFS) stays as before: the high note's sidebands ending, not a corner.
    - The bank-wide guard's host knob test found the effects' values block-bound: `BlockRamp` (bundle 2) moves a value
      across the host's block, so a knob the host jumps at a block of 1 steps in one sample. On a held sine, above 3
      kHz at a block of 1 against 256: Flanger Depth -50.2 dBFS against -92.7, Room Mix -50.0 against -96.5, Grain Mix
      -51.7 against -97.9, LoFi Mix -47.8 against -94.2, EQ High -48.7 against -88.5, LoFi Bits -34.1 against -39.3,
      and the Phaser, Reverb Mix, Pump, Drive and Pitch insert a little; uneven host blocks (FL Studio's kind) fall
      between. The test bounds these eighteen at their measured worst; a ramp of fixed length carried across blocks
      would take them away, and it is the lead's to decide. Done: a fixed 20 ms glide carried across blocks; Flanger
      Depth -50.2 to -104.0, Room Mix -50.0 to -104.3, Grain Mix -51.7 to -102.5, LoFi Mix -47.8 to -102.6, EQ High
      -48.7 to -97.0; the test bounds 3 settings now, the Drive's two and the Pitch insert's Mix (item 50).
    - The guard's low band (the paper's first 20 ms' mean under 2 % of the note's peak) is about 2 % for a plain 110
      Hz sine on its own; 54 factory sounds read 2 to 22 % at their first note (Static Hit 22.4, Bedroom Bass 19.9, FM
      Knock 19.0, Reed Bark 17.3), written into the test as their own.
    - The levelling tool (D153) crashes at its default thread count (all cores but two) on this engine, twice in a
      row: an access fault in JUCE's FFT set-up inside the Pitch insert's spectral shifter (`PitchInsert::prepare`,
      `SpectralShifter::prepare`), on a pool thread, at once; with `--threads 4` it runs through. At chunk c9 the
      default ran. Likely memory per processor (each Pitch insert prepares its spectral shifters), not traced. The run
      on four threads asks nothing (0 of 201); within its 0.5 dB rounding six range peaks are up to 0.2 dB over -2
      dBFS (Mallet Clocks and Dan Tranh -1.8) and six test chords up to 0.24 dB over -7.94 (Basic Arp, Tin Lantern,
      Wire Hymn, Octave Wake, Tremolo Garden, Static Hit at -7.7). CSV in `build/click-fixes/levels_b4/`.
      Done: not a race but the commit running out, about 0.7 GB a job; the tool now takes as many jobs as the free
      commit holds, says how many, and writes nothing if a preset could not be measured.
    - D439's short forms cover the blends of Modal Material and VA Shape and the four list values only; any other
      setting whose values blend two names (the factory recordings' list, Glass|Choir|Strings|Air|Harp, in
      `Samples.h`) or a long choice not in the list falls back to D438's end cut on a compact bar.

50. Found by the builder of TODO 49's leftovers and D431's panel points (2026-12-05, engine 07cafa6, app 70a8244 and
    3afa869), not done; postponed by the owner on 2026-12-13 (D554), still open:
    - Done in WP10's run (2026-12-05): a voice's cells carry on across host blocks (Laser Lead's case passes at blocks
      of 7, 17, 100 and an uneven run), and so do the part's frames (the global LFOs, chaos, step and macros; Pressure
      Reese was 60 dB apart between 17 and 256); Room Size crossfades two rooms (it was a step), the bank-wide guard
      has a run of its own (GEMINI.md).
    - Pump Release reads -72 dBFS above 3 kHz at most blocks, -79 at 256 (its own ramp); logged only.
    - The bank-wide guard still bounds three host-moved settings at their measured worst: the Drive's Amount (-73.0
      dBFS), the Drive's Mix (-88.9 at blocks of 1 and 7, new with the glide) and the Pitch insert's Mix (-76.9).
    - The Folder's start trades: at drive 18 and 24, Symmetry 1 or -1, a 220 Hz sine into the ladder, the thump rose
      from 4.4 and 9.6 % to 13.3 and 13.5 % while the pulse fell from 1.47 and 2.93 to 1.12 and 1.16 times the body;
      a saw into the ladder still opens 1.6 times the body; Folded Wood's low band went from 3.0 to 4.4 %.
    - The levelling tool takes about 0.7 GB a job because every slot prepares every effect type, and JUCE's FFT set-up
      does not throw when its memory fails, so a short commit crashed it. Now it runs on what the commit holds (3
      threads here, 595 s); a lighter prepare would give it every core again.
    - detect.py's dropout rule stays quiet when the sound has still stretches of its own within 50 ms (Tape Bloom),
      so a gap there is missed; it flags Basic Pulse's two equal pulses cancelling, there since the reference.
    - The engine's block test holds the step only where the setting's own band is under -50 dBFS: LoFi Bits' crush
      is louder than any click it could find.
    - The levelling check after these (D153, nothing applied) asks nothing, 0 of 201. Within its 0.5 dB rounding six
      range peaks sit up to 0.2 dB over -2 dBFS (Mallet Clocks and Dan Tranh -1.8; Old Upright, Kalimba, Horn and
      Xylophone -1.9) and five test chords at -7.7 against -7.94 (Basic Arp, Tin Lantern, Wire Hymn, Octave Wake,
      Static Hit). CSV in `build/click-fixes/levels_b6/`.

51. Left by WP10's run, chunks 2 to 11 (2026-12-05, D441, D442, D443; engine c8344a3, app 7ea3dd9 to 7325831), not
    done:
    - ~~Picks for the user, in `OPEN-POINTS.md`: a levelled user file plays 6 to 12 dB below a library instrument in
      the same slot (keep -20 LUFS or a higher target for files); a switch for the levelling; instruments not
      installed listed or not; the Amp and Notes cards' lamps, which have no switch behind them and stay lit.~~
      Done: D445's -11.5 LUFS, D446's Normalize, installed instruments only and no lamp on Amp and Notes (cc1a48e).
    - ~~A load whose values all equal the current ones but whose sound name differs leaves no undo step
      (`ParameterUndoHistory::commitEdit` keeps a step only when a value or, since chunk 11, a file changed), so an
      undo does not bring the old name back. Older than WP10.~~ Done: a load that changes only the names is a step
      (cc1a48e, `SynthAudioProcessor.cpp`'s `namesBefore`).
    - ~~The list's rows keep their built names `row.N` where WP10 names them `list.row.N`; the row menu is
      `list.row.N.menu` as the paper says.~~ Done: `list.row.N`, `row.N` kept as a second name (cc1a48e).
    - "Show in folder" (`list.row.N.menu.Show in folder`, `browser.showFolder`) is read and pictured by the tests but
      never clicked, as it opens a real window. Stays so (checked 2026-12-06): no test may open a window.
    - The Sample card's Style list still answers by name; only its Sample list opens the browser. As `OPEN-POINTS.md`
      has it for chunk 11 (checked 2026-12-06).
    - ~~WP10's "Left from chunk 1" (the record's cost) was done in the 2026-12-04 round: 21.7 us a block, in
      `INTERFACE_ARCHITECTURE.md`'s budget; under 2 us needs the capture redrawn.~~ Done then.
    - ~~New compiler warnings in tests only: C4458 `name` hides a class member in PanelArpBoxTests, PanelSoundListTests and
      PanelBrowserTests, C4456 in McpServerTests; `mine` hides a member in `Browser.cpp`.~~ Done (cc1a48e); the
      warnings left in the whole build are in item 57.
    - CoolSynth 303 and 808 need a rebuild against engine c8344a3 (`Voice`, `Part`, `GeneratorSettings` changed); their
      pointers are not moved.
    - The levelling check at the run's end (D153, nothing applied) asks 0.5 dB of 3 of 201, all within its rounding:
      Dulcimer Rain 3.0 to 2.5, Tremolo Garden -2.5 to -2.0, Sea Pad 2.5 to 3.0 (the part's frames now carry on across
      host blocks). CSV in `build/wp10/levels/`.
    - ~~Read from the code by the drawing agent of `coolsynth-etched-questions-12.html` (2026-12-06), not seen in the
      app: with a file of the player's own chosen, the Sample card's chooser shows the Sample setting's own text and
      not the file's name (`Rack.cpp`, `RackChooser::refresh` reads `getCurrentValueAsText`). To check through the
      MCP server and fix.~~ Fixed in `Rack.cpp`.
52. Left by WP09's run, bundles 1 to 3 (2026-12-06, D444, D445, D449; app 0d14d18, 636daa3, 6bd0e58), not done:
    - ~~A very narrow card where one small knob can take the dragged source and another cannot is not drawn (D444):
      nothing is built for it, and the card does not light. Seen with Step Seq over the master's Delay, whose Mode
      takes nothing.~~ The knobs that can take it light, each with a ring (0.9.6 bundle 6).
    - A drag's frame in Debug at 175 % is over WP08's budget of 3 ms: a move 6.0 to 7.6 ms median, the board under
      the copy most of it, the drag's own drawing 0.3 ms. Not measured in Release. In `REVISIT.md`.
    - Not measured: a drag with every slot filled, and every knob in view modulated and moving at once. The drag was
      measured on Supersaw; WP08's live pass with every slot filled stays the nearest figure.
    - No picture of a ring being dragged: it draws the rings bundle 1 draws.
    - D445 answers item 51's first pick: a user's file now levels to -11.5 LUFS, the library's median loud note.
      The library itself spreads 20 dB (Vibraphone Bowed -21.09, Double Bass Vibrato -1.42); levelling the library
      is not this run's.
    - ~~The engine's warning C4458 (`backwards` hides a member, `SampleGenerator.h` 373) shows in every app build.~~ Done.
    - The end runs (app 6bd0e58; the engine unchanged, its suite not run): the app's suite without the bank-wide
      guard 685 groups, 0 failures, 1936 s; the guard alone 16 groups, 0 failures, 1309 s. The CRT's leak dump at
      exit (six 24-byte blocks) was in WP10's end run too.
    - The levelling check (D153, nothing applied) asks 0.5 dB of 2 of 201, within its rounding: Dulcimer Rain 3.0 to
      2.5, Bending Bowls 4.0 to 4.5. CSV in `build/wp09/levels/`. `build\try\CoolSynth.exe` replaced.
53. ~~Undo and Redo buttons in the panel (2026-12-06, D448). The panel's own history answers Ctrl+Z and Ctrl+Y, but a
    host may keep those keys for itself (Live does; FL and Reaper have a setting for it). Serum 2, Vital, Surge XT,
    Pigments and Phase Plant put Undo and Redo buttons in their own window. Not drawn, not placed: a look to choose
    by D449 when package 11's menus are in.~~ Done: curved arrows on the top bar before Panic, dim with no step,
    each naming its step; "Editing (WP15 bundle 3)" holds them.
54. Left by package 13's first pass over the papers (2026-12-06; 75bd55d, 7852e18, cfbb0b5), written ahead of the
    build in places.
    - Checked by package 11's builder (2026-12-06) and corrected where the build differed: the papers below,
      `interface-v3.md`'s tab menu, the knob's box, Controllers, the MiniLab and the MCP server; the README's
      Controllers; `minilab3-screen.md`; `CONTROLLERS.md`'s hosts. The four code points: Escape closes the box
      now (3c77812); the window's opening size and Save sound's one door are explained, unchanged, in WP11's "Found out, by the
      builder" (the 1082 is the drawing's 1075 with the two-line source strip);
      `WP11-hint-words-as-built.md` has package 11's words.
    - Confirmed against the code by package 12's builder (2026-12-06), with D446's picks and packages 11 and 12 built,
      and corrected: `interface-v3.md`, the README's panel, samples and controllers, `minilab3-screen.md`,
      `CONTROLLERS.md`'s "In a DAW"; the keys of package 12 added. The README's pictures are now the closed window
      and the open lid on Supersaw as it loads (`PanelSnapshot`'s `panel-readme-closed.png` and `-lid.png`).
    - Left: the README's Download chapter and its Mac lines wait for the release (D376).
55. Left by WP11's run, bundles 1 to 5 (2026-12-06, D447, D448, D449; app 3c77812 to 0f69c70), not done:
    - ~~`PanelEditor::showOptions`, the old panel's options menu with Save sound, is called by nothing: remove it
      with the other old parts.~~ Done: removed with `askToSaveSound`; `cpuSummary` stays, "InterfaceModel" tests
      its line.
    - The old navigation's screen and knob calls (`InterfaceModel::turnKnob`, `turnPageKnob`, `knobParameter`, the
      section pages) stay for the old parts and their tests; the controllers no longer use them. Remove with the
      old parts. `knobParameter` is removed (2026-12-06, no caller). `turnKnob`, `turnPageKnob` and the section
      pages stay: "InterfaceModel" tests them and `currentPage` feeds the MiniLab's screen. `turnMain`, `pressMain`
      and `back` stay: the MiniLab's browse knob (`ControllerInput.cpp`) and the MCP's controller tool use them.
    - ~~The editor's Up, Down, Page keys, Home, End, Enter, Escape and Backspace with the lid open turned the old
      model's main knob.~~ Done: with the lid open they do nothing at the editor ("Panel: the open lid's list keys").
    - A list setting turned by a relative knob needs 6 counts a step (D200); a tool's or a slow knob's 1 to 5
      counts move nothing and say "Nothing moved". As built for the MiniLab; look again if a plain keyboard's
      endless knobs feel sticky on lists.
    - ~~The engine's warning C4458 (`SampleGenerator.h`) still shows in every app build (item 52).~~ Done.
    - No picture of the MiniLab's screen: its lines are checked by text in "InterfaceModel" only.
    - The end runs (app 0f69c70; the engine unchanged, its suite not run): the app's suite without the bank-wide
      guard 718 groups, 1 failure, 1866 s ("V3 bank files" read the Times parameters at the offset from before
      D446's Normalize; fixed in 75df268, the group then passed); the guard alone 16 groups, 0 failures, 1395 s.
      The CRT's leak dump at exit is still there.
56. Left by WP12's run, bundles 1 to 5 and the papers (2026-12-06, D451; app 782abc5 to c7cd58c), not done. Item 31
    (screen readers for what the panel draws) is closed by package 12; what of it is left is here.
    - ~~The browser's list and filter columns as lists of list items: the browser keeps the keys itself and its rows
      are painted, so Narrator hears the dialog, not the cursor's row.~~ Done.
    - ~~The Matrix's list and grid as lists and lenses with names (`Warmth → A · P2 Ladder · Cutoff`); its rows' Tab
      into amount, Source, Scaled by, Curve.~~ Done.
    - ~~Each menu column as a group named by its head;~~ Done. `Modulate with ›` groups its sources with rules, not
      heads, so it has no group names yet (item 57).
    - ~~The knob's description: `Modulated by LFO 1 25 %, …` and the controller's knob number.~~ Done.
    - ~~The dialogs' painted lines as text elements: the guided setup's step and what to move, `Current:`, `Waiting
      for input…` and what was heard, Save sound's `Name already in use` and Replace's question; Preferences' rows
      as named groups (each choice says its row in its description for now).~~ Done.
    - ~~Announcements not built: a search's count, the controller's knobs moving to another card or page, the guided
      setup's lines, `Layer B: Supersaw` for a sound loaded into one layer (said as the name alone), the folds'
      `Effects row open` and the like (the lid alone is said).~~ Done.
    - ~~The scripted session of the paper's "The check at the end" as one exact list: the parts are tested one by one
      in "Panel: dialogs and announcements".~~ Done, in "Panel: the scripted session".
    - The end runs (app c7cd58c and 0a2a011's test change; the engine unchanged, its suite not run): the app's suite
      without the bank-wide guard 750 groups, 1 failure, 1882 s ("Interface kit": the slice from a kept image 6.33 ms
      against its 5 ms limit; alone it passes at 3.61 ms, a timing limit under the full run's load, kit code
      untouched); the click detector over every sound 16 groups, 0 failures, 1307 s. ~~The timings held to a limit
      take one median of nine~~ Done: they take the best of five such medians (`tests/PaintTiming.h`), the limits
      unchanged.
57. Left by the run after package 12 (2026-12-06, TODO 51 to 56), not done:
    - ~~`Modulate with ›` separates its sources with rules, not heads, so a screen reader hears one flat list of
      sources there; the Matrix's Source and Scaled by menus have their heads as groups.~~ Its four groups are named for a screen reader (0.9.6 bundle 6).
    - ~~A sound the list's cursor loads (D389) is not said, its notice included: a combination's `Supersaw uses both
      layers: A and B replaced.` shows on the hint line but a screen reader does not hear it while the row has the
      focus. In `REVISIT.md`.~~ Its notice is said (0.9.6 bundle 6).
    - ~~Warnings left in a whole build of the test program (2026-12-06), none new: about 100 C4458 `name` hides
      `juce::UnitTest`'s member in the tests (ClickDetector, Controller, Determinism, InterfaceModel, McpServer, the
      Panel tests); C4456 in Determinism, McpServer 907, PanelOldParts, PanelRack; C4458 in `PartParameters.cpp`
      535 and 547, `PlayStrip.cpp` 1204, `Rack.cpp` 1860, 3776, 4399, 4426, `Editor.cpp` 473, `Knob.cpp` 361; C4459
      `moreX` in `Rack.cpp` 1272 and 1726; C4456 in `PanelEditor.cpp` 854 and `SynthAudioProcessor.cpp` 3102; C4457
      in `Browser.cpp` 757; C4996 in HostedPluginTests; C4100 in PanelLiveTests 1026 and the engine's
      `CircuitWatch.h` 261 (the 808's board feed, left to its session); C4459 in the engine's `CircuitWdf.h` 275 and
      JUCE's `juce_SmoothedValue.h`. The engine's C4458 in `SampleGenerator.h` is fixed. Also a C4244 (int to float
      in a `std::pair`, MSVC's `<utility>` 274) from a file that includes `InterfaceModel.h`, seen when that header
      changed; not from `InterfaceModel.cpp` or `PanelEditor.cpp`, its source not traced.~~ Cleaned up in 0.9.6 bundle 8, but the engine's and JUCE's.
    - The old panel's parts still in the code: `turnKnob`, `turnPageKnob`, the section pages and `cpuSummary` (their
      tests use them), `turnMain`, `pressMain`, `back` (the MiniLab and the MCP's controller tool); item 55. 0.9.6 bundle 8 removed `turnPageKnob`, `cpuSummary` and the effects-place row; the rest stays.
    - The end runs (app f857b20, engine e66ea2e): the app's suite without the bank-wide guard 764 tests, 0 failures,
      1943 s; the click run (`COOLSYNTH_CLICK_ALL=1`, the guard included) 16 tests, 0 failures, 1427 s; the engine's
      suite 416 tests, 0 failures, 227 s. The CRT's leak dump at exit is still there. CoolSynth 303 and 808 are not
      rebuilt against engine e66ea2e (a local's name only).
58. The sound work of D454 postponed after the init sounds (the user, 2026-12-06: "only init now ... postpone stuff
    that will take extensive testing"). The eight inits are in (Workshop, 209 sounds). Not done, nothing of it in
    the bank or the code:
    - The inits' runs (2026-12-06): "V3 bank files" 82 s, "Determinism" 601 s, the click run over all 209 sounds
      1418 s, 0 failures; the app's full suite and the engine's were not run (the scope's cut).
    - ~~Pure Sub's second knob, named "-" (D454, D424's rule; `factory-bank-fixes.md` "Not repaired"). Measured, not
      applied: Punch, a pitch envelope through env3 (`build/sound-work/macros/patches.py`, `final.txt`).~~ In the
      bank since 0.9.4, measured again on that day's tree with the same figures (`docs/design/sound-work/README.md`).
    - ~~The eight knobs `factory-bank-fixes.md` left unrepaired (near 262 to 281) and the weak ones of "Other knobs
      that do almost nothing" (near 295 to 302), D454. Measured by an agent, not applied: 17 repairs, each 0 samples
      different at rest, within 4 dB at 1, no new click; ten of the weak ones work already (figures in
      `build/sound-work/macros/final.txt`).~~ The 17 are in the bank since 0.9.4, each figure the same on that
      day's tree. As measured: the paper's Drive insert for Basic Wavetable's Grit is never sample-exact
      at rest (its 2x filters run at mix 0), so Grit drives the ladder; Buzz Drop's Glide became Scoop, as glide
      time is no modulation destination (an engine change).
    - ~~Acid's comment: a note at velocity 100 or more is always accented, so Decay is not heard
      (`factory-bank-faults.md` near 156 to 159).~~ The bank's comment says so since 0.9.4; measured that day: at
      110 Decay changes nothing to the bit, at 80 full up lifts the centroid 235 to 445 Hz.
    - ~~Grain's first grain (D423, `REVISIT.md` "Latency"): D423 kept it as built and parked a faster one for the
      user's ear; not looked at again.~~ A note's cloud starts full since 0.9.4 (engine 8c58a87): a tenth of its
      level after 0.6 ms in the app, was 10.7.
    - ~~TODO 43's two: a host's bounce waits for a library instrument still loading or short of memory, by the option
      that leaves D155 and D162 as they are (`factory-bank-faults.md` near 176 to 186); the renderer prints
      `memoryReport().problem` instead of "not installed" (`tools/RenderPreset.cpp` near 260).~~ Since 0.9.4 a
      bounce waits up to a minute, as the renderer, for an instrument still loading or waiting for room (was 10 s);
      one marked missing because it never fits the planned memory still bounces silent (`REVISIT.md`; postponed by
      the owner on 2026-12-13, D554, still open). The
      renderer names the library's reason: not installed (with the folder), or the size against the memory.
    - For the 303 and 808 sessions: engine 8c58a87 changes how a Grain generator starts a note
      (`GrainGenerator.h`), nothing else.
      - Neither CoolSynth 303 nor 808 plays a Grain generator, so their sound cannot change; moving the pointer is safe.
    - Found by 0.9.4's full runs, not built: the levelling tool over the whole bank on 14 threads asks 0.5 dB of
      five sounds (Tremolo Garden, Bending Bowls, Spiral FM up; Satellite Ping, Euclid Pulse down) that, measured
      alone with `--only`, keep their master; their loudest reads 0.3 to 0.7 dB apart between the two. Not applied;
      `preset_loudness.csv` is the whole-bank run as written. Something the threads share reaches the measure.
    - Postponed by the owner on 2026-12-13 (D554), still open: the library's mono loss and abrupt one-shot ends
      below.
    - The library's channels and loud one-shot ends (D426, D454; `factory-bank-faults.md` 72 to 110, TODO 48's
      last-but-two bullet). An agent's rules, ready to port to `tools/PackLibrary.cpp`, measured, nothing packed:
      `build/sound-work/library/` (`align_rule.py`, `align_results.txt`, `zone_fade2.py`,
      `zone_fade_guard12.txt`). Its findings: the 1.0 to 1.5 ms of Recorders and Wine Glasses are a period, not a
      delay (each note needs 0.1 to 1.3 ms); Tuba's mono loss median 4.3 to 0.5 dB, worst 7.8 to 1.5; measured as
      played (with the manifest gains) 389 one-shots end above -60 dBFS, not 90; 51 other styles show the same
      channel delay (Old Upright, Yamaha Upright, Steinway, Folk Harp worst). Then pack, measure, keep the old
      packs aside, and an upload by the user (`tools/release/package_library.py`).
    - Asides from that agent: ~~the equal-power loop crossfade swells +1 to +2.4 dB through Tuba's loop seams
      (correlated material)~~ (the crossfade follows the windows' correlation since 0.24.0); Old Upright's 005.flac
      is in two manifest rows and is packed twice.
    - The library release (the lead's asides, 2026-12-11; the paper is
      `docs/design/sound-work/library-release-questions.md`):
      - Every app update's installer downloads the whole library again: there is no version stamp per family. A stamp
        per family would let later installers skip the families already current.
      - The 76 middle-C level figures exist only in the untracked `build\wp09\t_b3b_library.log`.
      - `installer/Instruments.iss` must not be committed before the new files are on the dataset: any release tagged
        in between ships an installer pointing at missing files.
      - Stale size line: the dataset card (README, `release.yml`, WP20 and the Mac installer's welcome say 1.4 GB
        since 0.25.1).
60. Left by the loading builder (WP14's bundles 1 to 4 and the K bundle, 2026-12-06), not done:
    - ~~Saved sounds whose library instrument is not installed are not greyed in My sounds; only factory sounds are
      checked.~~ Greyed and named in 0.9.3; "Keeping (0.9.3)" holds it. The check is made when the rows are listed,
      so an instrument installed while the app runs shows on the next listing.
    - ~~A project's saved sound whose file is gone loads as "<name> (file missing)" and drops the file's path:
      saving the project again no longer points at the file, should it come back.~~ The path is kept in 0.9.3, and
      the file found again; "Keeping (0.9.3)" holds it.
    - ~~The refused project's bytes (K1) are read by a save on another thread while the message thread may let them
      go on a load~~: guarded by a lock in the 0.9.1 bundle; "Loading (0.9.1)" holds it (20 of 24 saves torn without).
    - A 0.9.0 sound must never leave the bank (K17's order): taking one out would move every later program number.
      If one has to go, keep its place with a stand-in.
61. Every finding of the four reviews after the user's first try of 0.9.0, the minor ones too (the user,
    2026-12-06: "are there minor problems that you disregarded? don't"). The papers hold each finding's code
    place, test and repair: `docs/design/interface-packages/WP14-loading-review.md` (F), and the three
    `WP15-ux-review-*.md`: first minutes (U), keeping and controllers (K), editing (E). A builder strikes an
    item here when its test holds it; nothing is done until then.
    - The loading builder, running (D461):
      - ~~F1 to F9~~; the loading paper's designs that confuse: ~~a one-layer load keeps the other layer~~, ~~Into as a
        hidden mode~~, ~~▶ looking like a load~~, ~~a click on the loaded row~~, ~~the browser and the list differing~~, ~~the
        room line naming layer A only~~, ~~the Samples tab looking like Sounds~~, ~~missing instruments listed and
        silent~~, ~~locks not shown in the browser~~, ~~a host's program change making no undo step~~.
      - ~~K1 (a refused project overwritten by the host's next save)~~, ~~K2 (closing during ▶)~~, ~~K3~~, ~~K4 ("Init"
        reopens as Reese)~~, ~~K6 (a stale Undo row after a restore)~~, ~~K7 (a saved sound taken for a factory one by
        name)~~, ~~K17 (factory indices in Revert and the host's program numbers)~~, ~~E2 (a Kick's model)~~.
    - The editing builder, next:
      - ~~E1 (Reset goes to the bottom of the range)~~, ~~E3 (modulation stays on the place, not the setting)~~, ~~E4 (a
        player's file hidden after Change type)~~, ~~E5 (Swap and Copy with modulation by number)~~, ~~E6 (macro names
        on knobs that move nothing)~~, ~~E7 (the padlock on the wrong setting)~~, ~~E8 (an undo step per MIDI
        message)~~: "Editing (WP15 bundle 1)" and "(WP15 bundle 2)" hold them.
      - ~~E9 (undo shows nothing)~~: "Editing (WP15 bundle 3)" holds it. ~~E10 (four hidden current layers)~~, ~~E11
        (a switched-off slot looks live)~~, ~~E15 (folds hiding state)~~, ~~E16 (macros cannot be named, a Free one
        cannot be turned)~~: "Editing (WP15 bundle 5)" holds them. ~~E12 (a press near a modulated knob's rim)~~,
        ~~E13 (removing a modulation)~~, ~~E14 (what moves what)~~: "Editing (WP15 bundle 4)" holds them.
      - ~~The editing paper's fourteen polish points~~, held by "Editing (WP15 bundle 3)" to "(WP15 bundle 7)":
        ~~two meanings of a double-click on one knob~~; ~~a typed value that does not parse says nothing~~; ~~the
        padlock hiding the value~~; ~~BALANCE, DETUNE and SPREAD without a menu~~ (bundle 6); ~~Normalize lit on a
        built-in instrument and the gain never shown~~; ~~the tab menu's actions giving no notice and what Double
        really sets~~; ~~effect cards shrinking under the pointer~~; ~~9 px names~~ (9.25 px, what fits; the rest in
        REVISIT); ~~the Sample's instrument kept as a fraction of a list that can grow~~ (bundle 7); ~~the box's
        RESET against its modulations~~; ~~a drop's +25 % clipping near the top~~ (bundle 4); ~~a drag split by
        Ctrl+Z, Ctrl+V or a load~~; ~~a host gesture opened inside another~~; ~~a second file chosen while the first
        is measured~~ (bundle 3).
      - ~~The Matrix (the user, 2026-12-06): the grid is the default view, not the list; the grid itself is "quite
        bad" and its round lenses ("the weird circles") are to be rethought. Three proposals are being drawn from
        what other synths do (`docs/design/interface-packages/WP16-matrix-proposals.md`,
        `docs/design/mockups/coolsynth-etched-matrix-proposals.html`); the user picks, then it is built here~~:
        built as picked (D464, D465) with Silver's darker numbers; "Matrix (WP16)" holds it.
    - The controllers builder, after that:
      - ~~U1 and K9 (MIDI inputs off on a fresh install, "detected and mapped" said anyway)~~, ~~K8 (the MiniLab
        cannot be learned or set up while its driver is on)~~, ~~K5 (a learned knob still numbered on the card,
        Remove leaves it dead)~~, ~~K10 (knobs 5 to 8 dead with the lid closed)~~, ~~K11 (a view of what each hardware
        knob holds)~~, ~~K13 (a learn that hears nothing never says why)~~, ~~K14 (the setup takes a key for a button)~~,
        ~~TODO 59's MIDI learn~~: "Controller: the MiniLab 3 driver, MIDI learn and the guided setup (K8)",
        "Controller: MIDI inputs on a fresh install (U1, K9)", "Controller: knobs 5 to 8 on a free macro (K10)" and
        "MCP server" (the marks) hold them.
        K5, K13 and K14 waited for after 0.9.2 (item 63); built in 0.9.3: "Controller (0.9.3)" and "MCP server
        (0.9.3): controllers" hold them; K14's other two points (Knob 1 first, Cancel putting the mapping back) since 0.9.6.
      - ~~The keeping paper's polish on controllers: Preferences saying "MIDI controller: None" while the driver
        drives it; "in use by another app: notes only" untrue in the app; the browse knob learned as binary
        offset going two steps left~~: held by "Controller" and "Panel: controller setup" (0.9.2 controller bundle 1).
    - The playing builder, last:
      - ~~U2 (no sound device, no word)~~, ~~U3 (the computer keyboard does not play; Hold and octave not on the
        panel; TODO 34)~~, ~~U4 (the window's size and its foot under the taskbar)~~, ~~U5 (keys by an unseen focus)~~
        (U3 and U5: "Playing without a keyboard (0.9.5)"),
        ~~U6 (solo kept with the lid closed)~~ ("First minutes (0.9.3)" and "MCP server (0.9.3)" hold them), ~~U7
        (no tempo in the app; TODO 25, D235)~~ ("Tempo (0.9.5)"), ~~U8 (a macro does not say what it moves)~~, ~~K12 (Save sound only in
        Preferences)~~ (U8: "Macros (0.9.5)", K12: "Save (0.9.5)", both "MCP server (0.9.5): a macro's targets ..."), K15 (a missing sample file looks loaded), K16 (host parameter names repeat), ~~TODO 53 (Undo and Redo buttons)~~ (built by the editing builder).
      - ~~U9 (mouse velocity by height, unsaid)~~ (0.22.0: the keys' hint says it), U10 (no manual link, no F1), ~~U11 (small type, no zoom kept)~~ (the
        kept window size, 0.10.1), U12 (lamp colours, a lamp on every list row, the arp's OFF), U13 (things that
        look like controls; the glass click growing the window), ~~U14 (idle knobs too faint on silver)~~ (0.9.8,
        D483), U15 (notices over the hint line, the
        Arp box over it).
      - ~~The keeping paper's other polish: Ctrl+Z and Ctrl+Y always taken; arrows loading sounds with the lid
        closed; the window, lid, tab not kept with the project; the host's preset field not told about a load~~:
        built by the controllers builder; "Loading (0.9.2): the window kept, keys a host gets, its preset field"
        holds them.
62. Found by the editing builder on the way to 0.9.2, not built:
    - ~~A card's knob still shows the band of a routing bypassed in the Matrix.~~ Drawn pale; "Matrix (WP16)" holds
      it (0.9.2 controller bundle 2).
    - ~~The Matrix grid cuts long setting names before x 207; where two knobs stand in one column, the upper one's
      number nearly touches the lower one's tick marks (as drawn).~~ Two lines (0.9.6 bundle 2).
      - WP22 (the polish paper) proposed for the grid an ellipsis and rows of 44; the user's pick for 0.9.6 (two
        lines, the rows as they are) replaces that part of WP22.
    - ~~The grid's knob is added only by a double-click on a socket; the paper's "drag up from a socket to add and
      turn in one move" is not built.~~ A drag from a socket adds and turns it (0.9.6 bundle 2).
    - ~~A notice from the last action ("Modulation added", a removal) stays on the hint line over a new drag's words
      until it times out; the box's × now gives one too, so it comes up more often.~~ A source's drag clears it (0.9.6 bundle 4).
    - ~~The modulator row's old view in the effects' place (`modRowFx`, `showEffectsAgain` in Rack.cpp) can no longer
      be reached since a chip unfolds the row (E15); dead code to remove.~~ Removed (0.9.6 bundle 8).
    - ~~The Matrix list's amount bar still types on a double-click of its number and sets 0 on a double-click
      elsewhere, where every knob now resets on a double-click and types on Ctrl-click (bundle 6).~~ It clicks as a knob does (0.9.6 bundle 2).
    - ~~A card's "20.00 kHz" already touches the screen's edge beside it, unlocked too (older than bundle 6).~~ "20.0 kHz" (0.9.6 bundle 1).
    - ~~A Sample slot copied and pasted keeps only the instrument's fraction: the clipboard carries no name (bundle
      7 keeps it by name in sounds and projects). Harmless until an instrument is added mid-list.~~ The clipboard carries the name (0.9.6 bundle 5).
    - ~~The sound list starts a new room whenever the room name changes, so a sound added after 0.9.0 to any room
      but Atelier would show as a second copy of its room at the end (against WP14's K17 note: a later sound is
      listed inside its room). `src/plugin/AuditionEditor.cpp`, unused, still lists in bank order.~~ Rooms are kept together (0.9.6 bundle 5); `AuditionEditor` is removed (bundle 8).
    - Found by the controllers builder on the way to 0.9.2, not built:
      - ~~A learn or a forget is no undo step (the keeping paper); in a host that keeps Ctrl+Z it cannot be taken
        back.~~ Each is one step in 0.9.3; "Controller (0.9.3)" holds it.
      - ~~With the lid open and no card open, knobs 5 to 8 stay on the macros: the hand-off (K10) is for the closed lid.~~ They hand off whenever no card is open (0.9.6 bundle 3).
      - ~~A browse knob learned while turned only left and fast (61 and 62, never 63) is taken for offset-gap.~~ A turn is guessed only once it went both ways (0.9.6 bundle 3).
      - ~~The first start after an upgrade from 0.9.0 opens every MIDI input once: 0.9.0 kept no list of inputs seen.~~ It marks the inputs present as seen (0.9.6 bundle 3).
      - ~~After a saved sound loads, the host's program still names the last factory sound: a VST3 program list
        holds factory sounds only (K17's numbers).~~ In 0.9.3 the list's last entry names it; "Keeping (0.9.3)"
        holds it.
      - ~~The paper's "Into" (the browser's target for a card) is not kept with the project; the lid, tab and scale are.~~ Kept with a DAW's project (0.9.6 bundle 3).
      - ~~Escape, Backspace and Enter on the closed lid's list follow the arrows' rule in a host: only after a click on
        the list.~~ As intended: the arrows' rule (0.9.6, struck only).
    - Found by the 0.9.3 builder, not built:
      - ~~The CPU reading's yellow and red (D406) read below 4.5 to 1: red at 90 % is 3.5 on silver and 4.2 on
        graphite. "NO AUDIO" has its own darker and lighter reds (4.7 and 5.3).~~ 4.7 to 1 or better in both looks (0.9.6 bundle 5).
      - ~~The room line's longest case, "A Conservatory · B Observatory · Velocity split 127", is about 285 wide in a
        room of 252 while Revert shows, and is cut. Solo takes the layer mode's place, so it adds nothing.~~ Cut with its whole words on the hint line, in REVISIT (0.9.6, struck only).
      - ~~With the library missing, the closed lid's sound-list row of a saved sound that needs it is not greyed,
        while its My sounds row in the browser is; whether factory sounds grey on the closed lid was not checked.~~ Greyed as in the browser (0.9.6 bundle 5).
    - Found by the 0.9.4 sound builder, not built:
      - ~~A generator at level 0 counts as an engine pill: Siren's Snarl (0.9.4) needs a silent saw in G3 to shake
        its ladder, so the browser names it VA where it said Filter ("Engine pills" updated to VA). A pill rule
        that skips a generator heard only through modulation would give Filter back.~~ Skipped unless modulation brings it in: Siren's Snarl reads Filter (0.9.6 bundle 5).
      - ~~"Panel: menus" and "Panel: the hint words" fail in 0.9.4's full app run (2411 s), and pass run alone (25 and
        4 groups, 0 failures) on the same build; no panel code changed in 0.9.4. Likely a key press reaching
        another window or a state left by an earlier group.~~ Found (0.9.5): "MCP server"'s key presses left the
        program's "the last input came by keys" set, so a menu opened later lit its first row before any key. The
        test program now runs each group from one known state (`tests/KnownState.h`); the lead's shard order, its
        panel and MCP groups, passes (11 groups, 0 failures). The lines were:
        - "the first row above the rooms: Supersaw fills B, so B (WP14) -- Expected value: Clear layer B · click,
          Actual value: Back · click".
        - The knob menu: "the first key lights the first row", "down over the rule to MIDI learn", "Point at a
          control to see what it does." (twice; the second time "A · P2 Crusher: 1 modulation removed").
        - A card knob's menu: "Shift+F10: card.A.NOTES.knob.2.menu" and an empty test 26.
        - The slot menu: "pasted into A.P3 -- Expected value: Ladder, Actual value: Off" (twice).
        - A slot's type: "Ladder: the slot's own lit" (twice); the Matrix's Source: "the second curve by the keys"
          (twice).
      - ~~"Loading (0.9.2)"'s window scale read the machine's display: on the "Sound runs" runner's small one, "at three
        quarters" read 1 and "at the scale kept" 861 for 960 (D479).~~ Every test editor has a screen of its own now
        (`PanelEditor::screenForEveryEditorForTesting`, 1400 high, set before each group).
    - Found by the 0.9.5 builder, not built:
      - A test file edited while a build of `build\` ran was not compiled again by the next build (its object newer
        than the file); a `touch` of the file did it. A change that seems to do nothing may be such a stale object.
      - The room line has no short form: with SAVE, a two-sound line with a velocity split is cut with an ellipsis
        (REVISIT). A shorter layer mode ("VEL SPLIT") or dropping the kind first was not tried.
    - Found by the 0.9.6 builder, not built:
      - The Matrix list's group number ("01") is the same #e8742a in Silver as the grid's was, about 1.8 to 1; WP21
        settled the grid's only, so the list's is left as it was.
63. The cut for 0.9.2 (the user, 2026-12-06: "get this 0.9.2 with the UX UI repairs out fairly quickly ... park
    the more and more into the stuff for later"; D468). 0.9.1 was stopped before it was public.
    - In 0.9.2, and nothing more: loading (built), item 61's E1 to E8 (built), the Matrix as picked (D464, D465),
      and of the controllers U1 and K9, K8, K10 and K11 as picked (D467), item 59's MIDI learn and the guided
      setup's selector step.
    - Moved back in by the user the same day (D469: "I like the editing designs that merely confuse, and the 28
      polish points sounds like they can be in"): E9 to E16 with TODO 53's Undo and Redo buttons, the editing
      paper's fourteen polish points (the editing builder), the keeping paper's polish on controllers and its
      other polish (the controllers builder).
    - ~~Also in, by the user ("Atelier should be higher on the list"): Atelier is the first room wherever rooms are
      listed, the Workshop after it; the host's program numbers do not move (K17).~~ Built: "Editing (WP15 bundle
      8): Atelier first" holds it; the host's program list keeps the Workshop first, its numbers unmoved.
    - After 0.9.2, each still tracked in item 61: K5, K13, K14 and the whole playing block, which is the
      first-minutes list (U2 to U15, K12, K15, K16, TODO 34, 25).
    - ~~A nice opening, parked by the user ("We don't have a nice opening, but let's park having a nice opening in
      the to-do list"): what the app shows and plays when it first opens (the sound it starts with, the lid, the
      first thing heard on a key). Not designed; the sound it opens with stays as it is until then.~~ Built in 0.9.5
      as D474 option B picked: Quill Tines first, one line on the hint line and on the glass until the first note;
      "Opening (0.9.5)" holds it.
    - Anything a builder finds on the way to 0.9.2 goes onto this list as a line and is not built.
    - The click work, set apart and parked by the user ("separate off click work because that takes so long, and
      park it for now"; before that: "no need for full audio tests. only ui work"); postponed again by the owner on
      2026-12-13 (D554), still open:
      - No click run over every sound, no bank-wide guard, no engine suite and no determinism run for the UI and
        UX repairs; a bundle runs the groups it touches.
      - ~~Succession 808 since it plays the 808 (D466): 10 clicks, one at each note start, loudest -44.6 dBFS above
        3 kHz, low band 16.6 %. Read as the strike's own attack (808 Kit: 3 at -39.9), not checked by ear or
        against the engine's own 808. The test's table entry is updated to these numbers, which only records them.~~
        Looked at for 0.9.4 (`build\sound-094\succession.py`): the strike's own attack, not a fault. One flag at
        every hit, from rest as on a drum still ringing, above 3 kHz -35.3 dBFS in its first 5 ms either way (34.1
        to 35.3 ringing); 808 Kit's bass drum, the engine's own 808, is flagged at every hit too and louder, -29.6.
      - The determinism group was stopped mid-run on the 0.9.1 bundle and has no result.
      - To do when the click work is taken up: the click run over all 209 sounds, the bank-wide guard, the
        determinism group and the engine's suite, once, on the tree of that day; ~~a look at Succession 808's strike~~
        (overtaken: it plays a VA sine since 0.21.0).
65. The screen drawings, checked against the engine (WP23, D484): the faults of
    `docs/design/interface-packages/WP23-screen-drawings-check.md`, worst first, are the next UI release after
    0.9.6 (0.9.7, "the screens tell the truth"; WP22's polish becomes 0.9.8). One line per fault group:
    - ~~Envelope decay and release bend the wrong way (`envelope()`, `envelopeMark()`): draw the engine's own shape.~~ 0.9.7 bundle 1.
    - ~~The Ladder's LP24 and LP12 are the mock-up's hand curve with a peak the filter lacks: the real response.~~ 0.9.7 bundle 2.
    - ~~The modulation rings on Pan, the Amp's Level and LFO Rate draw another range than the engine moves.~~ 0.9.7 bundle 1.
    - ~~The SVF's Clean high-pass and the Ladder's HP12 still use the hand high-pass.~~ 0.9.7 bundle 2.
    - ~~The OUT meter sees one audio block a frame and misses short peaks and clips (engine: hold the peak).~~ 0.9.7 bundle 8, held by the processor, no engine change.
    - ~~The Drive effect is drawn as a hard clip where the engine's is a tanh.~~ 0.9.7 bundle 3.
    - ~~The Drive shaper's curves are out of proportion, and Tube is drawn as Soft.~~ 0.9.7 bundle 3.
    - ~~The Crusher draws silence at 1 and 2 bits and coarse steps at the default 8.~~ 0.9.7 bundle 3.
    - ~~The VA's in-between shapes are not the engine's `makeShape`.~~ 0.9.7 bundle 5.
    - ~~Settings that change the sound and leave the picture still: Chip's Wave, Formant's Vowel and Resonance,
      FM2 past Index, the TB-303's Waveform, every source's Combine, Comb's Tune and Polarity, the Compressor's
      threshold.~~ 0.9.7 bundles 3 to 6.
    - ~~The Pump's depth stops at 72 % and its recovery ignores Release.~~ 0.9.7 bundle 3.
    - ~~The reverbs' tails grow in a straight line with Size, the sound's by 27 times.~~ 0.9.7 bundle 4.
    - The small ones: ~~Step Seq's steps past Length, the glass with no level gate,~~ its aliasing on low notes and a
      source's own octave, ~~the meter and glass frozen when the host stops, the meter's red in `interface-v3.md`,
      the Matrix's curve marks~~ (0.9.7 bundles 1 and 8). The glass's aliasing waits for the engine: its trace
      keeps one point a sample-run, where a min and max per point and a span set by the lowest note sounding
      would need `LiveTrace` to carry them (`external/coolsynth-engine`, not changed here).
    - Parked without a release: dragging in a drawing (envelopes on the modulator row's large picture only; needs
      a drawing and the user's pick); the parts with no drawing (the Arp and Chord box, Glide, ~~an envelope's Loop
      and One Shot, an LFO's Delay, Fade and One Shot~~); ~~the filter screens following the cutoff in use;
      `ProcessorScopeFifo` filled every block and read by nothing~~ (0.9.7 bundles 7, 8 and 9).
    - From 0.9.7's picks, not built: 3A, the Compressor's dot at its detector level. The engine keeps that level
      private (`Compressor::gainReductionDb`) and the live record has no place for it; the engine would have to
      give each compressor's level, one float per insert slot and master effect, into `LiveFrame`.

66. Picked and not built, and asked for and not decided (D489, 2026-12-12):
    - ~~The knobs that do nothing (`docs/design/interface-packages/WP26-knobs-that-do-nothing.md`), the six picks
      and the paper's repairs list: pale with a reason for every switch or mode elsewhere and for unrouted
      modulators and named macros; the reason and the step right after the value on the hint line; the step as
      the first line of the idle knob's menu; the MiniLab's screen and the hint line for a controller's dead
      knob; an idle knob still turns; an empty knob place stays empty.~~ 0.9.8 bundles 1 to 3.
    - ~~The panel's state (`docs/design/interface-packages/WP27-the-panels-complete-state.md`), the four picks and
      the paper's repairs: the sound list's wheel scrolls and the lit row stays on the sound playing; the chosen
      source chip filled in its own colour; an amber ring and a LEARN tag on a knob waiting for MIDI learn; the
      knob's box beside the knob with a tail; and Ctrl+C and Ctrl+V's target, GLIDE's layer,~~ ~~the learn words
      kept, the Matrix's ring, read_screen's additions.~~ 0.9.8 bundles 4 and 5.
    - The MACROS and ALWAYS headings in ink, the Silver tab's and the A/B mark's contrast: dropped: replaced by
      the new look, D496.
    - Their unchecked points: ~~the engine's "does nothing" cases rendered at two values by a sound-track worker;
      the state list walked once through the MCP server after 0.9.7; three headless tests (a controller
      unplugged and the card's outline, Ctrl+V's target after the lid closes, the Matrix's chosen routing after a
      change of layer); the Silver pictures compared;~~ (0.9.8 bundles 1, 4 and 5) two tries only the user's
      hands can do (knob 5 on the MiniLab with the lid closed, a second controller's CC 14 and 15 in a DAW).
    - Found while building 0.9.8, not built:
      - ~~Escape sent through the MCP's keys tool after a knob's menu closed did not cancel a waiting MIDI learn
        (the focus chain took it; the click tool's escape does).~~ Fixed in 0.10.4: a closed menu kept the focus and
        ate the key; the key router passes over a hidden focus, a hidden menu takes no key.
      - The words for a MIDI learn waiting in another CoolSynth window have no test. Since bf6a312 frameNow() runs
        the panel's per-frame code, so a headless test can; still not written.
      - ~~The knob's box flips to the knob's left at the panel's right edge, but no card reaches that edge in
        today's layout, so no test has seen the flip drawn; the redesign's layout may.~~ Drawn and tested in
        0.10.0 (panel-states-box-left).
      - The MiniLab's own copy of a control, sent on by a host, is held off for 100 ms after the driver heard it;
        a host that delivers its copy before the driver's callback runs still lets it through.
      - The state walk cannot hold notes with the computer keys: they are the app's, and the test runs the
        plugin's processor.
    - The redesign, decided (D496, `docs/design/interface-packages/WP28-redesign-as-a-theme.md`): the new panel
      replaces today's in four releases right after 0.9.8, visuals first. First the lid open (Fresh and Ice,
      only loaded modules, names for codes; its build drawing is WP29), second the lid closed (the Arp and Chord
      lanes always open), third the level bars, the newest-voice scope and the faders' meters (engine work, sound
      runs), fourth the pins (each of the eight knobs a pin or a macro, D494; the strip named Pinned with
      coloured tags).
    - Built into the new panel, in those releases or straight after: the growing card, the drags, the Arp box's
      drawing, the sample's Loop marks, the 2-second trace (D486, D490) and the polish (D483).
    - ~~Of WP25's seven points three are settled (D490); four are still to ask, before the release that builds
      them: a card unfolded and grown at once, the Arp drawing's long patterns, Random in it, the zone lines.~~
      Settled by D500: three built in 0.10.1, the fourth overtaken by the three card sizes of 0.12.0.
    - The pins' unchecked points (D496): an older version loading a sound with a pin key; hosts showing a
      parameter moved without a host edit (the Hosted VST3 test, then REAPER and Bitwig by hand); a macro
      beside pins drawn at true size before the pins' release.
    - The compressor's dot (WP24 pick 3A) and the glass's aliasing on low notes wait for an engine change
      (D491); the third redesign release changes the engine and can carry the detector's level.
    - Distortion, the amp and the cabinets go to the very end of the queue (the user); Q2 of
      `docs/design/sound-work/distortion-questions.md` (circuits, curves that follow the playing, or fixed
      curves) is restated and not asked; its picture still shows the old three options.
    - The reference manuals: the Serum 2 guide and the Pigments 7 manual did open in the browser pane (the
      distortion check); Hive's and Diva's guides open as pages. The claims marked unconfirmed in WP23 to WP27
      are to be rechecked against them after all the rest.
    - Found while building 0.10.0, not built:
      - Done in 0.10.1: the effects lane caps every card at the even share, as the drawing's sizeLane does, so
        room is left empty: Fizz Melody's six effects get one knob each with about 250 px free. A lone card in a
        left lane shows all its knobs (a VA 14). The room left now goes to the card with the most settings
        hidden (D506), proved on every factory sound.
      - Done in 0.10.1: Balance, Detune and Spread show no amber ring or Learn tag while MIDI learn waits for
        them.
      - Done in 0.10.1: a knob's "+N" is left off when the next knob's name leaves no room (Cutoff beside
        Resonance). The name moves left, the two centred under the knob as the drawing's knobWords().
      - The "+ Add modulator" menu covers the right half of the modulator panel while it is open, as drawn.
      - Done in 0.10.1: the Velocity panel's words "Modulates: Amp · Level (fixed)" sit at x 510, in the knobs'
        place, in a larger type than "No settings." above them. Both now in the name column's small type, 13.3
        apart; still at x 510.
      - Done in 0.10.1: in Ice an off card's screen keeps its dark glass with a dimmed trace; the drawing greys
        the glass (its glass at 0.4 now, in both looks).
      - The power dot's MCP name is still `.lamp` and its read words "lamp, …" (kept: MCP names do not change
        in 0.10.1). Done in 0.10.1: the type list's head reads the module's name, "Ladder · Type", not "G1 ·
        Type".
      - Done in 0.10.1: Rack.cpp still clamps with +36, the old tab row's height (34 now); Editor.cpp's
        LayerSetting still measures its widest value, which the wells no longer use (removed).
      - The closed lid's list is 39 taller than 0.9.8's so Preferences fits with the keys folded; seen only in
        snapshots.
      - Unchecked: the window's foot on the user's 1080 screen at 100 % and 125 % (WP29 asks for an MCP
        screenshot of the running app; this build started no app). Plan: the next session with the app
        running takes screenshot and read_screen, lid closed, open, Macros open, 13 sources.
      - Unchecked: the 303 library's row-click test (D358) lives in the CoolSynth303 repo, which none of these
        changes touch. Plan: it runs in that repo's next build.
    - Found while building 0.10.1, not built:
      - Done in 0.10.2: the engine's swing is cut at the audio block's end: Arpeggiator::generateEventsForBlock
        clamps a swung step's start to the block's last sample, so in a host the swing depends on the buffer size
        (480-sample blocks put a 50 % swing at 1/16, 120 BPM 239 or 479 samples in instead of 1500). Found by
        reading. A hit past the block's end now waits and starts on its own sample in the block it falls in.
      - Done in 0.10.2: a ratchet's later hits are written past the block's end and Part::renderChunk stops at
        the chunk's end, so with 512-sample buffers most hits after the first never play. Found by reading.
        Fixed with the swing; Dulcimer Rain, Tremolo Garden, Rolling Tines and Ratchet Run play every hit now.
        Their loudest 400 ms rose 1.2 to 1.7 dB, so the levelling tool's correction was taken for two: Rolling
        Tines master 6 to 5 dB (-19.2 to -20.2 LUFS), Tremolo Garden -2.5 to -3 dB (-19.6 to -20.1 LUFS).
        Ratchet Run is held by its chord peak, Dulcimer Rain's loudest moment did not move.
      - ~~In play the arp can start elsewhere than the pattern screen's first step: the swing count resets only
        when the arp is prepared.~~ Fixed in 0.10.4 (engine 2a4f53f): swing counts the walk, so a new chord starts
        on its key, as the screen draws it. ~~Left: the Euclidean position runs on with no keys held~~ (it starts
        on its first step at the first key since 0.23.0; Mallet Clocks and Euclid Pulse changed with it); a key added to a held chord keeps the walk
        where it was (common arp behaviour, the screen follows it).
      - ~~A knob whose name moved left for its "+N" keeps its name's click spot and MCP box where the name stood
        (Rack's knobNames bounds).~~ Fixed in 0.10.4, on cards, unfolded cards and the modulator panel.
      - The effects lane's leftover rule (most settings hidden first) can leave one card at four knobs beside
        cards at one (Fizz Melody A: Pitch 4, Drive 1); look again with the user's eyes whether an even spread
        reads better.
    - Found while building 0.10.2, not built:
      - ~~preset_loudness.csv at the top of the repo is still 0.9.4's whole-bank reading.~~ 0.10.4: moved to
        docs/design/sound-work/levels/preset_loudness-0.9.4.csv as that run's record (6 masters differ from the bank
        now); the top-level name is ignored, so a local tool run leaves no stale copy there.
      - ~~A "Top strip (0.10.0)" group run first crashes: its runTest calls expect() before its first
        beginTest.~~ Fixed in 0.10.4, with the same in ControllerFixesTests, PinsTests and
        PlayingWithoutKeyboardTests.
      - ~~The scope with a fast vibrato (LFO 1 at 25 Hz) wanders 35 columns.~~ Fixed in 0.10.4 (engine 2a4f53f):
        a window that lost its lock starts at the latest rising crossing; 6 columns, the window's own breathing.
      - An 8-voice unison's edge wanders (74 columns, 58 in 0.10.4): the stack beats, and the window follows the
        newest voice's pitch. Whether the scope should sum the stack or follow one voice of it is a design question
        for WP32's follow-up (WP33 left it there).
      - ~~The faders' meters take the mouse over their second column.~~ Fixed in 0.10.4 as WP33 draws it: a press,
        drag, wheel and double-click on a meter are its fader's; its hint adds "drag: Layer A fader".
      - ~~The compressor's dot uses the panel's own copy of the curve's law.~~ Fixed in 0.10.4 (engine 2a4f53f):
        Compressor::staticGainReductionDb, the screen draws from it.
      - The compressor's dot sits on the static curve at the detector's input peak, not at the gain reduction the
        compressor applies at that moment (attack and release lag it). A second mark for the live reduction would
        need the engine to report it.
      - ~~Under a Euclidean rhythm the pattern screen's swing shifts can differ from the engine's.~~ Fixed in
        0.10.4: the screen takes its swing phase from the engine's step count.
      - With C3 E3 G3 C4 at velocity 100, the bus stages read amber far more often than the voice stages do ("Levels
        (0.10.2)"). The Amp is amber in 128 of 209 sounds, the inserts in 103 of 157 and the master effects in 11
        of 19. The voice stages are amber in 33 of 533 (6.2 %). WP32 tunes only voiceFullScale. Whether a four-note
        chord should light the Amp's amber in most sounds is a question for WP32's follow-up.
    - Found while building 0.10.3, not built:
      - ~~A host's "reset to default" on a pinned or default knob's lane writes the lane's default 0.~~ Fixed in
        0.10.4: the lane's default is its setting's, and the host is told when the target changes (JUCE's VST3
        wrapper reads defaults again then); the knob's own start stays 0. Unchecked in real DAWs (Live, REAPER,
        Bitwig re-reading a default after a title change); a CLAP host may not re-read it at all.
      - ~~The UI rings that read a macro's raw APVTS value may lag a block.~~ Not a fault: no ring reads it (the
        knobs read getValue(), the target's at once); only JUCE's own raw copy follows a block later.
      - BankFile has no pinN key: a factory sound cannot ship with pins. Add one if a factory sound should.
      - ~~The pin badge and a learned control's CC mark overlap on one knob.~~ Fixed in 0.10.4 as WP33 draws it:
        the square filled with its ground, the mark 2 after it, left out on the card in hand (said in the hint).
      - ~~Drawn in WP31, not built: the hover ring on both knobs; the hint's place first.~~ Built in 0.10.4 as WP33
        draws them (panel-pins-hover-strip, panel-pins-hover-card).
      - The pin badge is left off faders: WP33 draws it, for the 0.10.4 polish builder.
    - Found while fixing after 0.10.3, not built:
      - ~~"Audio scenarios" (whole bank, run locally once by mistake): processBlock takes locks through mirrorPins'
        setValueNotifyingHost (JUCE's listener lock), in "a switch to the next preset" and "thirty-two notes"; and
        with all macros full Riser is 6.9 dB and Glitch Pad 5.4 dB louder (over the 4 dB limit), likely since
        0.10.3's defaults on knobs 5 to 8. Both seen once, not traced to a commit; check on GitHub's run.~~
        Settled by the repair (D534): the block hands pin writes on quietly and tells no listener; the test
        turns macro knobs only, and Riser is +3.7 dB, Glitch Pad +1.9 dB.
      - With D158 gone the engine keeps four units only for quick changes: fewer would save memory (about 600 MB
        at four). Measure before changing.
      - The README pictures read "0/0 voices": the test never runs the top bar's poll.
      - Loading into one layer fades the whole sound, the other layer's held notes too (one unit plays both).
        Postponed by the owner on 2026-12-13 (D554), still open.
      - Docs, found while updating for 0.10.4: `docs/interface-v3.md`'s MCP section does not list the `keys` tool;
        four pointers still say "the panel of 0.10.3" (DESIGN_V3 662, IMPLEMENTATION_PLAN_V3 5, INTERFACE_PLAN 3,
        REVISIT 11); line 95 here uses an old click test name.
    - Found while building 0.11.0 bundle 1 (WP34), not built:
      - ~~The modulator row's LFO Shape value "Smooth Random" is cut (78 wide in 56). Seen on Whisper Air now that a
        sound opens on its first chip (LFO 1) instead of Env 1; it was there before for anyone who chose LFO 1.~~
        0.11.0 bundle 3: printed "Rnd glide" (u-he's "rand glide"), the hint keeps the whole word.
      - The worst effects lane is 4 cards of 150 and 8 very narrow, not WP34's 3 and 9: WP34's count left out the 14
        a very narrow card gives back.
      - ~~A click on Amp EG or EG selects nothing; the controller reaches them only by its browse knob. WP34 says the
        card in hand follows the selection.~~ Done in 0.12.2: a click makes either the card in hand.
      - The controller's and the CLAP's pages: the Amp card is now Amp EG (Env 1, three pages of 8), the Notes card's
        place is EG (Env 2, two pages). The DAW's Notes page (Mode, Voices, Glide, Bend, the arp) is gone; the
        parameters and their names are unchanged. Bundle 2 brings it back as Voices, after EG.
      - The lane's room-left pass stops at the first card it cannot grow; a cheaper step on another card (a last
        knob that also drops the tab, +38) is never tried. No factory sound or test page hits it.
      - `RackRow::outlinedCard()` calls Amp EG "A.AMP" (its code) while the map names it card.A.AMPEG.
      - Amp EG's small screen does not mark Loop and One Shot yet. Done with bundle 2.
      - The opened card's side tab shows no count (WP34 leaves it open).
      - An MCP click reaches a card's side tab while no tab is drawn (a card showing everything), as it reaches any
        hidden part; a mouse cannot.
      - With three sources G1's compact bars are 70 wide and Detune's name gives way to "50 ct" (D438 allows it).
      - The frame-time test now paints the opened card whole each frame (3.35 ms against 2.53 without it in the
        Debug test program); a real frame repaints it only when one of its knobs moves.
    - Found while building 0.11.0 bundle 2 (WP34), not built:
      - ~~The combine block's Amount ring: its outer modulation ring reaches 25.8 from the knob's middle, the block's
        component 22, so about 4 px of the ring are cut on each side (WP34 counted 0.8 past the edge for the 45.6 ring).~~
        0.11.0 bundle 3: the block and Amount paint past their edges, the rings whole.
      - A press on the combine block selects no slot; a press on a card selects its slot.
      - ~~Two tables of each type's combine modes: `src/interface/CombineModes.h` (the block, IdleRules) and
        `combineActing` in `PlayStrip.cpp` (the chain). The chain also knows Sync needs a source before with a wrap
        track (VA, Chip, FM2, FM4, Wavetable); the block does not, so after a Noise the chain reads "+" while the
        block's word Sync stands lit.~~
      - ~~The chain shows "FM" with Amount at 0, where the engine does nothing.~~ Both 0.11.0 bundle 3: one rule,
        `combine::idleWhy`, for the block, the idle rules and the chain.
      - Combine and Amount stay on G2's and G3's controller and DAW pages (the block is not a card); the badges of a
        card in hand never reach the block's Amount.
      - The Amp env and Filter env read_screen lines put the screen's Loop and One Shot words before ", N hidden".
      - MiniLab Home's Voice page now holds Voices; EG is reached by the browse knob only.
      - The old "PanelSnapshot" group was not run with bundle 1 and failed 20 checks on the missing Env 1 and Env 2
        chips, the Notes card and Amp's Level; repaired with bundle 2. Its `card-unfolded-effect` picture is likely
        skipped (F1 hides nothing, so no side tab), and its `states-box-left` still clicks the alias `card.A.AMP`.
    - Found while building 0.11.0 bundles 3 and 4 (WP34), not built:
      - ~~The Ladder's knob "G3 > Cut" still shows a slot code on the panel.~~ The repair (D524): "Src 3 > Cut".
      - ~~Matrix grid tags of long sample names may run past the tag column.~~ The repair measured it: "808 Snare &
        Clap 2" ends at 117 of 207, its longest setting at 184.5; a test keeps it so.
      - ~~The sample undo names ("Sample A G1") keep their slot codes.~~ The repair: "Sample into A · Sample".
      - ~~The crowded chain mixes "Com" and "Comp".~~ The repair: one type reads alike on a line.
      - ~~Pick mode rings no on/off switch.~~ The repair: they cannot be pinned (`canPin`), so no ring; REVISIT.
      - ~~The frame-time test overflowed the stack beside few groups.~~ The repair: split, on the heap.
    - Found while building the 0.11.0 repair (D524), not built:
      - ~~Knob 8 on the MiniLab and the DAW's lane move Volume alone; only the knob on the screen runs into the
        Boost.~~ Decided, not a fault (D553): knob 8 on a controller and in the DAW's lane moves Volume only.
      - ~~The app saves the state at once when a volume moves, but not when only the Boost moves
        (`CoolSynthStandaloneApp.cpp` 115 to 126).~~ Done in 0.12.2: the Boost is watched as the faders are.
      - The dialogs (Preferences, Save sound, the browser, the small boxes, the controller card), the drag's ghost and
        the ghost chip keep the two-band shadow.
      - A compact card's arrow line says "no side tab (every setting on the card)" though it hides settings.
      - The browser's read_screen line says "a click goes into A G1" and the MCP's set_file answer "A G1 now plays".
      - The Matrix's screen-reader titles and hints still say "G3 To Cutoff" (`targetName`).
      - The `panel-tabs-solo` pictures crop the rack (an empty Filters lane and EG), not the tab row they are named for.
      - ~~The notice's Undo button stays through a controller's knob or the host's automation: neither makes an undo
        step, so only its 8 s end it there (the mouse's press and a key end it at once).~~ Done in 0.12.2: any
        setting moved, by the host or a controller, ends it.
      - The browser's own notice line keeps " · Undo brings it back" as words, with no button.
    - Seen in the running app after the 0.11.0 repair (D525), not built:
      - ~~Juno Pad (edited, loaded in A and B) lists every master effects routing twice in the Matrix (Swell to
        Reverb Size 10 % twice, Swirl to Chorus Rate and Depth twice). Check whether the factory sound has them once,
        whether a load into each layer adds the master's routings again, and whether the depth doubles.~~ Done in
        0.12.1: the factory sound held them in both layers; layer A holds them now, the amounts added.
      - ~~A macro's menu has no row that frees its place; a place is free only when the sound has fewer than four
        macros. So pick mode and the "+" drag were not driven in the running app, only in the tests.~~ Clear in its
        menu (after 0.11.0, with click to arm).
      - With the Pinned strip closed, a macro's menu opened through the MCP server appears in the middle of the panel.
      - This computer's Boost is stored at +12 dB (the MiniLab's fader 4 at its top), so Volume reads +12.0 dB.

    - Found around the click-to-arm build (WP35), not built:
      - After the lid closes through the MCP server, the hint line keeps the pointer's words of a card no longer
        shown ("A · Reverb · Shimmer ...").
      - ~~Juno Pad (08-studio-1982.csbank lines 47 to 52) and Deep Field (05-observatory.csbank lines 99 to 100)
        hold their master effect routes once in each layer (fx and b.fx). The engine adds both, as the author
        meant when each layer had its own macros, so the sound is right and the Matrix lists each twice; since
        0.9.0. The fix when the bank is next worked on: delete the b.fx lines and give layer A's routes the summed
        amounts (Juno Pad f2.size 0.2, f1.rate 0.16, f1.depth 0.3; Deep Field f1.size 0.1), with a test that
        refuses identical master routes in both layers of one sound. It moves renders with macros up in the last
        bits, so it needs the whole-bank sound runs.~~ Done in 0.12.1, those amounts; the group "Factory bank
        (0.12.1): ..." refuses a master route in both layers.
      - ~~Matrix.cpp near line 1367 lists a layer's own insert routes (I1 to I6) under "Master effects" too (OB
        Strings' macro 2 to i1.depth).~~ Done in 0.12.2: under "Layer A effects" or "Layer B effects".
      - On Ice the "Armed" tag's fill is 2.2 to 2.9 to 1 against the macro's place (its letters 4.1 and up, its
        ink edge carries it); look again if the tag reads weak on the screen.
    - From the layout draft's newer export (Draft1 of 2026-12-13, D532), not built and not decided:
      - The look, at our knob size: the shaded cap with a soft shadow (one kept image per size, look and scale,
        as the menus' shadow), an arc about 4.6 wide touching the cap, the pointer in #2b363f, the screens'
        gradient with a hairline edge and the curve clipped to the rounded corners, the on/off dot left of the
        name with a glow on Ice, a selected card's outline inside the plate. Fresh needs its own values: a dark
        cap, no white glow.
      - Small rules: "Oct" and "Res" as the panel's short names (the DAW's names stay), "FX send" on the third
        fader, the Modulation lane blue and the envelope lanes purple, the lane's name strip joined to the lane
        (22 wide) and grey when nothing in the lane is on (his grey is 1.36 to 1 on the lane: stronger).
      - The owner's decisions, each with a picture first: knobs at 39 px (they run into the modulation rings at
        18.5 and 21.5, so the rings, the 52 spacing and the fit rules all move); the EG card as Attack, Decay,
        EG int and a Target switch (the engine has Env 2 to the first filter only; Pitch and Pitch 2 would be
        Matrix routings or new parameters); the cross and the hidden count off the cards (Remove needs another
        home first); a Fold button against our compact cards; the VA card's first five (his: Shape, Pitch, Fine,
        Oct, Level); Voices on the closed lid only; the pin's number in the middle of the knob (a black circle
        with a white number is the controller's knob number on our cards); Arp and Chord narrow when off; the
        master effects in their own column.
      - Not to take as drawn: knobs with a middle that show no value arc; pictures dropped from three cards on;
        fixed knob counts per card; another typeface (his Inter and JetBrains Mono) without a decision.
    - Found while repairing 0.11.0's Sound runs (D534), not built:
      - One shared teller thread for all plugin instances instead of one each: the hosted VST3 test's leak lines
        at exit are 9 with three instances, 6 before; one 24-byte thread record each (JUCE's thread holder), not
        growing.
      - The check in a real DAW: automate a pinned knob's lane in write mode; nothing may be recorded on the
        setting's own lane, and the move arrives a block later.
      - A project saved within 10 ms of a host's automation can store the setting's value from before the move.
        Postponed by the owner on 2026-12-13 (D554), still open.
      - A host that changes program off its message thread was open to the silence before this repair.
      - The engine's test "the record keeps its old fields ... never sees half a record" (V3LiveTapTests.cpp
        about line 1440) wants more than 10 reads in 300 ms beside a writer that never rests. On GitHub's
        machine it got 73 in one run and 6 in the next, same engine, 0 torn records both times (D537). Make
        it wait for a number of reads, with a long limit, instead of counting them in a fixed time.
      - A CLAP instance starts no teller thread: the CLAP wrapper calls createPluginFilter() directly, so the
        constructor sees wrapperType_Undefined, as in tests and tools (is_clap is already true there, not
        asked). The timer tells the host there, on the message thread, which suits the wrapper's one-writer
        queue (juce::AbstractFifo) and CLAP's request_flush (not on the audio thread). It works by accident: if
        the teller thread is ever given to CLAP, two threads write that queue.
    - Found while building 0.11.1 (WP36), not built:
      - The Always strip's knobs stay 52 apart: its faders' places are fixed, and 54 would move them.
      - Three sources in the Sources lane show 2 knobs each at the 54 pitch (3 at 52), with the two combine blocks;
        the filters' three still show 3.
      - The words still say "ringed" where knobs now dash their track: the armed and pick answers of the MCP's
        click, read_screen's "ringed (N)" and the click tool's description.
      - A connection the engine always makes (Env 1 on a level, the fixed Env 2 on the first filter's Cutoff) counts
        for the rest dot, so those knobs always show one; the layout draft does not say.
      - The controller's numbered square sits 3 further out each way than the circle did (12 right, 28 over), so
        its corner keeps off the larger ring; the draft draws no such square.
      - The Arp lane's first and last knob names, at up to 52 wide, reach the screen's edge and the card's edge at
        the 54 pitch; the knobs start at 279 so the seventh ring stays inside the card.
      - On Fresh the cap's edge is 1.15 to 1 on the card at its lower right (the draft's dark encoder melts into its
        ground there); on Ice the pink curve is 2.16 to 1 where the screen's glass is lightest.
      - The README's pictures and the try pictures still show the knob of 0.11.0.
      - The Pinned strip's Brightness knob shows a pale arc from the start at 0 %; older than WP36, seen in its
        repair round's pictures.
      - ~~The one-ring pictures' test expects three sources on Detune, which the sound already gives a fourth.~~
        Settled in e5ee69d: the cell says "several sources" and the check asks for two or more (the fourth is the
        sound's own Thickness macro).
      - The warm first paint after the lid opens reads over 30 ms (32.4, 31.2 ms; since 0.28.0 printed, not a
        check, D630) when the Hosted VST3 group
        runs first in the same test program; 21.4 to 21.8 ms otherwise (D540). Find what the hosted group leaves
        behind, or run the timing groups in their own process.
      - The drag tool's "amount" still says "For a ring or a socket"; it is a span now.
      - Layout (0.11.0 b3)'s combine Amount group calls expect before beginTest, so it crashes when it runs first
        (older than WP36).
      - With nothing free in the Pinned strip, pick mode cannot start; the tests clear macro 4 to reach it.
    - Found while building 0.11.2 (WP37), not built:
      - The cards stay at 40, 2 after the 22 strip; the layout draft leaves 6. Moving them 4 right moves every
        card rule and the right column.
      - The closed lid's lanes (Sounds, Arp, Chord) and the Pinned and Always strips keep their old name tabs;
        the draft's joined 22 strip is only built for the open lid's lanes.
      - A compact card's bars keep the whole names Octave and Resonance, cut by an ellipsis; the draft has no
        compact cards.
      - Fresh's Modulation lane keeps its violet tint #221d33 under the new blue words.
      - The Fresh strips have no fill (Fresh draws no label tabs), so the join shows only as the words' place.
      - On Ice the Modulation strip #7fd4ff is 1.00 to 1 against its lane, as the draft draws it; it stands
        apart by hue only.
      - The third fader's meter is still named "Effects meter" to a screen reader; the fader reads FX send on the panel and, since 0.22.0, on the MiniLab's screen.
      - On Fresh an LFO's chip and its name over the modulator's knobs stay Fresh's teal #5fd0c0 beside the
        Modulation strip's blue #7fd4ff; the draft draws both in #7fd4ff. Changing Fresh's LFO colour moves the
        rest dots and spans too.
      - ~~Editing (WP15 bundle 4) E12, E13, E14 and (bundle 5) E15 fail on the stacked rings WP36 took away
        (Knob::ringAt -1, no ring parts, no ring dot on a side tab); seen on the 0.11.2 build, not caused by it.
        Rewrite them for the one ring or retire them.~~ Settled by "Tests: the editing groups follow the one
        ring": E12 and E13 press and double-click a selected macro's span (Shift fine added), E14 counts spans
        for knobs, E15 takes the hidden settings as the card counts them; no fault found in the panel.
      - The 2x pictures of a card on the board are soft: the card's kept still is drawn at 1x and scaled.
     - Found while building 0.12.0 (WP38), not built:
      - With two master effects the master lane (314) folds one and shows one knob of the other; the layout
        draft's master column is the same width, so a wider lane is a layout question.
      - With five or six master effects the folded cards narrow to 54 or 49, under the designer's folded card of 68 (0.29.0, D634): their picture and Open narrow with them. Ask the designer whether the master lane should widen, or the picture stay whole and the cards overlap less.
      - The closed lid's Voices strip is the 16-wide inside label, not the open lid's joined 22 strip.
      - WP39 left dead code to remove in a quiet build: the compact bars and the folded card's small knobs (never shown); 0.22.0 took out the effects row's fold line and the combine block's compact form.
      - OneRingFitTests still measures the effects rule in the shared lane of before WP38 (1220 less the label);
        both sides agree, the number is stale.
    - Found while building 0.12.1, not built:
      - ~~Copy layer copies the layer's master effect routes too (copyLayerValues takes every pA. setting), so after
        copying a layer of a sound with master routes (Juno Pad's A onto B) both layers hold them: the engine adds
        both, the depth doubles and the Matrix lists each twice, as 0.12.0's Juno Pad did.~~ Done in 0.12.2: Copy
        layer, Double and the octave copies copy no route to a master effect, and the target layer keeps its own.
        Storing master routes with the sound was offered and not taken (D554, D555).
      - ~~A project or saved sound made with 0.9.0 to 0.12.0's Juno Pad or Deep Field keeps both layers' routes;
        only a fresh pick from the list has them once.~~ Decided, not a fault (D554): such saves keep their double
        master routes.
    - Found while building 0.12.2, not built:
      - A load writes about 215 values outside the patch path (Supersaw to Juno Pad), so settingMoves() counts them;
        harmless for the Undo button (a load is its own undo step), but the count is not only the player's moves.
      - In this checkout `git pull --ff-only` stops with "Cannot fast-forward to multiple branches"; `git fetch`
        then `git merge --ff-only origin/main` works.
    - Found while building the prototyping workflow, not built:
      - Facts gap: parts.json records VA 1 opened to 800 wide in its layer A state where the app shows 368.
      - The kit draws layer B and the Matrix tab as a placeholder.
      - A pin's default tag is the slot name where the app shows the card's.
      - Pins of generic pN settings show no value without value=.
      - picture="lfo" on a card of an unknown type draws an empty screen.
      - The kit README says to copy the template to prototypes/your-name; the entry file asks for
        prototypes/<yyyy-mm-dd>-<short-name>.
      - The kit is tried in headless Chrome only; that the Mac writes the same facts bytes is not checked.
    - Found while building 0.13.0 (D560, the designer's look), not built:
      - Buttons, tabs, chips, the top bar's readings and the tab row's setting names keep the sizes the old lettering
        measured; Inter is wider, so their words are centred in that room or drawn smaller (CPU 100 %, 88/88 voices,
        Balance, Detune and Spread at about 89 %, long chip names). Size them from Inter when the layout is redone.
      - Card type buttons, macro names and the modulator row's name arrow follow their words, so they are 2 to 8 px
        wider than in 0.12.2; nothing beside them moves. The voices reading stands 8 before the CPU reading's first
        letter, as before, so with the wider "CPU 0%" it sits 6 px further left.
      - Knob names are Inter at 9.5 px and -0.02 em, not the designer's 10 px, to stay within the 54 pitch.
      - The designer's idle lane grey #9fb0ba reads 1.4 to 1 on the Ice lane (the old rule was 3 to 1); his dark off
        ink #74858f reads 3.3 to 1 on his dark card.
      - ~~Not taken from the look files yet: the engine pills' dark fill and inset shadow, the small buttons, the
        combine block's fill, the off-card arcs and the idle opacity of .38.~~ Built in 0.13.2 (D566), the engine
        pills apart: the chain's chips already had his chip fill, and his inset shadow is the upright pill switch's,
        a part the app does not have yet (item 68).
      - ~~The Amp EG card's arcs are in the Amp's white; the designer's boards draw them in the envelope purple (the
        card anatomy, planned under 67).~~ Built in 0.13.2 (D566), Amp EG and EG both, in his envelope arc #b9a8ff.

67. The designer's simplified layout, planned and not built (D560, 2026-12-13; the owner: "put all the rest in
    future to-do plans, so he knows that it's planned, not yet implemented"). 0.13.0 takes the look only. The
    full list, also for the designer, is in `docs/design/prototyping/STATUS.md` under "The simplified layout in
    the app"; keep the two in step.
    - The layout: ~~rows and cards in his sizes with the smaller picture and Fold; the Pinned bar with 8 places
      under the tab row~~ (built in 0.14.0, D566); ~~the chain in two rows, the bigger scope, the taller top band~~
      (0.15.0); ~~the wider tile between the sources~~ (0.14.0); ~~the modulation section as tiles with one settings
      card and Sync, Retrigger and One shot as switches~~ (0.15.0); ~~tab row, effects rows, hint line and keyboard
      as drawn~~ (0.14.0); ~~the EG card with EG int~~ (built in 0.18.1, D575; ~~his Target switch waits for the engine~~ built in 0.19.0, D582); ~~the open panel about 978 high~~ (950, 852 with Pinned hidden,
      in 0.15.0).
      ~~About 300 position checks in 15 test files are redone with it.~~ (0.14.0)
    - New in the panel, no engine change: ~~Copy to B and Copy to A~~ (built in 0.16.0, D569); ~~Hide pinned; the empty Pinned places 6 to
      8~~ (built in 0.14.0, D566); ~~Layer LFO 1 (the engine's global LFO 1) with its tile and Matrix button~~ (built in 0.16.0, D569); ~~Chord on or off~~ (built in 0.13.2, D566).
    - ~~Needs the engine, so a sound release: the envelope's Target switch (Cutoff, Pitch, Pitch 2; look first
      whether a mod route can do it); Wheel on Layer LFO 1.~~ Built in 0.19.0 (D582) as two new layer settings
      (pX.voice.env2Target, pX.voice.wheelToGlfo1) at the end of the DAW's list.
    - For the designer to draw: ~~the closed lid, the Matrix~~ (drawn, and built in 0.18.0, D571), the dark menus, and a place for the parts his
      design leaves out (Save, Undo, Redo, the Arp light, ~~Own arp~~, the other layer's box, the Pinned menu,
      macros, the master chain, the wheels, each voice's LFO 1, and on the closed lid ~~Ratchet~~, Chance, ~~New
      patterns~~ and the Voices switch; struck ones gone in 0.29.0).
    - The owner's decisions before the layout is built, each a pick list: the left-out parts; what the Pinned
      bar holds; how a card is sized; the window's height; ~~the Matrix and the closed lid restyled or rebuilt~~ (restyled in 0.18.0);
      when the engine controls come.
    - Untried: the setup on the designer's computer; his account pushing a branch; the kit in Firefox and
      Safari.
    - ~~Seen by the lead in 0.13.0's snapshot pictures, not built: the Matrix's route box is a dark plate in Ice
      and a light plate in Fresh, and its value ("15 %", "10 %") reads very faint on both; look whether that
      is meant, and at the same box in 0.12.2. Not looked at: Preferences and the save dialog in the new look.~~
      Repaired in 0.13.2 (D566): after a change of look the box kept the look it was first drawn in (0.12.2 the
      same); Preferences' and Save sound's buttons were the dialog's own colour in Fresh.

68. The owner's notes of 2026-12-17, after 0.13.1; parked, not decided, not built. More notes follow in the same
    session; add them here.
    - "the three buttons: on off pinned, on off lid, on off ARP chords, etc. ... and then we move to one view
      for these things". The lead's reading, to confirm with a picture before anything is built: three
      show-and-hide buttons (the Pinned bar; the lid's part, the cards; Arp and Chord, and possibly more parts),
      and with them one view whose parts are switched on and off, in place of today's two views, lid closed
      and lid open. Touches item 67: Hide pinned, the window's height, Arp and Chord narrow when off (item 66,
      Draft1), and what the closed lid is.
    - "the hidden crosses that appear to remove components panels ... when the panel is focused under the mouse
      cursor": ~~to build~~ already in the app: a card's × shows only while the pointer is on the card or the card
      has the keys (docs/interface-v3.md, the card's head). Nothing to do. Still undecided from item 66 (Draft1):
      the designer's board draws no cross at all.
    - "there's sound work, but I want to keep that back for now": no sound work is started; the two engine
      controls of item 67 wait with it.
    - The owner's five answers of the same day (D566), which settle item 67's open decisions: the lid stays
      with two fixed views plus Hide pinned (one view with three buttons not taken); every part his board
      leaves out is kept, in his style, where today's panel has it; the Pinned bar's empty places stay empty
      with the plus sign (the defaults no longer fill them: the defaults logic and its tests change); today's
      arrows plus his Fold; the low-hanging fruit first as 0.13.2, then the layout as its own release. By
      the lead: the Matrix and the closed lid restyled only; 978 high with the lid open and Pinned shown.
    - To check when the layout is built: 978 high on a 1080 screen at 100, 125 and 150 % scaling; where the
      four defaults are reachable on the open lid once they leave the Pinned bar.
    - ~~The kit's `panel.html` still says "CoolSynth 0.12.2" in its title.~~ No version in it since 0.13.2.
    - Found while building 0.13.2, not built: the designer's "engine pill" (pillFill, an inset 0 1px 2px shadow) is
      his upright 2-3 position switch (the Target switch, the LFO's Sync and Retrigger); the app has no such part
      yet. It comes with the modulation tiles of item 67; the chain's chips already wear his chip fill.
    - ~~Found while building 0.13.2: Preferences' Theme row shows Fresh chosen in the Ice snapshot; a test that sets
      the look without the setting, not the app. Make the snapshot set both.~~ Done in 0.16.1.
    - ~~Found while building 0.14.0: his × on a Pinned place is not built; the knob's menu unpins as before.~~ Done in 0.16.1.
    - ~~Found while building 0.14.0: the tab row's wells keep 58, 58 and 50 wide; his are fitted to their words.~~ Done in 0.16.1, fitted to their widest value so they do not move while dragging.
    - Found while building 0.14.0: ~~the lanes keep their 8 corners (his 10)~~ (10 in 0.16.1) and the content edges 16 to 1264 (his 20 to 1260).
    - ~~Found while building 0.14.0: the right lane's label stays "Filter env" where his board says "Envelope".~~ Done in 0.16.1.
    - ~~Found while building 0.14.0: EG int is not built; it waits for the EG card's engine work.~~ Built in 0.18.1 (D575) as the first filter's Env, no engine work.
    - ~~Found while building 0.14.0: the folded effects row height (90) is unused since WP39; look whether it can go.~~ Gone in 0.16.1.
    - Found while building 0.14.0: with the defaults gone, Glide, Brightness, Space and Volume on the open lid are
      reached on their own parts only (the top band, the Amp EG card); a controller's knobs 5 to 8 say "Free".
    - ~~Found while building 0.14.0: "InterfaceModel: the Workshop second" and the closed list's "one row down" fail
      on this computer: My Sounds holds sounds here and comes first (D180); the tests assume it empty. Make them
      use an empty My Sounds.~~ Done in 0.15.0: every test group starts on an empty My Sounds of its own.
    - ~~Found while building 0.15.0: the settings card's amount bar (his 68 wide at 126) is not built; a source has no amount of its own.~~ Built in 0.18.1 (D575): it shows one of the source's modulations, chosen from a menu with several.
    - Found while building 0.15.0: the scope keeps 200 wide and an 80 high box with its note line under it (the engine's 192 columns); his is 180 by 90.5.
    - ~~Found while building 0.15.0: the voices and CPU readings stay two parts; his top bar letters them as one line with a dot.~~ One line with a dot in 0.16.1; still two parts, each with its hint.
    - Found while building 0.15.0: the settings card's knobs keep their names and values 1 px apart (55 and 66 under the card's top); his are at 54 and 69.
    - Found while building 0.15.0: the chain's chips keep their names and second lines in two lines, sized to their words; his are one line each, the same width.
    - ~~Found while building 0.15.0: Loop and Trigger, also two-stop settings on the envelope cards, stay knobs; his board draws switches for Sync, Retrigger and One shot only.~~ Switches in 0.16.1.
    - Found while building 0.15.0: his band ends at 185, between pixels at 125, 150 and 175 %, so every section under it was drawn off whole pixels in the draw tests, six times slower (16 to 20 ms a frame, 2.4 to 2.8 at 184); it ends at 184.
    - ~~Found while building 0.15.0: the fullest crowded chains (thirteen chips, two combine words) no longer fit the chain's 546 with Inter's letters; their chips now narrow alike, the words fitted smaller. A look at them is open.~~ Looked at in 0.16.1, Ice and Fresh: the chips are whole and readable, 14 or more clear of the scope; the folded effect cards cut "Compressor 3" at the box's top, now lettered smaller to fit.
    - Found while building 0.16.0: Copy to B's menu starts with Whole layer, which his board does not draw (his rows are the cards only); the whole-layer copy carries routes, so the dim last line reads "A card: only settings and on or off, not routes or pins".
    - ~~Found while building 0.16.0: the card rows are only in the Copy to B menu; a card's own right-click menu has no Copy to the other layer.~~ Done in 0.16.1.
    - ~~Found while building 0.16.0: his add menu names "Layer env" for the engine's global envelope; the panel keeps "Global Env".~~ Done in 0.16.1; the DAW's lanes keep "Global Env", as for the LFOs.
    - Found while building 0.16.0: the DAW's lanes still say "Global LFO 1" and "Global LFO 2" for Layer LFO 1 and 2 (kept on purpose: renaming them would change saved automation names).
    - Found while building 0.16.0: the step sequencer's Matrix button sits on its head line after the name, since its steps fill the picture's place; his board shows no step sequencer card.
    - ~~Found while building 0.16.0: the Matrix button opens the source's first modulation in the layer; a source with several shows them all in the Matrix, but only the first is selected.~~ In 0.18.1 it opens the one the amount bar shows.
    - ~~Found while building 0.16.0: the kit's panel.html draws the cards' two arrows 14 wide and 12 lower than the app's 21, and the closed Pinned strip's free places without the word Free; the kit's own drawing of those parts is older than the layout.~~ Repaired in 0.17.0 in panel.html, with the Always knobs' rings.
    - ~~Found while building 0.16.0: the open README picture's chain is the crowded three-line form (A, B, M with short chips) for the edited Supersaw; the uncrowded two-row form shows in the snapshot test's pictures only.~~ Done in 0.17.0: the README's open pictures show Supersaw as it loads.
    - Found while building 0.16.1: Loop and One shot in the Amp EG's and the EG's all-settings view stay knobs; only the modulation settings card's Loop and Trigger became switches.
    - Found while building 0.16.1: the window no longer moves when a fold leaves the size alone; an effects fold never refitted the window, so if the owner still sees a move there, the cause is elsewhere.
    - ~~Found while building 0.17.0: the kit's panel.html still draws the faders' handles as blue dots on one line, where the app draws dark round handles over two meter lines.~~ Done in 0.18.4.
    - ~~Found while building 0.17.0: the kit's panel.html draws the macros' tags outlined in their colour and their handles at the top left; the app fills the tags dark and puts the handles at the place's bottom right.~~ Done in 0.18.4.
    - ~~Found while building 0.17.0: the kit's panel.html draws the cards' + tiles plain; the app dashes them in the lane's colour.~~ Done in 0.18.4.
    - Found while building 0.17.0: the Audio and MIDI settings window is JUCE's own and keeps its look; the designer's shapes reach only the screens CoolSynth draws.
    - ~~Found while building 0.17.0: the dialogs keep their banded shadows with only their corners at 10; the menus have the designer's soft shadow.~~ The menus' soft shadow on the dialogs and small boxes in 0.18.0.
    - ~~Found while building 0.17.0: the Matrix's grid box and the closed lid's own boxes (Arp, Chord) were left as they are (not in WP41).~~ In the designer's shapes in 0.18.0 (WP42).
    - Found while building 0.17.0: "Tab row (0.10.0)", "Knob states (0.10.0)" and "Repair (0.11.0)" still checked 0.16.0's well widths and a tab row without Copy to B; their numbers are 0.16.1's now.
    - ~~Found while building 0.17.0: the snapshot `panel-save-name-in-use` types a factory name, which Save sound does not refuse, so it shows no warning; it needs a name from My sounds (the browser's `rename-in-use` shot shows the warning's shape).~~ Done in 0.18.0: it types Big Room Stab from the test's My sounds.
    - Found while building 0.16.1: the wells are as wide as their widest value (about 67, 67 and 53), not the board's live width at each value (53, 66 and 40 at the board's values).
    - Found while building 0.18.0: the designer's page draws the modulation section under the Matrix lane; the app leaves it off the Matrix tab, because its meters, drags onto knobs and the card in hand need the layer tab shown (WP42).
    - Found while building 0.18.0: the closed Arp lane stays 400 wide (his 390 would put the side tab on a knob) and the Chord lane 190 while off (his 120); the Sounds list keeps one column, its well 4 under the head (his 8) so that five rows fit.
    - Found while building 0.18.0: the Matrix list's amount slider is his 220 wide (was 238), so a drag across it moves the amount about 8 % faster.
    - Found while building 0.18.0: the Matrix list drops the "Curve" head for his count; Scaled by stays as the app's column, which his page does not draw.
    - Found while building 0.18.0: the Matrix's note sits on the Grid and List line, about 8 higher than his; the closed lid's two buttons are lettered in Inter 11 SemiBold, his perhaps 12.
    - ~~Found while building 0.18.0: the kit's panel.html names the Matrix rows' source wells part="matrix.rows"; the app's per-row parts (matrix.row.N.source) are made per route and are not in parts.json.~~ In 0.18.4 the rows carry the app's names; the kit lists them as notes, since the facts' panel has no routes.
    - Found while building 0.18.0: the Hosted VST3 group passes and the CRT still prints "Detected memory leaks!" at exit (the leak dump of item 63).
    - Found while building 0.18.1: the amount bar shows matrix rows and effect routes only; a source whose only connections are fixed ones the engine makes (no slider in the Matrix) shows the empty bar.
    - Found while building 0.18.1: the bar sits on every modulator's card, Pitch bend's and the step sequencer's too; his Pitch bend card draws none.
    - Found while building 0.18.1: the two lines after the last knob ("1 destination in Layer A" and the sentence) stay beside the bar, which names one target only.
    - Found while building 0.18.1: the opened Amp EG and EG cards' "1 destination" sat on the head line over the first dials' rings; it moved under the screen, the head keeps "Env 1".
    - Found while building 0.18.1: Layer env's Trigger values "First Note" and "Every Note" were 60 wide in their 56; the card letters them "1st note" and "Each note", the DAW and the hint keep the full words.
    - ~~Found while building 0.18.1: the kit's panel.html draws the bar with the designer's example (VA 2 Detune, +12 %) and his knob-x of 149, not values measured from the app.~~ In 0.18.4 Supersaw's own: Amp Pitch, 0.6 %.
    - Found while building 0.18.2 (D577): tiles. A section's kept picture is one image; a change in one part (a card's look) makes the whole row anew. Pictures in tiles would make only the tile that changed.
    - Found while building 0.18.2: the frame model. The window's frame is JUCE's own; a model that paints once per vertical blank with all its dirty areas joined was not tried.
    - Found while building 0.18.2: the window's own frame times. "Panel: Direct2D costs" paints into images; the real window's frames (present and wait included) want PresentMon on the running app.
    - Found while building 0.18.2: a tab switch still makes every rack row, the source strip, the modulator row and the Play strip anew (about 25 ms of work and 18 ms of paint in the Debug build at 175 %); only the editor's ground keeps a picture per tab. Their pictures depend on many states (each card's look, idle knobs, the chips), with no key that names them all yet.
    - Found while building 0.18.2: Rack::layOut has every row look again (2 ms each in the Debug build with nothing changed), and a fold or a tab lays the rack out more than once; a fold's work is still 16 ms in the Debug build.
    - Found while building 0.18.2: a knob drag still reads every section's values each frame (2.6 ms in the Debug build, about 0.8 ms in Release); reading only the setting that changed needs the processor to say which one, and the linked knobs, idle states, chips, Matrix and pins to follow it.
    - ~~Found while building 0.18.2: the editor's ground at 175 % is about 10 MB a picture; with three kept (layer A, layer B, the Matrix) the kept pictures come to 53 MB on the graphics card, past the 25 MB the architecture's budget gives a window at 200 %.~~ In 0.18.4 the architecture's budget says 53 MB and why.
    - ~~Found while building 0.18.2: the timing group's 1.0 and 0.8 lines seem to draw the pictures kept at 1.75 (the kept pictures weigh 53.1 MB at every scale), so only its 1.75 lines are sure to measure pictures made at their own scale; why the scale is not followed there is not looked into.~~ Repaired in 0.18.4: the board's 120 ms resize wait never ended in the test (no message loop), so the pictures kept the first scale; the test ends it before each scale.
    - ~~Found while building 0.18.2: the group "After 0.11.0: the lid's first frame (the green flash)" crashes when run alone (COOLSYNTH_TEST_ONLY on its name): wholeFirstFrame calls expect before its first beginTest. It passes in the full pass, after another group.~~ Repaired in 0.18.4.
    - ~~Found while building 0.18.2: Hosted VST3 in the Debug build ends with 9 leaked blocks of 24 bytes in the CRT's report (the test still passes); whether 0.18.1 shows them too is not checked.~~ Looked into in 0.18.4: the same as item 63's six blocks, JUCE's own. The dump's first block {59497} is a `CurrentThreadHolder` (`juce_Thread.cpp`: a vtable, its count 4, then the list's head, 24 bytes) and the eight others its `ThreadLocalValue` entries (a thread id, the next entry, the value), chained each to the one made before, one per thread that touched it; the plugin's module stays loaded to the program's end with JUCE threads of its own still running, so the record is never freed. Not ours, left.
    - ~~Found while building 0.18.3 (D579): the app's window, fitted to the screen's height at 175 %, is placed 28 below the work area's top and runs that much under the taskbar: keepOnScreen counts JUCE's own title bar as if it were outside the window's bounds, as a native one is. And the window there holds its content a pixel wider and taller than the editor, a thin strip of the ground at the right and bottom edges.~~ Repaired in 0.18.4: keepOnScreen counts only the system's frame outside the window, and the fit takes a size whose window fills whole screen pixels; the editor takes its window's content whole when that is a pixel off the panel's shape (JUCE rounds the window's place to its scale, which can add a pixel).
    - ~~Found while building 0.18.4: at a 1.25 scale with window size 150 % (in the test: the system's 175 % times JUCE's 0.714), the window's content is 1919 by 1425 and the editor 1919 by 1424, one logical pixel (1.25 screen pixels) of the window's ground at the foot.~~ Repaired in 0.18.4: the trace showed limits up to 2200 x 1633, so not the limit; the peer rounds its own place, 1038 high for an asked 1037.14, so the window came back 1453 for 1452, while the holder was still following the editor's own new size and only moved it. The editor now looks at its holder a moment later (parentSizeChanged) and takes a pixel more.
    - Found while building 0.18.4: the lid's warm first paint reads about 21 to 23 ms in Debug against its limit of 30 (cold about 46). The check that matters is warm under 0.6 of cold; the 30 ms limit is printed only since 0.28.0 (D630), and a Release reading (about 13 ms) would allow a limit of one 60 Hz frame there.
    - Found while building 0.18.4: in the kit's Fresh look the faders' two meter columns are faint against the strip (the meter's ground on a dark plate), fainter than the app's.
    - Found while building 0.19.0 (D582): EG int's pitch law is linear, 100 % being 48 semitones as a Matrix pitch row; the minilogue xd's own curve toward pitch (finer near 0) was not found in its manual. A curve would change no existing sound.
    - Found while building 0.19.0: Target has no "Cutoff + Pitch 2" stop; the three factory sounds doing that (Laser Lead, Sync Lead, Prophet-5 Sync II) keep their Matrix row.
    - 0.19.0's sound runs failed in three app test shards in groups its builder had not run (D588 repaired them; 0.19.0 was not tagged and went out inside 0.20.0). From now on a release with new parameters or a changed card runs the whole app test program locally, every group, before the sound runs.
    - Found in 0.20.0 (D588): a filter slot's Type lane has 9 choices now (the Diode last); a host's automation on a Type lane, stored normalised, lands one type over for the later choices. A choice list that only grows could be read by name in a future host-facing format.
    - ~~Found while checking 0.20.0 in the running app (D592): every start of the app saves the loaded state again two seconds in (the faders' save-on-move check starts from zeros), in that build's format. A test build started for a check so rewrites the owner's last state in a newer format; an older build then refuses it with a notice and keeps it untouched, but opens on the start sound. Wanted: the first check takes the loaded values as saved, and a switch (an environment variable or an argument) that gives a test instance its own settings file.~~ Repaired in 0.21.0: the first check takes the loaded values as saved (`SaveOnMove`), and `COOLSYNTH_SETTINGS_FILE` gives a test instance its own settings file.
    - ~~Found in 0.20.0 (D588): Accent and Slide have no Matrix destinations, and the step sequencer's slide steps are its own~~: both built in 0.23.0 (Matrix destinations, an accent per step).
    - ~~Found in 0.20.0 (D588): the Diode has one mode, low-pass~~: BP and HP built in 0.23.0.
    - ~~Found in 0.21.0 (D590): Succession 808 on its VA sine still flags at every note start in the sound test's line, 9 clicks, the loudest -59.4 dBFS above 3 kHz~~: fixed in 0.23.0, its attack 0.5 to 1.5 ms (the guard's line: none; its loudness -20.2 LUFS, unchanged).
    - Found in 0.21.0 (D590): Succession 808 carries two pairs of the same Matrix row from the sound test (Key to G1 Level twice, Key to Env 3 Times twice), copied as they were. One of each with the amount doubled would play the same and free two rows.
    - Found in 0.21.0 (D590): the type numbers 11 to 15 are named Off on a source slot's Type lane, so a DAW lane shows Off six times; a host that automates to one of them gets a source card named Off with no knobs. Names such as "Kick (removed)" would tell them apart.
    - Found in 0.21.0 (D590): Acid's first 20 ms sit 13 % off centre on the VA saw (3.9 % on the TB-303), raised in the click guard's table.

## Standing notes

- Adding a bank file used to make the link fail (LNK1236 on the embedded bank library) because of stale
  incremental-link databases; incremental linking is now off in Debug. If it ever returns, delete the `.ilk`
  files under `build` and build again.
- The engine's specification is in `docs/design/` (DESIGN_V3, REQUIREMENTS_V3, IMPLEMENTATION_PLAN_V3,
  SOUND_BANK_V3); the architecture as built is `docs/architecture.md`.
