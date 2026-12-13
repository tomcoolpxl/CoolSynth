# CoolSynth

A two-layer hybrid synthesizer for Windows, Mac and Linux (planned), as a VST3 and CLAP plugin and a standalone app. Free and open source.

![CoolSynth with the lid closed: the chain of both layers with its level bars and the scope, the faders, the sound list, the arp playing its pattern, the Voices lane, the chord and the Pinned strip of eight knobs](screenshot.png)

Two layers play at once, stacked, split or by velocity.

Each layer is a chain of three sound sources, three filters or shapers and six effects, and any slot takes any module of its kind; six master effects follow both.

It comes with 209 sounds, an arpeggiator and chords. It works with any MIDI keyboard, and drives the Arturia MiniLab 3's screen and knobs.

## Download

Get the `CoolSynth-Setup` installer from the [latest release](https://github.com/tomcoolpxl/CoolSynth/releases/latest) and run it: the `.exe` for Windows, the `.pkg` for the Mac.

- Windows
  - It needs 64-bit Windows 10 or 11.
  - Windows may warn that the publisher is unknown, because the installer isn't code-signed: click More info, then Run anyway.
  - It puts the VST3 in `C:\Program Files\Common Files\VST3`, the CLAP in `C:\Program Files\Common Files\CLAP` and the app in the Start menu.
  - It can also download the sampled instruments of the [instrument library](https://huggingface.co/datasets/tomccargo/coolsynth-instruments), 2.6 GB for all of them.
- Mac
  - It needs Apple silicon and macOS 13 or later.
  - macOS blocks it at first, because the installer isn't signed: try to open it, then click Open Anyway in System Settings > Privacy & Security.
- The release also has the VST3, the CLAP and the app each as a zip for both systems, and their checksums.

Sounds and projects saved with 0.9.0 or later load in 0.12.0; those of 0.8.0 and older do not.

## Your first sound

- Open the CoolSynth app, or put CoolSynth on an instrument track in your DAW.
- Play your MIDI keyboard, the keys on screen, or in the app your computer keyboard: A S D F G H J K L are the white keys from C4.
- Click a sound in the Sounds list, or step through them with ‹ and › at the top.
- Switch the Arp on, or click Learn in the Chord lane and play a chord.
- Turn the eight knobs of the Pinned strip, then click Open the lid to edit the whole sound.

## What it does

- Sound sources
  - virtual analog, noise, 2- and 4-operator FM, wavetable, Karplus-Strong string, modal (bars, bells), granular
  - multisampled instruments, and your own WAV, AIFF and FLAC files, sliced or as a kit
  - sound chips: NES, Game Boy, C64 SID, AY and YM, Konami's SCC
  - circuit models of the TR-808's drums and the TB-303 bass line, and a modern kick
- Filters and shapers: ladder, state-variable (with the Oberheim SEM's morph and the SID's 6581 and 8580), bit crusher, wavefolder, saturator, formant, comb
- Modulation: envelopes, LFOs, a 16-step sequencer, a 24-slot matrix per layer
- Arpeggiator and chords: Euclidean rhythms, ratchets, chance, latched lines of up to 64 steps, chord memory; one for the sound, or one per layer
- Effects: distortion, lo-fi, phaser, flanger, chorus, tape and ping-pong delay, plate reverb with shimmer, room reverb, compressor, EQ, tempo-synced ducking, granular, pitch shifter, stutter
- Sounds: 209, in 15 rooms, from plain starting points to synthwave, techno, ambient, lo-fi, classic synths rebuilt in the Museum, an 808 kit and 40 sampled acoustic instruments; every one levelled to the same loudness
- Controllers: MIDI learn, a guided setup, and ready setups for the Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3 and MiniLab 3, NI Komplete Kontrol M32 and A series, and the Novation Circuit and Circuit Tracks
- In the app, an optional MCP server lets Claude Code read and set the sound and play notes

## The panel

The window has a lid.
- Closed, it shows what you need to play: the sound list, the arp, the voices, the chord and the Pinned strip.
- Open, it shows the whole sound to edit, a layer at a time, in lanes of cards, with the modulation and the Matrix.
- A card has three sizes, set by the two arrows at its right edge: folded, normal and all its settings.

Along the top runs the chain of both layers: each module has a level bar that turns amber where it drives the next one hard, and a click on one shows it on the scope, synced to the note's pitch.

Beside it are Glide, Brightness and Space, and faders for Layer A, Layer B, the FX send and the volume, each with a meter.

The Pinned strip's eight knobs belong to the sound: each is a macro, or any setting you pin to it: click a free "+" and then the setting, drag the "+" onto it, or right-click it and choose Pin to knob. Drag a macro by the handle before its name onto a knob to have it move that setting, or click the handle to arm it and drag on any knob to set how much it moves; a click on a macro shows what it moves, and Clear in its menu frees its place.

Every knob has one ring. A small dot under a knob says something modulates it, in the source's colour, or dark for several; a click on the dot lists them. Pointing at the knob shows how far they reach, and a selected source shows its span on each knob it moves, where a drag sets how much.

![CoolSynth with the lid open on layer A: the source and filter cards with the Amp EG and EG cards beside them, the modulation lane, the layer's effects and the master effects in their own lane](screenshot-lid.png)

Two looks, Ice (light, the default) and Fresh (dark), are in Preferences.

![The Fresh look with the lid open: the source and filter cards with the Amp EG and EG cards beside them, the modulation lane, the layer's effects and the master effects](screenshot-fresh.png)

## More

- [The panel](docs/interface-v3.md), part by part, with the computer keys, the controllers, the DAW and the MCP server
- [The MiniLab 3 in a DAW](docs/minilab.md)
- [Every sound by its kind](docs/sound-kinds.md)
- [How it is built](docs/architecture.md)
- [Release notes](docs/releases) and [all releases](https://github.com/tomcoolpxl/CoolSynth/releases)
- Its siblings on the same engine: [CoolSynth 303](https://github.com/tomcoolpxl/CoolSynth303), a bass line synthesizer modelled on the TB-303's circuit, and [CoolSynth 808](https://github.com/tomcoolpxl/CoolSynth808), a drum machine modelled on the TR-808's

To report a bug, build from source or propose a change, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

CoolSynth's own code is MIT licensed (see [LICENSE](LICENSE)).

It's built with [JUCE](https://juce.com) 9 under the free [Starter licence](https://juce.com/legal/juce-9-licence/).

The sampled instruments come from Versilian Studios' VSCO 2 Community Edition and the Versilian Community Sample Library, both CC0.

The TB-303 source is rewritten from [Open303](https://github.com/RobinSchmidt/Open303) by Robin Schmidt, MIT licensed; its notice is in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt), which the installer ships beside `LICENSE`.
