# The web UI trial: the strip as a web page

A trial, not released and not in the normal app.
It shows the top strip of the panel rebuilt in HTML, CSS and JavaScript inside JUCE's WebBrowserComponent (WebView2 on Windows), fed live by the synth, in a second window beside the real panel.
The point is to feel how fast a web UI can be changed compared with the C++ panel.

## What it shows

- Layer A's chain (and B's when it plays), each filled slot a tile in its group colour, then the master effects.
- A scope on a canvas: the trace the live record holds, which is the stage the panel's scope asked for (by default the newest voice after its Amp, the output while a tail rings).
  - The trial does not ask the engine for its own stage: the engine has one scope, and asking would change the panel's.
- The four faders (Layer A, Layer B, FX, Volume), each with its level meter and its value as the parameter prints it.
  - Volume is the plain Master parameter; the panel's Boost above its top is left out.
- The low row: Brightness, Space, Glide and Pan (layer A's) as knobs, and the sound's name with previous and next.
- The panel's knob behaviour: drag up and down (180 px the whole travel, 800 with Shift), double-click resets to the default.
- A line at the foot with what the page measured.

## Files

- `src/webtrial/page/`: the page, read from disk while the app runs.
  - `index.html`, `style.css` (the Ice colours as variables at the top), `strip.js`.
  - `juce/index.js`: JUCE's own frontend library, copied from `external/JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/`.
- `src/webtrial/page-kit/`: the same strip from the prototyping kit's parts (see The kit version below).
- `src/webtrial/page-link/`, `src/webtrial/shared/` and `src/webtrial/LinkBridge.cpp`: the strip through the general link (see The link below).
- `src/webtrial/page-play/`: the whole Play view on the link (see The Play view page below).
- `src/webtrial/WebTrialWindow.cpp`: the window, the bridge and the measurements.
- `src/webtrial/WebTrial.cmake`: the WebView2 package.
- Small parts behind `#if COOLSYNTH_WEB_TRIAL` in `src/plugin/LiveState.*` (a second reader of the live record) and `src/standalone/CoolSynthStandaloneApp.cpp` (the window).

## Build and start

- Its own build folder, so `build/` is untouched:
  - `cmake -S . -B build-webtrial -G "Visual Studio 17 2022" -A x64 -DCOOLSYNTH_WEB_TRIAL=ON -DBUILD_TESTING=OFF`
  - `cmake --build build-webtrial --config Debug --target CoolSynth_Standalone`
  - `build-webtrial/CoolSynth_artefacts/Debug/Standalone/CoolSynth.exe --web-trial`
- Without `--web-trial` the app is the normal one. The plugins never open it.
- With the option OFF (the default, and every release and CI build) nothing of it is compiled and there is no WebView2 dependency.
- `COOLSYNTH_WEB_TRIAL_DIR=<full path>` reads the page from another folder.

## Changing the page

- Edit a file under `src/webtrial/page/` and save: the window loads the page again within a quarter of a second, no build.
- Open `src/webtrial/page/index.html` in a plain browser to see it with no synth: moving meters, a sine on the scope, knobs that move.
  - A local server is better than a file link, though the page works from a file too (it imports JUCE's library only inside the app).

## How it talks to the synth

- JUCE's own bridge throughout:
  - each control a `WebSliderRelay` tied to its parameter by a `WebSliderParameterAttachment`, both ways, with the drag as one gesture;
  - native functions the page calls: `ready`, `stepSound`, `resetParam`, `pong`, `report`;
  - events to the page with `emitEventIfBrowserIsVisible`: `frame` (meters and scope), `param` (a value's text from the parameter), `strip` (the chain and the name), `tables`, `ping`.
- The page's 0-to-1 drag is turned into the parameter's value through a table of 129 points of the parameter's own curve, which C++ sends at ready.
  - JUCE's slider state knows only a range's start, end and skew, and our parameters may have curves of their own.
- Nothing is sent before the page calls `ready`; a reload stops it until the next `ready`, and the attachments are made at ready and dropped at a reload.
- WebView2 is chosen explicitly, gets its own user data folder (`%TEMP%/CoolSynth-webtrial`), and only our own pages may load.
- A computer without the WebView2 runtime gets a notice in the window and in the log, not JUCE's silent fall back to the old Internet Explorer control.

## WebView2

- The headers and the static loader come in Microsoft's NuGet package `Microsoft.Web.WebView2` 1.0.3485.44, the version JUCE 9.0.5 names.
- No NuGet client and no installer: CMake fetches the package once from nuget.org into `build-webtrial/nuget/`, checks its SHA-256 and unpacks it, and points `JUCE_WEBVIEW2_PACKAGE_LOCATION` there.
- The loader is linked statically (`NEEDS_WEBVIEW2`, `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING`), so there is no loose `WebView2Loader.dll`.
- The runtime is part of Windows 11.

## Measuring

- `webtrial-log.txt` beside the app's exe, a line a second:
  - the frame events C++ sent per second (a 60 Hz timer, one event a frame when the live record has a new one);
  - the time from a parameter's change to its `param` event being sent (at once on the message thread; from the audio thread, after the hop to it);
  - the round trip of a `ping` event to the page and the page's `pong` call back, halved a fair estimate of one way;
  - every two seconds the page's own report: frames received per second, canvas draws per second, and the round trip from a drag's move on the page to the parameter's `param` event coming back.
- C++ cannot time the page's receipt of an event on its own clock, so the one-way times are halves of round trips.
- Results of the first run (25 December, Debug build, Windows 11, a 144 Hz screen):
  - C++ sent 58 to 59.5 frame events a second and the page received 58.5 to 59.5.
  - The page drew 143 to 145 times a second, the screen's own rate.
  - A `ping` round trip took 0.25 to 1.7 ms, mostly about 0.35 ms.
  - From a parameter change in the synth to its event being sent took 0.05 ms.
  - A changed file in the page folder had the page loaded again and ready within the same second.
  - Not measured: the round trip of a drag on the page, since nobody dragged during the run. The owner tried it by hand and found it very snappy.

## The kit version

A second page, `src/webtrial/page-kit/`, shows the same strip built from the prototyping kit's parts, to see how far the kit carries.
Start it with `CoolSynth.exe --web-trial=kit`; plain `--web-trial` keeps the first page, and `COOLSYNTH_WEB_TRIAL_DIR` still wins over both.
A saved file in page-kit reloads the page as in the first one, and it opens in a plain browser on the same made-up data.

What came from the kit as it is:

- `kit/kit.js`, `kit/kit.css`, `kit/facts.js` and `kit/panel-looks.js` are unchanged copies of `docs/design/prototyping/kit/` at commit 1aff88d4 (the kit of 0.35.1, `CS.version` 1.0); `kit/fonts/` holds the eleven font files the look loads, with their licences.
- The look is the kit's `panel-ice`, with the designer's Inter and JetBrains Mono.
- The chain is `cs-chain variant="line"`, the scope `cs-scope variant="lock"`, the faders `cs-fader variant="lettered"` in `cs-faders`, the four knobs `cs-knob` bound to their settings, the sound's name the kit's `.cs-seg`, `cs-button.cs-arrowkey` and `.cs-soundname`, all on `cs-face`, `cs-box` and `cs-plate`.
- The kit's own drag, Shift and wheel move the controls, so the kit's 200 px for the whole travel (2000 with Shift) replace the panel's 180 and 800.
- The drawing aids are off by the kit's own switch: the page adds `clean=1` to its address before kit.js reads it, and that hides the red rings and the box of problems.

What needed wiring, all in `wire.js`, from outside the kit:

- Each control's `move()` is replaced on the element itself, so the kit's drag sends the value to the synth; its pointer events start and end the gesture, a double-click calls `resetParam`.
- Values come back as the kit's own place and `text=`, so the knobs and faders letter the parameter's own words.
- The `strip` event becomes the chain's `a=`, `b=` and `master=`; fader B and FX send take the kit's `idle` while there is no layer B or no master effect.
- The bridge is the first page's: ready, the frame, param, strip, tables and ping events, pong, and the two-second report (with `page: "kit"` in it, so the log tells the two apart).

What the kit lacked, hand-written as small as it went:

- Live meters: the lettered fader draws a still picture from `level=`, so wire.js sets the heights of its two glass bars and their peak marks each frame.
- A live scope: wire.js writes the trace into the kit scope's own path, 240 by 50, and into its `path=` for the kit's next drawing.
- The scope's words, a greyed chip for a slot switched off (the kit greys only modulator tiles), and the top card's layout, copied from panel.html's page styles.

No line of the kit's copies was patched.

Own code: wire.js 241 lines, style.css 18, index.html 64, 323 in all, against the first page's 378, 276 and 36, 690 in all.

First run in the app (25 December): the same numbers as the first page, 58 to 59.5 frames a second received, 144 draws a second, a `ping` round trip of 0.3 to 0.4 ms. The address rewrite for `clean=1` gave no trouble in WebView2.

## The link

One general channel between the synth and a page, so a new page needs no C++ and no JavaScript per control.
A kit element with `setting="<id>"` is wired by that attribute alone.
The proof is `src/webtrial/page-link/`, started with `CoolSynth.exe --web-trial=link`: page-kit's strip, every knob and fader bound only by its attribute, an Arp Gate knob added by one line of HTML, the chain drawn from the chain topic.
It opens in a plain browser too, on a made-up synth.

### Files

- `src/webtrial/LinkBridge.cpp` and `.h`: the C++ half, compiled only with `COOLSYNTH_WEB_TRIAL`.
- `src/webtrial/shared/`, served to every page as `/shared/`:
  - `link.js`, the binder; `link-fake.js`, the made-up synth, loaded by link.js itself when no synth is there;
  - `kit/`, the kit's copies (as page-kit's: kit.js, kit.css, facts.js, panel-looks.js, the fonts), unchanged;
  - `juce/index.js`, JUCE's library.
- A page names them `../shared/...`: in the app that is `/shared/...`, and the same path works from a file or a plain server at `src/webtrial/`.
- A saved file in `shared/` reloads the page too.
- `--web-trial=<name>` opens `src/webtrial/page-<name>/` when that folder is there; only `link` and `play` get the link's events alone.
- page/ and page-kit/ are as they were, with their own copies.

### A page

The head loads, in this order: `../shared/kit/facts.js`, `kit.js`, the look (`panel-looks.js`), then `../shared/link.js`, then the page's own script.
Then, in the body:

- `<cs-knob setting="arpGate"></cs-knob>` is a working knob: the synth's value and text, the kit's drag with Shift, the wheel, a double-click back to the default.
- The same for every kit control with a `move()`: cs-knob, cs-fader, cs-slider, cs-readout, cs-amount, cs-pin.
- `cs-switch` with a setting: a lamp sends on or off, a `pair` or `pill` sends its option by its text.
- `cs-button` with a setting: a click flips it, `chosen` shows it on.
- Elements added later (a card's generated knobs, a page's own rows) are bound when they appear, and let go when they leave; a changed `setting=` rebinds.
- `data-link="off"` keeps an element out.
- `data-link-name` makes the element take the synth's name for the setting (a slot's generic knob changes its name with the type); without it the kit's name stays.
- `data-link-idle="off"` keeps the page's own `idle=`; otherwise `idle=` is the synth's idle words, empty while the setting acts.
- A setting that does not exist now gets the class `link-absent` and `idle="not in this sound"`.
- While a drag is held the place on the page is the page's; only the text follows the synth. At the drag's end the synth's place comes back.
- link.js waits for `CS.ready`, so the kit has drawn before anything is bound.

### link.js for a page's own code

All on `window.Link`:

- `Link.ready`: a promise, resolved once connected, or once the made-up synth runs. `Link.live` is true inside CoolSynth.
- `Link.on(id, fn)`: fn gets the entry now (if known) and at each change; returns a function that stops it. Watching is automatic.
- `Link.get(id)`: the entry, or undefined.
- `Link.watch(ids)`: a promise of `{ id: description }`; ids asked in one turn go in one call.
- `Link.unwatch(ids)`.
- `Link.set(id, norm)`: the newest value of each id goes once per animation frame (and at most 50 ms later on a hidden page).
- `Link.setText(id, text)`: a promise of the value the synth took ("-6 dB", "Mono").
- `Link.begin(id)`, `Link.end(id)`: a drag; end sends the last value first. Bound elements do this themselves.
- `Link.reset(id)`.
- `Link.subscribe(topic, fn)`: fn gets the data now and at each change; returns a function that stops it.
- `Link.action(name, args)`: a promise of `{ ok: true, ... }` or `{ ok: false, error }`.
- `Link.onStructure(fn)`: after the settings or the chain changed, once every watched id was described again; fn gets `{ present, absent }`.
- `Link.list()`: a promise of `{ topics, actions }`.
- `Link.bind(el)`, `Link.unbind(el)`: by hand.
- `Link.stats` and `Link.lastReport`: what the page measured.

An entry, as watch gives it:

    { id: "arpGate", name: "Arp Gate", where: "", norm: 0.5, value: 0.5, text: "50 %", idle: "arp off, turn on Arp",
      default: 0.5, defaultText: "50 %", unit: "", min: 0, max: 1, stepped: false }

- `norm` is the parameter's own 0 to 1, the host's, curve included; `value` its plain value; `text` as the panel prints it.
- A stepped setting adds `steps` and, up to 128 of them, `choices`: the text of each step in order. A bool is 2 steps, `["Off", "On"]`.
- `where` is the panel's short place ("A Ladder"), empty for the sound's own settings.
- An id that does not exist now: `{ id, absent: true }`. A slot's generic value its type does not use is absent, and so is End on anything but a Sample.
- The changes that follow carry only `norm`, `value`, `text` and `idle`.

### The calls underneath

Native functions, all on the message thread, for a page that does not use link.js:

- `linkWatch(ids)` answers `{ id: description }`; `linkUnwatch(ids)`.
- `linkSet({ id: norm, ... })`: several at once.
- `linkSetText(id, text)` answers the value.
- `linkBegin(id)`, `linkEnd(id)`: the panel's beginDrag and endDrag, so the host sees one gesture and Undo takes one step.
- A set outside a drag (the wheel, a click) is joined with the one before on the same setting within 300 ms into one undo step, as the panel's wheel (setAsJoinedStep).
- `linkReset(id)`: the panel's resetToDefault, a slot's type's own default.
- `linkSubscribe(names)` answers `{ name: data }`, unknown ones `{ absent: true }`; `linkUnsubscribe(names)`.
- `linkAction(name, args)`, `linkList()`.
- The first pages' `ready`, `pong` and `report` stay: link.js calls `ready` when it is up, answers `ping`, and reports every two seconds with `page: "link"`, so the log keeps its numbers.

Events to the page:

- `link.tick`, at most one a tick (60 a second), only when something changed: `{ values: { id: { norm, value, text, idle } }, topics: { name: data } }`.
- `link.structure`, when a slot's type or the sound's name changed: `{ present: [ids], absent: [ids] }` of the watched ids. link.js then watches every id again.
- Idle words and the structure are looked at four times a second; values every tick.
- Nothing is sent before `ready`. A reload ends the page's open drags, lets go the keys it held, and drops its watches and topics.

### Topics

Sent when they change, the live ones with each new live record:

- `sound`, four times a second: `{ name, edited, kind, program, room, canUndo, canRedo }`.
- `load`, four times a second: `{ voices, voiceLimit, cpu }`, cpu the audio thread's load in percent, as the title bar's reading.
- `chain`, four times a second: `{ layers: [layer A, layer B], master: [6 slots] }`.
  - A layer: `{ letter: "A", empty, sources: [3 slots], filters: [3], effects: [6] }`.
  - A slot: `{ slot: "pA.g1", code: "G1", group: "source" | "filter" | "effect", type: "VA", name: "VA 1", empty, on }`; an empty slot's type is ""; `name` is the card's, numbered where a group holds two of a type.
  - The Amp is not listed; the panel draws it after the filters.
- `meters`, live: `{ a: [l, r], b, fx, out, clip, voices, voiceLimit }`, linear peaks.
- `scope`, live: `{ low: [192], high: [192], who, stage, hz, note }`, -127 to 127 of the window's peak; who 0 none, 1 a voice, 2 a bus; stage 48 the output.
- `keys`, each tick: `{ held: [notes], newest }`.
- `arp`, with each record: `{ layers: [{ on, steps, length, euclidStep, notes, step, stepNotes: [16] }, B], stepNotes: [{ step: 1..16, note, octave }] }`; a step note of -1 follows the order.
- `arpPattern`, each tick: the page of 16 steps the arp plays, as the full view's pattern screen makes it (`arppattern::make`, Euclid's first pick aligned): `{ steps: [{ rest, range, notes, low, high }], low, high, example, playing, page, pages, pattern }`; the notes held, or C E G with `example` true; `playing` the step lit on this page, -1 while the arp is off.
- `chord`, four times a second: `{ on, type, typeText, custom, learning, semitones }`, the notes as the Chord's keys draw them on C.
- `tempo`: `{ bpm, app, clock }`.
- `view`, the panel's views: `{ controls, play, editor, keys, tab: "A" | "B" | "matrix", layer, twoLayers }`.
- `modulators`, four times a second: `{ layers: [{ letter, list: [{ key, name, family, shape, settings }] }, B] }`, the modulators in use in each layer (a routing from them with a destination and an amount, as the Mods lane's tiles); `settings` as in `slot.describe`, the drawn ones `main`, from the settings card's own list (`sources::cardSettings`, Sources.cpp).

### Actions

- `sound.previous`, `sound.next`; `sound.load { index }`, a factory sound loaded whole.
- `sound.init`, the Init sound (the panel's Init); `sound.revert` answers `{ done }`, each layer back as loaded, only while edited.
- `note.on { note, velocity }` (velocity 1 to 127, 100 by default), `note.off { note }`, `panic`.
- `slot.setType { slot: "pA.g1", type: "Sample" }` answers `{ changed, words }`, the MCP's words.
- `slot.describe { slot }`: a slot's description for the Synth view page (see there); "pA.amp" and "pA.eg" are the envelopes.
- `slot.clear { slot }` answers `{ cleared, words }`: the card's ×, as the panel's (`clip::clear`).
- `view.set { view: "play" | "synth", layer: "A" | "B" }`, either or both: the panel's Play or Synth (`Board::showPair`) and its layer tab (`showTab`, B only with two layers); no panel open answers an error.
- `arp.setNote { step: 1..16, note, octave }` (note -1 gives the step back to the order), `arp.clearNotes`.
- `undo`, `redo` answer `{ done }`; `tempo.set { bpm }`.
- Adding one is a line in `LinkBridge::addActions`: a name and a function from the JSON arguments to the JSON answer. A topic is a line in `addTopics`, with its rate.

### The made-up synth

- link.js loads `shared/link-fake.js` when no CoolSynth is there; it answers the same calls and sends the same events.
- Every setting of the kit's facts (`facts/settings.json` through `kit/facts.js`) works: name, range, default, choices, a text in its unit.
- The texts are near the synth's, not the same.
- The sound is VA, Ladder, Amp and Chorus on layer A with Reverb on the master; a slot without a type has its values absent, and slot.setType changes it with a structure event.
- Meters and scope are a slow sine; note.on fills keys; layer B's settings are idle, the arp's while the Arp is off.
- A slot's generic knobs take their type's name, range and choices from `facts/modules.json`; slot.describe answers from its cardKnobs and restKnobs, slot.clear and view.set work, and each sound has a few modulators in use.
- Juno Pad and Deep Field (sounds 3 and 4) have a layer B; Init and Revert work; Rotate and the loops are idle while Euclid is off, the Chord's settings while it is off; the chord topic's notes follow the Chord knob.

### What came from the MCP server

- The lookups are the MCP's own, moved into `src/mcp/SynthLookups.cpp` and called by both: the setting by id, its text, the set as one change, set_slot_type's change of type and its words.
- `settingInUse` is new there, from the rule the MCP's get_sound already followed (End only on a Sample) and the slot parameter's own `isUsedByCurrentType`.
- Names are `settingNameOf`, as list_parameters gives them; idle words the panel's `idleOf`, as get_sound's.
- The MCP's answers did not change.

### Left out

- The panel's own MCP views (read_screen's names, click by name): they read the C++ panel, which a web page replaces.
- Live per-slot traces, envelope places and the modulation sources' values in the live record: easy to add as topics, not needed yet.
- The sound list (rooms, kinds, search) and saving, renaming, the browser: only previous, next and load by index.
- A sound load is seen by its name; loading the same sound again gives no structure event.
- The keyboard: as before, the page takes the keys while it has focus.

### Checked so far

- Online, how others do it: JUCE's own advice is one generic channel of events and native functions rather than a relay per control ([forum](https://forum.juce.com/t/the-new-webbrowsercomponent-and-valuetrees/61061), [WebSliderRelay](https://docs.juce.com/master/classjuce_1_1WebSliderRelay.html)); the newest value per animation frame wins ([Nolan Lawson](https://nolanlawson.com/2019/08/11/high-performance-input-handling-on-the-web), [EffeTune](https://frieve-a.github.io/effetune/docs/plugin-development.html)), with a timer as well since a hidden page draws no frames.
- A stand-in DOM run of link.js with the made-up synth under Node: binding, a drag and its echo, double-click, a switch, idle words, an element added and removed, topics, a slot's type change and the structure event, setText, actions.
- Not yet run in the app.

## The Play view page

The app's whole Play view as one page from the kit's parts, on the link: `src/webtrial/page-play/`, started with `CoolSynth.exe --web-trial=play` (a window 1280 by 900).
It opens in a plain browser too, on the made-up synth.
It follows the kit's parts, spacing and Ice look, and panel.html where that lays a part out; it does not copy the app's pixels.

### What is on it

- The title bar: the logo; Layer A and Layer B; Play, Synth and Matrix; the tempo; undo and redo; the voices and CPU reading; Panic; the gear.
- The top card: the chain with the scope; the four faders with their meters; the low row.
- The low row with one layer: two lines of small knobs, layer A's own settings as the app's (Brightness to Unison); with two layers Brightness and Space as sliders.
- At its right the sound, previous, name and next, then Init, Save and Revert.
- The Arp lane: Arp, Plays (A, B, A+B), Hold, Div, Pattern, Oct, Gate, Swing, Chance, Euclid, Rotate, the trigger loop and the note loop with their upright captions, and the pattern's picture at its right.
- The Chord lane: Chord, Learn, the Chord knob, Strum; its › makes it wide with its keys, the chord on C lit and its root marked.
- The Layer lane, with two layers: Output, Range, Voices and Layers cards for the layer picked in the title bar.
- The hint line, the kit's: the name and value of what the pointer is on.
- The keys, from C0, played with the mouse.

### What is live

- Every knob, fader, slider and switch, by its `setting=` alone, with the synth's idle words.
- The page's states follow the synth: one or two layers, Arp off pale, Rotate and the loops pale while Euclid is off, Chord off pale, the sound edited (Revert and Save's lamp), a slot switched off greyed in the chain.
- The chain, meters, scope, the sound's name, the tempo (drag it, double-click for 120), undo and redo dimmed when there is nothing to do, Panic, the reading.
- Previous, next, Init, Revert.
- The pattern's picture, its step playing lit.
- The chord's keys, from the chord topic.
- The keys: a press sends note.on, louder the lower on a key; a drag glides from key to key; held keys light from the keys topic, the synth's own too.
- Layer A or B in the title bar swaps the Layer lane's settings; it follows the app's picked layer when that changes. The Layers card's Split is layer B's Low key in Split mode, the velocity split otherwise, as in the app.

### What is still

- Save: it opens a dialog in the app; drawn, dim, its lamp lit while edited.
- "+ Layer B" with one layer: adding a layer is the app's.
- Matrix: dim, its view is not on the page.
- The sound's name: no list opens. The gear, the wheels.

### Left out

- The Arp's and the Chord's full views, the layer's big screen (the low row's More), the sound list and browser, Preferences, About, the MiniLab marks, the Controls and Keys buttons and the Arp button of the title bar (the Arp lane has its switch).

### The link additions

- Topics `load` and `arpPattern`; `canRedo` in `sound`; actions `sound.init` and `sound.revert` (see Topics and Actions above).
- The play page gets the link's events alone, as link does.
- The made-up synth: two sounds with a layer B, Init and Revert, the Euclid and Chord idle words, the chord's notes, the two new topics.

### Files

- `index.html`: the parts; `style.css`: the page's layout.
- `page.js`: the synth's state as the panel's states (`layers`, `arp`, `euclid`, `chord`, `edited`, `layer`, `view`), for when= and the CSS.
- `titlebar.js`, `topcard.js`, `arp.js`, `chord.js`, `layer.js`, `keys.js`: only what is not a setting, one file a part.
- Lines: index.html 192, style.css 96, page.js 59, titlebar.js 59, topcard.js 105, arp.js 57, chord.js 26, layer.js 22, keys.js 74; 690 in all.

### How the Synth view plugs in

- The title bar and the top card are shared; each view is a `<div class="view" data-view="...">` under the top card, shown by the panel's state `view` (`when="view:play"`).
- The Synth view is beside it as `<div class="view" data-view="synth" when="view:synth">`, its scripts in the list in the head.
- Its button has `sets="view:synth" follows="view:synth"`; page.js follows the view topic and sends view.set when the page's view or, in the Synth view, its layer changes.

### Checked

- Node's syntax check on every script.
- A stand-in DOM run under Node with link.js and the made-up synth: every element bound and none absent; one and two layers; Arp, Euclid and Chord on and their idle words; a drag; Revert; a key and its light; the chord's notes and the wide card; layer B's settings; Split's setting by mode; Init; the views.
- Not run in the app or a browser yet.

## The Synth view page

The app's Synth view (its Editor) for the picked layer, on the same page as the Play view: Synth in the title bar opens it, Play goes back.
It runs in a plain browser on the made-up synth too, type changes and adding and clearing included.
It is built from three generic parts and data: a strip (a lane), a component (a module type) with its views, and a small table of pictures.
It follows the kit's cards, lanes, spacing and Ice look; it does not copy the app's pixels.

### What is on it

- Sources with the Amp env beside it, Filters with the Filter env, Fx with the Master fx, then the Mods strip the whole width.
- Each filled slot is a card: its type's name in its group's colour, its on/off dot, its × on hover, its main settings as knobs, upright switches or a chooser.
- The type's name opens a menu of the types that slot takes (the Filters strip in two columns, Filters and Shapers); a pick is slot.setType.
- A "+" tile ends Sources, Filters, Fx and Master fx while a slot there is free; its menu adds a type in the first free slot.
- Ladder, SVF and Diode draw their curve from Cutoff, Resonance and Mode; the envelopes draw their shape; both follow the knobs live.
- The Mods strip: a tile for each modulator in use in the layer (a routing from it with a destination and an amount); the chosen one's settings as a card under the tiles.
- Layer A or B in the title bar picks the layer shown, and the app's layer tab follows.
- Play, Synth and the layer follow the app's view both ways (the view topic and view.set).
- Every strip but Mods folds to its name strip by the eye at the foot of the name strip, and opens again; the fold is kept per strip while the page lives.
- Mods has the designer's eye button at the start of its tiles instead: it hides and shows the chosen modulator's card, the tiles stay.
- A setting of two or three choices is an upright switch, its words shortened ("C + P" for Cutoff + Pitch, as the panel); three take a 60 wide column; more choices are a chooser.
- The master effects' "+" carries its words only while the strip is empty, as the designer's.

### A strip and its description

- strip.js makes one kit lane (`cs-lane`) from a description; the Synth view's strips are the list `STRIPS` at the top of synth.js, seven lines.
- A description: `id`; `title`, the words on the name strip; `kind`, the kit's lane kind for its colours and width; `part`, for the hint line.
- `holds` says what is in it: `slots` with `group` (sources, filters, effects, or the fixed slots amp and eg), `master`, `modulators`, or `html` with the content as an HTML string.
- `add` gives it a "+" tile, `{ head, words }`; its menu offers the types the synth names for that strip's slots.
- What fills a strip is its holder's: synth.js the slots and the master effects, mods.js the modulators; an html strip's controls are bound by link.js like any other.

### A component and its views

- component.js holds one component part: a module type described once, drawn in a view chosen by name, `SynthComponent.make(description, "card", options)`.
- Only the card view is built. Its place is the table `VIEWS` in component.js, `{ card: { element, wire } }`.
- A later worker adds `tile` (the chain's tile), `wide` (the card with all its settings) or `big` (the full view) as another entry there, or with `SynthComponent.addView`, without touching the description or the card.
- Asking for a view that is not built says so and names the views there are. The chain's tiles stay the kit's own `cs-chain`.

### How a card is made from a description

- The description comes from the synth: `slot.describe`, built in LinkBridge.cpp from the panel's own tables.
- Those tables: the card's settings and their order from `mainKnobs::settingsOf` (MainKnobs.cpp), the type's name from `names::shownType`, the card's name from `names::nameOf`, the types a slot takes from `pv::offersType`, a setting's value and words from the MCP's lookups (SynthLookups).
- In a plain browser the made-up synth answers the same shape from the kit's facts: modules.json's cardKnobs, restKnobs and sourceExtras, and settings.json.
- A description: `{ type, name, group, settings: [{ id, name, wholeName, main, control, choices }], types: [{ name, head }] }`.
- `control` is `knob`, `switch` (an upright switch, with its `choices`) or `chooser` (a sample or file chosen from a list, never turned).
- The card shows the `main` settings in their order, each bound by its `setting=`; the modulator's card shows all of its settings.
- Nothing in script names a type, outside the picture table: a new module type appears with no page work.
- A card is made again only when its slot's type changes, or when a structure event finds the same type described with other settings; the other cards stay, a drag in them held. A name that changes ("VA" to "VA 1") is set on the card in place.

### Giving a type a picture

- pictures.js has the table `PICTURE_OF`, a type's name to a drawing, and `DRAW`, each drawing with the setting names it reads.
- A type's picture is one line in `PICTURE_OF`; a new kind of drawing is one entry in `DRAW`: the names it reads and a function from their values to a path in a 68 by 70 box.
- The card draws it through the kit's own picture (its `path=`) and redraws it once a frame while those settings move.

### What moved in the Play view and what did not

- Nothing moved. The Arp, Chord and Layer lanes stay the hand-written lanes of index.html.
- They are the kit's closed lanes, with a label on top and no upright name strip; the eye's place, the foot of a name strip, is not there.
- arp.js, chord.js, layer.js and style.css find their parts by id and class inside them, and the Chord's › widens its lane by a panel state.
- Moving them is an `html` strip each with that content and those classes, and a look for a closed lane's fold; not done, to keep the Play view as it is.
- The title bar, the top card, the hint line and the keys stay hand-written.

### The link additions

- Actions `slot.describe`, `slot.clear` and `view.set`; topic `modulators`; `name` in the chain topic's slots (see Topics and Actions above).
- Sources.cpp: the modulator row's list of settings moved into `sources::cardSettings`, which the row and the link both call.
- The made-up synth: generic knobs from modules.json, the descriptions, clear, view.set, the modulators; slot.setType now takes a shown name, refuses a type the slot does not take, and resets the slot's values.

### Left out

- Big screens and full views, the wide and big views, drag to reorder, growing and folding cards (the cards are `nofold`; a strip folds whole).
- Modulation routing, dragging a source onto a knob, the rings of modulated values, the LFO editor, the modulators' "+".
- The sample screen and the browser; a chooser opens a plain list of its choices.
- The Matrix, copy between layers, the Layer lane of the Synth view (Output, Range and the others are in the Play view), the card's › and its arrows.
- Two strips of a row share it: one whose cards and "+" do not fit takes the room it lacks from the other while that one keeps its own (synth.js); only cards that fit in neither scroll sideways, where the app grows its lanes.

### Files and lines

- component.js 126, strip.js 63, pictures.js 65, synth.js 145, mods.js 53; 452 new.
- index.html now 198, style.css 124, page.js 66, titlebar.js 59.
- LinkBridge.cpp 170 more lines, LinkBridge.h 4; link-fake.js 119 more, 11 less; Sources.cpp 78 more, 70 less (the move), Sources.h 4.

### Checked

- The app built (CoolSynth_Standalone, Debug) with the C++ changes.
- Node's syntax check on every script.
- A stand-in DOM run under Node with link.js and the made-up synth, the Play view's checks first, then: the view switch both ways; each strip's cards from their descriptions, bound and none absent; the filter curve and the envelope drawn and redrawn by a knob; a type change from the head's menu with the other cards kept; a "+" adding VA 2 while VA 1 stays the same card; the dot; the ×; a Sample's chooser and its list; the Mods tiles and card; layer B's cards and modulators; a strip folded and opened with its cards kept; an html strip bound; a view not built refused.
- Not run in the app or a browser.

## The designer's styling

The Play and Synth page wears the designer's values over the kit's Ice look in one stylesheet, `src/webtrial/shared/designer.css`, loaded by page-play after the kit's CSS and style.css.
`kit=1` in the address leaves it out, to compare with the plain kit look; the kit's copies are not edited.
Read 25 December 2026, as text, from the designer's canvas export of that day, `docs/design/mockups/simplified-layout-5/`; no value is taken from a picture any more.

### Which of his files count

- His README and canvas.json name every drawing but mark none as current or old.
- Consolidate and Draft1 are his whole layouts and agree with each other in every part's recipe; they count as his design, Consolidate the newer.
- Encoder test, Raised button test, Raised pill button test and the five fader files are tests and variations; IceClosed and IceClosedCompact are an older layout (the Always strip, Macros, Sounds); DraftDark is the dark look.
- New in that export: ChordLearn (Learn beside the Chord knob, way 3 chosen), ModHide and ModHideTall (the Mods strip's Hide and Show; ModHideTall is the later one, its way 4 chosen), TitleSix (six title proposals).
- Against the 19 December export (`simplified-layout-4`), only Consolidate changed in its markup: Learn beside the Chord knob, the Mods eye button, a dot on a card's power dot while something moves its settings, the unpin × at the top, the lanes named "Fx" and "Master fx", Offset moved into the Arp's first knobs.
- The other files differ only in where their runtime scripts sit, and Draft1, DraftDark, IceClosed and IceClosedCompact also link a fonts file; none of that reaches the page.
- The kit was drawn from his earlier files, so most parts already had his values: knobs, cards, card names and dots, pictures, chain chips, scope, the faders with their window meters, title bar buttons, inset plates, joined buttons, the Ice colours.

### Taken over

- Lane name tabs: his two soft shadows (Consolidate, Draft1).
- Add tiles: a whole pixel's dashed #5d6d78 line, not the kit's half-pixel one; the master tile as wide as its words, 31 either side (Consolidate, Draft1).
- Modulator tiles: corners of 6, "+ Add modulator" keeps 8 (Consolidate, Draft1, ModHideTall).
- Upright switches of two: their words in a column 34 high beside the 38 pill (Consolidate, ChordLearn).
- Learn by the Chord knob (ChordLearn, way 3): the kit's Ice already had its cap, dot, line and all three states' colours, the listening line #2f9fd6 included; only the dimmed name differed, now #9aa8b1.
- Mods Hide and Show (ModHideTall, way 4): an eye with an arrow on a light button 44 by 44 before the first tile; the kit's own eye button, its colours pinned, no longer turned off on this page. Its values were the kit's already.
- His rule for the master effects' "+": words only while empty (Consolidate's script).

### Not taken over, and why

- Fader caps: Consolidate and Draft1 draw them dark, his fader files (Fader layout, slot and readout, marks) light; they disagree, the page keeps the dark one.
- Fader marks: Fader marks draws ticks either side of a 91 long groove, a long 0 dB tick and a fixed amber zone, against Consolidate's 79 long filled groove; they disagree, unchanged.
- The knob of Encoder test (a white collar round a dark cap) disagrees with Consolidate's knob, which the page has; unchanged.
- Section colours: he draws the Mods and LFOs light blue, the envelopes #b9a8ff and the step sequencer #ffd166; the app's colours for meaning (interface-v3.md: Mods yellow, envelopes purple, the sequencer lime) stay.
- The title: his word mark is set in TT Racing; the page keeps the kit's picture and its own fonts (Inter, JetBrains Mono), and no font of his is copied or loaded. The six title proposals are left alone.
- The sound's name 270 wide (his) does not fit the low row beside the one-layer knob grid; the page keeps 220.
- His layout places Layer A, B, Matrix and the view switch in the low row and the faders' plate differently; the page keeps the app's layout.
- "+ Add modulator" and the Matrix button under the modulator's picture: the page has neither (adding a modulator is not on the link); the add tile's style is set for when it comes.
- The Raised button and pill tests are drawn in a warm grey that no other drawing uses.
- Learn's line: ChordLearn draws it from the cap's right edge, Consolidate starts it 4 inside the cap and ends it 4 further into the knob's column; they disagree, the page keeps the kit's (from the cap's edge, 19 long).
- The modulator tiles' picture: drawn 90 by 18 in ModHide, ModHideTall and Consolidate, the kit's look has 90 by 16 (a look measure, not this stylesheet); unchanged.
- Consolidate's other changes (the driven dot, the unpin × at the top, "Fx" and "Master fx", the Arp's Offset) are not parts this stylesheet styles; left to the page's own work.

## Known limits

- The keyboard: a web view takes the keys while its window has focus, so the panel's computer keys (KeysRow) and the space bar do not play the synth then. Not solved in the trial.
- The meter peaks are shared with the panel: both read the same records, so each meter shows the loudest of what reached it since the last record.
- Undo: a move on the page is a host gesture on the parameter; whether the panel's Undo takes it was not checked.
- The fonts fall back to Segoe UI and Consolas: the first page does not load Inter and JetBrains Mono (the kit version does).
