# WP08, first part: what the engine must report and hold

Built by an agent (engine 4004c59), waiting for the lead's check. The user's four picks for Times (D388) are built on it: its range kept, a percentage reading, the global envelope's, a controller's page. It changes the shared engine and the saved format, so it goes before the panel's part of WP08 and alone in the build folder.
Decided in D382: the "Out" meter, the live dots, "Times".
Where something is not decided here, build the plainest thing that works, mark it "GAP (WP08 question)" and list it in the report.

CoolSynth stays not releasable until WP10 (D375).

## What it is for

Three things the panel of WP08 will show and cannot show truthfully yet.
- A meter of what really leaves CoolSynth, with a sign while the soft clip works.
- An effect's live value as the engine really uses it, Space included.
- "Times", the fifth knob the approved drawing gives an envelope.

Every factory sound must play as before, bit for bit, with Times at its starting value.

## Found out: how it is today

The live record.
- `LiveFrame` (`external/coolsynth-engine/src/synth/v3/LiveTap.h` 50 to 55): two `LiveLayer`s, `master` (6 effects of 12 values, "after the effect routes"), `peakLeft` and `peakRight`. It is 2064 bytes and whole words, tied by `static_assert`s.
- The playing sound's unit fills and publishes it at the end of its block (`SoundUnit.cpp` 490 to 497 for a layer's peaks, 622 to 631 for the sound's, 646 for `publish`).
- The sound's peak is taken in the unit: before the engine's sum of every sounding unit and before the soft clip, and without earlier sounds still ringing.
- The app reads it through `LiveState` (`src/plugin/LiveState.h`, `.cpp`).

The sum and the clip.
- `EngineV3.cpp` 535 to 555: every sounding unit is summed, earlier sounds fading or ringing out included, then the main output is soft clipped sample by sample. `clippedSamples` already counts the samples above 0.8. A drum on its own output (D343) is not clipped.

Space.
- `withSpace` (`SoundUnit.cpp` 39 to 41, D176): a reverb's, delay's or room's wet share times 2^space. It is applied as an effect is processed (465, 476, 560, 573); the live record takes an effect's values before it.
- A filter's Cutoff in the record already is the value after Brightness.

Envelope times.
- `Envelope::Parameters` (`Envelope.h` 25 to 42) holds delay, attack, hold, decay, release in seconds. `noteOn` takes a `timeFactor` that stretches every time of that note, clamped to 1/256 to 256 (`Envelope.h` 90 to 94); a voice passes one factor for each envelope (`Voice.cpp` 224 to 228), which the matrix's envelope-time targets fill.
- The app's envelope parameters are in `src/parameters/v3/PartParameters.cpp` (80 and 130 for the delays); the controller's pages name them in `src/interface/InterfaceModel.cpp` 575.

The saved format.
- `processorStateFormatVersion` is 18 (`src/plugin/SynthAudioProcessor.cpp` 82), `patchFormatVersion` 17 (`src/presets/PatchState.h` 12). Nothing released carries them; 0.8.0 has 17 and 16. There is no migration (D375): a save with another number is refused.

CoolSynth 303 and 808 build against the same engine and its record.

## What to build

The engine, in `external/coolsynth-engine`, committed and pushed there first.

The output's peak.
- The record gains the peak of the main output after the sum and after the soft clip, left and right, and whether the clip worked in that block (any sample above the clip's threshold, as `clippedSamples` counts).
- The engine fills these, since only it has the sum; the unit's own peaks stay as they are, for whoever wants the playing sound alone.
- The record is still published once a block from one thread, never waits and never allocates. If the engine must publish instead of the unit, say so in the report and keep the one-writer rule.
- With no window showing nothing is computed for it (`wanted()`), as today.

Effects after Space.
- The values of a layer's effects and of the master effects in the record are the ones the effect is processed with: after the effect routes and after `withSpace`.
- Nothing else in the record changes meaning.

Times.
- Each envelope gains a setting, Times: a factor on all of that envelope's times at once (delay, attack, hold, decay, release), 1 at its start.
- It multiplies the `timeFactor` a note's envelope starts with, so the matrix's envelope-time targets move the same thing they move today, on top of it.
- Its range and its skew: the plainest that fits the existing clamp of 1/256 to 256 and reads well on a knob with 1 in the middle; mark the numbers "GAP (WP08 question)" and list them, with what other synths use if you can find it online (free sources only).
- With Times at 1 every factory sound renders bit for bit as before.

The app.
- The parameter for each envelope of each layer, named "Times", after the envelope's existing ones so no existing parameter's place in the host's list moves where that can be avoided; say in the report what moved.
- The bank parser and writer take it like the envelope's other settings; a sound that does not name it has 1.
- `processorStateFormatVersion` 19 and `patchFormatVersion` 18. No migration. The tests that hold the numbers follow.
- `LiveState` hands the new fields on. No panel code reads them in this part.

The tests.
- The engine's: the output's peak equals the peak of what the engine wrote, on a sound with a tail from an earlier sound and on one driven into the clip; the clip flag is up only then. An effect's Mix in the record follows Space. An envelope with Times 2 takes twice as long as with 1, sample for sample at the stage ends; with a matrix route on its time as well, both apply.
- Determinism: all 139 factory sounds render as before (the existing check).
- The app's: the format numbers; a sound saved and loaded keeps Times; a bank line with Times parses and writes back.

## Not in this part

- Anything on the panel: the meter's drawing, the dots, the modulator row, the source strip. That is the second part of WP08.
- MPE Pressure and MPE Slide, which the engine does not write yet.
- A history of a source's value, or audio for scopes, in the tap.
- The effects row's three sizes (D382), which is the rack's.

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md` and `docs/design/INTERFACE_ARCHITECTURE.md` first.
- One optimised Debug build per change and only the tests the change touches (`COOLSYNTH_TEST_ONLY`). The whole suite once at the end.
- Nothing may put a window on the user's screen: the test programs call `coolsynth::diag::keepFailuresOffTheScreen()` first (`src/diagnostics/QuietFailures.h`; the engine's test program has its own). Check that before the first run. Never run a test in a loop that waits and kills.
- The renderer `CoolSynthRender.exe` may be another session's: read its command line before ending one.
- The engine is committed and pushed in the submodule first, then the pointer here. Commit by path with a message file; no heredocs; no branches.
- `docs/architecture.md` gets the record's new fields and Times in a line each; `TODO.md` item 42 before and after; a line in TODO that 303 and 808 need a rebuild against the new engine.

## The report

- What was built, with file paths and the engine's commit.
- The numbers: the record's size before and after, the time of one publish, the determinism check's result.
- What moved in the host's parameter list.
- What could not be checked, plainly.
- Questions for the user, each with what it blocks: Times' range and skew at least.
