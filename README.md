# CoolSynth

A bi-timbral, multi-engine synthesizer for Windows, Mac and Linux: virtual analog, FM, wavetable, granular, physical modelling, samples and sound chips, with an arpeggiator and chords, as a VST3, CLAP and Audio Unit plugin and a standalone app. Free and open source.

![CoolSynth in the Ice look: the title bar with the navigation, the top card with the chain of both layers, the scope, the faders, the low row with Brightness, Space and the sound's name, the eight Pinned knobs, layer A's Layer lane, and its source, filter, envelope, modulation and effect cards](screenshot.png)

Two layers play at once, layered, split or by velocity.

Each layer has three sound sources, three filters or shapers and six effects, and each slot can hold any module of its type. Six master effects process both layers.

It comes with 219 sounds, an arpeggiator and a chord mode. It works with any MIDI keyboard or controller.

## Install

Everything is on the [latest release](https://github.com/tomcoolpxl/CoolSynth/releases/latest): the app, the VST3 and the CLAP, on the Mac also the Audio Unit. [Where it all goes, updating and removing it](docs/install.md).

Windows 10 or 11, 64-bit: install it with [Scoop](https://scoop.sh), for your user only. New to Scoop? [Getting it takes two lines](docs/install.md#getting-scoop).
```pwsh
scoop bucket add tomcoolpxl https://github.com/tomcoolpxl/scoop-bucket
scoop install coolsynth
```
To get the latest version later, one line:
```pwsh
scoop update coolsynth
```
Or run `CoolSynth-Setup` (the `.exe`) from the latest release, which can also download the recorded instruments. Windows may say the publisher is unknown, because it isn't signed: click More info, then Run anyway.

Mac with Apple silicon, macOS 13 or later: paste this in Terminal.
```bash
curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-macos.sh | bash
```
Or open `CoolSynth-Setup` (the `.pkg`), which can also download the recorded instruments. macOS blocks it once, because it isn't signed: click Open Anyway in System Settings > Privacy & Security.

Linux, 64-bit with glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36, Arch or newer): paste this in a terminal.
```bash
curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-linux.sh | sh
```
It installs for your user and asks which recorded instruments to download. Or install the `.deb`, the `.rpm`, the Arch `PKGBUILD` or the `.tar.gz` from the latest release.

The release also has the app and the plugins as zip files for Windows and the Mac, the full source and checksums.

## Getting started

- Open the CoolSynth app, or put CoolSynth on an instrument track in your DAW.
- Play your MIDI keyboard, the on-screen keyboard, or in the app your computer keyboard: A S D F G H J K L are the white keys from C4.
- Click the sound's name to pick a sound from the list, or step through the sounds with ‹ and ›.
- Switch the Arp on in the top bar. Click Play to see the Arp and Chord; set Chord to Custom 1, click Learn and play a chord.
- Turn the eight Pinned knobs, or edit the whole sound in the Synth view.

## Features

- Sound sources
  - virtual analog, noise, 2- and 4-operator FM, wavetable, Karplus-Strong string, modal (bars, bells), granular
  - multisampled instruments, and your own WAV, AIFF and FLAC files, sliced or as a kit
  - drag your own files onto a sample card; Tune finds their pitch, a folder plays as a keymap, round robin or at random
  - sound chips: NES, Game Boy, C64 SID, AY and YM, Konami's SCC
- Filters and shapers
  - ladder, diode ladder (LP, BP, HP), and state-variable with the Oberheim SEM's morph and the SID's 6581 and 8580
  - bit crusher, wavefolder, saturator, formant, comb
- Modulation
  - envelopes, LFOs with a drawn shape, an envelope follower and a 16-step sequencer with slide and accent per step
  - a 24-slot matrix per layer
  - in a CLAP host, the host's modulators move any continuous setting, a voice's own settings per note
- Arpeggiator and chords
  - one arpeggiator for the sound, playing layer A, B or both
  - 19 patterns, 13 divisions with triplets and dotted, swing, chance
  - the note of each step can be edited
  - Euclidean rhythms on two loops, one for the triggers and one for the notes, with rotate
  - step lanes: up to 16 steps, each on or off with its own velocity and length, drawn with the mouse
  - Hold, for sequences of up to 64 steps
  - chord memory: 12 chords and 3 custom chords you learn from the keys
  - the app follows a MIDI clock, and a sound can keep its own tempo
- Voices
  - poly, mono, legato and unison, glide, and per layer accent and slide
  - per layer key and velocity ranges, volume, pan and transpose
  - oversampled; a High quality setting doubles it for cleaner highs
- Effects
  - distortion, lo-fi, compressor, four-band EQ, tempo-synced ducking
  - phaser, flanger, chorus, vintage chorus, tremolo
  - tape and ping-pong delay, plate reverb with shimmer, room reverb
  - granular, pitch shifter, stutter
- Sounds
  - 219 in 15 rooms, all loudness-matched
  - init sounds, synthwave, techno, ambient, lo-fi, recreations of classic synths
  - 40 sampled acoustic instruments
- Controllers
  - MIDI learn with a range per control, and a setup wizard
  - mappings for the Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3 and MiniLab 3, NI Komplete Kontrol M32 and A series, and the Novation Circuit and Circuit Tracks
- MCP server
  - optional, in the app
  - Claude Code can read and set the sound, work the panel by name or by its keys, and play notes

## Interface

The top bar holds the navigation: Layer A and Layer B, Play, Synth and Matrix, Controls and Keys. A click on the logo shows the version. The sound's name with Init, Save and Revert sits under the scope and the faders.
- Layer B: + Layer B adds a second layer; a layer's right-click menu copies it to the other layer or deletes it.
- Play, Synth or Matrix, one at a time. Play: the arpeggiator and the chord mode. Synth: the whole sound, one layer at a time, as rows of cards in four sizes, each with a full view of all its settings, with the modulators. Matrix: every modulation routing of the picked layer.
- With two layers, a Layer lane in Play and Synth holds the picked layer's volume, pan, tuning, key and velocity ranges and voice settings, and how the two layers play together. With one layer they are small knobs under the top card.
- Controls: the eight Pinned knobs, saved with the sound. Each is a macro, or any setting you pin to it.
- Keys: the on-screen keyboard with the pitch and mod wheels.

The top card shows the signal chain of each layer and the master effects as tiles.
- Each module has a level bar that turns amber when it drives the next module hard.
- Click a module to see its output on the scope, synced to the note's pitch; the padlock holds the picture.
- Beside it are faders with meters for Layer A, Layer B, the FX mix and the volume; under them, Brightness and Space.

Envelopes, filters, the LFOs, the EQ, the step sequencer and a sample's start, end and loop are edited by dragging on their pictures. Every card opens a big screen with all its settings, and cards are dragged to reorder them.

Hints pop up at the pointer after a short rest; the ? on the hint line switches them off.

A dot under a knob shows that it is modulated; hover over the knob or select the source to see the range.

![CoolSynth in the Play view with one layer: the layer's settings as small knobs in the low row, the arp and the chord lanes](screenshot-lid.png)

Two themes are in Preferences: Ice (light, the default) and Fresh (dark).

![The Fresh theme: the title bar, the top card, the Pinned knobs and layer A's cards](screenshot-fresh.png)

## Documentation

- [Interface guide](docs/interface-v3.md): every part, the computer keyboard, controllers, DAWs and the MCP server
- [All sounds by type](docs/sound-kinds.md)
- [Architecture](docs/architecture.md)
- [Release notes](docs/releases) and [all releases](https://github.com/tomcoolpxl/CoolSynth/releases)
- Related synths: [CoolSynth 303](https://github.com/tomcoolpxl/CoolSynth303), a bass line synthesizer modelled on the TB-303's circuit, and [CoolSynth 808](https://github.com/tomcoolpxl/CoolSynth808), a drum machine modelled on the TR-808's

To report a bug, build from source or propose a change, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

CoolSynth's own code is MIT licensed (see [LICENSE](LICENSE)).

It's built with [JUCE](https://juce.com) 9 under the free [Starter licence](https://juce.com/legal/juce-9-licence/).

The sampled instruments come from Versilian Studios' VSCO 2 Community Edition and the Versilian Community Sample Library, both CC0.

The interface's fonts are Inter, JetBrains Mono and Archivo, under the SIL Open Font License 1.1.
