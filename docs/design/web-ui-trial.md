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

## Known limits

- The keyboard: a web view takes the keys while its window has focus, so the panel's computer keys (KeysRow) and the space bar do not play the synth then. Not solved in the trial.
- The meter peaks are shared with the panel: both read the same records, so each meter shows the loudest of what reached it since the last record.
- Undo: a move on the page is a host gesture on the parameter; whether the panel's Undo takes it was not checked.
- The fonts fall back to Segoe UI and Consolas: the page does not load Inter and JetBrains Mono.
