#pragma once

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Screens.h"
#include "synth/v3/LiveTap.h"
#include "ui/controls/Knob.h"

/*
    The source strip and the modulator row (D375, WP08's second part, D382, D386): under a layer tab's effects row.

    The strip (coolsynth-etched-chips.html, "Way B"): its label, then nineteen chips in two lines, ten and nine, each a
    chip of the kit in its family's colour that draws what its source really does: an envelope its shape with a mark
    where it is now, an LFO one cycle of its wave with a mark at its phase, the step sequencer its sixteen steps with the
    playing one lit, everything else a line at its value now. A source that moves nothing in the layer in view has the
    drawing's "off" look. A click chooses a source; the chosen chip has the drawing's outline.

    The modulator row (coolsynth-etched-modrow.html): the chosen source's name and what it moves, its picture 340 wide
    (the chip's, large), then every one of its settings as a card's knobs in one line, the drawn ones first; the step
    sequencer's sixteen bars to drag; a source with nothing to set says so. It folds to its line from its arrow.

    The chips' and the picture's shapes are their components' own paint, repainted when their settings change; the
    marks are small components of their own that move, so a moving mark never repaints a chip whole. Message thread.
*/
namespace coolsynth::panel
{
    class Rack;

    namespace sources
    {
        enum class Kind { envelope, globalEnvelope, lfo, globalLfo, step, chaos, level };
        enum class Family { envelope, lfo, hands };

        /** One source of the strip, in the page's order. */
        struct Source
        {
            juce::String key;    // its view state's and its name's word: "env1", "glfo2", "velocity"
            juce::String name;   // as the chip letters it: "Global LFO 1"
            int id = 0;          // the engine's ModSource
            Kind kind = Kind::level;
            Family family = Family::hands;
            bool bothWays = false; // its value goes from -1 to 1 (the engine's range), else 0 to 1
            int index = 0;       // an envelope's 1 to 3; an LFO's 0 or 1
        };

        /** The nineteen: the engine's sources without the macros (the Play strip's knobs) and MPE Pressure and Slide
            (D382), in the chips page's order. */
        [[nodiscard]] const std::vector<Source>& all();
        [[nodiscard]] const Source* find(const juce::String& key);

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
        /** The mark from the live record's layer, in the same box. */
        [[nodiscard]] Mark markOf(const Source&, const Settings&, const coolsynth::synth::v3::LiveLayer&, float width);
    }

    /** The source strip: a section with one kept image (its label, the chips' plates, edges, names, the outline of the
        chosen one); each chip a component that paints its shape, with its mark a component of its own. */
    class SourceStrip final : public Section
    {
    public:
        SourceStrip(Context, Rack&);
        ~SourceStrip() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;

        /** The strip's two lines at `top` in the section (above it: room for the outline). */
        void place(float top);
        /** The live record: the marks move. */
        void showLive(const coolsynth::synth::v3::LiveLayer&);
        [[nodiscard]] juce::String says() const;

        class Chip;
        [[nodiscard]] juce::Component& chip(int i);
        [[nodiscard]] int chipCount() const noexcept { return static_cast<int>(chips.size()); }
        [[nodiscard]] bool used(int i) const;
        /** Where a chip's mark is drawn now, in the strip, or none: for tests. */
        [[nodiscard]] std::optional<juce::Rectangle<int>> markArea(int i) const;

        // The chips page's "Way B" (build/wp08-measure/): from 73, 113.59 wide, 6 apart, ten on the first line; the
        // second 64 below; a chip 58 high, its picture 40 inside its edge, its name 10 high 42 from its top.
        // On the rack's lines (D406): from 71 to 1263, whole widths, eight of 114 and the last two of 113, 6 apart.
        static constexpr float firstX = 71.0f, chipGap = 6.0f, chipHeight = 58.0f, lineStep = 64.0f, stripHeight = 122.0f;
        static constexpr float room = 1192.0f;
        static constexpr float chosenFill = 0.26f; // Fresh's chosen chip fill (WP27 pick 2 A); the look's own is Palette::chosenFill (WP29)
        [[nodiscard]] static float chipWidth(int column) { return column < 8 ? 114.0f : 113.0f; }
        [[nodiscard]] static float chipX(int column) { return firstX + (114.0f + chipGap) * static_cast<float>(std::min(column, 8)) + (113.0f + chipGap) * static_cast<float>(std::max(0, column - 8)); }

        /** The chips as one radio group (WP12): only the chosen chip, else the first shown, takes Tab. */
        void rove();
        /** The shown chip `by` places from `from`, round; -1000 and 1000 the ends. */
        [[nodiscard]] Chip* chipBeside(const Chip& from, int by);

    private:
        friend class Chip;
        /** Reads which sources the layer uses and their settings; true when the kept image must be made again. */
        bool refresh();

        Rack& rack;
        std::vector<std::unique_ptr<Chip>> chips;
        coolsynth::synth::v3::LiveLayer lastLive {};
        float top = 4.0f;
        std::vector<bool> shownUsed;
        juce::String shownChosen;
        int shownLayer = -1;
    };

    /** The modulator row: the chosen source's plate, or its line when folded. */
    class ModulatorRow final : public Section
    {
    public:
        ModulatorRow(Context, Rack&);
        ~ModulatorRow() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;

        /** The plate at `top` in the section, 110 high, or its line when folded. */
        void place(float top, bool folded);
        void showLive(const coolsynth::synth::v3::LiveLayer&);
        [[nodiscard]] juce::String says() const;
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** The source it shows, or none. */
        [[nodiscard]] const sources::Source* source() const noexcept { return shown; }
        /** A right click on its plate, off its knobs: the modulator row's menu (WP11). */
        void mouseUp(const juce::MouseEvent&) override;
        /** The name column's lines as lettered (its name, what it moves, the sentence) and the plate, in the section:
            for tests. */
        [[nodiscard]] juce::Rectangle<float> whoArea() const;
        [[nodiscard]] juce::Rectangle<float> plateArea() const { return { 17.0f, top, 1246.0f, plateHeight }; }
        [[nodiscard]] int whoLines() const { return 1 + movesWords.size() + sayWords.size(); }

        class Picture;
        class Steps;
        class Spot;

        // The modulator row's page, measured (build/wp08-measure/): the plate's edge 1 and padding 8 by 10; in its
        // content, the name column 118 wide, the picture 340 by 92 at 132, the knobs from 486, 52 apart, a knob's .kb 48;
        // the thin line between the drawn settings and the rest 1 wide with 4 each side, so the knobs after it are 13
        // further on; the step sequencer's bars 22 wide, 3 apart, in the picture's place.
        static constexpr float plateHeight = 110.0f, foldHeight = 24.0f;
        static constexpr float contentX = 28.0f, whoWidth = 118.0f, pictureX = 132.0f, pictureWidth = 340.0f, pictureHeight = 92.0f;
        static constexpr float knobsX = 486.0f, knobStep = 52.0f, sepShift = 13.0f;

    private:
        bool refresh(bool force);
        void layOutParts();
        [[nodiscard]] float knobX(int i) const; // a knob's .kb left in the section

        Rack& rack;
        const sources::Source* shown = nullptr;
        int shownLayer = -1;
        float top = 0.0f;
        bool folded = false;
        coolsynth::synth::v3::LiveLayer lastLive {};
        std::vector<mainKnobs::Setting> settings; // in the row's order
        int drawnCount = 0;                       // the ones the window drawing shows first, before the thin line
        juce::StringArray movesWords, sayWords;   // the lines under the name, as lettered
        juce::String movesText;
        std::vector<std::unique_ptr<coolsynth::controls::Knob>> pool;
        std::vector<std::unique_ptr<Spot>> names;
        std::unique_ptr<Picture> picture;
        std::unique_ptr<Steps> steps;
        std::unique_ptr<Spot> arrow, foldLine;
        int used = 0;
        // WP09: each knob's count "+N", its spot and where it is lettered
        std::vector<std::unique_ptr<Spot>> counts;
        std::vector<std::optional<juce::Rectangle<float>>> countAt;
        std::vector<int> countShown;
        bool placeCounts();

    public:
        /** The live pass on its knobs (WP09): LFO 1 and 2 Rate's value in use, from the frame. */
        void showKnobsLive(const coolsynth::synth::v3::LiveFrame&);
    };
}
