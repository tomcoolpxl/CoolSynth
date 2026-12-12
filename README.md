# CoolSynth

![CoolSynth with the lid closed: the sound, the chain of both layers with the scope, the faders, the sound list, the arp with its pattern screen, the chord and the eight knobs](screenshot.png)

![CoolSynth with the lid open on layer A: the tab row, its lanes of cards, the effects, the modulation lane and the open envelope](screenshot-lid.png)

CoolSynth is a bi-timbral, multi-engine hybrid synthesizer.
Two layers play at once, stacked, split or by velocity, and each is a chain of slots: three sound engines, three filters or shapers, and six effects, every slot taking any engine or effect of its kind.

It runs as a standalone app or as a VST3 or CLAP plugin in your DAW.

It was designed around the Arturia MiniLab 3 and uses its screen and knobs, but any MIDI keyboard works.

Its siblings, built on the same sound engine: [CoolSynth 303](https://github.com/tomcoolpxl/CoolSynth303), a bass line
synthesizer modelled on the TB-303's circuit, and [CoolSynth 808](https://github.com/tomcoolpxl/CoolSynth808), a drum
machine modelled on the TR-808's.

## Download

Get the latest `CoolSynth-Setup` installer from the [Releases page](https://github.com/tomcoolpxl/CoolSynth/releases). The release also has the VST3, the CLAP and the standalone app each as a zip of its own, and a list of checksums.

CoolSynth runs on 64-bit Windows 10 or 11, and on Macs with Apple silicon and macOS 13 or later. The Windows files come with each release; the Mac's follow later, built on a Mac, so the Mac stays a release behind. The current Mac version is 0.9.2, unsigned.

Sounds and projects saved with CoolSynth 0.8.0 or older do not load in 0.9.0 and later; those of 0.9.0 and later load in 0.9.6.

### Windows

Windows may warn that the publisher is unknown, because the installer isn't code-signed. Click **More info**, then **Run anyway**.

The installer puts the VST3 in `C:\Program Files\Common Files\VST3`, the CLAP in `C:\Program Files\Common Files\CLAP` and the app in the Start menu. It also downloads the sampled instruments you select from the [instrument library](https://huggingface.co/datasets/tomccargo/coolsynth-instruments), 2.6 GB for all of them.

### Mac

Take the `CoolSynth-Setup` `.pkg` from the newest release that has one. It isn't signed, so macOS blocks it at first: try to open it, then in **System Settings** > **Privacy & Security** click **Open Anyway** and confirm with your password.

## Sounds

There are 209 presets in 15 rooms: plain starting points for every generator in the Workshop, the Atelier's 62 sounds designed for CoolSynth, synthwave, techno, ambient, lo-fi, classic synths rebuilt in the Museum, a stock TR-808 kit, and 40 sampled acoustic instruments in the Conservatory. The sound list shows them by room, or with **By kind** as basses, leads, pads, keys and so on. The search field over the list (Ctrl+F) finds a sound by name in every room.

CoolSynth is **bi-timbral**. A preset can use layer A and layer B, stacked on every key, split across the keyboard, or switched by velocity. A sound you pick replaces the whole sound, both layers. To put a sound in one layer only, right-click it and choose the layer, or pick **A** or **B** under **Load into** in the browser, which goes back to **Whole** when the browser closes. Right-click a layer's tab to copy, swap, double, solo or clear it; the hint line says what each did.

What the engine has:

- Sound sources
  - virtual analog
  - noise
  - 2- and 4-operator FM
  - wavetables
  - Karplus-Strong string
  - modal synthesis (bars, bells)
  - multisampled instruments
  - granular
  - sound chips: the NES, Game Boy, C64 SID, AY and YM, Konami's SCC, with their frame-rate arpeggios and drums
  - a tuned kick drum: the TR-808's as its circuit, and a modern kick
  - the TB-303 bass line: saw to square through its diode ladder, with its accent and slide
  - the TR-808's bass drum, toms or congas and rim shot or claves as their circuits, played as a kit on one voice
  - the TR-808's cowbell, cymbal and open and closed hi-hats as their circuits, on its six shared oscillators
  - the TR-808's snare, hand clap and maracas as their circuits, the clap's four claps and its reverb tail
- Filters and shapers
  - ladder and state-variable filters; the state-variable one also morphs as the Oberheim SEM and has the C64 SID's 6581 and 8580 characters
  - bit crusher
  - wavefolder
  - drive
  - formant filter (vowels)
  - comb filter
- Modulation
  - envelopes and LFOs
  - a 16-step mod sequencer
  - a 24-slot modulation matrix
  - eight macros per sound, shared by both layers
- Arpeggiator and chords
  - Euclidean rhythms, ratchets and chance
  - with Latch on and a key kept down, every key you press adds a step, the same key again too: a line of up to 64, played by the As Played pattern
  - chord memory
  - one arpeggiator and chord for the whole sound; a layer can have its own
- Effects
  - drive, lo-fi, phaser, flanger and chorus
  - tape and ping-pong delay
  - plate reverb with shimmer, and a room reverb; their Size knob shows how long the tail lasts, in seconds
  - compressor, EQ and tempo-synced ducking
  - granular, pitch shifter and stutter

Random parts (LFOs, arpeggios, chance) start again with the transport, so an exported bounce sounds exactly like what you heard. A bounce waits up to a minute for an instrument that is still loading.

Every preset is levelled to the same loudness, with room to spare in a mix. For more, turn **Volume** past its 0 dB mark, on the screen or with your controller's fader 4: up to 12 dB louder at the top.

## The panel

The window has a lid. Closed, it shows what you need to play: the sound, its chain and scope, the faders, the sound list, the arp and chord, and the macros above the keys. Open, it shows the whole sound to edit. Two looks, Fresh (dark) and Ice (light), are in Preferences.

The top bar, left to right:

- ‹ and › step through the sounds of the room; a click on the sound's name opens the browser
- **Save** opens Save sound (in the app Ctrl+S too); while the sound reads "(edited)", **Revert** brings it back as it was loaded
- the room, kind and layer mode, as Main Stage · Lead · Stack
- the arpeggiator's switch, **Arp**, then in the app **Tap** and the app's tempo (drag it, or tap it in), in a DAW the DAW's tempo, then the voices playing and the CPU load (a click opens Preferences)
- the buttons **Panic**, which stops every sound at once, and **Prefs**, Preferences

Under it, the chain shows each layer as a row of named chips, sources, filters, Amp, then the master effects, each with a level bar along its foot that turns amber where it drives the next stage hard, and the scope draws the sound of the chip you click, or of the main output when you click "→ Out", two cycles synced to the note's pitch with the note and its frequency under it; the click also makes its card the one a controller's knobs hold. Beside them, **Always** has Glide, Brightness and Space, and four faders set the volumes of Layer A, Layer B and the Effects and the master Volume, each with its meter.

The **Pinned** strip holds the eight knobs, shared by both layers. A knob is one of the sound's macros, or a setting you pinned to it: right-click any setting with a knob and choose **Pin to knob ›**, and the knob is that setting both ways, its own knob marked with the knob's number. A free knob 5 to 8 is Glide, Brightness, Space or Volume. Right-click a knob and choose **Rename…** to name it yourself, or **Unpin** to let a pin go. The **Pinned** button beside **Open the lid** shows and hides the strip.

With the lid closed:

- the Sounds lane: **By room**, **By kind**, the search field (Ctrl+F); a click or the arrow keys load the whole sound, the wheel only scrolls, and a loaded sound's row shows **A**, **B** or **AB**
- right-click a sound to load it into one layer, or to rename or delete one of your own (a deleted sound goes to the Recycle Bin)
- the Arp lane: the sound's arp, which both layers play, all its settings in view beside a screen that draws the pattern as set and, while it plays, the notes you hold and the step playing
- the Chord lane: **Learn**, the chord drawn on a small keyboard, and Strum
- while the layers are split, lines lettered A and B under the keys

**Open the lid** shows the tabs **Layer A**, **Layer B** and **Matrix**, with Balance, Detune and Spread for the two layers and a box naming the other layer's chain. A layer's tab has lanes of cards:

- Sources and Filters, with the Amp card and the Notes card (voices, glide, bend range, and **Own arp** to give the layer an arp of its own) in a column at the right
- one lane with the layer's effects, then the master effects
- the modulation lane: a chip for each source in use, **+ Add modulator** for the others, and under the chips the settings of the one you click

Only loaded slots are shown; a dashed **+** at the end of a lane adds one. Each card has a small picture and its knobs. Click the type's name to change it, **N more** to unfold all its settings, the dot to switch it off (its knobs go pale), the arrow to make it compact, × to clear it; drag a card by its head onto another to swap them. A dot by **N more** means a hidden setting is modulated.

Knobs: drag up or down, Shift for fine, double-click to reset, the wheel for a step, Ctrl-click (Cmd-click on a Mac) to type a value; a value that does not read as one is refused on the hint line. Balance, Detune, Spread and the faders work the same. Ctrl+Z undoes and Ctrl+Y redoes, as the two curved arrows at the top right do. The hint line under the panel names whatever the pointer is on and how to work it, and each step undone.

The whole panel also works from the computer keyboard: Tab to the next control, F6 to the next part of the panel, the arrows to turn a knob, Shift+F10 for its menu, Escape to close. Narrator and other screen readers read every control's name and value. In REAPER, turn on "Send all keyboard input to plug-in" (right-click the plug-in window's title bar).

To modulate, drag a source from the modulation lane, or a macro's name by its dots, onto a knob. What can take it lights; the drop adds +25 % and opens the knob's box, where you set the amount, remove it or jump to the Matrix. A modulated knob shows its two largest modulations as coloured rings, "+2" by its name for the rest, and while a note plays the value in use as an arc and a dot. Drag a ring to change its amount, double-click it to remove it. Hover a source to see the knobs it moves outlined. Click a knob's name to open its box beside the knob at any time.

The **Matrix** tab shows every modulation of the sound as a grid of knobs, sources across and settings down, a click on a knob opening its box (scaled by, curve, bypass, remove), a double-click on an empty socket adding one; or as a list of rows, source, amount, target, scaled by and curve. The connections the engine always makes are under **fixed**.

Right-click any knob for Reset, Enter value, MIDI learn and Lock through sound changes (a locked setting keeps its value when you load another sound, and shows a padlock on the knob). A card's knob also has Modulate with, which adds a source as a drop does, and a Remove for each of its modulations, and in a DAW Host has the DAW's own items. Right-click a card's head to change its type, copy it with or without its modulation, paste it, swap it with another slot, reset or clear it.

The browser opens over the whole window from the sound's name: filter by room, kind or what the sound is made with, search, hear a short phrase from a row's play button, give a sound stars. Its **Samples** tab, also opened by a click on a Sample or Grain card's sample, picks what the card plays: a built-in sample, a library instrument, or your own file. Save your own sound with **Prefs > Save sound…**, a name and a kind; it lands in My sounds. An edited factory sound is proposed as "Supersaw 2", so it never passes for the factory one; a project whose saved sound's file is gone names it "(file missing)" and still plays it.

A project from a version of CoolSynth that cannot read it is not loaded and is kept untouched: saving the project in your DAW writes it back as it came, until you load or edit a sound. Later versions open 0.9.0's projects and sounds. Choosing a sound in your DAW's program list is one undo step, as every load. Your DAW lists each setting with its place first, as "A P2 Cutoff" or "F1 Size". A project keeps the lid, the tab and the window's size. In a DAW, Ctrl+Z with nothing to undo is the DAW's, and the arrows work the sound list only after a click on it.

Preferences also hold the look, **Fresh** or **Ice**, **Knob value arcs** to switch off the arc on every knob, and **Window size**, the size new windows open at, 75 to 200 %.

## Your own samples

Put WAV, AIFF or FLAC files in `C:\ProgramData\CoolSynth\Library\User`, or on a Mac in `~/Music/CoolSynth/Library/User`. Set a slot to Sample, click the sample's name on its card, and choose **Your files** in the browser's **Samples** tab. With the card's **Normalize** on, as it starts, a file is levelled to sit with the library's instruments; off, it plays at its own level. The Grain card has it too. Its hint says the gain your file was levelled by. A slot whose file is gone reads **Missing** on its card and on the display, its path on the hint line, until the file is back.

A sample can be sliced across the keys, in equal pieces or at its hits, with the Sample card's **Slices**. A folder loads as a kit with one file per key.

## Controllers

Any MIDI keyboard plays CoolSynth. Its bend wheel bends each layer by that layer's bend range, **Bend** on the Notes card: 2 semitones unless the sound sets another, up to 24. Without wheels, drag the **Pitch** and **Mod** strips beside the keys with the mouse: Pitch springs back when you let go, Mod stays.

Set your keyboard's size in **Prefs > Keyboard size** to see its keys marked on the screen's by an orange line.

In a DAW, the simplest way to put your controller's knobs on CoolSynth is the DAW's own mapping (MIDI Map in Live, Link to controller in FL Studio, Quick Controls in Cubase, learn in Bitwig or Reaper). CoolSynth lists its eight macros, Glide, Brightness, Space and the master volume first, and the macros carry the sound's own names, such as "1 Bite".

CoolSynth can also learn your controller itself, the way the MiniLab works; its pads do nothing in CoolSynth. With the lid open, its eight knobs hold the open card's settings, eight at a time, that card framed in ink on the panel with badges 1 to 8 on its knobs; its browse knob steps from card to card, and a Page button, if you set one up, or Shift with the browse knob, steps through a card's settings. With the lid closed the knobs hold the 8 macros and the browse knob scrolls the sound list; of macros 5 to 8, one marked Free hands its knob on, 5 to Glide, 6 to Brightness, 7 to Space and 8 to Volume. Faders 1 to 4 are the volumes of Layer A, Layer B, the Effects and the whole sound. Small numbered badges on the panel show what each knob and fader holds now. The Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3, Native Instruments Komplete Kontrol M32 and A-series and the Novation Circuit Tracks set themselves up when plugged in, unless you saved a setup of your own; the first Novation Circuit is picked from the list in **Prefs > MIDI controller > Set up…**, and either Circuit sends its knobs once CC out is on in its Setup view. For anything else, open **Prefs > MIDI controller > Set up…** and **Start…** for the guided setup, which begins with Knob 1 and whose **Cancel** puts your mapping back, or right-click a knob and choose **MIDI learn**. In FL Studio this needs your keyboard on a numbered MIDI port, the same in FL's MIDI settings and in the plugin wrapper's **Settings** tab.

In FL Studio your keys play the channel selected in the Channel Rack, and FL moves that selection by itself: when a hardware synth or groovebox sends a program change (a patch or project switched on it), and when you click a clip in the Playlist. If your keys start playing another instrument:

- right-click CoolSynth's channel button, choose **Receive notes from** and your keyboard: it then plays CoolSynth whatever is selected
- or switch off program-change sending on the hardware (on a Novation Circuit Tracks: Setup View, the Program Change Tx pad)
- or, in FL, switch off **Auto select linked modules** in the General settings and **Select from playlist/channel rack** in the Playlist menu's Picker panel

## The app

**Prefs > Audio and MIDI settings…** chooses the sound card, its buffer size and the MIDI inputs. A keyboard plugged in plays at once; an input you switch off there stays off.

Without a MIDI keyboard, the computer keyboard plays: A S D F G H J K L ; ' are C4 to F5 and W E T Y U O P the black keys, Z and X the octave, C and V the velocity, Space Hold. The keys go by their place, so AZERTY plays the same shape; each key's letter is on the piano key it plays. **Keys** on the hint line switches them off. The app opens on Quill Tines.

On its first start the app takes Windows Audio's low-latency mode at 128 samples where the sound card allows it, else its exclusive mode, else the shared mode, "Windows Audio". What you choose in the settings is kept. In the shared mode the buffer size has no effect.

**Prefs > MCP server** lets Claude Code read and set the sound and play notes while it helps you. It is off until you switch it on, and only this computer can reach it.

## Arturia MiniLab 3

CoolSynth takes over the MiniLab's screen and knobs, in the app and in a DAW: the screen shows the sound or the open card, and the setting you're turning. Its pads do nothing in CoolSynth. MIDI learn and the guided setup hear it while CoolSynth drives it. With CoolSynth on several tracks, the window you opened last gets it. In a DAW it needs Windows 11 24H2 or later; on a Mac it hasn't been tried yet.

The installer adds a MiniLab script to Ableton Live, Bitwig Studio and FL Studio, so the pads don't also play notes there. If your DAW already used another MiniLab setup, see [the MiniLab in a DAW](docs/minilab.md) for the one setting to change.

## Building from source

On Windows, you need Git, CMake 3.22 or newer, and Visual Studio 2022 or its Build Tools.

```powershell
git clone --recurse-submodules https://github.com/tomcoolpxl/CoolSynth.git
cd CoolSynth
cmake --preset vs2022-debug
cmake --build --preset build-debug --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Debug builds are optimized, so they play in real time. Use `--config Release` for a build you want to give to someone else. Add `-DCOOLSYNTH_ENABLE_VST3_USER_INSTALL=ON` to copy the VST3 into your user VST3 folder after every build.

On a Mac with Apple silicon, you need the Xcode command line tools, CMake 3.22 or newer and Ninja (`brew install cmake ninja`):

```bash
git clone --recurse-submodules https://github.com/tomcoolpxl/CoolSynth.git
cd CoolSynth
cmake --preset macos
cmake --build --preset macos-debug
ctest --test-dir build -C Debug --output-on-failure
```

`scripts/ci/BuildAndTestMac.sh Release --package <name>` builds, tests and makes the installer and zips as the release does.

How the engine works is described in [docs/architecture.md](docs/architecture.md).

To report a bug or propose a change, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

CoolSynth's own code is MIT licensed (see `LICENSE`). It's built with [JUCE](https://juce.com) 9 under the free [Starter licence](https://juce.com/legal/juce-9-licence/). The sampled instruments come from Versilian Studios' VSCO 2 Community Edition and the Versilian Community Sample Library, both CC0. The TB-303 generator is rewritten from [Open303](https://github.com/RobinSchmidt/Open303) by Robin Schmidt, MIT licensed; its notice is in `THIRD_PARTY_NOTICES.txt`, which the installer ships beside `LICENSE`.
