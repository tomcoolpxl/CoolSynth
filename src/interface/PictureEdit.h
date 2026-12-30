#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/Pictures.h"
#include "synth/v3/Lfo.h"

class SynthAudioProcessor;

/*
    Editing on the pictures (D661; docs/design/screen.md, "Editable pictures"): where a picture's handles are and
    what the pointer's place on a picture does to the settings, once, for the web page's grips (grips.js maps nothing).
    The geometry is the old panel's (v0.35.1's PictureEdit), pure functions on the picture's box, here 0 to 1 across and
    down: the envelopes' large picture (three points and three bends, its time scale fitted and held while a drag is
    on), a filter card's handle (Cutoff sideways, Resonance up and down), the EQ's large picture (a numbered point per
    band on the curve: Freq sideways, Gain up and down, the wheel its Width), the step sequencer's bars on its card, the
    drawn LFO's large picture (its points and bends on a grid, the starting shapes, steps drawn across the grid's cells;
    v0.35.1's LfoEditor), a Sample's large picture (its recording with the flags Start, End, Loop Start, Loop End and
    the crossfade's handle, the loop's band that moves it whole, a piece selected by a drag across it and its three buttons; v0.35.1's SampleScreen, D667) and a Grain's (the recording its grains read with the old
    card's two marks as flags: Position, and the grain's end, which is Size). Editing keeps a drag: each setting's gesture begun at its
    first touch and all ended at the release, one undo step.
*/
namespace coolsynth::ui::pictureEdit
{
    /** Shift's fine adjustment on the page: ten times slower. */
    inline constexpr float fineFactor = 0.1f;

    /** The least distance in px between two handles of a card's small picture for it to be edited in place (v0.35.1
        pictureEdit::handleGap, the drawing edit-eq-step's rule): a small picture served with handles and a large view
        (the EQ's) is edited in place while they lie this far apart at the size the page draws it, else a click opens
        the large view. */
    inline constexpr float handleGap = 8.0f;

    /** The Layer lane's Output picture (0.34.0, D665), 0 to 1 of its box: the level's bar at the left (its x, width, top
        and foot) and the pan's line (from, to, at y) with its dot; served with the picture (LinkBridge `geometry`), which
        pictures.js draws from. Its dot is the handle "dot" (1.0.0-rc.1's feedback): sideways the pan along the line, up
        and down the level by the bar's height from where it was; a double-click both to their defaults. The numbers are
        the drawing's own in its 68 by 70 box: 5 in from every edge, the bar 5 wide 2 in, the line 14 past the margin. */
    struct OutputPicture
    {
        float barX, barW, barTop, barFoot, panFrom, panTo, panY;
    };
    inline constexpr OutputPicture outputPicture { 7.0f / 68.0f, 5.0f / 68.0f, 5.0f / 70.0f, 65.0f / 70.0f, 19.0f / 68.0f, 63.0f / 68.0f, 0.5f };

    /** The share of a line at its middle for a bend (the envelopes' law, sv3::drawnShare at 0.5), and back. */
    [[nodiscard]] float shareAtMiddle(float bend);
    [[nodiscard]] float bendThrough(float share);

    // ---- The envelope's large picture, in a box 0 to 1 (its foot at the level 0, its top at the peak) ------------------

    /** The time scale: its stages in 80 % of the width at their real times (at least 0.05 s across), the sustain the
        other 20 % between the decay's end and the note-off line. Fitted when drawn and after each drag, held while one
        is on. */
    struct EnvelopeFrame
    {
        double perSecond = 1.0; // the width a second
        float sustainWidth = 0.2f;
        bool operator==(const EnvelopeFrame&) const = default;
    };
    [[nodiscard]] EnvelopeFrame fitEnvelope(const screens::Envelope&);

    struct EnvelopeLayout
    {
        float delayEnd = 0.0f, attackEnd = 0.0f, holdEnd = 0.0f, decayEnd = 0.0f, noteOff = 0.0f, releaseEnd = 0.0f, sustainY = 0.0f;
        std::array<juce::Point<float>, 3> points {}; // the attack's top, the decay's end, the release's end
        std::array<juce::Point<float>, 3> bends {};  // each curve's middle
        juce::Path line;
    };
    [[nodiscard]] EnvelopeLayout layOutEnvelope(const screens::Envelope&, const EnvelopeFrame&);
    /** The values a handle at x or y stands for, the others as they are (times in seconds, sustain 0 to 1, curves -1 to 1). */
    [[nodiscard]] float attackAt(float x, const screens::Envelope&, const EnvelopeFrame&);
    [[nodiscard]] float decayAt(float x, const screens::Envelope&, const EnvelopeFrame&);
    [[nodiscard]] float sustainAt(float y);
    [[nodiscard]] float releaseAt(float x, const screens::Envelope&, const EnvelopeFrame&);
    /** A stage's curve (0 attack, 1 decay, 2 release) whose middle passes y. */
    [[nodiscard]] float curveAt(int stage, float y, const screens::Envelope&);
    /** The time ruler's step for `seconds` across: 1, 2 or 5 times a power of ten, about eight across. */
    [[nodiscard]] double rulerStep(double seconds);
    /** A ruler's time: "0 ms", "250 ms", "1.5 s". */
    [[nodiscard]] juce::String timeWords(double seconds);

    // ---- The filter's handle, on the card's picture (screens::boxWidth by boxHeight) ------------------------------------

    /** The line's height at x (the first crossing), or none where it does not reach. */
    [[nodiscard]] std::optional<float> lineYAt(const juce::Path& line, float x);
    /** Resonance's place for a drag up by `up` on a picture `height` high: the whole range over its height. */
    [[nodiscard]] float resonanceFor(float startResonance, float up, float height);

    // ---- The EQ's large picture: 20 Hz to 20 kHz across, +-18 dB (EqInsert::mostGainDb) from top to foot ------------------

    [[nodiscard]] float hzX(double hz);
    [[nodiscard]] double hzAt(float x);
    [[nodiscard]] float dbY(double db);
    /** A band's width (its Q) after `notches` of the wheel: up narrower. */
    [[nodiscard]] float widthAfter(float q, float notches);

    // ---- The drawn LFO's large picture: the phase across, the level up (1 at the top, 0 at the foot) -------------------

    /** The grid's steps a cycle: 1 to 16 (the shape's 16 lines at most), 8 at first. */
    inline constexpr int mostGrid = 16, startGrid = 8;
    /** A drawn shape as the editor holds it: its points (2 to 17), each line's bend and step. */
    struct Drawn
    {
        std::vector<float> x, level, bend;
        std::vector<bool> step;
        [[nodiscard]] int points() const noexcept { return static_cast<int>(x.size()); }
        bool operator==(const Drawn&) const = default;
    };
    [[nodiscard]] Drawn drawnOf(const coolsynth::synth::v3::LfoDrawnShape&);
    [[nodiscard]] coolsynth::synth::v3::LfoDrawnShape shapeOf(const Drawn&, float smooth);
    /** The line a phase lies on (the last point at or before it). */
    [[nodiscard]] int lineAt(const Drawn&, float x);
    /** Adds a point between the points either side (never on the first's or last's place); its index, -1 when 17 are
        there. The line it splits keeps its bend and step on both halves. */
    int addPoint(Drawn&, float x, float level);
    /** Removes a point (not the first or the last); false when it cannot. */
    bool removePoint(Drawn&, int index);
    /** A point to x (between its neighbours; the first at 0, the last at 1) and a level. */
    void movePoint(Drawn&, int index, float x, float level);
    /** A line bent so its middle passes `level` (a step becomes a line); nothing on a flat one. */
    void bendLine(Drawn&, int line, float level);
    /** A cell of the grid held at `level` as a step, the line into it keeping its way there; false when the points would
        be too many. */
    bool stepCell(Drawn&, int grid, int cell, float level);
    /** x on the grid's nearest line. */
    [[nodiscard]] float snapToGrid(float x, int grid);
    /** The starting shapes' names (Sine, Triangle, Saw, Square, Random steps) and each one's shape; Random steps' 16
        levels from `seed`. */
    [[nodiscard]] const juce::StringArray& startingShapes();
    [[nodiscard]] Drawn startingShape(const juce::String& name, std::uint32_t seed);
    /** The shape's line in a box 0 to 1 (down): its corners exact, its curves in short pieces. */
    [[nodiscard]] juce::Path drawnLine(const coolsynth::synth::v3::LfoDrawnShape&);

    // ---- A Sample's large picture: the recording across (0 to 1 of it), its flags ---------------------------------------

    /** The zero crossing nearest `frame` within `within` frames (the frame of the pair nearer zero), else `frame`. */
    [[nodiscard]] int zeroCrossingNear(const float* frames, int count, int frame, int within);

    // ---- What the link serves -----------------------------------------------------------------------------------------

    /** A picture's handle as the topic pictures gives it (grips.js): its place 0 to 1 of the picture's box (down), what
        a drag moves (axes x, y or xy), its kind (point, bend, bar, flag: a line across the picture with its tag at the
        top for a y under a half, else at the foot, or band: a span between x - w/2 and x + w/2 in the flags' tag row,
        dragged whole); `ids` the settings it moves, then those it only names, in the order
        its words say them; a band's number or a flag's tag, what the wheel does on it, a bar's or band's width, a bar's base; `says`
        its words where it moves no setting of its own (a grid's cell); a flag's tag `side` of its line, left or right. */
    struct Handle
    {
        juce::String name;
        float x = 0.0f, y = 0.0f;
        juce::String axes = "xy", kind = "point";
        juce::StringArray ids;
        int moves = 0; // how many of `ids` a drag moves (the first ones)
        juce::String label, wheel;
        float w = 0.0f, base = 1.0f;
        juce::String says, side;
    };
    /** A button in a large picture's head (picture.press): its name and words, its kind (press, toggle: on or off, or
        count: a number from low to high, set by its own − and +, or typed), its words for the hint line. */
    struct Button
    {
        juce::String name, words, kind = "press";
        bool on = false;
        int value = 0, low = 0, high = 0;
        juce::String says;
        bool dim = false; // a press that does nothing now (a Sample's selection buttons without a selection)
    };
    /** A large picture that zooms (the Sample's): the shortest span shown (a share of the whole), the span a notch of the
        wheel takes (its share kept, the rest as many times smaller), the share of the span a scroll's notch moves, and
        the whole's seconds. The span shown is the page's (picture.view); a span the synth asks it to show (Zoom to
        selection) comes with a number of its own, `asked`, new each time (0: none asked). */
    struct Zoom
    {
        double least = 1.0, notch = 1.0, scroll = 0.0, seconds = 0.0;
        double askFrom = 0.0, askTo = 1.0;
        int asked = 0;
    };
    /** A Sample's selection (v0.35.1's SampleScreen, a drag across the wave): its ends across the span shown (outside 0
        to 1 where they lie outside it) and its words for the readout line. */
    struct Selection
    {
        float from = 0.0f, to = 0.0f;
        juce::String words;
    };
    /** Peaks at the width shown: each column's lowest and highest, -1 to 1 of the recording's loudest. */
    struct Peaks
    {
        double from = 0.0, to = 1.0;
        std::vector<float> low, high;
    };
    /** A ruler's line: where (0 to 1 of the plot), its words, whether it is the main one (0 dB, the note-off line). */
    struct Mark
    {
        float at = 0.0f;
        juce::String words;
        bool main = false;
    };
    /** A large picture: its name, the card it belongs to, its line in the box 0 to 1, filled or not, its rulers; its
        head's buttons, its words while it has nothing to edit, the stretches across it tinted (a loop), and how it
        zooms where it does (its x then 0 to 1 of the whole, the page showing a span of it). */
    struct Large
    {
        juce::String name, card;
        juce::Path line;
        bool fill = false;
        std::vector<Mark> x, y;
        std::vector<Button> buttons;
        juce::String words;
        bool adds = false; // a double-click off the handles adds a point there (picture.add)
        bool selects = false; // a drag off the handles selects a piece (picture.select)
        std::vector<std::pair<float, float>> spans;
        std::optional<Zoom> zoom;
        std::optional<Selection> selection;
    };

    class Editing
    {
    public:
        /** How a drag reaches the settings (the link's): a gesture begun, a setting moved inside it, the gesture ended;
            a setting set as a step of its own, joined with the one before within a moment (the wheel); a setting to its
            default (inside a gesture). */
        struct Hand
        {
            std::function<void(const juce::String&)> begin, end, toDefault;
            std::function<void(const juce::String&, float)> move, step;
        };
        Editing(SynthAudioProcessor&, Hand);
        ~Editing();

        /** A picture's handles by its key: a card's small picture ("pA.p1" a filter, "pA.mod.step") or a large one
            ("pA.amp.large", "pA.i2.large"); none for a picture that takes no editing. `cardLine`: the card's own line
            in its box (screens::boxWidth by boxHeight), which a filter's handle sits on. */
        [[nodiscard]] std::vector<Handle> handlesOf(const juce::String& key, const juce::Path& cardLine = {}) const;
        /** The key of the large picture a card's small one opens ("pA.amp" opens "pA.amp.large"), or empty. */
        [[nodiscard]] juce::String opensOf(const juce::String& key) const;
        /** A large picture by its key, or none. */
        [[nodiscard]] std::optional<Large> largeOf(const juce::String& key) const;

        /** The page's picture.drag: phase begin, move or end; x and y where the handle is to go (0 to 1 of the box);
            fine with Shift; free with Alt (a place off the snap: the LFO's grid, the Sample's zero crossings). A drag
            across the step bars names the bar under the pointer. Empty, or why it was refused. */
        juce::String drag(const juce::String& key, const juce::String& handle, float x, float y, bool fine, const juce::String& phase,
                          bool free = false);
        /** The page's double-click: the handle's settings to their defaults (a bar and a band's gain to 0; the LFO's
            point removed, its bend straight), one undo step. */
        juce::String reset(const juce::String& key, const juce::String& handle);
        /** The page's wheel on a handle that has one (an EQ band's Width): `steps` notches, up narrower; notches close
            together one undo step. */
        juce::String wheel(const juce::String& key, const juce::String& handle, float steps);
        /** The page's double-click off the handles, at x and y (0 to 1 of the box): the LFO's point added there (on the
            grid, unless free), one undo step; a shape not drawn yet starts from the Triangle. */
        juce::String add(const juce::String& key, float x, float y, bool free = false);
        /** A large picture's head button pressed (Button): a starting shape written (one undo step), a toggle turned, a
            count set to `value` (none: one more). */
        juce::String press(const juce::String& key, const juce::String& button, std::optional<int> value);
        /** The page's drag off the handles of a picture that selects (a Sample's): phase begin, move or end with the
            pointer's x and y (0 to 1 of the box), or clear. A begin off the box drops the selection, as a press elsewhere
            on the old screen did; an end narrower than a couple of columns drops it too. Changes no setting. */
        juce::String select(const juce::String& key, float x, float y, const juce::String& phase);
        /** The span a zooming picture shows (0 to 1 of the whole) in `columns` across, its peaks served for it (peaksOf,
            overviewOf); 0 columns: shown no more (the box closed). */
        juce::String view(const juce::String& key, double from, double to, int columns);
        /** The keys shown with a span, and their peaks: the span's and the whole's at the same width; none until the
            recording is read. */
        [[nodiscard]] juce::StringArray viewKeys() const;
        [[nodiscard]] std::optional<Peaks> peaksOf(const juce::String& key) const;
        [[nodiscard]] std::optional<Peaks> overviewOf(const juce::String& key) const;
        /** The page went: a drag on ends, its gestures with it. */
        void letGo();
        /** The page went: the spans shown with it. */
        void forgetViews();

    private:
        struct Target;
        struct Held;
        struct Recording;
        struct Shown;
        struct Chosen;
        [[nodiscard]] Target targetOf(const juce::String& key) const;
        /** A Sample's selection by its key, 0 to 1 of the recording as shown: none when there is none, or when the
            recording it was made on is not the one the slot plays now (another file or sample). */
        [[nodiscard]] std::optional<std::pair<double, double>> selectionOf(const juce::String& key, const Target&) const;
        /** The selection's buttons: Start and End, or the loop (Loop on), set to its ends, each on the zero crossing
            nearest with Snap to zero, one undo step; or the view asked to show it. */
        juce::String useSelection(const juce::String& key, const Target&, const juce::String& button);
        [[nodiscard]] screens::Envelope envelopeNow(const Target&) const;
        [[nodiscard]] coolsynth::synth::v3::LfoDrawnShape drawnNow(const Target&) const;
        [[nodiscard]] bool isDrawn(const Target&) const;
        [[nodiscard]] int gridOf(const Target&) const;
        void writeShape(const Target&, const Drawn&);
        [[nodiscard]] std::shared_ptr<const Recording> recordingOf(const Target&) const;
        [[nodiscard]] double snapped(const Target&, const Recording&, double place) const;
        [[nodiscard]] std::pair<double, double> spanOf(const juce::String& key) const;
        void place(const Target&, const juce::String& handle, juce::Point<float> at);
        void touch(const juce::String& id, float normalised);
        void setUnits(const juce::String& id, float units);
        [[nodiscard]] float unitsNow(const juce::String& id) const;
        void endTouches();

        SynthAudioProcessor& synth;
        Hand hand;
        std::unique_ptr<Held> held;
        std::set<juce::String> touched;
        // the view settings of the large pictures, by key: the LFO's Steps mode on, the Sample's Snap to zero off; the
        // spans shown; the recordings read, by what they are; the screens' reads kept while a span is shown
        std::set<juce::String> stepsMode, snapOff;
        // a Sample's selection by key, and the span a picture was last asked to show (Zoom to selection), numbered
        std::map<juce::String, std::unique_ptr<Chosen>> chosen;
        std::map<juce::String, std::pair<std::pair<double, double>, int>> asked;
        int askedCount = 0;
        mutable std::map<juce::String, std::unique_ptr<Shown>> shown;
        mutable std::map<juce::String, std::shared_ptr<const Recording>> recordings;
        mutable std::shared_ptr<void> reads;
        std::uint32_t randomSeed = 1;
    };
}
