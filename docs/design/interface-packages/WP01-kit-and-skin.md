# WP01: the kit and the skin

Can start now. Changes nothing a player sees.

## What it is for

Everything later packages draw with: the fonts, the two caches, the skin with its two palettes, and one drawing function per primitive of the etched panel.
At its end a test writes pictures of every primitive in both themes, to lay beside the approved mock-ups.

## Read first

- `docs/design/INTERFACE_ARCHITECTURE.md`: "Drawing", "The skin", "Taken from CoolSynth 303 and 808".
- `docs/design/mockups/coolsynth-styles.html`: the rules under `.sk-etched`, and the functions `knob`, `disp`, `bar`, `chip` and `slice` in its script. These are the measure.
- `docs/design/mockups/coolsynth-etched-arcs.html`: the strings `DARK` and `SILVER` (the colours as picked) and the branch for `f3` in `apply` (the value band).
- In `E:\github\CoolSynth303`: `src/ui/Theme.h`, `src/ui/Theme.cpp` (fonts 13 to 56, `drawKept` 98 to 129, `strengthen` 516 to 548), `src/ui/Text.h`, `tests/EditorTests.cpp` (36 to 63, 187 to 219).
- In `E:\github\CoolSynth808`: `src/ui/Hardware.cpp` (solid shadows 27 to 51, `drawHardwareKnob` 193 to 226).
- Read those two repositories only. Change nothing in them.

## What to build

New folder `src/ui/kit/`, namespace `coolsynth::kit`.

`Fonts.h`, `Fonts.cpp`.
- The seven font files copied byte for byte from `E:\github\CoolSynth303\resources\fonts` into `resources/fonts`, embedded with `juce_add_binary_data`.
- One function, sizes in design pixels of height:

```cpp
enum class Face { label, labelBold, title, body, stencil, mono, monoBold };   // the 303's seven, each with a file of its own
[[nodiscard]] juce::Font fontOf(Face face, float heightInDesignPixels);
```

- Fonts are made once and kept in a map that is deleted at shutdown (`juce::DeletedAtShutdown`), as the 303 does. Plain statics hung the 808 on quitting (D306).
- Which file each face uses is the 303's choice; copy its table.
- The 303's licence texts for the fonts are copied beside them.
- No lettering uses the system's own font. The tags' letters, which the mock-up draws in the system font, use `labelBold` (the user's pick, so Windows and the Mac look the same).

`Text.h`.
- The 303's `ui/Text.h` with the namespace changed: `shapedText` and `shapedWidth`, keeping each string's glyphs.
- Its test with it: shaped text measures the same as JUCE's own.

`KeptImages.h`, `KeptImages.cpp`.
- The 303's `drawKept` idea as a small class owned by whoever uses it, not a global:

```cpp
class KeptImages
{
public:
    /** Draws `paint` into an image the first time a key is asked for at this size and scale, and the kept image after that. */
    void draw(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key, float pixelScale,
              const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& paint);
    void clear();
};
```

`Skin.h`, `Skin.cpp`.
- One object per window. No global colours anywhere in the kit.

```cpp
struct Palette
{
    juce::Colour desk, panel, panelEdge, plate, plateEdge, line;            // the board and its plates
    juce::Colour ink, dim, number;                                            // lettering, small lettering, the amber numbers
    juce::Colour screen, barGround, barFill;                                  // the little screens, a bar's ground and fill
    juce::Colour knobLit, knobMid, knobDark, knobEdge, pointer, tick, paleLine, trace;
    juce::Colour lampOn, onTag;                                               // the red lamp, lettering on a coloured tag
    juce::Colour source, filter, effect;                                      // warm: the sound's path. effect is #d8553a in both
    juce::Colour valueBand;                                                   // a card knob's value band
    std::array<juce::Colour, 3> macro;                                        // cool: what moves. Macros 1 to 3 as picked
    juce::Colour envelope, lfo;
    float brush;                                                              // the panel's fine vertical grain, as an alpha
    bool light;
};

struct Skin
{
    Palette colours;
    bool valueMarks = true;   // the switch in Prefs
    int revision = 0;         // raised on every change; kept images are made again when it moves
};

[[nodiscard]] Palette graphite();
[[nodiscard]] Palette silver();
```

- The values of `graphite()` come from `.sk-etched` in `coolsynth-styles.html` with the string `DARK` of `coolsynth-etched-arcs.html` laid over it; those of `silver()` from the string `SILVER`.
- Copy the hex values exactly. The value band is the source orange in both (`--gen`, #e8742a).
- Colours for macros 3 to 8 and the sources beyond the envelope and the LFO are not picked yet: leave them out and list them as a question. The third macro colour in the struct is a stand-in.
- A card's little screen is 68 wide and 70 high in the window (the user narrowed it from the slice's 96 so four cards fit in 1280); a card is 292 wide.
- A colour the user picked is never changed by code. The 303's contrast code comes along only as a measure (the ratio of two colours); nothing calls it to alter a palette (the user's pick: silver's numbers stay #9a4a06 at 4.37:1, over being darkened to reach 4.5:1).
- An off lamp is `lampOff`: #5a2a20 on graphite, #8b6f66 on silver, the lit lamp's size, no halo (`--lensoff` in `coolsynth-etched-window.html`).

`Draw.h`, `Draw.cpp`: one function per primitive. Each takes the skin by const reference and draws nothing it was not asked for.

```cpp
struct KnobLook { float size; float value; juce::Colour band; bool macro; };            // size 58 on the Play strip, 44 on a card
struct Ring { juce::Colour colour; float from; float to; };                             // one modulation ring, in 0 to 1

void drawPanel(juce::Graphics&, const Skin&, juce::Rectangle<float>);                   // the grained board
void drawTraces(juce::Graphics&, const Skin&, const juce::Path& lines);                 // the etched lines with their pads
void drawPlate(juce::Graphics&, const Skin&, juce::Rectangle<float>, bool withTitleLine);
void drawTag(juce::Graphics&, const Skin&, juce::Rectangle<float>, const juce::String& code, juce::Colour);
void drawLamp(juce::Graphics&, const Skin&, juce::Point<float> centre, bool on);
void drawScreen(juce::Graphics&, const Skin&, juce::Rectangle<float>);                  // a little screen's dark glass
void drawKnobStill(juce::Graphics&, const Skin&, juce::Point<float> centre, const KnobLook&);   // ticks, pale line, shadow, body
void drawKnobMoving(juce::Graphics&, const Skin&, juce::Point<float> centre, const KnobLook&,
                    juce::Span<const Ring> rings, std::optional<float> liveValue);                 // band, rings, pointer, dot
void drawBar(juce::Graphics&, const Skin&, juce::Rectangle<float>, float value, std::optional<Ring> ring);
void drawChip(juce::Graphics&, const Skin&, juce::Rectangle<float>, juce::Colour, bool inUse);
```

The knob, exactly as the mock-up's script draws it. `c` is the centre, `r` the body's radius: half the size less 11.
- The sweep runs from 135 degrees left of the top to 135 degrees right of it.
- Eleven tick marks, at every tenth, from `r + 2.5` to `r + 5.5`, 1.2 wide.
- The pale line all the way round at radius `r + 2.7`, 1 wide, at 55 % of its colour.
- The shadow: a disc of radius `r + 0.5`, 2 lower, black at 55 %. A solid shape, not `juce::DropShadow`.
- The body: a disc of radius `r` with a radial gradient centred at 40 % across and 30 % down, `knobLit` to `knobMid` at six tenths to `knobDark`; its edge 1.5 wide.
- The value band: from the start of the sweep to the value at radius `r + 2.7`, 3.4 wide, butt ends, drawn under the tick marks. Not drawn when the value is under one hundredth, or when `valueMarks` is off; the pale line goes with it.
- A ring: at radius `r + 7.5`, and 3 more for each further ring, 2.6 wide, round ends.
- The pointer: from `0.35 r` to `r - 2`, 2 wide, round ends.
- The live dot: radius 2.2 at radius `r + 7.5`.
- `drawKnobStill` draws ticks, pale line, shadow and body. `drawKnobMoving` draws band, rings, pointer and dot. The band lies under the ticks in the mock-up; since the ticks are in the still part, `drawKnobMoving` draws the band and then the ticks it covers again.

A card's bar, a tag, a chip, the lamp and the little screen follow the `.sk-etched` rules for `.bar`, `.tag`, `.chip`, `.lamp` and `.disp` in the same way: read the sizes off the style sheet.

Shadows are the "Crisp" ones of `coolsynth-etched-window.html` (the rules under `#skin.sh-crisp` and `#skin.sh-crisp.lt`), all solid shapes with no blur. Add three functions and use them from `drawPlate`, `drawScreen` and wherever something floats:

```cpp
void drawPlateShadow(juce::Graphics&, const Skin&, juce::Rectangle<float> plate, float cornerRadius);    // under a plate: 2 down, then 4 down, fainter
void drawSetInEdge(juce::Graphics&, const Skin&, juce::Rectangle<float> glass, float cornerRadius);      // a display: hard dark edge 2 deep at the top, a light line under it
void drawFloatShadow(juce::Graphics&, const Skin&, juce::Rectangle<float> plate, float cornerRadius);    // an unfolded card, a knob's box: 5 down, then 11 down
void drawFloatingBox(juce::Graphics&, const Skin&, juce::Rectangle<float> plate); // D421: a dialog or small box, its edge in --edge2 and a hairline of light inside its top
```

- Graphite: a plate's top edge is white at 7 %, its shadows black at 55 % and 22 %; a floating plate's are black at 45 % and 20 %; the light line under a display is white at 13 %.
- Silver: the top edge is white at 85 %, the shadows black at 24 % and 10 %; floating, 26 % and 11 %; the light line white at 75 %.
- Put these numbers in the `Palette` as fields; do not write them into the drawing code.

## What must stay untouched

- `src/plugin/PanelEditor.*`, `src/interface/*`: this package draws nothing in the running panel.
- The 303 and 808 repositories.

## Checks

A new test group "Interface kit" in the test program ("Kit" alone also selects other tests).
- Every palette colour equals its picked hex; the contrast of each lettering colour on its ground is printed, not asserted.
- Shaped text measures as JUCE's own.
- `KeptImages` calls its paint once for two draws with the same key and scale, and again after `clear`.
- A picture test writes `kit-graphite.png` and `kit-silver.png` beside the test program at twice the size: the three macro knobs at 42 %, 20 % and 0 %, an open card with four knobs (one with a ring and a live dot), a compact card with four bars (one with a ring), three chips (two in use, one not), exactly the slice of `coolsynth-styles.html`.
- Read both pictures and compare them with `coolsynth-etched-arcs.html`, the row marked as the user's pick, dark and silver. Say in the report where they differ.
- A cost test in the manner of the 303's (`tests/EditorTests.cpp` 187 to 219), with the software renderer at 175 %:
  - `drawKnobMoving` for one knob with two rings: under 0.3 ms (measured 0.13);
  - a frame as the panel will draw it, the slice's still parts from a kept image and its moving parts over it: under 5 ms (measured 3.74);
  - the slice painted afresh, still and moving: measured and printed, no limit (measured 20.6 ms, of which the board's grain 5.9 and about 60 words 8).
  - The first version of this package asked for the fresh paint under 10 ms. That was wrong: a fresh paint happens once per change of size, theme or layout, and its cost is mostly JUCE shaping each word for the first time.

## Done when

- The build and the "Interface kit" tests pass.
- The two pictures match the mock-up to the eye, and every difference is listed.
- Nothing in the running panel changed: the "PanelSnapshot" test's pictures are as before.

## Questions this package hands back, not answers

- Colours for macros 3 to 8 and the sources beyond the envelope and the LFO.
- The lettering's weight on silver, which the user finds thinner than on dark (TODO 42). Answered after package 12: its dark lettering is drawn a grade heavier, 0.026 em, in `src/ui/kit/Text.h`.
- Anything the style sheet leaves unclear.
