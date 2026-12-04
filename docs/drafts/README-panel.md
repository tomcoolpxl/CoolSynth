# README: the panel's chapters, first draft (package 13)

Written on 2026-12-04 at commit eb3635b, from the code in `src/plugin/panel/`, `src/interface/` and `src/midi/` and the pictures beside the test program.
Packages 9 (drag to modulate) and 10 (the Play face) are not built yet; each place they change is marked "Not built yet".
Each part below replaces the README's lines named in its head; the README's other chapters stay as they are.

## Replaces line 3: the picture

![CoolSynth with the lid open on layer A: the live picture, the macros, the cards of the layer, the source strip and the keys](screenshot.png)

A new `screenshot.png` is needed: today's shows the old panel.

## Replaces line 10

It works with any MIDI keyboard, and with the Arturia MiniLab 3 it also drives the keyboard's screen.

## Sounds: replaces lines 36 and 38

There are 139 presets in 14 rooms: synthwave, techno, ambient, lo-fi, classic synths rebuilt in the Museum, a stock TR-808 kit, and 40 sampled acoustic instruments in the Conservatory.

The sound list under the macros shows them by room; **By kind** lists them as basses, leads, pads, keys and so on instead. The search box over the list (Ctrl+F) finds a sound by name in every room.

CoolSynth is **bi-timbral**. A preset can use layer A and layer B, stacked on every key, split across the keyboard, or switched by velocity.

A sound you pick loads into the layer shown by **Into A / B** beside the search box: the layer whose tab you opened last, layer A at first. The other layer stays as it is; a sound marked A+B fills both.

Right-click a layer's tab, with the lid open, to copy it to the other layer, swap A and B, double it, move the other layer an octave down or up, solo it or clear it.

Lines 40 to 81, the engine's parts, stay as they are.

## Sounds: replaces line 83

Every preset is levelled to the same loudness, with room to spare in a mix. For more, turn **Volume** in Always past its 0 dB mark, or push your controller's fader 4 up: up to 12 dB louder at the top.

## The panel (new, after Sounds)

The window has two faces.

With the lid closed you play: the sound's name, a picture of its blocks, the 8 macros, the Always knobs, the sound list and the keys.

**Open the lid** and the window grows downward: tabs for layer A, layer B and the Matrix, a card for every part of the layer, its effects and the master effects, the modulation sources and the settings of the one you click.

Point at anything and the line above the keys says what it is and what the mouse does there.

Knobs turn by dragging up or down; Shift drags finely, a double-click resets, the wheel steps, and a double-click on the value types one. Ctrl+Z undoes, Ctrl+Y redoes.

Not built yet: the sound browser over the window, the Arp and Chord box, and a waveform in each block of the picture (package 10); dragging a modulation source onto a knob (package 9).

Every part is described in [the panel's manual](docs/interface-v3.md).

## Your own samples: replaces lines 87 and 89

Put WAV files in `C:\ProgramData\CoolSynth\Library\User`, or on a Mac in `~/Music/CoolSynth/Library/User`.

A Sample card's list holds the built-in instruments only. To load your own file, click the Sample card so your controller's knobs are on it, turn its knob 1 past the instruments, and press the browse knob.

Not built yet: your own files in the Sample and Grain cards' list, through the browser's Samples tab (package 10).

A sample can be sliced across the keys, in equal pieces or at its hits: Slices, Count, Sensitivity and First Key are on the Sample card's "more". A folder loads as a kit with one file per key.

## Controllers: replaces lines 93 to 107

Any MIDI keyboard plays CoolSynth. Its bend wheel bends each layer by that layer's **Bend**, on the layer's Notes card: 2 semitones unless the sound sets another, up to 24. Without wheels, drag the **Pitch** and **Mod** strips left of the on-screen keys: Pitch springs back when you let go, Mod stays.

Set your keyboard's size in **Prefs > Keyboard size** to see its keys marked on the screen's.

In a DAW, the simplest way to put your controller's knobs on CoolSynth is the DAW's own mapping (MIDI Map in Live, Link to controller in FL Studio, Quick Controls in Cubase, learn in Bitwig or Reaper). CoolSynth lists its eight macros, Glide, Brightness, Space and the master volume first, and the macros carry the sound's own names, such as "1 Bite".

CoolSynth can also learn your controller itself. Its knobs 1 to 4 then move the four main knobs of the card you clicked last, numbered 1 to 4 on the card, which is outlined; with the lid closed they move macros 1 to 4. Its pads do nothing in CoolSynth.

With the lid open its browse knob steps from card to card; with the lid closed it scrolls the sound list.

The Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3 and Native Instruments Komplete Kontrol M32 and A-series set themselves up when plugged in, while no setup of your own is saved. For anything else, open **Prefs > MIDI controller > Set up…** and **Guided setup > Start…**, or right-click a macro or an Always knob and choose **MIDI learn**. In FL Studio this needs your keyboard on a numbered MIDI port, the same in FL's MIDI settings and in the plugin wrapper's **Settings** tab.

Lines 101 to 105, FL Studio's program changes, stay as they are.

## The app (new, after Controllers; takes in line 107)

**Prefs > Audio and MIDI settings…** chooses the sound card, its buffer size and the MIDI inputs.

On Windows, "Windows Audio" is the shared mode: the buffer size you set there has no effect, and a key sounds some 30 ms late. "Windows Audio (Low Latency Mode)" or "Windows Audio (Exclusive Mode)" at 128 samples sounds within about 10 ms.

Not built yet: the app starting in the low-latency mode at 128 samples, and ASIO (D416).

**Prefs > MCP server** lets Claude Code read and set the sound and play notes while it helps you. It is off until you switch it on, and only this computer can reach it.

## Arturia MiniLab 3: replaces line 111

CoolSynth takes over the MiniLab's screen and knobs, in the app and in a DAW: the screen shows the sound and the knob you're turning, and its knobs, faders and browse knob work as any learned controller's do. Its pads do nothing in CoolSynth. With CoolSynth on several tracks, the window you opened last gets it. In a DAW it needs Windows 11 24H2 or later; on a Mac it hasn't been tried yet.

Line 113 stays as it is.

## To check before this replaces the old paper

The README's lines false or stale today, by the line numbers of `README.md` at eb3635b:
- 3: the picture shows the old panel (committed 2026-11-20).
- 10: "uses its screen, pads and knobs": the pads do nothing now (D404, D406).
- 36: "Home lists them by room": there is no Home on the panel; the list's head has By room and By kind.
- 87: "In the Sound section … turn its first knob … Press the knob": no Sound section; a card's list holds the instruments only.
- 89: "on the slot's fourth page": no pages on the panel; the settings are on the card's "more".
- 93: "on Home's Voice page": Bend is on the Notes card.
- 99: "follow the panel's pages the way the MiniLab does" and "right-click a control and choose MIDI learn": the knobs follow the clicked card, and only the macros and the Always knobs have MIDI learn.
- 18, 20, 28 to 32: the Mac's .pkg; the next release is for Windows only (D376), so these say what that release carries.

Not sure, to check in the app:
- Whether knobs 1 to 4 of a controller go back to macros 1 to 4 when the lid closes, or stay on the card clicked last: the model stays on that card; read, not tried.
- Loading your own file from a controller's knob 1 on a Sample card: the code is there (`InterfaceModel::turnKnob`), nothing on the panel shows the file while it is chosen; not tried.
- The latency figures come from `docs/design/LATENCY.md`, estimates until measured; the device type names are JUCE's (`juce_WASAPI_windows.cpp` 2047 to 2049).
- "139 presets": `GEMINI.md` says 138.
- Whether the panel chapter's link stays `docs/interface-v3.md` or the manual gets a new name.
- Whether a line on projects and sounds from 0.8.0 and older (refused, D375) belongs here or in the release notes alone.

Packages 9 and 10 change:
- Package 9: "dragging a modulation source onto a knob" in The panel becomes a plain sentence on how to modulate.
- Package 10: the browser from the sound's name, its preview and stars, the Arp and Chord box, the list loading as its cursor moves, the row's right-click menu (Load into layer A or B, Rename, Delete), a card's lamp switching its slot off, and your own files in the Samples tab; Your own samples is rewritten around the browser.
- The app: if D416's low-latency default and ASIO land, its two lines change.
