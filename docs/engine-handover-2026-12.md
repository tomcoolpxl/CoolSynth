# The engine handover, December 2026

Since D593 the engine repository, `tomcoolpxl/coolsynth-engine`, is CoolSynth's engine alone. CoolSynth 303 and CoolSynth 808 each carry their own engine.

The 303, 808 and 909 code left the engine's `main` in CoolSynth 0.21.0 (D590, D593).
The last commit that holds it is `fa2147e`, tagged `machines-last`.

Each app pins an older engine commit as its submodule: CoolSynth 808 `bdf48a2`, CoolSynth 303 `a0c5810`.
Those pins keep building untouched. Nothing changes for an app until it moves its pin.

## What each app takes

Copy the files below from `machines-last` into the app's own engine, under the same paths below `src/`. Then move the pin, or drop the submodule.

The lists are the files each app's code reaches through its includes, followed down from the app's own sources.

### CoolSynth 303 (30 files)

The files that left the engine's `main`, so they exist only at `machines-last`:

- `synth/v3/CircuitWdf.h`
- `synth/v3/Tb303Envelope.h`, `Tb303Filter.h`, `Tb303Lid.h`, `Tb303Oscillator.h`, `Tb303Output.h`, `Tb303Vca.h`, `Tb303Voice.h`

Changed on `main` since the tag, so take the tag's copy:

- `synth/v3/Module.h` (the Kick, TB-303 and 808 descriptors and the kit costs left it)

As they are on `main` and at the tag:

- `sync/`: `BeatSync`, `BlockClock.h`, `SyncClock`, `SyncCore`, `SyncHandoff.h`, `SyncMath.h`, `SyncNode`, `SyncSockets`, `SyncWire`
- `synth/ArpChoices.h`, `synth/GlobalDelay`, `synth/HalfBand2x.h`, `synth/SynthParameters.h`
- `synth/v3/ShaperProcessors.h`

### CoolSynth 808 (118 files)

The files that left the engine's `main`:

- `synth/StepSequencer.cpp`, `synth/StepSequencer.h`
- `synth/v3/CircuitWatch.h`, `CircuitWdf.h`
- `synth/v3/KickGenerator.h`, `Tb303Generator.h`, `Tr909BassDrum.h`
- `synth/v3/Tr808BassDrum.h`, `Tr808Clap.h`, `Tr808Cowbell.h`, `Tr808Cymbal.h`, `Tr808DrumsGenerator.h`, `Tr808Hats.h`, `Tr808MetalBank.h`, `Tr808MetalGenerator.h`, `Tr808RimShot.h`, `Tr808Snare.h`, `Tr808SnareClapGenerator.h`, `Tr808Tom.h`

Changed on `main` since the tag, so take the tag's copy:

- `synth/v3/EngineV3.cpp`, `EngineV3.h`, `LiveTap.h`, `Module.h`, `OffModules.h`, `Part.cpp`, `Part.h`, `SoundUnit.cpp`, `SoundUnit.h`, `Voice.cpp`, `Voice.h`, `VoiceCost.h`
- On `main` the types 11 to 15 are silent stand-ins, the Kit mode no longer has the 808 kit's handling, and the watch, the taps and the kit costs are gone.

As they are on `main` and at the tag: the other 87 files, everything else the 808 reaches under `FullPath.h`, `diagnostics/`, `sync/`, `synth/` and `synth/v3/` (the effects, the arpeggiator, the generators and processors the 808 compiles in, the sample library).

Copying the whole `src/` of `machines-last` is the simplest way, and is what the lists come to for the 808.

### Tests, test data and tools

These left the engine's `main` with the code, and are at `machines-last`:

- tests: `V3CircuitLanes`, `V3Kick`, the `V3Tb303` tests, the `V3Tr808` tests, `V3Tr909`, `StepSequencerTests`
- test data: `tests/data/kick808`, `kick909`, `tb303`, `tr808`
- ngspice tools: `tools/kick808`, `kick909`, `tb303`, `tr808`
- the engine's `THIRD_PARTY_NOTICES.txt` with Open303's notice, which belongs with the 303 code

## What stays in the engine

The shared helpers keep their places: `Module.h`, `ShaperProcessors.h`, `GlobalDelay`, `HalfBand2x.h`, `SynthParameters.h`, `ArpChoices.h` and `sync/`.
`cmake/CoolSynthFlags.cmake` and the targets `coolsynth_engine` and `coolsynth_config_flags` keep their names.

The type numbers 11 to 15 stay taken for good, as silent Off types, so saved sounds keep their numbers. A new type gets the next number at the end.

The Kit play mode stays as a plain one-voice mode, so a sound saved in it still plays.

## The stray notice line

CoolSynth 303's `THIRD_PARTY_NOTICES.txt` names Open303 for a file of the engine (`Tb303Generator.h`) the 303 app does not compile. When the 303 app takes its copy, that line can go or point at its own files.
