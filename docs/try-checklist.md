# Trying the app: what to look at

The copy to try is `build\try\CoolSynth-0.12.2.exe`. 0.12.2 has five small fixes; their lines are under "The five fixes (0.12.2)". 0.12.1 fixes two sounds' Matrix; its line is under "The Matrix's master routes (0.12.1)". 0.12.0 takes four picked changes and the cards' new edge from the layout draft; its lines are under "The picked changes (0.12.0)" and "The cards' edge and the x (0.12.0)". 0.11.2 took four small rules from the layout draft; its lines are under "The small rules (0.11.2)". 0.11.1 draws every knob at the layout draft's size with one ring; its lines are under "The one ring (0.11.1)". 0.10.0 brought the new panel with the lid open; its lines are under "The new panel (0.10.0)". 0.10.1 redraws the lid closed: three lanes, Sounds, Arp and Chord, the Macros strip above the keys, and Preferences' Window size; its lines are under "The closed window" and "The window's size (0.10.1)".
Nothing in it has been tried by a person. Say what feels wrong; one line each is enough.
Each line says what to do, then what should happen.

## The five fixes (0.12.2)

- Push Volume from 0 dB to about +6 dB, end the app from Task Manager and start it again: Volume still reads about +6 dB.
- Open the Matrix on a sound with an insert effect modulated (OB Strings): it stands under Layer A effects, and Master effects holds only the master effects' modulation.
- Click the Amp EG card, then EG, with a controller plugged in: each gets the ink frame and the knob numbers. Delete and Backspace leave them.
- Clear a card, then turn a learned knob on your controller or play automation in the DAW: the Undo button goes at once.
- Load Juno Pad and pick Copy to layer B, then Double, then an octave: the Matrix lists Swell and Swirl under Master effects once each.

## The Matrix's master routes (0.12.1)

- Load Juno Pad and open the Matrix: under Master effects, Swell to the reverb's Size and Swirl to the chorus's Rate and Depth, each once. Deep Field: Swell to Size once.

## The picked changes (0.12.0)

- Open the lid: a VA card shows Shape, Semitone, Fine and Octave; open all its settings: Level, Pan, Unison and Detune come next.
- With a controller, step through a VA card's pages: the same order. In a DAW with remote pages (CLAP), the same.
- The layer's effects have their own lane under Filters; the master effects sit in a lane of their own under Filter env, at the right.
- Put in five or six master effects: they fold to narrow cards side by side, nothing runs past the right edge.
- The tab row no longer has Mode, Voices, Glide and Bend; Own arp stays.
- Close the lid: a Voices lane between the Arp and Chord lanes with Mode, Voices, Glide and Bend; click A | B: the knobs follow that layer.
- Load a sound with the arp off: the Arp lane is narrow with its Off switch only, the Sounds lane wider. Switch the arp on: six knobs and the pattern screen.
- Click the Arp's bigger arrow at its right edge: the whole Arp opens over the lanes with all fourteen knobs. The smaller arrow, Esc or a click outside closes it.

## The cards' edge and the x (0.12.0)

- At a card's right edge: two small arrows, the bigger above the smaller, no band, no number.
- Click the smaller arrow: the card folds to a narrow strip with its name upright and its on/off dot at the top. Click the strip: it unfolds.
- Click the bigger arrow on a card that hides settings: all its settings open over the lanes. The smaller arrow, Esc or a click outside closes it.
- On a card that shows every setting the bigger arrow is dimmed and does nothing. On Amp EG and EG the smaller arrow is always dimmed.
- Click a lane's name strip: every card in it folds; click again: they all come back. The window does not change height.
- The × on a card's head shows only while the pointer is on the card; the name does not move when it comes and goes.
- Click a card, then press Delete: the card is cleared, the line at the bottom says so with Undo; Ctrl+Z brings it back. Backspace does the same.
- Arm a macro and press Delete: no card is cleared.
- Pin a setting a card hides, then point at its knob in the Pinned strip: the card's bigger arrow is ringed.
- A layout saved with compact cards (before 0.12.0) opens with those cards folded.

## The small rules (0.11.2)

- Open the lid in Ice: the Ladder reads Res under its knob; point at it: the hint line says Resonance. Open VA 1 with its side tab: it reads Oct.
- Pin Resonance to a free knob: the Pinned strip reads Res; your DAW's lane still says Resonance.
- The third fader reads FX send; turn it down with a master Reverb on: less of the sound goes into the reverb, the dry sound stays.
- The Modulation lane's strip is light blue, Amp env's and Filter env's purple; click an LFO chip: its name over the knobs is a darker blue, its knobs' arcs blue.
- Each lane's name strip sits flush on the lane's left edge, its left corners round, no gap to the lane.
- Switch off both sources: the Sources strip turns grey with white words; switch one back on: its colour returns. The same with the filters and the layer's effects.
- Switch to Fresh: the same lanes, the words alone in their colours, grey words when nothing is on. Do the grey words read clearly?

## The one ring (0.11.1)

The knobs:
- Open the lid in Ice: the knobs are larger, pale caps with a soft shadow at the lower right, 54 apart; nothing is cut off and no name runs into its neighbour.
- Switch to Fresh in Preferences: dark caps, the pointer light; the cap's edge melts into the card at the lower right.
- Turn a knob: the arc follows the pointer and lies over the cap's shadow (the track lies under it). Does the arc look pasted on?

Modulation on a knob:
- A knob with one modulation shows a dot under it in the source's colour; with several, a dark dot (pale on Fresh). Bypass them all in the Matrix: the dot goes.
- Click the dot: the knob's box opens with every modulation.
- Point at a modulated knob: its ring shows how far the modulations reach. Tab onto it with the keyboard: the same, with a rounded box round the knob.
- Hold a note on a sound with an LFO on Cutoff: a white dot moves on the ring.
- Click a macro: each knob it moves shows the macro's span on its ring. Drag on a span: the amount changes, one Ctrl+Z puts it back. Drag it to 0 and let go: it is removed, with a notice and Undo.
- Drag a chip toward a knob, click a macro's handle to arm it, or click a free "+": the knobs that can take it have their whole ring cut into segments, even at full value (try Spread at 100 %), and only one of these shows at a time. Press Esc after the free "+": its words leave the line at the bottom.
- Click a macro on a knob it moves: the span shows inside the ring, a thin edge of the dark track on both sides.

Pins, the card in hand and the heads:
- Pin Cutoff to a knob: its number sits on the Cutoff's cap in a dark circle, the pointer showing past it toward the value. Point at the Cutoff or at the strip knob: the circle turns white and the strip's place lights.
- With a controller set up, the card in hand has a dark outline inside its edge and small numbered squares at its knobs' top right, clear of the rings. Open it with its side tab: the opened card shows the same squares at the same place.
- A card's on/off dot is now first in its head, above the screen's left edge; click it: the slot goes off and the screen goes pale.
- The card screens are dark glass with rounded corners; the curve stays inside the corners.

## Since 0.10.3 (0.10.4, a local build)

Loading a sound never needs Panic now:
- Hold a chord, or let a long release ring, or hold the pedal, and pick another sound in the list: the old sound stops within a moment, without a click. Let go of the keys: nothing is left.
- The same with the arp running, latched, or held by Hold: the old pattern stops at the load; keys pressed after it play the new sound's arp.
- Try ‹ and ›, Revert, Ctrl+Z after a load, and a host's program change: each ends the old sound the same way.
- A key still held through the load is silent until it is pressed again. Is that what you expect?

The pins and the faders:
- Point at a pinned strip knob: its place lights and the number on the setting's cap turns white (0.11.1: no rings); point at the card's knob: the same. The hint reads "Knob 1 · A · P1 SVF · Cutoff: …" and says right-click once.
- Learn a controller on a pinned knob: its mark keeps its place at the knob's top left, the pin's number on the cap.
- Press or drag on a fader's meter, wheel it, double-click it: the fader moves as on its track.
- In a DAW, reset a pinned knob's lane to its default: the setting goes to its own default, not to its lowest value.

The arp with swing: hold a chord, let go, play again: the first note comes on the key, the lit step is where the screen says.

## The first start

- Start the app: it opens 1280 wide, made smaller to fit the screen.
- The very first start on a computer (or with `%APPDATA%\CoolSynth\plugin.options` moved away, which forgets the app's other choices too until it is put back): Quill Tines plays, and the hint line and layer B's empty line in the chain say where to play. Play one note: both lines go, and they stay gone at the next start. Was the line seen at all?
- If this computer never saved an audio setup, Prefs > AUDIO AND MIDI SETTINGS… shows "Windows Audio (Low Latency Mode)" at 128 samples, else "Windows Audio (Exclusive Mode)", else "Windows Audio".
- Drag the corner: the window keeps its shape.

## The closed window

The top bar:
- ‹ and ›: the sound before or after in its room; at the room's ends nothing happens.
- Turn any knob: the name reads "(edited)" and REVERT shows; its hint names what it brings back, "Revert: back to <sound> as loaded". Click REVERT: the sound as it was loaded, without a question, and REVERT goes.
- ARP: its lamp lights and held notes arpeggiate; a second click stops it.
- TAP, with ARP on: tap along to a song four times; the tempo follows and the arp with it. Drag the tempo, wheel it, double-click it (120.0), type one after Enter. Load another sound: the tempo stays. Quit and start again: it is still there.
- SAVE and Ctrl+S: both open Save sound.
- Play some notes: the voice count moves. PANIC: everything stops at once, tails too.
- Click the CPU reading: Preferences opens, two columns, CoolSynth's version in its head.

The chain and the scope:
- Each layer's chips read in order, as "VA › Ladder › Amp", a filter's mode or a VA's wave on a second line; the master effects follow the bracket.
- Click a chip: the scope shows that stage, and the lid opens on its card. On a source or filter it is one voice, the newest; on an effect, all voices. Hold a note: does the picture stand still?
- Play a chord: each chip's bar moves. Turn a filter's drive up: does its bar turn amber with the notch? Point at the chip: do the hint's words say what bends?
- Click "→ Out": the scope shows the main output.
- With the lid open, switch a card's power dot off: watch its chip in the chain. Is it clear the slot is off?

Always, the faders and the Macros strip:
- Look along the rows: labels, plates and names should share their lines.
- Drag the Layer A, Layer B, Effects and Volume faders, wheel them, double-click to reset. Volume goes up to +12.0 dB; its meter moves with the sound, and a clip stays red about 1.5 s with "Clip". Each of the four faders has its meter: push a layer past 0 dB and its small triangle fills amber, nothing red.
- Put a Compressor in the effects and play: a dot rides its curve. Is the dot easy to follow?
- Arp on, hold a chord: the pattern screen shows your notes and lights the step playing. Does it keep up?
- Lid closed, the Macros strip sits above the hint line; the Macros button hides it and the window gets shorter, and it stays hidden at the next start. Lid open, Macros ▾ opens it under the tab row. A macro the sound does not use reads "Free", drawn faint. Is "Free" on the names' line?
- Open and close the lid: its button stays in one place. Does the eye find it again at once?
- GLIDE is the glide of the layer in view: open layer B's tab and GLIDE is layer B's at once. Is that what you expect?
- Right-click a macro, Rename…, type a name: the knob takes it, Ctrl+Z gives the old one back; an empty name the plain one.
- Pins (0.10.3): right-click Cutoff > Pin to knob › 1. Knob 1 reads Cutoff with "A · Ladder" under it and Cutoff's knob wears a small 1. Turn either: the other follows. Is the tag's colour clear against the strip?
- Right-click the Pinned strip's knob 1 > Unpin Cutoff: the hint line says what went, with an Undo button; does the button bring it back? Clear a card with its ×: the same, and is the button gone after about 8 seconds or the next click? Click a free "+": does the hint line say how to pin?
- In a DAW, record the knob 1 lane, play it back: Cutoff follows, and nothing else gets written.

The sound list:
- By room, By kind, the search field (Ctrl+F). Type a word: a × at the field's right clears it. Type nonsense: "No sounds found" under ‹ Back.
- Inside a large room: a thin mark at the list's right shows where the five rows in view are. Is it enough to tell there is more?
- Search "pad": each sound's room pill comes first, then the pills of what makes it.
- Put a sound in layer B (right-click a sound, `Load into layer B`), then click another sound: the whole sound changes, layer B too.
- Move through a room with the arrows: each sound loads whole as the cursor lands on it. The wheel only scrolls: nothing loads.
- With two sounds in the layers, the line under the top bar names both rooms, as "A MAIN STAGE · B CONSERVATORY".
- Double-click a room: it opens, and nothing loads under the pointer.
- Edit a sound, then click its own row: nothing happens, the edit stays. The loaded row is lit and shows A, B or AB at its left; the other rows have no lens any more.
- Edit a sound, then load another: the top row reads "Undo: back to <the sound> (edited)"; a click brings the edit back.
- Turn a knob on layer B with tab A open, then Ctrl+Z or the curved arrow at the top right: the hint line reads "Undo: B · … (in layer B)". With nothing left the arrow is dim.
- Hold a knob and press Ctrl+Z: "Let go of the mouse first"; let go, Ctrl+Z: the whole drag back in one step.
- Right-click a sound: a menu headed by its name, `Load into layer A`, `Load into layer B`, `Rename…`, `Delete…`, `Show in folder`, `Back`.
  - On a factory sound, Rename, Delete and Show in folder are dim; on an A+B sound, the two Load rows.
  - On one of your own: Rename and Delete each open a small box; a deleted sound goes to the Recycle Bin. Show in folder opens Explorer on it (no test clicks this one).
- Right-click the list away from a sound: back one level.

The Arp and Chord lanes:
- On, Latch and New patterns at the Arp's head, all fourteen knobs in two rows of seven; no 10 more any more.
- Turn Pattern to Random Walk: the knob says "Rnd walk", the hint line "Random Walk".
- The pattern screen: turn Pattern, Octaves, Gate, Swing, Ratchet, Acc every and Rhythm and watch the bars follow. Does the drawing tell you what you will hear? It does not follow the step playing yet.
- Octaves 3 and Rhythm Euclidean: a mark such as "1/9" at the screen's top right; click the screen to turn the page.
- Latch on, hold one key and press others: each key pressed adds a step.
- Chord: turn it through Major, Minor 9 and Minor 11; the small keyboard lights the chord on C, a dot on the root. Off lights none.
- Learn, then play a chord: Chord reads "Learned", Learn goes off and the keyboard shows what you played, on C.
- Strum fully left: "-200 ms", without a decimal.
- Open the lid, switch OWN ARP on in layer A's tab row, close the lid: the Arp lane reads "Arp · Layer A" and its head says whose arp it is.

The keys:
- Play with the mouse: held keys are orange.
- Drag PITCH (it springs back) and MOD (it stays).
- Prefs > KEYBOARD SIZE 25: an orange line marks 25 keys over the on-screen ones.
- ▾ HIDE THE KEYS folds them and the window gets shorter; ▸ SHOW THE KEYS brings them back.
- Open the lid, set layer B's tab to Split (the room line says Split), close the lid: lines lettered A and B under the keys, the split at C4. Are they easy to see on Fresh and on Ice?

## The window's size (0.10.1)

- Prefs > Window size: 75, 100, 125, 150, 200, the size in use lit. Click 125: the window grows at once. Quit and start again: it opens at 125.
- Drag the corner: none of the five is lit any more.
- On a 1920 by 1080 screen at 125 % Windows scaling: the closed window at 100 % fits, with its foot above the taskbar. Open the lid: the window is made smaller to fit. Close it: back to 100 %. Prefs says "Too large here: 150, 200. The open lid is fitted."
- The same at 100 % Windows scaling: the open lid fits at 100 %; Prefs names only 200.

## The browser and Save sound

- Click the sound's name: the browser over the whole window, with SOUNDS, MY SOUNDS and SAMPLES.
  - Its head names both layers after the search, as "A  REESE · MAIN STAGE" over "B  EMPTY". Edit layer B: (EDITED) on B's line only.
  - Pick in the ROOM, KIND and MADE WITH columns, type in the search: the table follows.
  - LOAD INTO reads WHOLE: a click replaces both layers. Pick B, click a sound: only layer B changes. Close and open the browser: WHOLE again.
  - A click loads a sound; a double-click loads it and closes the browser; Up and Down load the row above or below; the wheel only scrolls.
  - Edit the sound, then click its own row: nothing happens, the edit stays.
  - The loaded rows show A, B or AB where the other rows have a lens.
- The play button auditions:
  - Click a row's play button: a short phrase of that sound. The head, the foot, the top bar's name and the A or B marks stay on your sound.
  - Move the pointer away, play a few keys: you hear the auditioned sound, it goes on.
  - Click the same play button again, or press Escape: your sound is back, the browser stays open. A second Escape closes it.
  - Audition one, then click its row: it loads.
- With LOAD INTO on A, load Supersaw: the line above the foot says "Supersaw uses both layers: A and B replaced."
- A sound whose instrument you did not install: its name is grey, and its hint says which instrument.
- Lock a setting, open the browser: "LOCKED: <setting>" at the foot, left of UNDO and CLEAR.
- SAMPLES from the sound's name: the head says which slot a click fills, as "FOR A · G2 (EMPTY)", with INTO A and B and no WHOLE.
- Load a sound with a library instrument: "Loading <instrument>…" on the browser's line and under the top bar's name until it plays.
- Stars, the menu, closing:
  - Click a star: the rating. Click the same star again: no rating.
  - Right-click a row: the sound list's menu without Back.
  - Escape, CLOSE or a click on the dimmed panel closes it.
- Prefs > SAVE SOUND…: a name and a KIND, then SAVE or Enter.
  - The sound shows in MY SOUNDS, in the browser and as a room in the list.
  - Save again under the same name: "NAME ALREADY IN USE", then SAVE asks Replace "<name>"?

## The screens (0.9.7)

- Play a note on a sound whose filter an envelope or LFO moves: the filter's screen keeps its curve and adds a thin one that moves. Is the thin one seen, and is it clear which is which?
- The same on a source whose Shape or Position is modulated: its wave moves while the note sounds and settles back after.
- Set an envelope to Loop, then One Shot: the chip and the modulator row show the repeat, then a dashed sustain.
- Give an LFO a Delay and a Fade In, then One Shot: the picture shows the wait, the growing cycles, then one cycle held to a stop.
- Drive the output into the red with one short hit: Volume's meter stays red about 1.5 s. Stop the DAW mid-note: the meter falls and the scope goes flat.
- Turn a layer's Level all the way down, its chip chosen: the scope goes flat.
- In Ice, look at an envelope and an LFO on the modulator row's dark screen: are they easy enough to see?

## The lid and its cards

- Open the lid ▾: the window grows downward; in the app it moves up when it would pass the screen's bottom.
- Ctrl+Tab and Ctrl+Shift+Tab: the next or previous tab, LAYER A, LAYER B, MATRIX. The window keeps its height.
- Right-click a layer's tab: `Copy to layer B`, `Swap A and B`, `Double`, `Other layer: octave down`, `Other layer: octave up`, `Solo`, `Clear`, `Copy layer`, `Paste into layer A`, `Paste into layer B`.
  - Solo: the tab gets a SOLO tag and the other a MUTED tag.
  - The Paste rows are dim until `Copy layer`. Copy layer A, Paste into layer B: layer B plays as A did; "Pasted <name> into layer B".
  - Double: the hint line reads "Doubled A onto B: Detune 14.0 ct, Spread 50 %, both levels 3 dB down"; Copy to, Swap and the octaves say what they did too.
- BALANCE, DETUNE and SPREAD: drag each left and right, the wheel, a double-click resets, Ctrl-click types ("A 20" on Balance), right-click for the knob's menu with MIDI learn and Lock. Do the bars read as settings to turn?
- MODE, VOICES, GLIDE, BEND and OWN ARP after Spread: they follow the tab, A or B. A click on MODE opens its list; in Kit, Glide goes pale. Is the Layer B box still readable at its new width?
- A card: turn its knobs, double-click one anywhere: it resets; Ctrl-click a knob to type a value, click a knob's name for its box.
  - Type "abc" and Enter: the hint line says `"abc" is not a value` and the box stays open; Escape keeps the old value.
  - The power dot: the slot goes silent with no click, and starts fresh when switched on. The Amp EG and EG cards have none. Off, are its pale knobs and screen clear enough?
  - The arrow makes the card compact: the bars have an orange fill. Look at a Modal or VA blend and at Chip's and FM4's bars: do the short forms read ("Mtl>Glss 85%", "Tri+Saw+Pls")?
  - The side tab at a card's right opens it: all its settings in rows, raised, inside its lane. Its tab, Escape or a click outside closes it. Modulate a hidden setting: a dot shows on the side tab; is it seen?
  - The Amp EG card beside Sources and the EG card beside Filters: open each; Amp EG grows left. Is "Env 1 · 1 destination" right after the name?
  - Turn Loop on in the opened Amp EG: a thin line on its small screen; One Shot: the sustain dashed.
  - Two VAs: between them the combine block. Click its word: Sync, Ring, FM, AM; the chain shows the word in place of "+". Its dot turns it off and back to the same mode. Change VA 2 to Noise while on Sync: the word and Amount go pale and the hint offers Ring.
  - The Env knob second on the first filter's card: turn it and watch the Matrix's fixed Env 2 row follow. Change that filter to Crusher: Env reads 0 %.
  - The Layer B box in the tab row reads "Layer B" and "Edit", nothing cut.
  - VA 2 on FM, Amount at 0: the chain reads "+" and the word goes pale; Amount up, "FM" comes back. Sync after a Noise: pale too.
  - Two Ladders: the hint line, the knob's box and the Matrix say "Ladder 1" and "Ladder 2", never "P1". A Drive shaper reads Saturator, a Drive effect Distortion; old sounds with Drive still load.
  - Click a free "+" in the Pinned strip: the lid opens, its place lights and settings get dashed rings. Click Cutoff: pinned. Again, then Esc: nothing pinned. Drag a free "+" onto a knob: pinned on release.
  - Pin a setting a card hides, close the lid and point at its knob: its chip in the chain is ringed; on the other layer's tab, the tab; the card's side tab wears the knob's number.
  - Push Volume or the MiniLab's fader 4 past 0 dB: knob 8 reads the same +dB as the fader. Switch Fresh and Ice with a sound open: the cards change colour at once. Restart: the Modulation lane starts on a source in use, never an unused Env 3.
  - Open a card, a knob's box, the Matrix's box and a menu: each has a soft shadow, no bands. Point at a free "+": its place lights.
- With a MiniLab, the browse knob on the lid: after EG it stops on Voices; the screen reads "A · Voices" and knob 1 turns Mode.
  - The type's name: the list of types, Off last.
- The effects lane: fill it with effects and watch the cards lose knobs from the right, then the one touched longest ago turn very narrow; right-click a card's head > Keep this size and it holds. Load a sound: every card whole again.
  - With automation moving an effect, rest the pointer on the lane: nothing moves until it leaves.
- The modulation lane: click a chip, its settings show in the panel under it.
  - Fold that panel and click a chip: the panel unfolds with its settings.
- The Matrix: it opens on GRID; drag a knob, click it for its box (Scaled by, Curve, Bypass, Remove), click a socket (the hint line says how to add), double-click it: a modulation at +25 %, open ▸ 6 FIXED. Arrows move cell to cell, Enter takes a knob, Escape lets go. In LIST, drag an amount and open a row's source menu.

## Drag to modulate

- Drag LFO 1 from the strip toward the cards: every knob that can take it lights with a full ring in LFO 1's colour, a compact bar its edge. No effect lights: a voice's LFO never reaches one.
  - Drag GLOBAL LFO 1: the effects light too, a very narrow effect card by its outline. Drag Step Seq over a very narrow Delay: the knobs that can take it light with a ring each, Mode does not.
  - Over a knob the hint line says what a drop does, or why not, as "LFO 1 can't modulate <name>."
  - Drop on a knob: the hint line reads "Modulation added: LFO 1 → <the knob>: +25 %" and the knob's box opens beside the knob.
  - Drop on nothing: "No modulation added." Escape during a drag cancels it.
  - A knob LFO 1 already moves does not light; a drop on it opens its box. Would you drop on it to reach its box?
- Drag a macro by the small square before its name (the handle, a four-way arrow) onto a knob: the same, with the macro's colour. Its name drags too. With the lid closed, does a drag from the handle open the lid?
- Click a macro's knob or name: are the knobs it moves outlined and its place marked, and does the hint line say what it moves? A click elsewhere or Escape lets it go.
- Click a macro's handle: is it armed, with dashed rings on the knobs it can move? Drag up and down on a few of them: does each get its amount without turning, and is each drag one Undo? Switch to layer B and back, open a side tab: still armed? Escape ends it.
- Right-click a macro on Juno Pad > Clear: is the place Free with its "+", and does the hint line count the modulations removed? Does Undo bring it all back?
- Drop on the Amp's LEVEL: the knob stays where it is and the loudness moves.
- The Always knobs, the macros' own knobs, BALANCE, DETUNE and SPREAD take no drop.
- Does a drag stutter or lag?

A modulated knob:
- A ring outside its band for each of its two largest modulations; with more, "+N" after its name. Point at "+N": the list; click it: the box.
- Play a note: an arc and a dot show the value in use. Look at a very narrow card's small knob too.
- Drag a ring up or down: its amount, about 180 pixels from 0 to 100 %; Shift for finer; a double-click removes it, Shift with a double-click sets 0. One Ctrl+Z undoes the whole drag. Press the rim where no ring is drawn: the knob turns.
- Hover the LFO 1 chip, a macro's name or the modulator row: the knobs it moves are outlined in its colour.
  - Near the knob, does a press turn the knob when you meant the ring, or the other way?
  - A fixed connection's ring does not move.
- The box: drag an amount bar, × removes a row, SHOW IN THE MATRIX › opens the Matrix on it, RESET VALUE puts the setting back and keeps the rings, REMOVE ALL (two or more rows) takes them all off. Escape closes it.
- Drop a source on a knob near its top: it comes in at -25 %.

## The right-click menus

On a knob:
- Right-click a card's knob: its head is the place, as `A · P2 Ladder · Cutoff`; then `Reset` (`Double-click` at its right), `Enter value…` (`Ctrl-click` at its right), `Modulate with ›`, `MIDI learn`, `Remove MIDI mapping`, `MIDI controller setup…`, `Lock through sound changes`.
  - Modulate with ›: pick LFO 2; it is added at +25 % and the box opens on it. Open the menu again: LFO 2 is ticked, and picking it opens the box.
  - A modulated knob's menu lists `Remove LFO 2 +25 %` and so on, and `Remove all modulation` with two or more; each one Ctrl+Z.
  - A macro, an Always knob, the Arp box's knobs and BALANCE, DETUNE and SPREAD have the same menu without Modulate with.
  - In a DAW a `Host ›` row holds the DAW's own items.

Lock:
- Lock through sound changes on a filter's Cutoff: a padlock on its cap, its value still read under it, the hint line adds "locked", and the notice ends ": locked, it keeps its value when a sound loads".
- Load another sound into that layer, with the same filter type in that slot: Cutoff keeps its value. With another type there, the lock does not hold: no padlock, and the knob's hint says "locked on Ladder".
- The row now reads `Unlock`.
- Save the project in a DAW, close it, open it: the padlock is still there. Prefs > RESET SOUND… clears every lock.

On a card's head:
- Right-click a filled card's head: `Change type ›`, `Copy` (Ctrl+C), `Copy with modulation`, `Paste` (Ctrl+V), `Swap with ›`, `Reset`, `Clear`. The Amp EG and EG cards have none.
  - Copy a filter, right-click another filter slot, Paste: "Pasted A · P2 Ladder into B · P1". On a source card the Paste row is dim.
  - Copy with modulation, then Paste: the modulations come along; the notice says how many, and how many were left out when the layer had no free row.
  - Swap with ›: the slots of the same kind in both layers, each with what it holds; the modulations follow their slot.
  - Reset: the type's own start. Clear: the slot empty.
  - Ctrl+Z after each: one step back.
- Copy a card in one CoolSynth and paste it into another, on another track or in another DAW.
- Right-click the modulator row's ground: `Copy`, `Paste`, `Reset` of the source it shows.

## Normalize, with a sample of your own

- Put a WAV of your own in `C:\ProgramData\CoolSynth\Library\User`.
- Set G1 to Sample and click the sample's name: the browser's SAMPLES tab opens, its head reading FOR A · G1 SAMPLE.
  - In the SOURCE column, Your files: your file. Pick it: the card shows your file's name. Ctrl+Z goes back to the sample before.
- Play it next to a factory sound: with NORMALIZE On, as it starts, it should sit at the library instruments' level.
  - Under the card's N MORE, NORMALIZE after KEY TRACK: Off plays the file at its own level. Its hint says the gain, "gain +3.3 dB"; on a library instrument it is pale, "built-in instrument".
  - Does a file of yours sit too loud or too quiet against the presets?
- A folder of WAVs in the User folder: it plays as a kit, one file per key.
- The Grain card has NORMALIZE too.
- Rename your file while a sound plays it: within a second the card and the display read Missing in red, the hint line the file's path. Name it back: the file's name returns.
- Your own file on a Sample card, your own table on a Wavetable card: the card's screen draws them, not the factory picture.

## The keyboard

Playing from the computer keys, on your own keyboard (an AZERTY one is the one to try):
- Click the panel's ground, then play Q S D F G H J K L M Ù and Z E T Y U O P: C4 to F5 and the black keys, the letters on the piano keys your own. W and X move the octave, C and V the velocity, Space is Hold; the hint line's right says each.
- Hold a chord of three or four keys: which ones stop sounding? (many keyboards take only three).
- Hold a key and Alt+Tab away: the note stops. Type in the search field: letters type, nothing plays.
- Is a key's delay felt against a MIDI keyboard's?

- Click a knob, then press Tab: an amber mark on the next control. The mark shows only after a key, never after a click.
  - Tab and Shift+Tab walk every control and go round the whole panel.
  - Is the mark easy to see on Fresh and on Ice? On a very narrow card's small knob it sits inside the dial.
- F6 and Shift+F6: the next or previous region.
  - Lid closed: Top bar, Picture, Global, Sound list, Arp, Chord, Pinned, Keys.
  - Lid open on a layer: Top bar, Picture, Pinned, Global, Tabs, Sources, Filters, Effects, Master effects, Modulation sources, the modulator row, Keys.
- On a focused knob: Up and Right raise, Down and Left lower, Shift for fine, Page Up and Page Down, Home to the minimum, End to the maximum, Delete resets, Return opens the typing box.
  - The sound list does not move while a knob has the keys.
- Shift+F10 or the Menu key on a focused knob: its menu beside it.
  - Down to Modulate with ›, Right opens it, Down to a source, Return: the box opens with the keys on the new amount. The arrows set the amount; Escape closes the box and the keys go back to the knob.
  - In a menu a letter jumps to the next row starting with it; dim rows are reached and do nothing; Tab closes the menu.
- Return and Space press a focused button; the tabs, BY ROOM and BY KIND, and the browser's WHOLE, A and B move with the arrows.
- Tab into the sound list: the keys land on the cursor's row; Up and Down load as they go.
- Ctrl+C and Ctrl+V on a focused card: that card, whatever is under the pointer.
- Escape closes what opened last (a menu, the box, Save sound, the browser, the controller card, Preferences) and the keys go back where they were.

## Narrator

Start Narrator with Ctrl+Win+Enter, then the app.
Known, no need to report: in this copy the browser's rows, the Matrix's rows and the guided setup's lines are not heard yet.

What package 12 could not find out without Narrator:
- `A · P2 Ladder`: is the middle dot read as a pause, a word or nothing?
- A knob's description (the idle reason, "Locked"): read at Narrator's default, or only with Narrator+0?
- A long sound list (BY KIND's Pad, or a search for one letter): the list's name says the count, as "Main Stage, 14 sounds"; does Narrator add a wrong "3 of 9" of its own?
- A right-click menu: heard as a menu, its rows as menu items, dim rows as unavailable?
- The notices (the hint line's lines, "Lid open", "Undo: …"): heard inside FL Studio, Live and REAPER?
- Narrator's highlight rectangle: does it sit on the control at the display's 100 %, 150 % and 200 %?

The runs `docs/design/REVISIT.md` asks for:
- F6 through the regions, then Narrator's own region keys: Narrator sees the top part as one region, "Play strip", where F6 sees four.
- A knob: its name, value and steps, as "Cutoff, 1.20 kHz" and each arrow heard.
- The menus: the head, each row, a submenu.
- Preferences and the controller card: Narrator's scan mode (Caps Lock+Space) finds only the dialog, not the panel behind it.
- The notices heard at all: Ctrl+Z says "Undo: <the step>", › says the next sound's name once, a refused Paste is said.
  - Two notices close together: does the newer cut the older short?
  - With Narrator off: nothing is spoken, no second voice.
- With the app open, in Windows PowerShell: `powershell -ExecutionPolicy Bypass -File tools/uia-check.ps1`. It ends PASS or FAIL.

## A controller

A plain keyboard (MPK mini or Launchkey) and the MiniLab 3, each on its own.

Plugged in:
- With no setup of your own saved: once on the hint line, "<controller> detected and mapped. Change: Prefs > MIDI controller."
- Lid closed: knobs 1 to 8 turn macros 1 to 8.
- Lid open, click a card: it is outlined and numbered 1 to 8; knobs 1 to 8 turn its first eight settings, the main four first.
- A learned Page button: the card's next eight, round from the last page to the first. Shift with the browse knob: the pages, stopping at the ends. Without either, the first page only.
- The browse knob: lid open, from card to card; lid closed, through the sound list, its press loading.
- Faders 1 to 4: LAYER A, LAYER B, EFFECTS, VOLUME; fader 4 at the top is +12 dB.
- Shift held: the knobs turn finely. The pads do nothing.
- An endless knob on a list setting (a type, a pattern): does it feel sticky?

The guided setup, Prefs > MIDI CONTROLLER > SET UP… > START…:
- 17 steps: Knob 1 to 8, Browse knob, Browse knob press, Page button, Layer A, Layer B, Effects, Volume, Shift, Back.
- Each shows "Step 3 of 17", what to move, "Current: …" and "Waiting for input…"; a control moved: "Got it: CC 21 ch 1." and the next step a moment later.
- BACK, SKIP, CANCEL, DONE; Escape goes back to the card.
- Learn two knobs, then CANCEL: the knobs do what they did before START.
- A button at the Browse knob step: the next step asks for the button that steps right.
- A button at a knob's step: "That was a button, but this needs a knob. Turn a knob, or press Skip."

A single knob:
- Right-click a card's knob > MIDI learn: "MIDI learn Cutoff: turn a knob right, then left · Esc: cancel".
- Turn a knob right, then left: "Cutoff: CC 74 ch 1", with "(relative)" for an endless knob. The menu's MIDI learn row shows the control at its right.
- Remove MIDI mapping: "MIDI mapping removed."

The MiniLab 3, its driver On:
- Lid open: line 1 the card, as "A - Ladder", with "1/2" when it has two pages; turn a knob: line 2 the setting and value, as "Cutoff 1.20 kHz", for 1.5 s, then the slot, as "P2 Ladder".
- Shift with the main knob turns the pages; Shift with a knob turns it finely.
- Lid closed: the screen shows the sound list, " *" after the sound playing.
- The pads stay dark and do nothing.

## Idle knobs and the panel's marks (0.9.8)

- Switch the Arp off and point at its Rate: the hint line says "idle: arp off, turn on Arp" after the value; the knob's menu starts with Turn on Arp. Does the pale knob read as asleep rather than broken?
- Turn the mouse wheel over the sound list: the rows scroll and the lit row stays on the sound playing.
- Click LFO 2 in the modulation lane: its chip fills in its colour. Is it clear which source is shown below?
- Right-click a knob > MIDI learn: an amber ring and a LEARN tag until a control moves or Escape.
- Click a knob's name: its box opens beside it with a small tail, and the knob keeps a ring.
- With both layers playing, GLIDE reads GLIDE A or GLIDE B as the tab changes.

## The new panel (0.10.0)

- Prefs > Theme: Ice, Fresh, Graphite, Studio, Ember and Prism, Ice first; each changes the whole window at once and comes back after a restart. A first start, or a computer that never chose, opens in Ice; a computer that chose Fresh stays Fresh. A computer that chose the 0.10 panel's old Graphite opens in Fresh, its old Silver in Ice. Do the lettering and the dark wells read well in each?
- Open the lid: the window is 869 high, 941 with the Macros strip open. On a 1080 screen at 125 % Windows scaling it is made smaller to fit; close the lid and it is back at your size.
- The lanes show only the loaded modules, packed to the left, each lane ending in a dashed "+".
  - Click a "+": the list of types opens at the "+"; a pick fills the first empty slot. Ctrl+Z takes it away in one step.
  - Click a card's ×: the slot is cleared, one undo step.
  - Drag a card by its head onto another card of its lane: "Swap" on the target, and the two swap places. Do your DAW's automation lanes still move the right settings?
- The modulation lane shows the sources in use and Env 1. "+ Add modulator" lists the rest in four groups; a pick adds a chip. Use 13 sources: the chips take a second line and the window grows 54.
- Right-click a knob > MIDI learn: an amber ring and a Learn tag in its value line.
- Click a knob's name near the window's right edge: its box opens to the knob's left, the tail still pointing at it.
- With a controller set up, the card it follows has an ink frame and round badges 1 to 8 on its knobs. Are they easy to match with the controller's knobs?
- The other layer's box on the tab row reads its chain and "Edit"; a click opens that layer.

## With a MiniLab 3

Its driver On, in Prefs > MIDI CONTROLLER > SET UP… > MINILAB 3 DRIVER.
- Prefs shows "MiniLab 3 (driver)" under MIDI CONTROLLER, not "None".
- Learn a knob: right-click Cutoff > MIDI learn, turn the MiniLab's knob 1 right, then left: the hint line names it, as "Cutoff: CC 86 ch 1"; that knob then turns Cutoff, and a badge "CC86" sits on the Cutoff knob.
- The guided setup, START…: the Browse knob step takes a turn of the main knob, the press step its press, each knob step a turn of that knob.
- A sound whose knobs 5 to 8 are free: lid closed, knobs 5 to 8 turn Glide, Brightness, Space and Volume, the strip showing them with a "Default" tag. A macro that moves something keeps its knob. Turn knob 5: does its screen show Glide at once?
- Lid open on a card with fewer than 8 settings, turn knob 8: the screen shows "Knob 8" and "Nothing here", the hint line says so for 2 s.
- In a DAW, a second controller's CC 14 and 15, learned onto two settings, reach them while the MiniLab's driver runs.
- The badges, lid closed: 1 to 8 on the knobs the MiniLab's knobs turn, F1 to F4 on LAYER A, LAYER B, EFFECTS, VOLUME.
- The badges, lid open: click a card; 1 to 8 move to its knobs, the macros keep none; F1 to F4 stay.
- Switch the driver Off and unplug the MiniLab with no other controller: the badges go.
- A fresh start: quit the app, plug in the MiniLab (or any keyboard), start the app; the keys play at once, with no visit to AUDIO AND MIDI SETTINGS….
- Switch that input off in AUDIO AND MIDI SETTINGS…, restart: it stays off, and the hint line does not say "detected and mapped".

A Novation Circuit or Circuit Tracks (a colleague has one):
- On the Circuit, its Setup view (Shift + Save): MIDI CC out on.
- A Circuit Tracks sets itself up when plugged in. Any other Circuit: Controller presets > "Novation Circuit / Circuit Tracks" > LOAD.
- The eight macro knobs, on Synth 1 or Synth 2, turn knobs 1 to 8.
- In FL Studio: do its knobs reach CoolSynth at all?

## In the hosts

In FL Studio, Live and REAPER, the VST3 and the CLAP. Bitwig waits (D380); the Mac waits (D376).

The names a DAW lists (0.9.6), in Live, Bitwig, Cubase, REAPER and FL Studio, where you have them:
- Open a project saved with 0.9.5 that automates a filter's cutoff: the lane now reads "A P1 Cutoff" (or the setting alone where the DAW has little room), and still moves the same knob.
- Change P1's type: does the lane's name follow at once, or only after the plugin's parameter list is opened again?
- Right-click a knob, `Host ›`: the two dim lines name what the DAW lists.

In each:
- A new CoolSynth's window opens at its design size, made smaller to fit the screen; the lid grows it.
- Click a knob and press Tab, F6, the arrows: do the keys reach the panel?
- Space with no button focused: the DAW's transport starts.
- Ctrl+Z: CoolSynth's undo after an edit; with nothing to undo, the DAW's.
- Lid closed, click a knob, press Down: the DAW gets it and no sound loads. Click the sound list, press Down: the list moves.
- Open the lid on layer B, make the window larger, save the project, close and open it: the lid open on layer B, the window at its size.
- Load a factory sound from the panel: the DAW's preset field names it. Load a saved sound: it reads "My sounds: <name>"; load a second saved sound after it: the field follows.
- Right-click a knob: `Host ›` with the DAW's own items for that setting; pick one.
- Lock a setting, save the project, open it again: still locked.
- Pick a sound in the DAW's program list, then Ctrl+Z in CoolSynth: the sound before.
- Play a row's ▶ in the browser and close the window: the sound you had stays, and the project saves it.
- Save a sound in My sounds, load it, save the project, delete the sound's file, open the project: "(file missing)" after its name. Save the project, put the file back, open it again: the name without the mark.
- Copy a card on one track and paste it into CoolSynth on another.
- Automate two effects' settings at once: the effects row changes sizes without a hitch.
- With Narrator on: are the notices heard from the plugin's window?
- The MiniLab 3's screen: driven in a DAW only on Windows 11 24H2 or later; with CoolSynth on two tracks, the window opened last has it.

FL Studio:
- MIDI learn and the guided setup need the keyboard on a numbered MIDI port, the same in FL's MIDI settings and in the wrapper's Settings tab.

Live:
- Live keeps Ctrl+Z for itself: does CoolSynth's undo still work from the panel?
- MIDI Map: map a macro, turn it from the controller.

REAPER:
- The keys reach the panel only with "Send all keyboard input to plug-in" on: right-click the plug-in window's title bar.

## Feel

- Does anything jump, flicker or lag while you drag, open the lid or change tab?
- Does a key sound at once?
- Anything you look for and cannot find.
