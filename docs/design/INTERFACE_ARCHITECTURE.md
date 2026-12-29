# The interface: architecture

The screen is a web page in JUCE's web view; how the page, the link and the editor work is in [screen.md](screen.md).
This page holds what lies under the screen: the rules it keeps, the parts between it and the sound, and how changes travel.
The code map, [architecture/code-map.svg](../architecture/code-map.svg), shows where these parts sit in the program.

## The rules

- The audio never waits for the screen, and does no work for the screen while no window is showing.
- The screen redraws only what changed; a silent, untouched CoolSynth sends the page nothing.
- Several CoolSynth windows can be open in one project, and the MiniLab and the MCP server work with none open.

## The parts

From the sound upward. Each part knows only the ones under it.

The live tap, in the engine (`external/coolsynth-engine/src/synth/v3/LiveTap.h`).
- One record of what the engine just did, written once per block by the thread that rendered the playing sound.
- What it carries is listed in [architecture.md](../architecture.md#modulation), under the live tap.

The live state, in the processor (`src/plugin/LiveState.h`).
- Owns the tap, counts the windows showing, hands the newest record to the editor.

The models, on the message thread, owned by the processor so they outlive every window.
- `InterfaceModel`: the sounds, the slots and their cards, the layers, the keyboard line, the MiniLab's screen.
- `ModRoutings`: the routings as rows, with named targets and what moves a setting.
- `ViewState`: what is open and folded, and the selected modulator.
- The rules the page shows, one home each in `src/interface/` (cards, the chain, menus, pictures, keys, Preferences).

The editor (`src/screen/`): the web view, the link bridge and the page; see [screen.md](screen.md).

## Threads and flows

Three kinds of thread matter: the audio thread, the engine's helper threads, and the message thread (the editor, the link, the models).

The screen changes a setting.
- A drag on the page is one gesture through the link: begun at the first touch, ended at the release, one undo step and the host's gesture with it.
- A routing is added, changed or removed inside the processor's `performUndoableEdit`, so the audio sees the row whole.

The screen learns that a setting changed, whoever changed it (the mouse, the host, a controller, a sound loading).
- The processor listens to every parameter; that listener, on any thread, only adds one to an atomic counter, the parameter epoch.
- A second counter, the structure epoch, moves when a slot's type changes, a sound loads or the model's revision moves.
- The editor's tick compares both with what it saw and sends the page only what differs.

The screen learns what the engine is doing.
- Only through the live tap, taken at most once per tick. No other value crosses from the audio side for drawing.

## The live tap

How it is written.
- Only the playing sound's unit writes; a sound fading out after a sound change does not.
- A unit is rendered by exactly one thread per block, the audio thread or a helper, its two layers one after the other.
- So there is one writer per block, which is what a sequence lock needs: the writer raises a counter to odd, stores the numbers, raises it to even.
- The numbers are stored as relaxed atomics, word by word, so a reader copying at the same moment is defined behaviour (the design of crill's `seqlock_object`).
- The writer never waits and never allocates.

How it is read.
- The reader copies, then checks the counter did not move and was even; otherwise it tries again, three times at most, and keeps the previous record.

When it costs nothing.
- The tap has a "wanted" flag, raised while at least one window is showing. The engine tests it once per block; when it is down, nothing is filled or stored.
- A test holds the output bit for bit the same with the tap on and off.

## The tick

- Each editor runs a 60 Hz timer while its window shows, and 4 Hz while it is hidden, with no live records then.
- A window hidden, minimised or moved to another window lowers the "wanted" flag at once.

## The budget

- The tap: nothing while no window is open. While one is, 21.7 µs per block measured (D423, "V3 live tap cost", the median of five runs of the optimised Debug build): every slot of both layers and the master filled, 8 voices, 48 kHz and 128 samples, 0.81 % of a core.
  - Of that about 19 µs is taking the traces, and 2 to 3 µs the rest of the record.

## Sources

- A sequence lock for one writer: https://raw.githubusercontent.com/crill-dev/crill/main/include/crill/seqlock_object.h
- Which thread parameter listeners run on: https://forum.juce.com/t/from-which-threads-is-apvts-listener-called-now/38326
