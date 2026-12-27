#pragma once

#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "interface/ModRoutings.h"
#include "interface/SlotClipboard.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PictureEdit.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The rack (D375, WP06, WP29's lanes, coolsynth-redesign-r1.html): a layer tab's cards under the open lid. Three
    lanes, each a section with one kept image: Sources (G1 to G3) with the Amp card in its right-hand column, Filters
    (P1 to P3) with the Notes card, and the effects: the layer's I1 to I6 in a left lane, the master's F1 to F6 in a lane
    of their own under Filter env (WP38), the two folding to one line. Only loaded modules are drawn, packed left, each ending
    group with its "+" (the type menu at the "+"); a slot keeps its place, its parameters and its names. A card is
    84 + 54 per knob (WP36), the lane's rule giving every card of a lane the same knob count and turning the effect touched
    longest ago very narrow when even one knob each will not fit. A card has its type's name (its type list), a power
    dot (WP10), "N more", x (Clear), a little screen and its knobs (MainKnobs.h); compact, a grid of 4 bars; dragged by
    its head onto another card of its lane, the two slots swap (WP28). "N more" unfolds it over the lanes below as a
    section of its own; a knob's name opens its box (what moves it). Under the effects, the source strip and the
    modulator row (WP08, Sources.h).

    Every component is made once and kept: a card shows another type, a slot or another layer by being told so, and
    rows of the knob's box are hidden, never deleted, so nothing is deleted inside its own click. Message thread.
*/
namespace coolsynth::synth::v3 { struct LiveFrame; struct LiveMeters; }

namespace coolsynth::panel
{
    class Rack;
    class SourceStrip;
    class ModulatorRow;
    class DragLayer;

    /** A lane's cards (WP29, coolsynth-redesign-r1.html's sizeLane()): every card 84 + 54 per knob (WP36), the cards of a lane
        at one knob count, the most that fits and never more than a card's own places; while the lane is too narrow the
        card with the most knobs loses one from its right, its screen kept; when every card is at one knob, the card
        touched longest ago turns very narrow (58). The layer's effects and the master's are two lanes, each fitted in
        its own width (WP38). */
    namespace effectsRow
    {
        enum class Size { whole = 0, slim = 2 }; // slim: "very narrow"

        /** One filled card as the rule sees it, in lane order. */
        struct Cell
        {
            juce::String card;    // "A.I1", "M.F2": the view's card codes
            int places = 1;       // its settings: the most knobs it can show
            int startKnobs = 0;   // a kept card's knob count (Keep this size), 0 none
            bool startSlim = false; // very narrow by hand (its arrow) or kept so
            bool kept = false;      // Keep this size: shrinks only when no other card can
        };

        /** A card's size: its knobs, or very narrow; `tab`: its side tab (WP34), on a card that hides settings. */
        struct Fit
        {
            int knobs = 4;
            bool slim = false;
            bool tab = false;
            bool operator==(const Fit&) const = default;
        };

        // WP40 (the designer's board): 80 + 54 a knob + the side column's 21 (a hair line and 20), the cards 6 apart
        // 0.29.0 (the designer's note of 20 December, item 10): a folded card as wide as its picture and 8 each side, 68
        // (his twice the picture's left and its width; was 58, D545)
        inline constexpr float base = 80.0f, pitch = 54.0f, gap = 6.0f, slimWidth = 68.0f, tabWidth = 21.0f; // WP36: 54 a knob
        [[nodiscard]] inline float widthOf(const Fit& f)
        {
            return f.slim ? slimWidth : base + pitch * static_cast<float>(f.knobs) + (f.tab ? tabWidth : 0.0f);
        }
        /** The cards and the gaps between them. */
        [[nodiscard]] float widthOf(const std::vector<Fit>&);

        /** The lane's rule for `cells` in `space` (the cards and the 8 between each two). `order` holds every cell's
            index, the one to shrink or turn very narrow first among equals first (the effects: touched longest ago, D391;
            the Sources and Filters: the row's order). WP34: a card that hides settings keeps 14 for its side tab; a card
            showing all it has, or very narrow, gives it back. With pastEven (the effects lane; WP33 fork 1 A) the room
            left after the even share goes to the card showing the fewest knobs that still hides settings, a knob at a
            time (the most hidden, then the first in place order, among equals), until one does not fit. */
        [[nodiscard]] std::vector<Fit> fit(const std::vector<Cell>& cells, const std::vector<int>& order, float space, bool pastEven = false);
        /** 0.32.0 (D647): what fit does since. A row none of whose cards has a size (a sound just loaded): loadLayout,
            every card at four knobs, the last folding from the right while that does not fit, then from the left a knob
            more each in turn while there is room. Else hold: each card keeps its size (one new to the row at four
            knobs) and while the row is over the others step down in `order` (touched longest ago first; the last in it,
            the card touched last, only when nothing else can): a wide card to four knobs first, then one at four folds.
            pastEven is no longer read. */
        [[nodiscard]] std::vector<Fit> loadLayout(const std::vector<Cell>& cells, float space);
        [[nodiscard]] std::vector<Fit> hold(const std::vector<Cell>& cells, const std::vector<int>& order, float space);
        /** "3 knobs", "very narrow". */
        [[nodiscard]] juce::String word(const Fit&);
    }

    /** One setting's place on a card: as the card shows it, what moves it, and its words for the hint line. */
    struct Place
    {
        mainKnobs::Setting setting;
        juce::String where; // "A · G1 VA", "Master · F1 Delay"
    };

    /** A setting's words for the hint line, of the synth alone, so the panel's Rack and the web trial's link say the
        same: describe the line before the mouse's words ("A · Ladder · Cutoff: 12.0 kHz · mod: Warmth -35 %"); envMoves
        what Env 2 moves through a layer's Env knob ("Cutoff"); gainWords and ownFileWords a source slot's player's file
        words (Rack's members of the same names call them). */
    namespace settingWords
    {
        [[nodiscard]] juce::String describe(SynthAudioProcessor&, const Place&);
        [[nodiscard]] juce::String envMoves(SynthAudioProcessor&, int layer);
        [[nodiscard]] juce::String gainWords(SynthAudioProcessor&, const Place&);
        [[nodiscard]] juce::String ownFileWords(SynthAudioProcessor&, const Place&);
    }

    /** A card as it shows: its slot and what it holds. Compared on "look again"; a difference makes it anew. */
    struct CardView
    {
        juce::String code;              // "G1", "AMP" (Amp EG), "EG", "I3", "F2"
        juce::String owner;             // "A", "B", or "M" for a master effect
        int layer = 0;                  // the layer tab it shows on
        int section = -1, slot = -1;    // InterfaceModel's section and slot; -1 for the Amp and Notes cards
        juce::String typeId, typeName;  // the slot's type parameter and its type ("VA"); the Amp's "Env 1", the Notes' "Voices"
        juce::String label;             // its head's name (WP29): the type, numbered where its group holds two ("VA 2"); "Amp", "Notes"
        juce::String named;             // its name in words (0.11.0, WP34 bundle 3, names::nameOf): "VA 2", "Grain FX", "Source 2"
        bool empty = true;
        mainKnobs::Kind kind = mainKnobs::Kind::source;
        mainKnobs::Settings settings;
        int layerArp = -1;              // the Notes card's Arp switch (0.29.0; gone with 0.31.0's layer choice): always -1
        juce::String modulator;         // 0.35.0: the "MOD" card's modulator ("env3", "chaos"): a modulator's big screen
        [[nodiscard]] juce::String where() const;
        /** Its MCP name: "card.A.G1"; the Amp Env card "card.A.AMPEG" (WP34; its code stays "AMP"); a Layer lane card
            "layer.output", "layer.range", "layer.voices", "layer.layers" (0.34.0, D665: the lane shows one layer). */
        [[nodiscard]] juce::String nameBase() const
        {
            if (code == "MOD") // 0.35.0: a modulator's big screen, modrow.big.opened.*
                return "modrow.big";
            if (kind == mainKnobs::Kind::layer)
                return "layer." + code.toLowerCase();
            return "card." + owner + "." + (code == "AMP" ? juce::String("AMPEG") : code);
        }
        bool operator==(const CardView&) const = default;
    };

    /** A layer's Amp Env card (amp) or Filter Env card as the rack shows it (Rack::viewOf's), shared with the web
        trial's link so its picture's plan is the panel's. */
    [[nodiscard]] CardView envelopeCardView(int layer, bool amp);

    /** A card's little screen as data: which settings its picture reads and the line it draws from their values (the
        card's RackScreen draws by these, and the web trial's link serves the same picture from them). Message thread. */
    namespace cardScreen
    {
        enum class Drawing { none, wave, filter, delay, reverb, envelope, voices, type, layer, modulator };
        struct Plan
        {
            Drawing drawing = Drawing::none;
            int kind = 0;                // 0 a source, 1 a filter or shaper, 2 an effect (screens::pictureOf's)
            juce::String type;           // the card's type ("VA")
            std::vector<juce::String> ids; // the settings read, in order
            juce::StringArray names;     // their names, where the picture reads them by name
            int envelopeIndex = 0;       // the envelope drawn: 0 Env 1 (Amp EG), 1 Env 2 (EG)
            int layerPicture = 0;        // a Layer card's: 0 Output, 1 Range, 2 Voices, 3 Layers
        };
        /** The picture's plan for a card: its drawing and the settings it reads (a delay's tempo is appended to the
            values, twice, after them). */
        [[nodiscard]] Plan planOf(const CardView&);
        /** Whether a picture reads a setting of that name by its words ("Mode", "Loop", "Curve", "Grid"). */
        [[nodiscard]] bool readsWords(const juce::String& name);
        /** A setting's value as a number in its own units (a slot's value in its type's). */
        [[nodiscard]] float unitsOf(const juce::RangedAudioParameter&);
        /** An envelope's settings from the values of an envelope plan (place, units pairs). */
        [[nodiscard]] screens::Envelope envelopeOf(const std::vector<float>& values);
        /** A reading of values (place, units pairs, in the order of `names`) and the choices' words, for
            screens::pictureOf; it refers to its arguments, which outlive it. */
        [[nodiscard]] screens::Reading readingOf(const juce::StringArray& names, const std::vector<float>& values, const juce::StringArray& texts);
        /** The line of the seven drawn screens (all but `type`, `layer` and `modulator`) from values; `joined` a combined
            source's cycle. */
        [[nodiscard]] screens::Picture lineOf(Drawing, const juce::String& type, const std::vector<float>& values, const juce::StringArray& texts,
                                              const std::optional<juce::Path>& joined);
        inline constexpr float envelopeX0 = 4.0f, envelopeX1 = 92.0f, envelopeTop = 8.0f, envelopeFoot = 64.0f;
    }

    /** A row of the rack: 0 the sources, 1 the filters and shapers, 2 the effects; 3 the Layer lane (0.34.0, D665: the
        layer's Output, Range, Voices and the sound's Layers, at the editor's top, shown with the Play view too). */
    class RackRow final : public Section
    {
    public:
        RackRow(Context, Rack&, int row);
        ~RackRow() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        /** D605: the combine block in hand (Rack::takeCombine) followed: the row made again when it changed. */
        void poll() override;

        class Card;
        class Label;
        class Add;
        class Combine; // WP34 bundle 2: the combine block before G2 and G3
        [[nodiscard]] Card& card(int place) { return *cards[static_cast<std::size_t>(place)]; }
        [[nodiscard]] int cardCount() const noexcept { return static_cast<int>(cards.size()); }
        [[nodiscard]] int row() const noexcept { return which; }

        /** Places the cards for the row's state; `top` is the row's top in the section (its fraction of a pixel). */
        void place(float top, float height);
        /** The live pass (WP08): its cards' knobs' live dots. */
        void showLive(const coolsynth::synth::v3::LiveFrame&);
        /** No record for a while: its compressors' dots fall (0.10.2). */
        void restLive();
        [[nodiscard]] juce::String says() const;
        /** The card a controller's knobs are on in this row, with the knob each main knob has (D406): "A.G1 1 2 3 4", or
            empty. For tests and read_screen. */
        [[nodiscard]] juce::String outlinedCard() const;

    private:
        friend class Rack;
        Rack& rack;
        const int which;
        std::vector<std::unique_ptr<Card>> cards;
        std::unique_ptr<Label> label;
        std::array<std::unique_ptr<Add>, 2> adds; // the "+" tiles (WP29): the row's, or the layer's effects' and the master's
        std::array<std::unique_ptr<Combine>, 2> combines; // the Sources row's combine blocks, before G2 and before G3 (WP34)
        std::unique_ptr<Label> masterLabel; // the Master effects lane's strip (WP38); WP39: a click folds the lane's cards
        /** WP37: whether a card from `from` to before `to` is filled and switched on (its lane's strip in its colour; grey
            when none). */
        [[nodiscard]] bool anyOn(std::size_t from, std::size_t to) const;
        /** WP37: the row's lane strip grey (nothing in its lane on): the Sources' or Filters' slots, the layer's effects. */
        [[nodiscard]] bool stripIdle() const;
        float laneTopY = 0.0f; // 0.33.0: the lane's top, over its centred cards
        float rowTop = 0.0f, rowHeight = 122.0f; // the cards' top in the row (the lane's 4 of padding) and the lane's height
        juce::String shownLabel;
        std::vector<effectsRow::Fit> shownFits; // the effects lane's, as laid out
        float shownRightLaneX = 902.0f;         // the Master fx lane's left as laid out (644 in the row's halves, 0.31.0)
        /** 0.31.0: the effects row laid out in halves (Fx and Master fx each half the row). */
        [[nodiscard]] bool inHalves() const noexcept { return shownRightLaneX != 902.0f; }
        // the effects row keeps the pictures of its last three layouts (WP08): 2.5 MB each at 200 %
        static constexpr int layoutsKept = 3;
    };

    /** The opened card (WP34, q7 C; the unfolded card before it): every setting its card has, in rows of at most 14 (WP36),
        the rows balanced, on its card's top; a Sources, Filters or effects card's grows right and moves left to end at
        its lane's card edge, Amp EG's and EG's grow left to end at 1260. Raised (q12 A): the menus' ground, two 1 px
        lines, the float shadow; its side tab "‹" closes it. Named card.X.Y.opened; the card's knob names lead to its. */
    class Unfolded final : public Section
    {
    public:
        Unfolded(Context, Rack&);
        ~Unfolded() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        bool hitTest(int x, int y) override;
        void mouseUp(const juce::MouseEvent&) override;

        /** Shows the card that `from` shows, over it; null hides it. */
        void show(RackRow::Card* from);
        /** The live pass (WP08): its knobs' live dots, as the card's. */
        void showLive(const coolsynth::synth::v3::LiveFrame&);
        /** A compressor's dot and its words (0.10.2, WP32), as the card's. */
        void showCompressor(const coolsynth::synth::v3::LiveMeters&);
        [[nodiscard]] RackRow::Card* source() const noexcept { return from; }
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** Each of its knobs' controller number, 1 to 8, or 0 (WP11 bundle 4), as drawn. */
        [[nodiscard]] const std::vector<int>& controllerNumbers() const noexcept { return numbersShown; }
        [[nodiscard]] float cardHeight() const noexcept { return height; }
        /** Its knobs across and its rows (WP34). */
        [[nodiscard]] int knobsAcrossNow() const noexcept { return knobsAcross; }
        [[nodiscard]] int rowsNow() const noexcept { return rows; }
        /** read_screen's line (WP34): "card.A.G2, 14 across, 1 row, 826 by 114 at 40, 210". */
        [[nodiscard]] juce::String says() const;
        /** WP39: why its arrow `spot` does nothing, empty when it works (0.25.0, D604: its one "‹" always works; the
            bigger arrow's spot, header[2], is hidden). */
        [[nodiscard]] juce::String dimmedWhy(const juce::Component* spot) const
        {
            return spot != nullptr && spot == header[2].get() ? juce::String("all settings shown") : juce::String();
        }

        class Header;

    private:
        void setUp();
        Rack& rack;
        RackRow::Card* from = nullptr;
        CardView shown;
        int skinShown = -1; // the skin's revision it was set up under (0.11.0 repair)
        float height = 0.0f;
        std::vector<std::unique_ptr<coolsynth::controls::Knob>> pool;
        std::vector<std::unique_ptr<juce::Component>> names, pickers, counts; // a knob's name, a file's list in its place, its count (WP09)
        std::vector<std::optional<juce::Rectangle<float>>> countAt;          // each knob's count lettered, or none
        std::vector<int> countShown;
        /** Where each knob's count is lettered; true when that changed. */
        bool placeCounts();
        std::unique_ptr<juce::Component> screen;
        std::array<std::unique_ptr<juce::Component>, 5> header; // the strip's "‹" (0.25.0, D604), the type, the bigger arrow (hidden since 0.25.0), × (Clear, WP29), the power dot (WP10)
        int used = 0;
        int knobsAcross = 4; // its knobs across (WP34: rows of at most 14, balanced)
        int rows = 1;
        float width = 292.0f, plateWidth = 278.0f; // all of it, and its plate without the side tab
        juce::String detailWords;                  // Amp EG's and EG's "Env 1 · 1 destination" (WP34), as read_screen says it
        juce::String countWords;                   // 0.18.1: its "1 destination", lettered under the screen, clear of the dials
        juce::String shownBase;                    // its card's name, whose ".knob" leads to its knobs while open
        juce::Rectangle<float> cardShownAt;        // its card's place in the board when laid out
        bool hasClear = false;
        juce::RangedAudioParameter* lampParameter = nullptr; // the slot's switch (WP10); none for the Amp and Notes cards
        bool lampOff = false;
        /** Reads the slot's switch; true when it changed. */
        bool readLamp();
        /** Reads which of its knobs a controller's knobs 1 to 8 move now (WP11 bundle 4); true when that changed. */
        bool readNumbers();
        std::vector<int> numbersShown; // each knob's controller number, 0 none
        std::vector<juce::StringArray> marksShown; // each knob's marks as painted: its number, a learned control (K11)
        std::vector<bool> pinsShown;               // each knob pinned as painted: its marks beside the square (WP33)
        std::unique_ptr<juce::Component> shadow;   // its soft shadow on the board, behind it (0.11.0 repair, FloatShadow.h)
        // 0.32.0 (D647): the full view. Its head line after the name: every switch (a button with its light) and every
        // stepped choice (a button with its value and ▾, its list on a click) of the card; × at the right closes it; a
        // hair line under. Below only knobs, the picture large at the left. The rows behind it dimmed (`dimmer`, which
        // closes it on a click); nothing moves.
        struct HeadItem
        {
            std::unique_ptr<CapButton> button;
            juce::String id, name;
            bool choice = false;
        };
        std::vector<HeadItem> headItems;
        std::unique_ptr<juce::Component> dimmer;
        juce::Rectangle<float> pictureArea;
        juce::String headShown; // the head's values as placed
        void placeHead(float from, float right);
        void showChoice(HeadItem&);
    public:
        /** 0.32.0: its head's switches and choices as read_screen says them ("Loop: on", "Shape: Saw"). */
        [[nodiscard]] juce::StringArray headWords() const;
        /** 0.32.0: the full view's picture and the dimmed rows (empty while closed), in the board's pixels. */
        [[nodiscard]] juce::Rectangle<float> pictureOnBoard() const { return pictureArea + getPosition().toFloat(); }
        [[nodiscard]] juce::Rectangle<int> dimmedArea() const;
        /** 0.32.0: the full view's measures: its head line 34 high, the picture 120 by 88 at 12, 42, the knobs from 148. */
        static constexpr float headLine = 34.0f, pictureX = 12.0f, pictureY = 42.0f, pictureW = 120.0f, pictureH = 88.0f, knobsShift = 66.0f, knobsDown = 27.0f; // the first knobs ring level with the picture's top, under the head line

        /** 0.33.0 (D661, the drawing edit-on-picture-2026-12-22): the big screen of Amp EG, EG and every filter with a
            cutoff: 1040 by 316, the picture 592 by 250 at 16, 50 with its handles (an envelope's points and bends, a
            filter's handle on frequency and level rulers), the knobs on the drawing's grid (their dials' middles 64 apart
            from x 650, rows 96 apart from y 98) under their groups' captions. The Curve knobs (an envelope's) and Cutoff
            and Resonance (a filter's) leave it: their handles set them. */
        [[nodiscard]] bool isBig() const noexcept { return big; }
        [[nodiscard]] pictureEdit::Editor* bigEditor() const noexcept { return bigPicture.get(); }
        [[nodiscard]] const pictureEdit::FollowRings* followRings() const noexcept { return rings.get(); }
        struct Caption
        {
            juce::String words;
            juce::Rectangle<float> at;
        };
        [[nodiscard]] const std::vector<Caption>& captionsShown() const noexcept { return captions; }
        static constexpr float bigWidth = 1040.0f, bigHeight = 316.0f, bigPictureX = 16.0f, bigPictureY = 50.0f, bigPictureW = 592.0f, bigPictureH = 250.0f;
        static constexpr float bigKnobX = 650.0f, bigKnobY = 98.0f, bigPitch = 64.0f, bigRowPitch = 96.0f;

    private:
        bool big = false;
        std::unique_ptr<pictureEdit::Editor> bigPicture;
        std::unique_ptr<pictureEdit::FollowRings> rings;
        std::vector<Caption> captions;
        std::vector<std::unique_ptr<juce::Component>> captionSpots; // 0.35.0: each caption's place, for the MCP (.opened.group.N)
        void nameCaptions(const juce::String& opened);
        void follow(const juce::StringArray& ids);
    };

    /** 0.33.0 (D661, D648; the drawing edit-on-picture-2026-12-22): an LFO's big screen, the drawn shape's editor. 1040 by
        316 over the rows, the rows dimmed; its head line the name and the grid typed (its steps a cycle, 1 to 16), x
        closing it; the starting shapes as buttons at 16, 50 (Sine, Triangle, Saw, Square, Random steps, each a small
        picture and its name, filling the points); the picture 592 by 216 at 16, 84 (the grid, the line, every point and
        bend handle); Sync, Rate, Division, Phase, Smooth, Delay, Fade, Retrigger and One shot on the drawing's grid.
        Named lfo.* for the MCP. */
    class LfoScreen final : public Section
    {
    public:
        LfoScreen(Context, Rack&);
        ~LfoScreen() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        bool hitTest(int x, int y) override;

        /** Opens it for the LFO `key` ("lfo1", "glfo2") of `layer`; an empty key closes it. */
        void show(const juce::String& key, int layer);
        [[nodiscard]] bool isOpen() const noexcept { return key.isNotEmpty(); }
        [[nodiscard]] const juce::String& lfoKey() const noexcept { return key; }
        [[nodiscard]] int layerShown() const noexcept { return layer; }
        [[nodiscard]] juce::String says() const;
        [[nodiscard]] pictureEdit::LfoEditor* editor() const noexcept { return edit.get(); }
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** The grid typed (1 to 16). */
        void setGrid(int steps);
        [[nodiscard]] int grid() const;
        /** A starting shape's button: its points filled in, the Shape set to Drawn, one undo step. */
        void startFrom(const juce::String& name);
        [[nodiscard]] juce::Rectangle<int> dimmedArea() const;
        [[nodiscard]] const std::vector<Unfolded::Caption>& captionsShown() const noexcept { return captions; }
        /** 0.35.0 (the drawing edit-eq-step-2026-12-23): opened with the key "step", the Step Seq's big screen: its bars
            drawn on the picture (StepEditor), Division, Glide and Retrigger beside it; its MCP names "step.*". */
        [[nodiscard]] bool isStep() const noexcept { return key == "step"; }
        [[nodiscard]] pictureEdit::StepEditor* stepEditor() const noexcept { return stepEdit.get(); }
        /** The step playing now in the layer shown (the live record's), for the Step Seq's lit step. */
        void showLive(const coolsynth::synth::v3::LiveFrame&);

        static constexpr float width = 1040.0f, height = 316.0f, pictureX = 16.0f, pictureY = 84.0f, pictureW = 592.0f, pictureH = 216.0f;
        static constexpr float shapesY = 50.0f, shapeButtonHeight = 26.0f;
        static constexpr float stepPictureY = 50.0f, stepPictureH = 250.0f; // the Step Seq's, as a card's big screen

    private:
        void setUp();
        void follow(const juce::StringArray& ids);
        Rack& rack;
        juce::String key;
        int layer = 0;
        int skinShown = -1;
        int playingStep = 0;
        juce::String name;
        std::unique_ptr<pictureEdit::StepEditor> stepEdit;
        std::unique_ptr<pictureEdit::LfoEditor> edit;
        std::unique_ptr<pictureEdit::FollowRings> rings;
        std::vector<std::unique_ptr<coolsynth::controls::Knob>> pool;
        std::vector<std::unique_ptr<juce::Component>> names;
        std::vector<std::unique_ptr<juce::Component>> shapeButtons;
        std::unique_ptr<juce::Component> gridField, close, dimmer, shadow;
        std::vector<Unfolded::Caption> captions;
        float gridLabelX = 0.0f, gridAfterX = 0.0f;
    };

    /** A knob's box (state "A card unfolded, a knob's box"): the setting's name and slot, its value, a row per routing
        that moves it (its source, its amount as a bar, remove; "built in" for an engine connection), "Show in the
        matrix" and "Reset". Opened by a click on a knob's name, as the two-faces mock-up has it. */
    class KnobBox final : public Section
    {
    public:
        KnobBox(Context, Rack&);
        ~KnobBox() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        bool hitTest(int x, int y) override;

        /** Opens the box of a setting, beside the knob or bar whose box in the board is `anchor`. */
        void open(const Place&, juce::Rectangle<float> anchor);
        /** Opens it beside its knob (D489, WP29's knobBox()): its left 10 after the anchor's right edge (34 after a card
            knob's middle), else, where its right would pass 8 before the window's edge, its right 10 before the anchor's
            left; its top 30 over the knob's middle (`knobMiddle`, in the board); inside the window. The anchor is the
            knob's (48 wide for a card's knob, the .kb) or the bar's box in the board. */
        void openBeside(const Place&, juce::Rectangle<float> anchor, float knobMiddle);
        /** Closes it; when the focus was inside, it goes back to the control the box was opened from (WP12). */
        void close();
        [[nodiscard]] bool isOpen() const noexcept { return isVisible(); }
        /** The knob or bar it was opened from: Escape and Close give the focus back to it (WP12); a knob keeps a ring
            while the box stands (WP27 pick 4 A). */
        void setOpener(juce::Component* c);
        /** Its tail (WP27 pick 4 A): a small point on its side toward the knob, at the knob's middle, while it stands
            beside it; in the board's pixels, empty when none. */
        [[nodiscard]] juce::Rectangle<int> tailArea() const;
        [[nodiscard]] bool tailPointsLeft() const noexcept { return tailLeft; }
        /** The drawing's tail: 10 by 16, 9 of it in the gap and 1 over the plate. */
        static constexpr float tailWidth = 9.0f, tailHeight = 16.0f;
        [[nodiscard]] juce::Component* openedFrom() const noexcept { return opener.getComponent(); }
        /** The keys' focus into the box (WP12): the amount of the routing from `source`, else the first amount, else
            Close. */
        void focusOn(int source);
        /** True when the keys' focus is on a control inside the box: Tab stays inside it. */
        [[nodiscard]] bool holdsFocus() const;
        /** A non-modal dialog to a screen reader, titled by the knob's place (WP12). */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
        [[nodiscard]] const Place& place() const noexcept { return shown; }
        [[nodiscard]] const std::vector<coolsynth::ui::RoutingRow>& rows() const noexcept { return movers; }
        [[nodiscard]] juce::String says() const;

        class Row;
        class Link;

        static constexpr float width = 320.0f;

    private:
        void refresh(bool force);
        void showInMatrix();
        Rack& rack;
        Place shown;
        juce::Component::SafePointer<juce::Component> opener;
        juce::Rectangle<float> anchor;
        std::optional<float> besideMiddle; // opened beside its knob: the knob's middle in the board (its top 30 over it)
        class Tail;
        std::unique_ptr<Tail> tail;     // WP27 pick 4 A: a sibling on the board, in the gap toward the knob
        bool tailLeft = true;
        void placeTail();
        void ringOpener(bool on);
        std::vector<coolsynth::ui::RoutingRow> movers;
        std::vector<std::unique_ptr<Row>> pool;
        std::unique_ptr<Link> closeLink, matrixLink, resetLink, removeAllLink; // REMOVE ALL with two or more (WP15)
        std::unique_ptr<Readout> value;
        float height = 0.0f;
        bool canBeMoved = false;
        std::unique_ptr<juce::Component> shadow; // its soft shadow on the board, behind it (0.11.0 repair, FloatShadow.h)
    };

    /** The rack: its rows, the unfolded card and the knob's box, and what they share. Owned by the board. */
    class Rack
    {
    public:
        struct Actions
        {
            std::function<void()> viewChanged;  // a row compact or folded: the window's height follows
            std::function<void()> changed;      // the model changed: look again now
            /** "Show in the matrix": the Matrix tab, that routing selected (none: the tab only). */
            std::function<void(const std::optional<coolsynth::ui::RoutingRow>&)> showRouting;
            /** A Sample or Grain card's sample (its knob 1) clicked: the browser on Samples as that card's (D442, WP10
                chunk 11); layer 0 A or 1 B, slot 1 to 3. */
            std::function<void(int layer, int slot)> openSamples;
            /** A notice on the hint line (WP09: a drop's "Modulation added: ...", a full layer). */
            std::function<void(const juce::String&)> notice;
            /** A card knob's menu (WP11): the knob, its place and setting as the head, "A · P2 Ladder · Cutoff". */
            std::function<void(juce::Component& knob, const juce::String& head)> knobMenu;
            /** A refusal (Ctrl+V with a copy that does not fit): a notice a screen reader hears as important (WP12). */
            std::function<void(const juce::String&)> refused;
            /** 0.28.0 (D630): the modulator card's lit button on the Matrix tab: back to the layer tab last in view. */
            std::function<void()> backToLayer;
        };

        Rack(Section::Context, SynthAudioProcessor&, UiMap&, Actions);
        ~Rack();

        /** In the board's order: the three rows, the source strip, the modulator row, the unfolded card, the knob's box. */
        [[nodiscard]] std::vector<Section*> sections() const;
        /** 0.32.0 (D647): the rows' place on the board (the lanes shown), what a full view dims. */
        [[nodiscard]] juce::Rectangle<int> rowsArea() const;
        /** Lays the rows out under the editor's tab row (`editorTop` in the board), shown or hidden. 0.22.0 (D591):
            `modulationOnly`, the Matrix tab: the rows hidden, the modulation lane (the tiles and the settings card of the
            layer last opened) shown at the editor's foot, 13 over the hint line, as the layer tab's effects lane ends. */
        void layOut(int editorTop, bool shown, bool modulationOnly = false, bool playShown = false);
        /** 0.34.0 (D665): the Layer lane, at the editor's top, shown with the layer tabs' rows or the Play view. */
        [[nodiscard]] RackRow& layerLane() { return *rows[3]; }
        /** 0.22.0: the modulation lane shows on the Matrix tab, the rows hidden. */
        [[nodiscard]] bool modulationOnly() const noexcept { return onlyModulation; }
        /** 0.22.0 (D591): the Pinned bar, the only place a tile dragged on the Matrix tab lands. */
        void setPinnedBar(juce::Component* bar) { pinnedBar = bar; }
        /** Tells the view which slots of each layer are filled (the board, on "look again"). */
        void noteFilled();
        /** The board's mouse down: a click outside the knob's box closes it, outside the unfolded card folds it. */
        void clickedOn(const juce::Component*);
        /** The lid or the tab changed: the box closes, the unfolded card folds. */
        void closeAll();

        [[nodiscard]] RackRow& row(int which) { return *rows[static_cast<std::size_t>(which)]; }
        [[nodiscard]] SourceStrip& strip() { return *sourceStrip; }
        [[nodiscard]] ModulatorRow& modulatorRow() { return *modRow; }
        /** A chip clicked (WP08): its source is the chosen one, kept as the folds are; the modulator row shows it. */
        void chooseSource(const juce::String& key);
        /** The modulator row's arrow or its folded line: folded or shown, and the window's height follows. */
        void toggleModulatorRow();
        /** The modulation lane's chips took a second line or gave it up (WP29, ViewState::modulatorLines): the window's
            height follows (while the rack lays out, the board's layout sees it at its end). */
        void modulatorLinesChanged();
        /** The modulation lane chose another chip by itself (WP34: the first shown, when the chosen one has no chip): the
            modulator row follows, the choice kept with the view. */
        void modulatorChosenAgain();
        /** A lane's upright label and a dashed "+" tile with its words' font, as the lanes letter theirs (WP29's lane()
            and plusTile()): for the modulation lane. */
        static void paintLaneLabel(juce::Graphics&, const kit::Skin&, const juce::String& text, juce::Rectangle<float> box, juce::Colour tab, juce::Colour words,
                                   bool joined = false, bool idle = false); // WP37: `joined`, the strip at its lane's left edge, left corners the lane's 8; `idle` grey (0.18.4)
        static void paintDashedTile(juce::Graphics&, juce::Rectangle<float> area, juce::Colour colour, std::optional<juce::Colour> fill = {}); // fill: 0.25.0 (D604)
        /** A card's side column, its hair line and its › (or ‹ when `smaller`), for the Play view's cards (0.32.0). */
        static void paintSideColumnOf(juce::Graphics&, const kit::Skin&, juce::Rectangle<float> column, bool smaller);
        [[nodiscard]] static juce::Font tileFont();
        /** The live pass (WP08): the newest record; the marks, the live dots and the little screens move. `secondsNow`
            the board's clock, for what falls with time (the compressor's dot, 0.10.2). */
        void showLive(const coolsynth::synth::v3::LiveFrame&, double secondsNow = 0.0);
        /** No record for a while (the host stopped calling): what falls falls as silence would draw it (the compressor's
            dot). */
        void restLive(double secondsNow);
        /** The board's clock at the last live pass. */
        [[nodiscard]] double liveSeconds() const noexcept { return liveNow; }
        /** Where a compressor card's dot is now on its little screen and what its input and reduction are (0.10.2, WP32);
            for tests. */
        [[nodiscard]] juce::String compressorSaysOf(int row, int place);
        [[nodiscard]] Unfolded& unfolded() { return *floating; }
        /** The card whose More settings are open, as a screen reader names it ("A · P2 Ladder"); empty with none. */
        [[nodiscard]] juce::String unfoldedTitle() const;
        [[nodiscard]] KnobBox& box() { return *knobBox; }
        /** The layer whose cards show: the layer tab in view, else the one last in view. */
        [[nodiscard]] int layer() const;
        /** layer()'s rule for any view: 0 or 1. */
        [[nodiscard]] static int layerOf(const coolsynth::ui::ViewState&);
        /** The rack as text for the MCP's read_screen. */
        [[nodiscard]] juce::String says() const;
        /** 0.22.0: the modulation section alone (the tiles, the settings card, the knob's box), for the Matrix tab. */
        [[nodiscard]] juce::String modulationSays() const;

        // What the cards call
        void selectSlot(const CardView&);
        /** D605: a link of the chain clicked: the combine block before source slot `slotAfter` (1 G2, 2 G3) of `layer`
            the card in hand, framed as the card in hand is (the source card after it, the model's card, not framed). It
            holds while the model's card stays the one it was then and no card is clicked; false when no such block shows. */
        bool takeCombine(int layer, int slotAfter);
        /** The combine block in hand by its map name ("card.A.G2.combine"), empty with none. */
        [[nodiscard]] juce::String combineInHand() const;
        /** Whether the combine block before `slotAfter` of `layer` is in hand now. */
        [[nodiscard]] bool holdsCombine(int layer, int slotAfter) const;
        void showTypeList(const CardView&, juce::Component& near);
        /** The slot menu (WP11 bundle 2, D402's drawing; 0.33.0 as Bitwig's device menu): Cut, Copy, Paste, Duplicate,
            Delete first, then Copy with modulation, Copy to layer, Change type ›, Swap with ›, Reset; each change one undo
            step (SlotClipboard.h). An idle Paste or Duplicate says why on its right. Named `card.A.P2.menu` for the MCP.
            None on the Amp and Notes cards. */
        void showSlotMenu(const CardView&, juce::Component& near);
        /** The slot menu's rows as showSlotMenu shows them, and what it needs to do a pick (the web trial's link serves
            the same rows and does the same picks); none for a card with no slot. */
        struct SlotMenu
        {
            Menu::Spec spec;
            CardView view;
            coolsynth::ui::clip::Spot at;
            std::vector<coolsynth::ui::clip::Spot> partners; // Swap with's rows, in order
            std::optional<effectsRow::Fit> keepAt;           // an effect's size for Keep this size
        };
        [[nodiscard]] std::optional<SlotMenu> slotMenuOf(const CardView&);
        /** The same rows with no rack (the web trial's link, a web editor in the panel's place): all but the rack's own
            Keep this size. */
        [[nodiscard]] static std::optional<SlotMenu> slotMenuOf(SynthAudioProcessor&, const CardView&);
        /** A row of it picked by its id: done (one undo step), its notice on the hint line; returns the notice's words,
            empty for none. */
        juce::String pickSlotRow(const SlotMenu&, int id);
        /** The same with no rack: done, the notice's words returned (Keep this size does nothing here). */
        static juce::String pickSlotRow(SynthAudioProcessor&, const SlotMenu&, int id);
        /** A slot's card as viewOf makes it, with no rack: `row` 0 sources, 1 filters, 2 effects (6 to 11 the master's). */
        [[nodiscard]] static CardView slotView(SynthAudioProcessor&, int row, int place, int layer);
        /** A slot's card by its prefix ("pA.g1", "f2"); an empty view (no typeId) for none. */
        [[nodiscard]] static CardView slotCardOf(SynthAudioProcessor&, const juce::String& prefix);
        /** A row's word for the link: "cut", "copy", "paste", "duplicate", "delete", "copyMods", "copyAcross", "type",
            "swap", "reset", "keep"; a Swap with row "swap:" and its slot ("swap:pB.g2"), a Change type row "type:" and
            its choice's index; and back (0 for none). */
        [[nodiscard]] static juce::String slotRowKey(const SlotMenu&, int id);
        [[nodiscard]] static int slotRowId(const SlotMenu&, const juce::String& key);
        /** The modulator card's menu (WP11, D448; 0.33.0 as the slot menu): Cut, Copy, Paste, Duplicate, Delete and Reset
            of the source it shows, an envelope, an LFO or the step sequencer; `modrow.menu`. Nothing for a source with no
            settings of its own. */
        void showModulatorMenu(const juce::String& sourceKey, int layer, juce::Component& near);
        /** The slot or modulator a control is on (a card, the unfolded card, the modulator row), and whether it is filled;
            none for any other. Ctrl+C and Ctrl+V act on it (WP11, WP12: the focused control's first, then the one under
            the pointer). */
        struct Spotted
        {
            coolsynth::ui::clip::Spot spot;
            juce::String where; // "A · P2 Ladder", "B · LFO 1"
            bool empty = false;
        };
        [[nodiscard]] std::optional<Spotted> spotAt(const juce::Component*) const;
        /** Ctrl+C and Ctrl+V on a control: false when it is on no slot or modulator. The notice says what was done. */
        bool copyAt(const juce::Component*);
        bool pasteAt(const juce::Component*);
        /** Ctrl+X and Ctrl+D (0.33.0, as Bitwig's): Cut and Duplicate of the card a control is on. */
        bool cutAt(const juce::Component*);
        bool duplicateAt(const juce::Component*);
        /** 0.33.0: Cut (copied, then deleted), Duplicate's place and step, Delete. A slot's Delete empties it (its
            routings go); a modulator's takes away its routings in the layer, sets it back to its defaults and hides its
            tile. Duplicate puts a slot's copy in the next empty slot of its kind, a modulator's in the next of its
            family with no tile; the clipboard stays as it was. Each says what it did in `said`. */
        void cutSpot(const coolsynth::ui::clip::Spot&, const juce::String& where, juce::String& said);
        [[nodiscard]] std::optional<coolsynth::ui::clip::Spot> duplicatePlace(const coolsynth::ui::clip::Spot&);
        bool duplicateSpot(const coolsynth::ui::clip::Spot&, juce::String& said);
        void deleteSpot(const coolsynth::ui::clip::Spot&, const juce::String& where, juce::String& said);
        /** Their steps for a slot, which need no rack. */
        static void cutSlot(SynthAudioProcessor&, const coolsynth::ui::clip::Spot&, const juce::String& where, juce::String& said);
        static void deleteSlot(SynthAudioProcessor&, const coolsynth::ui::clip::Spot&, const juce::String& where, juce::String& said);
        static bool duplicateSlot(SynthAudioProcessor&, const coolsynth::ui::clip::Spot&, juce::String& said);
        [[nodiscard]] juce::StringArray typeChoices(const CardView&) const;
        bool chooseType(const CardView&, const juce::String& type, juce::String& said);
        /** The notice of what a change of type did beside the type (WP15 E3, E4), if anything. */
        void sayTypeChange(const CardView&);
        /** WP39: folded by the player (the card's size 2), not by its lane's rule. */
        [[nodiscard]] bool foldedByPlayer(const CardView&) const;
        /** A card's slot switch, its lamp's (WP10): "pA.g1.on" … "pB.i6.on", "f1.on" … "f6.on"; none for an empty slot,
            the Amp and the Notes cards. */
        [[nodiscard]] juce::RangedAudioParameter* lampOf(const CardView&) const;
        /** A lamp's click: the slot off when it plays, on when it is off; one undo step. */
        void toggleLamp(const CardView&);
        /** WP39: a lane's strip clicked: every card of row `row` (the effects row: the layer's, or the master's)
            folded, or all unfolded when all are folded. */
        void foldLane(int row, bool master);
        /** WP39: every filled card of the lane folded (and it has one). */
        [[nodiscard]] bool laneFolded(int row, bool master) const;

        // The effects lane's cards (WP06 effects row, D382, D384; WP29's shrink rule)
        /** The sizes of the effects lane of the layer in view, by the rule, for its twelve cards' views in place order
            (an empty slot's is none and not drawn). */
        [[nodiscard]] std::vector<effectsRow::Fit> effectFits(const std::vector<CardView>&) const;
        /** A card's settings: the most knobs it can show (its main four, then the rest). */
        [[nodiscard]] static int placesOf(const CardView&);
        /** 0.31.0 (D641): the effects row in halves, Fx and Master fx each half the row, while Master fx holds more than
            four effects (the twelve cards' views in place order, the master's from 6). */
        [[nodiscard]] static bool effectsInHalves(const std::vector<CardView>&);
        /** 0.31.0 (D641): an effect just added or opened by hand in the row's halves: where its section has no room for
            it whole, the others of that section fold (the designer's rule). */
        void openAlone(const CardView&);
        /** An effect just added at `slot` (0 to 11) by the "+" or its MCP name: openAlone, then the row laid out. */
        void addedEffect(int slot);
        /** A mouse press on an effect's card: it is touched. */
        void touchCard(const CardView&);
        /** The arrow of an effect's card: very narrow, by hand. */
        void stepDown(const CardView&);
        /** A click on a very narrow card: whole again, and touched. */
        void openWhole(const CardView&);
        /** 0.32.0 (D647): the step-down order of a row's cells (touched longest ago first: the cards never touched from
            the right, then the touched ones oldest first; a card with no size yet, new to the row, last). */
        [[nodiscard]] std::vector<int> stepDownOrder(const std::vector<effectsRow::Cell>&, const juce::StringArray& newestFirst) const;
        /** 0.32.0 (D647): a row's sizes as laid out, kept: only the player's clicks change them after. */
        void storeFits(const std::vector<effectsRow::Cell>&, const std::vector<effectsRow::Fit>&);
        /** The cards touched, newest first (the view state's). */
        [[nodiscard]] const juce::StringArray& touchedOrder() const noexcept;
        /** 0.32.0 (D647): the › of a card that still hides settings: wide, four more of its own knobs in the row (the
            others stepping down); when the row cannot give it one more knob, its full view. */
        void widen(RackRow::Card&);
        /** 0.34.0 (D665): the old names of the strip's Balance, Detune, Spread and Glide (tab.balance, tab.detune,
            tab.spread, glide) and of the Play view's Voices lane (closed.voices.*) as second names of the Layer lane's
            knobs; set again each time the lane is laid out. */
        void nameLayerAliases();
        /** A card's size in the view state: 2 folded, 100 + n at n knobs; none before its row was laid out. */
        [[nodiscard]] std::optional<effectsRow::Fit> heldFit(const juce::String& card) const;
        /** Keep this size (WP29, the pin's heir in the head's menu): the card keeps the size it has, or is let go. */
        void toggleKeep(const CardView&, effectsRow::Fit shown);
        /** The frame: a setting of an effect's slot changed from outside (a controller, the host's automation) touches
            its card; a sound loaded starts every card whole. The row is laid out again only when the sizes change. */
        void noteTouches(bool parametersMoved);
        [[nodiscard]] bool kept(const CardView& v) const;
        /** × on a card's head (WP29): Clear, one undo step, its notice on the hint line. */
        void clearSlot(const CardView&);
        /** WP39: Delete or Backspace with the lid open: the card in hand cleared as its x does (one undo step); false
            when there is none (an empty slot, Amp EG, EG, Voices, another layer's). */
        bool clearCardInHand();
        /** A "+" tile (WP29 fork 2 A): today's type menu at the "+", no Off in it; a pick fills the group's first empty
            slot, one undo step. `row` 0 sources, 1 filters, 2 effects; `master` the master's effects. Named
            `<tile>.menu`. */
        void showAddMenu(int row, bool master, juce::Component& near, const juce::String& mapName);
        [[nodiscard]] juce::StringArray addChoices(int row, bool master) const;
        bool addType(int row, bool master, const juce::String& type, juce::String& said);
        /** The first empty slot of a group of the layer in view, or -1. */
        [[nodiscard]] int firstEmptySlot(int row, bool master) const;
        /** Where the pointer rests (the board's hovered part, every frame), not the keys' focus: on the effects row, no
            card moves or changes size by itself until it leaves (WP15 bundle 7); the player's own press is laid out
            when it is let go (D391). */
        void pointerOn(const juce::Component*);
        /** True while the pointer rests on the effects row and the row keeps its layout. */
        [[nodiscard]] bool holdsEffects() const;
        /** The effects row was placed: the order of touching it used is the one it keeps while held. */
        void noteEffectsLaidOut();
        void unfold(RackRow::Card&);
        /** 0.34.0 (the owner's correction): one layer's whole big screen (Output, Voices, Unison while Mode is Unison,
            Glide Down, Drift, Voice Spread), opened by the strip's low row's › More under the strip; layer.more.opened.*.
            False with two layers (the Layer lane holds it all). */
        bool openLayerMore();
        /** 0.35.0: the big screen of a modulator without one of its own (an envelope, Chaos, Follower, Velocity...), its
            `settings` as the modulator row lists them, opened by that row's ›; modrow.big.opened.*. */
        bool openModulatorScreen(const juce::String& key, int layer, const std::vector<mainKnobs::Setting>& settings);
        /** Closes the full view and the LFO editor (0.33.0). */
        void fold();
        /** 0.33.0 (D661): the LFO editor of `key` ("lfo1", "glfo2") of `layer` opened over the rows; the full view closes. */
        void openLfoScreen(const juce::String& key, int layer);
        [[nodiscard]] LfoScreen& lfoScreen() { return *lfoEditor; }
        /** The grid of an LFO editor (its steps a cycle, 1 to 16; 8 at first): a view setting, kept while the window is open. */
        [[nodiscard]] int lfoGrid(int layer, const juce::String& key) const;
        void setLfoGrid(int layer, const juce::String& key, int steps);
        /** Whether a full view or the LFO editor is open (Escape closes it). */
        [[nodiscard]] bool bigScreenOpen() const;
        /** The MCP's click on Amp EG's or EG's card picture (`card` its name, "card.A.AMP"): its big screen opens; false for
            another card. */
        bool clickEnvelopePicture(const juce::String& card);
        /** A shown card's full view opened by its name ("card.A.P1"), for tests; false when it is not shown. */
        bool openFullView(const juce::String& card);
        void openBox(const Place&, juce::Component& at);
        /** A setting that reads a file or a sample in (Setting::chooser): its list, and one chosen by name, one undo step. */
        void showChooser(const Place&, juce::Component& near);
        [[nodiscard]] juce::StringArray chooserChoices(const Place&) const;
        bool chooseSetting(const Place&, const juce::String& choice, juce::String& said);
        void showRouting(const std::optional<coolsynth::ui::RoutingRow>&);
        void backToLayer(); // 0.28.0 (D630): Actions::backToLayer
        /** A knob of a card: its setting, its stops, its band's start, its words, its rings; its arc in `band`, the
            card's section's colour (WP29), else the sources'. */
        void bindKnob(coolsynth::controls::Knob&, const Place&, std::optional<juce::Colour> band = {});
        /** A card's section colour (WP29): sources, filters and shapers, effects, the Amp and Notes cards. */
        [[nodiscard]] juce::Colour sectionColour(mainKnobs::Kind) const;
        /** Its rings and its count (WP09, shownOn); a small knob its largest ring alone (D444); true when they changed. */
        bool ringKnob(coolsynth::controls::Knob&);
        /** What a knob shows of its modulations (D389, D420, D425): the two largest by size, sign ignored, equal ones in
            the Matrix's order (ModRoutings::rows), the larger first, as its rings; the rest counted in "+N"; one at 0 %
            neither. Fixed connections count like any other. */
        struct Shown
        {
            std::vector<coolsynth::ui::RoutingRow> rings, counted;
        };
        [[nodiscard]] Shown shownOn(const juce::String& parameterId);
        /** A modulation's ring on a knob set at `value`: up from the value, or both ways (D420, D425) when its source
            runs both ways and its curve is not Unipolar, or its Via source runs both ways. */
        [[nodiscard]] kit::Ring ringOf(const coolsynth::ui::RoutingRow&, float value) const;
        /** Where a knob set at `value` (0 to 1 of its travel) lands when a routing adds `offset` (the source's value
            times the amount) as the engine adds it there (0.9.7, WP23): Pan and the Amp's Pan in -1 to 1, LFO 1 and 2
            Rate 4 octaves an amount of 1, the Amp's Level the voice's gain 1 + offset held in 0 to 1 (never up); every
            other setting in its own 0 to 1 travel. */
        [[nodiscard]] float travelMovedBy(const coolsynth::ui::RoutingRow&, float value, float offset) const;
        [[nodiscard]] static bool runsBothWays(const coolsynth::ui::RoutingRow&);
        /** A knob's ring `ring` as its row is now: while the knob's ring is dragged its rings keep the order they had at
            the press (D425), else shownOn's. None past its rings. */
        [[nodiscard]] std::optional<coolsynth::ui::RoutingRow> ringRow(const coolsynth::controls::Knob&, int ring);
        /** A routing's amount setting (a Matrix slot's, an effect route's); none for the engine's fixed connections. */
        [[nodiscard]] juce::RangedAudioParameter* amountParameterOf(const coolsynth::ui::RoutingRow&) const;
        /** A ring's hint line (WP11, WP15 E13): "LFO 1 → A · P2 Ladder · Cutoff: +25 % · drag · Shift: fine · double-click:
            remove · Shift+double-click: 0", a
            fixed connection's "Env 2 → A · P1 Ladder · Cutoff: fixed". */
        [[nodiscard]] juce::String ringWords(const coolsynth::ui::RoutingRow&) const;
        /** A knob's ring set to an amount from outside, one undo step (the MCP's drag of a ring); false when it has no
            such ring or it is a fixed connection's. */
        bool setRingFromOutside(coolsynth::controls::Knob&, int ring, float amount, juce::String& said);
        /** The value in use of a knob's setting from the live record, 0 to 1 of its travel, or none (WP08, WP09). */
        [[nodiscard]] std::optional<float> liveValueOf(const juce::RangedAudioParameter&, const coolsynth::synth::v3::LiveFrame&) const;
        /** Where a knob's count "+N" is lettered (questions-2.html?q=4 way A): 3 after its name, on its baseline; none
            without a count. Where it would come within 3 of `nextName` (the next knob's name, in the same coordinates)
            or past `right`, the name moves left and the two are centred under the knob, as the drawing's knobWords()
            (0.10.1, TODO 66), unless the name then comes before `left`; then none. Sets the knob's nameShift. In the
            knob's parent's coordinates. */
        [[nodiscard]] static std::optional<juce::Rectangle<float>> countArea(coolsynth::controls::Knob&, std::optional<juce::Rectangle<float>> nextName, float right,
                                                                             float left);
        /** A knob's name's lettered box, in its parent's coordinates, moved by its nameShift. */
        [[nodiscard]] static juce::Rectangle<float> nameTextArea(const coolsynth::controls::Knob&);
        /** 0.25.0 (D604): the font a card knob's name (as lettered, short where it has a short one) is drawn in: the
            designer's Inter 10 (Knob::nameFont); a name wider than the 54 pitch less 2 even short ("Src 3 > Cut",
            "Pitch Spray", "Op 4 Wave") in the lettering before, Inter 9.5 at -0.02 em, and only that name. */
        [[nodiscard]] static juce::Font knobNameFont(const juce::String& lettered);
        /** A card knob's short name where its whole name is wider than the 54 pitch less 2 and it has one (WP29's SHORT),
            else "" (the name itself lettered); a setting's own lettering comes first. */
        [[nodiscard]] static juce::String cardLettering(const juce::String& name);
        static constexpr float knobNameRoom = 52.0f, fallbackNameSize = 9.5f, fallbackNameTracking = -0.02f;
        /** The count's words: "+2". */
        [[nodiscard]] static juce::String countText(int count) { return "+" + juce::String(count); }
        /** The count's hint line (WP11): "+2 · mod: Thickness +15 %, Velocity +10 % · click: modulation". */
        [[nodiscard]] juce::String countWords(const Place&);
        /** A knob's marks named for the MCP (WP09, D443): `<name>.ring.1`, `.ring.2` and `.count` (the count's spot,
            `count`), with what each says; and the knob's own line with each modulation, its rings, its count and its
            value in use. */
        void nameMarks(const juce::String& name, coolsynth::controls::Knob&, const Place&, juce::Component* count);
        /** The knob's own line for read_screen. */
        [[nodiscard]] juce::String knobSays(const coolsynth::controls::Knob&, const Place&);
        [[nodiscard]] juce::String describe(const Place&) const;
        /** WP34 bundle 2 (q8 A): the Env knob's setting on P1's card, `pX.voice.env2ToP1`; and what Env 2 moves through
            it, P1's first setting ("Cutoff", "Bits"). */
        [[nodiscard]] static juce::String envKnobId(int layer);
        [[nodiscard]] juce::String envMoves(int layer) const;
        /** 0.18.1: the EG card's EG int is that same setting; its hint names the filter: "the first filter's Env (Ladder)". */
        [[nodiscard]] juce::String egIntWords(int layer) const;
        /** A source slot's Normalize, or a Sample or Grain card's Sample, with the player's file: the gain it was levelled
            by, "gain +3.3 dB", "gain +3.3 dB when on" with Normalize off, "gain: measuring"; empty for anything else. */
        [[nodiscard]] juce::String gainWords(const Place&) const;
        /** 0.32.0 (D647): a full view's head switch or choice: why it is idle and its gain words (Normalize's), each after
            " · "; empty when neither. */
        [[nodiscard]] juce::String headStateWords(const Place&) const;
        /** 0.26.0: Tune's words (the note found in the player's file) and Files' (how the folder plays); gainWords gives
            them for those two settings. */
        [[nodiscard]] juce::String ownFileWords(const Place&) const;
        [[nodiscard]] juce::Colour sourceColour(int source) const;
        [[nodiscard]] juce::Colour tagColour(const juce::String& code) const;
        [[nodiscard]] juce::RangedAudioParameter* parameter(const juce::String& id) const;
        /** 0.32.0: a setting set to `normalised` as one undo step named as the host names it (a full view's switch or
            choice). */
        void setOneValue(juce::RangedAudioParameter*, float normalised);
        /** The stops of a setting with choices, else 0. */
        [[nodiscard]] int stopsOf(const juce::RangedAudioParameter&) const;

        [[nodiscard]] const kit::Skin& skin() const noexcept { return context.skin; }
        [[nodiscard]] Repaints& repaints() const noexcept { return context.repaints; }
        [[nodiscard]] UiMap& map() noexcept { return names; }
        [[nodiscard]] SynthAudioProcessor& processor() noexcept { return synth; }
        [[nodiscard]] coolsynth::ui::InterfaceModel& model() noexcept { return interfaceModel; }
        [[nodiscard]] coolsynth::ui::ViewState& view() noexcept { return viewState; }
        [[nodiscard]] coolsynth::ui::ModRoutings& routings() noexcept { return modRoutings; }
        [[nodiscard]] CardView viewOf(int row, int place) const;
        /** The same for `layer` (0 A, 1 B) whichever is in view (the web trial's link). */
        [[nodiscard]] CardView viewOf(int row, int place, int layer) const;
        /** A card's little screen as it is now (the other 26's picture, D381), after it read its settings again; for tests. */
        [[nodiscard]] screens::Picture screenOf(int row, int place);
        /** Where a card's little screen shows its mark now (the Amp card's envelope, WP10), in the card's own pixels;
            none when it shows none. For tests. */
        [[nodiscard]] std::optional<juce::Point<float>> screenMarkOf(int row, int place);
        /** A card's little screen's place in the card's pixels; empty with none. For tests. */
        [[nodiscard]] juce::Rectangle<int> screenAreaOf(int row, int place);
        /** A filter row's card's thin curve in use while a note sounds (0.9.7, WP24 1A), in the screen's 96 by 70 box;
            none at rest. For tests. */
        [[nodiscard]] std::optional<juce::Path> screenLiveCurveOf(int row, int place);
        /** True when a card's little screen is drawn dim (WP15 E11: its slot switched off); for tests. */
        [[nodiscard]] bool screenDimmedOf(int row, int place);
        [[nodiscard]] int editorTop() const noexcept { return top; }
        [[nodiscard]] int editorBottom() const noexcept { return bottom; }
        void setEditorBottom(int y) noexcept { bottom = y; }
        /** 0.34.0: the panel's body top (the strip's foot): a big screen raised to stay over the hint line stops there. */
        [[nodiscard]] int bodyTop() const noexcept { return bodyTopY; }
        void setBodyTop(int y) noexcept { bodyTopY = y; }

        /** The editor's measures, in its own coordinates (its top is the drawing's 324.34): the rows' tops and heights. */
        struct Measures
        {
            float sourcesTop, sourcesHeight, filtersTop, filtersHeight, effectsTop, effectsHeight;
            // WP29: the modulation lane's top 8 under the effects lane's, its height; the modulator row's panel 4 under
            // the chips, 110 high or its line of 24
            float stripTop, modulatorTop, modulatorHeight, laneHeight;
            // 0.34.0 (D665): the Layer lane, the editor's first lane, 8 under what is above
            float layerTop, layerHeight;
        };
        [[nodiscard]] Measures measures() const;

        // A source dragged onto a knob (WP09: D389, D420, D425, D427, D429, D444)
        /** A press on a chip or a macro's name moved 5: the copy follows the pointer from the top middle of the
            chip or name, and every knob and bar that can take the source (ModRoutings::reach, the layer in view) lights. */
        void startDrag(int source, const juce::Component& from);
        /** The pointer's tip, in the board: the hint line says what a drop there would do. */
        void moveDrag(juce::Point<float> tip);
        void moveDrag(const juce::MouseEvent&);
        /** Let go at the tip: a new modulation at +25 %, one undo step, and the knob's box beside it; the box of the one
            there already; or a notice. Returns what it did, in the notice's words. */
        juce::String dropDrag(juce::Point<float> tip);
        juce::String dropDrag(const juce::MouseEvent&);
        /** What a drop of `source` on `control` does, in `layer` (WP12: the knob menu's Modulate with, as a drop): a new
            modulation at +25 %, one undo step, the knob's box beside it and the notice; the box of the one there
            already; or a notice. Returns the words. */
        juce::String modulateWith(juce::Component* control, int layer, int source);
        /** A drop's amount on a setting at `value` (0 to 1 of its travel), WP15's polish: +25 % of the range; where less
            than 25 % is left above the value and the source runs one way, -25 %, so its swing is never cut at the top. */
        [[nodiscard]] static float dropAmount(float value, int source);
        /** Modulations taken off a setting (WP15 E13: the knob menu's Remove and Remove all, a ring's double-click, the
            box's × and REMOVE ALL), one undo step named by them, a notice on the hint line ("Modulation removed: LFO 1 →
            A · P2 Ladder · Cutoff", "2 modulations removed from A · P2 Ladder · Cutoff"); fixed connections stay. Returns
            the notice, empty when nothing was removed. */
        juce::String removeModulations(const std::vector<coolsynth::ui::RoutingRow>&);
        /** removeModulations' step without the rack's notice and repaint (the web trial's link): the words, empty when
            nothing was removed. */
        static juce::String removeModulationsFrom(coolsynth::ui::ModRoutings&, const std::vector<coolsynth::ui::RoutingRow>&);
        /** The words while a layer's modulation slots for `parameterId` are all in use ("Layer A: all 24 mod slots in use."). */
        [[nodiscard]] static juce::String slotsFullWords(coolsynth::ui::ModRoutings&, int layer, const juce::String& parameterId);
        /** An amount in the hint line's words, signed: "+25 %", "-10 %". */
        [[nodiscard]] static juce::String amountWords(float amount);

        /** Esc (D429): nothing made, nothing stays lit. */
        void cancelDrag();

        // A free place of the Pinned strip dragged onto a setting (0.11.0, WP34 q1 C)
        /** A press on knob `knob`'s (1 to 8) free "+" moved 5: the ghost "Knob 3" in the ink, the dotted line from the
            place (`from`, the "+"), and only the pinnable setting under the pointer lit (the 2.6 ring). A drop on it pins
            it there, one undo step; a drop elsewhere does nothing; Esc puts it back (cancelDrag). */
        void startPinDrag(int knob, const juce::Component& from);
        /** The knob a free place's drag pins to, 0 while none is on. */
        [[nodiscard]] int pinDragKnob() const noexcept { return dragOn() ? pinKnob : 0; }
        /** The setting a part stands for (pick mode and the pin drag, WP34 q1): a knob's anywhere, a compact card's bar,
            the combine block's mode word; its name to `name`. None for any other part. */
        [[nodiscard]] juce::RangedAudioParameter* settingOfPart(const juce::Component&, juce::String& name) const;
        /** q2b A (WP34): the combine block of the layer in view that shows `parameterId` (its Combine or its Amount),
            shown; null for none. */
        [[nodiscard]] juce::Component* combineShowing(const juce::String& parameterId) const;
        /** q2b A (WP34; WP39): where a card of the layer in view hides `parameterId`: its bigger arrow (folded or
            normal); null when no card shown holds it hidden. */
        [[nodiscard]] juce::Component* hiddenOn(const juce::String& parameterId) const;
        /** WP39: why a card's side column `spot` (0.25.0, D604: its one arrow, a card's or the opened card's) does
            nothing now, "nothing hidden", "all settings shown"; empty when it works or `spot` is no arrow. */
        [[nodiscard]] juce::String dimmedArrow(const juce::Component* spot) const;

        // A card dragged by its head along its lane (0.35.0, the drawing loose-ends-2026-12-23 part 1; a swap before):
        // it moves to the gap the insertion line marks, the cards after it move along, one undo step
        /** A press on a card's head (`part`, the card or a part of it) moved 5: the card lifts (its picture follows the
            pointer along the lane, its place an empty slot), and a line in the lane's colour marks the gap a drop goes
            into. False when `part` is on no filled card. */
        bool startCardDrag(const juce::Component& part);
        /** Where a card drag would drop at the tip: the place the held card takes (1-based among its kind's slots, the
            layer's or the master's), the insertion line in the board, and the gap in words ("between VA and Noise").
            None off the held card's lane, or at its own place. */
        struct Insertion
        {
            int toIndex = 0;
            juce::Rectangle<float> line;
            juce::String between;
        };
        [[nodiscard]] std::optional<Insertion> insertionAt(juce::Point<float> tip) const;
        /** 0.35.0: the tip that drops in the gap before (`after` false) or after a card of the held one's lane, in the
            board; none when the card is not in that lane (the MCP's card.A.G1.before and .after). */
        [[nodiscard]] std::optional<juce::Point<float>> gapTip(const juce::Component& card, bool after) const;
        [[nodiscard]] bool cardDragOn() const noexcept { return dragCard != nullptr && dragOn(); }

        // What moves what (WP15 E14)
        /** Every knob, bar and very narrow card `source` moves in the layer in view outlined in its colour, as a drag
            lights what could take it; 0 clears it. Read again on each call: cheap while nothing is outlined. */
        void outlineSource(int source);
        [[nodiscard]] int outlinedSource() const noexcept { return outlineFrom; }
        /** Where the pointer or the keys' focus is (the board's): an upright row label or the folded effects' line under
            it lights as a button (WP15 E15); null lights none. */
        void pointAt(const juce::Component*);
        /** The names of what is outlined ("card.A.P2.knob.1"). */
        [[nodiscard]] const juce::StringArray& outlinedNames() const noexcept { return outlinedParts; }
        /** read_screen's OUTLINE line: the source and what it outlines; empty while nothing is. */
        [[nodiscard]] juce::String outlineSays() const;
        /** WP33's hover ring: the knobs, compact bars and very narrow cards of the layer in view that show `parameterId`,
            as a drag lights them (only what shows and is not covered); their names to `names`. None while a drag is on
            or the rack is hidden. Board coordinates. */
        [[nodiscard]] std::vector<DragLayer::Lit> partsShowing(const juce::String& parameterId, juce::StringArray& names,
                                                               std::vector<coolsynth::controls::Knob*>* knobs = nullptr);
        [[nodiscard]] bool dragOn() const;
        /** The hint line while a drag is on (WP11's words for packages 9 and 10). */
        [[nodiscard]] juce::String dragLine() const { return dragWords; }
        /** read_screen's words while a drag is on: the source, the names of what is lit, where the pointer is. */
        [[nodiscard]] juce::String dragSays() const;
        /** The names of what lights for the dragged source ("card.A.P2.knob.1", "card.M.F2" for a very narrow card). */
        [[nodiscard]] const juce::StringArray& litNames() const noexcept { return lit; }
        [[nodiscard]] DragLayer& dragLayer() noexcept { return *dragging; }
        /** What a drop at the tip lands on: a knob or a bar of the rack, any other knob, or none. */
        [[nodiscard]] juce::Component* dropTargetAt(juce::Point<float> tip) const;
        /** A knob's or bar's setting where the rack placed it (bindKnob, a bar's bind); none for any other control. */
        [[nodiscard]] std::optional<Place> placeOf(const juce::Component&) const;
        /** The words a drag of a source says over a control (null: over nothing). */
        [[nodiscard]] juce::String dragWordsOver(int source, juce::Component* control);
        /** An armed macro's marks (WP35, WP36): what a drag of `source` lights now in the layer in view (reach yes), board
            coordinates, their names to `names` in the same order; the knobs among them to `knobs` (their empty track
            dashed), not lit. */
        [[nodiscard]] std::vector<DragLayer::Lit> lightFor(int source, juce::StringArray& names, std::vector<coolsynth::controls::Knob*>* knobs = nullptr);
        /** WP36: the knobs whose empty track is dashed for `why` are exactly `now`; the others it dashed lose it. */
        void dashKnobs(coolsynth::controls::Knob::Dash why, const std::vector<coolsynth::controls::Knob*>& now);
        /** WP36: an armed macro's spans (solid, draggable) on the knobs it moves; 0 none. */
        void armSpans(int source);
        /** WP36: the knobs showing `source`'s span now (an armed macro's: dashed too, its span solid over the dashes). */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobsShowingSpanOf(int source) const;
        /** read_screen's ONE RING line (WP36): the knobs in view showing a span and whose (a source, their reach), and
            those dashed and why (armed, pick, drag); empty when none. */
        [[nodiscard]] juce::String knobMarksSays();

    private:
        using KnobList = std::vector<juce::Component::SafePointer<coolsynth::controls::Knob>>;
        std::map<int, KnobList> dashedKnobs; // WP36: what each reason dashed
        KnobList spanKnobs;                  // WP36: the knobs a span shows on (selected, hovered or armed source)
        int armedSpanSource = 0;
        /** WP36: the spans of the shown sources set again on every knob in view (the armed one first, then the outlined). */
        void showSpans();
        /** The effects row laid out again if its sizes changed; while a mouse button is held, after it is let go. */
        void fitEffects(bool remember);
        /** What lights for a test on a knob or bar (a drag's "can take it", the outline's "it moves it"): a full ring on
            a knob's next track, a compact bar's edge, a very narrow card's outline when every small knob passes; only
            what shows and is not covered by the unfolded card. Their names go to `names`. `anyOnCard`: a very narrow card
            outlined when any of its small knobs passes, not all. */
        std::vector<DragLayer::Lit> lightUp(const std::function<bool(juce::Component&)>& passes, juce::StringArray& names, bool anyOnCard = false,
                                            std::vector<coolsynth::controls::Knob*>* knobs = nullptr);

        Section::Context context;
        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& interfaceModel;
        coolsynth::ui::ViewState& viewState;
        coolsynth::ui::ModRoutings& modRoutings;
        UiMap& names;
        Actions actions;
        std::array<std::unique_ptr<RackRow>, 4> rows; // 3: the Layer lane (0.34.0)
        std::unique_ptr<SourceStrip> sourceStrip;
        std::unique_ptr<ModulatorRow> modRow;
        std::unique_ptr<Unfolded> floating;
        std::unique_ptr<LfoScreen> lfoEditor;
        juce::String modScreenKey; // 0.35.0: the modulator the Layer row's sixth card shows big (openModulatorScreen)
        int modScreenLayer = 0;
        std::vector<mainKnobs::Setting> modScreenSettings;
        std::map<juce::String, int> lfoGrids; // "A lfo1": its editor's grid
        std::unique_ptr<KnobBox> knobBox;
        std::unique_ptr<DragLayer> dragging;
        RackRow::Card* dragCard = nullptr; // a card held by its head (WP29)
        [[nodiscard]] juce::String cardDragWords(const std::optional<Insertion>& gap) const;
        /** 0.35.0: the filled cards of the held card's lane, left to right. */
        [[nodiscard]] std::vector<RackRow::Card*> laneOfHeld() const;
        int dragSource = 0, dragLayerIndex = 0;
        int pinKnob = 0; // a free place's drag (WP34 q1 C): the knob it pins to, 0 for a source's or a card's drag
        juce::Component::SafePointer<juce::Component> pinPlate; // the strip knobs' parent beside the place: none of them a target
        /** The pinnable setting a free place's drag would pin at the tip, or null; its setting and name. */
        [[nodiscard]] juce::Component* pinTargetAt(juce::Point<float> tip, juce::RangedAudioParameter*& setting, juce::String& name) const;
        juce::String dragWords;
        juce::StringArray lit;
        int outlineFrom = 0;                 // the source whose targets are outlined (WP15 E14), 0 none
        juce::StringArray outlinedParts;     // their names
        std::map<const juce::Component*, Place> knobPlaces; // every rack knob's setting, from bindKnob
        const coolsynth::controls::Knob* heldKnob = nullptr;  // a knob whose ring is dragged (WP09)
        std::vector<coolsynth::ui::RoutingRow> heldRings;     // its rings' rows at the press, their order kept
        juce::RangedAudioParameter* heldAmount = nullptr;     // the amount whose gesture the ring's drag opened (WP15)
        int top = 324, bottom = 979, bodyTopY = 216;
        double liveNow = 0.0;   // the board's clock at the last live pass
        bool shownNow = false;
        bool onlyModulation = false; // 0.22.0: the Matrix tab's modulation lane
        juce::Component::SafePointer<juce::Component> pinnedBar;
        bool layingOut = false; // in layOut: a change of the chips' lines waits for the board's layout to end
        // D605: the combine block in hand (takeCombine): its layer and the slot after it (-1 none), and the model's card
        // in hand then (layer, section, slot), which it holds with
        int handLayer = -1, handSlot = -1;
        std::array<int, 3> handWith { -1, -1, -1 };

        // What the effects' slots held at the last frame, to see what changed from outside: the layers' I1 to I6 and
        // the master's F1 to F6, each its type and 12 values
        struct Watched
        {
            juce::String card;
            std::array<std::atomic<float>*, 18> values {}; // the type and P1 to P17 (0.35.0: an effect's seventeen)
            std::array<float, 18> seen {};
        };
        std::vector<Watched> watched;
        std::uint32_t seenLoads = 0;
        bool fitWaits = false; // a touch while a mouse button was held, or while the pointer rested on the row
        bool pointerOnEffects = false; // the pointer rests on the effects row (pointerOn)
        bool ownPress = false;         // a card of the row pressed by the player: laid out at the let-go (D391)
        juce::StringArray laidOutOrder; // the order of touching the row was last placed with
    };
}
