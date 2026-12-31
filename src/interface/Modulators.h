#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/CardSettings.h"
#include "interface/ModRoutings.h"
#include "interface/Pictures.h"
#include "interface/ViewState.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/Lfo.h"

/*
    The modulators (the sources of modulation the interface shows as tiles): which there are, their settings card, the
    tiles a layer's lane shows, and their pictures' shapes and marks as data. Served by the web editor's link
    (LinkBridge), as the old panel's source strip drew them. No drawing here.
*/
namespace coolsynth::ui::sources
{
    enum class Kind { envelope, globalEnvelope, lfo, globalLfo, step, chaos, level, follower }; // follower 0.27.0
    enum class Family { envelope, lfo, hands };

    /** One source of the strip, in the page's order. */
    struct Source
    {
        juce::String key;    // its view state's and its name's word: "env1", "glfo2", "velocity"
        juce::String name;   // as the chip letters it: "Layer LFO 1" (0.16.0, the designer's name for the engine's global LFO 1)
        int id = 0;          // the engine's ModSource
        Kind kind = Kind::level;
        Family family = Family::hands;
        bool bothWays = false; // its value goes from -1 to 1 (the engine's range), else 0 to 1
        int index = 0;       // an envelope's 1 to 3; an LFO's 0 or 1
    };

    /** The nineteen: the engine's sources without the macros (the Play strip's knobs) and MPE Pressure and Slide
        (D382), in the chips page's order. */
    [[nodiscard]] const std::vector<Source>& all();
    /** Whether a source (the engine's ModSource) is offered for a route: one the engine does not feed is not (D722).
        The one rule for every menu of sources (routes::sourceGroups) and for a new route (ModRoutings::reach). A saved
        route from one that is not offered stays, with its name. */
    [[nodiscard]] bool offered(int source);
    [[nodiscard]] const Source* find(const juce::String& key);
    /** A source's settings as its settings card (the modulator row) stands them for layer 0 or 1: the drawn ones
        first (their count into `drawn`), then the rest; none for a source with nothing to set. The web page's
        link reads the same list. */
    [[nodiscard]] std::vector<mainKnobs::Setting> cardSettings(const Source&, int layer, int* drawn = nullptr);
    /** Its name as the chip and the menu letter it (WP29, sentence case): "Global env", "Step seq", "Mod wheel";
        the source's own `name` stays what a screen reader and the MCP say. */
    [[nodiscard]] juce::String lettered(const Source&);
    /** The "+ Add modulator" menu's four groups (WP28, WP29's MOD_GROUPS, the knob menu's "Modulate with ›"): their
        heads and their sources' keys, in the page's order. */
    struct Group
    {
        juce::String head;
        juce::StringArray keys;
    };
    [[nodiscard]] const std::vector<Group>& groups();

    /** The sources a layer uses (WP28): a routing of the layer with the source, a destination and an amount, the
        built-in ones included (ModRoutings::rows); their ids. */
    [[nodiscard]] std::set<int> usedIn(coolsynth::ui::ModRoutings&, int layer);
    /** The tiles a layer's lane shows (WP28): the sources it uses and those kept since the last load (a routing gone,
        or added by "+ Add modulator"), never Env 1 and Env 2 (their cards are Amp EG and EG); in all()'s order. Each
        layer's kept keys go when `loadsMade` moved on (SynthAudioProcessor::loadsMade). Every editor reads the view
        state's one record (ViewState::keptTiles). */
    using Kept = KeptTiles;
    [[nodiscard]] juce::StringArray tilesOf(Kept&, const std::set<int>& used, int layer, std::uint32_t loadsMade);
    /** "+ Add modulator"'s groups less the sources with a tile (`shown`) and Env 1 and Env 2; a group left with none
        left out. */
    [[nodiscard]] std::vector<Group> addableBesides(const juce::StringArray& shown);
    /** What the modulator card says in its amount bar's place while the source has no Matrix connection and no effect
        route (0.22.0, D591): Velocity and the Mod wheel move what their knobs say all the same; none for Pitch bend,
        whose card has no bar. */
    [[nodiscard]] juce::StringArray idleWords(const Source&);

    /** What a picture draws, in a box `width` wide and 40 high (the chip's own measures; the modulator row's picture
        is the same stretched to its height). */
    struct Shape
    {
        juce::Path line;
        bool midLine = false;          // the dashed middle of a source that goes both ways
        std::vector<float> steps;      // the step sequencer's sixteen, -1 to 1
        float stepWidth = 0.0f;
        int stepsPlayed = 16;          // its Length: the steps from here on are not played, drawn pale (0.9.7)
        // WP24's marks (0.9.7): an envelope's Loop as a 1 px line, its One Shot's skipped sustain dashed 3 and 3; an
        // envelope's whole outline for the fill under it, where its line leaves the sustain to those
        juce::Path thin, dashed, under;
        bool operator==(const Shape& o) const
        {
            return line == o.line && midLine == o.midLine && steps == o.steps && stepWidth == o.stepWidth && stepsPlayed == o.stepsPlayed
                   && thin == o.thin && dashed == o.dashed && under == o.under;
        }
    };

    /** Where the mark is now: none, a dot on the shape, a line at a value (from `from` to `to` across), or the lit step. */
    struct Mark
    {
        enum class Type { none, dot, line, step } type = Type::none;
        juce::Point<float> at;   // a dot's middle; a line's left end
        float to = 0.0f;         // a line's right end's x
        int step = -1;
        bool operator==(const Mark&) const = default;
    };

    /** The settings a picture is drawn from, read from the parameters of the layer in view. */
    struct Settings
    {
        screens::Envelope envelope;         // in its units (D397: the real times and curves)
        int lfoShape = 0;                   // the engine's LfoShape
        // an LFO's Delay and Fade In in seconds, its cycle's length in seconds (its rate, or its division at the
        // tempo), its One Shot (0.9.7, WP24's marks)
        float lfoDelay = 0.0f, lfoFade = 0.0f, lfoCycle = 1.0f;
        bool lfoOneShot = false;
        coolsynth::synth::v3::LfoDrawnShape lfoDrawn; // 0.33.0: the drawn shape, prepared, read while the Shape is Drawn
        std::array<float, 16> steps {};
        int stepLength = 16;
        bool operator==(const Settings&) const = default;
    };
    /** `bpm`: the tempo a synced LFO's division is played at. */
    [[nodiscard]] Settings settingsOf(juce::AudioProcessorValueTreeState&, const Source&, int layer, double bpm = 120.0);

    /** The shape, in a box `width` by 40: an envelope by screens::envelope (the chips page's rule, D397); one cycle
        of an LFO whose settings fix its shape; the sixteen steps from the middle; else nothing (a line at the value
        now is the mark). */
    [[nodiscard]] Shape shapeOf(const Source&, const Settings&, float width);
    /** True when a source draws a line at its value now (no shape its settings fix). */
    [[nodiscard]] bool drawsLevel(const Source&, const Settings&);
    /** The mark from the live record's layer, in the same box; `follower`: the layer's envelope follower now (0.27.0,
        LiveFrame::followers, outside the layer's record). */
    [[nodiscard]] Mark markOf(const Source&, const Settings&, const coolsynth::synth::v3::LiveLayer&, float width, float follower = 0.0f);

    /** An LFO's picture across time (0.9.7, WP24's marks): with a Delay or a Fade In, one time scale, the delay flat
        at the middle, the fade growing, then one whole cycle; with One Shot, its cycle in the first 88 of 104 (85 %),
        then held at its end value to a 2 px stop bar. `cycleX0` to `cycleX1`: the whole cycle the mark rides. */
    struct LfoTime
    {
        bool marked = false;
        float seconds = 1.0f, end = 0.0f, cycleX0 = 0.0f, cycleX1 = 0.0f;
        [[nodiscard]] float x(float t, float x0) const { return x0 + (end - x0) * t / seconds; }
    };

    [[nodiscard]] LfoTime lfoTimeOf(const Settings&, float x0, float x1);

    /** A picture's box, 40 high (the chip's .chip svg inside its 1 px edge): its top, its foot and its middle. */
    inline constexpr float pictureTop = 6.0f, pictureFoot = 36.0f, pictureMiddle = 20.0f, pictureHeight = 40.0f;
    /** The step sequencer's picture (shapeOf's): its line from `pictureInset` to the width less it, the steps played
        side by side across it, a level of 1 `stepSwing` over the middle. stepX: where step i (0-based) of `count` starts
        (i = count: the last one's end); stepY: a level's height, stepLevelAt it turned round (-1 to 1). Where the step
        bars on its card are dragged too (PictureEdit.h). */
    inline constexpr float pictureInset = 4.0f, stepSwing = 14.0f;
    [[nodiscard]] inline float stepX(int i, int count, float width)
    {
        return pictureInset + (width - 2.0f * pictureInset) * static_cast<float>(i) / static_cast<float>(std::max(1, count));
    }
    [[nodiscard]] inline float stepY(float level) { return pictureMiddle - level * stepSwing; }
    [[nodiscard]] inline float stepLevelAt(float y) { return juce::jlimit(-1.0f, 1.0f, (pictureMiddle - y) / stepSwing); }
    /** A drop's amount on a setting at `value` (0 to 1 of its travel) from `source` (the engine's ModSource), WP15's
        polish: +25 % of the range; where less than 25 % is left above the value and the source runs one way, -25 %, so
        its swing is never cut at the top. */
    [[nodiscard]] float dropAmount(float value, int source);
    /** An LFO's name in its parameters' ids: "lfo1", "glfo2". */
    [[nodiscard]] juce::String lfoName(const Source&);
}

