# The web editor: CoolSynth's screen as a web page

Since 0.36.0 the page is CoolSynth's only editor, in the app and in every plugin format (D684, D685); the C++ panel is deleted.
It is HTML, CSS and JavaScript inside JUCE's WebBrowserComponent: WebView2 on Windows, WKWebView on the Mac, WebKitGTK 4.1 on Linux.
This file began as the notes of a trial that showed the panel's top strip as a page in a second window, to feel how fast a web UI can be changed. The trial's sections are kept as its history; where they name a build option, a second window or the panel, the sections Build and start, The web editor in the plugin and Removing the panel say what is true now.

## What the first trial page showed

- Layer A's chain (and B's when it plays), each filled slot a tile in its group colour, then the master effects.
- A scope on a canvas: the trace the live record holds, which is the stage the panel's scope asked for (by default the newest voice after its Amp, the output while a tail rings).
  - The trial does not ask the engine for its own stage: the engine has one scope, and asking would change the panel's.
- The four faders (Layer A, Layer B, FX, Volume), each with its level meter and its value as the parameter prints it.
  - Volume is the plain Master parameter; the panel's Boost above its top is left out.
- The low row: Brightness, Space, Glide and Pan (layer A's) as knobs, and the sound's name with previous and next.
- The panel's knob behaviour: drag up and down (180 px the whole travel, 800 with Shift), double-click resets to the default.
- A line at the foot with what the page measured.

## Files

- `src/screen/page-play/`: the page the editor shows, the Play, Synth and Matrix views (see The Play view page and The Synth view page below). It and `shared/` are the only pages built into the program.
- `src/screen/page/`: the first trial page; it and page-kit and page-link now open only in a plain browser, on the made-up synth.
  - `index.html`, `style.css` (the Ice colours as variables at the top), `strip.js`.
  - `juce/index.js`: JUCE's own frontend library, copied from `external/JUCE/modules/juce_gui_extra/native/typescript/webview-interop/dist/`.
- `src/screen/page-kit/`: the same strip from the prototyping kit's parts (see The kit version below).
- `src/screen/page-link/`, `src/screen/shared/` and `src/screen/LinkBridge.cpp`: the strip through the general link (see The link below).
- `src/screen/ScreenView.cpp`: the view the editor shows: the web view, the bridge, the keys and the measurements.
- `src/screen/WebEditor.cpp`: the editor of the app and the plugins; `src/screen/HostKeys.cpp`: keys to the host's window (see The web editor in the plugin); `src/screen/WindowPicture.cpp`: the MCP server's screenshot of the window; `src/screen/host/ScreenHost.cpp`: the test host (see The test host).
- `src/screen/Screen.cmake`: the WebView2 package (Windows) and the zip of the pages built into the program.

## Build and start

- The normal build has the web editor: there is no option for it, and the app and every plugin show the Play view page.
- The pages are a zip built into the program (`Screen.cmake`), so a change to a page needs a build to reach a shipped program.
  - Each file is unzipped once per process and kept for every view and load. JUCE sends only its Content-Type, so each file's address carries a key, the version and the zip's build in the app (`v=` from ScreenView), the time from disk or the preview server: an old build's files are never taken, and an edit always shows.
  - The Play view page writes its files in one go: the kit's three scripts run first, the page's own are deferred and run in order; the kit loads only the font files the looks use (the WOFF2).
- Two switches in the environment, for a developer:
  - `COOLSYNTH_WEB_PAGES=<full path of a checkout>` reads the pages from that checkout's disk instead, and a saved file reloads the page.
  - `COOLSYNTH_WEB_LOG=1` writes the log files and their timing lines (see The log); without it none is written.
- The test program's group Link tests the bridge (`tests/LinkBridgeTests.cpp`): `COOLSYNTH_TEST_ONLY="Link:"`.
- The old switches `COOLSYNTH_WEB_TRIAL`, `COOLSYNTH_WEB_TRIAL_DIR`, `COOLSYNTH_WEB_EDITOR`, `COOLSYNTH_PANEL_EDITOR` and `--web-trial`, and the `build-webtrial` folder, are gone; the sections below that name them are the trial's history.

## Changing the page

- Start the app with `COOLSYNTH_WEB_PAGES` naming the checkout, edit a file under `src/screen/page-play/` or `shared/` and save: the page loads again within a quarter of a second, no build.
- Open a page's `index.html` in a plain browser from a local server to see it with no synth, on the made-up synth (`shared/link-fake.js`).
  - A local server is better than a file link, though the page works from a file too (it imports JUCE's library only inside the app).

## How it talks to the synth

- JUCE's own bridge throughout:
  - each control a `WebSliderRelay` tied to its parameter by a `WebSliderParameterAttachment`, both ways, with the drag as one gesture;
  - native functions the page calls: `ready`, `stepSound`, `resetParam`, `pong`, `report`;
  - events to the page with `emitEventIfBrowserIsVisible`: `frame` (meters and scope), `param` (a value's text from the parameter), `strip` (the chain and the name), `tables`, `ping`.
- The page's 0-to-1 drag is turned into the parameter's value through a table of 129 points of the parameter's own curve, which C++ sends at ready.
  - JUCE's slider state knows only a range's start, end and skew, and our parameters may have curves of their own.
- Nothing is sent before the page calls `ready`; a reload stops it until the next `ready`, and the attachments are made at ready and dropped at a reload.
- WebView2 is chosen explicitly, gets its own user data folder (`%TEMP%/CoolSynth-webtrial`, the old name kept so older installed versions share it), and only our own pages may load.
- A computer without the WebView2 runtime gets a notice in the window and in the log, not JUCE's silent fall back to the old Internet Explorer control.

## WebView2

- The headers and the static loader come in Microsoft's NuGet package `Microsoft.Web.WebView2` 1.0.3485.44, the version JUCE 9.0.5 names.
- No NuGet client and no installer: CMake fetches the package once from nuget.org into the build folder's `nuget/`, checks its SHA-256 and unpacks it, and points `JUCE_WEBVIEW2_PACKAGE_LOCATION` there.
- The loader is linked statically (`NEEDS_WEBVIEW2`, `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING`), so there is no loose `WebView2Loader.dll`.
- The runtime is part of Windows 11; on Windows 10 it may need installing (Microsoft's Evergreen runtime). The installer looks for it as Microsoft documents (the `pv` value under `EdgeUpdate\Clients\{F3017226-...}`, per machine and per user) and, where it is missing, shows a page with Microsoft's download address; it downloads nothing.
- A process whose environment sets WebView2 options (`WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS`, `WEBVIEW2_BROWSER_EXECUTABLE_FOLDER`, `WEBVIEW2_CHANNEL_SEARCH_KIND`, `WEBVIEW2_RELEASE_CHANNELS`) gets a user data folder of its own, `CoolSynth-webtrial-<hash>`: WebView2 refuses a process whose options differ from those of the browser process already on a folder (`ERROR_INVALID_STATE`). With none set, every view shares `CoolSynth-webtrial` as before. Options set by registry policy are not seen.

### A page that does not start

- JUCE reports one failure only: `areOptionsSupported` says no when WebView2 is missing. It drops WebView2's later errors (the environment's and the controller's callbacks) and paints the browser white; on Linux a missing WebKitGTK is silent too.
- So the view waits for its page's first `ready`, from when it first shows: one timer of `pageStartLimitMs` (10 s), stopped at ready. When it ends first, the browser is hidden and a plain JUCE notice takes the window: what happened, what to do on this system (the WebView2 runtime's address; the WebKitGTK 4.1 packages; close other programs that use CoolSynth and reopen), and the log file. The synth plays on. A ready that comes later takes the notice away.
- The missing runtime shows the same notice. Both write their line to `%TEMP%/CoolSynth-webeditor/<program>-<process id>.txt` (the temp folder elsewhere) even without `COOLSYNTH_WEB_LOG=1`.
- `COOLSYNTH_WEB_NO_START=1` in a test copy's environment: the page is never loaded, so the notice shows after the wait. The group Link tests it without a window (`ViewSettings::withoutWebView`, `stepPageStart`).

## The Mac and Linux

- The same option builds there with the system's web view (WKWebView, WebKitGTK); the NuGet part is Windows only.
- Linux needs `libwebkit2gtk-4.1-dev` and `pkg-config`; `NEEDS_WEB_BROWSER` links it and sets JUCE's `JUCE_WEB_BROWSER` to our own value.
- The test host (CoolSynthScreenHost) and the host keys are Windows only; elsewhere the page's unused keys stay in the web view.
- In the app the web view takes the keys from JUCE's key state, so the computer keys play from the page's own key down and up there (`holdFromOutside`).
- The Mac and Linux workflows and the release build the page with everything else (the trial's own workflow is deleted); the Linux packages depend on WebKitGTK 4.1. Neither web view has been run on a real machine yet.
- Logic runs an Audio Unit in a process of its own; the editor there is untried.

## Measuring

- The log (see Build and start: `COOLSYNTH_WEB_LOG=1`, `%TEMP%/CoolSynth-webeditor/<program>-<process id>.txt`), a line a second:
  - the frame events C++ sent per second (a 60 Hz timer, one event a frame when the live record has a new one);
  - the time from a parameter's change to its `param` event being sent (at once on the message thread; from the audio thread, after the hop to it);
  - the round trip of a `ping` event to the page and the page's `pong` call back, halved a fair estimate of one way;
  - every two seconds the page's own report: frames received per second, canvas draws per second, and the round trip from a drag's move on the page to the parameter's `param` event coming back.
  - the link's ticks of the second: their count, average and worst in microseconds (`link ticks: 60, average 440 us, worst 1200 us`).
- With the log on, the app opens the page with `log=1`, and the page times each view switch, layer switch and sound load: from the click or key that caused it to its settled frame (the last frame of 25 ms or more before six shorter ones), with the native calls and events it sent meanwhile (page.js). `timing=1` does the same in a browser (`Link.lastTiming`).
- Those lines and the tick line go to the flight log too, where the MCP server's `read_log` shows them: `web view play: ms, native calls (120, 1)`, `web layer B: ms, native calls (…)`, `web sound load: ms, native calls (…)`, and a line a second `web link tick, avg and worst us (440, 1200)`.
- C++ cannot time the page's receipt of an event on its own clock, so the one-way times are halves of round trips.
- Results of the first run (25 December, Debug build, Windows 11, a 144 Hz screen):
  - C++ sent 58 to 59.5 frame events a second and the page received 58.5 to 59.5.
  - The page drew 143 to 145 times a second, the screen's own rate.
  - A `ping` round trip took 0.25 to 1.7 ms, mostly about 0.35 ms.
  - From a parameter change in the synth to its event being sent took 0.05 ms.
  - A changed file in the page folder had the page loaded again and ready within the same second.
  - Not measured: the round trip of a drag on the page, since nobody dragged during the run. The owner tried it by hand and found it very snappy.

## The kit version

A second page, `src/screen/page-kit/`, shows the same strip built from the prototyping kit's parts, to see how far the kit carries.
It was started with `CoolSynth.exe --web-trial=kit`, which is gone; it now opens in a plain browser only.
A saved file in page-kit reloads the page as in the first one, and it opens in a plain browser on the same made-up data.

What came from the kit as it is:

- `kit/kit.js`, `kit/kit.css`, `kit/facts.js` and `kit/panel-looks.js` are unchanged copies of `docs/design/prototyping/kit/` at commit 0021ac3c (the kit of 0.35.1, `CS.version` 1.0); `kit/fonts/` holds the eleven font files the look loads, with their licences.
- The look is the kit's `panel-ice`, with the designer's Inter and JetBrains Mono; the page opens in Studio, the default look since 1.0.0-rc.1's feedback.
- The chain is `cs-chain variant="line"`, the scope `cs-scope variant="lock"`, the faders `cs-fader variant="lettered"` in `cs-faders`, the four knobs `cs-knob` bound to their settings, the sound's name the kit's `.cs-seg`, `cs-button.cs-arrowkey` and `.cs-soundname`, all on `cs-face`, `cs-box` and `cs-plate`.
- The kit's own drag, Shift and wheel move the controls. The link's pages give them the panel's numbers (the `knobs` topic: 180 px for the whole travel, 800 with Shift, a wheel notch 1/50) through the panel's `drag-px=`, `fine-px=` and `wheel-step=`; without them the kit's 200, 2000 and 1/100.
  - A drag keeps its own place from the press, so a value coming back mid-drag never moves it. A stepped one's press stands in the middle of its stop.
  - A drag ends at its release, at a lost pointer capture, or at a move with the button up (let go outside the window): a pointer passing over later moves nothing.
  - The MCP server's drag (screen.js) keeps a press's pointer capture as the browser does for a hand, so a knob dragged past its own box goes on moving. Its moves come in one frame, so one drag sends one value.
  - A stepped setting (a choice, Voices, Oct, Semitone) stops at each value for an equal share of the travel, at least 12 px a stop up to 32 stops (the Voice LFO's Shape 20 px). A wheel notch moves whole stops, one at least.
  - A held control is never taken out of the page: a card, Matrix row, pinned knob or a large view's controls that would be made again, or a large view whose picture went (an LFO at S&H), waits until it is let go (link.js `held`, `afterHold`). `python tools/held_knob_check.py` drags and wheels seven knobs on the stand-in with a note held (a modulator card's, a source card's, the Arp row's, a large view's, Voices, Oct, Semitone).
- The page measures one way, right in every web view (D724; kit.js `boxOf` and `seenBox`, for the page's files `Box.own(el)` and `Box.seen(el)`), never with a bare getBoundingClientRect. There are two kinds of pixel: an element's own, which its styles are in, and the window's, which the pointer is in and the page's zoom scales. `Box.own` is an element's box in its own pixels, for whatever becomes a width or a place; `Box.seen` its box in the window's, for whatever is set against the pointer (a key's loudness by where it is pressed, the Arp's bars, a picture's handles, the MCP server's boxes and clicks). getBoundingClientRect answers with the zoom in it, but WebKit before Safari 26.4 without it, and that WebKit has no `currentCSSZoom` either; which it is, is seen on the body, whose width is known both ways.
- A part put at the pointer or on another element takes its place from `Box.room(el)` (box.js, 30 December): the pointer's point and an element's box in the px the part's left and top are written in. A dragged modulator's label and line, a dragged card with its dashed place and mark, the pop-up hint, `Box.place` and the wheels use it; a new one does too. It reads the boxes as `Box.own` does, so also those of Safari before 26.4, which come without the zoom ([Safari 26.4's release notes](https://developer.apple.com/documentation/safari-release-notes/safari-26_4-release-notes)).
- A picture drawn at its box's size is out of the flow (`position: absolute`), so it never sizes that box (D724). WebKit before 26.5 counts such a svg at its width over the page's zoom: below a zoom of 1 the Arp window's picture made its box wider, was drawn again at that width, and so on without end, until the lens was a sliver. The Arp window's width is `--arp-window-w`.
- `python tools/window_size_check.py` opens the Play view with its fit as inside CoolSynth, drags the window through many sizes and lets go: the whole title bar inside the window, the gear opening Preferences, the lens as wide as at full size, a key's loudness. It runs in Edge, in Edge with the older WebKit's boxes, and in Playwright's WebKit where that is installed; the text and the svg above need a real older WebKit (Playwright 1.55's is 26.0).
- No text is selected on the page: `user-select: none` always with `-webkit-user-select: none` before it, the only form Safari's web view knows before 27.3 ([MDN's browser data](https://github.com/mdn/browser-compat-data/blob/main/css/properties/user-select.json)). Without it a drag on the Mac selected the page's words.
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
The proof is `src/screen/page-link/`, started in the trial with `--web-trial=link` (gone; a plain browser only now): page-kit's strip, every knob and fader bound only by its attribute, an Arp Gate knob added by one line of HTML, the chain drawn from the chain topic.
It opens in a plain browser too, on a made-up synth.

### Files

- `src/screen/LinkBridge.cpp` and `.h`: the C++ half, in every build.
- `src/screen/shared/`, served to every page as `/shared/`:
  - `link.js`, the binder; `link-fake.js`, the made-up synth, loaded by link.js itself when no synth is there;
  - `kit/`, the kit's copies (as page-kit's: kit.js, kit.css, facts.js, panel-looks.js, the fonts), unchanged but for the slider: its groove, fill, ticks and cap are placed in shares of its travel, so a page can widen it (at the kit's 76 they land where they did);
  - `juce/index.js`, JUCE's library.
- A page names them `../shared/...`: in the app that is `/shared/...`, and the same path works from a file or a plain server at `src/screen/`.
- The looks' pictures (panel-title.png, the lane's pattern) stay in `docs/design/prototyping/kit/`, uncopied: the Play page sets the looks' `base` to `../../../docs/design/prototyping/kit/`, which the app serves from the checkout (ScreenView.cpp) and a plain server rooted at the checkout or above has; a server rooted at `src/screen/` does not.
- A saved file in `shared/` reloads the page too.
- The editor always opens `src/screen/page-play/`; the trial's `--web-trial=<name>`, which opened another `page-<name>/`, is gone.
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
- A press that moved nothing is not drawn again at its release, so the browser fires its click and a double-click resets (0.40.0; before, the drawing at each release took the pressed part away and no double-click came).
- `data-link-moves="<action>"` on a knob sends its drag to that action instead of the setting (`{ phase: "begin" }`, `{ norm }` once a frame, `{ phase: "end" }`; a double-click `{ phase: "reset" }`); its value and text still come from `setting=`. The Layers card's Split uses it in Split mode; a setting whose description carries `moves` (Volume's `volume.travel`) goes the same way with no attribute.
- A knob letters the whole text where it fits its value's place, else the entry's `short`, else its place cuts it with an ellipsis (page-play's style.css).
- `data-link-name` makes the element take the synth's name for the setting (a slot's generic knob changes its name with the type); without it the kit's name stays.
- The hint line says the entry's `hint` over a bound element, and again while it is dragged; a right-click opens its menu (`Link.menu`), Ctrl-click types a value on its value line (`Link.type`). A value control types at the release of a Ctrl press that moved nothing, not at a click: the release draws the control anew, which takes the pressed part out of the page, and a browser then fires no click.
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
- `Link.unwatch(ids)`. An id nothing uses is let go in the next task, all such ids in one call; one bound again before then (a card made anew) keeps its value, with no watch.
- `Link.set(id, norm)`: the newest value of each id goes once per animation frame (and at most 50 ms later on a hidden page).
- `Link.setText(id, text)`: a promise of the value the synth took ("-6 dB", "Mono").
- `Link.begin(id)`, `Link.end(id)`: a drag; end sends the last value first. Bound elements do this themselves.
- `Link.reset(id)`.
- `Link.menu(el, ev)`: the bound element's right-click menu, the synth's own, opened by C++ at the pointer (`menu.show`, see Actions); its Enter value… comes back as the event `link.type`, which types on the element right-clicked.
- `Link.type(el)`: a text box on the element's value line, Return sets it by `setText`, Escape or leaving puts the value back.
- `Link.subscribe(topic, fn)`: fn gets the data now and at each change; returns a function that stops it.
- `Link.action(name, args)`: a promise of `{ ok: true, ... }` or `{ ok: false, error }`.
- `Link.notice(words)`: the page's own words on the hint line, held over the mouse's for 4 s as a refusal's.
- `Link.onStructure(fn)`: after the settings or the chain changed, once every watched id was described again; fn gets `{ present, absent }`.
- `Link.list()`: a promise of `{ topics, actions }`.
- `Link.bind(el)`, `Link.unbind(el)`: by hand.
- `Link.stats` and `Link.lastReport`: what the page measured.

An entry, as watch gives it:

    { id: "arpGate", name: "Arp Gate", where: "", norm: 0.5, value: 0.5, text: "50 %", idle: "arp off, turn on Arp",
      default: 0.5, defaultText: "50 %", unit: "", min: 0, max: 1, stepped: false }

- `norm` is the parameter's own 0 to 1, the host's, curve included; `value` its plain value; `text` as the panel prints it; `short` the panel's short form of that text (D439, `mainKnobs::shortForm`), only where it has one; a blend's at most ten letters since 0.43.0 ("Saw>Pls40%", "Mtl>Gls50%"), as many as a knob's 64 px value line holds in mono 10. link.js letters it where the whole does not fit the value line, from the line's width as one ResizeObserver saw it and the words' width measured once on a canvas, so no value reads the layout.
- A stepped setting adds `steps` and, up to 128 of them, `choices`: the text of each step in order. A bool is 2 steps, `["Off", "On"]`.
- `where` is the panel's short place ("A Ladder"), empty for the sound's own settings.
- `hint` is the panel's hint line for it, as its knob on a card says it: place, name and value, what moves it, idle, locked, the mouse's words ("A · VA 1 · Cutoff: 12.0 kHz · mod: LFO 1 25 % · drag · Shift: fine · double-click: reset · right-click: menu"). From `settingWords::describe` (Rack.h, the Rack's own describe moved out of it) and `Knob::hintLine`, which the panel's knob calls too; sent again with each value and four times a second.
- An id that does not exist now: `{ id, absent: true }`. A slot's generic value its type does not use is absent, and so is End on anything but a Sample.
- The changes that follow carry only `norm`, `value`, `text`, `short`, `idle` and `hint`.

### The calls underneath

Native functions, all on the message thread, for a page that does not use link.js:

- `linkWatch(ids)` answers `{ id: description }`; the event `linkUnwatch { ids }`.
- The event `linkSet { values: { id: norm, ... } }`: several at once. What has no answer to wait for goes as an event, in order with the calls on the one channel: `linkSet`, `linkBegin`, `linkEnd`, `linkReset`, `linkUnwatch`, `linkUnsubscribe`, and `linkMove { name, norm }` (an action's move once a frame, Volume's whole travel). A call's answer was a second message back each.
- `linkSetText(id, text)` answers the value; on Volume over its whole travel, the boost too.
- `linkBegin { id }`, `linkEnd { id }`: the panel's beginDrag and endDrag, so the host sees one gesture and Undo takes one step.
- A set outside a drag (the wheel, a click) is joined with the one before on the same setting within 300 ms into one undo step, as the panel's wheel (setAsJoinedStep).
- `linkReset { id }`: the panel's resetToDefault, a slot's type's own default.
- `linkSubscribe(names)` answers `{ name: data }`, unknown ones `{ absent: true }`; the event `linkUnsubscribe { names }`.
- `linkAction(name, args)`, `linkList()`.
- The first pages' `ready`, `pong` and `report` stay: link.js calls `ready` when it is up, answers `ping`, and reports every two seconds with `page: "link"`, so the log keeps its numbers.

Events to the page:

- `link.tick`, at most one a tick (60 a second), only when something changed: `{ values: { id: { norm, value, text, idle } }, topics: { name: data } }`.
  - One at a time: link.js answers each with the event `linkTaken` once handled, and C++ sends the next only then (four times a second regardless), so a busy page gets the newest state, not a queue.
  - The topic `pictures` is read only in a tick where a watched value moved, and in a slow tick whose state moved. Each card is kept with what it was drawn from (its settings' values and words, its recording, a tile's settings, the pictures' edits) and drawn again only when that changed; a zooming picture's columns only when its card or an edit changed.
  - A patched topic (`pictures`, `meters`, `scope`) sends after the first only what changed: an object field's entries by key, any other field whole, `gone` the keys no longer there (a field with no keys gone whole). link.js takes the gone first, then the rest.
  - A topic read is compared with the copy last sent as data, never written as JSON to compare: writing the pictures' numbers held the message thread about 55 ms a tick, which a click and a native call's answer waited behind.
- `link.structure`, when a slot's type changed or the synth's structure epoch rose (a sound loaded, a layer copied or emptied), never for a rename (the `sound` topic has the name): `{ present: [ids], absent: [ids], slots: [the slots whose type changed], described: { id: description } }`. C++ describes every watched id and sends only those whose description differs from the one sent other than in its value and words; one that differs only there goes with the next tick. link.js takes those descriptions and watches nothing again; synth.js asks `slot.describe` only for the cards of the slots named (a card's settings follow its type alone).
- Idle words, hints, the structure and the slow topics drawn from the synth's state are looked at four times a second, and read only when that state moved: a stamp of counters (the settings' epoch, the structure, the interface model, undo, loads, the controller setup, the tempos, the page's actions), and every two seconds regardless (a file gone missing). A slow tick asked for at once (an action, a menu's pick, a sound loaded from anywhere: the host, MCP) reads everything. Values every tick.
- A view not showing (hidden, minimised, a plugin's window hidden) gets nothing: its timer slows to four a second, the engine stops filling its live records, and JUCE tells the web view it is hidden. Shown again, the next tick sends every value and topic whole (`LinkBridge::resume`). A window covered by another is not seen.
- Nothing is sent before `ready`. A reload ends the page's open drags, lets go the keys it held, and drops its watches and topics.

### Topics

Sent when they change, the live ones with each new live record:

- `sound`, four times a second: `{ name, edited, kind, program, room, canUndo, canRedo }`.
- `load`, four times a second: `{ voices, voiceLimit, cpu }`, cpu the audio thread's load in percent, as the title bar's reading.
- `chain`, four times a second: `{ layers: [layer A, layer B], master: [6 slots] }`.
  - A layer: `{ letter: "A", empty, sources: [3 slots], filters: [3], effects: [6] }`.
  - A slot: `{ slot: "pA.g1", code: "G1", group: "source" | "filter" | "effect", type: "VA", name: "VA 1", empty, on }`; an empty slot's type is ""; `name` is the card's, numbered where a group holds two of a type.
  - A source whose slot right before holds one has the mix block's `combine { setting: "pA.g2.combine", amount: "pA.g2.amount", modes }`, the modes its type uses (Rack.cpp's blockBefore, `combine::modesOf`).
  - The Amp is not listed among the slots; the panel draws it after the filters.
  - Each layer's `chips`, and `masterChips`: the chain as the panel's draws it (`PlayStrip::pictureOf`, `chipWordOf`, `chipModeOf`, `joinBefore`, shared with the panel), a slot switched off left out: `{ card: "A.G1", code, group: source | filter | effect | amp, name: "VA 1", mode: "LP24", join: "+" | a combine word | "", missing: a file's path or "", quiet, scope: its scope code, stage: "A · VA 1" }`. `quiet` as the old panel's silent chip: its stage under -60 dB for half a second while its notes play (`levels::silentDb`, `silentSeconds`).
  - `output`: `{ card: "OUT", scope: 48, stage: "Output" }`.
- `meters`, live: `{ a: [l, r], b, fx, out, clip, limit, levels }`, linear peaks, `clip` when the output's clip itself worked, `limit` the output limiter's reduction in dB to a tenth (0 at rest, D696), a level under the scale's low end sent as 0 (the voices are the `load` topic's); compared and patched, so in silence one record and then nothing, and the page lets the meters fall on their own; `levels` the panel's meter rules (LevelBar.h `levels`): `{ low: -60, high: 0, fallDbPerSecond, peakHoldSeconds, clipHoldSeconds, clipWords: "Clip", limitWords: "Limit", limitHint, limitFromDb: 0.5, clipMeter: "out" }`.
- `scope`, live: `{ who, stage, hz, note, words }` with the lens's fields, its 192 columns served once as the lens's `trace` with the window's `peak` (the small scope scales them back to -127..127); a window under -80 dBFS served as silence; compared and patched (the stages, the envelope's times, `chosen` and `locked` only when they change); who 0 none, 1 a voice, 2 a bus; stage 48 the output; `words` as the panel's scope says them ("E4 · 329.6 Hz", "No note"; `PlayStrip::scopeWords`). With them the stage lens's fields (`addLens`, see The stage lens).
- The page draws the live topics only when they change: a frame is asked for when an event differs from the last one (shared/frame.js), the meters keep asking while they fall or hold a peak and stop at rest, and nothing draws in silence. Sizes come from a ResizeObserver, so a frame reads no layout; the lens draws nothing while the Play view is hidden.
- `pinned`, four times a second: `{ knobs: [{ number, kind, id, name, tag, text }] }`, knob 1 to 8 (InterfaceModel's `knobKind`, `knobTarget`, `knobName`, `knobTag`): `kind` pin, default, macro or free; `id` a pin's setting, a macro's own `macroN`, "" a free knob or a pin whose slot holds another type now.
- `keys`, each tick: `{ held: [notes], learn, newest, arp: [notes], first, span, octave, maxOctave, bend, mod, bendWords, modWords }`: `held` the keys down (the page's, the panel's, a keyboard's, the ones clicked for Learn); `learn` while the Chord's Learn listens; `arp` the note each arp's step just played; `first` the first key shown and `span` the keys after it, the panel's (`KeysRow::firstShown`, C0 moved by the octave shift); `bend` -1 to 1 and `mod` 0 to 1 as the sound heard them, their words the panel's strips' (`KeysRow::wheelWords`, the bend by the range of the layer in view, `bendRangeInView`).
- `knobs`: `{ dragPixels, fineDragPixels, wheelStep }`, how the panel's knob moves (Knob); link.js gives them to every value control.
- `arp`, with each record: `{ layers: [{ on, steps, length, euclidStep, notes, step, stepNotes: [16] }, B], stepNotes: [{ step: 1..16, note, octave }], loops }`; a step note of -1 follows the order. `loops` are the two Euclid loops of the layer the arp plays as the engine builds them (the live record's `arpLoops`): `{ on, trigger: { length, hits: [bool], now }, note }`, `now` the slot just played, -1 none or Euclid off.
- `arpPattern`, each tick: the page of 16 steps the arp plays, as the Arp's pattern picture makes it (`arppattern::make`, Euclid's first pick aligned): `{ steps: [{ rest, range, notes, low, high }], low, high, example, playing, page, pages, pattern }`; the notes held, or C E G with `example` true; `playing` the step lit on this page, -1 while the arp is off.
- `chord`, four times a second: `{ on, type, typeText, custom, learning, semitones }`, the notes as the Chord's keys draw them on C.
- `tempo`: `{ bpm, app, clock, settable, low, high, reset, dragPixels, fineDragPixels, wheelStep, fineWheelStep }`: `app` the app's tempo; `settable` true in the app, where the page may change it, false in a host, where it is the host's (`bpm`) and read only; the rest the panel's tempo's range, reset, drag and wheel (TempoWell, Knob).
- `view`, the panel's views: `{ controls, play, editor, keys, tab: "A" | "B" | "matrix", layer, twoLayers, folded }`; `folded` the slots whose cards are folded in the view state's card sizes ("pA.g1", size 2), which the panel keeps per computer and clears on a load.
- `learn`, each tick: `{ id, tag: "Learn" }`, the setting a MIDI learn waits for (`InterfaceModel::learnTargetId`), "" none.
- `modulators`, four times a second: `{ layers: [{ letter, list: [{ key, name, source, family, shape, settings, picture, idleWords }], addable: [{ head, items: [{ key, name }] }] }, B] }`, the Mods lane's tiles of each layer as the panel's strip has them (`sources::tilesOf`: those in use and those kept since the last load, a routing gone or added by `modulator.show`); `source` the engine's number, the routes' source; `settings` as in `slot.describe`, the drawn ones `main`, from the settings card's own list (`sources::cardSettings`, Sources.cpp); `picture` its key in `pictures` while its settings fix a shape; `idleWords` the card's words while no route has it (`sources::idleWords`, none for Pitch bend); `addable` "+ Add modulator"'s groups less the tiles (`sources::addableBesides`). An empty layer B has neither. `loads` the sounds loaded so far (`loadsMade`): a new number fills the lane's open cards again.
- `layerLane`, four times a second: `{ layers: [{ letter, cards: [{ code, name, settings }] }, B] }`, the Layer lane's cards that show now, as the panel's (`mainKnobs::laneCards`, `layerCardShown`: one layer Output and Voices, two also Range and Layers), their settings from `mainKnobs::layerSettings` as in `slot.describe`; Unison's three only while Mode is Unison, the Split knob by the Layer Mode, with `moves: "layer.split"` in Split. Each card names its picture (`picture`, "pA.layer.output"), which the `pictures` topic serves as `layer: { picture, shows, values, says }` for pictures.js to draw in two colours: the level bar and pan, the key and velocity range, both layers' spans and the split. Voices has no picture (1.0.0-rc.1's feedback). Output's also carries its `geometry` (`pictureEdit::outputPicture`) and its dot as the handle `dot`: dragged sideways the pan, up and down the level, a double-click both to their defaults, through `picture.drag` and `picture.reset` as the other pictures.
- `arpLane` and `chordLane`, four times a second: `{ cards: [{ code: "ARP" | "CHORD", name: "", settings, groups: [{ caption }] }] }`, the Arp's and the Chord's card as the panel's ArpBox lays them out (`mainKnobs::playCardGroups`): each setting with its `group`, a group's caption ("Trigger loop"), the Chord's Learn with `control: "lamp"`.
- `browser`, four times a second and after each of its actions: the sound browser's state, see The sound browser under The Play view page.
- `routes`, four times a second: the Matrix's groups, routes, source groups and curves, see The Matrix view under The Play view page.
- `controller`, four times a second and after each of its actions: MIDI controller setup's state, see MIDI controller setup under The Play view page.
- `pictures`, each tick: `{ cards: { key: { lines: [[x, y, ...]], fill, under } } }`, every card's picture as the panel draws it, by the key its description gives: each line points from 0 to 1 across and down the picture's box; `fill` true where the panel filled under the line, `under` the outline filled where it differs from the line. The slots and the envelopes by the card's own plan (Rack.h `cardScreen`, shared with the panel's card screen, and `screens::pictureOf`), the modulators by `sources::shapeOf`: an envelope (filled), an LFO whose settings fix its shape, the step sequencer's steps played; a key, a wheel, velocity, the chaos, the follower and a random LFO have none, and their tile shows a flat line.

### Actions

- `sound.previous`, `sound.next`; `sound.load { id }` answers `{ loaded }`: a factory sound by its index or a saved one by its id, loaded as Load into says, nothing on the sound already loaded.
- The browser's and Save's: `browser.*`, `sound.loadInto`, `sound.audition`, `sound.rate`, `sound.rename`, `sound.save` and the rest, see The sound browser.
- `sound.init`, the Init sound (the panel's Init); `sound.revert` answers `{ done }`, each layer back as loaded, only while edited.
- `note.on { note, velocity }` (velocity 1 to 127, 100 by default), `note.off { note }`, `panic`.
- `chord.learnKey { note, velocity }`: a click on a key while the Chord's Learn listens, its note into the chord and held, or out again; refused while it does not. `chord.learn` set to 0 with keys clicked down stores them.
- `scope.show { code, layer, locked }`: the stage the scope shows, a chip's `scope` or the output's, -1 the default (the layer in view's Amp, the output while a tail rings), as the panel's chain asks it (`LiveTap::askScope`). The engine has one scope, so the panel's follows. `locked` is the page's padlock, served back as the scope topic's `locked` until the page goes.
- `slot.setType { slot: "pA.g1", type: "Sample" }` answers `{ changed, words }`, the MCP's words.
- `slot.describe { slot }`: a slot's description for the Synth view page (see there); "pA.amp" and "pA.eg" are the envelopes.
- `slot.clear { slot }` answers `{ cleared, words }`: the card's ×, as the panel's (`clip::clear`).
- `slot.menu { slot }` answers `{ head, rows: [{ key, name, dim, note, ticked, more, rows }] }`, a rule `{ rule: true }`: the panel's slot menu as the rack builds it (`Rack::slotMenuOf`, the same rows and dim states for both), `note` the words at a row's right (its key, or why it is dim), Keep this size left out. `slot.do { slot, key }` picks a row as the panel's menu does (`Rack::pickSlotRow`) and answers `{ words }`, its notice on the hint line too; a Swap with row's key is "swap:pB.g2", a Change type row's "type:" and its index. Neither needs a panel (the web editor stands in its place): the rows and the steps are the rack's static ones (`Rack::slotMenuOf`, `pickSlotRow` with the processor), the open panel's rack used for a pick where there is one. The page puts a refusal or a failure on its hint line.
- Every action the page sends is a line in the view's log (the editor's file in the temp folder's CoolSynth-webeditor, with `COOLSYNTH_WEB_LOG=1`): its name, its arguments and its answer.
- `slot.move { slot, to }` answers `{ moved, words }`: a card dragged along its lane to place `to` (0 the first) among its kind's slots (`clip::move`, as the rack's drop).
- `view.set { view: "play" | "synth" | "matrix", layer: "A" | "B", keys }`, any of them: the panel's Play or Synth (`Board::showPair`), its Matrix tab (`showTab(2)`), its layer tab (`showTab`, B only with two layers), the keys shown or hidden (`toggleKeys`), each only where it differs; an older page's `controls` (the pinned row's switch, gone with 1.0.0-rc.2's feedback) is ignored; no panel open answers an error. `view.set { card, folded }` alone folds or opens a slot's card in the view state's card sizes, no panel needed.
- The Mods lane's: `modulator.show { layer, key }`, "+ Add modulator"'s pick, the tile kept until the next load, no route made; `route.add { source, id }` answers `{ key }`, a tile dropped on a knob, the route made as the rack's drop makes it (+25 % or -25 % by the room above the value; on a pitch as Pitch routes below says: `ModRoutings::startOf`), in the setting's layer (a master effect's in the layer in view); `route.reach { layer, source }` answers `{ ids, already, why }`: the settings whose `ModRoutings::reach` is yes, those the source moves by a route of the player's (`{ id: key }`, the route's key), and why some refuse it where the player can act on it (`{ id: words }`, `ModRoutings::refusal`). For a source that is not offered `route.reach` answers none and `route.add` refuses (D722).
- The Matrix's: `route.set`, `route.remove`, `route.menu`, see The Matrix view.
- MIDI controller setup's: `controller.*`, see MIDI controller setup.
- `arp.setNote { step: 1..16, note, octave }` (note -1 gives the step back to the order).
- `undo`, `redo` answer `{ done }`; `tempo.set { bpm }`, refused in a host.
- `layer.add` answers `{ added }`: "+ Layer B", the Init layer into an empty layer B, one undo step (`viewSteps::addLayerB`).
- `menu.show { id, x, y, width, height }`: the setting's right-click menu, the panel's own, as JUCE's PopupMenu over the web view at the page's point (x and y in the viewport, width and height the viewport's size); `menu.close` closes an open one; `learn.cancel` and `macro.rename { id, text }` answer its rows. See The setting's menu below.
- `keys.octave { steps }`: the panel's octave ‹ › (`shiftOctave`). `wheel.pitch { value }` (-1 to 1) and `wheel.mod { value }` (0 to 1): sent as the panel's Pitch and Mod strips send them, a bend and CC 1.
- `layer.split { phase, norm }`: the Layers card's Split in Split mode, B's Low key at the note and A's High key under it, one undo step for a drag (`mainKnobs::splitPlaces`, the panel's own, D665, D673); `phase: "reset"` its default.
- `volume.travel { phase, norm }`: Volume's fader over its whole travel, the Master Volume then the boost, one undo step for a drag; `phase: "reset"` 0 dB with no boost (see "The faders are the old screen's").
- Adding one is a line in `LinkBridge::addActions`: a name and a function from the JSON arguments to the JSON answer. A topic is a line in `addTopics`, with its rate.

### The setting's menu

A right-click on a bound control opens the synth's own menu, the one the panel's knob opens, built in one place for both (`settingMenu::build`, src/interface/SettingMenu.cpp); the panel showed it on its board, the link shows it as JUCE's PopupMenu over the web view (`Menu::popupOf`), and the page hears the results through the settings and topics it watches.
The page sends its point in the viewport with the viewport's size, and C++ takes that share of the web view's own bounds, so the page's zoom, the screen's scale and a host's scale need no sum of their own; the menu is a desktop window of its own, scaled as the web view (`withTargetComponent`), so it may reach past the editor.
The link does the idle step, Reset, Enter value… (the event `link.type` back to the page, which types on its value line), Modulate with and Remove modulation (on any setting a source reaches, the layer its own or the one in view), Pin to knob and Unpin, MIDI learn, Remove MIDI mapping, Lock, a macro's Rename… and Clear, and Host in a host.
On Arp and on Hold, under Lock, Lock Arp and Hold sets both locks in one step, or Unlock Arp and Hold takes both off when both are on (D719): with both locked the keys of a latched arp go on in the next sound picked. Its notice is "Arp and Hold: locked, they keep their values when a sound loads".
MIDI learn, Rename… and Clear call the same functions as the panel's (`settingMenu::midiLearn`, `renameMacro`, `clearMacro`); the panel keeps only its own steps (pick mode and an armed macro ended, its rename box).
The notices the panel puts on its hint line come as the event `link.notice { words, ms }` and stand on the page's hint line over the mouse's words, ms 0 until the next, one that offers Undo 8 s.
The `learn` topic `{ id, tag }` names the setting a MIDI learn waits for, the page's or the panel's: link.js marks that control `data-link-learning`, its value line the tag in amber, until a control is heard or Escape (`learn.cancel`, the page's own learn only).
Rename… is `link.type { id, text, action: "macro.rename", maxLength }`: the name typed on the control's name line from the panel's start, Return sends `macro.rename { id, text }`, an empty name the plain one back.
After Modulate with the link sends `route.made { key, id }`, the route it added, and the page opens that setting's routes beside its knob (see The Matrix view), in the place of the panel's knob box.
MIDI controller setup… opens the page's own box (see MIDI controller setup under The Play view page).
Left out, as it needs a panel part the web editor lacks: an idle step that opens the sound list.
No page shows a macro's knob yet, so Rename… and Clear are reached only where a page binds `macro1` to `macro8`.
A click into the page closes an open menu (`menu.close`): the web view's own window takes that click, and JUCE's menu closes on a click it does not see only once the pointer has been over it.
The event `link.menu { open }` says when one of these menus opens and when the last one closed, so the page shows no pop-up hint behind it (D720; LinkBridge popupAt, the one place that opens them).

### The made-up synth

- link.js loads `shared/link-fake.js` when no CoolSynth is there; it answers the same calls and sends the same events.
- Every setting of the kit's facts (`facts/settings.json` through `kit/facts.js`) works: name, range, default, choices, a text in its unit. A fact's `offered`, the indexes of the choices a menu offers, narrows its choices where the facts give one; the facts' generator (PrototypingFactsTests) writes it from `pv::offersChoice` where the app offers fewer, so a layer's Play Mode has no Kit here either.
- The texts are near the synth's, not the same.
- The sound is VA, Ladder, Amp and Chorus on layer A with Reverb on the master; a slot without a type has its values absent, and slot.setType changes it with a structure event.
- Meters and scope are a slow sine; note.on fills keys, the wheels and the octave answer as the synth's, the arp's note walks the held ones; each value has a made-up hint; there is no right-click menu (no `menu.show`), and the browser's own is kept off, but `LinkFake.menuRow(id, "learn" | "rename")` and `LinkFake.controllerMoved()` stand in for its rows that answer the page (the learn topic, `learn.cancel`, `macro.rename`, `link.notice`); layer B's settings are idle, the arp's while the Arp is off.
- The browser lists the six sounds with made-up rooms, kinds and engines and two saved ones, filters and searches them as the synth does; its row menu opens nothing, `LinkFake.browserRow(id, "rename" | "delete" | "A" | "B")` stands in for its rows; Save saves into the made-up list.
- A slot's generic knobs take their type's name, range and choices from `facts/modules.json`; slot.describe answers from its cardKnobs and restKnobs, slot.clear and view.set work, and each sound has a few modulators in use.
- Each sound has a few routes and each layer two fixed ones (the routes topic); bypass, a pick and remove work; its route menu opens nothing, `LinkFake.routeMenu(key, "source" | "via" | "curve", value)` stands in for a pick, and `LinkFake.menuRow(id, "modulate")` for Modulate with on a setting (a route from LFO 1 and `route.made`); `LinkFake.synthMenu(true | false)` sends `link.menu`.
- Juno Pad and Deep Field (sounds 3 and 4) have a layer B; Five Fx (sound 5) has five effects in layer A, more than the Fx strip holds; Init and Revert work; Rotate and the loops are idle while Euclid is off, the Chord's settings while it is off; the chord topic's notes follow the Chord knob.

### What came from the MCP server

- The lookups are the MCP's own, moved into `src/mcp/SynthLookups.cpp` and called by both: the setting by id, its text, the set as one change, set_slot_type's change of type and its words.
- `settingInUse` is new there, from the rule the MCP's get_sound already followed (End only on a Sample) and the slot parameter's own `isUsedByCurrentType`.
- Names are `settingNameOf`, as list_parameters gives them; idle words the panel's `idleOf`, as get_sound's.
- The MCP's answers did not change.

### Left out

- The panel's own MCP views (read_screen's names, click by name): they read the C++ panel, which a web page replaces.
- The modulation sources' values in the live record, and the envelope places of all but the Amp Env: easy to add as topics, not needed yet. The per-stage traces and the Amp Env's place are served in the scope topic.
- A sound load is seen by its name; loading the same sound again gives no structure event.
- The keyboard: see The web editor in the plugin; the Play view page sends the keys it does not use to C++.

### Checked so far

- Online, how others do it: JUCE's own advice is one generic channel of events and native functions rather than a relay per control ([forum](https://forum.juce.com/t/the-new-webbrowsercomponent-and-valuetrees/61061), [WebSliderRelay](https://docs.juce.com/master/classjuce_1_1WebSliderRelay.html)); the newest value per animation frame wins ([Nolan Lawson](https://nolanlawson.com/2019/08/11/high-performance-input-handling-on-the-web), [EffeTune](https://frieve-a.github.io/effetune/docs/plugin-development.html)), with a timer as well since a hidden page draws no frames.
- A stand-in DOM run of link.js with the made-up synth under Node: binding, a drag and its echo, double-click, a switch, idle words, an element added and removed, topics, a slot's type change and the structure event, setText, actions.
- Not yet run in the app.

## The Play view page

The app's whole Play view as one page from the kit's parts, on the link: `src/screen/page-play/`, the editor of the app and the plugins (in the trial a second window, `--web-trial=play`: 1280 wide, as high as the page measured its tallest state; see Size and no scrolling).
It opens in a plain browser too, on the made-up synth.
It follows the kit's parts, spacing and Ice look, and panel.html where that lays a part out; it does not copy the app's pixels.

### What is on it

- The title bar: the logo; Layer A and Layer B; Play, Synth and Matrix; the tempo; undo and redo; the Arp with its lamp (the kit's `arplamp`, bound to arpEnabled); the voices and CPU reading; Panic; the gear.
- The top card: the chain with the scope; the four faders with their meters; the low row.
- The low row: Brightness and Space as sliders, with one layer and with two, sharing the row's free width.
- The chain's chips from the chain topic's: numbered names, a filter's mode ("Ladder · LP24"), "+" or the combine word between sources, a red dot on a chip whose file is missing (its path in the hint), a slot switched off left out. A quiet chip (the kit's `quiet`) has its name in the well's dim and an empty bar; in the Play view's stage row its dot dims.
- The scope: a click on a chip shows its stage with a ring on that chip and the trace in its colour, a second click or a click on the scope the output; the padlock keeps it, "Locked to ..." with the panel's words.
- The meters by the panel's rules from the topic (-60 to 0 dB, 20 dB in 1.7 s, the peak held a second), "Clip" in Volume's value line for 1.5 s after a clip, in the look's alarm colour; while only the output limiter works, "Limit −6 dB" (its reduction, whole dB, from half a dB) in the meters' over colour, and the fader's and meter's hints add "The output limiter is holding the level: lower Boost or the volumes".
- A meter under the pointer says the old panel's words on the hint line, following the level: "Layer A meter: -6.0 dB peak · drag: Layer A fader", "-inf dB" at the floor, ", over 0 dB" on a layer's or the effects' meter (topcard.js); each meter is a part, `meter.layerA` to `meter.volume`, its value the level.
- At its right the sound, previous, name and next, then Init, Save and Revert.
- The Layer lane, the first row under the top card in the Play and the Synth view alike, with one layer too: the home of the picked layer's settings. One layer shows Output and Voices; two also Range and Layers. Its cards come from the synth (the topic `layerLane`), each showing its main settings.
- The Arp lane, the whole row: Arp, Plays (A, B, A+B), Hold, Div, Pattern, Oct, Gate, Swing, Chance, Euclid, Rotate, the trigger loop and the note loop with their upright captions, and the pattern's picture at its end.
- The Chord lane: Chord, Learn, the Chord knob, Strum; its wide arrow (the cards' own, component.js) makes it wide with its keys, the chord on C lit and its root marked.
- The Arp's and the Chord's cards are made as the Layer lane's: from the synth's description (the topics `arpLane` and `chordLane`) by the strip and component parts; the pattern and the keys are declared parts of the lane's description (lanes.js).
- The hint line: the synth's words for a bound control (its `hint`), else the kit's; the octave's ‹ › at its right.
  - A switch takes the synth's `clickHint` instead: its value and the choice a click goes to ("Mode: LP24 · click: LP12 · right-click: menu"), made by the panel's `Knob::hintLine` as a knob's line.
  - Pop-up hints (hints.js, D669, D672): the line's words laid out as a card beside the control, its words made by `hint.card { text, id, name, canType }` in `src/interface/HintCard.cpp` (title, place, value and range, notes, "Modulated by" chips, gestures, Unison's and Mode's pictures). The first shows after 500 ms at rest, the next at once until the pointer rests 1 s on none; a press, drag, wheel or key hides it, and none shows while a menu is open (the page's or the synth's) or a knob is picked for a modulator (D720). The title bar's "?" before the gear, its lamp lit while they are on, turns them on and off (`view.set { popupHints }`, the view topic's `popupHints`, kept per computer); Preferences' Pop-up hints row sets the same value (`prefs.set { key: "popupHints" }`, the prefs topic's `popupHints`).
- The keys, from C0, played with the mouse.

### What is live

- Every knob, fader, slider and switch, by its `setting=` alone, with the synth's idle words.
- The page's states follow the synth: one or two layers, Arp off pale, Rotate and the loops pale while Euclid is off, Chord off pale, the sound edited (Revert and Save's lamp).
- The chain, meters, scope and its words, the sound's name (a long one shortened, "(edited)" kept whole after it, as the panel's D656), the tempo (in the app drag it, the wheel, double-click for 120, the numbers from the tempo topic; in a host the host's, still), undo and redo dimmed when there is nothing to do, Panic, the reading.
- "+ Layer B" adds layer B (`layer.add`) and picks it.
- The line of measurements at the foot is hidden; `debug=1` in the address shows it, and in the app the numbers go to the log either way.
- Previous, next, Init, Revert.
- The pattern's picture, its step playing lit.
- The chord's keys, from the chord topic.
- The keys: a press sends note.on, louder the lower on a key; a drag glides from key to key; held keys light from the keys topic, the synth's own, a keyboard's and the arp's note too. While the Chord's Learn listens a press puts a key in the chord or takes it out, with no glide; the keys in it stay lit until Learn is clicked again. They start where the topic's first key says; the octave's ‹ › move them.
- The wheels: Pitch springs back to the middle when let go, Mod stays; drawn where the sound heard them, a keyboard's too; their words the panel's.
- A right-click on any bound control opens the synth's own menu for it, drawn by C++ (see The setting's menu); Ctrl-click or Enter value… types a value.
- Layer A or B in the title bar swaps the Layer lane's cards for that layer's; it follows the app's picked layer when that changes. The Layers card's Split is layer B's Low key in Split mode, moving A's High key with it (`layer.split`), the velocity split otherwise, as in the app.
- A lane card is made again only when its description changes (Unison's settings coming with Mode, Split with the Layer Mode, the other layer); the others stay.
- The cards show their main settings; one with rest settings (the Voices card's Accent, Threshold, Slide, Glide Mode, Priority and, in Unison, Unison's Voices, Detune and Spread; the Layers card's Detune and Spread) has the wide arrow at its right edge, as every card (see A component and its views). A lane wider than the page then folds cards from the right to their head (strip.js).

### What is still

- Nothing: the gear opens MIDI controller setup, the rest of Preferences is the app's.

### Left out

- The MiniLab marks, the Controls and Keys buttons of the title bar.

### The sound browser

A click on the sound's name opens it over the views, the top card live above it; `browser=1` in the address opens it from the start.
What it lists and does is the panel browser's own code, moved into `src/interface/SoundCatalog.cpp` and called by both: the lists in bank order, the filter lists, the filtering and search, the layers' marks, the rule that a click on the loaded sound loads nothing, the audition, the stars, the arrow keys and typing to jump, the row menu, and Save's save and Replace step.

- The head: Sounds and My sounds, the search, Load into Whole, A and B, and ×.
- Under it a list for each filter the topic serves (Room on Sounds only, Kind, Made with), then the sounds: the layers' mark, ▶, name, kind, room, the engines, the stars; a sound whose instrument is not installed is greyed.
  - The filter lists stand side by side left of the rows, each scrolling in its own well inside the box. The loaded row has the kit list's chosen look; the stars given are lit in the kit's amber for a well, the rest in its dim ink.
- A click loads at once, a double-click loads and closes; ▶ auditions with the kind's phrase, the sound loaded staying; a star rates, the same star again clears.
- Up and Down load the row above or below, Enter keeps an audition's sound and closes, Escape ends an audition, else closes, Ctrl+F the search, a letter the next sound starting with it.
- A right-click opens the synth's row menu (Load into layer A or B, Rename…, Kind, Delete…, Show in folder) as JUCE's PopupMenu, as the setting's menu; Rename… types in its row, a name in use asks again and Enter replaces; Delete… asks in its row.
- My sounds empty: "No saved sounds yet" and Show folder. A search or filters that match nothing: "No sounds match “…”" (or samples), or "No sounds match these filters".
- The topic: `{ open, tab, search, into, filters: [{ key, name, all, values, chosen }], rows: [{ id, name, room, kind, pills, stars, marks, missing }], empty, loaded, auditioning, playing, preview, ask }`, `ask` a Rename… or Delete… picked in the menu; its rows made again only when the list, the marks or the stars may have changed.
- The actions: `browser.open`, `browser.close` (an audition ended, Load into back to Whole), `browser.escape`, `browser.enter`, `browser.tab`, `browser.filter { key, value }`, `browser.search { text }`, `browser.step { step }`, `browser.type { key }`, `browser.preview { on }`, `browser.menu`, `browser.askCancel`; `sound.loadInto { layer }`, `sound.audition { id }`, `sound.auditionEnd`, `sound.rate { id, stars }`, `sound.rename { id, name, replace }`, `sound.delete`, `sound.setKind`, `sound.showInFolder`, `mySounds.showFolder`.

Save, while the sound is edited, opens a box under it: the name proposed, its Kind, Own tempo where the synth keeps a tempo with a sound, Save and Cancel.
"Name already in use" shows while typing (`sound.nameTaken`); Save on it asks `Replace "name"?`, Replace moves the old one to the Bin first, Cancel goes back to the name.
`sound.saveStart` answers the box's start, `sound.save { name, kind, ownTempo, replace }` answers `{ is: saved | replace | notMoved | failed | nothing, name, words }`, a failure's words on the hint line too.

The foot's right, as the panel browser's: the locks a load keeps ("Locked: Cutoff, Glide", the topic's `locks`), Undo while there is one, Clear layer.
Undo (`browser.undo`, the topic's `undo` words) takes back the edit the last load replaced ("Undo: back to Init (edited)", D225); an audition of an edited sound only ends the audition.
At the foot's left, Preview (a `cs-switch`, part `browser.preview`, D716), not on the Samples tab: off by default, kept on this computer.
On, a sound picked by a row, the arrow keys, typing, the row menu's Load into or ‹ › plays its kind's phrase once it is ready, and its row's ▶ is the stop button meanwhile (`playing`).
The synth decides whether and when: `SynthAudioProcessor::PlayersPick` asks, `pickGate` answers each block.
A latched arp plays the notes of a phrase, ▶'s too, and never keeps them (D719): a line of the player's on the loaded sound waits while ▶ plays there and goes on after it.
Then, set apart, Cancel and Done (0.41.0): Cancel (`browser.cancel`) puts the sound back as it was when the browser opened or became a card's, one undo step or none, and closes; Done (part `browser.done`) closes and keeps, as the ×.

Left out: the head's lines naming the layers and the browser's own hint line.

### The Matrix view

Matrix in the title bar shows every route of the sound, the panel's Matrix tab (`view.set` matrix, the view topic's tab), with the Synth view's Mods strip under the list; `view=matrix` in the address starts on it.
What it lists and says is the panel Matrix's own code, moved into `src/interface/RouteLines.cpp` and called by both while the panel lasted: the lines and their groups, the target's words, the fixed fold's and the empty list's words, the idle words, a source's colour, the one order the sources are offered in (the knob menu's Modulate with, Source, Scaled by and + Add route) and the Source, Scaled by and Curve menus with their picks.
A source the engine does not feed, today MPE Pressure and MPE Slide, is offered in none of them (`sources::offered`, D722).

- Groups Layer A, Layer B, Layer A effects, Layer B effects and Master effects, a head each ("Layer A · 5 of 24"); a layer's groups only while that layer has a sound, an effects group only with a route in it (`routes::layerThere` and `groupShown`, which the panel's Matrix takes too).
- One head line over the first group: the panel list's column words from the topic's `columns` (Modulator, Amount, Moves, Scaled by, Curve), on the rows' own grid columns (style.css, one rule for both).
- A row, 30 high: the bypass lamp (lit while the route moves its target), the source in its colour as a button, the amount (`cs-amount`, bound by its `setting=`, "pA.mod3.amount"), the target's tag and words, Scaled by, Curve and ×. The target's column is as wide as its longest words shown (matrix.js measures them, `--route-target`), so Scaled by, Curve and × follow it and the room left is at the row's end (1.0.0-rc.1's feedback: Moves took about 400 px of blank).
- The source, Scaled by and Curve buttons open the synth's menus as JUCE's PopupMenu over the page, as the setting's menu; × removes the route, its words on the hint line. A saved route from a source that is not offered keeps its name on the row and stands ticked in its own menu, last under Playing, until another is picked.
- A route whose slot is empty is dimmed, its hint "idle: slot empty".
- "+ Add route" (part `matrix.add.A`, `matrix.add.B`) after a layer's own routes, in the Modulator column, dashed as the kit's add tiles (D720): a menu of the sources (the topic's `sourceGroups`, named by the choices of "pA.mod1.src", a macro by its own name, a pinned knob left out), then one of the settings that source can move (`route.reach`), a column a card by each setting's `where`, going on in a next row where the panel is full. The pick is `route.add`, its amount and curve as a drop's; the new row is lit, and the hint line says to set its amount there. A master effect's settings stand in both layers' menus for a source that reaches them; its route lands in the Master effects group.
- A layer's fixed routes last, folded into "N fixed", which opens into read-only rows.
- With no route: "No modulation yet. Click + Add route, or right-click a knob › Modulate with."
- The list scrolls in its own box; the page does not.
- After a knob menu's Modulate with, a box opens beside the knob with every route to that setting, the new one lit, made of the same rows; ×, Escape or a press outside closes it. In a plain browser: right-click a knob, then `LinkFake.menuRow("<its setting id>", "modulate")` in the console.
- The topic: `{ groups: [{ name, head, used, free, shown, fixed }], routes: [{ key, group, layer, fixed, kind, source, sourceName, colour, via, viaName, curve, curveName, tag, target, targetName, targetId, reach, pitch, moves, amount, bypassed, stale, slotEmpty, idle }], sourceGroups: [{ name, sources }], curves, columns, empty }`; `key` the route's parameters' prefix ("pA.mod3", "pA.fx2"; a fixed one "pA.fixed1"), `colour` the look's name for the source's colour ("macro3", "envelope", "lfo", "seqHue", "ink"); `targetId` the setting whose knob wears the ring, `reach` the share of that knob's travel an amount of 1 is, `pitch` whether the amount is st and ct, `moves` one word for what it moves, the same for the two knobs of one pitch (empty for a fixed route).
- Pitch routes: the Output card's Transpose and Fine stand for the layer's pitch (the matrix's Voice Pitch), a source's Semitone and Fine for that source's. A drop on either knob makes the one route: on Transpose or Semitone 12 st, Quantized from Step Seq and Linear from the rest; on a Fine 20 ct, Linear. A modulator that moves that pitch already is not routed again: a drop on either knob opens its card at the route. Octave refuses, with "drop it on Semitone".
- A pitch route's ring is on the Fine while its swing fits that knob (100 ct on the Output card, 50 ct on a source), else on the Transpose or Semitone, clipped at the knob's ends; the fixed routes on a pitch wear none. Its amount reads "12 st", "-2.5 st" or "20 ct" here, on the card and in a DAW, and takes cents (ct, c, cent, cents), semitones (st, semi, semitone, semitones), octaves (oct, octave, octaves), % or a bare number in the unit shown, with a decimal point or comma; another unit changes nothing (`PartParameters` pitchAmountText, pitchAmountOf). The stored value is -1 to 1 as any route's, 1 being 48 st.
- A pitch route's amount has `data-bent`: link.js bends the bar's travel by the square law Filter Env's amount has, so a pixel near 20 ct is some 7 ct, with Shift under 1. Only the bar's: the setting's own travel, a DAW's, stays even.
- While a Step Seq has a Quantized pitch route on, a step's words are "Step 3: +58 % · +7 st", the note as the engine rounds it, after the amount and a macro's Scaled by; under another Scaled by "up to +7 st". A Quantized pitch amount under half a semitone says "Quantized: under 0.5 st it moves nothing".
- The actions: `route.set { key, field: source | via | curve | bypass, value }`, the panel Matrix's setters (one undo step); `route.remove { key }`, as the Matrix's ×; `route.menu { key, field, x, y, width, height }`. The event `route.made { key, id }`.

Left out: the grid, reorder, the fixed routes' amounts, the Env 2 target, a global off, the curve pictures, copying between layers, a drag onto a knob.

### MIDI controller setup

Preferences' Set up…, or MIDI controller setup… in a control's menu, opens it over the views as the sound browser; `controller=1` in the address opens it from the start.
Its words and doings are the panel card's own, moved into `src/interface/ControllerSetupCard.cpp` and called by both: the rows and their words, the ready setups, Load, Remove all mappings, the learned controls and their removal, and the guided setup's steps with Back, Skip, Done, Cancel and the pause after a heard control.
The learned list's words for none name what the page has (a control's menu, MIDI learn), from the same file.

- The two columns: Status, Controller presets with Load, Guided setup with Start…; MiniLab 3 driver On and Off, Reset asking first. Under them the learned controls, each with its range, Learn and ×, and Remove all… asking first.
- A row's Learn listens for the next control moved, which takes the row with its range kept, one undo step; the control's cell says "Move a control…" and what was heard, Learn becomes Cancel. A button heard is refused with a notice; the box closing, the guided setup or the row's removal stops it.
- A row's range: Lowest, a bar from one end to the other (fading when turned round), Highest. An end dragged up or right raises it, 200 px the whole range, Ctrl ten times finer; its words follow while dragging and the release writes it, one undo step; a double-click gives back its end of the whole range; a Ctrl-click types it in the setting's words, as a knob's value is typed (controller.learned.range with lowText or highText).
- Start… shows one step at a time, its dots in the foot; Escape goes back to the box, a second Escape closes it.
- The topic: `{ open, words, rows: [{ key, label, says, column }], driver, presets, chosen, askReset, learned: [{ id, control, moves, low, high, lowNorm, highNorm, turned }], listening: { id, words }, learnedEmpty, askLearned, steps: { at, count, number, place, how, current, heard, waiting } }`, `steps` only while the guided setup runs.
- The actions: `controller.open`, `controller.close`, `controller.escape`, `controller.driver { on }`, `controller.choose { index }`, `controller.load`, `controller.reset` with `.remove` and `.cancel`, `controller.learned.remove { id }`, `controller.learned.learn { id }`, `controller.learned.range { id, low, high, preview, lowText, highText }` (preview: only the ends' words back, nothing written), `controller.learned.removeAll` with `.remove` and `.cancel`, `controller.guided`, `controller.step.back`, `.skip`, `.done`, `.cancel`; the names the panel card's parts have in its map.
Checked: the standalone and the VST3 built (Debug, web trial) and the panel's standalone; the stand-in run with checks for opening by the gear, a menu row and the address, the driver, a pick and Load, Reset and Remove all asking first, a row's ×, the steps, Escape and ×. Not seen in a browser or the app.

### Preferences and About

The gear opens Preferences, a dialog box centred over the dimmed views (`data-box="dialog"`, see A box); `prefs=1` in the address opens it from the start, `prefs=audio` with Audio and MIDI settings in it. The logo opens About, a small dialog over the dimmed views (`about=1`). A dialog keeps the top it first showed at while its size changes, so it grows downward. prefs.js.
The rows, their names, choices and words are the panel's (Prefs.cpp); the values and the words that change are the synth's.

- The sections in the kit's list at the left, one shown beside it (the owner's pick of 29 December: "a nicely laid out side list", not the views' size): Audio and MIDI (Devices, MIDI controller with Set up…, MIDI clock in), Playing (Keyboard size, Velocity curve), Engine (Quality, Multicore, the CPU lines), Display (Theme, Knob value arcs, Window size), For developers (MCP server). A section with no row shown is left out (a plugin: no Devices, MIDI clock in or MCP server, so no For developers).
- A setting a row: its name in the names' column on its controls' line, its words directly under the controls from their left edge, in the page's secondary ink at the names' size (12 px; the readability pass of 29 December: the words were 11 px in a column 277 px right of the controls). A setting's lines are `--prefs-under` (4) apart, settings `--prefs-pitch` (14) apart. The list is as high as its rows.
- The size by rule, not by numbers per box: every section is a pane in one grid cell, the ones not shown invisible, on shared columns (subgrid). The names' column is the longest name, the second the widest controls or a setting's words at a readable measure (`--prefs-says-measure`, 45ch), which wrap; the box is 641 wide (it was 889). A section's rows are its own: a one-line row is the controls' height, a row whose words or controls wrap grows alone (in the first build every row took the tallest row of any pane, the device setup's included, and real devices blew the box up). So the box is as large as its largest section and keeps its size while the sections change.
- It opens on the last section shown while the page lives, the first at start.
- The foot: Sound with Save sound… (closes Preferences, opens the Save box, edited or not) and Reset sound… (asks there, Reset and Cancel), the version at its right.
- Audio and MIDI settings… shows the standalone's devices in the box in the section's place: Device type, Output with the device playing beside it, Output channels (the stereo pairs, only for a device with more than two outputs), Sample rate, Buffer size, each MIDI input on or off, MIDI channel (Omni, 1 to 16), Back. Its pane counts in the box's size only while it shows: the box grows for it where it needs more room than the sections. Its controls never widen the box (a long device name is cut, the hint says it whole; the choices wrap); the MIDI inputs wrap to at most `--prefs-inputs-rows` (3) rows of buttons and scroll inside beyond them. Back, Escape or a section in the list returns. The panel opened a window of its own for them.
- ×, Escape (after a menu: the menu first) or the gear again closes it; a press on the dim does nothing, as with Save sound and a row's Rename. The keys and the faders stay in use (in the Play view the faders are lifted over the dim).
- For the tools: the parts keep their `prefs.*` names, the list's rows are `prefs.section.<id>`; a part of a section not shown is still reachable by name (screen.js shows its section first, by the pane's `data-shown-by`); read_screen lists the box with its section ("Preferences: Engine").
- About: CoolSynth, the version, "Made by tomcoolpxl" (`about.makers`), the project's page as a link (`about.link`: the action `outside.open` opens it in the system's browser, only an address on LinkBridge's own list, `isOutsideAddress`; the web view itself still opens only CoolSynth's own pages, `pageAboutToLoad`), "MIT License" (`about.licence`), the trademark line (part `about.trademarks`, the README's sentence), Close; Close, Escape or the logo again closes it.
- The version also stands in the title bar, small and dim left of the reading ("v0.40.0", the number of the topic's `version` words, the part `version`); a click opens About as the logo does. Beside the logo there is no room: 40 between the logo's letters and the Layer tabs, the words need 33 at the smallest size.
- Topic `prefs`: `{ app, audio, controller, keyboard, keyboardSays, multicore, quality, velocity, clock, clockBpm, theme, valueArcs, windowSize, windowSizes, windowSizeSays, mcp: { on, says }, cpu: [two lines], version }`; `audio`, `clock` and `mcp` null where they do not apply, `windowSize` null after a corner drag. Action `prefs.set { key, value }` for keyboard, multicore, quality, velocity, clock, theme, valueArcs, windowSize and mcp; `sound.reset`.
- Topic `audio` (the standalone's): `{ type, types, output, outputs, outputChannels, outputPairs: [{ first, name }], rate, rates, buffer, buffers, midiInputs: [{ id, name, on }], midiChannel, says }`; actions `audio.set { type | output | outputChannels | rate | buffer }`, `audio.midi { id, on }` and `audio.midi { channel }`.
  - `outputChannels` is the pair in use by its first output, counted from 1 (0: another choice of outputs); `outputPairs` is empty for a device with one or two outputs, and an odd last output is in no pair. A pair's name carries the device's own names where they say more than a number ("3/4 · Phones L + Phones R"). `says` names the pair when it is not the first ("... · XR18 · outputs 15/16"). Another device or type goes back to its first pair, and so does a device that is opened again without the pair in use, at the start or while the app runs (`OutputPairKeeper`). A change of the rate or the buffer keeps the outputs in use, a pair or not.
  - `midiChannel` is 0 for Omni, else 1 to 16.

Checked (29 December, the dialog and again after its rows' fix): headless on the stand-in at 1280 by 987, Ice and Fresh, app and `host=1`, with the lead's real devices made up (the line "44.1 kHz · 441 samples · Windows Audio (Low Latency Mode) · Studio Monitors (all inputs) (BEHRINGER UMC 204HD 192k)", eight MIDI inputs with long names, Window size's words on two lines): the box 888 by 289 on every section in the app, 888 by 261 in a plugin, 888 by 441 with the device setup; one-line rows 36 apart (28 and a gap of 8), the device line's row 45 and Window size's 30 alone; one left edge for the names, one for the controls, one for the words; no text nearer the box's edge or the list than the padding (20); no overflow; every control, the tools' reach into a hidden section and the device setup, Escape, ×, the gear, the dim and the faders. Not seen in the app.

A part's action whose refusal the player must see goes through `Link.act(name, args, what)`: the synth's reason on the hint line as "what: why", held as a notice is, so it wins over a notice just before it.

### A layer's menu, Clear layer, the computer keys

A right click on Layer A or Layer B (B's while there is one) opens the panel's layer menu (Editor::showLayerMenu): Copy to Layer B, Delete layer, Swap A and B, Double, the other layer an octave down or up, Solo, Copy layer, Paste into layer A or B, and a second column copying one card into the other layer.
`layer.menu { layer }` answers the slot menu's row shape with a `head` on each row naming its column; `layer.do { layer, key }` does a row and answers `{ ok, words }`, its words a notice.
The sound browser's foot has Clear layer A or B, the layer the topic's `clearLayer` names (the panel browser's foot: Load into's layer, on Whole B while it has a sound): `layer.clear { layer }`.
The computer keys: Keys on or off is the title bar's lamp button after Arp (titlebar.js `BarLamp`; the Arp and "?" are drawn the same, the face kept and only the lamp lit); Velocity and Hold follow the octave on the hint line while they are on, and the line's right end says Hide or Show for the on-screen keys; from the keys topic's `computer: { on, hold, arp, velocity, letters: { low, each } }` (null in a host, where none shows), `keys.computer { on }` and `keys.hold { on }`.
Hold is one state with the arp's (0.43.0, `InterfaceModel::toggleHold` and `followArp`):
- With the arp on (`arp` true), Hold is the arp card's Hold (`arpLatch`), saved with the sound: it lights while that is on, and a press switches it as one undo step. No latch of the app's own lies behind it.
- With the arp off, Hold holds the notes like a sustain pedal, the app's own, not saved.
- The arp switched on while Hold sustains: the sustain lets go (the processor sends the pedal's release, so nothing sticks) and Hold carries on as the arp's Hold, switched on.
- The arp switched off while its Hold is on: the held notes stop as before, the keys' Hold shows off, and the sound keeps Arp Hold on for the next time the arp is on.
- A sound loaded with the arp on shows its own Arp Hold on both; a sustain on before the load lets go.
- A MiniLab connecting lets go of the sustain, as before; the arp's Hold stays.
- The hints say which it is: "Hold: the arp's Hold, on" or "Hold: on, the notes keep sounding"; the arp card's Hold says the keys' Hold is the same switch.
While they are on, each key they play shows its letter at its foot (parts `keys.letter.C4`...).
The keys' top edge has the line over the player's keyboard (part `keys.range`, the old keys row's, D192, D218) while Keyboard size has one or the MiniLab is there: the keys topic's `keyboard: { low, high, says }`, null without.

### The Samples tab and Add files

The browser's third tab, Samples, as the panel browser's: Source (Instruments, Your files, Recent, no All row) and Family as its filters, the rows' Name, Style, Family and Rating, "Into" A or B (no Whole), and the For words in the head naming the slot a click fills ("For A · Source 2 (empty)", "No Sample slot free in A").
A row's click is `sound.load { id }` with the sample's id, which puts it in that slot, an edit of the sound; ▶ and the stars as the sounds'.
While Source is Your files, Add files… under the list asks the app for its own open window (`files.add`; the page opens none); what it added comes back as a notice.
The topic `browser` on that tab: `rows: [{ id, name, style, family, stars, marks, missing }]`, `for`, `forHint`, `addFiles`; `clearLayer` on every tab.
A sample row's right-click opens its own menu (sampleTab::rowMenu), drawn by the page in the kit's menu under the row's name: Load into layer A or B, the slot it fills on the right; Show in folder for your own file or kit. A dim row says why at its right ("no slot free", "A G1 is a Grain", "built in", "file missing"). Its rows are `sample.menu { id }`, a pick `sample.do { id, key }`; for the MCP the rows are `browser.row.1` on, the menu's rows `sampleMenu.loadA`, `.loadB` and `.show`, and the click tool's `right` opens it.
A click on a Sample or Grain card's sample opens the browser on Samples for that card (`browser.open { id }`, the description's `opensSamples`; D442): the For words name the card, no Load into and no Clear, and Undo puts back the sample the slot played then.
A sample's click from the sound's name makes the browser that card's too; a sound's click loads into the card's layer and makes it the sound's again, as does a card that is no longer Sample or Grain. The topic's `card` names it ("A G1").

### Dropping a file

Files dragged from Explorer or Finder onto a Sample or Grain card load there, as on the old panel: one file, a folder or several files on a Sample card, the first file on a Grain card; WAV, AIFF or FLAC.
A sound that names a file of the player's that is not there (K15, 0.43.0) shows its name with "missing" on the card, dimmed, the hint giving the whole path; the picture stays empty, and the samples browser's For line and hint say the same.
The view takes the drop, not the page, so the files' paths never pass through page code: a page's own drop gets the files' contents, not their paths.
- On Windows WebView2 holds the drag itself. At each page ready, and once more two seconds later, the view puts a drop target of its own on each of WebView2's windows in this process (`screen/NativeDrop.cpp`, RevokeDragDrop then RegisterDragDrop, as wry does), which hands the paths and the pointer to the view. Revoking alone did nothing on Windows 11 with a current WebView2: no window had a target to revoke at the ready (29 December).
- The log says it: "file drops (at the page's ready): our drop target on N of the web view's M windows", a line a window with its class and both results, and "file drag entered the web view (our drop target)" when a drag comes in.
- On the Mac the WKWebView's dragged types are unregistered, so AppKit hands the drag to JUCE's view. Not tried on a Mac.
- On Linux WebKitGTK runs in its own process, embedded by XEmbed, so the drag never reaches the view: no drop there.
While the files hover, the view asks the page which card is under the pointer (`CS_DROP.at(x, y)` in drop.js, shares of the page) and hands that to the link (`LinkBridge::dropOver`): the card gets a ring in its colour (the event `link.drop { card }`, the attribute `file-drop`, a state for read_screen) and the hint line says what a drop would do, the old panel's words.
A drop goes through `LinkBridge::dropFiles`: "Copying…" on the hint line, the copy into your files on a thread of its own, then the Samples tab's load (OwnFiles `take` and `load`): one undo step, the file levelled as any of your files. A wrong kind or a card that takes no file is refused with the old words.
The tool `drop_files` takes `name` (a card's part, as read_screen names it) and `drop` (false: hover only) beside its layer and slot.
Not built, as on the old panel: a drop on the Wavetable card or on a "+" tile.

### The arp's own notes

A step's note and octave are set on the Note and Octave rows of the Arp's large view (see below), on the arp topic's `stepNotes`; a pick is `arp.setNote { step, note, octave }` (no note: the order's). The Notes box beside the Arp window and its Clear edits are gone (28 December): the large view is the one editor.

Checked (27 December): the stand-in run at the usual addresses plus `host=1`, `prefs=1`, `prefs=audio` and `about=1`, with checks for each part's rows, a pick and its action, Reset's ask, the theme, the devices and Escape, the layer menu's copy and delete, the Samples tab's For words, a sample's load, Add files, Clear layer and its refusal and the computer keys. No heights: the stand-in has no layout, so the hint line's width with the computer keys and the boxes' sizes are not measured. Not seen in a browser or the app.

### The link additions

- Topics `load`, `arpPattern`, `layerLane`, `arpLane` and `chordLane`; `canRedo` in `sound`; actions `sound.init` and `sound.revert` (see Topics and Actions above).
- MainKnobs gained `arpKnobs` (ArpBox's table of the eleven knobs, moved) and `playCardGroups`, the Arp's and the Chord's groups; ArpBox uses the moved table.
- MainKnobs gained `laneCards`, `layerCardName`, `layerCardShown`, `unisonMode` and `splitByKeyMode`, which the panel's Rack::viewOf now calls too, so the rule of which cards show is in one place.
- The play page gets the link's events alone, as link does.
- The made-up synth: two sounds with a layer B, Init and Revert, the Euclid and Chord idle words, the chord's notes, the two new topics.

### Files

- `index.html`: the parts; `style.css`: the page's layout.
- `page.js`: the synth's state as the panel's states (`layers`, `arp`, `euclid`, `chord`, `edited`, `layer`, `view`), for when= and the CSS.
- `lanes.js`: the descriptions of the Layer, Arp and Chord lanes, for strip.js.
- `browser.js`: the sound browser and the Save box, on the browser topic.
- `matrix.js`: the Matrix view and a setting's routes box, on the routes topic.
- `controller.js`: MIDI controller setup, on the controller topic.
- Every script runs from the head, before the body exists, so each starts in `Link.ready`, which waits for the document.
- `titlebar.js`, `topcard.js`, `arp.js`, `chord.js`, `keys.js`: only what is not a setting, one file a part; arp.js and chord.js each register a part (the pattern, the keys).
- `../shared/box.js`: a box's head, × and Escape (see A box).

### The page's tokens

The spacing, type sizes and corners of style.css are named once at its top, after the values the page uses (`--space-4` to `--space-28`, `--text-9` to `--text-22`, `--radius-2` to `--radius-12`), and every gap, padding, margin, font size and radius takes one; `--card-lamp` is the kit's 12 px card lamp a folded card is built round.
The kit's own (`--cs-gap`, `--cs-card-height`, `--cs-lane-strip`) stay where the rules used them; `--cs-gap` is the look's measure (10 in Ice), so the page's 8 and 10 are not mapped onto it.
Named, not changed: put back as values, the file is the one before (26 December). Left as written: line heights tied to a row's height, the card's insides and placements, and four hairline spacings (the stars' 1, the octave arrows' 2, the chord root dot's -3, the debug line).

### A box

`shared/box.js` gives a box its head (a title, or the box's own head row marked `data-box-head`), its × (the box's part with `.close`), Escape and, where asked, closing at a press outside; the body stays the box's own script.
Its anchor is `data-box=`: `views` over the views, which keep their place hidden under it; `under` its opener; `beside` an element (`Box.place`, its sums `Box.room`'s); `dialog` a dialog box centred over the dimmed views, as large as its content (box.js makes its dim and a place beside it that centres it; Preferences); `in` and `over` a large view (below). The look is one block in style.css.
Escape that shuts one of the kit's menus goes no further: the box under the menu stays as it was.
`show(on, opener)` marks the opener `data-open` while the box shows; `Box.toggle` is the opener's click (a second click closes, the second click of a double-click never does); `Box.closeLarge()` closes the large view open.

### Large views

One rule for both places, 28 December.
- What belongs to the whole sound opens in the scope's place (`data-box="in"`): the Arp's large view.
- A card's picture opens over the dimmed views (`data-box="over"`), a dialog box sized by its content and centred over the dim (the owner's pick of 29 December, `under`): the picture at its working size, the card's switches, choices and knobs in rows under it in the card's order, the picture's tools in the head, a readout line under the picture. The rows are of even length (places a count leaves over widen the first chooser, so every row ends flush, or with knobs alone spread the last row; a knob whose name is wider than a place takes two; a readout's well on the knobs' middle line, as in a card) and the picture is as wide as they are (a wave picture no wider than its working size, any picture no narrower than a curve's), the rows' places stretched to its edges. It shrinks, its shape kept, only where the views' area less `--large-view-margin` is too small.
- The Arp's step editor stays in the scope's place.
- ×, Escape or the same opener again closes it; so does a view switch (Play, Synth, Matrix, a layer tab), at page.js where the view really changes (the fit's measuring pass changes nothing for real).
- A card picture's large view also closes at a click on its dim, the dimmed views round the box, the opener's place under it included, as a dialog's scrim does (29 December, TODO "Interface and code"); only a press and release both on the dim count, so a drag begun in the picture and let go outside keeps it open. The dim is the part `picture.dim`; its hint "Outside the large view · click: close".
- A press outside the views never closes one: the keys and the top bar stay in use while it is open. Menus and small boxes still close at a press outside.
- Escape closes the newest thing open only: a menu or a small box before the large view.
- One at a time: opening one closes the other. A double-click on a small picture opens it and leaves it open. Nothing stays open hidden.
- A small picture that opens one has the zoom-in pointer, a ring while it is open and always a small expand mark at its top right (style.css, the lane tag's open icon in the well's dim words, 1.0.0-rc.1's feedback); one with handles edits in place, and where it has a large view too (the EQ's) it keeps the mark, which then opens it (the part `<key>.open`, pictures.js `openMark`); any other does nothing. The scope's Amp in the Play view opens the Amp Env's.
- The head is one: the title in the part's colour, the same padding, corners and ×. The noun is "large view" everywhere; a hint is "Name · click: action".
- For the tools the × is `arpView.close` or `picture.close`; read_screen lists it, and `click` on a part under an open box clicks nothing and names the box to close first.
Escape goes to the newest box shown, after the kit's menus had it; the box's own step comes first (the controller's guided setup goes back, an audition ends, Save's Replace step goes back to the name).
The sound browser, Save, the routes box and MIDI controller setup use it.

### How the Synth view plugs in

- The title bar, the top card and the Layer lane are shared; each view is a `<div class="view" data-view="...">` under them, inside `.views` with the browser's box, shown by the panel's state `view` (`when="view:play"`).
- The Synth view is beside it as `<div class="view" data-view="synth" when="view:synth">`, its scripts in the list in the head.
- Its button has `sets="view:synth" follows="view:synth"`; page.js follows the view topic and sends view.set when the page's view or, in the Synth view, its layer changes.

### Checked

- Node's syntax check on every script.
- A stand-in DOM run under Node with link.js and the made-up synth: every element bound and none absent; one and two layers; Arp, Euclid and Chord on and their idle words; a drag; Revert; a key and its light; the chord's notes and the wide card; layer B's settings; Split's setting by mode; Init; the views.
- Not run in the app or a browser yet.
- 26 December, the Matrix view and the routes box: the standalone and the VST3 built (Debug, web trial), the panel's standalone and the Matrix's and the menus' panel tests (the three checks of the Matrix menu's old column order deleted: its sources now come in the knob menu's order, Macros last). The stand-in run with checks for the groups, a row's parts and words, the bound amount, the colour, the fold, bypass, the menus' actions, a pick, remove and its notice, the empty line, the master effects group, an idle route, the views both ways, the Mods strip moving, and the box (opened by Modulate with, the new route lit, Escape, a press outside, ×); a run with `view=matrix`; and a run with the scripts loaded before the body exists, which the old browser.js fails as a real browser did. Not seen in a browser or the app: the menus' place over the page, the row's look, the box's place beside a knob.

## The Synth view page

The app's Synth view (its Editor) for the picked layer, on the same page as the Play view: Synth in the title bar opens it, Play goes back.
It runs in a plain browser on the made-up synth too, type changes and adding and clearing included.
It is built from three generic parts and data: a strip (a lane), a component (a module type) with its views, and a small table of pictures.
It follows the kit's cards, lanes, spacing and Ice look; it does not copy the app's pixels.

### What is on it

- The Layer lane first (the Play view's, shared), then Sources with the Amp env beside it, Filters with the Filter env, the Mods strip the whole width, then Fx with the Master fx, as the panel's Rack::layOut (D665).
- Each filled slot is a card: its type's name in its group's colour, its on/off dot, its × on hover, its main settings as knobs, upright switches or a chooser.
- The type's name opens a menu of the types that slot takes (the Filters strip in two columns, Filters and Shapers); a pick is slot.setType.
- A "+" tile ends Sources, Filters, Fx and Master fx while a slot there is free; its menu adds a type in the first free slot.
- Every card the panel draws a picture on has the panel's own picture, served by the synth (the topic `pictures`) and redrawn as its settings move: the filters' curves, the envelopes, VA's wave, Delay's taps, Reverb's decay, the types' pictures and the modulators' shapes.
- The Mods strip: a tile for each modulator in use in the layer (a routing from it with a destination and an amount) or added since the sound loaded, then the dashed "+ Add modulator" (its menu the sources without a tile in the panel's four groups); under the tiles the open cards, each the panel's modulator card at its own width (mods.js).
  - Since 1.0.0-rc.1's feedback the lane is one fixed height (`modulationLane`) and its tiles always show, one row: where they do not fit they narrow alike (the kit's `cs-modchips`). As many cards are open as fit across the lane, in the tiles' order, and an open card's tile is lit. A loaded sound (the topic's `loads`) or a layer first shown opens them from the left until the row is full; a click on a tile opens its card and, where it does not fit, closes the cards used longest ago (after a load the right-most counts as the oldest); a click on an open card's tile counts as a use; an added modulator opens at once. The open cards and their order of use are each layer's own while the page lives. A card with a held control is never made again or closed. A tile dims only while nothing moves from it, the engine's own connections counted, so Pitch bend and Velocity are not dimmed.
  - Its lamp, no switch, lit while one of its routes is on: the title bar's lamp form (7 across, no ring, a glow while lit) in the card's hue where other cards have their on/off dot, so it is not taken for one (D720); the hint line on it and on the card's name says lit or dark, and on Step Seq's, its tile's too, that it moves a knob step by step and plays no notes; its amount bar on one of its routes (the routes topic, joined to the tile by source number), the target's name a menu of the others where it has several, and "Route 1 of 2 ›" under the bar, whose click steps the bar and the row to the next route (after the last, the first); with none, "Not used." or "No Matrix use." and "Drag onto a knob."; every setting in one row, a hair line after the bar and one after the drawn ones; Matrix under the picture, which opens the Matrix view with the route the bar shows selected and scrolled to, and there reads "‹ Back to Layer A".
  - A tile dragged 5 px becomes a chip at the pointer with a dotted line from the tile, the knobs that can take the source ringed dashed; let go on one, a route (route.add); Escape puts it back. The hint line says the panel's words over a knob: "drop: modulate", "routed already · drop: show the route", or "Chaos can't modulate Attack.", with the reason where there is something to do about it ("Chaos can't modulate Octave: drop it on Semitone."). A refusal's words stay while the pointer is over that knob, also after letting go.
  - The words of a card with no route do the same (D720): dragged as the tile is, or clicked, and then a ringed knob clicked. Between the clicks the chip, the line and the rings are the drag's, and the hint line says "click a highlighted knob: modulate · Esc: cancel"; a knob that can't take it says so and the pick goes on; Escape, a press on anything else or a second click on the words ends it. The picked knob does not turn. In the Matrix view the click opens + Add route's menu of settings for that modulator.
- Between two neighbouring sources, the panel's mix block (the kit's `cs-combine`, strip look): its dot turns it off or back on at the mode it had, its foot steps through the modes the type uses (a click or the wheel, never Off; a right-click the synth's menu of the setting), Amount its knob. The foot's word is pale at Off and wherever the mode does nothing there (the synth's idle words for Combine, a mode the type lacks), as the Amount knob is by its own idle words. The chain topic's `combine` on the second source says where; its mode is the setting. In the row's fitting it is a part of fixed width: the cards fold first, it never does, as the panel keeps its room before the cards fit.
- A right-click on a card where no control has its own menu opens the panel's slot menu, its rows the synth's (`slot.menu`) in the page's list menu: Cut, Copy, Paste, Duplicate, Delete; Copy with modulation, Copy to layer B; Change type ›, Swap with ›; Reset; on a filled effect, Keep this size (ticked while kept: the card gives up its room last in the row's fitting, kept with the view state). A row's key is at its right (Ctrl+X), a dim row says why there ("nothing copied", "no empty slot"); Change type › and Swap with › open their lists in its place. A pick is `slot.do`.
- A card's head (above its picture; a folded card anywhere) dragged 5 px lifts it: the card itself follows the pointer, raised with a shadow, a dashed outline in its place, a line in its colour in the gap where it goes, none in the gaps beside it; on the lane's "+" the empty slot it stands for. Let go, `slot.move` puts it there and the cards between one place along, its mix block with it. Escape puts it back. The hint line has the panel's words. Its own controls keep their press.
- A knob whose setting a route moves wears a ring of the page's own over the kit's dial, in every view, the pinned row's too (rings.js, from the routes topic): the rest dot at 6 o'clock in the source's colour (several: the ink), and the reach its routes swing the value over while the pointer is on it. While a note sounds, the live dot, the panel's white dot, shows the value in use: the topic `live` serves `{ dots: { id: 0..1 } }` for the watched knobs a route or their own modulation moves, only where it differs from the value set, so silence sends nothing (LinkBridge liveDots, ModRoutings valueInUse).
- A slot card but the envelopes has "‹ Fold" under its picture: the card folds to its lamp and name and stays folded through the row's fitting; a click on the folded card opens it, and a dot in its lamp says a route moves one of its settings. The row's own fitting folds the same way when tight, and opens those again when room returns. The lane's tag folds every such card, or opens them when all are folded. The player's fold is the synth's, kept per computer as the panel keeps it (component.js sends `view.set { card, folded }` and follows the view topic's `folded`); a load lets the folds go, as the panel's. The panel's own effects lane writes the same size for a card its fitting narrowed to a slim one, so such a card comes to the page folded too.
- An empty strip's "+" carries the panel's words: "+ Add a source" ("+ Add a source to start Layer A" while the whole layer is empty), "+ Add a filter or shaper", "+ Add an effect", from synth.js's list.
- Layer A or B in the title bar picks the layer shown, and the app's layer tab follows.
- Play, Synth and the layer follow the app's view both ways (the view topic and view.set).
- Every strip but Mods folds to its name strip by the eye at the foot of the name strip, and opens again; the fold is kept per strip while the page lives.
- Mods does not fold: its eye button went with 1.0.0-rc.1's feedback.
- A setting of two to four choices is an upright switch, its words whole where they fit, else the synth's short form (`slot.describe`'s `shorts`, CardSettings shortWords: "C + P", "P-Pong", "Spec", "RR"), else cut as the last resort (the kit's `shorts=`, measured); three and more take a 60 wide column; more choices, and every number, are a knob. A sample's chooser (`selfNamed`) shows its well alone, its name in the hint: in a card at most `--cs-card-field-places` knob places (2.25, where 42 of the 45 factory names fit whole), in the large view up to `--large-name-max`.
  - A value that blends between its named positions (VA's Shape at 40 % from Saw to Pulse, Modal's Material) is a knob whatever their count (the owner, 26 December): the description's `blends`, from `pv::blendsBetweenNames`, the module descriptor's names on a value that is not Unit::choice.
- A card's head, its lamp and name, is a row of its own: every control of a card the component makes starts at the head's foot (style.css, one rule on `cs-card[data-view="card"]`), so a four-word switch never touches the name, and knob, name and value lines stay shared across cards. The kit puts the controls' top inside the name's line (its cardKnobY less 22); that is overridden once there. Every card takes the kit's one card height, the Layer lane's too, which made that lane 5 higher.
- The master effects' "+" carries its words only while the strip is empty, as the designer's.

### A strip and its description

- strip.js makes one kit lane (`cs-lane`) from a description; the Synth view's strips are the list `STRIPS` at the top of synth.js, seven lines.
- A description: `id`; `title`, the words on the name strip; `kind`, the kit's lane kind for its colours and width; `part`, for the hint line.
- `holds` says what is in it: `slots` with `group` (sources, filters, effects, or the fixed slots amp and eg), `master`, `modulators`, `html` with the content as an HTML string, or `topic`: the cards a topic describes (the Layer, Arp and Chord lanes), with `cardsOf`, `watch`, a card `frame`, `parts` at the lane's end and a `cardPart` shown while a card is wide.
- `add` gives it a "+" tile, `{ head, words, start }`, the words while the strip is empty and those while the layer is; its menu offers the types the synth names for that strip's slots.
- What fills a strip is its holder's: synth.js the slots and the master effects, mods.js the modulators; an html strip's controls are bound by link.js like any other.

### A component and its views

- component.js holds one component part: a module type described once, drawn in a view chosen by name, `SynthComponent.make(description, "card", options)`.
- It has the one view, the card. Its place is the table `VIEWS` in component.js, `{ card: { element, wire } }`.
- Its wide state, as the panel's since 0.32.0: a card with rest settings shows the kit's single arrow (`arrows="one"`, the "›" glyph) in a side column at its right edge; a click widens the card in its row to its rest settings after the main ones (the kit's `knobs=` count) and turns the arrow to go back. The kit's own click there (all settings raised over the lanes) is not used.
  - Kept per card while the page lives (a slot by its place, a Layer lane card by its code), also when the card is made again.
  - The arrow is there on every card that shows fewer settings than it has, never a dead end (0.42.0): "›" while settings are not shown (`data-more`), a press widens the card in its row, or, where the row has no room for it (`data-no-open`, strip.js, or the fit's answer on that press, the row then left as it was), opens its large view, or a box of its settings alone where its picture opens none (`BigPicture.openControls`); "‹" only while everything shows, a press makes it smaller.
  - A card is never narrower than its whole name (the kit's `titleRoom`, counted by the fit); where a lane cannot hold every name, the fold order folds cards. Only a name past the look's `cardNameMax` (180 px) is cut with an ellipsis, the whole name its hint.
  - The same for every card: the Synth view's, the modulator's, the Layer lane's and the Chord's, whose wide state shows its keys (a card part, `SynthComponent.definePart`).
- Settings in groups (the Arp's, the Chord's): a hair line between two groups, a group's caption upright in its line, a lamp (Learn) in the line that opens its group, at the panel's widths.
- Asking for another view says so and names the views there are. The chain's tiles stay the kit's own `cs-chain`.

### How a card is made from a description

- The description comes from the synth: `slot.describe`, built in LinkBridge.cpp from the panel's own tables.
- Those tables: the card's settings and their order from `mainKnobs::settingsOf` (MainKnobs.cpp), the type's name from `names::shownType`, the card's name from `names::nameOf`, the types a slot takes from `pv::offersType`, a setting's value and words from the MCP's lookups (SynthLookups).
- In a plain browser the made-up synth answers the same shape from the kit's facts: modules.json's cardKnobs, restKnobs and sourceExtras, and settings.json.
- A description: `{ type, name, detail, group, settings: [{ id, name, wholeName, main, control, choices, blends, group }], types: [{ name, head }], groups, picture }`; `picture` the card's key in the topic `pictures`, where the panel draws one.
- `detail`: the words dim after the card's name, as the panel's card head's; empty on every card since D604, so the envelope cards no longer show the kit's "Env 1" and "Env 2".
- `control` is `knob`, `switch` (an upright switch), `chooser` (a sample or file chosen from a list, never turned) or `lamp` (the Chord's Learn): how the panel draws it.
- `choices`: a choice's words, on every setting that is a choice (a choice parameter, a switch, a slot value with named positions, as InterfaceModel's optionCount), only the ones the panel offers (Play Mode's Kit is not), up to 128; a number has none, stepped or not (Voices). The page's option `choices` picks the control from it.
- The card shows the `main` settings in their order, each bound by its `setting=`; the modulator's card shows them all in one row, the drawn ones first (`oneRow`).
- Nothing in script names a type: a new module type appears with no page work.
- A card is made again only when its slot's type changes, or when a structure event finds the same type described with other settings; the other cards stay, a drag in them held. A name that changes ("VA" to "VA 1") is set on the card in place.

### Giving a type a picture

- No page work: the synth serves every picture the panel draws, worked out by the panel's own drawing code (the topic `pictures`). The card screen's choice of drawing and settings moved out of Rack.cpp's RackScreen into `cardScreen::planOf` and `lineOf`, which the panel's screen and the link both call.
- pictures.js only scales the served lines into the kit's picture box (its `path=`); the kit draws no fill.
- One subscriber takes the topic and tells only the cards whose entry the patch changed; a card's own repaint by the kit puts its handles back over the new line.
- Not served: a combined source's cycle, the values in use while a note sounds, a file's or an instrument's outline, the Layer cards' pictures (they paint themselves), the step sequencer's bars.

### What moved in the Play view and what did not

- The Layer, Arp and Chord lanes are topic strips (lanes.js); the Layer lane sits between the top card and the views.
- They are the kit's closed lanes, with a label on top and no upright name strip; they have no eye.
- A lane is as wide as what it holds, the Arp's and the Layer's the whole row; nothing there names a setting or a pixel of its own.
- The title bar, the top card, the hint line and the keys stay hand-written.

### The link additions

- Actions `slot.describe`, `slot.clear` and `view.set`; topic `modulators`; `name` in the chain topic's slots (see Topics and Actions above).
- Sources.cpp: the modulator row's list of settings moved into `sources::cardSettings`, which the row and the link both call.
- The made-up synth: generic knobs from modules.json, the descriptions, clear, view.set, the modulators; slot.setType now takes a shown name, refuses a type the slot does not take, and resets the slot's values.

### Left out

- "Open ›" lettered on a folded card: the page's folded card is its lamp and upright name, and the whole card opens it.
- The live dot on End: the engine's live record has no End value.
- The sample screen and the browser; a chooser opens a plain list of its choices.
- Copy between layers; the Matrix is a view of its own (The Matrix view).
- The strips of a row share its width by their content (style.css, a `.strip-row` of synth.js's list in lists): each starts as wide as its cards and the room left is shared out, so no strip has a fixed share. Where the row's cards need more than its real width, strip.js gives up room one step at a time from the right, only until the row fits: a wide card narrows, then a card folds; a strip's only card never folds, it drops its picture, then shows a knob fewer, the rest reached by its arrow (the kit's own step to all its settings, raised over the strips). The card last opened or widened gives up its room last. A row fits again when its width changes or a card in it changes size by something else (the kit drawing it after the fit measured).
  - The split by need, set by that fitting pass on the lanes: each as wide as its whole cards, the room left to the strip whose cards gave up room (none given up: shared evenly), so Five Fx's folded Fx gets the room Master fx's one card leaves. A strip gives up room only while the row lacks it or its own cards are cut, never for another strip's. Each card's whole width is measured once, open, before anything folds; after the steps, folded cards open again from the left by those widths in the final split (the owner's "fold from the right"); one that does not fit whole opens narrowed by the same steps (wide state, picture, a knob at a time), and only where the row still does not fit does it fold back and reopening stop, so the open cards are the leftmost, the folded the rightmost, and the result does not hang on the order the steps and the layout ran in. A card the player opened stays open wherever it is.
  - A strip's cards count as fitting by their own right edges against its inner width as laid out after the split, in CSS px over the zoom, to a part of a pixel; not by scrollWidth, whole pixels at a zoom and counting what a card's parts draw past it, which folded a card more than needed.
  - A row that is not shown (its view hidden) is not fitted; it is fitted when shown again only where something asked for a fit meanwhile or its width changed, so a Play, Synth or Matrix switch draws no cards again (2026-12-29: 0.6 to 1 s down to about 60 ms to Synth and Matrix). A lane's open= state refits it only where its cards' fixed open state changes, and the component sets a card's attribute only where it changes, since the kit draws the card again at each set. While a row fits, a card's drawing only takes its width from the kit's own geometry (all the fit measures by), and each card changed is drawn once when the fit ends (strip.js `later`).
  - The fit reads the layout once, as it begins: the row's room, each lane's padding and gap, the widths of what is no card (strip.js `numbersOf`). From there it runs on numbers: a card's width is its geometry's, kept per card while the attributes geometry reads stay the same; a lane's cards fit where they need no more than the width the split gave it; a folded name's width is measured once per name, look and zoom. A card that ends the fit with the attributes it began with is not drawn again (2026-12-29, the stand-in's own timing: Synth or Matrix to Play 300 to 380 ms down to 50 to 65 ms, a layer switch in the Play view 550 to 720 ms down to 160 to 220 ms, layouts in a switch to Play 211 down to 20; the fits the same for all sounds and views, at 75 % and with long sample names).
  - A path picture whose box and line stay sets its line's path in place (the kit's `repaint`; its fill likewise, pictures.js), so a picture's drag adds no nodes for the picture.
  - A layer switch keeps the other layer's cards out of the page and unwired, so they watch nothing, and puts them back where their slot still holds the same type (synth.js; a topic lane such as Layer by its card's description, strip.js); a sound load or a type change (link.structure) lets them go. A fold, value or type change made meanwhile shows on return as on a fresh page.
  - The Mods lane's chosen tile is each layer's own (mods.js), so layer B's first tile is not carried back to A.
  - The room observer fits a row again only where its width or a card's size really changed: a card's first report, when it is watched during a fit, is the size the fit gave it (a layer switch fitted its row twice before, the second time to the same result; 160 to 220 ms down to 60 to 100 ms on the stand-in).
  - `python tools/kept_views_check.py` checks it: each of the stand-in's 8 sounds, after 27 view and layer switches, in each view and layer against a fresh page brought there (a layer B the switches added is added to the fresh page first). A difference fails it.
- A folded card is whole or nothing: its lamp and its whole name, upright where it fits, else across with the card as wide as its name; no picture, control, × or arrow.
- 27 December, the panel's Fold, empty lanes' words, modulator card, "+ Add modulator", tile drag and rings: the stand-in run with checks for Fold and Open through a fit, the tag, the words, the card's bar, words and dot, Matrix both ways, the add menu, a drag making a route and its ring, the pinned knob's ring, the bar's menu of two routes. JavaScript and CSS only. Not seen in a browser.
- 27 December, the mix block, the slot menu, a card dragged along its lane, a tile's words over a knob: the stand-in run with checks for the block's place, dot and foot, the menu's rows, dim states, Duplicate, Change type, Delete and Swap, a drag from the head (not from a knob or the picture) with its mark and words, and the can't-modulate words. The stand-in's lists are now NodeLists and its events capture, as a browser's: the rings' observer broke on a NodeList (fixed), nothing else did.

### Files and lines

- component.js 126, strip.js 63, pictures.js 65, synth.js 145, mods.js 53; 452 new.
- index.html now 198, style.css 124, page.js 66, titlebar.js 59.
- LinkBridge.cpp 170 more lines, LinkBridge.h 4; link-fake.js 119 more, 11 less; Sources.cpp 78 more, 70 less (the move), Sources.h 4.

### Checked

- The app built (CoolSynth_Standalone, Debug) with the C++ changes.
- Node's syntax check on every script.
- A stand-in DOM run under Node with link.js and the made-up synth, the Play view's checks first, then: the view switch both ways; each strip's cards from their descriptions, bound and none absent; the filter curve and the envelope drawn and redrawn by a knob; a type change from the head's menu with the other cards kept; a "+" adding VA 2 while VA 1 stays the same card; the dot; the ×; a Sample's chooser and its list; the Mods tiles and card; layer B's cards and modulators; a strip folded and opened with its cards kept; an html strip bound; a view not built refused.
- Not run in the app or a browser.
- 26 December, eight faults repaired (the measurements and "not on this page" hints out of the player's view, the scope's words, Split, the tempo in a host, long values, the envelope cards' "Env 1", the modulator's card, "(edited)", "+ Layer B" and the Arp button): the standalone and the test host built (Debug); the same stand-in run with a check for each, all passed. The panel's own code moved to be shared changed nothing there: `PlayStrip::scopeWords`, `mainKnobs::shortForm` and `splitPlaces`, TempoWell's wheel steps. Not seen in a browser or the app. The knobs' own short forms ("Rnd walk", "Dom 7", Strum's whole ms) are served since: the panel's tables moved into `mainKnobs::shortWords` and `strumShort`, which ArpBox, Rack and Sources take, and the link sends `mainKnobs::shortValueOf`. link.js measures a value again when it is laid out, so a card made while its view is hidden letters its short form too.
- 26 December, the Layer lane in both views and the top card's two sliders: the standalone and the VST3 built (Debug, web trial); the stand-in run with checks for the top card, the lane first in both views, two cards with one layer and four with two, Unison's settings only in Unison; all passed. Not seen in a browser or the app.
- 26 December, the cards' wide arrow: the stand-in run with checks for the Voices card's arrow and its rest settings when wide, the arrow's way back, the wide state kept when the card is made again, a card with no rest settings without an arrow, VA's and the Amp env's arrows, the Chord's arrow and keys; all passed. JavaScript and CSS only. Not seen in a browser or the app.
- 26 December, the top card from the panel's code: the standalone and the VST3 built (Debug, web trial) with the chain's chips, the meters' rules and `scope.show`; the stand-in run three times (the plain page, two retired option names in the address, `clip=1`) with checks for the chips' cards and order, the filter's mode, "+" and the combine word, a slot switched off left out, the scope's ring, colour, click and lock words, Clip in Volume's value line, no red peak mark; all passed. The sliders' shared width, the red dot and the pictures not seen in a browser or the app.
- 26 December, the lanes from the synth, the pictures served, folding, short forms and choices: the standalone and the VST3 built (Debug, web trial); the stand-in run three times with checks for the Arp and Chord lanes made by the strip and component from their topics, Plays an upright switch and Oct a knob, Learn a lamp, the captions, the pattern part, the Chord's keys part and its width, a folded card's whole name with no control, VA drawn from served points; all passed. The panel's moved code (`cardScreen`, `arpKnobs`, `shortWords`) changes nothing it draws. Not seen in a browser or the app.
- 26 December, the zoom, the rows, the hints, the menu and the keys: the standalone and the VST3 built (Debug, web trial). The cause of the chip without its mode: the chain measured its width with getBoundingClientRect, which the page's zoom shrinks, so the chips got narrower than their room and dropped the mode while room was left; fixed in the kit (`boxOf`). Master fx folding its only card: the old split gave a strip room only when the other could spare all it lacked; the rows now share by content. A Node check of `boxOf` under a zoom; the stand-in run three times with checks for a strip's only card never folded, no more cards folded than the row needs, the hint from the entry, the menu from the served entries with Lock through `setting.do`, the pitch wheel springing back, the mod wheel staying, the octave; all passed. The panel's moved code (`settingWords`, `Knob::hintLine`, `knobMenuWords`, `KeysRow::firstShown` and `wheelWords`, `bendRangeInView`, settingWhere's `between`) says and does what it did. Not seen in a browser or the app.
- 26 December, four flaws: the envelope cards' pictures blank in the app (the link's own copy of the envelope card had no `empty` false, so its plan drew nothing; it now takes the rack's `envelopeCardView`, which Rack::viewOf calls too); an upright switch's value under its pill now takes the short form where cut, as a knob's (VA's Shape between Saw and Pulse, "Saw>Pls 40%"); the fit's per-strip test by the cards' edges over the zoom, and a refit when a card changes size; the facts' `offered` (Play Mode without Kit). The standalone and the VST3 built (Debug, web trial); the facts group run, written and checked; the stand-in run three times with a check for each JavaScript fix, all passed. Not seen in a browser or the app.
- 26 December, blends and the row's split: VA's Shape and Modal's Material back to knobs (`blends`), the Fx row's split by need. The standalone and the VST3 built (Debug, web trial); the facts group run, written and checked, facts.js remade; the stand-in run three times with checks for both, all passed. A blend's short form ("Saw>Pls 40%", 66 px in mono 10) is still wider than a knob's value line (56 here, 58 on the panel's card, which cuts the whole text there too): left for the owner's pick of a shorter form. Not seen in a browser or the app.
- 26 December, the synth's own menu in place of the page's drawn one: the standalone and the VST3 built (Debug, web trial); the stand-in run three times with checks that a right-click sends `menu.show` with the setting and the point, draws nothing, a press after it sends `menu.close` once, and `link.type` types on the knob; all passed. Read first: JUCE's PopupMenu source (a menu closes on a click outside only after the pointer was over it, or when no JUCE window has the focus) and the forum on menus in scaled hosts ([46075](https://forum.juce.com/t/popupmenu-scaling-issue-on-windows-hidpi/46075): the async menu with the target component and a point as its area, as built; [66379](https://forum.juce.com/t/getscreenposition-ignores-the-scale-factor-in-cubase-reaper-on-windows/66379): wrong screen places in some hosts at 125 %, fixed in JUCE's wrappers since December 2025). Nothing found on a PopupMenu over a WebView2. Not seen in the app or a host: the menu's place, its scale, its keys while the page has the focus.
- 26 December, the menu's gaps: MIDI learn, a macro's Rename… and Clear and the notices on the page, through shared functions the panel calls too; the standalone and the VST3 built (Debug, web trial); the stand-in run three times with 13 more checks (the learn mark and tag, Escape's `learn.cancel`, a heard control, a notice standing over the mouse's words and ending, Rename… typed on the name line, Return's `macro.rename`, an empty name, Escape in the box); all passed. Not seen in the app: a real controller learned from the page, the amber tag's look, Rename… on a page (none shows a macro's knob).
- 26 December, seven flaws seen in a browser at 1210 wide: the browser's filter lists stacked and running out of the box, the loaded row dim (the made-up synth marked Five Fx's instrument missing; now Quill Tines'), five like stars (no ratings in the made-up synth, the lit amber the card's, dark on the well), no head line over the Matrix's columns, Layer B's group with one layer, a switch's hint its name alone (the card gave it a hint= of its own, which the kit's hint line prefers), folded cards between open ones (the unfold pass opened any card that fitted, not only from the left). The standalone and the VST3 built (Debug, web trial) and the panel's standalone; the stand-in run with a check for each, which fail on the old files; the b7 check now asks that the first folded card would not fit. Not seen in a browser or the app.

## Options and the compare page

A design choice is built into the page's own code as an option, so the value the owner picks simply stays and nothing is converted from a mock-up.
`page-play/options.js` is the one place the address is read for them.

A part declares its option once, beside the code it switches, with `Options.declare(name, { about, values, default, see })`: a line saying what the choice is about, each value with a short label, the default, and optionally the address words that show it (`see: { view: "synth" }`).
It gets the value back; `Options.get(name)` gives it again.
The value comes from the address, `opt.rows=mods-above-fx`, several at once (`?opt.rows=mods-above-fx&opt.idle=knob`), else the default.
An unknown name or value is logged in the console and the default stands; nothing shows on the page.
The root element carries the class `opt-<name>-<value>` for CSS.

An option is a setting of a shared part (the strips' list, the one Layer lane, a rule set under the root class), never a copy of a part.
Keep them few.

Retiring one once the owner picked: delete its declaration and the branches of the values not chosen, in script and CSS, so the chosen behaviour is plain code.

`page-play/compare.html` shows the page once per value of an option, each in a frame that fits the page as its window does, its label above it and a link that opens that value alone.
Side by side, or one at a time with the labels as tabs (`layout=tabs`).
`compare.html?option=rows` compares rows; any other words go to every frame as they are (`&view=play&opt.idle=knob`), and the option's `see` words are added where the address does not give them.
`compare.html` alone lists every option with its line and a link to compare it.
It reads the declarations from the page itself, loaded once in a hidden frame, so it needs a server (a file link cannot read the frame).
The made-up synth starts on `sound=<n>` and in the Synth view with `view=synth`, for the comparisons; in the app both do nothing.
Its sounds 6 and 7, Static Hit and Velour Stack, are the factory sounds with the fewest and the most parts.
`open=all` starts the page with every card wide, as if each arrow were pressed; the fitting still narrows them where a row lacks room.

The owner's way of working on the page (26 December) has three steps: a sketch of labelled blocks at true size, a mock-up in the real page from the kit's real parts on the made-up synth with no C++, then the build with C++ serving the data, checked in the app.
Each step starts only after the cheaper one is approved.
The designer hands in a sketch or a mock-up as a folder of his own, `docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>/`, one pull request each (since 29 December; docs/design/prototyping/README.md).
`index.html?mock=<folder>` (mockup.js) lays the folder over the page on the made-up synth: its mock.css after the page's styles, its mock.js once the page is up; inside the app the word does nothing, as link-fake.js is never loaded there.
`compare.html?mock=<folder>` shows the page as built beside it; with `sketch=` or `option=`, every frame gets the folder.

A sketch is one HTML file of the kit's `cs-block`s, labelled plates sized by the tokens' names (`h="cs-lane-height"`, `w="knob-large"`) and laid out by the file's own CSS grid or flex; how to write one is in `docs/design/prototyping/sketches/README.md`.
`index.html?sketch=<path>` (sketch.js) shows it in the window's frame: the real title bar, hint line and keys, the file's blocks in place of the top card and the views; the path is from the checkout's root, `sketch=` alone shows the frame with its room measured.
`compare.html?sketch=<a>&sketch=<b>` shows sketches side by side or as tabs, labelled by their titles; `theme=fresh`, a start word of the stand-in, shows them in Fresh.
Since 0.42.0 the Theme row has six looks: Ice, Fresh, and four made from a palette in kit/palette-looks.js, Graphite (warm grey metal), Studio (flat greys, after Live), Ember (dark greys and orange, after Bitwig) and Prism (deep indigo, tinted lanes). The synth saves a look by its place in `panelThemeNames`; nothing saved opens in Studio (`defaultPanelThemeName`), which shares Ice's picture glass in its own greys (panel-look.css). `theme=<name>` on the stand-in opens in one, `compare.html?theme=all` shows all six.
Each look also gives hueWordsCap and hueWordsFloor, the lightness a hue's words keep to (a Matrix route's source name), and wellOffInk for a browser row whose expansion is missing, so both read at 4.5:1 (0.43.0).
Sketches of real questions live in `docs/design/mockups/<name>-<date>/`, untracked; `docs/design/prototyping/sketches/example.html` is the tracked example.

The seven options of 28 December were picked the same day and are plain code: the Arp window shows the pattern over the two Euclid loops (`arpwindow`, `loops`; arp.js); the room the Arp row leaves goes into the spacing of the Arp card's controls (`arprow`, `spread`; strip.js `spread`); the Synth view's pinned knobs have their name and value beside a 48 dial in 60-high places (`pinrow`, `panel`; the size class `knob-beside`); the Play view's large knobs stay 88 (`playknobs`, `now`); each Mods tile draws its modulator's own curve in its family's hue, dim while it moves nothing (`modtiles`, `own`); a card picture is filled under its line where the synth serves `fill` (`picturefill`, `panel`); the Layer cards have no pictures (`layerpictures`, `none`).
The stand-in's start words for the Arp window: `arp=on`, `euclid=on`, `chord=60,64,67` (notes held from load).

The knob's cap is drawn in its own SVG (`capedge`, picked `vector` on 28 December): kit.js Knob.render in the kit's source, carried into `shared/kit/` as the same change, so the rim where the cap meets the ring is smooth; designer.css's ring mask is gone, and Knob value arcs Off hides the `.cs-ring` group alone.

A knob's value arc is its section's colour; the envelope cards' the envelope purple (D567), and a plain knob's (the Pinned knobs and the Play view's big ones, the Layer row, any knob outside a section) the look's `plainArc`: Ice's value band pink, Fresh's ink. Before 29 December Ice drew the plain arcs in its ink, as dark as the track, and the envelope and Layer arcs in the amp colour, the card plate's own, so the band did not show. Ice's track is dark and its plates pale, so no colour stands 3:1 from both; the arcs stand at least 3.6:1 from the track, and from the plate as far as the designer's section colours go (yellow 1.2:1, light blue 1.3:1, which differ by hue).

The faders are the old screen's (0.40.0, the owner's release list), plain code in the kit's source and copy: Volume's 0 dB a fifth below the top with the boost's travel above it, its track filled as the layer faders', amber only past 0 dB; an unused fader's travel and value greyed, its meter kept dark.
The synth serves Volume's travel with the setting volumeMaster: `over` `{ setting: "masterBoost", share }` (InterfaceModel::travelOverOf, the share masterBoostTravel) and `moves` `volume.travel`; link.js sets the kit's `over-share` and `over-setting` from it and follows masterBoost, so a boost from a loaded sound, the DAW or undo shows.
`volume.travel` takes `{ phase: "begin" }`, `{ norm }` (the place on the whole travel), `{ phase: "end" }` and `{ phase: "reset" }` (a double-click: 0 dB, no boost), both settings one gesture and one undo step (InterfaceModel::masterPlacesAt); typed words go through linkSetText ("+6 dB" the boost, "-3 dB" the Master Volume, masterPlaceOfText).
Volume's text and hint read it as it plays, "+6.0 dB" while boosted (volumeText), sent in the same tick as the boost; the fader carries the state `boost` meanwhile, which read_screen lists. MCP's `click` with a value on a part with `moves` goes through that action (screen.js), over Volume's whole travel.
The stand-in serves the same (its own copy of the share, beside its other made-up synth rules); `boost=6` starts the boost at 6 dB; FX Mix is idle with no master effect (sound 2); overlapping setting gestures count as one step (`LinkFake.gestureSteps()`).

The Arp's large view: the owner picked it on 28 December from two page options (`arpview`, `arpviewsize`, now gone; the size `overscope`), and it is plain code (arp.js `arpView`).
A click on the Arp window (the sign the cards' large-view mark at its title's right, style.css `.large-mark`, alone, with no button face; the button round it, `arp.open`, is the place to click) or on the arrows at the top of the Arp lane's tag shows it in the lens's place, and the same again closes it (see Large views). `arpview=open` in the address opens it at load.
While it is open the lens is hidden; the Arp window stays beside it, marked open; the knobs, the Layer and Chord row and the Arp row stay under it and work, so its head is the box's title and × alone.
Under the head a well a column a step: the pattern's notes with the beats' lines and the step playing shaded (the topic `arpPattern`), each step's velocity and length bars (`arpStepVelocity1` to 16, `arpStepLength1` to 16) and its numbered on/off key (`arpStepOn1` to 16), its note and octave buttons (`arp.setNote` on the topic `arp`'s `stepNotes`), and the two loops' dots; a step past Steps dim.
The step rows share the well's height, the notes about three fifths, velocity under them, length thin, the keys a number high (style.css `--arp-view-*`). The well's glass covers its padding, as the small Arp window's, so the rows sit inside it at the lens's padding.
A bar is dragged as a knob is: `Link.begin`, a set a frame, `Link.end`, one gesture and one undo step, the bar drawn at once; a key's click is a set of its own, one undo step.
The hint line takes the synth's words for a bar or a key, a setting's `says` (LinkBridge `hintsOf`, Cards.cpp `arpStepWords`: "Length, step 3  50 % of Gate 60 % = 30 %", "Velocity, step 3  50 % of the key's velocity", "Step 3: on"), followed by "drag" or what a click does.
read_screen lists each step's bars and key by their settings (`setting=` with `data-link="off"`, so link.js leaves them to the view), the buttons as `arpView.notes.<step>` and `.octave`, and the loops as `arpView.loops.trigger` and `.note`; `click` takes a bar's value, a key, and a button's row as its `choice`.
A value moves only its own step's marks, a note pick only its own step's buttons, the step playing moves the shade alone, and while closed the view follows nothing.
Where a column is too narrow for "Order" or "+1 oct", the note and octave buttons show short words ("Ord", "+1"), checked at a new size or new buttons only; read_screen keeps the long words (`aria-label`).

Editable pictures: a well that takes drags and clicks shows it, the owner's pick of 28 December ("grips"; the Arp's large view first, later the envelopes, filters, LFO shapes, EQ and sample).
The well carries `data-editable` and is a shade lighter than a display's (`--edit-well-lift`); a draggable mark's group carries `data-grip` (`y` or `x`, its resize cursor) with an `.edit-grip` notch just inside its moving edge, faint at rest (`--edit-grip-rest`), full under the pointer and while held (`data-held`). style.css holds the rules, for any picture.
A picture's handles come from the synth: the topic `pictures` gives a key its `handles`, each `{ name, x, y, axes, kind, says }` (0 to 1 of the box, down; axes `x`, `y` or `xy`, `xy` the move cursor; kind `point`, `bend`, `bar`, `flag` or `band`, a span in the flags' tag row dragged whole), with `label`, `wheel`, a bar's `w` and `base`, a band's `w` and a flag's `side` where they help; a card's small picture names the large view a click opens (`opens`, also on the scope topic's `env`), and a large view carries `name`, `card` and `rulers` (`{ x: [{ at, words, main }], y: [...] }`).
grips.js draws them in any well and sends what the mouse does: `picture.drag { key, handle, x, y, fine, phase }` (begin, a move a frame, end; Shift is `fine`), `picture.reset { key, handle }` on a double-click, `picture.wheel { key, handle, steps }`. The synth maps them to its settings, one drag one undo step; the page maps nothing and holds the handle at the pointer until the answer to the release is in.
The hint line says the handle's `says` and its mouse words; each handle is a part for read_screen (`<key>.<name>`), and `click` with a choice "x y" moves it as one drag.
Served by the synth and the stand-in alike: the step sequencer's bars on its Mods card (a stroke across draws), the Ladder, SVF and Diode filters' handle on their card (Cutoff sideways, Resonance up and down), and the large Amp Env and Filter Env (three points and a bend handle a curve, a time ruler with the note-off line) and the EQ (four numbered bands, Freq and Gain, the wheel Width). The EQ's card picture is served with its handles, its `opens` and a `gap` (8): the page edits it in place while every two bands lie that far apart at the size it draws the picture, its mark opening the large view, else a click anywhere on it opens it (v0.35.1's rule, measured on the picture as drawn); in the stand-in `slots=pA.i1:EQ` in the address puts a type in a slot, `picture=pA.amp.large` opens a large view at load.
In the synth `interface/PictureEdit.h` holds the geometry once, the old panel's: where each handle is and what a place on the picture sets. A drag begins each setting's gesture at its first touch and ends them all at the release, so a stroke across the bars is one undo step; the envelope's time scale is held while a drag is on and fitted again after it.
The `pictures` topic goes out as a patch after the first: only the pictures that changed (`{ patch, cards, gone }`, link.js puts them in), so a drag sends one picture a tick.
A card picture's large view opens in a box over the dimmed views (bigpicture.js), the owner's pick of 28 December; it closes as Large views says.
A large view may carry `buttons` for its head (`press`, `toggle` or `count`, sent as `picture.press { key, button, value }`), `words` while it has nothing to edit (the card's small picture drawn faint behind them, so an LFO not drawn shows the shape it plays), `adds` (a double-click off the handles is `picture.add { key, x, y, free }`) and `spans` (a loop tinted). Alt is `free` on a drag: off the synth's snap.
The drawn LFO (an LFO card's picture opens it): points and a bend handle a line on a grid of 1 to 16 (8 at first, kept with the sound, not a host setting), the starting shapes Sine, Triangle, Saw, Square and Random steps, and Steps, a bar a grid cell drawn across. Any edit sets Shape to Drawn.
A Sample (its card's picture opens it): the flags Start and End at the top, Loop Start and Loop End at the foot while a factory sample loops, with the loop's band between them that moves the loop whole, its length kept (v0.35.1's loop band; the part `<key>.loop`), the crossfade's handle, Snap to zero (on at first). Its `zoom` makes the span shown the page's: the wheel zooms, Shift-wheel scrolls, the overview strip under the well drags it and a double-click there shows the whole. The page tells `picture.view { key, from, to, columns }` (no columns when it closes) and the synth serves the handles and rulers over that span and the peaks apart from the cards, `waves` (the span's) and `overviews` (the whole's), so a flag's move sends neither again.
Its selection is v0.35.1's: a drag off the handles (the entry's `selects`) is `picture.select { key, x, y, phase }`, the pointer's place; the synth keeps it in the recording's places and serves `selection { from, to, words }` across the span shown, shaded in the part's colour with its edges, its times and length on the readout line. Set start and end, Set loop (Loop turns on; dim where the recording plays its own loop, a player's file or an instrument) and Zoom to selection sit in the head after Snap to zero, dim without one (a button's `dim`), each one undo step with Snap to zero applied; Zoom to selection changes only the view, asked of the page as `zoom.ask [from, to, n]`. A click, a press off the wave or on the overview, a flag taken, another recording and closing let it go; the MCP's `<key>.select` takes "x0 x1" as one drag.
Checked (29 December): headless on the stand-in at 1280 by 987, Ice and Fresh: the head holds the title, Snap to zero, the three buttons and × in one row with room to spare, no console errors, the same timers as before, a press inside a flag's room moves the flag and one just outside selects. Not seen in the app.
A Grain (its card's picture opens it): the recording the grains read (a file's first minute), with the flags Position at the top and the grain's end at the foot, which sets Size; the same zoom and overview, no Snap. Its small picture, and the Sample's, is the recording's outline with those marks, as the old cards had. The stand-in serves it too (`slots=pA.g2:Grain&picture=pA.g2.large`).

The large view's layout was the option `largeview` of 29 December; the owner picked `under` the same day and it is plain code (bigpicture.js `layOut`).
Every card is laid out by one rule from its description (`slot.describe`, or the modulator's settings): the switches and choosers first, then the knobs, in the card's order, the same kit controls bound to the same settings as the card, each a part `<key>.knob.<setting>` for read_screen.
The picture is `--large-plot-h` high, twice as wide for a curve and four times for a recording (style.css `--large-*`); the controls fill as many columns as the picture is wide.
A readout line under the picture says the handle held or under the pointer, as the hint line words it (grips.js `readout`).
The Sample chooser in the box closes the view before the sound browser opens.
Checked (29 December, plain code): headless on the stand-in at 1280 by 987, Ice and Fresh, the Grain, Amp Env, Filter Env, EQ, LFO and Sample: no overflow, no console errors, no timer of its own while open, a knob turn and a handle drag one step each and each moving the other, closing by ×, Escape, the opener (a real press and the MCP's click, where the box leaves it uncovered) and a view switch. Not seen in the app.

The two of 27 December were picked and are plain code: the Play view is the picture view, direction A, "picture and knobs" (`play`), and the stage lens shows the true level in 12 dB steps (`lens`, the value `range`; below). An address with `opt.play=` or `opt.lens=` still loads, the word logged as declared by nothing.
In the made-up synth Quill Tines' Amp peaks at 0.08 as a note starts and halves every 0.35 s (the app's Comb Clav), the topic's `low` and `high` are its trace over its own peak, and `note=` holds a note from load (struck again every 2 s on Quill Tines).
The Arp's pattern sits beside the scope, the owner's pick of 27 December: a plate under the faders in the column beside the lens (lens.js `.lens-side` stacks what the page marks `data-beside="lens"`), the Arp's title on it, at most half the lens's height (`--arp-window-share`), idle with the Arp lane; the lane's `partsIn` names that box, so the Arp row holds its card alone.
The window shows the pattern with the beats' lines and the step playing shaded, over the two Euclid loops as rows of dots, a dot a slot, lit where it triggers, the slot playing ringed, dim while Euclid is off (the arp topic's `loops`); the dots are made again only when a loop's settings change, a ring moves when its slot does, and each row is a part for `read_screen` (`arp.loops.trigger`, `arp.loops.note`) whose value says its slots, hits and the slot playing.
The Arp row's room past its card goes into the spacing of the card's controls (the lane's `spread`).
Side by side, each value's frame is the window's shape, 1280 by the design height from the page (editor.js `EditorShape`), as wide as its share of the page, the page scaled whole inside it, its label over it.
The Play view's first row is the stage lens with the faders beside it (lens.js, below), then the eight pinned knobs large (pinned.js, the size class `knob-large`: the kit's own `diameter=` from the token `--knob-large`), then the Layer row, then the Arp a row of its own the whole width; the keys are thin (`--keys-thin`).
The Layer row is one strip row (lanes.js): Layer at its left only as wide as its cards (a lane's `hug`; the whole row alone, and the one cut where the row lacks room), the Chord only while the Play view shows, taking the rest to the row's right edge (`fill`), its keys the card's part that grows into it (`cardPart.grow`: the box inset as the card's picture box, as many white keys as fit at `--chord-key-w`, centred on the chord's notes; chord.js), the keys as long as a real keyboard's, a white key `--white-key-length` (4.5) times its width, at most the box's height, centred in it (keys.js `fitLength`, for any small keyboard drawn at its box's size).
In the Play view both lanes' cards are fixed open, a lane's `open: "view:play"` (strip.js, component.js `fixOpen`): Output as it is, Voices with its rest settings, the Chord with its keys; no arrow while the row fits, and the fitting pass narrows or folds them only after every other step (below). In the Synth view the Layer lane is as before.
The Arp is beside the views in a strip row of its own with `when="view:play"` (a row whose lanes share one `when=` takes it), after the Layer row; it holds its card alone, its pattern in the plate beside the lens (above), a part that grows (`growParts`) drawn in its box's size (arp.js).
The Chord's keys are drawn at their box's size (keys.js `asKeyboard`, `data-fills-box`), the box `--chord-keys-w` wide, 92 (about 55 % of the app's 168), its least.
Every cs-keys of the page has its black keys no wider than the kit's own share of a white key (0.6), so they keep gaps between them: the Ice look's fixed 14 was wider than the Chord's 11.2 white keys, so they touched. The fault is the kit's; it is fixed page side; the main keys keep the look's 14, narrower than that share there.
Fits at 1280, worked out from the kit's card geometry, not measured in a browser: the row holds 1230; one layer needs 776 for Layer (Output 226, Voices wide 508) and 373 for the Chord (its card 231, the keys' room 108). With Mode on Unison Voices is 670 and Layer 938, 81 too many; with two layers Layer is about 1358.
A row too tight gives up room in one order (strip.js; the owner picked "Pictures stay", 27 December). First the parts that grow shrink to their least: the Chord's keys to `--chord-keys-w`, the Arp's pattern to `--arp-pattern-least`. Then a lane marked to move (`movesTo`, the id of a lane in another row) leaves for the end of that lane's row, where the row's own lanes take its spare room first; the Chord moves to the Arp row this way, at its least, the pattern giving up the width. Then cards narrow behind their arrows, then they fold, then the fixed open ones let go: narrowed with their arrow back, then folded. Only then, where the row still lacks room, the parts that grow hide, from the right. A card the player opens by its arrow still wins its row and may so hide them; pressing it again brings them back.
After that the row gives back what it can: narrowed cards widen again from the left, each whole or by the same steps only until the row fits, then hidden parts come back where they fit. So a row with spare room does not keep a card narrowed it could now show whole.
Room left over goes to a lane whose part that grows is still shown (the Arp's pattern), the row's own before a guest.
A card the player opens by its arrow wins its row: it shows whole, its arrow turned, and the rest of the row gives way in the same order. A card narrowed only for room (the Arp) gets an arrow too. Where nothing can give way the arrow is not offered. One winner per row; pressing again puts the row back as the fit makes it.
Where the Chord sits is decided at each fit of the Layer row, from the widths the lanes need with their cards whole, never from where it sits now, so it does not swing back and forth; it comes back as soon as both fit again. With Unison the Layer alone fits; with two layers it narrows its Layers card, then its Voices card. The Arp row then lacks room too (the Arp card about 940 wide), so the Arp card shows knobs fewer, the rest behind its arrow.
The knobs come from the topic `pinned`, `{ knobs: [{ number, kind, id, name, tag, text }] }`, the shape C++ could serve straight from InterfaceModel's eight knobs: `kind` its KnobKind (`pin`, `default` for a free 5 to 8 showing its default, `macro`, `free`), `id` the setting it moves (knobTarget, a macro's `macroN`, "" for a free one), `name` knobName, `tag` knobTag, `text` the value's words; a knob with an id is a kit knob bound by `setting=`, a free one a dotted circle with "+". LinkBridge serves it (`pinned()`), knob 1 first; a pin's knob is bound to the pinned setting itself, so a turn moves that setting through the link's own drag (one undo step) where the panel's knob turns the macro's lane, which hands it on (the host's gesture lands on the setting's lane, not "1 Cutoff").
The Arp and Chord lanes have the Synth lanes' eye: folded, a lane keeps its name strip and the others take its room. As for the Synth lanes, the fold is kept by the page while it lives; nothing in the link or in C++ holds it.
The hint line's right end has the kit's own Keys switch (the state `keys`, shown or hidden), sent as `view.set { keys }` and followed from the view topic's `keys`, the panel's Keys (ViewState keysFolded, Board::toggleKeys).
The Synth view has the pinned knobs too: the same pinned.js row, each dial 48 across with its name and value beside it in a 60-high place (the size class `knob-beside`, the old panel's places), under the top card, always shown. Since 1.0.0-rc.2's feedback it has no switch: the hint line's "Hide pinned" and "Show pinned", the state `pinned`, the view topic's `controls` and ViewState's macrosOpen went; a kept `view.controlsShown` is read without error and ignored.
Checked (27 December, later): the frame unit has the overflow following the content past the frame and back with no animation frame, and the shown view's own overflow; the height runs have the lanes', the hint line's and the low row's tokens the served measures and the Layer lane's cards 91 with 4 over and under. Heights not measured: the stand-in has no layout.
Checked (27 December): the stand-in run thirteen ways, every address of before plus `open=all` and three runs with editor.js loaded, with checks for the Arp's arrow opening it whole and back, the eye folding the Chord lane, the Synth view's pinned switch, open=all, and `--fit-height` one value (987) across sounds, views, option values and two viewports; all passed. The stand-in has no heights, so what overflows the frame is not measured. JavaScript and CSS only. Not seen in a browser or the app.
The made-up synth's pinned knobs come in the order the panel gives after pinning in order: three pins and the macro, three defaults, knob 8 free (made up so a free one shows; the app shows a free 5 to 8's default).

### The height rule

The page is as high as the window in every view: the title bar at the top, the views' area taking the rest, the hint line and the keys at the foot, by flex alone (style.css).
cs-panel is a flex column with `min-height: var(--fit-height, 100vh)`; the face and the views' area grow into it. In a view the parts keep their own height at the top, so in the Synth and Matrix views the spare room is the views' area's foot; in the Play view the stage lens's row grows.
`--fit-height` is set by the fit (shared/editor.js `fit()`): the window's height over the zoom, so it is the window's height in the page's own px.
Since 0.43.0 the whole height, the zoom rounded down: before, a pixel was kept back, and the page's background showed as a dark line under the keys and a hair at each side, at every window size (measured on the stand-in at 1280 by 980 and 960 by 735, both views, one and two layers, keys and pinned row shown and hidden). The large band under the Play view's keys of 26 December went with the height rule above.
The measuring switch: `measureTallest()` puts `data-fit-measuring` on the root for its pass and takes it off in a `finally`; the stylesheet drops the fill under it (`html[data-fit-measuring] cs-panel { min-height: 0 }`). So the tallest state measured is the content's own height and the zoom does not creep. A new page that fills the window takes the same two rules.
How the zoom is worked out and what C++ keeps did not change.
Outside the app (no `__JUCE__`, `Link.live` false: a plain browser, a pane, a compare frame) the page has one size whatever the sound, view, option or viewport: 1280 by the panel's fullest height, `--fit-height` 990 (987 before 1.0.0-rc.2's feedback; editor.js `designHeight()`: the facts' `designHeights` measures summed as ViewState.h's "fullest two-layer panel", the strip, the pinned row, the editor's lanes, the hint line and the keys). The same zoom, min of the width and the height ratio, scales it whole into the viewport, centred across and at the top. Content taller than that is cut at the frame's foot, as in that window; the root's `data-fit-over` says by how many px in the state shown now. It is set at every fit: once the page has laid out, whenever the panel's size changes (the panel is observed, as the body keeps the frame's height), and every two seconds; a timer stands in where a page in the background gets no animation frames. Before this change (27 December) it was the tallest state's, and only the body was observed, so it could stay at an early 0.
Before (to 27 December) the frame was the tallest state measured, the largest while the page lived, so it changed with the sound (more modulator tiles, more rows), with what the page had shown so far, and with the Synth view's pinned row, which the measuring pass counted even while it was hidden. A part beside the views now counts in its view's pass only while the rest of its `when=` holds.
The 990 is the whole window: the top bar 48 and the top card to 216, the pinned row 8 under it and 68 high, the editor's lanes (each 8 under the one before: the Layer lane 102, Sources and Filters 102, Mods 150, Fx 102), the hint line 6 under the last and 26 high, the keys 68. Inside the app the window takes the page's measured tallest state, not this sum.
The page takes its vertical distances from the same served measures (page.js tokens, style.css): the face 8 under the bar and its sections 8 apart (`sectionGap`), the views' rows 8 apart (`laneGap`), the hint line 6 under the last (`effectsToHint`), the Synth view's pinned row at least 68 high (`controls`) with no padding over and under its knobs, the hint line 26 (`hintLine`).
Since 27 December the lanes are the panel's too: a lane 102 (`designHeights::lane`) with its cards 4 under its top and 4 over its foot (`laneTopPad`), so a card is 94, as Rack.cpp's; the Mods lane those 4 round its tiles (the look's 44) and its card, and between them, 150; the Layer lane 99 (`layerLane`), its cards 91. The kit's parts fit those cards: a card's controls start under its head at 20.5, and a knob with its name and value lines is 69, so their foot is at 89.5 in a 94 card and in a 91 Layer card. Since 1.0.0-rc.1's feedback the page's Layer lane takes a lane's height too (lanes.js, `designHeights::lane`), so its cards are 94 and keep the slot cards' 2.5 under the value line (in 91 the line ran half a pixel past the foot); at 1280 by 985 the Synth view leaves 4 px spare under Fx (the 6 to the hint line kept). Since 1.0.0-rc.2's feedback (the owner's option B) every lane keeps its height and its cards are 2 under its top and 2 over its foot (`laneTopPad` 2), so a card is 98 and its value line ends 6.5 over its foot; the Mods lane 2 over its tiles, the kit's 4 between them and its card (98), 2 under it; `layerLane` 102, as the page's, and the 990. The top card's low row is what the card's foot leaves under its plates (`topLayout` cardBottom, platesBottom, platesGap, cardPad: 28), its inset plates no padding over and under their buttons.
The facts generator serves them (27 December): `designHeights::lane` 102 (ViewState.h tightLane), `modulationLane` 150 (tightModulationLane), `layerLane` 99 and `laneTopPad` 4 (ViewState.h, which Rack.cpp takes); before, it served 109 and 158 from before 0.34.0, and the made-up synth put the four in itself. The prototyping kit's lanes take the same 102 and 150.
Expected outside the app, Synth view with the pinned row, in design px: top bar 48, top card 173, pinned row 70, Layer row 99, the Synth view 480 (lanes 102, 102, 150, 102, 8 apart), hint line 26, the keys 36 and 12 under them. That is 982, 5 inside the 987 (worked out, not measured in a browser); with the thick keys of before (56) it was 1002, 15 over.
Still taller than the panel's, not squeezed: the top card's plates (127 against the panel's 114: content, the faders' plate's least height), and the pinned row (its knobs 70 in a 68 row: the panel's places are 60 with the words beside a 48 dial, the page's knobs have them under a 44 one, a layout change and not a size).
In a browser's console this prints each part's height in design px and the over figure: `(()=>{const k=document.body.getBoundingClientRect().width/1280,h=e=>e?Math.round(e.getBoundingClientRect().height/k*10)/10:null,q=s=>document.querySelector(s),o={topbar:h(q('cs-topbar')),topcard:h(q('.topcard')),pinned:h(q('#pinnedSynth')),layerRow:h(q('#layerLane')&&q('#layerLane').closest('.strip-row')),synthView:h(q('#synthView')),hint:h(q('cs-hint')),keys:h(q('cs-panel > cs-keys')),fit:getComputedStyle(document.documentElement).getPropertyValue('--fit-height'),over:document.documentElement.getAttribute('data-fit-over')};document.querySelectorAll('#synthView cs-lane').forEach(l=>o[l.id]=h(l));console.table(o)})()`
Inside the app the branch is the one before, so nothing there changes: the window takes the page's measured tallest state once, and a taller state met later is fitted by a smaller zoom, never by resizing the open window.
The tallest state is measured per view (editor.js `measureContent`): each view alone, with the parts beside the views whose `when=` names it (the Arp row) and without the others, the panel's `view=` set to it and the page's files told at once (`EditorFit.follow`, page.js; the app is not told), so the chain row and the faders and the Mods strip are as that view has them, and the whole page measured. So the frame is one shape whichever view shows or was opened first.
Each view's height is kept; a pass after a change measures only the views the change was in (the part's `.view`), every view after a change outside them or a new window size.

### The stage lens

The Play view's large scope, direction A of the owner's pick (`docs/design/mockups/scope-directions-2026-12-26`, a still picture whose look it reaches, not its pixels).
One trace of the chosen stage in that stage's lane colour (the kit's `--cs-well-<section>`, the output `--cs-well-ink`), pitch-still, at its true level in 12 dB steps (the owner's pick, 27 December): the scale's top is 0, −12, −24 or −36 dB (lens.js `RANGE.tops`), the loudest at which the note's loudest peak so far fills a quarter of the box (`RANGE.fill`), stepping only louder during a note, its marks 0, −6 and −12 dB under the top, with a dashed peak line; the stage before it faint behind; one afterglow, the frame before.
Along its top the chain's stages as the selector, "Out" last, then the amp envelope's small shape with its moving dot and the padlock. Along its foot the stage's name, the one before it, and the note, pitch and peak.
At silence a flat dim line and "No note".
A stage's click scopes it, a second the output; the padlock holds it; a click on the trace is the output; all through topcard.js's own choosing (`TopCard`), so the small scope and the lens follow one choice and one lock. Hover says the stage, note and level on the hint line (`hint=` and the line's `say` while the pointer stays).
Each picture is an SVG drawn in its own box's size, its viewBox that size, so it is sharp at any size and zoom; the band of the columns' min and max is one filled path, never stepped.
The stages are the kit's chain chips (`cs-chip`: its name, ring, kind and missing dot), set in a flex row as wide as their names; the kit's `cs-chain` itself lays its chips out by absolute places over two rows, so it does not fit a row. A chip's click is what it does today; a chain chip has no right-click today either.

The topic `scope` keeps its fields of today (`who`, `stage`, `words`; its 192 columns, since 0.41.0 the trace's alone) and adds the lens's, served from the engine's live frame as it is (LinkBridge.cpp `addLens`; no engine change, nothing more on the audio thread: the record the bridge already copies each tick):

- `trace` `{ low, high }`: the scope's 192 columns of two cycles of the stage shown, min and max, at their true level: 1 the full scale, 0 dBFS (a voice's stage after the voices' headroom, as the engine records it), to 0.00001 so a -60 dB tail is not served as silence; the topic's `low` and `high` are the same columns over the window's own peak, as the panel's scope draws them stretched to its box. A bus stage and the output are the mean of left and right, so a wide sound reads some 10 dB under the Out meter, which takes the louder side (Comb Clav's C3: Out -31.7 dB against the meter's -21.9 dB). The made-up synth makes 1024; the page draws either at its size. More would need the engine's LiveScope wider (its `minMax` 2 x 192 bytes, the record's size and offsets asserted in LiveTap.h).
- `before` `{ card, name, kind, points }`: the stage before it, the engine's 128 points of that stage's trace; after the sources their mix, the sources' traces added point by point (the engine has no trace of the mix), named "VA + Noise", card ""; null for a source.
- `stages` `[{ card, code, name, kind }]`: the chain topic's chips of the layer the stage shown lies in (else the layer scope.show named, else the layer in view), the master's, then the output; a filter's name with its mode; `code` the scope code `scope.show` takes, `kind` source, filter, amp, effect or out.
- `chosen` the card whose code the record shows, else the layer's Amp, else the output; `locked` the padlock as `scope.show` last said it.
- `sounding` (the scope's `who` not 0), `note`, `pitch` (the scope's sync in Hz, else the key's), `noteName` of the newest note (the last one while it rings out), `peak` (the scope's, in the trace's unit).
- `env` `{ stage, progress, level, attack, decay, sustain, release }`: the layer's Amp Env, the engine's stage in the lens's words (a delay shown at the attack's start, a hold at the decay's), its progress, its level over the note's own peak as the panel's mark reads it, its times in seconds and sustain 0 to 1 (`cardScreen::envelopeOf`, the card's picture's).

The made-up synth computes believable waves from a few harmonics per source type, a two-pole filter at its cutoff against the note's pitch, the envelope's level and a small change per effect, so the trace changes with the stage and the held notes.

### The rehoused top

In the Play view the top card is its low row alone: Brightness and Space, the sound's name with its arrows, Init, Save and Revert.
Its chain row (the chain and the small scope) is hidden there, its stages being the lens's; the faders' plate moves beside the lens, as tall as it, and the faders and their meters are drawn at the plate's height, the value under them as before.
The kit's lettered fader places its groove, ticks and cap in shares of its travel, so topcard.js only marks it `data-at-box` and the stylesheet gives the travel and the window the plate's height; in the top card's chain row they keep the kit's 91.
In the Synth and Matrix views the top card is as before; lens.js moves the faders back and draws the chain again in its width.

The four of 26 December were picked by the owner the same day and are plain code:

- `choices` as by-count (component.js): two to four choices an upright switch with its words, more a knob, a number always a knob, from the description's `choices`, a blend (`blends`) always a knob. Only the cards the component makes follow it; the Arp and Chord lanes are written by hand. The upright switch rather than joined buttons: the kit's card lays out only knobs, upright switches, amounts, readouts and hair lines in its row. From four positions its words are set tight (line height 1). The made-up synth's Play Mode has five words (Kit included), so there it is a knob; in the app it has four.
- `cardrows` as fold (strip.js): no scrolling; a wide card narrows first, then cards fold from the right to the kit's folded card (its on/off and name, no picture) until the row fits, a strip's only card never (see The Synth view page, Left out); the card last opened or widened stays; a click on a folded card opens it and folds another. For the Synth view's rows and the Layer lane alike.
- `savebuttons` as light: Init, Save and Revert as light raised buttons.
- `arplane` as wide: the Arp lane the whole width with the pattern's picture.

A wide card stays one row (the kit's normal size), a folded one keeps the card's height.

How others do it, read 26 December: Diva names its voice modes (poly, duophonic, mono, legato) as one choice ([u-he](https://u-he.com/products/diva/), [KVR](https://www.kvraudio.com/forum/viewtopic.php?p=6983781)); Pigments has Mono and Legato and the voice count side by side in a Mode section ([KVR thread](https://www.kvraudio.com/forum/viewtopic.php?p=8097477)); Ableton folds a device to its title bar by a double-click or Fold, and a long chain scrolls ([Live manual](https://www.ableton.com/en/live-manual/12/working-with-instruments-and-effects/)); Bitwig's device header carries the device's on/off and name ([user guide](https://www.bitwig.com/userguide/latest/introduction_to_devices)), nothing found on folding there.

Checked (26 December): the standalone and the VST3 built (Debug, web trial) with LinkBridge's `choices`; the stand-in run three times (the defaults; by-count, fold, dark, narrow; buttons, fold), with checks for each option's root class, the control kind for 2, 3, 4 and 6 choices and a number per `choices` value, a switch sending its word, Five Fx folding from the right, a folded card opened with another folded, a wide card narrowed first and its choice kept, the Layer lane folding, the narrow Arp card; all passed. Not seen in a browser or the app.

Checked when the four were retired: the stand-in run with no option declared and none of their root classes, a retired name in the address only logged, by-count's controls, the folding rows, the wide Arp lane, and every made card under the head-row rule (from the structure and the stylesheet; the stand-in has no layout, so the head and the controls not touching is not measured); all passed. JavaScript and CSS only. Not seen in a browser or the app.

The three before them were settled by the owner on 26 December too: `rows` as Mods above Fx; `idle` as the whole knob fading (the Ice look's idleWhole); `layerlane` replaced by the Layer lane as the first row of both views, with one layer too.

In the app the page's address is made in ScreenView.cpp (`index.html?v=…&fit=…&tall=…`) and takes nothing else, so the words cannot reach it yet.
It would need C++ to append a query, for example from an environment variable such as `COOLSYNTH_WEB_TRIAL_QUERY`.

The fit's tallest state is measured per view where the parts are; the Layer lane sits outside the views and keeps its height with two cards or four, so every measurement holds it.

## The designer's styling

The Play and Synth page wears the designer's values over the kit's Ice look in one stylesheet, `src/screen/shared/designer.css`, loaded by page-play after the kit's CSS and style.css.
A look of his comes in only by the lead's hand, after the owner picked it on his mock-up (docs/design/prototyping/README.md, "His look").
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
- Section colours: he draws the Mods and LFOs light blue, the envelopes #b9a8ff and the step sequencer #ffd166; the app's colours for meaning (the old panel's guide: Mods yellow, envelopes purple, the sequencer lime) stay.
- The title: his word mark is set in TT Racing; the page keeps the kit's picture and its own fonts (Inter, JetBrains Mono), and no font of his is copied or loaded. The six title proposals are left alone.
- The sound's name 270 wide (his) does not fit the low row beside the one-layer knob grid; the page keeps 220.
- His layout places Layer A, B, Matrix and the view switch in the low row and the faders' plate differently; the page keeps the app's layout.
- "+ Add modulator" and the Matrix button under the modulator's picture: the page has neither (adding a modulator is not on the link); the add tile's style is set for when it comes.
- The Raised button and pill tests are drawn in a warm grey that no other drawing uses.
- Learn's line: ChordLearn draws it from the cap's right edge, Consolidate starts it 4 inside the cap and ends it 4 further into the knob's column; they disagree, the page keeps the kit's (from the cap's edge, 19 long).
- The modulator tiles' picture: drawn 90 by 18 in ModHide, ModHideTall and Consolidate, the kit's look has 90 by 16 (a look measure, not this stylesheet); unchanged.
- Consolidate's other changes (the driven dot, the unpin × at the top, "Fx" and "Master fx", the Arp's Offset) are not parts this stylesheet styles; left to the page's own work.

### The panel's look

The owner compared the page with the C++ panel on 27 December 2026 and found the panel better looking, so the page now follows the panel's own code where the kit's copy falls short. The kit's copy is older: it was drawn from the designer's earlier files, before the panel's later decisions on the top bar, the low row and the keys (D604, D647, D653, D667).
The panel's values are tokens and rules in `shared/panel-look.css`, loaded right after designer.css (so `kit=1` still shows the plain kit; split from designer.css on 29 December, which now holds the designer's values only), with small additions in keys.js (the mod wheel's fill), topcard.js (the picked layer's plate in the chain, the other row at half strength) and index.html (Volume's 0 dB tick and amber).
The page now follows the panel in these: the navigation's recesses and filled picks, the Arp and Save lamps in the bar's cyan-white, the low row's dark segments on the card's ground, the sliders' names, gaps and centre tick, held keys in the sources' pink with rounded feet and a foot line under the pointer, the wheels' rest line and fill, the chips' lamps, the knob's ring drawn over the cap's shadow, the Ice picture glass's black rim with its glint, cards 6 round, the Synth tags' ring under the pointer. In the dark look the faders' caps also stay the dark blocks.
The cards' richer small pictures need data the link does not serve yet (TODO.md).

## The web editor in the plugin

Begun as a risk check, the plugin's own editor as the Play view page in place of the C++ panel; since 0.36.0 it is the editor of the app, the VST3, the CLAP and the Audio Unit.

### Starting it

- Any build makes it: the app's window and a host's plugin window both show the Play view page, from the pages built into the program.
- A host started with `COOLSYNTH_WEB_PAGES` set (from a cmd window, so it inherits it) reads the pages from that checkout's disk, and a saved file reloads them within a quarter of a second.
- In the trial the web editor was chosen with `COOLSYNTH_WEB_EDITOR=1` in a build folder of its own; both are gone.

### What the research said

- JUCE's forum has the same question many times and no fix from JUCE: a focused web view keeps every key and the host's space bar stops ([forum 50729](https://forum.juce.com/t/can-webbrowsercomponent-forward-key-presses-to-the-daw/50729), [forum 62439](https://forum.juce.com/t/webview-and-keyboard-input-propagation-issue-to-the-host/62439), [forum 63987](https://forum.juce.com/t/fixing-webview-keyboard-focus-issue/63987)).
- WebView2 gives its host only accelerator keys (Ctrl and function keys), not letters or Space (WebView2Feedback issue 468, cited in forum 50729).
- What others do: the page tells native code which keys are not its own, and native code hands them to the host. On Windows by SendInput after moving the focus, which the thread found fragile, a loop back into the web view without the focus move, and in one report no playback in Ableton and FL; FL Studio wanted the grandparent window.
- WebView2's newer `AllowHostInputProcessing` sends keys to the host first ([Rick Strahl](https://weblog.west-wind.com/posts/2025/Aug/20/Using-the-new-WebView2-AllowHostInputProcessing-Keyboard-Mapping-Feature)), but it is a controller option JUCE 9 does not let us set.
- JUCE's own C++ windows post a key their components leave unused to the parent window (`HWNDComponentPeer::forwardMessageToParent`, juce_Windowing_windows.cpp); that is how the C++ panel's unused keys reach a host today.
- User data folder: environments with the same options share a folder and one browser process; a folder in use with other options fails ([process model](https://learn.microsoft.com/microsoft-edge/webview2/concepts/process-model), [user data folder](https://learn.microsoft.com/microsoft-edge/webview2/concepts/user-data-folder)). The default folder is beside the host's exe, often not writable; forum reports had Reaper and Bitwig fall back to the old IE control until a temp folder was set.
- Reopening: one forum thread had no picture after closing and reopening, with the web view kept by the processor ([forum 57099](https://forum.juce.com/t/webview2-has-no-display-when-reloading-inside-a-plugin-editor-wrapper/57099)); JUCE's own WebViewPluginDemo makes the web view in the editor and the temp folder as user data.
- DPI: forum reports of blurry text in Live with custom scaling, and of the web view's bounds not following a move to a screen of another scale ([forum 58923](https://forum.juce.com/t/bug-webbrowsercomponent-webview2-backend-ignores-dpi-change/58923), [forum 55606](https://forum.juce.com/t/bug-7-0-3-win-ableton-webview2-and-custom-scaling-issue-high-dpi/55606)).
- Shipped pages: JUCE's WebViewPluginDemo serves a zip of the built page through the resource provider (`ZipFile`, `getResource`).

### The keys

- `shared/editor.js` sends every keydown and keyup the page does not use to C++ (`editorKey`).
  - Not sent: a key in a text field, a key a page handler already used (preventDefault), Escape (the kit's menus) and Tab (the focus).
  - Space's own default (scrolling, pressing a focused button) is stopped; a window blur is sent too.
- In the app: the computer keys as the panel's, only while they are on (the hint line's Keys). The view has its own `ComputerKeys` on the same keyboard state as KeysRow. Any key of theirs going down or up reads their places from Windows' key state, as the panel's keyStateChanged (off Windows from the page's own down and up); Space newly down is Hold; Z, X, C and V move the octave and velocity. Each frame ends a key let go with no event, and a program in the back lets them all go.
- In a host: posted to the parent of the editor's window as WM_KEYDOWN and WM_KEYUP (WM_SYS... with Alt), exactly as JUCE posts a key the C++ panel leaves. The focus stays in the page. In a host the panel plays no computer keys either: the host's own computer keyboard plays the synth.
- Ctrl+Z and Ctrl+Y: the synth's undo and redo; in a host with nothing to undo or redo, the host's, as the panel's rule.
- Works by construction: which keys the page sends, the app's computer keys and Hold, the undo rule, the message the host's window gets being the one it gets from the C++ panel.
- Only a real host can confirm: whether a host acts on a posted key (Live, FL Studio and Bitwig read keys their own ways; FL may want the grandparent), whether WebView2's own accelerators (F5 reload, Ctrl+F, Ctrl+P) take a key first, and whether a quick tap's key is still down when C++ reads it (the read comes a fraction of a millisecond after the key).
- The log names the host's window class once per view, so a host that ignores the keys can be told apart from one that never got them.

### Instances and reopening

- Each editor has its own view: its own LinkBridge to its own processor, its own timers, its own `ComputerKeys`.
- The web editor takes the live record's first reader, the one the panel had; the trial's second window, which took the other, is gone.
- One user data folder for every view, `%TEMP%\CoolSynth-webtrial`: every view's WebView2 environment is made with JUCE's same default options, so they share one browser process, also across programs.
- Closing: the timer, the hop from the audio thread and the parameter listeners stop, nothing more is sent, the attachments go, then the web view, then the bridge (its drags ended, its keys let go), then the computer keys' notes.

### Size and no scrolling

- The page never scrolls, in any view, at any size: no scroll bar, and the wheel, the keys, a selection's drag or a focus jump move nothing (shared/editor.js).
  - Before, the page was zoomed to the width alone and only its sideways overflow was hidden: a page taller than the window got a scroll bar at the right, and the wheel moved it the few pixels it overflowed.
  - Now the root and the body clip their overflow, overscroll is off, a scroll that happens anyway is put back at once, and the wheel does nothing outside a control that uses it (the kit's knobs) or an inner part that scrolls; Ctrl+wheel (the browser's zoom) too.
- Where the web view's text does not follow the zoom, the fit scales the body as a whole instead (editor.js `textStays`, a transform; D724). WebKit up to 26.5 at least draws text of 9 px and more never under 9 px of the window ([its source](https://github.com/WebKit/WebKit/blob/main/Source/WebCore/style/StyleFontSizeFunctions.cpp), where that least now scales with the zoom; Playwright's WebKit 27.2 has it). Below a zoom of 1 the words stayed larger than the page: labels ran into each other, and the title bar was wider than the window, its gear outside it, more or less by the window's size and the length of the reading. It is seen on a text of its own as the page starts, not told by a version. WebView2 and newer WebKit keep the CSS zoom.
- The fit: the page's tallest state is scaled by CSS zoom to fit both the width and the height, the rest the page's background (the sides when the window is wider than the page's shape, the foot when it is taller).
  - Text is laid out again at the new size; canvases (the scope) are scaled and may soften above 100 %.
- The tallest state is measured by the page, not assumed: the content now, and once more with both views and their hidden parts shown (two layers' Layer lane, one layer's knob grid), every strip open and the modulator's card shown, undone before the browser paints.
  - Measured once the kit has drawn, the link is up and the fonts are in; then the state shown alone at each change of the content's size.
  - The pass over every view runs again only when a strip's row, a lane, a card or a part shown by a state is added or taken away, or the window's size changed, and only while nothing is pressed, no key is down and no note sounds. Outside the app it never runs.
  - In 0.36.0 it ran every two seconds and at every size change: about a second each with many cards, the page frozen meanwhile.
  - The largest of a page's life counts, so the zoom stays put when a view switches or a strip folds.
  - A modulator's card that was never there cannot be measured: when one comes, the zoom gets a little smaller.
- The page tells C++ what it measured (`editorFit`, a log line "page fit"); C++ keeps the largest of the program, and of the last program in `%TEMP%\CoolSynth-webeditor\play-page-height.txt`, and hands it to the next page as a floor (`tall=` in its address).
- The editor opens 1280 wide and as high as that measurement, both times the kept scale (Preferences' Window size, the project's, the last corner drag's), both smaller when that is taller than 90 % of the main screen; the corner and the host may resize it, keeping that shape, from half to twice, and that size is kept.
- The editor resizes itself only once, and only when no measurement was known yet (900 guessed, the first run on a computer): to the page's first measurement.
  - After that the frame is fixed and the page fits a taller state by its zoom; the new height is kept for the next editor.
  - Chosen as steadier than an editor that follows its content: hosts handle a plugin that resizes itself while open badly, and the tallest state is reached by folding and opening strips, which would resize the window back and forth.
- A plain browser fits the page to its window too, as a frame of the window's shape scaled whole, never reflowed to the browser's shape (see The height rule; `fit=0` in the address turns all of it off).
- What still scrolls inside itself: a Synth view strip's row of cards, sideways, when its cards fit in neither strip of the row, and the Layer lane when a wide card makes it wider than the page (with `opt.cardrows=fold` neither: cards fold instead).
- Screen scaling is WebView2's own: JUCE gives it the editor's area in the window's pixels.

### The log

- Written only with `COOLSYNTH_WEB_LOG=1` in the environment.
- `%TEMP%\CoolSynth-webeditor\<program>-<process id>.txt`, for example `Ableton Live 12 Suite-12345.txt`; every instance's lines in it after its number, `#1`, `#2`.
- In it: the editor opened (host, format, processor) and closed (after how long, how many still open), each size and the screen scale, the user data folder, page ready, a page file changed, each second the link.tick rate, param timings and the ping round trip, the page's two-second report, every key sent (repeats counted per second) and what became of it.

### A shipped build

- Built so since stage 3: a zip of `page-play`, `shared` and the looks' three pictures made at build time, added to the binary as binary data (juce_add_binary_data), opened once with `ZipFile` and served by the resource provider, as JUCE's WebViewPluginDemo. No reload on save, unless `COOLSYNTH_WEB_PAGES` names a checkout.
- WebView2's loader stays linked statically; the runtime is part of Windows 11 and may be missing on Windows 10, with a notice where it is missing.
- The keys' and the log's parts as here, the log behind `COOLSYNTH_WEB_LOG`. The program opens no debugging port.

### Mac and Linux

- Built since stage 3 with the system's web view; the NuGet package is Windows only. Not yet run on a real Mac or Linux machine.
- The Mac: WKWebView, no user data folder. HostKeys.cpp has no Mac half: there the forum's way is making the host's view first responder or calling its keyDown or performKeyEquivalent (forum 50729, 63987). The app's computer keys could not read the key state there (JUCE knows only keys its own view saw), so they would take the page's down and up as held places (`ComputerKeys::holdFromOutside`).
- Linux: WebKitGTK (libwebkit2gtk-4.1, 4.0 on older systems) to build and at run time, and `NEEDS_WEB_BROWSER` in juce_add_plugin; JUCE runs the web view in a child process with its own GTK loop, embedded by XEmbed (juce_WebBrowserComponent_linux.cpp). Keys to the host would go through X11.
- A forum report says Linux registers the resource provider's address only with native integration on, which the trial has.

### Checked

- The VST3 built (Debug); the standalone's code compiled with it.
- Node's syntax check on editor.js and link.js; the Play view stand-in run (all passed); a stand-in run of editor.js: the fit's zoom, keys sent, text fields, Escape, Tab, a used key, Ctrl, blur.
- For no scrolling and the fit (26 December): the VST3, the standalone and the test host built (Debug); a stand-in run of editor.js: the no-scroll style, the zoom by width and by height, the hidden Synth view measured and hidden again, editorFit, the wheel stopped over an empty part and kept over a strip that scrolls, Ctrl+wheel, a scroll put back, the keys as before. Nothing rendered: the measured heights are first seen in the test host's run (the plugin's log, "page fit").
- Not run in the app or a host.

## The test host

A small program of our own that loads the built VST3 and drives its web editor, so it can be checked without a DAW.
Windows only: `cmake --build build --config Debug --target CoolSynthScreenHost`; it is not part of ALL and copies nothing anywhere.

- Run it from a cmd window: `build\CoolSynthScreenHost_artefacts\Debug\CoolSynthScreenHost.exe`, or with a path to another `CoolSynth.vst3` after it.
- It sets `COOLSYNTH_WEB_LOG=1` (it reads the plugin's log) and `COOLSYNTH_TEST_HOST=1` (so the plugin leaves the MiniLab and the flight log alone) for itself only, then loads the plugin twice with JUCE's VST3 hosting.
- Both instances play blocks of 512 at 48 kHz on a thread of its own, paced by the clock; no audio device is opened.
- Its sequence, by itself, about a minute: open both editors (top left, the second beside the first) and wait for both pages; make both 60 % of the page's size; close and open each editor 10 times, waiting for its page each time; resize the first to half and to twice the page's own size and back; then the keys.
  - A page is ready when the plugin's log says "page ready"; the host reads that log, as it has no other way to see the page.
  - Twice the page's size is wider than a 1920 screen for the second and a half it is held.
- The keys: the first window is brought to the front and its page clicked once at its foot (the page's background), the pointer put back; then A, Space and Ctrl+Z are typed with SendInput, as a keyboard would.
  - SendInput goes to whatever window has the focus, so the host types only while its own window is in front with the focus inside it, and checks before each key; otherwise that step fails and nothing is typed.
  - A hook on its own message thread (WH_GETMESSAGE) records every key message its windows get back: the plugin's HostKeys posts the keys the page leaves to the editor window's parent, the host's embedded view window.
  - A, Space and Ctrl must come back down and up; Z comes back only when the synth had nothing to undo (the panel's rule), so it is logged, not checked.
- Its log: `%TEMP%\CoolSynth-webeditor\host-<process id>.txt`, each step with its time, every failure (also to stderr) and a SUMMARY line; the plugin's own log beside it, `CoolSynthScreenHost-<process id>.txt`, has the sizes, "page fit", page ready and what became of each key.
- Exit code 0 when every step passed, 1 when one failed, 2 when the plugin did not load, 3 when the run took over five minutes. No dialogs: failures are quiet (QuietFailures.h).
- What it cannot show: what a real host does with the keys it is handed (its transport, its own computer keyboard), how a host's own window and focus rules treat the web view, a host's DPI handling and scaling, and anything only eyes can judge (the picture, the fit's look, blur). The window's own picture is not checked at all.
- Its windows show on screen while it runs; it takes the foreground once for the keys.

## Known limits

- The keyboard: a web view takes the keys while its window has focus. The Play view page sends on the keys it does not use (see The web editor in the plugin); the first pages, page-kit and page-link do not, so there the computer keys and the space bar still do nothing.
- Hosts other than Live, Add files' file window, the Preferences actions that change a real device, and the Mac and Linux web views are not yet checked by hand.
- The fonts fall back to Segoe UI and Consolas: the first page does not load Inter and JetBrains Mono (the kit version does).
- Ableton Live, checked on 26 December: the web editor loads, fits without scrolling, and a key pressed in the page reaches Live (Space started and stopped the transport).
- Blur in a host that stretches the plugin window (Live's Auto-Scale Plug-In Window, on a scaled screen): not fixable from inside the plugin. Windows gives a window created under a DPI-unaware parent the parent's awareness, refuses to move an aware window into it, and WebView2's rasterization scale only changes the pixels of that same 96 DPI window. JUCE's own windows behave the same way; the known answer is to untick the option for the plugin. Only a separate top-level window laid over the plugin's area could stay sharp, which was not built.

## Removing the panel

The page becomes the only editor (D684), in stages.

- Stage 1: what the link and the synth need from the panel lives in `src/interface/` now, one home each, and the panel calls it there: a card as data (Cards), the chain (Chain), the modulators (Modulators), the slot menu (SlotMenu), a menu as data (MenuSpec), the keys (KeysRules), the controls' measures and hint line (ControlRules), the notices (Notices), with the files moved whole (CardSettings, Pictures, Levels, ArpPattern, RouteLines, SettingMenu, ComputerKeys).
- Stage 2: the link needs no panel. The view's steps (Keys, Controls, Play and Synth, a tab, a card's fold, + Layer B) are one set in `interface/ViewSteps`, which the board and the link both call, and each keeps the view state per computer at once; the kept modulator tiles are one record in the view state; route.add takes the page's `layer` for a sound-wide setting; the view topic's `twoLayers` comes from the sound. An open panel in the two-window trial draws a change from the page only at its next own redraw.
- Stage 3: the web editor always builds (no COOLSYNTH_WEB_TRIAL option) and is the plugin's and the app's editor. Its pages are a zip built into the program (Screen.cmake: page-play, shared and the looks' three pictures under their checkout paths), served as JUCE's WebViewPluginDemo serves its own. Three developer switches in the environment replace COOLSYNTH_WEB_EDITOR and COOLSYNTH_WEB_TRIAL_DIR: `COOLSYNTH_WEB_PAGES=<checkout>` reads the pages from that checkout's disk and reloads them on a save, `COOLSYNTH_WEB_LOG=1` writes the log files and their timing lines (off, none is written), `COOLSYNTH_PANEL_EDITOR=1` gives the C++ panel while it is still built. The test program's own editors stay the panel, which its tests test.
- Stage 4: the link serves the page's new parts from the synth: the topics `prefs` (with the panel's lines under Multicore, Quality, Velocity curve and MIDI clock in as `says`) and `audio` (the standalone's devices through the processor's `audioDevices`), `prefs.set`, `sound.reset`, `audio.set`, `audio.midi`, the keys topic's `computer` with `keys.computer` and `keys.hold`, `layer.menu`, `layer.do`, `layer.clear`, the browser's Samples tab with `clearLayer` on every tab, and `files.add`. What the panel did for them moved to `src/interface/` (Preferences, LayerMenu, SampleTab, AddFiles, and Delete layer and Reset sound in ViewSteps). A sample's click leaves the browser the sound's, where the panel's becomes the card's; the arrow keys and typing do nothing on Samples.
- Stage 5: the MCP server's screen tools work the page (`read_screen`, `click`, `hover` and `drag` through `shared/screen.js`; `screenshot` through `WindowPicture`, Windows only), and the page is the only editor: `COOLSYNTH_PANEL_EDITOR` and the app's second window are gone.
- Stage 6: the panel is deleted: `src/plugin/panel/`, `PanelEditor`, `src/ui/`, the fonts and pictures only the panel drew with, and the tests of its look and layout. The MCP server's `keys` and `read_access` tools went with it.
- After it, the Linux build and packages need WebKitGTK 4.1, and the trial's own workflow for the Mac and Linux is deleted.
