# CoolSynth guide

This page shows you round CoolSynth's screen. It assumes you know what an oscillator, a filter and an envelope do.

## Install

Everything is on the [latest release](https://github.com/tomcoolpxl/CoolSynth/releases/latest); [Install](install.md) has the details.
- Windows: `scoop install coolsynth` after adding the bucket, or `CoolSynth-Setup.exe`.
- Mac: the one-line installer in Terminal, or `CoolSynth-Setup.pkg`.
- Linux: the one-line installer, or the `.deb`, `.rpm` or Arch package.

## The window

![The Play view in Studio with a two-layer sound, a chord held and the arp running: the title bar, the low row, the large scope, the faders, the arp's pattern, the pinned knobs, the Layer, Arp and Chord lanes, the hint line and the keys](guide/play.png)

The title bar holds the logo (a click shows the version), Layer A and Layer B, the views Play, Synth and Matrix, the tempo, Undo and Redo, the Arp switch, Keys for the computer keys (in the app), the voices and CPU reading, Panic, the ? for pop-up hints and the gear for Preferences.
- With one layer the second button reads + Layer B and adds one. A right-click on a layer copies, swaps, solos or deletes it.
- Drag the tempo or use the wheel; in a DAW it shows the DAW's.

The top card is on every view.
- The chain shows each layer's modules and the master effects as tiles. Click one to see its output on the scope; the padlock holds the scope there.
- Four faders: Layer A, Layer B, FX Mix and Volume.
- The low row: Brightness and Space shape the whole sound (at 0 % it plays as designed), then ‹ the sound's name ›, then Init, Save and Revert.

Play has a large scope, the arp's pattern, the eight pinned knobs and the Arp and Chord lanes; Synth the picked layer as lanes of cards; Matrix every modulation route.

The Layer lane, in Play and Synth, has Output and Voices (Poly, Mono, Legato or Unison, glide, bend). With two layers, Range sets each layer's key and velocity range, and Layers whether they play as Layer, Split or Velocity.

The hint line at the foot says what the control under the pointer does. The ? on the title bar, lit while they are on, turns pop-up hints on and off, as does Pop-up hints in Preferences, Display. Hide and Show at the hint line's right hide and show the on-screen keys.

Knobs: drag, Shift for fine steps, the wheel, double-click to reset, Ctrl-click to type. A right-click opens the knob's menu: Enter value…, Modulate with ›, Pin to knob ›, MIDI learn, Lock through sound changes. The menus of Arp and Hold also have Lock Arp and Hold, which locks both in one step. Ctrl+Z and Ctrl+Y undo and redo; Escape closes what opened last.

## Playing

- A MIDI keyboard plays CoolSynth, with bend, mod wheel, aftertouch, sustain and expression.
- The on-screen keys play with the mouse, louder the lower you click.
- In the app, the computer keys play while the light on Keys, after Arp on the title bar, is lit: A S D F G H J K L are the white keys from C4, W E T Y U O P the black keys, Z and X the octave, C and V the velocity, Space Hold. They go by the key's place, so AZERTY works too.
- Hold, on the hint line in the app, depends on the arp:
  - Arp off: Hold sustains the notes like a pedal, until you switch it off. It is not saved.
  - Arp on: Hold is the arp's own Hold, and the arp keeps playing after you let go. It is saved with the sound.

## Sounds

Click the sound's name to open the sound browser, or step through the sounds with ‹ and ›.
- Sounds holds the 219 factory sounds in 15 rooms, filtered by Room, Kind and Made with or by the search (Ctrl+F). My sounds holds yours.
- A click loads, a double-click loads and closes, ▶ plays a phrase without loading, the stars rate.
- Preview, at the foot, is off at first. On, each sound you pick with a click, the arrow keys or ‹ › plays that phrase once it has loaded. The phrase stops when you play, and none plays while Arp and Hold are both on.
- Load into Whole replaces both layers; A or B loads into one layer.
- The foot has Undo for the last load, Clear layer, Cancel (everything back as it was when the browser opened) and Done.
- Settings you locked with Lock through sound changes keep their values when a sound loads.
- With both Arp and Hold on and locked this way, the keys the arp holds go on playing in the next sound you pick, from the first step. To lock both, right-click Arp or Hold and choose Lock Arp and Hold. Swap A and B keeps the keys going too. Any other load stops them, and so do Stop, your DAW's stop and the sustain pedal held down.

Save asks for a name and a Kind, and asks before it replaces a sound with the same name. Revert puts each layer back as it was loaded. Init loads a plain starting sound.

## Lanes and cards

![The Synth view: the pinned knobs, the Layer lane, Sources with the Amp Env, Filters with the Filter Env, Mods with a modulator's card, Fx and Master fx](guide/synth.png)

Each layer has three sources, three filters or shapers and six effects; six master effects follow both layers.
- Sources, beside the Amp Env: oscillators, FM, wavetable, noise, physical models, samples, sound chips.
- Filters, beside the Filter Env: filters, and shapers such as the saturator and wavefolder.
- Mods, then Fx and Master fx.

Working with cards:
- The "+" at a lane's end adds a module. A click on a card's name changes its type.
- The dot in the head switches a card off; the × on hover removes it. Drag a card by its head to move it.
- › shows all of a card's settings, or opens its large view where the row has no room.
- ‹ Fold folds a card to its name; the eye on a lane folds the lane (Mods has none).
- A right-click on a card copies, pastes, swaps or resets it.

## Editing on the pictures

![The Amp Env's large view: the envelope with its points and curve bends, the card's knobs under it](guide/large-view.png)

On the card, drag a filter's handle (sideways Cutoff, up and down Resonance), draw the step sequencer's steps, drag an EQ's bands, or drag the dot in the Layer lane's Output picture (sideways Pan, up and down Volume).

A picture with a large view has a small expand mark at its top right corner. A click on it opens the large view, with the card's controls under it.
- Envelopes: drag the points and bend the curves.
- EQ: drag the four bands; the wheel sets a band's width.
- LFO: draw the shape, or start from a ready one; Steps, and a grid of 1 to 16 (Alt frees a point); double-click adds or removes a point.
- Sample: drag Start and End; the wheel zooms. Drag across the wave to select a piece for Set start and end, Set loop or Zoom to selection.
- Grain: drag Position and Size.

Shift is fine control and a double-click resets a handle. ×, Escape or a click beside it closes the large view.

## Modulation

The Mods lane has a tile for each modulator the layer uses.
- + Add modulator adds an envelope, an LFO, a random source, the step sequencer, the envelope follower or a playing source such as velocity.
- Under the tiles, as many modulator cards as fit across stay open; a lit tile marks an open card. Click a tile to open its card: where it does not fit, the cards used longest ago close.
- A card has its modulator's settings and an amount bar for its route. With several routes, "Route 1 of 2 ›" steps to the next.
- Drag a tile onto a knob to make a route, or right-click a knob and pick a source under Modulate with ›. Remove modulation in the same menu takes it off.
- A modulator without a route says "Not used. Drag onto a knob.": click those words, then click one of the ringed knobs. Escape cancels.
- The small lamp beside a card's name is no switch: it is lit while a route of that modulator is on.
- Step Seq moves a knob step by step, over and over, and plays no notes. For notes in steps, use the Arp.
- Retrigger starts a layer's LFO or Step Seq again when you play with no other key down, also while older notes still ring or Hold keeps them. Legato playing lets it run on, and so does the arp while Hold keeps it going.

To move the pitch, drop a modulator on the Output card's Transpose or Fine, or on one source's Semitone or Fine.
- On Transpose and Semitone the route starts at an octave (12 st); Step Seq moves it in whole semitones, and each step shows the note it adds. On Fine it starts at 20 cents, a light vibrato.
- Transpose and Fine are two knobs for one route: its ring is on Fine while the swing fits there, otherwise on Transpose. Semitone and Fine on a source are the same.
- The amount reads in semitones (st) and cents (ct). In the Matrix, set Curve to Linear for a smooth slide or Quantized for whole semitones.

A modulated knob shows a dot in the source's colour; point at it to see the range. While a note plays, a white dot shows the value in use.

![The Matrix view: Modulator, Amount, Moves, Scaled by and Curve, layer A's ten routes, and the Mods lane under the list](guide/matrix.png)

The Matrix view lists every route, 24 per layer: an on/off lamp, the source, the amount, what it moves, Scaled by, the curve and ×. A modulator card's Matrix button opens it at that route. + Add route under a layer's routes makes a new one: pick a modulator, then what it moves, and set the amount in the new row.

The eight pinned knobs are saved with the sound. Each is a macro, one pinned setting, or Free.
- A macro moves several settings: right-click a setting, Modulate with ›, and pick the macro.
- Pin to knob › pins a setting to a knob. A pinned knob's menu has Unpin; a macro's has Rename… and Clear.

## The arp and chords

Arp in the title bar switches the arpeggiator on. Its lane has Plays (A, B or A+B), Hold, Div, Pattern (19 note orders), Oct, Gate, Swing, Chance, and Euclid with Rotate and two loops, one for the triggers and one for the notes.

Click the pattern beside the scope for the arp's large view: each step's velocity and length bars, an on/off key, its note and octave.

The Chord lane plays a chord from each key: Octave, Fifth, Major, Minor, Sus2, Sus4, Major 7, Minor 7, Dominant 7, Major 9, Minor 9, Minor 11, or Custom 1 to 3. Strum spreads the notes. For your own chord, choose a Custom one, click Learn and play it. Or click its keys on the screen, each once more to take it out, and click Learn again.

While the arp plays a chord, a new chord type, Chord switched on or off, or a learned chord takes effect at once.

## Your own samples

The sound browser's Samples tab fills a Sample or Grain card.
- Source picks the recorded instruments, Your files or Recent.
- Add files…, under Your files, copies WAV, AIFF or FLAC files into your samples folder.
- A click on a card's sample name opens the tab for that card. A row's right-click loads into layer A or B, or shows your file in its folder.
- On Windows and the Mac you can also drop a file onto the card. If it does not light up under the file, use Add files….

A Sample card plays a recorded instrument, one of the five built-in samples (Glass, Choir, Strings, Air, Harp) or your file. Slices cuts your file across the keys; a folder plays as a kit.

Loop Start, Loop End and Loop Fade, and the loop flags in the large view, work on the five built-in samples. A recorded instrument or a file of your own plays the loop stored in it while Loop is on.

A missing file shows its name with "missing" on the card; the hint gives the path.

## Levels

- Layer A, Layer B, FX Mix and Volume, each with its meter; point at a meter to read it.
- Above Volume's 0 dB tick, Boost adds up to 12 dB, in amber.
- Past the output's limit a limiter holds the level, and Volume reads "Limit" with the dB it takes off. "Clip" means the output really clipped.

## In a DAW

CoolSynth is a VST3 and a CLAP plugin, and on the Mac an Audio Unit.
- The first eight parameters are the pinned knobs, named after what they move ("1 Cutoff"), then Glide, Brightness, Space and the master volume. The rest are named by layer and place ("A Filter 2 Cutoff"); a knob's menu shows its name.
- In a CLAP host, the remote control pages follow the knobs and cards, and the host's modulators can move any continuous setting, per note on a voice.
- The arp and tempo-synced settings follow the DAW's tempo, and a bounce sounds as you heard it.
- In REAPER, switch on "Send all keyboard input to plug-in" in the plugin window's title bar menu.
- In FL Studio, your keys play the channel selected in the Channel Rack, and a hardware synth's program change can move that selection. If your keys start playing another instrument, right-click CoolSynth's channel button and set Receive notes from to your keyboard.

## Controllers

Preferences, Audio and MIDI, MIDI controller, Set up… opens the controller setup.
- Controller presets: Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3 and MiniLab 3, NI Komplete Kontrol M32 and A series, Novation Circuit and Circuit Tracks. A known one sets itself up when plugged in.
- The guided setup asks for each knob and fader in turn.
- Its eight knobs turn the card you clicked last in the Synth view, and the pinned knobs in the Play view. Its faders move the four faders.

To learn one control, right-click a knob, choose MIDI learn, and turn the controller's knob right, then left. The setup lists every learned control: drag Lowest and Highest to set its range.

## Preferences

![Preferences, Display: Theme, Knob value arcs, Pop-up hints and Window size](guide/preferences.png)

- Audio and MIDI: in the app, the device, sample rate, buffer and MIDI inputs; the controller; MIDI clock in.
  - Output channels, shown for a device with more than two outputs, picks the stereo pair the app plays on, such as 15/16 on a mixer with 18. Another device starts on its first pair, and so does one that no longer has the pair you picked.
  - MIDI channel: Omni plays every channel, 1 to 16 only that one. MIDI learn, learned controls and MIDI clock work on any channel. In a DAW, set the channel on the track.
- Playing: Keyboard size, which marks your keyboard's range over the keys, and the Velocity curve.
- Engine: Quality (High: cleaner highs at about twice the CPU) and Multicore.
- Display: Theme (Studio, the default, Ice, Fresh, Graphite, Ember, Prism), Knob value arcs, Pop-up hints and Window size.

## The MCP server

In the app, Preferences, For developers, MCP server On lets an AI assistant such as Claude Code read and set the sound, click the screen and play notes.
It listens on `http://127.0.0.1:47613/mcp`, for this computer only.

## Reporting a fault

Open an issue on the [Issues page](https://github.com/tomcoolpxl/CoolSynth/issues): what you did, what you heard or saw, and what you expected ([CONTRIBUTING.md](../CONTRIBUTING.md)). If the screen does not start, the window names a log file to send.
