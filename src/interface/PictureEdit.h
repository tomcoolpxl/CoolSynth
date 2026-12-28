#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/Pictures.h"

class SynthAudioProcessor;

/*
    Editing on the pictures (D661; docs/design/web-ui-trial.md, "Editable pictures"): where a picture's handles are and
    what the pointer's place on a picture does to the settings, once, for the web page's grips (grips.js maps nothing).
    The geometry is the old panel's (v0.35.1's PictureEdit), pure functions on the picture's box, here 0 to 1 across and
    down: the envelopes' large picture (three points and three bends, its time scale fitted and held while a drag is
    on), a filter card's handle (Cutoff sideways, Resonance up and down), the EQ's large picture (a numbered point per
    band on the curve: Freq sideways, Gain up and down, the wheel its Width) and the step sequencer's bars on its card.
    Editing keeps a drag: each setting's gesture begun at its first touch and all ended at the release, one undo step.
*/
namespace coolsynth::ui::pictureEdit
{
    /** Shift's fine adjustment on the page: ten times slower. */
    inline constexpr float fineFactor = 0.1f;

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

    // ---- What the link serves -----------------------------------------------------------------------------------------

    /** A picture's handle as the topic pictures gives it (grips.js): its place 0 to 1 of the picture's box (down), what
        a drag moves (axes x, y or xy), its kind (point, bend or bar); `ids` the settings it moves, then those it only
        names, in the order its words say them; a band's number, what the wheel does on it, a bar's width and base. */
    struct Handle
    {
        juce::String name;
        float x = 0.0f, y = 0.0f;
        juce::String axes = "xy", kind = "point";
        juce::StringArray ids;
        int moves = 0; // how many of `ids` a drag moves (the first ones)
        juce::String label, wheel;
        float w = 0.0f, base = 1.0f;
    };
    /** A ruler's line: where (0 to 1 of the plot), its words, whether it is the main one (0 dB, the note-off line). */
    struct Mark
    {
        float at = 0.0f;
        juce::String words;
        bool main = false;
    };
    /** A large picture: its name, the card it belongs to, its line in the box 0 to 1, filled or not, its rulers. */
    struct Large
    {
        juce::String name, card;
        juce::Path line;
        bool fill = false;
        std::vector<Mark> x, y;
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
            fine with Shift. A drag across the step bars names the bar under the pointer. Empty, or why it was refused. */
        juce::String drag(const juce::String& key, const juce::String& handle, float x, float y, bool fine, const juce::String& phase);
        /** The page's double-click: the handle's settings to their defaults (a bar and a band's gain to 0), one undo step. */
        juce::String reset(const juce::String& key, const juce::String& handle);
        /** The page's wheel on a handle that has one (an EQ band's Width): `steps` notches, up narrower; notches close
            together one undo step. */
        juce::String wheel(const juce::String& key, const juce::String& handle, float steps);
        /** The page went: a drag on ends, its gestures with it. */
        void letGo();

    private:
        struct Target;
        struct Held;
        [[nodiscard]] Target targetOf(const juce::String& key) const;
        [[nodiscard]] screens::Envelope envelopeNow(const Target&) const;
        void place(const Target&, const juce::String& handle, juce::Point<float> at);
        void touch(const juce::String& id, float normalised);
        void endTouches();

        SynthAudioProcessor& synth;
        Hand hand;
        std::unique_ptr<Held> held;
        std::set<juce::String> touched;
    };
}
