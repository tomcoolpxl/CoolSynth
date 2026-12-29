# Prototyping status

What came in by pull request, what was done with it, and what waits for the owner.

The lead (the owner's AI) writes this file; a prototype's pull request does not change it.

Each pull request gets an entry: where it came from, the check's result, how it was handled, the evidence, and the decisions it leaves open.

In a session the lead puts the open decisions to the owner as pick lists and notes the answers here.

## The order of work

The owner, 2026-12-13: "these questions should be asked before we build things, not when the price is already paid."

- First the questions: before anything is built, the lead puts every decision of that piece of work to the owner as pick lists, bundled, and notes the answers here.
- Then the build, exactly as answered.
- Then the pull request: the work comes in as one, and the lead handles it: check, merge, pages opened, pictures made with the kit's screenshot command.
- Then the note: status, evidence and whatever came up during the build, in this file.
- Then the owner: in a session the lead shows the result and puts what came up to the owner as pick lists.
- Last the app: nothing of a prototype goes into the app until the owner names it for a release.

What comes first when two things pull

- The owner's words come before the lead's reading of them.
- A question comes before the cost it decides.
- Running work is not cancelled because of a correction; it is steered.
- No dialog that asks the owner to allow or approve something; only pick lists about real decisions.

## Pull request 1: how a pull request is handled (2026-12-13)

- From the lead, branch `docs/pull-requests-only`.
- Content: "What happens then" in this folder's README.md, the Prototyping block in GEMINI.md, D559 in DECISIONS_LOG.md, and this file.
- Check: text only, nothing to run.
- Handled: merged by the lead on 2026-12-13.
- Evidence: the owner's words, quoted in D559.
- Open decisions for the owner
  - None.

## Trial run: the designer's layout rebuilt in the kit (merged, 2026-12-13)

- What it is: the designer's layout as it stood on 2026-12-13, rebuilt once with the kit so that he continues from it. It comes in as a pull request, as his own work will, to try the whole path.
- Status: pull request 2, merged by the lead on 2026-12-13 (be6fa7c). The folder is `prototypes/2026-12-13-simplified-layout/`. The kit changes it needed went onto `main` before it (37fceb7).
- Check: main's copy of the check on the branch, OK; the check on GitHub, its first real run, passed in 7 seconds.
- Evidence
  - `index.png` and `index-dark.png` in the folder, made with `kit/shot.py`.
  - The lead put the light picture beside the designer's: the same sections, cards, knobs and type.
  - The worker's measures against his pictures at twice the size: parts within about 1 pixel, text widths within half a pixel.
  - Opened from a server that serves only this folder: 397 controls described, none unbound, no problems, no console errors.
  - 131 controls are bound to settings; 21 are marked new.
- What the owner should know
  - Sources: his note, his two pictures, his two pattern images and an older text export of the light board. Of his canvas only the head of one file was read.
  - The 21 new controls, which his design has and the engine does not: Copy to B and Copy to A (tab row and per card), Hide pinned, empty Pinned slots 6 to 8, the envelope's Target switch (Cutoff, Pitch, Pitch 2), Layer LFO 1 under that name with its tile and its Matrix button, Wheel on the layer LFO, Chord on or off, and the page's own look switch.
  - Copied as drawn, though possibly an accident on his board: the faders' blue round handle.
  - The dark look of states his dark board does not show (lid closed, Matrix, menus) is the worker's guess.
  - The page is 978 pixels high; his board is 980.
  - Not tried: Firefox and Safari, and the hover hints against his.
- Decided by the owner before the build (2026-12-13)
  - The layout in both looks, light and dark; his small studies are not rebuilt.
  - His two fonts, Inter and JetBrains Mono, are added to the kit with their licence texts.
  - One page with two look files, not two pages.
- Open decisions for the owner
  - None.
- Decided by the owner after the result (2026-12-13)
  - The title stays the redrawn approximation in Archivo ExtraBold. His is set in TT Racing, a commercial font of TypeType that a public repository may not carry.
  - A prototype's pages may carry small scripts of their own, so that his agent can write the clicks the kit lacks (pick-to-pin and the pin dialog, Revert, Cancel, adding a card from the add menus, a chain chip leading to its card, the route count). The lead reads every page script before it opens a pull request's pages. Done in 9f3d634: the check lists every file with page script; the kit's README and the entry file say what a script may do. The check had in fact never refused a page's own script; only the documents said so.
  - Decided by the lead inside that: a page's script still may not reach the network or run text as code; the check keeps refusing those.

## The simplified layout in the app: what is in, what is not (D560 to D570)

This list is for the designer as much as for the owner: it says what of the design the app has, and what is planned and not built yet.

- In the app with release 0.13.0 (2026-12-13): the look
  - Both colour sets: the design's light look replaces Ice, its dark look replaces Fresh.
  - Inter and JetBrains Mono, the slanted title, the grain texture, the white knob tops, the round fader handles.
  - Buttons, readouts, switches, tags, shadows, keys and menus in the design's style.
  - No control is added and the layout is as before. The wider lettering shifted one thing: the voices reading in the top bar sits 6 pixels further left; a few name buttons are 2 to 8 pixels wider with nothing beside them moving.
  - Where the design's files name no colour (menus, dialogs, the side tabs, some of the dark look's edges, the warning colours), the builder derived one from the design's own greys.
  - Two of the design's colour pairs are below the contrast rules: the idle lane grey on the light lane (1.4 to 1) and the dark look's "off" text on its card (3.3 to 1). Kept as designed; noted in TODO.md item 66.
  - Not taken from the look files yet: the engine pills, the small buttons, the combine fill, the arcs of switched-off cards and the idle opacity.
- In the app with release 0.13.2: the rest of the look, and Chord on or off
  - The small buttons, the tint of the tile between two sources, grey arcs on a switched-off card, the envelope cards' arcs in purple.
  - An On switch in the Chord box.
- In the app with releases 0.14.0, 0.15.0 and 0.16.0 (2026-12-17 and 18): the layout
  - The rows and cards in the design's sizes, with the smaller picture and a Fold button; cards keep the app's two arrows and show as many knobs as fit.
  - The tab row as drawn, with Copy to B (Copy to A on Layer B) as a menu: the whole layer, or one card.
  - The Pinned bar with eight places under the tab row; a place that is not pinned is an empty dotted ring with its number, and a click on it starts pinning. Hide pinned hides the bar.
  - The top bar and the band under it in the design's sizes: the chains of layer A and B as two equal rows, the Always knobs and faders at the design's spacing.
  - The modulation section as a row of tiles with one settings card; Sync, Retrigger and One shot as upright switches; a Matrix button under the card's picture.
  - Layer LFO 1 and Layer LFO 2 under those names.
  - The wider tile between the sources, the envelope cards at the right, the effects rows.
  - The lid stays, with two views: closed 559 high, open 950 with the Pinned bar and 852 without.
- Where the app differs from the board, each a choice that can be changed with a prototype (DECISIONS_LOG.md D566 to D570)
  - Every part the board leaves out is kept: Save, Undo, Redo, the Arp light, Own arp, the other layer's box, the master chain in the strip, the wheels, each voice's LFO 1, and all of the closed lid.
  - The band ends at 184, not 185: at 185 the parts under it fall between pixels at 125 to 175 % scaling.
  - Content edges at 16 and 1264 (the board: 20 and 1260); lane corners 8 (10); gaps on whole pixels.
  - The scope keeps its box of 200 by 80 with the note line under it (the board: 180 by 90.5).
  - Chain chips are sized to their words, in two lines.
  - Voices and CPU are two readings; "Filter env" and "Global Env" keep their names.
  - Hide pinned is the Pinned button with a changing word, not a second button.
  - An empty Pinned place has no plus glyph on the open lid; on the closed lid it has one, with the word Free.
- Not built from the board
  - The envelope's Target switch (Cutoff, Pitch, Pitch 2) and Wheel on Layer LFO 1: the engine has to learn them first; they wait with the sound work.
  - EG int on the EG card, the amount bar on a modulator's card, the cross on a pinned place.
- Not drawn by the designer yet, so only restyled until he draws them
  - The closed lid, the Matrix, and the menus in the dark look.
  - A place for the kept parts named above.
- The Matrix tab and the closed lid (corrected 2026-12-18: an earlier line here said the designer had not drawn them)
  - The prototype `prototypes/2026-12-13-simplified-layout/` shows both, from his draft's export: `?tab=matrix` and `?lid=closed`. His two boards do not show them, and their dark look is the lead's guess.
  - The app builds them from that page next (0.18.0), after the finishing pass (0.16.1) and the screens around the panel (0.17.0), D571.
  - Kept from the app, since his draft has no place for them: the Matrix's Grid view beside his list, its sections for each layer and the effects, the fixed routes and a route's box.
- Asked of the designer (2026-12-18)
  - A look at these two states in the dark look, and a prototype where he wants them otherwise.
  - The menus in the dark look.
  - `kit/panel.html` shows the app as it is (`?lid=closed`, `?tab=matrix`, `?look=fresh`).
- The kit follows the app: `kit/panel.html` shows the panel of 0.16.0 (lid open with Pinned shown or hidden, the Matrix, lid closed, both looks), and the facts are those of 0.16.0.
  - Known differences of that page from the app: the Always knobs sit 3 pixels off, the cards' two arrows are narrower and lower, and the closed strip's free places lack the word Free.
- The owner's decisions behind this are in DECISIONS_LOG.md, D566: two fixed views and not one view with on/off buttons; all left-out parts kept; empty Pinned places stay empty; the app's arrows plus Fold.
- Nothing of the planned parts has a date; the owner names each release's list.

## The newest board, "Consolidate master stuff": going into the app with 0.25.0 (D604, 2026-12-19)

This section is newer than the one above and wins where they differ.

- What it is measured against: the board's export of 19 December 2026 and the owner's own screenshots of that day. The board changes; a later export is not covered here.
- The owner named the light page as the target for widgets, colours, lines and shadows, and the dark first version as the source of the dark look's colours and shading only.
- In the app since the section above was written, up to 0.24.0
  - The EG card with EG int and the Target switch (Cutoff, Pitch, Pitch 2, and a fourth stop, Cutoff + Pitch 2), the amount bar on a modulator's card, Wheel on a layer LFO, the Matrix section under the list.
  - The fader's handle as the designer's block, in place of the round one. The round blue handle in the kit's light look file was a copying mistake of the first rebuild, never his design.
  - The knobs, the fonts and most colours match the newest page value for value.
- Being built for 0.25.0, the whole page in both looks
  - The short top bar: logo, tempo, undo, redo; voices and CPU, Panic, a gear.
  - The top card: the chain with one-line chips, chevrons and the FM bridge; the scope with its padlock; the four faders with lettered caps, groove, fill and meter windows; the six sliders under them.
  - The bar: Layer A and B joined, Matrix, Copy to B; the sound's name with its arrows, Save and Revert; the eye with Controls, Play, Editor and Keys.
  - The pinned row without its side tab, with the cross on each place.
  - Every colour, shadow and font size that still differed.
- The view switch is four separate on/off buttons, as the page shows three on at once. It replaces Hide pinned, Close the lid and Hide the keys. The closed lid's own screen goes.
- Decided by the owner where the page leaves a part of the app out (pick lists, 2026-12-19)
  - The Arp button with its lamp stays, in the top bar right of redo. The page has Arp only inside Play.
  - The pitch and mod wheels stay left of the keys. The page has none.
  - The master effects stay in the chain, after a bracket that joins both layers. The page's chain shows the layers only.
  - Between two sources that are simply mixed the chain shows a plus sign; the page draws a chevron there. A linked pair has the page's pink flag, and the chevrons start after the last source (D605).
  - A click on that link in the chain, flag or plus, leads to its block between the two source cards (D605).
- Kept without a question, from the page's own code or earlier decisions
  - Play shows Arp, Chord and Voices with everything the closed lid had (Latch, New patterns, the pattern screen, Ratchet, the key display, Accent, Threshold, Slide, the layer choice, Own arp).
  - The sound list opens from the sound's name, with search, rooms and kinds. The room line and the other layer's line leave the main screen.
  - The macro handles on pinned macros and full cards for the master effects.
  - The Matrix's Grid view, its sections and its fixed rows.
  - The title is the designer's own picture of it from 0.25.0 on (D606, the owner: the designer holds a paid licence for the font). Only the picture is in the repository, not the font file. It replaces the redrawn approximation.
- Not drawn by the designer, so built in the page's style from its code; a prototype can change each
  - The Play lanes.
  - The dark look of everything that is new on the light page.
  - The chain with more chips than the page shows. The engine allows 13 a row and six master effects; of the 220 factory sounds, 136 have at most 5 chips in their longer row and 201 have no master effect.
- The kit: `kit/panel.html` matches 0.25.0 as released (v0.25.0, 22d2c105), lined up on 2026-12-19 against the app's own pictures of the final build; the facts are those of 0.25.0.
  - In the kit: the Arp button with its lamp, undo and redo joined, the chain with chevrons, a plus and the link flag, the master effects in the chain, the scope's padlock, the lettered faders, the six sliders, the bar's sunken plates, the pinned row, the Play lanes, and the view switch as four states (`controls`, `play`, `editor`, `keys`) reachable by the page's address. The kit's README says how each is written.
  - The last pass set the kit to his values where it had drifted: the band #0d1114 beside the face and under the keys, the lanes 8 apart in both directions, the bar's plates 8 apart inside, Layer A and B 1 apart, the two linked sources 371 wide, the chain's chips at most 131 with links of 14 below 70, the Play lanes 10 apart.
  - Within 1 pixel of the app from the top card to the lanes, both looks; the fullest chain is the app's to the pixel. Its check: no problems, no notes, nothing unbound, in every state of the page.
  - Still different from the app by a few pixels, each the app's or his and not the kit's: the page is 994 high to the app's 996 (his keys add 62, the app's 68); the view buttons sit 3 further right (the app rounds each word's width up); the Balance and Brightness sliders' values are 6 wider in the app (his 36 and 30); the app draws a light line under the top bar that his page has not; with the keys off the hint band is 34 high to the app's 30.
- Three differences of the app from his page, kept on purpose in 0.25.0 (D617)
  - The keys: settled in 0.25.1 (D618, D619). The app has his 24-wide white keys, 48 of them from C1 to A7, and the kit draws the same; the app and the kit's page are both 994 high at the opening view.
  - Also set to his page in 0.25.1: the sliders' value fields, no line under the top bar, the hint band 34 high with the keys off, the view switch at his places in whole pixels, the bar 10 under the top card.
  - Left from the keys, small: the key bed's corner is 4 where his is 6, the white keys keep a 2 px rounding, and the black keys sit where a piano has them, not centred as he draws them.
  - Open for the owner: the Fresh look's fader caps; the app's are dark with white letters.
  - Open for the owner: the Matrix tab; the app opens it on its grid.
- A note for the designer's agent (2026-12-19)
  - 0.25.0 builds his newest page, "Consolidate master stuff", with the owner's picks of D604: the Arp button in the top bar, the wheels left of the keys, the master effects in the chain after a bracket.
  - Also D605, the "+" between two simply mixed sources and a link's click leading to its block, and D606, his title picture in the top bar.
  - Kept that he did not draw: Play's lanes with everything the old closed lid had; the macro handle; the master effects' cards; the Matrix's Grid and its fixed rows; the sound list as a popup under the sound's name, with Browse… for the full browser.
  - A prototype may redraw any of these; the owner decides.
  - The kit's panel page shows this layout as 0.25.0 has it (see the kit's line above).

## Pull request 3: the designer's corrections and changes of 20 December 2026 (2026-12-21)

- From the designer's cloud agent, through the Claude GitHub App on the owner's account (D631): the first pull request to come that way.
- Content: one new folder, `prototypes/2026-12-20-designer-notes/`, with his note `designer-notes-2026-12-20.txt` (13 numbered items), a page (`index.html`, `look.js`, `page.js`, drawn with the kit) and nine screenshots.
- Check: "prototype check" green on GitHub. One folder added, nothing else changed. The page's two scripts read by the lead: no network calls, nothing kept, no text run as code; `look.js` only sets the Mods colour on the kit's light look.
- Handled: merged by the lead as 61dc5c94 on 2026-12-21.
- Evidence
  - The screenshots: `1-editor-as-it-opens.png`, `2-play-all-off.png`, `3-play-arp-euclid-chord-learning.png`, `4-play-euclid-off-builtin-chord.png`, `5-folded-cards-mods-hidden-scope-locked.png`, `6-mods-velocity-selected.png`, `7-play-and-editor-together.png`, `8-knob-rings-close-up-4x.png`, `9-matrix-tab.png`.
  - The page was made against the facts of 0.28.0; the note was written from 0.27.0. Nothing between the two touches its items.
  - Light look only; the page takes the dark look off.
- Asked by the designer on 21 December, not in the note
  - Voices as one row for now: the A | B choice, then its seven knobs.
  - The Play lanes' cards start 6 after the name tag (the app: 2).
  - The Mods section in #ffcc00 instead of the light blue, the Matrix tab following.
  - Knob rings without the faint dark line along the coloured arc.
- What the pull request leaves open
  - Items 3 and 4 are not drawn.
  - Item 2's live trace is not shown; the page pins the module with fixed traces.
  - Item 5's Undo and item 8's chord playing are not shown.
  - Item 6 is engine work.
  - Item 12's question for the owner: saved sounds that use Ratchet chance or Accent amount.
  - Every tag that has a short name came out shortened in the pinned row, so item 5's rule reads as "always short".
  - Arp and Chord leave 55 px on the page; the note says 49.
- What the app does today, in short (the code read on 2026-12-21)
  - Corrections of parts built otherwise than his design: the padlock freezes the picture (item 2; the app took his own page's words for it), the pinned knob's number inverts (3), the knob's × (4, not yet found in the code), the pinned slot's × sits bottom right and macros have none (5), the knob's dark track shows under the arc.
  - Panel changes with no earlier decision against them: the lane tags (9), the Mods eye button (11; today the card folds to a line), the Play layout (13; all three lanes sit on one row today), Voices in one row, the cards' inset, the Mods colour.
  - Called corrections in the note, but the owner's picks in the app: the pattern screen and the chord's key display (D604, "Keep all, in his style") and the folded card's 58 strip (D545).
  - Engine work: the thirteen divisions (6; six today), Offset (7; Rotation runs 0 to 15 today), three custom chords (8; one learned chord of five notes today, fourteen choices becoming sixteen), and the new arp (12), which ends Own arp (D380, D194).
  - Factory sounds touched by item 12, of 219: Ratchet and its chance in 4 (Dulcimer Rain, Tremolo Garden, Rolling Tines, Ratchet Run), Accent in 1 (Ratchet Run), Own arp in 4 (Dulcimer Rain, Tremolo Garden, Mallet Clocks, Sea Pad), Euclidean in 2 (Mallet Clocks, Euclid Pulse), New patterns, Latch and Rotation in none.
- Open decisions for the owner
  - Which items go into the app, and how they are grouped: corrections and panel changes first and the new arp as a later sound release, corrections only, or all at once.
  - Item 12: what happens to saved sounds that use Ratchet or Accent: kept playing off the panel, reset and the four factory sounds redone, or kept behind the Arp card's arrow.
  - Item 12: one arp for the sound in place of Own arp (D380, D194): with a switch per layer for which layers it plays, as drawn, or Own arp kept.
  - Items 6 and 7: how the new divisions and Offset meet saved sounds and host automation: added at the end with the panel in his order, a new parameter in his order, or reordered in place.
  - Items 1 and 8: the pattern screen and the chord's key display taken out, undoing part of D604, or the screen kept.
  - Item 10: his folded card with its picture and "Open ›", undoing D545, or the 58 strip kept.
  - The Mods colour: #ffcc00 on the tag and the Matrix tab only, on the LFOs too, or a question to the designer first, since Step seq's tiles in the same section are #ffd166.
  - Item 5: short names on every pinned tag that has one, or only where the full name comes too close to the ×.
- The owner's answers (2026-12-21, D633), each from a pick list with the thing in the Browser pane
  - Everything in one release: 0.29.0 holds the whole note.
  - Item 10: his folded card.
  - Items 1 and 8: the pattern screen and the chord's keyboard are taken out and their code is kept. The designer is not asked to draw a place for them; the owner parked a possible later view for a player who wants to see chords and the arp.
  - The Mods colour: all of Mods is #ffcc00, as his page shows. The step sequencer gets a colour of its own so it still differs from the LFOs: lime green, about #b6e04a, the lead's pick on the owner's word; the shade is settled against the real panel.
  - Item 5: always the short name where one exists.
  - Item 12: one arp for the sound, with a switch per layer for whether the arp plays that layer. The two switches are not on his page; the lead places them, and the picture goes here when built.
  - Item 12, his question: Ratchet and Accent are removed from the engine too; a sound that used them loads without them, and Dulcimer Rain, Tremolo Garden, Rolling Tines and Ratchet Run are made again.
  - Items 6 and 7: Div and Chord have his order in the DAW's list too, and Offset is a new setting; a saved sound's Rate and Rotation carry over to the same division and offset.
- For the designer to know before he updates to 0.29.0 (the owner, 2026-12-21, D635)
  - His saved sounds are fine: they keep loading and playing.
  - An older DAW project may be in trouble: the DAW's list of CoolSynth's settings changes in 0.29.0, so automation written on CoolSynth in an older project can point at another setting afterwards. It is reconnected by hand on that lane.
  - The kit is adapted to the app again with 0.29.0: everything of his note that is built goes into `kit/` and its facts too (the lane names, the folded card, the eye button, the crosses and short tags, the colours, the new Arp and Chord, the Play layout), so the next prototype starts from what the app really has. 0.29.0 is out since 2026-12-21 (D637) and the kit shows it; the kit's panel page was opened in a browser and draws the new lanes, cards and Play row without errors. Pull main before starting the next prototype, and read this file first.
- Built in 0.29.0 (D634 for the panel part, D636 for the arp, the chords and the Play row)
  - Items 2, 3, 4, 5, 9, 10 and 11, the Mods colour, the step sequencer's lime and the knob rings: see D634.
  - Item 1: the pattern screen is off the panel; its code and tests are kept.
  - Item 6: Div with his thirteen divisions in his order, 1/16 by default.
  - Item 7: Offset, −8 to +8, moving both loops.
  - Item 8: Custom 1 to 3 on the Chord knob, the round Learn button with its lamp and line, dimmed on a built-in chord and with Chord off; the Chord card's keyboard is off the panel, its code kept.
  - Item 12: one arp for the sound with Arp, Hold and Euclid, his knobs in his order, the trigger and note loops on one clock; Ratchet, Accent, New patterns and Own arp gone.
  - Item 13 and the addition of 21 December: Arp and Chord on the first row, Voices as one row under them, the cards 6 after the name tag.
  - Two departures from his page:
    - The note loop starts at 8 steps and 4 triggers, as the trigger loop, so Euclid switched on in a new sound plays one rhythm; his page has 7 and 3 as the defaults (and shows 4 and 1).
    - Each layer's Arp switch is a pill on the Voices card, after A | B, for the layer shown; his page has no place for it. The Voices card is 48 wider for it. The editor's Notes card has the same switch where Own arp was.
  - Three points where his note and his screenshots do not say the same, or the app could not follow; for the designer to answer in his next note:
    - The switches on the Play cards: his note says level with the knobs' middle, his screenshot draws them 8 lower. The app follows the note.
    - Six folded master effects do not fit at his 68 wide: they get 49 each (five get 54), with the picture and Open narrowed.
    - Idle knob names keep the app's dim ink; his screenshot 4 draws them paler.
  - The pictures, beside the test program in `build/CoolSynthMidiLearnTests_artefacts/Debug/`, each in Ice and with `-fresh` in Fresh: `panel-0290-play-arp`, `panel-0290-play-euclid-off`, `panel-0290-play-builtin`, `panel-0290-play-learning`, `panel-0290-play-voices-arp-on`, `panel-0290-play-voices-arp-off`, `panel-0290-play-editor`.

## A UX review of the 0.29.0 panel (2026-12-21)

- The owner had the 0.29.0 panel reviewed from the seat of the intended player: an experienced software and Eurorack synth player who works in Bitwig. The report is `docs/design/ux-review-2026-12-21.md`. Read it before the next prototype and tell the designer it exists and what it says.
- It is a review, not a decision. Nothing from it is built until the owner names it for a release, and where it touches the designer's own choices the designer's answer is wanted, in his next note.
- Built in 0.30.0, out since 2026-12-21, with no change to the panel: a CLAP host such as Bitwig can modulate the settings, and the DAW's names of the settings say what the panel says.
- Findings that would need the designer's drawing if the owner takes them up:
  - The two layers cannot be split or velocity-layered from the panel: layer mode, the split note and the key and velocity ranges have no control. The review's one blocked task.
  - The arp's Euclid steps and a custom chord's notes are shown nowhere since his note took the pattern screen and the chord keys out. The review suggests a row of step dots and a line of text, not the old screen.
  - The Sample card sets Start, End and Loop with knobs over a small waveform, with no markers to drag.
  - On a small laptop screen the whole panel shrinks, text included, and nothing scrolls.
  - Learned MIDI controls have no list.
  - On Ice's pale cards the orange, green, pink and blue value arcs are faint.

## The arp's layers: the designer's report from Bitwig (2026-12-21, D640)

- The designer found the arp silent in a sound of his own: the Arp was on, and both layers' Arp switches, in the Voices rows of the Play view, were off. He asked to take the two switches out.
- The owner's pick: the two switches leave the Voices rows and the Arp row gets one choice, A, B or A+B, beside its On switch. Not built yet; it waits for the owner's release list.
- For the designer to answer in his next note: where in his Arp row the choice sits and how it looks (three small buttons as the A and B buttons of the Voices row, or his own form).
- Until then, in 0.30.0: Play view, row "Voices · Layer A", turn Arp on; click B in that row for layer B.

## Pull request 4: the designer's answers of 21 December 2026 (merged 2026-12-21)

- Merged as 95a90844: one folder, `prototypes/2026-12-21-designer-answers/`, with his note of ten points, a page drawn with the kit (light look only), seven pictures. Checked before the merge: nothing outside the folder, two small scripts that reach no network.
- His answers to the three points of pull request 3:
  - The Play cards' switches sit 8 lower, centred in the card, as on his board. "Level with the knobs' middle" was his agent's sentence, not his.
  - Six folded master effects: his proposal ("maybe") is that Fx and Master fx each take half the row, so six folded cards fit in each at 68. Fx gets 258 narrower; two open four-knob effects no longer fit side by side; a newly added effect opens full width and the others in that section fold.
  - Greyed knobs: the name and the value go pale with the knob.
- New from him:
  - Divider lines in the Arp, Chord, Voices and Mods cards run down to the foot of the values.
  - A folded card shows its short name (Rev, Cho, Phsr, Stut, V Cho); opened, its full name.
  - A click on an open card's picture folds the card.
  - The Chord knob loses "Off": fifteen choices, the switch alone turns the chord on and off.
  - EG Target: three choices, Cutoff (every filter), Pitch (every source), C + P; Pitch 2 and Cut+P2 go; a click anywhere on it goes to the next choice.
  - The on-screen keys one octave lower.
- A fault he reports in 0.29.0: the dot on the Amp EG picture does not follow the envelope on a held note (picture 7, frames from his recording). Not looked at in the code yet.
- Waiting for the owner, as pick lists: the half-and-half effects row; what a saved sound with Pitch 2 or Cut+P2 becomes; the keys' octave against the keys' own octave buttons. The rest is his drawing and is built as drawn when the owner names it for a release.
- His agent's remarks on the kit, for the lead to repair: `kit/panel.html` reports 7 problems (four VA cards' `values=` use names the 0.29.0 facts no longer have; three Fold buttons have no part); long knob names overlap on the source, envelope and Mods cards; card names sit to the right in the kit's look where the app starts them right after the button.
- Not answered yet by him: where the arp's A, B, A+B choice sits (D640, the section above), asked after his pull request was made.

## After 0.31.0: one layer or two, and the empty room (research, 2026-12-21)

- From the owner's and the designer's talk of 21 December: most sounds use one layer (199 of the 219 factory sounds), so layer B's row, tab, fader and Balance are mostly dead room; with two layers it is unclear which one the cards belong to; cards keep room they do not fill (Voices, the envelopes' sixteen knobs where four are used).
- The research, with four ways the panel could go and what each costs: `docs/design/layout-one-or-two-layers-2026-12-21.md`. It is a proposal for the owner and the designer to choose from, not a decision; nothing is built. Its sources are manuals and reviews, no screens seen.
- The owner's direction so far (D643, D644), a starting point and not a specification: layer B on demand, with one layer the strip shows A alone at full height; one layer's cards at a time, no colour per layer, no side-by-side columns; the rows stay as chains, each card as wide as its few main knobs need, the end of a row calm empty room; all navigation (layers, Matrix, the views) in one lit row at the top; a card that needs everything opens large over the rows and nothing else shifts. He looked at Serum 2, Phase Plant and Bitwig's devices for this. One drawing of the whole panel in this direction is being made in `docs/design/mockups/direction-2026-12-21/`; the designer's own drawing decides.
- For the designer and his agent (29 December): the way of handing in changed. A sketch for anything new in layout, a mock-up for a change of look, each its own pull request adding one folder `prototypes/<yyyy-mm-dd>-<short-name>/` with mock.css laid over the real page (`?mock=<folder>`), no canvas, board export, zip or font. The pull request's check leaves pictures of the page with your folder as its artifact. Read `docs/design/prototyping/README.md` again from the top; `prototypes/2026-12-29-example/` is the folder to copy.
- For the designer and his agent (28 December): the knob's cap is now part of the knob's own SVG in `kit/kit.js` (Knob.render), drawn from the look's capFill and capShadow, the ring between its outer shadow and its face; the stepped rim you reported came from the ring's CSS mask in the app's designer.css, which is gone.
- For the designer and his agent: 0.34.0 and 0.35.0 are out since 23 December, and the kit's facts are at 0.35.0. 0.34.0: the layer's own settings in a Layer lane with two layers and as two lines of small knobs under the strip with one; one low row with the sound's name and Init, Save and Revert as dark blocks; a tighter panel; "Amp Env" with the envelope alone. 0.35.0: a four-band EQ dragged on its curve; a big screen with group headings for every card, and one for the sample with markers; the arp's note orders in a menu with pictures and editable notes; pop-up hints with a switch in the hint line; a MIDI learn list; cards dragged into a new order. Pull requests are welcome, drawn on that kit. Open from the owner for a correction: the form of the sound's buttons, and a written line per setting for the pop-up hints.
- For the designer and his agent: 0.33.0 is out since 23 December: the navigation in the title bar, Tremolo, the arp's larger card with step lanes, cut, copy and paste on cards, and editing on the pictures. The kit's drawings are still those of 0.32.0, only its version line reads 0.33.0; the kit is brought up to date with 0.34.0, which is being built. Settled for 0.34.0 by the owner, so a correction need not spend time there (D663 to D670): the layer's own settings leave the Amp card, which becomes "Amp Env" with the envelope alone; with two layers they are a Layer lane at the top of the editor (Output, Range, Voices, Layers), its tag in the picked layer's pale blue; with one layer they are two lines of small knobs in the row under the strip; that row holds the sound's name with its arrows and Init, Save and Revert as two dark blocks at the right; the spacing is tightened so the fullest panel fits a 1080 screen. Your question about Pan and Pitch on an envelope started this.
- For the designer and his agent: 0.32.0 is out since 22 December with the rebuilt panel, and the kit (`kit/panel.html`, the new `kit/strip.js`, the facts) is at 0.32.0. Pull requests are welcome again, drawn on that kit.
- Already settled for 0.33.0 by the owner, so a correction need not spend time there (D652 to D658): the navigation moves from its own row into the title bar, in recessed groups, Layer A | Layer B and Play | Editor as joined pairs without lights; the strip's bar gets the sound's name under the faders with arrows, Init, Save and Revert under it, and six longer sliders with their names centred beneath; the strip's rows get plain letters A and B; the Arp card gets a tall view with lanes for steps, velocity and length. Open for the designer: the form of the sound block's buttons, the full views, the tiles.
- On 22 December the owner chose to build all of it in 0.32.0 (D646), with the view buttons and the picked layer's tint as in D647. The rules it is built from: `docs/design/panel-direction-2026-12-22.md`. The designer corrects after the release by pull request; his drawing decides the final form of the full views, the strip's tiles and the navigation row.
- Also wished for after 0.31.0, in `TODO.md`: the Init sound within reach, copy and paste of a module where the designer looked for it (it exists in the slot's right-click menu and on Ctrl+C, Ctrl+V), a Tremolo effect.

## Built before this file existed (D557, D558)

- From the lead and its workers, pushed to `main` without a pull request: the facts (bbe273e), the kit and the template (ece5972), the entry file, the hand-over note and the check (2a69d50), the kit as a release download and the doc lines (e308e01).
- Evidence: the check refused 57 bad test folders and passed a filled-in template; the kit's panel page was looked at in both lid states. Not run on GitHub yet: the check on a pull request, and the zip step of a release.
- Open decisions for the owner
  - None.
- Decided
  - The designer's agent clones the repository and works in it; no zip of the kit (the owner, 2026-12-13). Done in e0aa25e: the zip steps are out of `release.yml`; the entry file says clone, build, push a branch, open the pull request.
  - The guard on version tags stays: only the owner's account creates, moves or deletes tags that start with v (the owner, 2026-12-13).
  - A pull request needs neither a filled-in HANDOVER.md nor pictures made by hand (the owner, 2026-12-13). Done in e0aa25e: both are out of the check, the template and the entry file.
  - Screenshots are built into the kit and made for AI agents. The owner: "Make the prototyping system in such a way that screenshots are very easy and built in" and "actual humans will not click that. This is for AI agents. No clicking." To do: one command that shoots every page, look and state; every state reachable by its address; the same command in the pull request check.
  - A pull request can hold more than a prototype folder; the lead then tells the owner what is in it (the owner, 2026-12-13: "It can hold more information. I just then want to know about it.").
- Decided by the lead, small points
  - Everything lives in `docs/design/prototyping/`; a prototype is one folder `prototypes/<yyyy-mm-dd>-<short-name>/`.
  - The check reads text only; its list of refusals is in README.md under "What a page must not do".
