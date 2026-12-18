#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "interface/TapTempo.h"
#include "plugin/panel/LevelBar.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/TempoWell.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }
namespace coolsynth::synth::v3 { struct LiveFrame; }
namespace coolsynth::midi { enum class Place; }

/*
    The Play strip (D375, WP04; 0.10.0's top strip, WP29 bundle 2), always on the board: the top bar (the sound's name
    with the buttons before and after it, its room and kind, the tempo, the processor's load, Undo and Redo, Panic,
    Prefs), and under it the strip (docs/design/mockups/coolsynth-redesign-r1.html, topStrip): the chain of chips per
    layer and the master's, the scope with the chosen stage's live trace, the Always plate with Glide, Brightness and
    Space and the four faders, a meter on each (0.10.2, WP32; Volume's the OUT meter). It owns two sections the board lays out under it: the
    lid's row (the lid's button, and the Macros button while the lid is open, at the tab row's right end) and the Macros
    strip (always with the lid closed, behind its button with the lid open).
*/
namespace coolsynth::panel
{
    class PlayStrip final : public Section
    {
    public:
        struct Actions
        {
            std::function<void()> showPrefs;
            // a knob's menu (WP11) whose MIDI learn takes a controller's place: 9 the Master fader, 10 to 12 faders 1 to 3
            std::function<void(int knob, juce::Component&)> learnMenu;
            std::function<void()> changed;                             // a click changed the model: look again now
            std::function<void()> toggleLid;                           // the lid's button (WP05)
            std::function<void()> toggleMacros;                        // the Macros button (0.10.0)
            // a knob's menu (WP11) whose MIDI learn takes its setting: the macros (D448), Glide, Brightness, Space; `label`
            // is the menu's head, the knob's place
            std::function<void(const juce::String& parameterId, const juce::String& label, juce::Component&)> learnSettingMenu;
            // a chip of the chain clicked (0.10.0): its card the card in hand, the lid open on the layer's tab. `card` is
            // the card's name after "card.": "A.G1", "B.AMP", "M.F2"; a master effect's layer is the layer in view
            std::function<void(int layer, const juce::String& card)> openCard;
            std::function<void()> openBrowser; // a click on the sound's name: the sound browser (D427, WP10 chunk 8)
            // a macro's name dragged onto a knob (WP09, D389, D420): the drag started from it, moved, let go
            std::function<void(int source, const juce::Component& from)> startDrag;
            std::function<void(const juce::MouseEvent&)> moveDrag, dropDrag;
            // Undo and Redo on the top bar (WP15, TODO 53): the step taken back or done again, named on the hint line
            std::function<void(bool redo)> undoStep;
            // the words for the step either would take now ("Undo: B · P1 Ladder · Cutoff", "Nothing to undo")
            std::function<juce::String(bool redo)> stepWords;
        };

        PlayStrip(Context, SynthAudioProcessor&, coolsynth::ui::InterfaceModel&, UiMap&, Actions);
        ~PlayStrip() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        void poll() override;

        /** The top bar and the strip (0.15.0, the designer's board: the strip's plates from 58, 126 high to 184, one short of his
            127 so that every part under it stays on whole pixels at 125, 150 and 175 % (a multiple of 4, as 164 was)). */
        static constexpr int height = 184;
        /** WP40 (D566, the designer's board): with the lid open the tab row stands 10 under the strip, 28 high, and the
            Pinned bar 10 under it, 88 high (its section 98, the gap included). */
        static constexpr float openTabRowTop = 194.0f, openTabRowHeight = 28.0f;
        static constexpr int openLidRowHeight = 38, pinnedBarHeight = 98;
        /** WP42: the closed lid's two buttons, the designer's 130 by 40. */
        static constexpr float closedButtonHeight = 40.0f;
        /** The lid's button and the Pinned button on the board. The lid open (WP40): the designer's Close the lid and Hide
            pinned, their words in Inter and 12 each side, 8 apart at the tab row's right end (to 1264), 28 high. The lid
            closed (WP42): his column of 130 at the lanes' right, Open the lid 40 high at the lanes' top and the Pinned
            button 10 under it; `pinned`: the Pinned bar shows (the lanes' top follows it). */
        [[nodiscard]] static juce::Rectangle<float> lidButtonArea(bool open, bool pinned = true);
        [[nodiscard]] static juce::Rectangle<float> macrosButtonArea(bool open = false, bool pinned = true);
        /** The two sections the board lays out (Board::layOut). */
        [[nodiscard]] Section& lidRow() noexcept;
        [[nodiscard]] Section& macroStrip() noexcept;

        /** The live pass (WP08): the "Out" meter from the record's main output, at the pass's time; the scope from the
            record's scope (0.10.2, WP32: the stage the strip asked the engine for). */
        void showLive(const coolsynth::synth::v3::LiveFrame&, double secondsNow);
        /** No record for restAfterSeconds (0.9.7, WP23): the meter falls at its rate from where it stands, the scope at
            rest ("Play a note"), as silence would draw them. */
        void rest(double secondsNow);
        static constexpr double restAfterSeconds = 0.25;
        /** Volume's "Out" meter for read_screen (meter.out): each column's level and peak, the clip's cell. */
        [[nodiscard]] juce::String meterSays() const;
        /** Whether Volume's clip cell is red ("Clip" in its value line), held 1.5 s. */
        [[nodiscard]] bool meterClipLit() const;
        /** A fader's meter (0.10.2, WP32; 0 Layer A, 1 Layer B, 2 Effects, 3 Volume) as it shows now: each column's level
            and held peak in dBFS (levels::floorDb: nothing), where it is drawn in the meter's own rows (its top cell's top
            0, the columns from 6 to the foot at 64; -1: not drawn), where amber starts, and its lamp (Volume: the clip's
            cell red; the others: the "over 0 dBFS" triangle filled). `area`: the meter in the strip. */
        struct MeterReading
        {
            std::array<float, 2> levelDb { levels::floorDb, levels::floorDb }, peakDb { levels::floorDb, levels::floorDb };
            std::array<int, 2> fillTop { -1, -1 }, tickTop { -1, -1 };
            int amberFrom = 0, foot = 0;
            bool lamp = false;
            juce::Rectangle<int> area;
        };
        [[nodiscard]] MeterReading meterOf(int fader) const;
        /** A fader's meter as read_screen gives it on the fader's line: "meter left -12.0 dB, right -13.0 dB, peak -9.0 dB
            and -10.0 dB, not over" (Volume's "no clip" or "clipped: ..."). */
        [[nodiscard]] juce::String faderMeterSays(int fader) const;

        /** The 8 macros, then Glide, Brightness, Space, then the faders Layer A, Layer B, Effects and Volume. */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** A macro's name, as something to drag (WP09, macro.N.name): its box in the Macros strip, after the handle. */
        [[nodiscard]] juce::Rectangle<float> macroNameArea(int macro) const;
        /** The handle before a macro's name (q14 A, after 0.11.0; was D420's grip of 2 by 3 dots): 15 square at the
            place's x + 52, 9 down the plate, the name 5 after it; in the Macros strip. */
        [[nodiscard]] juce::Rectangle<float> gripArea(int macro) const;
        static constexpr float handleSize = 15.0f, handleTop = 9.0f, handleToName = 5.0f;
        /** A macro's knob has its handle and drags as a source; a pin, a default and a free knob not (WP31). */
        [[nodiscard]] bool hasGrip(int macro) const;
        /** A drag from a handle starting (q14 A): the board opens the lid when it is closed, so there is a knob to drop on. */
        std::function<void()> onHandleDrag;
        /** The hint of a macro's handle (WP35): "Warmth · drag onto a knob to assign · click: arm" (armed "click: done"), for
            one that moves nothing "Warmth moves nothing yet · drag onto a knob to assign · click: arm". */
        [[nodiscard]] juce::String handleHint(int macro) const;
        /** The hint of a macro's name (its click selects, its drag assigns): "Warmth · drag the handle onto a knob to assign". */
        [[nodiscard]] juce::String nameHint(int macro) const;
        /** A handle's click (WP35): the board arms that macro, or ends it when it is armed. */
        std::function<void(int knob)> onArmMacro;
        /** Knob `knob`'s place (1 to 8) drawn armed: its handle filled in the ink, "Armed" in place of its tag; 0 none. */
        void markArmed(int knob);
        [[nodiscard]] int macroArmed() const noexcept { return armedPlace; }
        /** What knob N is for the MCP (WP31): "a pin to A · Ladder · Cutoff (pA.p1.p1)", "its default, Glide A", "a macro
            moving 3 settings", "free". */
        [[nodiscard]] juce::String kindWords(int macro) const;
        /** A setting's place as its card names it (WP33): "A · P1 Ladder", "Master · F2 Reverb"; else its pin tag. */
        [[nodiscard]] juce::String placeWordsOf(const juce::String& parameterId) const;
        /** A pinned setting's own name as its knob letters it ("Cutoff"), the player's rename aside. */
        [[nodiscard]] static juce::String pinnedSettingName(const juce::RangedAudioParameter&);
        /** A macro's name's capitals' middle, in the Macros strip. */
        [[nodiscard]] float macroNameMiddle(int macro) const;
        /** The CPU reading's colour (D406): the lettering's ink, yellow from 60 %, red from 90 %, darker on silver. */
        [[nodiscard]] static juce::Colour cpuColour(const kit::Palette&, int percent);
        [[nodiscard]] juce::String says() const;           // the top bar as text: name, room and kind, tempo, load
        /** The app owns the tempo (0.9.5, D474 A): TAP shows left of the tempo and the tempo is a value; else (a host)
            the host's tempo is shown and nothing sets it. The editor fills it; none: a host. */
        std::function<bool()> appOwnsTempo;
        /** U8 (0.9.5): " · moves A · P2 Ladder Cutoff +40 %, B · Amp Level -10 %", what a macro (0 to 7) moves now, from
            the routings, the largest first; empty when it moves nothing. */
        [[nodiscard]] juce::String macroMoves(int macro) const;
        /** The room line as it fits its room (0.9.5: SAVE takes 61 px of it): whole, else cut with an ellipsis, as the
            hint line cuts; its whole words are on the hint line then. */
        [[nodiscard]] static juce::String roomFitted(const juce::String& caps, float room);
        /** The home row's letters as the computer keys' layout prints them ("A S D F G H J K L"); the editor fills it. */
        std::function<juce::String()> homeRow;
        /** The opening's words (0.9.5, WP19 Part 3): its amber lead, then the rest, in the case the player reads them. */
        [[nodiscard]] juce::String openingLead() const { return "Play a note:"; }
        [[nodiscard]] juce::String openingRest() const;
        /** Save (K12): what the top bar's Save does; the board opens Save sound. */
        std::function<void()> onSave;
        /** Tests: TAP's clock in milliseconds; none: the computer's. */
        std::function<double()> tapClockForTesting;
        /** A free knob's "+" clicked (0.11.0, WP34 bundle 4, q1 A): pick mode for knob `knob` (1 to 8); the board runs it. */
        std::function<void(int knob)> onPick;
        /** A free knob's "+" pressed and moved 5 (q1 C): the drag that pins knob `knob` onto a setting, from the "+"; its
            moves and its drop go through Actions::moveDrag and dropDrag as a macro's do. */
        std::function<void(int knob, const juce::Component& from)> onPinDrag;
        /** Knob `knob`'s place (1 to 8) drawn lit as q1 draws it (0.11.0 repair): the ink's wash, its 1.5 edge, a free
            knob's "+" ring whole and its number and "Free" in the ink; noted as a "pick place". Pick mode's knob, else a
            free "+" the pointer rests on; 0 none. Each lit state's still picture is kept: pointing redraws nothing. */
        void lightPlace(int knob);
        [[nodiscard]] int placeLit() const noexcept { return litPlace; }
        /** The x on a pinned place of the open Pinned bar (0.16.1, the designer's board) clicked: the board unpins knob
            `knob` (1 to 8), one undo step, as the knob menu's Unpin. */
        std::function<void(int knob)> onUnpin;
        /** Where the pointer rests (the board's hover, or null): a pinned place's x is drawn only while the pointer is on
            the place or the place's knob or x has the keys' focus, as a card's x (WP39). */
        void pointerOn(const juce::Component*);
        /** Whether place `knob`'s (1 to 8) x is drawn now. */
        [[nodiscard]] bool unpinCrossDrawn(int knob) const;
        /** A click (a press let go without a move) on a macro's knob or name (after 0.11.0): the board selects it. */
        std::function<void(int knob)> onSelectMacro;
        /** Knob `knob`'s place (1 to 8) marked as the selected macro: a wash of the macro's own colour, 14 % (Ice) or
            10 % (Fresh), its edge 1.5 in that colour, radius 6, as the lit place's; noted as "macro selected". 0 none. */
        void markMacro(int knob);
        [[nodiscard]] int macroMarked() const noexcept { return markedMacro; }
        /** True for a macro's knob or its name and grip, or a part of them. */
        [[nodiscard]] bool isMacroPart(const juce::Component*) const;
        /** A place's lit area in the Macros strip: the knob's x - 4, the plate's top + 3, 148 by 58 (q1's drawing). */
        [[nodiscard]] juce::Rectangle<float> placeArea(int knob) const;
        /** The opening's line in the empty layer B's place (0.9.5, WP19 Part 3 B), shown until the first note. */
        [[nodiscard]] bool openingShown() const noexcept { return openingLineShown; }
        /** K11: each knob's controller marks as drawn, "Warmth 1, Glide 5, Layer A F1, Volume 8 F4" (none: "none"), and
            K10's free macros' words, "Macro 5 → Glide"; for read_screen and the tests. */
        [[nodiscard]] juce::String controllerMarksSay() const;
        /** K11: where knob n's first mark is drawn, in its section: a macro's (0-7) after its tag in the Macros strip, an
            Always knob's (8-10) at its box's top left, a fader's (11-14) at its column's top left, a second one under it. */
        [[nodiscard]] juce::Point<float> marksOrigin(int knob) const;
        /** The chain as text: each layer's chips with the name and second line each shows, the master's, the slots
            switched off and left out; "crowded" when it takes the three short lines. */
        [[nodiscard]] juce::String pictureSays() const;
        /** The scope for read_screen (WP32): its head, the stage, who, the note, its frequency, synced or free-running. */
        [[nodiscard]] juce::String scopeSays() const;
        /** The stage the scope shows, as the chip's card ("A.P1", "B.AMP", "M.F2"), outputCard for "→ Out"; empty:
            nothing chosen (the newest voice after its Amp in the layer in view). */
        [[nodiscard]] const juce::String& chosenStage() const noexcept { return chosen; }
        /** chosenStage() while "→ Out" has chosen the main output for the scope. */
        static inline const juce::String outputCard { "OUT" };

        /** The scope as drawn now (0.10.2, WP32): what the strip asks the engine for (LiveTap::askScope's code, -1 the
            default, and the layer in view), the head, and from the newest record the stage, who, the note, the
            frequency, the words under the box and the 192 columns as drawn (each column's low and high, -1 to 1 of the
            trace's swing, from the box's left edge + 4, a column a pixel). */
        struct ScopeReading
        {
            int asked = -1, layer = 0;
            juce::String head, whoWords;   // "Scope · A · Ladder", "Newest voice" or "All voices"
            int stage = -1, who = 0, note = -1;
            float hz = 0.0f, peak = 0.0f;
            bool resting = true;           // nothing playing: the flat line, "Play a note", "No note"
            juce::String noteWords, syncWords; // "E4 · 329.6 Hz", "synced to its pitch"
            std::array<float, 192> low {}, high {};
        };
        [[nodiscard]] ScopeReading scopeShown() const;
        /** The scope's places (WP32 "The drawing's measures"), in the strip's coordinates: its box, the line under it,
            and the first column's left edge (the box's left + 4: the 192 columns centred in its 200). */
        [[nodiscard]] static juce::Rectangle<float> scopeBoxArea();
        [[nodiscard]] static juce::Rectangle<float> scopeLineArea();
        static constexpr float scopeColumnsFrom = 4.0f, scopeSwingPixels = 34.0f; // 0.15.0: the box 80 high
        /** The scope's frequency as the line under its box says it: "329.6 Hz". */
        [[nodiscard]] static juce::String hzWords(float hz);

        /** One stage of the chain: its tag (empty for Amp), its colour, its name (its type), its trace. */
        struct Block
        {
            juce::String code, name;
            int colour = 0; // 0 a source, 1 a filter or shaper, 2 an effect, 3 the amp
            int wave = -1;  // its waveform in the live record: a layer's traces 0 to 12, the master's 0 to 5
            // its chip's second line (WP29): an SVF's or a Ladder's Mode, a VA's shape, the item the card prints; empty
            // for every other type
            juce::String mode;
            // K15 (0.9.6): a source whose own file is not there: its path; the chip reads "! Missing" in the red
            juce::String missing;
            // WP34 (0.11.0): a source's combine mode while it acts on the source before it ("Sync", "Ring", "FM", "AM",
            // "Live"), printed in the "+"'s place; empty: the "+"
            juce::String join;
            // 0.11.0 (WP34 bundle 3): its type as shown ("Saturator", "Distortion"; empty: `name`) and its place in
            // words by the one rule ("A · VA 2", "A · Grain FX", "Master · Reverb 2"; empty: from its code)
            juce::String word, place;
            bool operator==(const Block&) const = default;
        };
        struct Picture
        {
            std::array<std::vector<Block>, 2> layers; // each layer's stages that sound: sources, filters and shapers, Amp, inserts
            std::vector<Block> effects;               // the master effects that sound
            juce::StringArray off;                    // the filled slots switched off, left out (D417): "A G2 Noise", "Master F1 Delay"
            int muted = -1;                           // the layer not heard while the other is soloed, darkened (U6); -1 none
            bool operator==(const Picture&) const = default;
        };

        /** One chip as laid on the strip, in the strip's coordinates. */
        struct Chip
        {
            Block block;
            int row = 0;                 // 0 layer A, 1 layer B, 2 the master's
            juce::Rectangle<float> area;
            juce::String shown, detail;  // its name and its second line as printed (crowded: the short name, no line)
            juce::String card;           // "A.P1", "B.AMP", "M.F2"
        };
        /** A join printed between two chips ("+", the arrow), or a word ("→ Out", "A + B →"). */
        struct Join
        {
            juce::Rectangle<float> area;
            juce::String text;
            int kind = 0;       // 0 a "+" or a combine mode's word (WP34), 1 an arrow (drawn: the faces lack U+2192), 2 an arrow then text, 3 text then an arrow
            bool small = false; // the crowded lines' 11 for 12
            juce::String card;  // a join between two sources: the card of the source after it ("A.G2"); else empty
        };
        /** A join's width before a source (WP34): the "+"'s 14 (10 crowded), or 3 + its mode's word + 3 in Archivo
            SemiCondensed 600 11 (10 crowded). */
        [[nodiscard]] static float joinWidthOf(const juce::String& word, bool crowded);
        struct Chain
        {
            std::vector<Chip> chips;
            std::vector<Join> joins;
            bool crowded = false;
            float bracketX = -1.0f;         // the bracket from both rows to the master's, or -1
            std::array<bool, 2> empty {};   // a layer with no chips
            std::array<float, 2> ends { -1.0f, -1.0f }; // each layer's row's right end, -1 for none
            float right = 0.0f;             // the chain's right end ("→ Out"'s)
        };
        /** The chain laid out for a picture (WP29's topStrip): its two rows of 40 at 64 and 112, the master's at 88 after
            the bracket; wider than its 568, the three short lines of 26 at 60, 92 and 124. */
        [[nodiscard]] static Chain layOutChain(const Picture&);
        /** A type's short name from the approved list (WP10 chunk 2, D412, D413), the type itself where it has none. */
        [[nodiscard]] static juce::String shortNameOf(const juce::String& type);

        [[nodiscard]] const Picture& pictureShown() const noexcept { return picture; }
        [[nodiscard]] const Chain& chainShown() const noexcept { return laid; }

        /** A chip's level bar (0.10.2, WP32) as it shows now, by the chip's card ("A.P1", "B.AMP", "M.F2"). */
        struct BarReading
        {
            LevelBar::State state = LevelBar::State::rest;
            float levelDb = levels::floorDb, peakDb = levels::floorDb; // on its scale; floorDb: nothing
            bool voice = false; // a voice stage (G1 to P3, "a voice"), else the bus (dBFS)
        };
        [[nodiscard]] std::optional<BarReading> barOf(const juce::String& card) const;
        /** Where a chip's bar is drawn (the chip at `area`, full or crowded), in the strip's coordinates: its track. */
        [[nodiscard]] static juce::Rectangle<float> barTrackArea(juce::Rectangle<float> area, bool crowded);
        /** The rows the bar repaints (its notch standing out of it included), in the chip's own coordinates. */
        [[nodiscard]] static juce::Rectangle<int> barStripOf(juce::Rectangle<float> area, bool crowded);
        /** What follows a chip on the chain and whether that bends (WP32's clipping map): the hint line's second
            sentence, "Goes on to the Amp and LoFi; nothing after it bends". `hot`: the hard form's ending. */
        [[nodiscard]] juce::String followsWords(const juce::String& card, bool hot) const;
        /** Whether a type bends what it is given by design (WP32's clipping map): a filter's or a Drive's tanh, a
            feedback line's. */
        [[nodiscard]] static bool bendsWhatItIsGiven(const juce::String& type);
        /** The scope's trace as last drawn, its largest swing from its middle line over the drawing's 28: 1 for a trace
            that sounds, 0 for a flat one (one value). */
        [[nodiscard]] std::vector<float> tracePeaks() const;
        /** How many times the scope's trace asked to be repainted since the strip was made. */
        [[nodiscard]] int traceRepaints() const noexcept { return traceRepaintCount; }

    private:
        [[nodiscard]] Picture pictureNow() const;
        /** The picture and its layout taken anew: the chips' places, names and hints, the kept image. */
        void showPicture(Picture);
        /** The slots' switches, one bit each, on: what the chain leaves out follows them. */
        [[nodiscard]] std::uint64_t switchesNow() const;
        /** The sources' combine modes (WP34), 3 bits a slot, A's G1 to G3 then B's: the chain's words follow them. */
        [[nodiscard]] std::uint32_t combinesNow() const;
        std::vector<std::atomic<float>*> combines; // pA.g1.combine … pB.g3.combine
        std::vector<std::atomic<float>*> amounts;  // pA.g1.amount … pB.g3.amount (above 0 or not, 0.11.0 bundle 3)
        std::uint32_t shownCombines = 0;
        /** A layer's source as the panel names it (WP34's rule): its type, numbered "VA 2" when the layer's sources hold
            two or more of it, in slot order. */
        [[nodiscard]] juce::String sourceNameOf(int layer, const juce::String& code) const;
        /** The joins between sources (WP34): each its view, named chain.A.G2.join, its click the chip's after it. */
        class JoinView;
        std::vector<std::unique_ptr<JoinView>> joinViews;
        void showJoins();
        /** The second-line settings of the stages the picture shows, with their values now: one changed, the chain
            follows it. */
        void watchModes();
        void chooseChip(const Chip&);
        void showLetterHints();
        [[nodiscard]] juce::String roomNow() const;
        /** The sound's name, and " (edited)" after it while it is edited (D421). */
        [[nodiscard]] juce::String nameShown() const;
        void bindKnobs();
        /** K10, K11: the controller's marks on the macros, the Always knobs and the faders, and each free macro's tag
            words, as the lid and the page hand the knobs out now; true when any changed (they are in the kept images). */
        bool followController();
        std::array<juce::StringArray, 15> marksShown; // the 8 macros', then Glide's, Brightness', Space's and the 4 faders'
        std::array<bool, 8> freeShown {};             // the macros drawn Free
        int pinnedShownCount = -1;                     // the Pinned button's N as lettered (WP31)
        std::array<int, 8> kindsShown {};             // each knob's InterfaceModel::KnobKind as drawn (WP31)
        std::array<juce::Colour, 8> tagHues {};       // a pin's tag words in its section's colour (WP31)
        /** The voice count 8 before the CPU reading's first letter (D406). */
        void placeVoices();
        /** Volume's turn (D406): the master volume to its top at four fifths, then the boost to +12 dB, as the old
            Master fader and a controller's fader 4 run (D225, D228). */
        [[nodiscard]] coolsynth::controls::Knob::Travel volumeTravel();
        /** The lid's button as the lid is: "Open the lid ▾" in the lid's row, or "Close the lid ▴" in the tab row; the
            Macros button with it. */
        void showLid(bool open);
        /** The Macros button as the strip is: "Macros ▾", or "Macros ▴" filled. */
        void showMacrosButton();
        /** The Macros strip's still part, into its section's image. */
        void paintMacroStrip(juce::Graphics&, const Section&) const;
        /** The scope's head and the chosen stage's words. */
        [[nodiscard]] juce::String scopeHead() const;
        /** The strip's kept image, the Macros strip's and the lid row's, made again. */
        void remakeAll();
        /** Each macro's tag as it would read now (macroTagOf); true when one changed. */
        bool followTags();
        /** The opening's words' place on layer B's row (play.opening). */
        void placeOpening();
        /** A knob's or a fader's still part, pale or faint as it is, and its name when `nameToo`, at `origin` (its place
            in the section that draws it). */
        void paintKnobStill(juce::Graphics&, const coolsynth::controls::Knob&, juce::Point<float> origin, bool free, bool dimName, bool nameToo) const;
        void paintChain(juce::Graphics&) const;
        void paintChip(juce::Graphics&, const Chip&, bool silent) const;
        void paintJoin(juce::Graphics&, const Join&) const;
        int tabShown = -1; // the tab whose layer letter is in ink
        /** The chip chosen for the scope, or null (nothing chosen, or "→ Out"). */
        [[nodiscard]] const Chip* chosenChip() const;
        /** The layer in view: the tab's, or the last layer's tab while another tab is up. */
        [[nodiscard]] int layerInView() const;
        /** What the scope asks the engine for (LiveTap::askScope): the chosen chip's code, 48 for "→ Out", -1 for the
            default; and the head's words and colour for it. */
        [[nodiscard]] int scopeCodeNow() const;
        [[nodiscard]] juce::String scopeWhoWords() const;
        /** Nothing chosen and the engine showing the tail on the main output (D563): the head says "Output", "Tail". */
        [[nodiscard]] bool defaultOnTail() const;
        [[nodiscard]] juce::Colour scopeHue() const;
        /** The ask sent to the engine when it changed (a chip chosen, "→ Out", the layer in view). */
        void followScopeAsk();
        int askedCode = -2, askedLayer = -1;
        /** "→ Out" clicked: the main output on the scope. */
        void chooseOutput();
        class OutSpot;
        std::unique_ptr<OutSpot> outSpot;
        /** "→ Out"'s spot over its words on the chain, shown while the chain prints them. */
        void placeOutSpot();

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        Actions actions;

        CapButton previous, next, prefs, panic, lid, macrosButton; // Panic (D404) left of Prefs
        CapButton arp; // the arp the Arp and Chord box edits, on and off (WP10 chunk 7, D415)
        CapButton tap; // TAP (0.9.5, D474 A): 8 before the tempo in the app, the tempo from the player's taps
        coolsynth::ui::TapTempo taps;
        bool tapShown = false;
        /** TAP shown or not (the app, or a host): the Arp cap and the room line move by its room, the image made again. */
        void showTap(bool shown);
        TextLine openingLine; // the opening's words to a screen reader and the MCP (play.opening); painted in the strip
        bool openingLineShown = false;
        CapButton revert; // the sound back as loaded, shown only while it reads "(edited)" (WP10 chunk 6, D430)
        CapButton saveCap; // Save sound (K12, 0.9.5), 8 after the sound's "›", before Revert
        bool revertShown = false;
        /** Revert shown or not: the room line after it moves, and the kept image is made again. */
        void showRevert(bool shown);
        // Undo and Redo (WP15, TODO 53), curved arrows before Panic as Serum 2 has them at its header's right: dim, not
        // hidden, with nothing to undo or redo; each names its step on hover
        CapButton undoCap, redoCap;
        /** Each lit or dim as there is a step, its words naming it; the kept image made again when one changed. */
        void followSteps();
        Readout name, room;
        TempoWell tempo; // the app's tempo as a value, the host's as a reading (0.9.5)
        Readout voices, load;
        class LidRow;
        class MacroPlate;
        std::unique_ptr<LidRow> lidRowSection;
        std::unique_ptr<MacroPlate> macroPlate;
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 8> macros;
        class MacroName;
        std::array<std::unique_ptr<MacroName>, 8> macroNames; // a macro's name, dragged onto a knob (WP09)
        class MacroHandle;
        std::array<std::unique_ptr<MacroHandle>, 8> macroHandles; // a macro's handle (q14 A): dragged onto a knob, a press selects
        class PickSpot;
        std::array<std::unique_ptr<PickSpot>, 8> pickSpots; // a free knob's "+" (WP34 bundle 4): a click picks, a drag pins
        class UnpinCross;
        std::array<std::unique_ptr<UnpinCross>, 8> unpinCrosses; // 0.16.1: a pinned place's x in the open Pinned bar
        int litPlace = 0; // the place drawn lit (0.11.0 repair): pick mode's knob or a pointed free "+", 1 to 8; 0 none
        int markedMacro = 0; // the selected macro's place, 1 to 8; 0 none
        int armedPlace = 0;  // the armed macro's place (WP35), 1 to 8; 0 none
        void paintHandle(juce::Graphics&, int macro) const; // q14 A's handle, in the kept image
        void showPlaces(); // the kept picture of the lit and the marked place
        void placeMacroNames();
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 3> always; // Glide, Brightness, Space
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 4> faders; // Layer A, Layer B, Effects, Volume
        std::array<juce::String, 8> macroTags;                            // each macro's tag as printed
        [[nodiscard]] juce::String macroTagOf(int macro) const;
        Picture picture;
        Chain laid;
        juce::String chosen;
        std::array<juce::String, 8> shownNames;
        juce::String shownGlideName { "Glide" }; // Glide with its layer while both play (WP27 repair)
        bool lidShownOpen = false, macrosShownOpen = false;
        class Meter;
        std::array<std::unique_ptr<Meter>, 4> meters; // each fader's (WP32): Layer A, Layer B, Effects, Volume's "Out"
        // One per chip the chain can show (13 a layer, 6 master effects): its click, its hint and its name in the map;
        // made once, shown or hidden as the picture changes, never deleted
        class ChipView;
        std::vector<std::unique_ptr<ChipView>> chipViews;
        class Scope;
        std::unique_ptr<Scope> scope;
        bool headOnTail = false; // the head last drawn for the default's tail (D563)
        class LetterSpot;
        std::array<std::unique_ptr<LetterSpot>, 2> letters; // the layer letters' hints (WP11)
        std::vector<std::atomic<float>*> switches;          // pA.g1.on … pB.i6.on, f1.on … f6.on
        std::uint64_t shownSwitches = 0;
        std::vector<std::pair<juce::RangedAudioParameter*, float>> modesShown; // each shown stage's second line and its value
        int traceRepaintCount = 0;
        /** The chips' bars (WP32) from a record, or falling at rest with none (`frame` null): each repaints its bar's rows
            when a pixel or its state moved; a chip turning silent or back makes the kept image follow (its name dims). */
        void followBars(const coolsynth::synth::v3::LiveFrame* frame, double secondsNow);
        /** The chips drawn silent in the kept image, one bit each by their place in the chain. */
        std::uint64_t silentShown = 0;
        void showSilent(std::uint64_t silent);
    };
}
