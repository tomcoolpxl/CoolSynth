#pragma once

#include <array>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "interface/ModRoutings.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PictureEdit.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/TopLayout.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/Lfo.h"
#include "ui/controls/Knob.h"

/*
    The source strip and the modulator row (D375, WP08's second part, D382, D386): under a layer tab's effects row.

    The strip, since 0.10.0 WP29's modulation lane: its upright label, the chips of the sources in use and Env 1, each a
    well that draws in its family's colour what its source really does: an envelope its shape with a mark
    where it is now, an LFO one cycle of its wave with a mark at its phase, the step sequencer its sixteen steps with the
    playing one lit, everything else a line at its value now. "+ Add modulator" shows another. A click chooses a source;
    the chosen chip is filled in its colour with a 2 px edge in it.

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
        [[nodiscard]] const Source* find(const juce::String& key);
        /** A source's settings as its settings card (the modulator row) stands them for layer 0 or 1: the drawn ones
            first (their count into `drawn`), then the rest; none for a source with nothing to set. The web UI trial's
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
            layer's kept keys go when `loadsMade` moved on (SynthAudioProcessor::loadsMade). The panel's strip and the web
            trial's link keep one each. */
        struct Kept
        {
            std::array<std::set<juce::String>, 2> keys;
            std::uint32_t loads = 0;
        };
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
        /** 0.35.0: a modulator's picture as the modulator row draws it, in `area` (a big screen's, Rack.cpp), from the
            layer's settings; its family's colour, an envelope filled under. */
        void paintPicture(juce::Graphics&, const kit::Skin&, const Source&, juce::AudioProcessorValueTreeState&, int layer, double bpm, juce::Rectangle<float> area);
    }

    /** The source strip, WP29's modulation lane (0.10.0): a section with one kept image (the lane, its upright label, the
        chips' wells and names, the "+ Add modulator" tile); each chip a component that paints its shape, with its mark a
        component of its own. The chips: Env 1 and the sources the layer in view uses, with those whose last routing
        went and those "+ Add modulator" showed kept until the next load (WP28); the chosen one is one of them, else the
        first (0.11.0 repair: a stored choice not in use gets no chip). The modulator row's
        panel lies over the lane under them, a section of its own. */
    class SourceStrip final : public Section
    {
    public:
        SourceStrip(Context, Rack&);
        ~SourceStrip() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;

        /** The lane at `top` in the section, `laneHeight` high (Rack::Measures), its chips on its lines. */
        void place(float top, float laneHeight);
        /** The live record: the marks move. `follower`: the layer's envelope follower (0.27.0). */
        void showLive(const coolsynth::synth::v3::LiveLayer&, float follower = 0.0f);
        [[nodiscard]] juce::String says() const;

        class Chip;
        class AddTile;
        [[nodiscard]] juce::Component& chip(int i);
        /** The nineteen, shown or not (sources::all()'s order). */
        [[nodiscard]] int chipCount() const noexcept { return static_cast<int>(chips.size()); }
        [[nodiscard]] bool used(int i) const;
        /** True when the chip of sources::all()[i] is in the lane now. */
        [[nodiscard]] bool shown(int i) const;
        /** The keys of the chips in the lane, in its order. */
        [[nodiscard]] const juce::StringArray& shownKeys() const noexcept { return shownNow; }
        /** The "+ Add modulator" tile (hidden while every source has its chip). */
        [[nodiscard]] juce::Component& addTile();
        /** Where a chip's mark is drawn now, in the strip, or none: for tests. */
        [[nodiscard]] std::optional<juce::Rectangle<int>> markArea(int i) const;

        /** "+ Add modulator"'s pick (WP29): the source's chip shown, kept until the next load, and chosen; no routing. */
        void addSource(const juce::String& key);
        /** Delete's (0.33.0): the source's chip no longer kept; it goes once nothing uses it. */
        void dropSource(const juce::String& key);
        /** Whether the source has a chip in the lane now. */
        [[nodiscard]] bool shows(const juce::String& key) const { return shownNow.contains(key); }
        /** The sources without a chip, lettered, by "+ Add modulator"'s groups. */
        [[nodiscard]] juce::StringArray addable() const;
        /** "+ Add modulator"'s menu at its tile: the four groups, the sources without a chip (`source.add.menu`). */
        void showAddMenu();

        // 0.15.0 (WP40, the designer's board): the lane 158 from x 16, 1248 wide; the tiles from 44 (28 in), 6 under the
        // lane's top, 44 high, 104 wide and 6 apart, narrowing to 88 where they and the 150 wide "+ Add modulator" would
        // pass the lane's 1216 of room; past that a second line 50 lower. A tile's picture 16 high 5 under its top, 7 in;
        // its name 12 high 27 under it.
        // 0.25.0 (D604): on the designer's content, 20 to 1260 (TopLayout.h): the lane 1240 wide, the tiles from 48, their
        // room 1208
        static constexpr float laneX = topLayout::left, laneWidth = topLayout::right - topLayout::left, labelX = laneX + 4.0f, labelWidth = 16.0f;
        static constexpr float stripWidth = 22.0f; // WP37: the name strip joined to the lane, 20 to 42, the lane's height
        static constexpr float chipsX = laneX + 28.0f, room = laneWidth - 32.0f, chipWidth = 104.0f, chipMin = 88.0f, chipGap = 6.0f, chipHeight = 44.0f;
        static constexpr float addWidth = 150.0f, lineStep = 50.0f, chipPad = 4.0f; // 0.34.0 (D666): 4 (6 before)
        // 0.29.0 (the designer's note of 20 December, item 11): the eye button, a square as high as the tiles at the
        // start of their row (his 44 by 44); the tiles 6 after it, their room 50 less
        static constexpr float eyeSize = chipHeight, tilesX = chipsX + eyeSize + chipGap, tilesRoom = room - eyeSize - chipGap;
        /** The eye button: hides or shows the chosen modulator's card (the view's modulatorRowFolded). */
        [[nodiscard]] juce::Component& eyeButton();
        /** True while the card is hidden: the eye struck through, its arrow down, only the tile row in the lane. */
        [[nodiscard]] bool cardHidden() const;
        /** The chips' width and how many go on a line, for `count` chips (WP29's modLane()). */
        [[nodiscard]] static float chipWidthFor(int count);
        [[nodiscard]] static int perLineFor(int count);
        /** The lines `count` chips take: 2 past 11 (WP29). */
        [[nodiscard]] static int linesFor(int count) { return count > perLineFor(count) ? 2 : 1; }

        /** The chips as one radio group (WP12): only the chosen chip, else the first shown, takes Tab. */
        void rove();
        /** The shown chip `by` places from `from`, round; -1000 and 1000 the ends. */
        [[nodiscard]] Chip* chipBeside(const Chip& from, int by);

    private:
        friend class Chip;
        friend class AddTile;
        class EyeButton;
        /** Reads which sources the layer uses and their settings, which chips show and where; true when the kept image
            must be made again. */
        bool refresh();
        /** The shown chips and the tile placed on the lane's lines; their names in the map. */
        void arrange();

        Rack& rack;
        std::vector<std::unique_ptr<Chip>> chips;
        std::unique_ptr<AddTile> adder;
        std::unique_ptr<EyeButton> eye;                   // 0.29.0: drawn in the kept image, this takes its clicks
        coolsynth::synth::v3::LiveLayer lastLive {};
        float lastFollower = 0.0f;
        float top = 4.0f, laneHeight = 170.0f;
        std::vector<bool> shownUsed;
        juce::String shownChosen;
        int shownLayer = -1;
        juce::StringArray shownNow;                       // the keys of the chips in the lane
        sources::Kept kept;                               // per layer: used, or added, since the last load (WP28)
        juce::Rectangle<float> addArea;                   // the tile, in the strip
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
        void showLive(const coolsynth::synth::v3::LiveLayer&, float follower = 0.0f);
        [[nodiscard]] juce::String says() const;
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** The source it shows, or none. */
        [[nodiscard]] const sources::Source* source() const noexcept { return shown; }
        /** A right click on its plate, off its knobs: the modulator row's menu (WP11). */
        void mouseUp(const juce::MouseEvent&) override;
        /** The name column's lines as lettered (its name, what it moves, the sentence) and the plate, in the section:
            for tests. */
        [[nodiscard]] juce::Rectangle<float> whoArea() const;
        /** What it moves and the sentence where they are lettered: on the head line after the name for a card without
            knobs, else in a column after the last knob, clear of the dials (0.15.0); in the section, for tests. */
        [[nodiscard]] juce::Rectangle<float> wordsArea() const;
        [[nodiscard]] juce::Rectangle<float> plateArea() const { return { plateX, top, cardWidth, plateHeight }; }
        [[nodiscard]] int whoLines() const { return 1 + movesWords.size() + sayWords.size(); }
        /** The sentence under the name ("Follows a layer's loudness."), or empty: for tests. */
        [[nodiscard]] juce::String sentence() const { return sayWords.joinIntoString(" "); }

        class Picture;
        class Steps;
        class Spot;

        // 0.15.0 (WP40, the designer's board): the section lies over the modulation lane from the label's right edge (38
        // on the board) to the lane's; one settings card for the chosen tile at the tiles' x 44, 96 high, as wide as
        // what it holds (at most the lane's 1216 of room), 8 round. In the card: the fold's triangle 9 in, the name (and
        // what it moves, without knobs; else after them) on the head line, its middle 14 down; the picture 104 by 44 at
        // 9, 26; the knobs' boxes 52 wide from 127, 54 apart, their dials 44 across 10 down; between the drawn settings and the rest a hair line in 17
        // (the knobs after it 15 further on); the step sequencer's 16 bars 22 wide, 3 apart, from 9, 24 down, 70 high
        // with their numbers. A switch (Sync, Retrigger, One shot) a pill 14 by 38 in a knob's place.
        // 0.25.0 (D604): the section from 42 and the card at the tiles' 48, at most 1208 wide (the lane's room)
        static constexpr float boardX = SourceStrip::laneX + SourceStrip::stripWidth; // the section's left on the board (WP37: from the joined strip's right, 42)
        // 0.34.0 (D666): the card 94 (96 before)
        static constexpr float plateHeight = 94.0f, foldHeight = 24.0f, plateX = SourceStrip::chipsX - boardX, plateWidth = SourceStrip::room;
        static constexpr float contentX = plateX + 9.0f, headMiddle = 14.0f, whoWidth = 104.0f;
        static constexpr float pictureX = 0.0f, pictureTop = 26.0f, pictureWidth = 104.0f, pictureHeight = 44.0f;
        static constexpr float knobsX = 127.0f - 9.0f, knobStep = 54.0f, sepShift = 15.0f, knobTop = 10.0f, rightPad = 9.0f;
        static constexpr float stepsTop = 24.0f, stepsHeight = 70.0f, stepsWidth = 397.0f, stepKnobsX = stepsWidth + 17.0f;
        // 0.16.0: the Matrix button under the picture (his 74.5; 4 under it, as Fold under a card's picture)
        static constexpr float matrixTop = 74.0f, matrixWidth = 104.0f, matrixHeight = 14.0f;
        /** The Matrix button in the section, for tests; empty while hidden. */
        [[nodiscard]] juce::Rectangle<int> matrixArea() const;
        /** 0.28.0 (D630, the owner's "Lit button goes back"): on the Matrix tab the button is lit and goes back to the
            layer tab last in view; elsewhere it reads "Matrix" and opens the Matrix tab. Its state and words, for tests. */
        [[nodiscard]] bool matrixLit() const;
        [[nodiscard]] juce::String matrixWords() const;

        // 0.18.1 (the designer's cs-amount): the amount bar 68 wide 1 before where the knobs started (his 126 on the card),
        // its track 4 in from each side, 6 high, 18 under the knobs' top, the tick 2 by 12 in its middle; the target's name
        // and the value under it on the knobs' name and value lines, in its 80 (his 6 past each side); his hair line 78.5
        // after its left (204.5 on the card, 204 on a whole pixel), the knobs 103 further on (his first box at 229.75, 230 here)
        static constexpr float amountWidth = 68.0f, amountTrackInset = 4.0f, amountTrackTop = 18.0f, amountTrackHeight = 6.0f;
        static constexpr float amountWordsOver = 6.0f, amountSepAt = 78.0f, amountShift = 103.0f; // on whole pixels (D406)
        class Amount;
        /** The modulations its bar can show: the layer's matrix rows and effect routes from the source, in the Matrix's
            order; the fixed connections have no amount to set. */
        [[nodiscard]] const std::vector<coolsynth::ui::RoutingRow>& amountRows() const noexcept { return barRows; }
        /** The one the bar shows (an index into amountRows), -1 with none. */
        [[nodiscard]] int amountShown() const noexcept { return barShown; }
        /** Shows modulation `index` of amountRows on the bar: a view setting, kept per layer and source, not saved. */
        void showAmountOf(int index);
        /** The bar's words as lettered, for tests: the name (or the empty bar's word) and the value. */
        [[nodiscard]] juce::String amountNameLettered() const;
        [[nodiscard]] juce::String amountValueText() const;
        /** The bar's track, its name's and its value's lettered boxes, in the section; empty while hidden. For tests. */
        [[nodiscard]] juce::Rectangle<float> amountTrackArea() const;
        [[nodiscard]] juce::Rectangle<float> amountNameArea() const;
        [[nodiscard]] juce::Rectangle<float> amountValueArea() const;
        /** A target's name as the bar letters it, fitted to its room (`menu`: a choice's triangle after it): the font
            made smaller down to 8, then the setting alone. For tests. */
        [[nodiscard]] static std::pair<juce::String, juce::Font> fitAmountName(const juce::String& target, const juce::String& setting, bool menu);

    private:
        bool refresh(bool force);
        void layOutParts();
        [[nodiscard]] float knobX(int i) const; // a knob's .kb left in the section

        Rack& rack;
        const sources::Source* shown = nullptr;
        int shownLayer = -1;
        int skinShown = -1; // the skin's revision its knobs were bound under (0.11.0 repair: bound again on another look)
        float top = 0.0f;
        float cardWidth = plateWidth; // 0.15.0: as wide as what the card holds (layOutParts)
        bool folded = false;
        coolsynth::synth::v3::LiveLayer lastLive {};
        float lastFollower = 0.0f;
        /** The head line's words after the name: what it moves and the sentence, one line. */
        [[nodiscard]] juce::String headWords() const;
        /** With knobs on the card the words go after the last knob's box, 15 on, in two lines (what it moves, the
            sentence) centred down the picture's 44: the dials reach up into the head line. */
        [[nodiscard]] bool wordsAfterKnobs() const;
        [[nodiscard]] float wordsColumnX() const;
        /** The card's width for what it holds now (cardWidth). */
        void fitCard();
        std::vector<mainKnobs::Setting> settings; // in the row's order
        int drawnCount = 0;                       // the ones the window drawing shows first, before the thin line
        juce::StringArray movesWords, sayWords;   // the lines under the name, as lettered
        juce::String movesText;
        std::vector<std::unique_ptr<coolsynth::controls::Knob>> pool;
        std::vector<std::unique_ptr<Spot>> names;
        std::unique_ptr<Picture> picture;
        std::unique_ptr<Steps> steps;
        std::unique_ptr<Spot> arrow, foldLine; // arrow: since 0.25.0 the name on the head line (it folds the row)
        /** 0.25.0 (D604, the designer's card head): the power dot before the name, 12 across in the source's colour;
            lit while the source moves something in the layer (a Matrix row, an effect route or a fixed connection, not
            bypassed). Read only: the engine has no switch for a modulator. "modrow.dot" in the map. */
        std::unique_ptr<juce::Component> powerDot;
        [[nodiscard]] bool sourceMoves() const;
        /** 0.16.0 (the designer's board): the Matrix button, 104 by 14 under the picture at 9, 74; on the step
            sequencer's card, whose bars stand in the picture's place, on the head line 10 after the name. It opens the
            Matrix tab at the source, as a knob's box's "Show in the matrix" does: its first routing in the layer
            selected (one the player made before one the engine always makes), none: the tab only. */
        std::unique_ptr<Spot> matrix;
        std::unique_ptr<Spot> stepOpen; // 0.35.0: the Step Seq's "›" after Matrix: its big screen ("modrow.step.open")
        void showInMatrix();
        // 0.18.1: the amount bar, its name (a menu with several modulations), what it can show
        std::unique_ptr<Amount> amount;
        std::unique_ptr<Spot> amountName;
        std::vector<coolsynth::ui::RoutingRow> barRows;
        int barShown = -1;
        juce::String barKey; // the rows it can show, to see them change
        /** The bar's column (0.22.0, D591): every card but Pitch bend's, whose card has its Range knob only. The bar shows
            in it while the source has a Matrix connection or an effect route; with none, the "not used" words. */
        [[nodiscard]] bool hasAmount() const noexcept { return shown != nullptr && shown->key != "bend"; }
        /** The "not used" words in the bar's column, empty while the bar shows. */
        [[nodiscard]] juce::StringArray unusedWords() const;
        [[nodiscard]] float amountLeft() const; // the bar's left in the section
        [[nodiscard]] juce::String amountKeyOf() const; // the view's key: "A glfo1"
        void readAmountRows();
        void placeAmount();
        void showAmountMenu();
        int used = 0;
        // WP09: each knob's count "+N", its spot and where it is lettered
        std::vector<std::unique_ptr<Spot>> counts;
        std::vector<std::optional<juce::Rectangle<float>>> countAt;
        std::vector<int> countShown;
        bool placeCounts();

        // 0.33.0 (D661): an LFO's drawn shape edited on its picture while its handles are 8 px apart, else a click
        // opens its big screen
        std::unique_ptr<pictureEdit::LfoEditor> lfoEdit;
        juce::String lfoEditPrefix;
        void placeLfoEditor(bool on);

    public:
        /** 0.33.0: the LFO picture's editor (modrow.picture), none for another source. */
        [[nodiscard]] pictureEdit::LfoEditor* lfoPicture() const noexcept { return lfoEdit.get(); }
        /** The live pass on its knobs (WP09): LFO 1 and 2 Rate's value in use, from the frame. */
        void showKnobsLive(const coolsynth::synth::v3::LiveFrame&);
    };
}
