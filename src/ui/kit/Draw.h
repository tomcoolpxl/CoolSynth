#pragma once

#include "ui/kit/Skin.h"

#include <optional>
#include <vector>

/*
    One drawing function per primitive of the etched panel (D375, WP01), exactly as docs/design/mockups/
    coolsynth-styles.html draws look 5, with the value band of coolsynth-etched-arcs.html (row f3, the user's pick)
    and the "Crisp" shadows of coolsynth-etched-window.html. Each draws nothing it was not asked for: lettering beside
    a knob or on a bar, and what a little screen or a chip shows, are the caller's.
*/
namespace coolsynth::kit
{
    /** size 58 on the Play strip, 44 on a card, 18 on a very narrow effect card (its own small measures, one ring at
        10.5 with the arc and dot on it, D422, D444; WP06 effects row). bandFrom: where the value band starts; a setting with a middle
        (Brightness, Space, a pan) starts it there, 0.5 (the window drawing's data-bi, WP04). */
    struct KnobLook { float size; float value; juce::Colour band; bool macro; float bandFrom = 0.0f;
                      float dial = 0.0f;    // WP36: the dial's outer diameter, 0 for its size's (knobGeometry)
                      bool raised = false; }; // 0.13.0 (D560): Always's and the Pinned strip's knob, the designer's raised cap
    /** One modulation's range on a knob, in 0 to 1 of its travel (WP36: a span on its one ring); its source, and whether
        it moves the setting now (not bypassed, not at 0 %). */
    struct Ring { juce::Colour colour; float from; float to; int source = 0; bool active = true; };

    /** WP36's knob (the layout draft's): one ring round a cap. `outer` the ring's outer radius, `cap` the cap's (the
        value arc runs from the cap's edge to `outer`), `middle` the ring's middle line, the pointer from `pointerFrom` to
        `pointerTo` (round ends past them) and `pointerWidth` wide, the rest dot's and the live dot's radius, the pin
        number's circle. The draft's 38.72 ring on a 44 knob: cap 27.85, arc 5.44, pointer 2.42; everything in
        proportion at another diameter (the Pinned strip's 48, the small knob's 16.2). */
    struct KnobGeometry { float outer, cap, middle, width, pointerFrom, pointerTo, pointerWidth, dot, liveDot, pin; };
    [[nodiscard]] KnobGeometry knobGeometry(const KnobLook&);
    /** What a knob shows besides its value (WP36, D535: one ring): ranges on its ring (`spans`: inset on the empty track,
        1 px of track each side; a 1.8 line in the track's colour over the value arc), its whole ring cut into segments
        (`dashed`: it can take what is held; a span shown stays whole),
        the rest dot under its ring (modulated), the live dot (the value in use), the pin number on its cap (lit: the
        pointer on it or its strip knob). `ground`: the plate under it, for the dashed track's gaps. */
    struct KnobMarks
    {
        std::vector<Ring> spans;
        bool dashed = false;
        std::optional<juce::Colour> restDot;
        bool restRim = false;
        std::optional<float> live;
        int pin = 0;
        bool pinLit = false;
        juce::Colour ground;
    };
    /** The cap's pictures made so far (WP36: one per diameter, look and screen scale, kept), for the tests. */
    [[nodiscard]] int knobPicturesMade();
    /** Whether the cap's shadow is drawn again over the value arc (WP36's "say which"): the moving part draws the kept
        shadow picture clipped to the arc. Off by default (it cost about 12 % of the whole board); the tests time it both ways. */
    void setKnobShadowOverArc(bool);
    [[nodiscard]] bool knobShadowOverArc();

    void drawPanel(juce::Graphics&, const Skin&, juce::Rectangle<float>);                   // the grained board
    /** The outside designer's grain (0.13.0, D560): patternLight.png on Ice, patternDark.png on Fresh, tiled at its own
        size over the ground already filled there, held to `area` rounded by `corner`, at the look's patternOpacity (the
        lanes and the Pinned strip, as the designer's looks lay it). Its tiles start at `origin`, the board's top left in
        the caller's pixels, so a lane drawn by two sections shows no seam. Drawn into a section's kept image, so a frame
        never draws it. */
    void drawGrain(juce::Graphics&, const Skin&, juce::Rectangle<float> area, float corner, juce::Point<float> origin);
    /** The title (0.25.0, D606): the designer's own picture of the word (resources/look/title.png, his 1440 by 1080
        picture cropped to the word with 8 of margin), filling `area` (its own aspect), the same in both looks. Made down
        to the screen's pixels with an area average, once per size and scale, kept in JUCE's image cache, and drawn
        pixel for pixel: clean from 100 to 400 %. */
    void drawTitle(juce::Graphics&, juce::Rectangle<float> area);
    /** A name tag's shadow (0.13.0, the designer's stripShadow, 3px 0 5.5px -3px rgba(13,17,20,.76) on a tag turned
        half round): `shape` 3 smaller, 3 to the left, blurred, in the desk's colour at tagShadow; it shows left of the
        tag only. Nothing on a look with no tagShadow. Drawn into kept images. */
    void drawTagShadow(juce::Graphics&, const Skin&, const juce::Path& shape);
    /** juce::DropShadow(colour, radius, {}).drawForPath(g, path), the same pixels, with its blurred picture kept (D577):
        made as JUCE makes it, in the renderer's own kind of image, once per path, radius and clip, and drawn as JUCE
        draws it. The lane label's lit paint and the On/Off switch blurred a new picture on every paint. */
    void drawPathShadow(juce::Graphics&, juce::Colour colour, int radius, const juce::Path& path);
    /** Tests: the path shadows' pictures blurred so far. */
    int pathShadowsMade();
    /** A lane's ground: filled in `colour`, the grain over it. */
    void drawLaneGround(juce::Graphics&, const Skin&, juce::Rectangle<float> area, float corner, juce::Colour colour, juce::Point<float> origin);
    void drawTraces(juce::Graphics&, const Skin&, const juce::Path& lines);                 // the etched lines with their pads
    /** A card's plate; with `strip`, the macro strip's (8 round, the strip's ground). `ground`: its fill where it is not
        the card's (0.13.2: the combine block's). */
    void drawPlate(juce::Graphics&, const Skin&, juce::Rectangle<float>, bool withTitleLine, bool strip = false,
                   std::optional<juce::Colour> ground = {}, std::optional<float> corner = {});
    /** `ink`: the lettering's colour where it is not --ontag (a tag in --text is lettered in --bg). */
    void drawTag(juce::Graphics&, const Skin&, juce::Rectangle<float>, const juce::String& code, juce::Colour,
                 std::optional<juce::Colour> ink = {});
    void drawLamp(juce::Graphics&, const Skin&, juce::Point<float> centre, bool on);
    /** WP36's on/off dot (a card's switch, Arp's): 12 across with a 1.5 ring; Ice's ring in ink, filled in `colour`
        when on and in the card's colour when off, lit at its top left and shaded at its lower right (a kept picture per
        colour, state and scale); Fresh's flat, its ring in `colour` (the off ink when off), filled when on. */
    void drawPowerDot(juce::Graphics&, const Skin&, juce::Point<float> centre, bool on, juce::Colour colour,
                      std::optional<juce::Colour> ring = {}); // ring: on a dark ground in a pale look, its ink
    /** WP29: a top bar button, on the dark band in both looks. */
    void drawTopCap(juce::Graphics&, const Skin&, juce::Rectangle<float>);
    /** A card's little screen (WP36, the layout draft's): its glass a 135 degree gradient, a 1 px edge in a gradient of
        its own, 6 round; an off card's at 0.4 (WP29). screenCorner: where a picture on it is clipped. */
    void drawScreen(juce::Graphics&, const Skin&, juce::Rectangle<float>, float opacity = 1.0f);
    inline constexpr float screenCorner = 6.0f;
    /** WP36: the track (270 degrees, flat ends), the cap's shadow and the cap, from kept pictures (made once per
        diameter, look and screen scale; no blur here). Drawn into its section's kept image. */
    void drawKnobStill(juce::Graphics&, const Skin&, juce::Point<float> centre, const KnobLook&);
    /** WP36: the value arc (from the middle on a knob with one), the shadow again over it, the spans, the dashed empty
        track, the rest dot, the live dot, the pointer and the pin number. */
    void drawKnobMoving(juce::Graphics&, const Skin&, juce::Point<float> centre, const KnobLook&, const KnobMarks& = {});
    /** A mark on a knob's ring at `at` of its turn, just outside it (coolsynth-etched-additions.html section 2,
        Volume's 0 dB at four fifths): a line from 0.5 to 4 past the ring, 2 wide, round, in the lettering's ink. */
    void drawKnobMark(juce::Graphics&, const Skin&, juce::Point<float> centre, const KnobLook&, float at);
    /** 0.10.0's fader (WP29, the drawing's topStrip faders): its still part, the track 4 wide and 2 round in the
        track's colour over `track` (its middle line the fader's x), and a mark at `mark` of its travel when 0 or more
        (Volume's 0 dB: 5 by 1.5 in ink, 9 left of the middle). */
    void drawFaderStill(juce::Graphics&, const Skin&, juce::Rectangle<float> track, float mark = -1.0f);
    /** Its moving part: the fill from the bottom to `value` in ink at 55 %, and the thumb, 20 by 10 and 3 round, on
        `value` (0.22.0: Fresh pale, Ice paler, each with a 1 px edge since 0.25.0). */
    void drawFaderMoving(juce::Graphics&, const Skin&, juce::Rectangle<float> track, float value);
    /** Where the thumb lies for `value`. */
    [[nodiscard]] juce::Rectangle<float> faderThumb(juce::Rectangle<float> track, float value);
    /** `fill`:the fill's colour where it is not --barfill (a compact card's bar, D414). */
    void drawBar(juce::Graphics&, const Skin&, juce::Rectangle<float>, float value, std::optional<Ring> ring,
                 std::optional<juce::Colour> fill = {});
    void drawChip(juce::Graphics&, const Skin&, juce::Rectangle<float>, juce::Colour, bool inUse);
    /** A chip's copy under the pointer while it is dragged (WP09): its edge in the source's colour, floating. */
    void drawChipCopy(juce::Graphics&, const Skin&, juce::Rectangle<float>, juce::Colour);

    void drawPlateShadow(juce::Graphics&, const Skin&, juce::Rectangle<float> plate, float cornerRadius);    // under a plate: 2 down, then 4 down, fainter
    void drawSetInEdge(juce::Graphics&, const Skin&, juce::Rectangle<float> glass, float cornerRadius);      // a display: hard dark edge 2 deep at the top, a light line under it
    void drawFloatShadow(juce::Graphics&, const Skin&, juce::Rectangle<float> plate, float cornerRadius);    // the drag's ghost, a dialog: 5 down, then 11 down
    /** A raised box's soft shadow (0.11.0 repair, q12's floatShadow): CSS 0 8px 24px in floatShadow, drawn outside the
        box only. Where it reaches: 16 above `plate`, 24 to each side, 32 below as CSS cuts it; the area given is the box
        8 down and 40 round, where the blur's last traces end. */
    [[nodiscard]] juce::Rectangle<float> softShadowArea(juce::Rectangle<float> plate);
    /** It drawn round `plate` from a picture made once per size, corner, look and screen scale and kept (JUCE's image
        cache; `keep`, when given, holds it as long as its owner wants it): a frame only copies pixels, never blurs. */
    void drawSoftShadow(juce::Graphics&, const Skin&, juce::Rectangle<float> plate, float cornerRadius, juce::Image* keep = nullptr);
    /** Which shadow a floating box draws: the two bands (the dialogs, as 0.10.x), the soft one (a box whose component
        has room round it: the menus), or none (a box whose soft shadow a FloatShadow behind it draws). */
    enum class BoxShadow { bands, soft, none };
    /** A dialog or a small box over the panel (Preferences, the controller card, a menu, a knob's box): the plate, 6
        round, floating with the float shadow, its 1 px edge in boxEdge and a hairline of light (capLit) just inside its
        top, as the buttons have (D421: way C of coolsynth-etched-questions-5.html). Noted as a "plate". `ground`: its
        fill where it is not --card (the sound browser's, --bg: coolsynth-etched-questions-8.html ?q=1 way B). */
    void drawFloatingBox(juce::Graphics&, const Skin&, juce::Rectangle<float> plate, std::optional<juce::Colour> ground = {},
                         BoxShadow shadow = BoxShadow::bands, float corner = 6.0f);
    /** 0.17.0 (WP41): a dialog's plate, the designer's plates' 10 corners (Preferences, Save sound, the browser, the
        controller card). */
    inline constexpr float dialogCorner = 10.0f;
    /** 0.17.0 (WP41): a menu's plate in his look (kit.css cs-menu): 6 round, the float ground, one 1 px edge in boxEdge
        inside it, the soft shadow. */
    void drawMenuPlate(juce::Graphics&, const Skin&, juce::Rectangle<float> plate);
    /** What lies over the panel (WP34, q12 A): a 1 px line in raisedOuter at the box's edge and one in raisedInner
        inside it, both within `plate`. The floating box's, and the opened card's. */
    void drawRaisedEdge(juce::Graphics&, const Skin&, juce::Rectangle<float> plate, float corner = 6.0f);

    // The whole window's own parts (WP04), as coolsynth-etched-window.html draws them; the lettering is the caller's.
    /** A button (.cap2) in the low bevel (D407): 2 round, a 1 px edge, a hairline of light on top and of shade at its
        foot, the 1 px drop under it; 26 high, 40 big. `hot`:
        the chosen tab (.cap2.hot, WP05), orange, its own edge. `small` (0.13.2, the designer's small button): a button on
        a card or a box, in smallFill, no shadow, no light line, no edge. */
    void drawCap(juce::Graphics&, const Skin&, juce::Rectangle<float>, bool hot = false, bool small = false);
    /** A display set into the panel (.well): the little screen's dark glass, 3 round, its edge and the crisp glass edge. */
    void drawWell(juce::Graphics&, const Skin&, juce::Rectangle<float>, float corner = 4.0f, // 6: the designer's top bar wells (WP41)
                  std::optional<juce::Colour> ground = {}); // 0.25.0: the sound name's and tempo's wells pass nameWell
    /** A lens (.lens): 7 across; lit, amber with a ring; unlit, the off lamp. */
    void drawLens(juce::Graphics&, const Skin&, juce::Point<float> centre, bool on, std::optional<juce::Colour> ring = {});
    /** An effect card's pin (coolsynth-etched-effects-row.html, WP06 effects row): 13 across, 11 on a very narrow
        card; held, filled in --gen; free, drawn in --text at 45 %. */
    void drawPin(juce::Graphics&, const Skin&, juce::Rectangle<float> area, bool on);

    /** The lettering on a tag: the kit's bold face, Archivo SemiCondensed Bold, 10 design px as the style sheet sizes
        its letters (the user). A tag is that text's width plus 5 each side, and 16 high. */
    [[nodiscard]] juce::Font tagFont();

    /** One part the kit drew, for the alignment test (D406): its kind ("plate", "strip", "cap", "well", "tag", "chip",
        "screen", "bar", or a panel's own: "slot", "box", "text") and its area in the coordinates it was drawn in. */
    struct DrawnPart
    {
        juce::String kind;
        juce::Rectangle<float> area;
        juce::String text; // a text's words
    };
    /** While a list is set, every part the kit draws is added to it (message thread; nullptr stops). */
    void listDrawnParts(std::vector<DrawnPart>* list);
    [[nodiscard]] bool listingDrawnParts();
    /** A part the panel draws itself, added to the list if one is set. */
    void noteDrawn(const juce::String& kind, juce::Rectangle<float> area, const juce::String& text = {});
}
