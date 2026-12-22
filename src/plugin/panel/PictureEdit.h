#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/panel/Screens.h"
#include "synth/v3/EqInsert.h"
#include "synth/v3/Lfo.h"
#include "ui/kit/Skin.h"

/*
    0.33.0 (D648, D661; the drawing edit-on-picture-2026-12-22): editing on the picture. The envelopes' big screen
    (Amp EG and EG): three points (the attack's top: Attack sideways; the decay's end: Decay sideways, Sustain up and
    down; the release's end: Release sideways) and a bend handle in the middle of each curve that sets that stage's
    curve, on a time ruler and a level ruler with the note-off line. The filters' handle on the curve, on the card's
    picture and on the big screen: sideways Cutoff, up and down Resonance. The drawn LFO: points with a bend handle in the
    middle of each line, after Serum's editor (double-click adds or removes a point, a drag moves it, Shift draws steps on
    the grid, a right click deletes a point or types its value), on the big screen and on the card's picture while every
    two handles are 8 px or more apart.
    Everywhere: the handles show while the pointer is on a picture and always on a big screen; Ctrl is fine adjustment,
    ten times slower; a drag is one undo step (its parameters' gestures begun at the press, ended at the release); the
    value dragged reads out at the pointer and its knob is outlined. The geometry is pure functions here, so tests can
    hold places against values and back.
*/
namespace coolsynth::panel::pictureEdit
{
    namespace sv3 = coolsynth::synth::v3;

    /** The 8 px rule: two handles' middles at least this far apart, or a card's picture only opens its big screen. */
    inline constexpr float handleGap = 8.0f;
    /** Ctrl's fine adjustment: ten times slower. */
    inline constexpr float fineFactor = 0.1f;

    struct Handle
    {
        enum class Kind { point, bend };
        Kind kind = Kind::point;
        int index = 0; // an envelope's 0 attack, 1 decay, 2 release; the LFO's point or line
        juce::Point<float> at;
    };

    /** The least distance between two handles' middles; a large number with fewer than two. */
    [[nodiscard]] float minGap(const std::vector<Handle>&);
    /** The handle nearest `at` within `within`, -1 with none; a point before a bend at the same distance. */
    [[nodiscard]] int nearest(const std::vector<Handle>&, juce::Point<float> at, float within);
    /** The share of a line at its middle for a bend (the envelopes' law, sv3::drawnShare at 0.5), and back. */
    [[nodiscard]] float shareAtMiddle(float bend);
    [[nodiscard]] float bendThrough(float share);

    // ---- The envelope's big screen ----------------------------------------------------------------------------------

    /** The time scale: its stages in 80 % of the box's width at their real times (at least 0.05 s across), the sustain
        drawn the other 20 % between the decay's end and the note-off line. Fitted when the picture opens and after each
        drag, held while one is on. */
    struct EnvelopeFrame
    {
        juce::Rectangle<float> box;  // its foot at the level 0, its top at the peak
        double pixelsPerSecond = 100.0;
        float sustainWidth = 0.0f;
        bool operator==(const EnvelopeFrame&) const = default;
    };
    [[nodiscard]] EnvelopeFrame fitEnvelope(const screens::Envelope&, juce::Rectangle<float> box);

    struct EnvelopeLayout
    {
        float delayEnd = 0.0f, attackEnd = 0.0f, holdEnd = 0.0f, decayEnd = 0.0f, noteOff = 0.0f, releaseEnd = 0.0f, sustainY = 0.0f;
        std::array<juce::Point<float>, 3> points {}; // the attack's top, the decay's end, the release's end
        std::array<juce::Point<float>, 3> bends {};  // each curve's middle
        juce::Path line;
    };
    [[nodiscard]] EnvelopeLayout layOutEnvelope(const screens::Envelope&, const EnvelopeFrame&);
    /** The handles: the three points, then a bend handle on each curve that is 16 px wide or more on the picture. */
    [[nodiscard]] std::vector<Handle> envelopeHandles(const EnvelopeLayout&);
    /** The values a handle at `at` stands for, the others as they are (times in seconds, sustain 0 to 1, curves -1 to 1). */
    [[nodiscard]] float attackAt(float x, const screens::Envelope&, const EnvelopeFrame&);
    [[nodiscard]] float decayAt(float x, const screens::Envelope&, const EnvelopeFrame&);
    [[nodiscard]] float sustainAt(float y, const EnvelopeFrame&);
    [[nodiscard]] float releaseAt(float x, const screens::Envelope&, const EnvelopeFrame&);
    /** A stage's curve (0 attack, 1 decay, 2 release) whose middle passes `y`. */
    [[nodiscard]] float curveAt(int stage, float y, const screens::Envelope&, const EnvelopeFrame&);
    /** The time ruler's step: 1, 2 or 5 times a power of ten, about eight across the box. */
    [[nodiscard]] double rulerStep(double seconds);

    // ---- The filter's handle ----------------------------------------------------------------------------------------

    /** The drawing's 96 by 70 box (Screens.h) on a big screen's rulers: 20 Hz to 20 kHz across the box, +18 dB at its top
        and -42 dB at its foot. */
    [[nodiscard]] juce::AffineTransform filterBoxOnRulers(juce::Rectangle<float> box);
    /** The box stretched to a card's picture, as its screen draws it. */
    [[nodiscard]] juce::AffineTransform filterBoxOnCard(juce::Rectangle<float> picture);
    /** Where the cutoff's place on its knob (0 to 1) lies across, through `boxTo`, and back. */
    [[nodiscard]] float cutoffX(float place, const juce::AffineTransform& boxTo);
    [[nodiscard]] float cutoffPlaceAt(float x, const juce::AffineTransform& boxTo);
    /** The line's height at x (the first crossing), or none where it does not reach. */
    [[nodiscard]] std::optional<float> lineYAt(const juce::Path& line, float x);
    /** Resonance's change for a drag up by `up` pixels on a picture `height` high: the whole range over its height. */
    [[nodiscard]] float resonanceFor(float startResonance, float up, float height);
    /** A frequency in Hz on the rulers' scale and back (x across `box`). */
    [[nodiscard]] float hzX(double hz, juce::Rectangle<float> box);

    // ---- The drawn LFO ----------------------------------------------------------------------------------------------

    /** A drawn shape as the editor holds it: its points (2 to 17), each line's bend and step. */
    struct Drawn
    {
        std::vector<float> x, level;
        std::vector<float> bend;
        std::vector<bool> step;
        [[nodiscard]] int points() const noexcept { return static_cast<int>(x.size()); }
        bool operator==(const Drawn&) const = default;
    };
    [[nodiscard]] Drawn drawnOf(const sv3::LfoDrawnShape&);
    [[nodiscard]] sv3::LfoDrawnShape shapeOf(const Drawn&, float smooth);
    /** Where a point lies on a picture `box` (phase across, level up) and back. */
    [[nodiscard]] juce::Point<float> lfoPointAt(float x, float level, juce::Rectangle<float> box);
    [[nodiscard]] juce::Point<float> lfoValueAt(juce::Point<float> at, juce::Rectangle<float> box); // x: phase, y: level
    /** The handles: every point, then a bend handle in the middle of each line that bends (not a step, not flat, not
        upright). */
    [[nodiscard]] std::vector<Handle> lfoHandles(const Drawn&, juce::Rectangle<float> box);
    /** The shape's line on a picture: its corners exact, its curves in short pieces; with Smooth, the line it plays. */
    [[nodiscard]] juce::Path lfoLine(const sv3::LfoDrawnShape& prepared, juce::Rectangle<float> box, bool smoothed);
    /** The line a phase lies on (the last point at or before it). */
    [[nodiscard]] int lineAt(const Drawn&, float x);
    /** Adds a point at a phase and level (between the points either side; never on the first's or last's place); its
        index, -1 when 17 are there already. The line it splits keeps its bend and step on both halves. */
    int addPoint(Drawn&, float x, float level);
    /** Removes a point (not the first or the last); false when it cannot. */
    bool removePoint(Drawn&, int index);
    /** Moves a point, its place held between its neighbours' (the first's and last's place fixed), its level 0 to 1. */
    void movePoint(Drawn&, int index, float x, float level);
    /** Bends a line so its middle lies at `level` (between its ends' levels). */
    void bendLine(Drawn&, int line, float level);
    /** Shift's step on the grid: the cell (0 to grid - 1) held at `level`, a step from its start to its end; the points
        inside it go. False when the points would pass 17. */
    bool stepCell(Drawn&, int grid, int cell, float level);
    /** A grid line's phase nearest `x` when within `snap` of it (in phase), else x. */
    [[nodiscard]] float snapToGrid(float x, int grid, float snap);
    /** The starting shapes the big screen's buttons fill in: Sine, Triangle, Saw, Square, Random steps (16 steps, levels
        from `seed`). */
    [[nodiscard]] const juce::StringArray& startingShapes();
    [[nodiscard]] Drawn startingShape(const juce::String& name, std::uint32_t seed);
    inline constexpr int mostGrid = 16;

    // ---- The parts ----------------------------------------------------------------------------------------------------

    /** The knobs of the settings a drag moves, outlined (the drawing's "following": 2 px in the hue, 1 off the dial). Lies
        over its parent, takes no mouse. */
    class FollowRings final : public juce::Component
    {
    public:
        FollowRings();
        /** The dials to ring, in the parent's pixels; none hides it. */
        void show(std::vector<juce::Rectangle<float>> dials, juce::Colour hue);
        [[nodiscard]] const std::vector<juce::Rectangle<float>>& rings() const noexcept { return dials; }
        void paint(juce::Graphics&) override;

    private:
        std::vector<juce::Rectangle<float>> dials;
        juce::Colour colour;
    };

    /** The dials of `knobs` bound to `ids`, in `in`'s pixels. */
    template <typename KnobList>
    [[nodiscard]] std::vector<juce::Rectangle<float>> dialsOf(const KnobList& knobs, const juce::StringArray& ids, const juce::Component& in,
                                                              const std::function<juce::Rectangle<float>(const juce::Component&)>& dialOf)
    {
        std::vector<juce::Rectangle<float>> out;
        for (const auto& k : knobs)
            if (k != nullptr && k->isVisible() && k->parameter() != nullptr && ids.contains(k->parameter()->getParameterID()))
                out.push_back(in.getLocalArea(k->getParentComponent(), dialOf(*k).translated(static_cast<float>(k->getX()), static_cast<float>(k->getY())).toNearestInt()).toFloat());
        return out;
    }

    /** What an editor reaches: the settings by their IDs, what it says while dragging, its knobs outlined. */
    struct Context
    {
        std::function<juce::RangedAudioParameter*(const juce::String&)> parameter;
        std::function<const coolsynth::kit::Skin&()> skin;
        /** The settings a drag moves now (their knobs outlined); empty when none. */
        std::function<void(const juce::StringArray&)> follow;
        /** A click that opens the big screen (a card's picture). */
        std::function<void()> open;
        /** Where the editor is (its hint line), for the hint. */
        juce::String where;
    };

    /** The common part: the pointer's hover, a drag's gestures (one undo step), Ctrl's fine adjustment, the read-out. A
        small editor lies over a card's picture (its bounds reach `readoutRoom` over the picture for the read-out, only
        the picture takes the mouse); a big one is the picture of a big screen. */
    class Editor : public juce::Component, private juce::Timer
    {
    public:
        Editor(Context, bool big);
        ~Editor() override;
        /** A group named by its title ("Amp EG picture"), its handles drawn in it, as the arp's step grid. */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        /** The picture inside the editor's bounds. */
        void setPicture(juce::Rectangle<int> pictureInParent);
        [[nodiscard]] juce::Rectangle<float> picture() const noexcept { return area; }
        [[nodiscard]] bool isBig() const noexcept { return big; }
        /** Reads the settings again; true when the picture moved. */
        virtual bool readValues() = 0;
        /** The handles in the editor's own pixels, as shown now. */
        [[nodiscard]] virtual std::vector<Handle> handles() const = 0;
        /** Whether its handles show now: always on a big screen, while the pointer is on the picture on a card, and
            only where the 8 px rule lets the card edit. */
        [[nodiscard]] bool handlesShown() const;
        /** Whether a card's picture edits (the 8 px rule kept); a big screen always does. */
        [[nodiscard]] virtual bool editable() const;
        /** The handle the pointer is on or holds, -1 none. */
        [[nodiscard]] int hotHandle() const noexcept { return held >= 0 ? held : hover; }
        /** The read-out's words while a drag is on, empty when none. */
        [[nodiscard]] const juce::String& readout() const noexcept { return readoutWords; }
        /** read_screen's words. */
        [[nodiscard]] virtual juce::String says() const = 0;

        /** The mouse's work without a mouse, for the MCP and tests: a handle dragged to `to` (the editor's pixels) as one
            drag, one undo step; `fine` with Ctrl. */
        void dragHandle(int handle, juce::Point<float> to, bool fine = false);
        /** A double-click at `at` (the LFO: adds or removes a point). */
        void doubleClickAt(juce::Point<float> at);
        /** The MCP's click on the picture or a part of it ("point.attack", "bend.2", "handle"): a value or a choice "x y"
            (0 to 1 of the picture) moves it as one drag; nothing: a card's picture opens its big screen. The answer in words. */
        virtual juce::String actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice);
        /** A point in 0 to 1 of the picture, in the editor's pixels. */
        [[nodiscard]] juce::Point<float> atShare(float x, float y) const noexcept { return { area.getX() + x * area.getWidth(), area.getY() + y * area.getHeight() }; }
        /** The pointer on the picture or off it (tests and the MCP's hover). */
        void setHover(bool on, juce::Point<float> at = {});

        void paint(juce::Graphics&) override;
        bool hitTest(int x, int y) override;
        void mouseEnter(const juce::MouseEvent&) override;
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;

        static constexpr float readoutRoom = 18.0f;

    protected:
        /** Paints the picture (big: everything; small: only what lies over the card's own picture). */
        virtual void paintPicture(juce::Graphics&) = 0;
        /** A drag begins on a handle: the settings it moves. */
        [[nodiscard]] virtual juce::StringArray settingsOf(const Handle&) const = 0;
        /** A drag moves a handle to `to` (the editor's pixels, Ctrl's slowing applied); writes the settings. */
        virtual void dragTo(const Handle&, juce::Point<float> to) = 0;
        /** The read-out for the handle being dragged. */
        [[nodiscard]] virtual juce::String readoutOf(const Handle&) const = 0;
        /** A drag ended. */
        virtual void dragEnded() {}
        /** A handle pressed, before its first move. */
        virtual void dragStarted(const Handle&) {}
        /** A double-click on the picture off the handles, or on a handle. */
        virtual void doubleClicked(juce::Point<float>, int /*handle*/) {}
        /** A press off the handles (Shift's steps on the LFO); true when it begins a drag of its own. */
        virtual bool pressOff(juce::Point<float>, const juce::ModifierKeys&) { return false; }
        virtual void dragOff(juce::Point<float>) {}
        /** A right click on a handle (the LFO's point menu). */
        virtual void menuOn(int /*handle*/) {}

        /** Sets a setting as part of the drag: its gesture begun the first time. */
        void touch(const juce::String& id, float value);
        /** Ends every gesture the drag began: one undo step. */
        void endTouches();
        [[nodiscard]] float valueOf(const juce::String& id) const;
        [[nodiscard]] juce::String textOf(const juce::String& id) const;
        void paintHandles(juce::Graphics&, juce::Colour hue, juce::Colour ink) const;
        void paintReadout(juce::Graphics&) const;
        void changed();

        Context context;
        const bool big;
        juce::Rectangle<float> area;
        int hover = -1, held = -1;
        bool pointerOn = false;
        juce::Point<float> pointer;
        juce::String readoutWords;

    private:
        void timerCallback() override;
        [[nodiscard]] juce::Point<float> slowed(juce::Point<float> at, bool fine);
        std::set<juce::RangedAudioParameter*> touched;
        // a drag: where the press was, the handle's place then; again where Ctrl changed
        juce::Point<float> pressAt, handleAt;
        bool fineNow = false, offDrag = false, moved = false;
        Handle heldHandle;
    };

    /** Amp EG's or EG's big screen picture: the rulers, the line, the note-off line, the points and bend handles. */
    class EnvelopeEditor final : public Editor
    {
    public:
        /** `layer` 0 A or 1 B; `envelope` 1 (Amp EG) or 2 (EG). */
        EnvelopeEditor(Context, int layer, int envelope);
        juce::String actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice) override;
        bool readValues() override;
        [[nodiscard]] std::vector<Handle> handles() const override;
        [[nodiscard]] juce::String says() const override;
        [[nodiscard]] const screens::Envelope& envelope() const noexcept { return values; }
        [[nodiscard]] const EnvelopeFrame& frame() const noexcept { return shownFrame; }
        [[nodiscard]] juce::String idOf(const char* field) const;

    protected:
        void paintPicture(juce::Graphics&) override;
        [[nodiscard]] juce::StringArray settingsOf(const Handle&) const override;
        void dragTo(const Handle&, juce::Point<float> to) override;
        [[nodiscard]] juce::String readoutOf(const Handle&) const override;
        void dragEnded() override;

    private:
        [[nodiscard]] juce::Rectangle<float> box() const;
        int layer, index;
        screens::Envelope values;
        EnvelopeFrame shownFrame;
        bool frameHeld = false;
    };

    /** A filter's handle: on a card's picture (only the handle and its read-out over the card's own line) or the big
        screen's picture (the response on frequency and level rulers). */
    class FilterEditor final : public Editor
    {
    public:
        /** `line`: the card screen's picture line in the 96 by 70 box (its type, mode and settings drawn). */
        FilterEditor(Context, bool big, juce::String cutoffId, juce::String resonanceId, std::function<juce::Path()> line);
        bool readValues() override;
        [[nodiscard]] std::vector<Handle> handles() const override;
        [[nodiscard]] juce::String says() const override;
        [[nodiscard]] juce::AffineTransform boxTransform() const;
        [[nodiscard]] const juce::String& cutoffSetting() const noexcept { return cutoffId; }
        [[nodiscard]] const juce::String& resonanceSetting() const noexcept { return resonanceId; }

    protected:
        void paintPicture(juce::Graphics&) override;
        [[nodiscard]] juce::StringArray settingsOf(const Handle&) const override;
        void dragTo(const Handle&, juce::Point<float> to) override;
        [[nodiscard]] juce::String readoutOf(const Handle&) const override;
        void dragStarted(const Handle&) override;

    private:
        juce::String cutoffId, resonanceId;
        std::function<juce::Path()> lineOf;
        juce::Path boxLine;
        float cutoffPlace = 0.0f, resonance = 0.0f, startResonance = 0.0f, startY = 0.0f;
    };

    /** The drawn LFO's editor: on the card's picture (its handles over the card's own line, while 8 px apart) or the big
        screen's picture (the grid, the line, the handles). */
    class LfoEditor final : public Editor
    {
    public:
        /** `prefix`: the LFO's parameter IDs' start ("pA.glfo1."). `grid`: the grid's steps a cycle, read when drawing. */
        LfoEditor(Context, bool big, juce::String prefix, std::function<int()> grid);
        bool readValues() override;
        [[nodiscard]] std::vector<Handle> handles() const override;
        [[nodiscard]] bool editable() const override;
        [[nodiscard]] juce::String says() const override;
        [[nodiscard]] const Drawn& drawn() const noexcept { return shape; }
        [[nodiscard]] bool isDrawn() const noexcept { return drawnNow; }
        /** The whole shape written as one undo step (a starting shape, a typed value), the Shape set to Drawn. */
        void write(const Drawn&, const juce::String& why = {});
        /** A point's level or place typed ("30 %", "0.3"); false for a text that says no value. */
        bool typePoint(int point, const juce::String& text, bool level = true);
        /** The point menu's Delete. */
        bool deletePoint(int point);
        /** The picture's area of a big screen's grid, for tests. */
        [[nodiscard]] juce::Rectangle<float> box() const;
        /** The settings of the LFO a starting shape fills in, for tests. */
        [[nodiscard]] juce::String idOf(const juce::String& field) const { return prefix + field; }
        /** A card's picture: whether it shows one plain cycle (not the Delay's and Fade's time line); none: always. */
        std::function<bool()> cycleShown;
        juce::String actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice) override;

    protected:
        void paintPicture(juce::Graphics&) override;
        [[nodiscard]] juce::StringArray settingsOf(const Handle&) const override;
        void dragTo(const Handle&, juce::Point<float> to) override;
        [[nodiscard]] juce::String readoutOf(const Handle&) const override;
        void doubleClicked(juce::Point<float>, int handle) override;
        bool pressOff(juce::Point<float>, const juce::ModifierKeys&) override;
        void dragOff(juce::Point<float>) override;
        void menuOn(int handle) override;

    private:
        void writeShape(const Drawn&); // inside a drag: its gestures stay open
        juce::String prefix;
        std::function<int()> gridOf;
        Drawn shape;
        sv3::LfoDrawnShape played; // prepared, with Smooth
        bool drawnNow = false;
        int stepLevelCell = -1;
        juce::String stepWords;
    };

    /** 0.35.0: the EQ's big screen picture (the drawing edit-eq-step-2026-12-23): the four bands' response on frequency
        and level rulers, a numbered point per band on the curve (sideways its frequency, up and down its gain), the
        band under the pointer or in hand tinted with its own curve and its two width handles (sideways its width); the
        mouse wheel on a point or a band's curve sets its width. Handles: the points first (index the band), then the
        width handles of the band in view (Kind::bend, index 2 band + side). */
    class EqEditor final : public Editor
    {
    public:
        /** `prefix`: the slot's ("pA.i2", "f3"). */
        EqEditor(Context, juce::String prefix);
        bool readValues() override;
        [[nodiscard]] std::vector<Handle> handles() const override;
        [[nodiscard]] juce::String says() const override;
        juce::String actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice) override;
        /** The rulers' box in the editor's pixels. */
        [[nodiscard]] juce::Rectangle<float> box() const;
        /** A band's setting (0 to 3; "freq", "gain", "width", "type"), or Output with band -1. */
        [[nodiscard]] juce::String idOf(int band, const juce::String& field) const;
        [[nodiscard]] const sv3::EqInsert::Settings& settings() const noexcept { return values; }
        /** The band tinted with its width handles (the pointer's or the one in hand), -1 none. */
        [[nodiscard]] int bandInView() const noexcept { return focus; }
        void showBand(int band);
        /** The mouse wheel's work on a band: `notches` up narrows it (a higher Q), one undo step. */
        void wheelWidth(int band, float notches);
        /** The band whose point or curve lies at `at` (the wheel's), -1 none. */
        [[nodiscard]] int bandAt(juce::Point<float> at) const;
        [[nodiscard]] float xOf(double hz) const;
        [[nodiscard]] double hzAt(float x) const;
        [[nodiscard]] float yOf(double db) const;
        /** For the pictures only: band `band`'s point shown in hand with its read-out (nothing set); -1 lets it go. */
        void holdForPicture(int band);

        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    protected:
        void paintPicture(juce::Graphics&) override;
        [[nodiscard]] juce::StringArray settingsOf(const Handle&) const override;
        void dragTo(const Handle&, juce::Point<float> to) override;
        [[nodiscard]] juce::String readoutOf(const Handle&) const override;
        void dragStarted(const Handle&) override;
        void doubleClicked(juce::Point<float>, int handle) override;
        void menuOn(int handle) override;

    private:
        void resetBand(int band);
        [[nodiscard]] double pointDb(int band) const;
        [[nodiscard]] std::pair<double, double> widthEdges(int band) const;
        juce::String prefix;
        sv3::EqInsert::Settings values;
        int focus = -1;
        float startGain = 0.0f, startY = 0.0f;
    };

    /** 0.35.0: the Step Seq's big screen picture: its 16 bars on the middle line (-1 to +1), the slide marks over them, the
        accent marks under them, the numbers, the playing step lit, Length's line and tab at the lane's end. A press on the
        lane sets the bar under it and a drag across bars draws them; Shift with a press draws a straight line from the
        step set last; a press on a step's top mark slides it, on its foot accents it; Ctrl slows a bar's drag; a
        double-click sets a bar to 0. Its one handle: Length's tab. */
    class StepEditor final : public Editor
    {
    public:
        /** `layer` 0 A or 1 B; `playing`: the step playing now, 0 to 15. */
        StepEditor(Context, int layer, std::function<int()> playing);
        bool readValues() override;
        [[nodiscard]] std::vector<Handle> handles() const override;
        [[nodiscard]] juce::String says() const override;
        juce::String actForMcp(const juce::String& part, std::optional<double> value, const juce::String& choice) override;
        /** The bars' lane in the editor's pixels (its top +100 %, its foot -100 %). */
        [[nodiscard]] juce::Rectangle<float> lane() const;
        [[nodiscard]] juce::Rectangle<float> barArea(int step) const;
        [[nodiscard]] juce::String idOf(const juce::String& field) const;
        [[nodiscard]] float valueOfStep(int step) const noexcept { return value[static_cast<std::size_t>(juce::jlimit(0, 15, step))]; }
        [[nodiscard]] int length() const noexcept { return steps; }
        /** The mouse's work without a mouse: a press at `from`, a drag through `to` (both the editor's pixels), let go:
            one undo step. `shift` and `fine` as the keys. */
        void drawStroke(juce::Point<float> from, juce::Point<float> to, bool shift = false, bool slow = false);
        /** For the pictures only: a stroke from `from` to `to` held, its read-out shown, until letGoForPicture (one undo step). */
        void strokeForPicture(juce::Point<float> from, juce::Point<float> to);
        void letGoForPicture();
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;

    protected:
        void paintPicture(juce::Graphics&) override;
        [[nodiscard]] juce::StringArray settingsOf(const Handle&) const override;
        void dragTo(const Handle&, juce::Point<float> to) override;
        [[nodiscard]] juce::String readoutOf(const Handle&) const override;
        void doubleClicked(juce::Point<float>, int handle) override;
        bool pressOff(juce::Point<float>, const juce::ModifierKeys&) override;
        void dragOff(juce::Point<float>) override;

    private:
        [[nodiscard]] int stepAt(float x) const;
        [[nodiscard]] float valueAt(float y) const;
        void setStep(int step, float v);
        int layer;
        std::function<int()> playingOf;
        std::array<float, 16> value {};
        std::array<bool, 16> slide {}, accent {};
        int steps = 16, playingShown = -1;
        // a stroke: the step set last and its value (Shift's line starts there), the press, Ctrl
        int lastSet = -1, strokeFrom = -1, strokeTo = -1, pressStep = -1;
        float lastValue = 0.0f, pressValue = 0.0f, pressY = 0.0f, strokeLow = 0.0f, strokeHigh = 0.0f;
        bool fine = false, stroking = false;
        juce::Point<float> strokeAt;
        juce::String strokeWords;
    };
}
