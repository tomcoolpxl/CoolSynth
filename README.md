# CoolSynth

A bi-timbral, multi-engine synthesizer for Windows, Mac and Linux: virtual analog, FM, wavetable, granular, physical modelling, samples and sound chips, with an arpeggiator and chords, as a VST3 and CLAP plugin and a standalone app. Free and open source.

![CoolSynth with the lid closed: the chain of both layers with its level bars and the scope, the faders, the eight Pinned knobs, the sound list, the arp playing its pattern, the chord and the Voices lane](screenshot.png)

Two layers play at once, stacked, split or by velocity.

Each layer has three sound sources, three filters or shapers and six effects, and each slot can hold any module of its type. Six master effects process both layers.

It comes with 209 sounds, an arpeggiator and a chord mode. It works with any MIDI keyboard and supports the Arturia MiniLab 3's display and knobs.

## Download

Get the `CoolSynth-Setup` installer from the [latest release](https://github.com/tomcoolpxl/CoolSynth/releases/latest) and run it: the `.exe` for Windows, the `.pkg` for the Mac. On Linux, use the one-line installer or the `.deb` or `.rpm`.

- Windows
  - It needs 64-bit Windows 10 or 11.
  - Windows may warn that the publisher is unknown, because the installer isn't code-signed: click More info, then Run anyway.
  - It installs the VST3 to `C:\Program Files\Common Files\VST3`, the CLAP to `C:\Program Files\Common Files\CLAP` and adds the app to the Start menu.
  - It can also download the sampled instruments from the [instrument library](https://huggingface.co/datasets/tomccargo/coolsynth-instruments), 2.6 GB in total.
- Mac
  - It needs Apple silicon and macOS 13 or later.
  - macOS blocks it at first, because the installer isn't signed: try to open it, then click Open Anyway in System Settings > Privacy & Security.
- Linux
  - It needs a 64-bit PC with glibc 2.35 or later: Ubuntu 22.04, Debian 12, Fedora 36, Arch or newer.
  - The one-line installer installs for your user only, with no administrator password: the app in `~/.local/bin`, the VST3 in `~/.vst3`, the CLAP in `~/.clap` and a menu entry. It checks the download's checksum first.
    ```bash
    curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-linux.sh | sh
    ```
  - Or download `install-linux.sh`, read it and run it.
  - Without it: unpack the `.tar.gz` and run its `install.sh`; `./install.sh --uninstall` removes it again and keeps your sounds and settings.
  - The `.deb` and `.rpm` install for every user of the computer: the app in `/usr/bin`, the plugins in `/usr/lib/vst3` and `/usr/lib/clap`.
  - The one-line installer asks which sampled instruments to download; run `coolsynth-instruments` any time to get or remove them.
- The release also has the VST3, the CLAP and the app as zip files for Windows and the Mac, a Linux archive, the full source with everything it needs to build, and checksums.

## Getting started

- Open the CoolSynth app, or put CoolSynth on an instrument track in your DAW.
- Play your MIDI keyboard, the on-screen keyboard, or in the app your computer keyboard: A S D F G H J K L are the white keys from C4.
- Click a sound in the Sounds list, or step through the sounds with ‹ and › at the top.
- Switch the Arp on, or click Learn in the Chord lane and play a chord.
- Turn the eight Pinned knobs. Click Open the lid to edit the whole sound.

## Features

- Sound sources
  - virtual analog, noise, 2- and 4-operator FM, wavetable, Karplus-Strong string, modal (bars, bells), granular
  - multisampled instruments, and your own WAV, AIFF and FLAC files, sliced or as a kit
  - sound chips: NES, Game Boy, C64 SID, AY and YM, Konami's SCC
  - circuit models of the TR-808's drums and the TB-303 bass line, and a modern kick
- Filters and shapers
  - ladder, diode ladder, and state-variable with the Oberheim SEM's morph and the SID's 6581 and 8580
  - bit crusher, wavefolder, saturator, formant, comb
- Modulation
  - envelopes, LFOs and a 16-step sequencer
  - a 24-slot matrix per layer
- Arpeggiator and chords
  - Euclidean rhythms, ratchets, chance
  - latched sequences of up to 64 steps
  - chord memory
  - one arpeggiator for the sound, or one per layer
- Voices
  - poly, mono and legato, glide, and per layer accent and slide
- Effects
  - distortion, lo-fi, compressor, EQ, tempo-synced ducking
  - phaser, flanger, chorus
  - tape and ping-pong delay, plate reverb with shimmer, room reverb
  - granular, pitch shifter, stutter
- Sounds
  - 209 in 15 rooms, all loudness-matched
  - init sounds, synthwave, techno, ambient, lo-fi, recreations of classic synths
  - an 808 kit and 40 sampled acoustic instruments
- Controllers
  - MIDI learn and a setup wizard
  - mappings for the Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3 and MiniLab 3, NI Komplete Kontrol M32 and A series, and the Novation Circuit and Circuit Tracks
- MCP server
  - optional, in the app
  - Claude Code can read and set the sound and play notes

## Interface

The window has a lid.
- Closed, it shows what you play with: the eight Pinned knobs, the sound list, the arpeggiator, the chord mode and the voice settings.
- Open, it shows the whole sound for editing, one layer at a time, as rows of cards that fold and expand, with the modulators and the Matrix.
- Copy to B and Copy to A copy a layer, or one card, to the other layer.

The signal chain of both layers runs along the top.
- Each module has a level bar that turns amber when it drives the next module hard.
- Click a module to see its output on the scope, synced to the note's pitch.

Next to it are Glide, Brightness and Space, and faders with meters for Layer A, Layer B, the FX send and the volume.

The eight Pinned knobs are saved with the sound: each is a macro, or any setting you pin to it. They sit in a bar under the top band that you can hide.

A dot under a knob shows that it is modulated; hover over the knob or select the source to see the range.

![CoolSynth with the lid open on layer A: the Pinned bar, the source and filter cards with the Amp EG and EG cards beside them, the modulators and the effects](screenshot-lid.png)

Two themes are in Preferences: Ice (light, the default) and Fresh (dark).

![The Fresh theme with the lid open: the Pinned bar, the source and filter cards with the Amp EG and EG cards beside them, the modulators and the effects](screenshot-fresh.png)

## Documentation

- [Interface guide](docs/interface-v3.md): every part, the computer keyboard, controllers, DAWs and the MCP server
- [The MiniLab 3 in a DAW](docs/minilab.md)
- [All sounds by type](docs/sound-kinds.md)
- [Architecture](docs/architecture.md)
- [Release notes](docs/releases) and [all releases](https://github.com/tomcoolpxl/CoolSynth/releases)
- Related synths on the same engine: [CoolSynth 303](https://github.com/tomcoolpxl/CoolSynth303), a bass line synthesizer modelled on the TB-303's circuit, and [CoolSynth 808](https://github.com/tomcoolpxl/CoolSynth808), a drum machine modelled on the TR-808's

To report a bug, build from source or propose a change, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

CoolSynth's own code is MIT licensed (see [LICENSE](LICENSE)).

It's built with [JUCE](https://juce.com) 9 under the free [Starter licence](https://juce.com/legal/juce-9-licence/).

The sampled instruments come from Versilian Studios' VSCO 2 Community Edition and the Versilian Community Sample Library, both CC0.

The interface's fonts are Inter, JetBrains Mono and Archivo, under the SIL Open Font License 1.1.

The TB-303 source is rewritten from [Open303](https://github.com/RobinSchmidt/Open303) by Robin Schmidt, MIT licensed; its notice is in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt), which the installer ships beside `LICENSE`.
