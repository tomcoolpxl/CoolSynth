# WP02: the live tap

Built and checked (engine 371fba1, here 4357b60). Changes nothing a player sees or hears.

What was built beyond these words, and what a later package must know.
- Slot values are in the module's own units (Hz and so on); insert and master values are the settings from 0 to 1 after the effect routes and before Space.
- A layer's peak is taken as it leaves its effects, before its level and pan. The sound's peak is the playing sound's own output after its gain and fade: before the engine's soft clip, without earlier sounds still ringing.
- A layer that did not render has its sources and slots filled, its inserts and peaks 0.
- `stepPosition` is the step about to play at the block's end; `loudness` the matrix's own offset.
- With the tap not wanted, a little more runs than a null check and one load: one flag stored per layer per block, and a flag tested per slot in each voice's sub-block.
- `LiveTap::publishCount()` exists in every build, read from the lock's counter.
- "One writer per block" holds: each unit's task is claimed once, and the audio thread waits for the helpers before the block ends. It would break if `setLiveTap` were called while audio plays; `LiveState` calls it only as it is made and as it goes.
- Found on the way: the engine's "same on one core as on several, bit for bit" holds only when the calling thread flushes denormals, as the helpers do. The plugin's audio thread does; a test that renders on its own thread must too (`juce::ScopedNoDenormals`).

## What it is for

The one way values cross from the sound to the screen: a small record of what the engine just did, published once per block, read by a window without ever making the audio wait.
Later packages draw the live dots, the scopes and the meters from it.

## Read first

- `docs/design/INTERFACE_ARCHITECTURE.md`: "Threads and the three flows", "The live tap".
- In the engine (`external/coolsynth-engine/src/synth/v3/`):
  - `CircuitWatch.h`, and how a watch is handed down: `EngineV3.h` 63 to 68, `SoundUnit.h` 99 to 103, `Part.h` 120. The tap is handed down the same way.
  - `Modulation.h` 23 to 92 (`ModSources`, `SlotOffsets`), `ModMatrix.h` 125 to 133 (`MatrixOffsets`).
  - `Voice.h` 283 to 340, `Voice.cpp` 543 to 705: where a voice's sources, offsets and the values given to each slot are.
  - `Part.h` 181 to 194 and 268 to 285, `Part.cpp` 439 to 555: the layer-wide sources, the voices and their order.
  - `SoundUnit.cpp` 367 to 542: the layers rendered one after the other, the effect routes on inserts and master effects.
  - `EngineV3.h` 187 and `EngineV3.cpp` 479 to 512, `AudioWorkers.cpp` 167 to 218: which thread renders a unit.
- https://raw.githubusercontent.com/crill-dev/crill/main/include/crill/seqlock_object.h : the design to follow for the lock. Write our own small one; do not add the library.
- D313 in `DECISIONS_LOG.md`: how the circuit watch was proven not to change the sound.

## What to build

In the engine: `src/synth/v3/LiveTap.h` (and a `.cpp` if needed).

The record. Plain numbers only, so it can be copied word by word.

```cpp
struct LiveSlot { std::array<float, 12> value; float level, pan, pitch, amount; };

struct LiveLayer
{
    std::array<float, 26> sources;          // ModSources of the newest sounding voice; the layer-wide ones when none sounds
    std::array<LiveSlot, 6> slots;          // G1 G2 G3 P1 P2 P3: what each module was given in the block's last sub-block
    float pitchSemitones, loudness, pan;    // the voice's own offsets
    std::array<float, 2> lfoRateOctaves;
    std::array<float, 3> envelopeTimeOctaves;
    std::array<float, 3> envelopeLevel;
    std::array<std::int32_t, 3> envelopeStage;
    std::array<float, 2> lfoPhase, globalLfoPhase;
    float globalEnvelope;
    std::int32_t stepPosition;
    std::array<std::array<float, 12>, 6> inserts;   // each insert's values after the effect routes, last step of the block
    std::int32_t voices;
    float peakLeft, peakRight;
};

struct LiveFrame
{
    std::array<LiveLayer, 2> layers;
    std::array<std::array<float, 12>, 6> master;    // each master effect's values after the effect routes
    float peakLeft, peakRight;
};
```

The tap.

```cpp
class LiveTap
{
public:
    /** The screen: raise while a window is showing. */
    void setWanted(bool wanted) noexcept;
    /** The engine, once per block: is anyone looking? One relaxed load. */
    [[nodiscard]] bool wanted() const noexcept;
    /** The engine, at the end of a block, from the one thread that rendered the playing sound. Never waits, never allocates. */
    void publish(const LiveFrame& frame) noexcept;
    /** The screen: copies the newest record. False when nothing new was published since the last read, or after three tries. */
    [[nodiscard]] bool read(LiveFrame& into) noexcept;
};
```

- The lock is a sequence lock for one writer: a counter raised to odd before the store and to even after it; a reader copies, then checks the counter was even and did not move.
- The record is stored as relaxed atomic words, as crill does, so a reader copying during a store is defined behaviour.

Filling it.
- `EngineV3` holds a `LiveTap*` (null by default) and hands it only to the unit that is `current`; when the current unit changes, the tap goes with it at the block's start.
- A unit that has the tap and finds `wanted()` true at the start of its block fills a plain `LiveFrame` it owns while it renders: each layer its part, the inserts and the master slots theirs. At the end of `SoundUnit::render` it publishes once.
- The newest sounding voice is the active voice with the highest `order` (`Part.h` 188 to 194). Its slot values are the ones built for the block's last sub-block, after the matrix, `env2ToP1`, `velocityToP1` and Brightness (`Voice.cpp` 639 and 698 to 705), copied where they are built.
- With no voice sounding, the layer-wide sources are still filled and the slots hold their base values.
- With no tap, or `wanted()` false, not one of these lines runs beyond the null check and the one load.

In the plugin: `src/plugin/LiveState.h`, `LiveState.cpp`.

```cpp
class LiveState
{
public:
    explicit LiveState(coolsynth::synth::v3::EngineV3& engine);
    /** A window calls these as it shows and hides. Counted: the tap is wanted while the count is above zero. Message thread. */
    void windowShown() noexcept;
    void windowHidden() noexcept;
    /** The newest record, at most once per frame. False when there is none newer. Message thread. */
    [[nodiscard]] bool read(coolsynth::synth::v3::LiveFrame& into) noexcept;
};
```

- `SynthAudioProcessor` owns one and hands the tap to the engine.
- Nothing calls `windowShown` yet; the panel does in a later package.

## What must stay untouched

- The sound: not one sample may change.
- `CircuitWatch`: left as it is. The 808 uses it.
- The panel and the models.

## Checks

In the engine's own tests (`CoolSynthEngineTests`):
- The output of a sound with moving modulation is bit for bit the same with no tap, with a tap not wanted, and with a tap wanted.
- A record read after a block holds that block's values: a routing from a macro at a known value to a filter's cutoff gives the cutoff the module was given; envelope stage and level follow a held and released key; `voices` counts them.
- A stress test: one thread publishing records whose every number is the same rising count, another reading as fast as it can for a second; no record read ever holds two different numbers.
- With `wanted` false, a counter in the test build shows that `publish` was not called.

In CoolSynth's tests:
- The determinism tests still pass (`COOLSYNTH_TEST_ONLY=Determinism`).
- `LiveState` raises and lowers `wanted` with the count, and `read` gives false twice in a row without a new block.

A measurement, reported, not asserted: the time `publish` takes, over a million calls. The aim is under 2 µs.

## Done when

- Engine tests and the touched CoolSynth tests pass.
- The engine change is committed and pushed in the submodule, the pointer committed here, and `docs/architecture.md` has a short paragraph on the tap under "Modulation".
- The report says that CoolSynth 303 and 808 build against the same engine and need a rebuild, without touching them.

## Questions this package hands back, not answers

- Whether per-layer sound for the scopes of recorded, granular and physical sources should come through the same tap or a ring of its own. Not built here.
- Anything in the engine that makes "one writer per block" untrue.
