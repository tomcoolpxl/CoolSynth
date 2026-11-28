# WP03: the models

Built and checked (commit 3b9ed89, the heights corrected after it). Changes nothing a player sees.

What was built beyond these words, and why.
- `src/plugin/ParameterUndoHistory.h` can open its newest step again (`reopenNewest`, `revision`): nudges could not share a step without it. Only nudges on the same setting join.
- The processor gained `getModRoutings`, `getViewState`, `rememberViewState`, `structureChanged` and `setAsJoinedStep`.
- The structure epoch rises with every rise of `InterfaceModel::revision()`, as written below, and that includes moving through lists and the MiniLab's steps. It means "look again", not "build again": see WP04.
- A generator's pitch and an envelope's times have no single parameter, so `movers()` cannot find rows on them by parameter.
- `ModRoutings` has no call that gives a row's amount parameter; the panel finds it by its id to open a drag.

## What it is for

What the new panel asks, answered without a window: has anything changed, what does this control show, what are the routings, what moves this setting.
All of it lives beside `InterfaceModel` in the processor, on the message thread, so the MiniLab and the MCP keep working with no window open.

## Read first

- `docs/design/INTERFACE_ARCHITECTURE.md`: "The parts", "Threads and the three flows".
- `src/plugin/SynthAudioProcessor.h` and `.cpp`: the listener on every parameter (202, 1753 to 1760), the gesture undo (1770 to 1791), `performUndoableEdit` (1830 to 1846), `getInterfaceModel` (1264 to 1269).
- `src/parameters/v3/PartParameters.cpp`: the matrix and effect-route groups (144 to 183), the names of sources and destinations (326 to 366), how complete rows reach the engine (778 to 799).
- `src/parameters/v3/SlotParameters.h` 62 to 89 and `.cpp` 207 to 260: a slot's values named by its type.
- `src/interface/InterfaceModel.h`, and in the `.cpp`: `slotsOf` (511), `setNormalised` (831), `chooseType` (1404).
- In the engine: `ModMatrix.h` 116 to 121 (a row counts once it has a source, a destination and an amount), `Modulation.h` 242 and `EffectRoutes.h` 101 (targets that are silently ignored).

## What to build

Two epochs, in `SynthAudioProcessor`.

```cpp
/** Rises whenever any parameter's value changes, from any thread. The panel compares it per frame. */
[[nodiscard]] std::uint32_t parameterEpoch() const noexcept;
/** Rises when what is on screen has to be built again: a slot's type changed, a sound loaded, a layer copied or emptied. */
[[nodiscard]] std::uint32_t structureEpoch() const noexcept;
```

- The existing listener adds one to an atomic, relaxed, and does nothing else new. It runs on any thread: no lock, no allocation, no message.
- The structure epoch rises where `parameterNamesChanged` is set today and wherever `InterfaceModel::revision()` rises.

A binding, `src/interface/Binding.h`.

```cpp
/** What one control shows of one parameter. Read by polling on a frame, never by listening. */
struct Binding
{
    juce::RangedAudioParameter* parameter = nullptr;
    float shown = -1.0f;      // the normalised value last read
    juce::String text;        // its value as text, made again only when `shown` changes
    /** Reads the parameter. True when the value differs from `shown`; `shown` and `text` are then updated. */
    bool refresh();
};
```

Gestures, in `InterfaceModel` or beside it.

```cpp
/** A drag: begin once, set as often as needed, end once. One undo step. */
void beginDrag(juce::RangedAudioParameter&);
void dragTo(juce::RangedAudioParameter&, float normalised);
void endDrag(juce::RangedAudioParameter&);
/** One step from a wheel or a key: steps within 300 ms of each other share one undo step. */
void nudge(juce::RangedAudioParameter&, float byNormalised);
/** Back to the parameter's default, one undo step. */
void resetToDefault(juce::RangedAudioParameter&);
```

- `setNormalised` (831) stays for controllers and the MiniLab.

A slot's type, set from outside: a public form of `chooseType`.

```cpp
/** Sets the type of a slot and its values to that type's defaults, as one undo step. */
void setSlotType(int layer, int section, int slot, int typeIndex);
```

The routings, `src/interface/ModRoutings.h`, `.cpp`.

```cpp
struct RoutingRow
{
    enum class Kind { matrix, effectRoute, builtIn };
    Kind kind;
    int layer;              // 0 or 1
    int index;              // the row's number among its kind; -1 for built-in
    int source, via;        // indices into sourceNames(); via 0 is none
    float amount;           // -1 to 1
    int curve;
    juce::String targetId;  // the parameter the row moves, or empty when it moves pitch, loudness or pan as a whole
    juce::String targetName;// "A · G1 VA · Detune", from the slot's current type
    bool stale;             // the slot no longer has that setting, or it cannot be moved
};

class ModRoutings
{
public:
    explicit ModRoutings(SynthAudioProcessor&);
    [[nodiscard]] const std::vector<RoutingRow>& rows();                                   // rebuilt when an epoch moved
    [[nodiscard]] std::vector<RoutingRow> movers(const juce::String& parameterId);        // what moves this setting
    [[nodiscard]] bool canBeMoved(const juce::String& parameterId) const;
    [[nodiscard]] int freeRows(int layer, RoutingRow::Kind) const;
    /** Each is one undo step. `add` returns the new row's index, or -1 when the layer has none free. */
    int add(int layer, int source, const juce::String& parameterId, float amount);
    void setAmount(const RoutingRow&, float amount);          // inside a drag: see beginDrag
    void setSource(const RoutingRow&, int source);
    void setVia(const RoutingRow&, int via);
    void setCurve(const RoutingRow&, int curve);
    void remove(const RoutingRow&);
    [[nodiscard]] juce::StringArray sourceNames() const;
};
```

- A target on an insert or a master effect becomes an effect route; any other target a matrix row.
- `add` writes the first free row's five parameters inside `performUndoableEdit`, so the audio sees the row whole. `remove` clears all five.
- The built-in rows are the connections the engine always makes: envelope 1 to loudness, envelope 2 to P1's cutoff, velocity to both, the wheel to LFO 1's depth, bend to pitch. They carry their amount where a parameter holds one (`env2ToP1`, `velocityToP1`, the envelope's velocity). They cannot be removed or pointed elsewhere.
- A row whose target the engine would ignore is kept and marked `stale`, never hidden or deleted.

The view's state, `src/interface/ViewState.h`.

```cpp
struct ViewState
{
    bool lidOpen = false;
    int tab = 0;                              // 0 layer A, 1 layer B, 2 Matrix
    bool effectsFolded = false, modulatorRowFolded = false, keysFolded = false;
    std::set<juce::String> compactCards;      // by slot code: "A.G1", "B.P2", "M.F1"
    juce::String selectedModulator { "env1" };
    bool matrixAsGrid = false;
    /** The board's height in design pixels for this state. The numbers come from the mock-up. */
    [[nodiscard]] int designHeight() const;
};
```

- Folded rows and compact cards are stored per computer, in the same properties file as the other options; the lid and the tab are not stored.
- `designHeight` takes its numbers from the approved whole-window drawing, `docs/design/mockups/coolsynth-etched-window.html`: the frame's height in each state, written down as constants with a comment naming the state.
  - This line first named the two-faces mock-up, and the package was built from it; the lead session measured the etched drawing afterwards and replaced the numbers (610 closed, 1068 open, 715 compact and folded, 1025 and 971 for the Matrix).
  - Those were measured on a scaled screen and came out short. WP04's check measured again with one CSS pixel on one device pixel: 614.34 closed, 1074.64 open, 717.39 compact and folded, 1028.34 and 973.84 for the Matrix; `designHeight()` rounds the sum.

## What must stay untouched

- `src/plugin/PanelEditor.*`: the running panel does not use any of this yet.
- The parameter layout: no parameter is added, removed or renamed here.

## Checks

A new test group "Routings".
- A bank sound's routings come out as rows with named targets: Supersaw gives "A · P2 Ladder · Cutoff" from Warmth at -0.35, and its three effect routes.
- The built-in rows are there, in order, with `kind` `builtIn`.
- `add` then `undo` leaves every parameter as it was; `add` on a layer with 24 rows used returns -1.
- A slot whose type changes turns the rows that pointed at its settings `stale` when the new type has no such setting.
- `movers` of a filter's cutoff lists the macro and envelope 2's built-in row.

A new test group "Epochs and bindings".
- A parameter set from another thread raises the parameter epoch; nothing else does.
- A slot's type change and a sound load raise the structure epoch.
- A drag of a hundred values is one undo step; ten nudges within 300 ms are one; two nudges a second apart are two.
- `Binding::refresh` is true once after a change and false after that.

The existing "InterfaceModel", "Controller" and "MCP server" groups still pass.

## Done when

- The build and the touched tests pass.
- `README.md` and the panel are unchanged.

## Questions this package hands back, not answers

- Whether a routing's amount shown to the player is the engine's number (-1 to 1) or a percentage.
- What `targetName` should read for pitch, loudness and pan of a whole layer.
- Anything in the built-in connections that has no parameter to show as an amount.
