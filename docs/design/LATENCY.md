# Latency: from a key going down to the first sample of sound

A read-only audit of every delay between a key and the sound, at commit c2071c6. Nothing was built or run; the figures come from the code, two small calculations (`build/latency-audit/halfband.py`) and the sources at the end.
Since then (D416, D423): the arp's key sync and the app's first start in Windows Audio's low-latency mode at 128 samples are built, and `tests/LatencyTests.cpp` measures the delays. The steal fade and Drive's latency are left as they are (D416), ASIO is not built in (D418, D419), and Linux is still ALSA only.

Block period P, the length of one audio callback, used throughout:
- 48 kHz: 64 is 1.33 ms, 128 is 2.67 ms, 256 is 5.33 ms, 512 is 10.67 ms.
- 44.1 kHz: 64 is 1.45 ms, 128 is 2.90 ms, 256 is 5.80 ms, 512 is 11.61 ms.
- The app on the development machine runs at 44.1 kHz with 441 samples (10.0 ms), Windows Audio shared (the app's settings file, `audioSetup`).

## The path of a note

The key to the computer
- USB MIDI is polled every 1 ms; a 5-pin DIN note-on takes 0.96 ms on the wire (3 bytes at 31.25 kbaud).
  - About 1 ms either way. Not CoolSynth's.
- The operating system hands the message to JUCE's MIDI thread with a timestamp.
  - Windows: Win32 MIDI (`JUCE_USE_WINDOWS_MIDI_SERVICES` is 0), millisecond timestamps (`juce_Midi_windows.cpp:2791`).
  - Linux: the ALSA sequencer, nanosecond timestamps, 1 ms when the event carries none (`juce_Midi_linux.cpp:103-121`).

Into the audio thread, by route
- A MIDI device the app's Audio and MIDI settings enable goes through JUCE's `MidiMessageCollector`.
  - `AudioProcessorPlayer::handleIncomingMidiMessage` queues it (`juce_AudioProcessorPlayer.cpp:391-394`); each callback takes the queue out (`:242-243`).
  - The message's place is its time since the previous callback began (`juce_MidiMessageCollector.cpp:73`), shifted so the last callback's span ends at this block's end (`:128-137`).
  - With regular callbacks every note sounds exactly one block after it arrived, sample-accurately: P at every buffer size (1.33 to 11.61 ms), constant.
  - Placing it at the block's start instead would give 0 to P (P/2 on average) with that much jitter. The timestamped way costs P/2 on average and removes the jitter; Ableton and the JUCE and Core Audio lists give the same advice.
  - A late callback (more time passed than the block holds) squeezes the waiting notes into the block (`:105-126`): still in the first block after arrival, a little early.
- The MiniLab 3 in the app goes through CoolSynth's own lock-free queue, not the collector (D159).
  - The driver owns the DAW port and switches the player's input off for it (`src/interface/MiniLab3Driver.cpp:120-124`); keys go to `pushLiveMidi` (`:212-253`).
  - `pushLiveMidi` stamps the arrival with the high-resolution clock (`src/plugin/SynthAudioProcessor.cpp:543-557`).
  - `processBlock` places each at its distance from one block before this block began (`SynthAudioProcessor.cpp:705-717`): the same one-block constant P as the collector, without its lock.
- The panel's on-screen keys: the click reaches `handleNoteOn` on the message thread and a lock-free queue (`SynthAudioProcessor.cpp:490-503`); the audio thread plays them at the block's start (`:692-700`).
  - 0 to P after the click, P/2 on average, plus whatever the mouse and the message thread take. Fine for clicks.
- The MCP's play tool presses the same on-screen keyboard state on the message thread in 1 ms steps (`src/mcp/CoolSynthTools.cpp:378-394`), so its notes take the on-screen keys' path; only its controller moves enter the collector (`src/standalone/CoolSynthStandaloneApp.cpp:139-143`).
- A plugin: the host's events arrive with their sample positions and are used as they are (`SynthAudioProcessor.cpp:702-703`). Whatever delay the host adds for live input is the host's.

Inside `processBlock`
- The duplicate-note filter (D216) only drops a second copy within 3 ms (`src/midi/DuplicateNoteFilter.h:43-65`); it delays nothing.
- While a sampled instrument loads (D154) a key is dropped, not delayed (`SynthAudioProcessor.cpp:604-611`, `:646-650`): that key stays silent, the next one plays.
- The three sources are merged in time order (`:725-736`) and handed to the engine with their offsets (`:773-777`). No delay.

In the engine
- A host block longer than prepared is cut into prepared-size pieces with their own offsets (`external/coolsynth-engine/src/synth/v3/EngineV3.cpp:429-452`). No delay.
- A sound change (D158; since 0.10.4 D517, the sound before fading out over 10 ms) moves the playing sound to another unit; a new key goes to the new unit in the same block (`EngineV3.cpp:173-242`, `:302-325`). No delay.
- Multi-core: the units are rendered on the helpers while the audio thread waits for them in the same block (`EngineV3.cpp:515-519`, `AudioWorkers.cpp:231-267`). A note on a helper sounds in the same block, at the same sample, on or off.
- Each part renders up to the next event and handles it at its exact sample (`Part.cpp:450-499`). Chord memory keeps the offsets; only Strum spreads the chord's later notes on purpose (`ChordMemory.h:149-212`).

In the voice
- A free voice starts at the event's sample (`Part.cpp:748-779`, `Voice.cpp:111-127`, `:449-450`).
- A stolen voice that still sounds (above -80 dBFS) first fades out over 5 ms and only then starts the new note (`Voice.h:236`, `Voice.cpp:119-121`, `:465-476`).
  - 5 ms: 240 samples at 48 kHz, 220.5 at 44.1 kHz, at any buffer size.
  - Only when every voice the patch may use is busy (`Part.cpp:796-846`); the voice cap (D222) can make that fewer than 16.
  - The same key again retriggers its own voice at once (`Part.cpp:762-771`), as do mono, legato and the kit's voice (`:908-914`, `Voice.cpp:180-196`).
- Every generator runs 2 voice samples late and the envelopes wait as long (`Module.h:31-33`, `Voice.cpp:133`, `:534-538`).
  - The voices run at twice the host rate below 70 kHz (`Part.h:120`): 1 host sample at 44.1 and 48 kHz, 2 at 88.2 and 96 kHz.
- The amplifier's attack is at least 0.5 ms, at once from silence for generators that start from rest (`Voice.cpp:408-417`, `Voice.h:237`). Its first sample is already non-zero: a rise, not a delay.
- The TB-303 generator's amplitude passes a 200 Hz de-click low-pass, as Open303's (`Tb303Generator.h:302`, `:425`): a rise of about 1.1 ms (the group delay of a second-order Butterworth at 200 Hz). Part of its sound.
- The 808 and 909 circuits answer a trigger pulse of about 1 ms (`KickGenerator.h:404`); their onsets are the circuits' own and were not settled by reading.
- No generator has a start offset by default: the sample generator's Start is 0 (`SampleGenerator.h:118`). Leading silence inside a sampled instrument's files is data, not code.

After the voice
- The 2x half-band decimator (`Part.cpp:508-517`, `synth/HalfBand2x.h`): a 15th-order elliptic IIR (`halfband.py`).
  - Group delay 1.72 host samples at 100 Hz to 1 kHz, 1.8 at 5 kHz: 0.036 ms at 48 kHz, 0.039 ms at 44.1 kHz. None at 88.2 and 96 kHz.
- The inserts and master slots add nothing to the dry path, but for Drive.
  - Drive shapes at 2x and sends the whole signal, dry too, through an upsampler and a decimator (`synth/GlobalFxRack.cpp:225-278`): 3.44 host samples, 0.072 ms at 48 kHz, 0.078 ms at 44.1 kHz, per Drive slot.
  - The compressor has no lookahead (`synth/Compressor.cpp:47`, `:107-110`); the reverb's pre-delay is 0 by default and on the wet path only (`Inserts.h:111`); the pitch shifter, delay, room and grain delay only their wet signal (`PitchInsert.h:452-494`, `RoomInsert.h:175-176`, `GrainInsert.h:171-172`).
  - The soft clip is per sample, without memory; the safety limiter before it (D696, `OutputLimiter` in `EngineV3.h`) has no look-ahead, so no delay.
  - Before it the main output's 5 Hz one-pole DC blocker (D426, `OutputDcBlocker` in `EngineV3.h`): no delay, only a phase lead at the lowest notes (5.7 degrees at 50 Hz).
- CoolSynth reports its latency once, at prepare: `setLatencySamples(synthEngine.getLatencySamples())` (`SynthAudioProcessor.cpp:481`), the generators' delay plus the decimator's group delay, to the nearest sample (`Part.cpp`, D423).
  - 2 samples at every rate: 2.22 at 44.1 and 48 kHz (1 for the generators, 1.22 for the decimator counted from its output's own instant, the later sample of each pair), 2 at 88.2 and 96 kHz.
  - Until D423 it reported 3 at 44.1 and 48 kHz: the decimator's impulse peak, not its group delay.
  - `LatencyTests` measures it: 2.24 samples at 44.1 and 48 kHz, 2.00 at 88.2 and 96. The -80 dB onset falls on the attack's rise and reads 2 or 3 by the rate. It leaves out Drive's 3.44 per slot.
  - A host uses it to line the track up on playback; for a part played live it is simply added.

Out of the computer
- The callback renders P samples ahead of the device: that block plays after it is complete, so one P more.
- The device and its driver keep their own buffers on top.
  - WASAPI shared ("Windows Audio"): JUCE ignores the chosen buffer size and runs at the device's default period, about 10 ms (`juce_WASAPI_windows.cpp:687-694`, `:1393-1406`). Microsoft: 10 ms buffers by default, the audio engine itself 1.3 ms since Windows 10. One user measured 22 ms in shared mode.
  - WASAPI shared low latency ("Windows Audio (Low Latency Mode)", IAudioClient3): periods down to what the driver allows, 128 samples (2.67 ms) on Microsoft's inbox HD Audio driver (`juce_WASAPI_windows.cpp:665-685`).
  - WASAPI exclusive ("Windows Audio (Exclusive Mode)"): bypasses the audio engine; the period is the chosen size or the device's minimum, often 2.67 to 3 ms.
  - ASIO: not in this build (`JUCE_ASIO` is 0 by default, `juce_audio_devices.h:134-136`, and CMakeLists.txt:151-160 sets no audio flags). Sound On Sound measured MIDI-to-audio through ASIO at 44.1 kHz: 7.8 to 9.7 ms at 128, 10.3 to 15.5 ms at 256, 16.0 to 27.4 ms at 512.
  - DirectSound: the fallback when WASAPI fails (`StandaloneAudioSupport.cpp:172-176`), the slowest of them.
  - Linux: ALSA only (`JUCE_JACK` is 0, `juce_audio_devices.h:175-177`); see "On Linux".
- USB audio and the converters: 1 to 4 ms more, by interface (round trips at 64 samples range 3.6 to 12.2 ms across interfaces in the RTL Utility's results).

Key to sound on the development machine today, estimated
- 1 ms MIDI, 10 ms placement, 0.07 ms voice, 10 ms the block being played, about 10 ms or more in the shared engine and its buffer, 1 to 3 ms USB and converters: about 32 to 35 ms.
- At 128 samples, 48 kHz, exclusive or ASIO: 1 + 2.67 + 0.06 + 2.67 + about 3: about 9 to 10 ms, in line with Sound On Sound's ASIO figures.
- Sound On Sound: most players adjust to 15 ms if it is steady; about 17 ms is where many start to feel a lag. Studies put the target near 10 ms with under 1 ms of jitter.

## What CoolSynth adds itself

- Best case, a plain key: the one-block placement P plus 2 samples (3 before D423).
  - 64 samples: 1.40 ms at 48 kHz, 1.52 ms at 44.1 kHz. 512 samples: 10.73 ms, 11.68 ms.
- With a voice stolen: 5 ms more.
- With Drive slots: 0.07 ms more per slot.
- With the arp running on its own clock: the wait for the next step, up to a whole step (see the faults): 125 ms at the defaults.
- The block size P itself is the device setting, which the app chooses on first start (below): in that sense CoolSynth sets the largest part too.

## What the device and the system add

- The callback's own block, P, and the driver's buffers, from about 3 ms (exclusive, ASIO, JACK at small sizes) to 20 ms and more (WASAPI shared, ALSA through PipeWire at JUCE's defaults).
- MIDI transport and the driver: about 1 ms, jitter about 1 ms (Ableton measured mostly within plus or minus 1 ms).

## Faults and avoidable delay

The app opens WASAPI shared, where the buffer size does nothing
- On first start it picks "Windows Audio", the shared mode, over the others (`src/standalone/StandaloneAudioSupport.cpp:130-180`, `StandaloneAudioSupport.h:10-11`), with no preferred buffer size (`CoolSynthStandaloneApp.cpp:212-224` passes none).
- JUCE's settings still list sizes from the device's minimum up to 2048 (`juce_WASAPI_windows.cpp:1293-1318`), but in shared mode `open` uses the default period whatever is chosen (`:1399-1403`). A player who lowers it gets no change.
- The saved setup here (441 samples, 44.1 kHz, shared) is exactly that: about 10 ms in the placement, 10 ms in the block, and the shared engine's buffer on top.
- Fix: start in "Windows Audio (Low Latency Mode)" at its smallest period when the device offers one, else exclusive, else shared; ask for 128 samples (or 256) through `preferredSetupOptions`; offer ASIO if it is built in.
- Sure: high, from JUCE's code. What the interface's driver allows in low-latency mode is to be measured.

No ASIO in the app
- The interface on the development machine has an ASIO driver; the app cannot use it.
- JUCE 9 bundles the ASIO headers; turning `JUCE_ASIO` on is one compile flag. Steinberg's SDK is now under GPLv3 or Steinberg's own free proprietary licence, and CoolSynth is MIT: which licence to ship under is the user's decision.
- Sure: high.

On Linux the app talks ALSA only, at a large default buffer
- `JUCE_JACK` is 0, so there is no JACK device type, though docs/design/LINUX.md:33 says the app talks to either.
- JUCE's ALSA device defaults to 512 samples (`juce_ALSA_linux.cpp:962`) in 4 periods, reporting 3 periods of latency (`:295-313`): 1536 samples, 32 ms at 48 kHz, before PipeWire's own quantum.
- Fix and size: see "On Linux". Sure: high for the code, the PipeWire part to be measured.

The arp's first note waits for its next step
- Without a host clock (the app, or a stopped DAW) the arp's step clock starts at the first block after it is switched on and then runs on whether keys are held or not (`synth/Arpeggiator.cpp:307-315`, `:454-457`); only switching it off, panic or a host stop rearm it (`:91-109`, `:208-216`, `:242-247`).
- A key pressed between steps sounds at the next step: 0 to one step late. At the default 1/16 and 120 BPM a step is 125 ms (6000 samples at 48 kHz), 62.5 ms on average; at 1/4 it is 500 ms.
- The key's own offset is not used either: the part hands every note-on of the chunk to the arp before it makes the chunk's steps (`Part.cpp:412-422`), so a step at the chunk's start can sound before the key's sample.
- Latch changes nothing here: latched notes play on the same running clock.
- With a playing host the steps sit on the host's grid (`Arpeggiator.cpp:288-306`): waiting for the grid is expected there.
- Fix: when no key is held and nothing latched, the internal clock starts again at the first key's sample offset (key sync, as hardware arps do in free-running mode). Whether that is the behaviour wanted, or a switch, is the user's choice.
- Sure: high.

A stolen voice delays the new note by 5 ms
- `Voice::start` fades a sounding voice out over 5 ms before it starts the new note (`Voice.cpp:111-127`, `:465-476`).
- Fix: start the new note at once and let the old note's last 5 ms fade in a spare tail voice (one voice more per part, rendered only while a steal fades). Clicks stay away, the delay goes.
- Sure: high that it happens; how often depends on the patch's polyphony and the voice cap, to be measured.

Drive's latency is not reported
- 3.44 samples per Drive slot (`GlobalFxRack.cpp:264-275`), not in `getLatencySamples`. At most 0.08 ms per slot: inaudible live, a tiny phase offset against other tracks on playback.
- Fix: leave it, or count Drive slots in the reported latency (it would then change with the patch, and hosts redo their compensation on each change). Leaving it is the better trade.
- Sure: high.

Not faults, for the record
- The one-block placement of live MIDI is the standard trade (constant delay, no jitter); its cost shrinks with P.
- Notes during an instrument load are dropped by design (D154), not delayed.
- The on-screen keys and the MCP's play tool start at a block's start: 0 to P of jitter, fine for mouse and tests, not for measuring.

## What to change

Ordered by how much it gains.

- The arp's key sync: up to 125 ms (62.5 ms on average) at the defaults, more at slower rates; only while the arp runs on its own clock.
  - In `Arpeggiator::onNoteOn`, when nothing is held or latched and no host clock plays, rearm the clock; in `Part::renderChunk`, give the arp the key's offset so the first step falls on it.
- The app's default device on Windows: about 20 to 25 ms on every note.
  - Prefer "Windows Audio (Low Latency Mode)", then "Windows Audio (Exclusive Mode)", then shared, in `maybeApplyPreferredAudioBackend`; pass a preferred setup with 128 samples to the `StandalonePluginHolder`.
  - Offer ASIO (`JUCE_ASIO=1`) once the licence is chosen.
  - Show the device's reported output latency (`AudioIODevice::getOutputLatencyInSamples`) and the real buffer size beside the settings, so a size that does nothing is visible.
- Linux: about 25 to 40 ms on every note at JUCE's defaults, estimated.
  - Build with `JUCE_JACK=1` and prefer the JACK type through `pipewire-jack`; otherwise ask ALSA for 128 or 256 samples on first start.
- The steal fade: 5 ms on a stolen note.
- Drive in the reported latency: 0.07 ms per slot; not worth it.
- Smaller blocks are the player's lever for the rest: halving P removes P/2 twice (the placement and the block being played).

## On Linux

- The app as built offers ALSA only (`juce_audio_devices.h:168-177`; no flag in CMakeLists.txt:151-160). On PipeWire the ALSA "default" device is PipeWire's ALSA plugin.
- At JUCE's defaults: 512-sample periods, 4 of them, 3 counted as latency (`juce_ALSA_linux.cpp:295-313`, `:962`): 32 ms at 48 kHz in the ALSA ring.
- PipeWire then runs its graph at its own quantum; its default is 1024 samples (21.3 ms at 48 kHz) and the smallest quantum a client asks for usually wins. One report found the ALSA plugin's batch mode adding about 22 ms until `api.alsa.disable-batch` was set.
- Estimated key to sound at defaults: about 10.7 ms placement, 10.7 ms the block, 32 ms ALSA ring less what overlaps, 10 to 20 ms PipeWire: some 45 to 60 ms. That would be the small delay heard there. To be measured (`pw-top` shows each node's quantum and the driver's).
- Through JACK (pipewire-jack) a client's latency is one quantum plus the hardware's period; PipeWire with its pro-audio profile matches JACK's. At 128 samples that is about 5 to 7 ms output.
- Choices that need no code: in the app's Audio settings pick 128 or 256 samples; run it as `PIPEWIRE_LATENCY=128/48000 CoolSynth` so PipeWire's quantum follows.
- MIDI on Linux is timed by the sequencer in nanoseconds, so it adds no jitter of its own.

## The measurement to build

A new test class, `LatencyTests` (`tests/LatencyTests.cpp`, a `juce::UnitTest` in category "Audio"), its processors made with `std::make_unique` as `AudioScenarioTests` does. Each case finds the first output sample whose absolute value exceeds 1e-4 (-80 dBFS) on either channel after a note sent at a known sample, and logs every delay in samples and milliseconds.

Common rig
- `SynthAudioProcessor`, `setPlayConfigDetails(0, 2, rate, n)`, `prepareToPlay(rate, n)`, `ignoreLoadForTesting(true)`, a plain sound (one saw, attack at its minimum, no inserts, no master slots) set through the parameters as the V3 parameter tests do.
- Rates 44100, 48000 and 96000; blocks of 64, 128, 256 and 512; three silent blocks first.
- `expected = getLatencySamples()`; the onset delay is `onsetIndex - (blockIndex * n + sampleOffset)`.

The host's path (`processBlock` with a `MidiBuffer`)
- A note-on at offsets 0, 1, n/2 and n-1 of the fourth block.
- Assert: the delay is the same at all four offsets within 1 sample (sample-accurate), and `0 <= delay <= expected + 1`.
- Assert: `getLatencySamples()` is 3 at 44.1 and 48 kHz and 2 at 96 kHz, and the measured delay of the saw is within 1 sample of it.
- With a Drive insert at Mix 100%: log the delay; assert it is at most `expected + 4`.

Each generator type
- The same, for every generator type with its defaults in slot 1, at 48 kHz, 128 samples, offset 37.
- Assert the first non-silent sample at most `expected + 1` for the types that start from rest (`GeneratorSlot::startsFromRest`) and the oscillators; for the 808, 909, TB-303, String, Modal and Grain types log the delay and the time to reach a tenth of the first 50 ms's peak, and assert that time is under 3 ms (the 303's de-click and the circuits' trigger fit inside it). A type over the limit is named in the failure.

A sampled instrument
- A factory sound with a sampled instrument, `loadSampledInstrumentsNow()`, then the host's-path case.
- Assert the onset at most `expected + 1 ms`; log it per instrument and style. With the test's stand-in library this checks the code; the real library's leading silence needs the same case run with the installed instruments (log only).

Multi-core on and off
- Hold a long note, change the sound so the first fades out beside the new one (since 0.10.4 for 10 ms, so the note comes in the next block), so two units render; then the host's-path note.
- Run with `setMultiCore(true)` and `false`: assert the same onset delay and bit-identical output.

The app's MIDI input (JUCE's collector)
- A `juce::AudioProcessorPlayer` with the processor, started through `audioDeviceAboutToStart` with a small fake `AudioIODevice` (rate, n, two outputs), then rendered through `audioDeviceIOCallbackWithContext` into two output buffers.
- Between two callbacks, `getMidiMessageCollector().addMessageToQueue(noteOn.withTimeStamp(Time::getMillisecondCounterHiRes() * 0.001))`; record the time of the callback before and the time of the queueing.
- Assert: the note sounds in the first callback after it was queued, never later; its offset in that block is at least `n - 1 - samplesBetween(previous callback, queueing) - 1` and at most `n - 1`, plus `expected`.

The MiniLab's queue
- `pushLiveMidi(noteOn)`, then `Thread::sleep(2)`, then `processBlock`, with the times around both taken by the test.
- Assert: the note sounds in that block at `n - samples(since push)` within plus or minus 48 samples (1 ms of timer error) plus `expected`, clamped to 0 when the wait was longer than a block (use n = 512 so 2 ms fits).

The on-screen keys
- `getKeyboardState().noteOn(1, 60, 1.0f)`, then `processBlock`.
- Assert: onset delay from the block's start at most `expected + 1`.

A stolen voice
- Polyphony 1 in poly mode (or 2 notes held over the limit), a long release; play a note, release it, play another while the first still sounds.
- Today the delay is `expected + 240` at 48 kHz: log it. Once the steal fade overlaps, assert at most `expected + 1`.

The arp's first step
- Arp on, internal tempo 120, 1/16; 1 s of silent blocks (the clock running); then a key at a sample that falls mid-step.
- Today the delay is up to 6000 samples at 48 kHz: log it. With key sync, assert at most `expected + 1`. The same with Latch on.
- With a play head that plays at 120 BPM: assert the first note on the next 1/16 grid sample plus `expected`, within 1 sample.

On the real device, for the user's hands only
- The device round trip at each mode and size, with Oblique Audio's free RTL Utility and a cable from output to input; together with the code's figures above that gives key to sound.

## Could not settle by reading

- What the audio interface's own driver allows in WASAPI low-latency mode (its smallest IAudioClient3 period) and in exclusive mode, and its real output latency in shared mode.
- How much JUCE's WASAPI shared output keeps queued beyond one period on this device; `getOutputLatencyInSamples` would tell.
- On Linux: the buffer size the app was set to there, the quantum PipeWire really runs at with the app open, and whether the ALSA plugin runs in batch mode on that card.
- Leading silence in the installed sampled instruments' files; the tests use a stand-in library.
- The onsets of the 808, 909 and 303 circuits, the Grain and Modal generators: by measurement only.
- How often a steal happens in real playing, with the voice cap of heavy patches.
- Whether `JUCE_JACK=1` builds on the Linux machine with the headers `pipewire-jack` installs.

## Sources

- JUCE 9 in `external/JUCE`: `juce_MidiMessageCollector.cpp`, `juce_AudioProcessorPlayer.cpp`, `juce_StandaloneFilterWindow.h`, `juce_WASAPI_windows.cpp`, `juce_ALSA_linux.cpp`, `juce_audio_devices.h`.
- Microsoft, Low Latency Audio: https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio
- Microsoft, IAudioClient3: https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nn-audioclient-iaudioclient3
- Shared mode stuck at 10 ms on the old interface: https://github.com/WeAreROLI/JUCE/issues/560 ; IAudioClient3 below 10 ms: https://github.com/PortAudio/portaudio/issues/385 ; 22 ms in shared mode: https://learn.microsoft.com/en-us/answers/questions/280467/is-it-possible-that-shared-audio-latency-in-wasapi
- Sound On Sound, The Truth About Latency (parts 1 and 2): https://www.soundonsound.com/techniques/truth-about-latency-part-1 and https://www.soundonsound.com/techniques/truth-about-latency-part-2
- Ableton, MIDI Fact Sheet (latency before jitter, measured jitter): https://www.ableton.com/en/manual/midi-fact-sheet/
- Live MIDI placed one buffer late at its timestamp: https://lists.apple.com/archives/coreaudio-api/2014/Mar/msg00026.html ; https://cm-mail.stanford.edu/pipermail/stk/2022-April/001387.html ; https://forum.juce.com/t/midi-event-offsets-always-zero-live-input/7889
- Latency targets for playing (about 10 ms, jitter under 1 ms): https://arxiv.org/pdf/2503.11562 ; https://qmro.qmul.ac.uk/xmlui/bitstream/handle/123456789/44614/Jack%20Action-sound%20Latency%202018%20Accepted.pdf?sequence=1
- PipeWire's defaults: https://docs.pipewire.org/page_man_pipewire_conf_5.html ; ALSA plugin batch latency: https://gitlab.freedesktop.org/pipewire/pipewire/-/issues/940 ; PipeWire matching JACK: https://www.kvraudio.com/forum/viewtopic.php?p=8760148 ; JUCE and JACK on PipeWire: https://forum.juce.com/t/understanding-how-juce-handles-jack-on-linux/65998
- Steinberg's ASIO under GPLv3 or its own licence: https://heise.de/-10963451 ; https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024
