# WP31: the redesign's fourth release, the pins

The specification and build drawing of 0.10.3 (D493, D494, D496, D498): the eight performance knobs become pins, macros or free.
- A pin is one setting, both ways, with its own name and value; a macro is several settings, as today; a free knob 1 to 4 is a quiet "+", a free 5 to 8 shows its default pin.
- The eight stay the first eight host parameters (`macro1` to `macro8`) and the MiniLab's eight knobs.
- No engine change, no matrix row, no format version raise.
- Factory sounds keep their macros and ship no pins (Part 15 A).

The drawing: `docs/design/mockups/coolsynth-redesign-r4.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-redesign-r4.html`.
- `?look=fresh` or `?look=ice`: the lid open with the strip (1280 by 941) and the lid closed (1280 by 599), the worst case on the strip.
- `?state=<name>`: one state, both looks; `?state=all&look=…` every state; the names are strip, plain, button, closed, closed-hidden, badge, hover, pin-menu, pinned-menu, strip-menu, unpinned, type-change, idle, and also measures, minilab, palettes.
- `?fork=1`, `?fork=2`, `?fork=3`: one fork's options only.
- `window.__test()` returns `{ ok, fails }`: text over text, text cut off (the MiniLab's lines too), text under 4.5 to 1 on what is painted under it, signs and tags under 3 to 1, panels not at 1280. It reports ok on the whole page and on every view above.

The pictures, 1300 wide, at true size, in `docs/design/mockups/`:
- `coolsynth-redesign-r4-fresh.png`, `coolsynth-redesign-r4-ice.png`: both faces in one look.
- `coolsynth-redesign-r4-states-fresh.png`, `coolsynth-redesign-r4-states-ice.png`: every state.
- `coolsynth-redesign-r4-fork1.png`, `-fork2.png`, `-fork3.png`: the forks.

Drawn by hand on the r1 drawing's helpers (WP29's measures, palettes and fonts); the design project's prototype was read as data and nothing is copied from it.
The rest of the panel is 0.10.0's; the lid closed below the strip is 0.10.1's (WP30) and is left as an outline.

## The model

### What a knob holds

Each knob N (1 to 8) is exactly one of:
- a pin: a pointer to one setting, its parameter and, for a slot's setting, the slot's type when pinned;
- a macro: a name or a routing reads `macroN`, as today;
- free: no pin, no name, no routing.

The processor owns a pin table, `std::array<Pin, 8>`, with `Pin { juce::String parameterId; juce::String slotType; }`.
- Written only on the message thread, inside an undoable edit.
- Read on the audio thread through `std::array<std::atomic<juce::RangedAudioParameter*>, 8> pinTarget`, set after the table changes.
- `macroIsFree(n)` becomes: no name, no routing reads it, and no pin. Its structure-epoch cache is bumped by a pin change.
- `knobIsPin(n)`, `pinTargetOf(n)`, `pinnedKnobOf(parameterId)` (0 when none) join the model in `InterfaceModel`.

A pin and a macro never share a knob.
- Pinning onto a macro removes its routings and its name in the same undo step (Part 11 A).
- "Modulate with › Macros" leaves pinned knobs out of its list.
- A routing to `macroN` from the Matrix on a pinned knob is refused with the hint "Knob N is a pin: unpin it first".

One setting sits on one knob only.
- Pinning a setting already pinned elsewhere moves the pin: the old knob turns free.
- The eight proxies and the Matrix's amounts cannot be pinned; nor can "Scaled by".
- Every other setting with a knob can (Fork 1 A): cards, Amp and Voices, the modulators' panels, Always, the four faders, Balance, Detune and Spread, the Arp and Chord knobs.

### The free knobs 5 to 8 (D467, Part 14 A)

A free knob 5 to 8 shows its default pin, everywhere: the strip, the MiniLab and the host's lane.
- 5: Glide of the sound's layer: `pA.voice.glide`, or `pB.voice.glide` when layer A has no source and B has one (Fork 3 A). It does not follow the layer in view.
- 6: `brightness`. 7: `space`. 8: `volumeMaster`.
- A default is not saved: it is what a free knob 5 to 8 means.
- A default steps back while its setting is pinned on another knob: the knob then shows "Free" and moves nothing (one setting, one knob).
- `macroHandedTo` is replaced by `knobTarget(n)`: the pin's target, else the default's, else none. It no longer reads `controllerCard()` or `currentPart`.
- A project that automated a free "Macro 5" now moves Glide (Part 14 A's stated side effect).

### The host's proxies

`macro1` to `macro8` stay `MacroParameter`s, 0 to 1, host indices 0 to 7, IDs unchanged.
- Pinned or default: `getValue()` returns the pending forward value if one is waiting, else the target's normalised value.
- `getText(v)` and `getValueForText` delegate to the target, so the host shows "1.69 kHz" and "Saw".
- The proxy stays continuous for the host (no step count changes at run time); a list target steps because its own conversion snaps.
- `getDefaultValue()` stays 0; a double-click on the strip's knob resets the target to the target's default instead.
- A macro or a free 1 to 4: as today.

### Names

The naming path is today's (D248): `soundMacroNames` into `setSoundName`, `getName` giving "N Name", `followMacroNames()` and `parameterNamesChanged`.
- The effective name of knob N: the player's rename if set; else for a pin the setting's own name ("Cutoff", "Pick Position"); for a default its name ("Glide A", "Brightness", "Space", "Volume"); for a macro its name, else "Macro N".
- So the host lane reads "1 Cutoff", "5 Glide A", "2 Swell".
- A rename is kept in the existing `macros` names list (12 characters, the rename box's most).
- `followMacroNames()` runs after every pin change, rename and load, as it does for macro names now.

### Pinning, unpinning and replacing

"Pin to knob ›" sits in every pinnable setting's right-click menu, after "Modulate with ›" (`PanelEditor::showKnobMenu`).
- Its eight rows, by present contents: "1  Replace Cutoff · A Ladder", "2  Replace Swell · macro, 3 settings", "3  Free", "5  Glide A · default", and on the setting's own knob "1  Cutoff · pinned here ✓".
- Choosing a row pins in one undo step, replacing whatever was there (Part 11 A). It marks the sound edited.
- "Unpin from knob N" follows "Pin to knob ›" when the setting is pinned.
- The strip knob's own menu: Reset, Enter value…, Rename…, "Unpin Cutoff", then MIDI learn, MIDI controller setup… and Host ›.
- Unpin is one undo step; a 1 to 4 turns free, a 5 to 8 shows its default again; the rename goes with the pin.
- The notice after unpinning: "Cutoff unpinned from knob 1 · Undo brings it back".

### Type changes, clears, swaps, copies and loads (Part 12 A)

A pin follows its slot's place and type.
- A slot whose type changes or that is cleared: the pins into it go, in the same undo step as the change (`SlotClipboard::paste`, `reset`, `clear`, and the type menu's path). Undo brings back the type and the pins.
- A swap of two slots (`SlotClipboard::swap`): the pins' parameter IDs swap with the slots, as the rows do, inside the swap's one `performUndoableEdit`.
- A copy (`pasteLayer`, copy and paste of a slot) does not carry pins.
- `emptyLayer` and `layerCopied` wipe the names of knobs no routing reads: pinned knobs are exempt, except where the pin itself goes because its layer was emptied or replaced.
- A layer load (D390, `loadMySoundIntoLayer`) replaces that layer's slots: pins into the replaced layer go; pins elsewhere stay; the loaded sound's pins do not come with a layer load. The macro shuffles (`keepAMacros`, `moveKeptB`, `heldMacros`) count a pinned knob as in use, so no macro is moved onto it.
- A whole-sound load brings the sound's pins and nothing else.
- Locks (WP11) and pins are independent: a locked setting can be pinned and keeps its value through a sound change, while the pin follows the loaded sound.

### The MiniLab

Knob N on the macros page (the lid closed, or open with no card in hand: `controllerCard().none()`) turns `macroN`, never the target directly.
- `moveSettingFromController` gets the target for the step (a list steps, semitones step, numbers scale as today) and writes the proxy inside a gesture, so lane N records (Part 9 A).
- On an open card the MiniLab's knobs turn the card's settings as today, so a pinned setting turned there records its own lane.
- The pop-up (`raisePopup`): line 1 "N" and the effective name, middle-cut to 16 as today; line 2 the value, a space and where it points ("1.69 kHz A Ladder", "25 % Master Reverb"), cut from the end to 18.
- An idle pin: line 2 is 0.9.8's value and reason ("20 ct Unison is 1").
- A free 1 to 4: "Knob 3" over "Free" (WP26 C4); a default: "5 Glide A" over "0.0 ms Default".
- The page names (`knobPagesOf`): the effective names; "Free" for a free 1 to 4.

### Idle

`idleOf` for a knob of the eight:
- a pin: the target's own `idleOf` (its reason and its step), never 0.9.8's "not routed";
- a default: the default's own `idleOf`;
- a macro: today's rule ("not routed / drag it onto a knob" for a named macro no routing reads);
- a free 1 to 4: "not assigned", with the step "right-click a setting, Pin to knob › N".

### Undo

Every pin change is one step in the existing undo manager, carrying the pin table, the names and, where a macro was replaced, its routings.
- The undo snapshot's SOUND element and the REVERT record carry the pin attributes; `restoreSnapshot` restores the pins first, then the parameters.
- While a snapshot, a state or a patch is applied (`applyingPatch`), a pinned proxy's `setValue` is ignored: the target takes its own saved value.

## The saved format

One attribute per pinned knob, `pin1` to `pin8`, on four elements:
- the host state's root (`getStateInformation` and `setStateInformation`);
- a My Sound file's patch root (`saveMySound`, `loadMySoundWhole`);
- the undo snapshot's SOUND element;
- the REVERT record.

The value is `<parameterID>=<slot type>`, the grammar of today's `locks` with one entry.
- A slot's setting carries its type as `lockTypeOf` names it: `pin1="pA.p1.p1=Ladder"`, `pin6="pA.g2.p1=VA"`.
- Any other setting carries an empty type: `pin8="pA.lfo1.rate="`, `pin3="brightness="`.
- A free or default knob writes no attribute; a macro writes none either.

On load:
- an ID the processor does not know, or a slot whose type is not the saved one, drops that pin with a line in the load log;
- a pin on a knob a routing reads drops the pin (the macro wins);
- the same setting on two knobs keeps the lower knob;
- the knob's saved `macroN` value is ignored when pinned.

The format versions stay: `processorStateFormatVersion` 23, `patchFormatVersion` 22.
- A raise would make 0.9.7 refuse the whole project ("Project made with a newer CoolSynth version: not loaded, kept untouched").
- No new child element is added: only attributes.

What 0.9.7 and older do with a pinned sound or host state, read from their code:
- `setStateInformation` and the patch loader ignore unknown attributes, so the sound loads, without its pins.
- Knob N comes up free, or as a named macro if it was renamed, shown "not routed".
- Its `macroN` value is the target's value at save time; with no routing it moves nothing, so the sound plays as saved.
- Saved again in the old version, the pins are gone.

The bank line, for a hand-written bank and the tests (no factory sound ships one, Part 15 A):
- `macros = pin3=a.p1.cutoff`: knob, then the setting by the bank's own slot and descriptor keys; the type is the slot's type on that preset's line.
- 0.9.7's parser logs "'macros' has no setting 'pin3'" and keeps the preset with its other tokens. The factory bank is compiled in (`FactoryBankData`), so an old version never reads a new bank anyway.

## Mirroring both ways, without a loop

The principle: the side that was touched writes through the host's edit path; the other side follows on the audio thread, where JUCE's wrappers send a value but not an edit.
- VST3 (JUCE 9, `juce_audio_plugin_client_VST3.cpp`): a parameter change off the message thread goes to `cachedParamValues` and out as an output parameter change at the end of `process()`, an inform only; on the message thread it would be `performEdit`, a recorded edit.
- CLAP (`clap-juce-wrapper.cpp`): the change goes out as a `CLAP_EVENT_PARAM_VALUE` with no gesture around it.

The pieces, in `SynthAudioProcessor`:
- `std::array<std::atomic<float>, 8> pendingForward` (NaN when empty) and `std::array<float, 8> lastPublished`, both per knob.
- `MacroParameter::setValue(v)` on a pinned or default knob stores `pendingForward[N] = v` and nothing else.
- At the start of `processBlock`, for each knob with a target: a pending forward is applied with `target->setValueNotifyingHost(v)` and `lastPublished[N] = v`; otherwise, if the target's value differs from `lastPublished[N]`, the proxy is published with `proxy->sendValueChangedMessageToListeners(value)` and `lastPublished[N]` updated.
- Publishing never calls `setValue`, and a forward records what it wrote, so neither side triggers the other twice: no loop.
- With no blocks running (the standalone with no audio device, or a host that suspends processing), a 30 Hz message-thread timer applies a forward older than 50 ms with `target->setValue(v)` only, no listeners, so no host edit; the host's view of the target catches up at the next block.

How each kind of move travels:
- A host's automation on lane N: the host calls the proxy's `setValue` (inside its guard), the forward waits, the next block moves the target and informs the target's lane.
- A mouse turn of strip knob N: a gesture on `macroN` and `setValueNotifyingHost` on the message thread, so the host records lane N; the target follows at the next block, informed only.
- A mouse turn of the setting's own knob on its card: a gesture and an edit on the setting's own parameter, recorded on its lane; the proxy is published at the next block.
- A controller: the MiniLab's knob N on the macros page writes the proxy (as the mouse on the strip); on an open card, or a control learned on the setting, it writes the setting.
- MCP `control macro.N`: the proxy, as the strip; `control` on the card's knob: the setting.
- Modulation: neither parameter moves; the strip's knob draws the same rings as the card's knob from the same modulation reading.
- Undo, Revert, a state or a sound load: the target's saved value is set by the existing path; the proxy is published at the next block; a pinned proxy's own write is ignored meanwhile.

## What the host records (Part 9 A)

What was touched records; the other follows without a host edit.
- "N Cutoff" (`macroN`) records: the strip's knob N, the MiniLab's knob N on the macros page, a control learned on knob N, the host's own lane N, MCP `control macro.N`.
- The setting's own lane ("A P1 Cutoff") records: its knob on the card, the MiniLab on the open card, a control learned on the setting, MCP on the card's knob.
- Both lanes in one project fight at playback, the later write winning, as two learned controllers would.
- Modulation records nothing, as today.

## MCP

`read_screen`'s `macros` list keeps its eight entries by place, each adding:
- `kind`: "pin", "macro", "free" or "default";
- `target`: the parameter ID, for a pin or a default;
- `where`: "A · Ladder", as the tag reads; `type` for a slot setting;
- `settings`: the routing count, for a macro;
- `name` the effective name, `value` the target's text ("1.69 kHz"), `idle` the reason if idle.

Names, still by place:
- `macro.N` the strip's knob N (the proxy); `macro.N.menu` its menu, whose rows are `macro.N.menu.rename` and `macro.N.menu.unpin`.
- On any pinnable knob, e.g. `card.A.P1.knob.2.menu`: rows `…menu.pin.1` to `…menu.pin.8` and `…menu.unpin`.
- `pinned`: the strip's button, with the lid open and closed (WP29's `macros` button renamed; `macros` kept as an alias for one release).
- `control` on `macro.N` moves the proxy; on a card's knob, the setting.

## The drawing's measures

The strip (both lid states), 1280 wide:
- The plate x 16 to 1264, 64 high, radius 8; the label "Pinned" upright, 16 wide at x 20, 4 in.
- Eight places of 152 from x 44: place N at 44 + 152 (N − 1). Knob N stands where the MiniLab's knob N is.
- In a place: the number at (2, 6), 9 px Plex in the dim ink; the knob 44, centred at (24, 32); the words from x 52, 94 wide.
- The name at y 8, 12 px Archivo SemiCondensed, 14 high; the value at y 23, 10 px Plex, 13 high; the tag at y 40, 15 high, words 9 px bold, 5 in from each side.
- A macro adds its six drag dots at the name's left, the name 8 further right.
- A free 1 to 4: a dashed ring of 30 at the knob's place with "+", and "Free" on the name line, both dim.
- With the lid open the strip sits at y 206, 8 under the tabs, and the lanes move down 72 (869 to 941, as WP29's Macros strip).
- With the lid closed the button row is y 172 to 198 ("Pinned (8) ▴" and "Open the lid ▾" right-aligned), the strip y 206 to 270, and the rest 72 lower: 599 high in all, 527 with the strip hidden.

The button: "Pinned (N) ▾" while hidden, filled in the chosen tab's ink and "▴" while shown.
- N counts pins and macros, not defaults or free knobs.
- Its width is the wider of its two labels, so it never jumps.
- The lid open and the lid closed remember their own choice (Part 16 A); defaults: shown with the lid closed, hidden with it open.

The values on the strip and on the card's knob are lettered alike (`valueLettered`, D438, D439): whole where it fits, else the short form, else cut at the end.
- The longest value, a morph "Triangle > Saw 42 %", reads "Tri>Saw 42%" in the strip's 94 and "Triangl…" in the card's 50.
- The longest setting name, "Pick Position" (13), fits the strip's 94; a 12-letter rename ("Shimmer Tail") fits.
- The longest tag, "Macro · 3 settings", fits; a tag is never wider than 94.

The pin badge on a pinned setting's own knob: a 13 square at the knob's top left (x −22, y −25 from its centre), a 1.5 ink edge, radius 2, the knob's number in 9 px Plex.
- The card in hand's controller badge stays WP29's filled ink circle at the top right; the two never touch (18 px apart).
- It is drawn on cards, the Amp and Voices cards, the modulators' panels, Always and the faders.

The menus: WP29's rows of 22, at least 190 wide, the shortcut at the right in the dim ink, "›" for a submenu, rules of 9.

The hint line, pointing at knob N: "Knob 1 · Cutoff: A · Ladder · Cutoff, 1.69 kHz · Env 2 and LFO 1 move it · right-click to unpin"; the strip's knob and the card's knob ringed in ink.

## The tags: colour, contrast and a calm strip

One colour per section, as WP29 names the lanes:
- Sources `src`, Filters `flt`, effects (the layer's and the master's) `fx`, Amp and Voices `amp`, Modulation `env`.
- The top strip's settings, the faders and the tab row's read-outs take `amp`'s neutral; their tags read "Always", "Faders" or "Layers".

A pin's tag: the words in its section's colour on the well; Fresh adds a 1 px edge in the same colour (its well is too close to the plate), Ice's dark well stands on the pale plate by itself.
- A macro's tag: the same well, a neutral edge, the words "Macro · 3 settings" in the well's ink (Fork 2 A).
- A default's tag: no fill, a dashed edge and the word "Default" in the dim ink.
- So colour is never the only sign: the words differ for each kind, and the edge (solid, neutral or dashed) does too.

Contrast, measured by the page (Fresh, then Ice):
- Tag words on the well: sources 7.53 and 5.14, filters 11.63 and 7.38, effects 8.54 and 9.01, Amp 12.98 and 16.28, Modulation 8.72 and 6.32; a macro's 15.29 and 13.89; "Default" on the plate 6.99 and 5.32.
- The tag against the strip: Fresh's edges 6.81 to 11.74, the macro and default edges 6.99; Ice's well 10.62, the dashed edge 5.32.
- The free "+" ring 6.99 and 5.32; the pin badge's edge 14.53 and 11.47; the open button 14.92 and 10.09, Ice's hidden button's edge 3.69.
- Value arcs on the track: 4.18 to 7.21 and 3.60 to 11.41; macro arcs 3.80 to 8.44 and 4.86 to 5.89 (Ice's macro colours lightened by 45 % on the strip's dark track, as WP29's macro tags are).

How the strip stays calm with four tag colours side by side:
- Colour sits only in two small places per knob, the value arc and the tag's words; names and values are in one ink.
- Every place has the same width, the same lines and the same tag height; tags start at one x in every place, so the eye reads columns, not shapes.
- No × marks, no fills of colour, no frames around places; the empty knobs are dim and dashed.
- Two settings with one name ("Cutoff") differ in their tags' first letter ("A · Ladder", "B · Ladder").

## Settled details, with the reasons

- No × on the strip: unpin is in the strip knob's menu and in the setting's menu (Part 13 A); an × per place was most of the prototype's clutter.
- The count on the button excludes defaults: a default is nothing the player chose.
- The strip's knob is drawn as the setting's own knob (its arc, its rings, idle at 40 % with dim words, D483 A): knob N and the card's knob always read the same (Part 8 A).
- An idle pin takes the target's reason: "not routed" would be false for a pin.
- The pin badge is a square at the top left, the controller badge a circle at the top right: both are numbers 1 to 8 and appear together on the card in hand; one sensible answer once WP29 fixed the controller badge.
- A layer load and a copy do not carry pins: WP28 settled the copy; a layer load is a copy into a layer.
- The proxy's text is the target's: the host's lane shows "1.69 kHz", as Ableton's single-mapping macro takes the parameter's unit.
- A click on a free "+" puts "Knob 3 is free: right-click any setting, Pin to knob › 3" on the hint line: Part 13 C (a pick mode) was not taken.
- MCP names stay by place, as WP29's.
- The line on the MiniLab says where a pin points, as the tag does, because the MiniLab's screen has no colour.

## The forks

Three forks: where more than one answer is sensible and the player sees the difference. Each recommended option is taken (D497), the others logged here.

### Fork 1: which settings can be pinned?

Today a macro reaches any setting "Modulate with ›" reaches; the prototype pins the cards, Amp, Voices and the modulators' panels only, not Always, the faders, the tab row's read-outs, the Arp and Chord knobs or the Matrix. Picture: `docs/design/mockups/coolsynth-redesign-r4-fork1.png`.

A, recommended, taken: every setting with a knob, except the eight and the Matrix's amounts.
- Context: Bitwig's Remote Controls take "any mappable control"; Ableton's macros reach any parameter of the rack's devices (sources below).
- Consequence: the faders, Brightness, Space, Balance, Detune, Spread and the Arp's Rate can sit on a knob; the defaults 5 to 8 are such settings already, so the rule is one rule.
- Side effects: a default steps back when its setting is pinned elsewhere; the menu row appears on the top strip and the tab row's read-outs too.

B: the cards and the modulators only, as the prototype.
- Context: the prototype's choice.
- Consequence: the top strip and the tab row reach the eight only as today, through a macro.
- Side effects: the defaults 5 to 8 stay settings no player can pin; a smaller menu change.

### Fork 2: how a macro looks among the pins

Today each macro has its own colour (eight, WP29), on its strip knob and on the rings it draws on the cards; pins carry their section's colour; Fresh's macro 1 (#6db7ff) is close to the effects' blue (#6fb1ff). Picture: `docs/design/mockups/coolsynth-redesign-r4-fork2.png`.

A, recommended, taken: each macro keeps its own colour on its knob; its tag is neutral, "Macro · 3 settings".
- Context: Bitwig's eight remote controls are "always colored in rainbow order"; Ableton's macros take custom colours.
- Consequence: a macro reads as in 0.10.0 and as its rings on the cards; the words and the neutral tag set it apart from a pin, so macro 1 beside an effects pin is told by the words.
- Side effects: none beyond the drawing.

B: one colour for every macro, on the strip and on the cards' rings.
- Context: Phase Plant colours a modulated control by kind, not by source.
- Consequence: the calmest strip; two macros on one card knob draw two rings of one colour, told apart only by the knob's box.
- Side effects: WP29's eight macro colours go; the ring tests change.

C: each macro in its own colour on the knob and the tag, as pins are.
- Consequence: every place coloured alike; up to eight macro colours beside five section colours on one strip; macro 1's tag and an effects pin's tag in nearly one blue.
- Side effects: the contrast list grows by eight tag pairs per look.

### Fork 3: which Glide a free knob 5 shows while Layer B is in view

Today the MiniLab's free knob 5 turns the Glide of the layer in view (D467 reads the view); the host's lane 5 is a free macro and moves nothing. A pin is one setting for the host too, so lane 5 must point at one Glide. Picture: `docs/design/mockups/coolsynth-redesign-r4-fork3.png`.

A, recommended, taken: the sound's layer on the strip, the MiniLab and the host: Glide A, or Glide B when only B plays.
- Context: a pin is a pointer, and a host lane must mean one parameter for automation to play back the same.
- Consequence: knob 5 is one setting everywhere, whatever is in view; recorded automation plays back the same.
- Side effects: Always' Glide knob in the top strip follows the view, so in Layer B it reads Glide B while knob 5 reads Glide A; the MiniLab's knob 5 changes from today's behaviour in Layer B.

B: the layer in view on the strip and the MiniLab; the host's lane 5 stays Glide A.
- Context: today's MiniLab hand-over and Always' knob.
- Consequence: knob 5 matches Always' knob and today's MiniLab.
- Side effects: in Layer B the strip's knob 5 and the lane named "5 Glide A" move different settings; the mirror needs a second target per knob.

## How others solve it

Only Bitwig's Remote Controls, Ableton Live's Macro Controls, Push's parameter banks, and the macros of Serum 2, Phase Plant and Pigments.
- Bitwig: remote controls take "any mappable control", are coloured in rainbow order, and an unnamed one shows the controlled parameter's name. https://www.bitwig.com/userguide/latest/midi_controllers
- Ableton Live: a macro controls any number of the rack's parameters, with custom names and colours; a single mapping takes the parameter's name and unit, and the mapped parameter shows disabled. https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/
- Push: a macro mapped to one parameter uses its name; banks of eight are paged with the display buttons. https://www.ableton.com/en/push/manual/
- Phase Plant: macros control any parameter; a modulated control turns one colour by kind; macros can be renamed. https://kilohearts.com/docs/phase_plant, https://kilohearts.com/docs/modulation, https://kilohearts.com/docs/host_plugins
- Pigments: four macros; a modulated parameter shows a coloured circle below it (https://musicradar.com/news/guide-arturia-pigments-4) and a coloured knob (https://www.soundonsound.com/reviews/arturia-pigments-6); whether the colour is per source is unconfirmed.
- Serum 2: eight macros (MusicRadar's review); its manual's knob pages (https://xferrecords.com/web-manual/serum-2/using-knobs-and-sliders) did not settle how a macro shows its targets: unconfirmed.
- The host side: VST3 leaves recording to the host and uses output parameter changes to update its view (https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Parameters+Automation/Index.html, …/FAQ/Communication.html); Reason and Live record a `performEdit` even without `beginEdit` (https://forum.juce.com/t/vst3-parameter-updates-automation-vs-host-refresh/67373); REAPER has a "Parameter automation notifications" preference (https://forum.juce.com/t/reaper-does-not-write-param-automation-if-gui-is-closed/25568); in CLAP a gesture is not mandatory but helps recording, and `CLAP_EVENT_DONT_RECORD` exists (https://raw.githubusercontent.com/free-audio/clap/main/include/clap/ext/params.h, …/events.h).

## The builder's list

Fixed for 0.10.3, in four bundles, each one build, its tests and one commit. Needs 0.10.1's lid closed for the strip's closed place.

Bundle 1, the model and the format:
- The pin table, `knobTarget`, `macroIsFree` with pins, the defaults with Fork 3 A, one setting one knob, the default stepping back.
- `MacroParameter` delegating value and text; the forward and publish at the block's start; the 30 Hz fallback; bulk writes ignored.
- Names through `followMacroNames`; renames in `macros`.
- The four save places, the load rules and the log lines; versions unchanged; the bank's `pinN` key.
- Type change, clear, reset, swap, copy, layer load, `emptyLayer` and `layerCopied` exemptions, the D390 shuffles; undo and Revert.
- `idleOf` for the eight.
- Proof:
  - a pin's round trip through a My Sound save, the host state, the undo snapshot and Revert (MacrosSaveWheelsTests, PatchStateTests);
  - the bank: `macros = pin3=a.p1.cutoff` parsed to the pin, and no factory preset with a pin (V3BankTests);
  - an old sound and an old host state (the `tests/data/loading-0.9.0` fixtures, plus a 0.9.8 host state and My Sound saved before the pins and added as fixtures) loading with the same macros, no pins and the same sound bit for bit (V3EarlierSoundTests);
  - a pinned state with its `pinN` attributes removed loads as 0.9.7 would and sounds as saved (the old-version stand-in);
  - mirroring: a proxy write moves the target after one block; a target write publishes the proxy after one block, one listener call; a hundred blocks with no move publish nothing; a list target steps (a new PinsTests);
  - a type change and a swap with a pin, each one undo step, the pin gone and back, carried by the swap (SlotClipboardTests);
  - the default 5 is Glide A in Layer B's view and Glide B in a sound with an empty A.

Bundle 2, the host:
- The Hosted VST3 test made from a state with `pin1="pA.p1.p1=Ladder"`.
- Proof (HostedPluginTests):
  - automation on parameter 0 moves `pA.p1.p1` after one block and changes the bounce; two bounces null;
  - automation on `pA.p1.p1`'s own lane moves parameter 0's value after one block;
  - no gesture is reported on the follower lane in either direction (a `parameterGestureChanged` listener);
  - parameter 0's name reads "1 Cutoff" and its text the cutoff's;
  - HostNamesTests: "5 Glide A" and the other defaults' lanes.

Bundle 3, the MiniLab and MCP:
- The MiniLab's knob N through the proxy, the pop-up lines, the idle line, "Free", the page names.
- `read_screen`'s new fields, the menu row names, `pinned` with its `macros` alias, `control` on `macro.N`.
- Proof: ControllerTests for each pop-up string at 16 and 18 ("1 Cutoff" over "1.69 kHz A Ladder", "6 Shape" over "Tri>Saw 42% A VA 2", "4 Detune" over "20 ct Unison is 1", "Knob 3" over "Free"); a knob turn recording lane N; McpServerTests for the fields, a pin and an unpin through the menu names.

Bundle 4, the panel:
- The Pinned strip in both lid states, the button and its two remembered states, the tags (Fork 2 A), the badge, the menus with "Pin to knob ›" (Fork 1 A) and the unpin rows, the strip knob's menu, the hint words, the notice, the "+" click's hint.
- Proof: PanelSnapshot shots of the strip, plain, closed, closed-hidden, badge, hover, pin-menu, pinned-menu, strip-menu, unpinned, type-change and idle states in Fresh and Ice; PanelLidTests' heights (941 and 869 open, 599 and 527 closed); the strip's places at 44 + 152 (N − 1) (PanelAlignmentTests); the contrast test with the pairs above; PanelAccessTests' names; the 303 library's row-click test (D358) still passing.

Docs with the bundles, in proportion: a line in the README's feature list, the pin table in the architecture doc's model part, the manual's macro section renamed to the eight knobs.

## What I could not check

- An older version loading a sound or host state with a pin key (WP28's open point). Read from the code: unknown attributes are ignored and the versions are unchanged, so it loads without pins. Not run. The builder, or the user, loads a pinned My Sound and a pinned project into the 0.9.7 release build on the user's machine and confirms the sound plays and the knobs show free; Bundle 1's attribute-stripped test is the stand-in until then.
- Hosts showing a parameter moved without a host edit (WP28's open point): whether Bitwig, Live, REAPER and FL Studio show the follower lane's new value from a VST3 output parameter change or a CLAP value event with no gesture, and do not record it. The lead, with computer control, plays a pinned knob in FL Studio with automation recording and reads both lanes; the user does the same in their other DAWs; REAPER with its "Parameter automation notifications" preference both ways.
- Whether a host records a CLAP value event without a gesture: the clap-juce wrapper cannot set `CLAP_EVENT_DONT_RECORD`. Checked in Bitwig's CLAP host in the same pass; if it records, the follower path needs the flag (a wrapper change) and a line in REVISIT.
- Whether every host refreshes a proxy's text when its target changes type through a pin (the name path works for macro names since D248; the text path is new). The same DAW pass.
- The 50 ms fallback while a host has suspended processing: no host here suspends on demand. The builder's PinsTests drive it without blocks; a DAW with the plugin bypassed shows it live in the same pass.
- JUCE's text widths against the browser's for the strip's 94 and the tag's 9 px: the PanelSnapshot text-fit check in Bundle 4.
- How many factory sounds have an empty layer A, where Fork 3 A's default turns to Glide B: counted by Bundle 1's bank test.
- Ice beside other plugins on a real screen, and four tag colours read at 100 % on the user's monitor: the user's eyes on the first build.
- Pigments' ring colour per source and how Serum 2 shows a macro's targets: unconfirmed from free pages; no decision rests on them.
