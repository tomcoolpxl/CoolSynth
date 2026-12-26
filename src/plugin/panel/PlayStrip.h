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
#include "plugin/panel/AboutBox.h"
#include "plugin/panel/LevelBar.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/TempoWell.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }
namespace coolsynth::synth::v3 { struct LiveFrame; struct LiveScope; }
namespace coolsynth::midi { enum class Place; }

/*
    The Play strip (D375, WP04; 0.10.0's top strip, WP29 bundle 2), always on the board: the top bar (the sound's name
    with the buttons before and after it, its room and kind, the tempo, the processor's load, Undo and Redo, Panic,
    Prefs), and under it the strip (docs/design/mockups/coolsynth-redesign-r1.html, topStrip): the chain of chips per
    layer and the master's, the scope with the chosen stage's live trace, the Always plate with Glide, Brightness and
    Space and the four faders, a meter on each (0.10.2, WP32; Volume's the OUT meter). It owns two sections the board lays out under it: the
    lid's row (the lid's button, and the Macros button while the lid is open, at the tab row's right end) and the Macros
    strip (always with the lid closed, behind its button with the lid open).
    0.25.0 (D604, the designer's "Consolidate master stuff"): the top bar holds the logo, TAP in the app, the tempo, Undo
    and Redo, the Arp button with its lamp, and at the right the voices and CPU, Panic and the gear (Prefs). The lid's
    row is the bar's middle and right plates: the sound's name group with Save and Revert, the eye and the view switch
    (Controls, Play, Editor, Keys). The Macros strip is the pinned row: his lane and card round eight places, no tab.
    Under the top bar the top card: the chain plate (the chain of one-line chips with chevrons and bridges, the master
    effects in columns after a bracket, the scope with its padlock) and the faders plate (four lettered faders, each
    with its meter window); under them the six sliders, Balance, Detune, Spread, Glide, Brightness, Space. The Always
    plate is gone.
    0.34.0 (D666, D667): under the plates one low row, 28 high: Brightness and Space lying at the left, the sound's
    unit (‹, the name with its ▾, ›) on the scope's left edge, the Init | Save | Revert block on the faders' plate's right
    edge (the lid row's section). Balance, Layer Detune, Layer Spread and Glide left the strip for the Layer lane.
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
            // the card's name after "card.": "A.G1", "B.AMP", "M.F2"; a master effect's layer is the layer in view. D605:
            // a link between two sources clicked, "A.G2.combine": the combine block before G2 in hand
            std::function<void(int layer, const juce::String& card)> openCard;
            std::function<void()> openBrowser; // a click on the sound's name: the sound browser (D427, WP10 chunk 8)
            // a macro's name dragged onto a knob (WP09, D389, D420): the drag started from it, moved, let go
            std::function<void(int source, const juce::Component& from)> startDrag;
            std::function<void(const juce::MouseEvent&)> moveDrag, dropDrag;
            // Undo and Redo on the top bar (WP15, TODO 53): the step taken back or done again, named on the hint line
            std::function<void(bool redo)> undoStep;
            // the words for the step either would take now ("Undo: B · P1 Ladder · Cutoff", "Nothing to undo")
            std::function<juce::String(bool redo)> stepWords;
            // 0.25.0 (D604): the view switch's Play and Keys (Controls is toggleMacros, Editor toggleLid); last, so the
            // board's list of the ones above still reads in order
            std::function<void()> togglePlay, toggleKeys;
            // 0.32.0 (D647): a click on a row's letter picks its layer
            std::function<void(int layer)> pickLayer;
        };

        PlayStrip(Context, SynthAudioProcessor&, coolsynth::ui::InterfaceModel&, UiMap&, Actions);
        ~PlayStrip() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        void poll() override;

        /** The top bar and the top card (0.34.0, D666: the card from 56 to 216 with its chain plate, faders plate and low
            row; topLayout::stripHeight). */
        static constexpr int height = topLayout::stripHeight;
        /** The pinned row's section (0.34.0, D666): 8 of ground and the designer's card, 68 high. */
        static constexpr int pinnedBarHeight = topLayout::sectionGap + topLayout::pinnedLaneHeight; // 76
        /** 0.34.0 (D667): where the board lays lidRow(), the low row's right part (topLayout::soundRow): the sound's unit
            and the Init | Save | Revert block. */
        [[nodiscard]] static juce::Rectangle<int> barRowBounds();
        /** 0.34.0 (D667): a part of the low row in the board's pixels: "previous", "name", "next", "unit" (the three
            joined), "init", "save", "revert", "block" (the three joined); empty for any other word. */
        [[nodiscard]] static juce::Rectangle<float> lowRowPart(const juce::String& part);
        /** The block's segment the pointer is on, drawn a step lighter (0 Init, 1 Save, 2 Revert; -1 none). Save and Revert
            with nothing to save stay as they are. */
        void pointSegment(int segment);
        [[nodiscard]] int segmentPointed() const noexcept { return segmentLit; }
        /** Whether Save's lamp and the light words are drawn (the sound edited when the row was last drawn). */
        [[nodiscard]] bool editedDrawn() const noexcept { return editedShown; }
        /** 0.34.0 (D662): the logo in the title bar, a button: its click opens and closes the About box ("logo"). */
        [[nodiscard]] juce::Component& logo() noexcept;
        [[nodiscard]] AboutBox& aboutBox() noexcept { return *about; }
        /** The logo's place in the strip: the title's picture, 16 to 183, on the bar's buttons' line (10 to 38). */
        [[nodiscard]] static juce::Rectangle<float> logoArea() { return { 16.0f, 10.0f, 167.0f, 28.0f }; }
        /** The two sections the board lays out (Board::layOut): the bar's middle and right plates, and the pinned row. */
        [[nodiscard]] Section& lidRow() noexcept;
        /** 0.33.0 (D653): the navigation's recesses and buttons in the top bar (Editor::hostIn): drawn under the buttons,
            and the bar's row after them moves to 10 after the last recess. */
        void setNavigation(const std::vector<juce::Rectangle<float>>& recesses, const std::vector<juce::Rectangle<float>>& buttonAreas);
        /** Where the bar's row starts now (TAP in the app, else the tempo). */
        [[nodiscard]] float barRowStart() const noexcept { return rowStartNow; }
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
            and held peak in dBFS (levels::floorDb: nothing), where it is drawn in the meter's own rows (0.25.0, D604: the
            bars inside the designer's window, from 0 to the foot at 87; -1: not drawn), where -6 dB lies (amberFrom:
            his bars are one colour, so it is a place, not drawn), and its lamp (Volume: the output's clip held, "Clip"
            in its value line; the others: over 0 dBFS held; neither drawn on the meter now). `area`: the bars in the
            strip. */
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

        /** The 8 macros, then the low row's two sliders (0.34.0, D667: Brightness, Space; 0.25.0 to 0.33.0 had six,
            Balance, Detune, Spread and Glide before them), then the faders Layer A, Layer B, FX Mix and Volume: 14. */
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
        [[nodiscard]] juce::String says() const;           // the top bar as text: name, tempo, load (0.25.0: the room is the sound list's)
        /** The room line's words (0.25.0, D604: no longer on the main screen; the sound list shows them): "Workshop ·
            Lead", "A Main Stage · B Conservatory", "Loading Glockenspiel…" while a sampled instrument is read in. */
        [[nodiscard]] juce::String roomWords() const;
        /** The app owns the tempo (0.9.5, D474 A): TAP shows left of the tempo and the tempo is a value; else (a host)
            the host's tempo is shown and nothing sets it. The editor fills it; none: a host. */
        std::function<bool()> appOwnsTempo;
        /** U8 (0.9.5): " · moves A · P2 Ladder Cutoff +40 %, B · Amp Level -10 %", what a macro (0 to 7) moves now, from
            the routings, the largest first; empty when it moves nothing. */
        [[nodiscard]] juce::String macroMoves(int macro) const;
        /** The room line as it fits `room`: whole, else cut with an ellipsis, as the hint line cuts (0.25.0: the sound
            list may letter it so). */
        [[nodiscard]] static juce::String roomFitted(const juce::String& caps, float room);
        /** The home row's letters as the computer keys' layout prints them ("A S D F G H J K L"); the editor fills it. */
        std::function<juce::String()> homeRow;
        /** The opening's words (0.9.5, WP19 Part 3): its amber lead, then the rest, in the case the player reads them. */
        [[nodiscard]] juce::String openingLead() const { return "Play a note:"; }
        [[nodiscard]] juce::String openingRest() const;
        /** Save (K12): what the bar's Save does while the sound is edited (0.25.0: nothing while it is not); the board
            opens Save sound. */
        std::function<void()> onSave;
        /** 0.34.0 (one-layer-row-2, variant K): the one-layer row's "› More" (row.more) clicked: the board opens the Rack's
            layer big screen. */
        std::function<void()> onLayerMore;
        /** 0.34.0: the strip changed its form (one layer's two-line low row, or two layers' one line) and laid itself out
            again: its height is now heightNow(); the board lays the panel out again. */
        std::function<void()> onFormChanged;
        /** Whether the strip shows two layers' form (the low row one line, 216 high) or one layer's (two lines, 248). */
        [[nodiscard]] bool twoLayerForm() const noexcept { return formTwo; }
        [[nodiscard]] int heightNow() const noexcept { return topLayout::stripHeightFor(formTwo); }
        /** The one-layer row's knobs, line one then line two less Brightness and Space (the sliders' knobs, which take the
            grid's first two cells there): Glide, Pan, Transpose, Fine, Mode, Voices, Bend, Glide mode, Priority, Accent,
            Threshold, Slide, Unison voices. Hidden with two layers. */
        static constexpr int rowKnobCount = 13;
        [[nodiscard]] coolsynth::controls::Knob& rowKnob(int i) noexcept { return *rowKnobs[static_cast<std::size_t>(i)]; }
        /** The row's MCP names in grid order, line one then line two ("row.brightness" to "row.more"). */
        [[nodiscard]] static const juce::StringArray& rowNames();
        /** Tests: the form now, as the structure epoch would set it (one layer or two). */
        void followLayers();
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
        /** Where the pointer rests (the board's hover, or null). 0.25.0 (D604): a pinned place's x is always drawn, as the
            designer's page has it, so the pointer moves nothing here now. */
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
        /** K11: where knob n's first mark is drawn, in its section: a macro's (0-7) after its tag in the Macros strip, a
            slider's (8-9, 0.34.0) over its travel's left end, a fader's (10-13) under its value, a second one after it. */
        [[nodiscard]] juce::Point<float> marksOrigin(int knob) const;
        /** The chain as text: each layer's chips with the name each shows and its link (a chevron, or the bridge with
            its combine mode), the master's columns, the slots switched off and left out; "narrowed" with the chips'
            width when they are narrower than in full; D605: each link between sources, a flag or a "+". */
        [[nodiscard]] juce::String pictureSays() const;
        /** The scope for read_screen (WP32): the stage, who, the note, its frequency, synced or free-running; 0.25.0
            (D604): locked or not. */
        [[nodiscard]] juce::String scopeSays() const;
        /** The stage the scope shows, as the chip's card ("A.P1", "B.AMP", "M.F2"), outputCard for the main output (a
            click on the scope, 0.25.0); empty: nothing chosen (the newest voice after its Amp in the layer in view). */
        [[nodiscard]] const juce::String& chosenStage() const noexcept { return lockedScope ? lockedCard : chosen; }
        /** chosenStage() while the scope's click has chosen the main output. */
        static inline const juce::String outputCard { "OUT" };
        /** 0.25.0 (D604): the scope's padlock, scope.lock in the map; 0.29.0 (the designer's note of 20 December, item 2):
            locked, it pins the module the scope shows and the trace keeps moving live. A chip chosen while locked still
            takes its card and its fill but not the scope; a click on the scope does nothing; "Locked to A · Ladder"
            stands beside the padlock. Unlocked, the scope shows the chosen chip again. */
        [[nodiscard]] bool scopeLocked() const noexcept { return lockedScope; }
        void lockScope(bool locked);

        /** The scope as drawn now (0.10.2, WP32): what the strip asks the engine for (LiveTap::askScope's code, -1 the
            default, and the layer in view), the head, and from the newest record the stage, who, the note, the
            frequency, the words the hint line gives and the 192 columns as drawn (each column's low and high, -1 to 1 of
            the trace's swing; 0.25.0: spread over the box's 176 from its left + 2). */
        struct ScopeReading
        {
            int asked = -1, layer = 0;
            juce::String head, whoWords;   // "Scope · A · Ladder", "Newest voice" or "All voices"
            int stage = -1, who = 0, note = -1;
            float hz = 0.0f, peak = 0.0f;
            bool resting = true;           // nothing playing: the flat line ("No note" on the hint line)
            juce::String noteWords, syncWords; // "E4 · 329.6 Hz", "synced to its pitch"
            std::array<float, 192> low {}, high {};
        };
        [[nodiscard]] ScopeReading scopeShown() const;
        /** The scope's box (0.25.0, D604: the designer's 180 wide, 94 high, at the chain plate's right, 12 in), in the
            strip's coordinates; the columns from its left + scopeColumnsFrom over its width less twice that. */
        [[nodiscard]] static juce::Rectangle<float> scopeBoxArea();
        static constexpr float scopeColumnsFrom = 2.0f, scopeSwingPixels = 40.0f; // 0.25.0: the box 94 high
        /** The scope's frequency as the line under its box says it: "329.6 Hz". */
        [[nodiscard]] static juce::String hzWords(float hz);
        /** The words under the scope's box for a record's scope: "E4 · 329.6 Hz", "on E4 · 329.6 Hz" for all voices,
            "E4 · no pitch"; "No note" at rest. The scope's own and the web trial's link (its scope topic). */
        [[nodiscard]] static juce::String scopeWords(const coolsynth::synth::v3::LiveScope&);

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
            // 0.25.0 (D604): a source's name as the panel numbers it (sourceNameOf: "VA 1" while the layer holds two
            // VAs, "VA" while one), its chip's one word; empty for the rest
            juce::String numbered;
            // 0.32.0 (D647): the main value the largest tile shows, its name and its value as the knob says it (a
            // source's Level, a filter's Cutoff, an effect's Mix, the Amp's Level); empty when the type has none
            juce::String valueName, value;
            bool operator==(const Block&) const = default;
        };
        struct Picture
        {
            std::array<std::vector<Block>, 2> layers; // each layer's stages that sound: sources, filters and shapers, Amp, inserts
            std::vector<Block> effects;               // the master effects that sound
            juce::StringArray off;                    // the filled slots switched off, left out (D417): "A G2 Noise", "Master F1 Delay"
            int muted = -1;                           // the layer not heard while the other is soloed, darkened (U6); -1 none
            bool opening = false;                     // 0.32.0: the opening's words show in layer B's place: one layer stays a row high
            bool operator==(const Picture&) const = default;
        };

        /** One chip as laid on the strip, in the strip's coordinates. */
        struct Chip
        {
            Block block;
            int row = 0;                 // 0 layer A, 1 layer B, 2 the master's
            juce::Rectangle<float> area;
            juce::String shown, detail;  // its one line as printed ("Ladder · LP12", "VA 1", narrowed "Ldr"), the mode in it
            juce::String card;           // "A.P1", "B.AMP", "M.F2"
            /** 0.32.0 (D647): its step, from its size: 0 smallest (under 64 wide: the short name centred, the bar), 1
                middle (the lamp, the name, the bar), 2 largest (full height and 76 wide or more: the lamp, the name, the
                small picture, the main value with its name, the bar). */
            int step = 0;
            /** 0.34.0 (D666, low-row-2026-12-23 part 1): a full-height tile narrower than 76 (step 0 or 1): the picture
                on top (8 to 34), the name under it (38 to 50; from 64 wide with the lamp), then by `tallValue`. */
            bool tall = false;
            /** For a tall tile, alike over the strip's tall tiles: 2 the main value's name and the value on the largest
                tile's lines (54, 65), when every tall tile holds both; 1 the value alone, when every one holds it; 0
                neither, the picture then 8 to 58 and the name 63 to 75. */
            int tallValue = 0;
        };
        /** 0.32.0 (D647): the tile steps' breaks and the tiles' widths: never narrower than 34 (the fullest chain over
            the strip), growing with free room up to 140. */
        static constexpr float tileFloor = 34.0f, tileLargest = 140.0f, tileMiddle = 64.0f, tileLargeWidth = 76.0f, tileLargeHeight = 80.0f;
        /** A tile's step for its size (Chip::step). */
        [[nodiscard]] static int tileStep(juce::Rectangle<float> area) noexcept
        {
            if (area.getWidth() < tileMiddle)
                return 0;
            return area.getHeight() >= tileLargeHeight && area.getWidth() >= tileLargeWidth ? 2 : 1;
        }
        /** What stands between two chips (0.25.0, D604): a chevron, or the bridge of a source combined with the one
            before it, its mode's word on it ("FM", "Syn", "Rng"); D605: a "+" between two sources simply mixed. */
        struct Join
        {
            juce::Rectangle<float> area; // the room between the two chips (a bridge fills it, 24 high)
            juce::String text;           // the bridge's word as drawn, "+" for a plain pair; empty for a chevron
            int kind = 0;                // 0 a bridge, 1 a chevron to the right, 2 a "+" (D605), 4 a chevron down (between a master column's chips)
            bool small = false;          // unused since 0.25.0
            juce::String card;           // a link (a bridge or a "+"): the card of the source after it ("A.G2"); else empty
        };
        /** A combine mode's word as the bridge letters it (the designer's: Sync "Syn", Ring "Rng", the rest whole). */
        [[nodiscard]] static juce::String bridgeWordOf(const juce::String& mode);
        /** The chain's rows as they sound now (D412, D417: a slot switched off left out), each block with its words, mode,
            missing file and combine join (pictureNow's; the web trial's link reads the same, LinkBridge::chain). */
        [[nodiscard]] static Picture pictureOf(SynthAudioProcessor&, coolsynth::ui::InterfaceModel&);
        /** A chip's word (0.11.0, WP34 bundle 3): its type as shown, "Amp" for the Amp, Lo-Fi lettered "LoFi". */
        [[nodiscard]] static juce::String chipWordOf(const Block&);
        /** The mode its one line adds after its name ("Ladder · LP24"): a filter's or shaper's; none for a numbered
            source (D604) or a missing file (K15). */
        [[nodiscard]] static juce::String chipModeOf(const Block&);
        /** Its card, "A.P1", "B.AMP", "M.F2" (row 0 layer A, 1 layer B, 2 the master's). */
        [[nodiscard]] static juce::String chipCardOf(int row, const Block&);
        /** What stands before line[i] (D605): its combine mode's word ("FM", "Sync") where it acts on the source before,
            "+" between two sources simply mixed, empty for a chevron (and for the first). */
        [[nodiscard]] static juce::String joinBefore(const std::vector<Block>& line, std::size_t i);
        /** The scope's words for a block ("A · Ladder", "Master · Delay", "B · Amp"), as its head and "Locked to ..." say it. */
        [[nodiscard]] static juce::String stageWordsOf(int row, const Block&);
        /** LiveTap::askScope's code for a block (a layer's at layer x 16 + its trace, the master's from liveScopeMaster), -1
            for none. */
        [[nodiscard]] static int scopeCodeOf(int row, const Block&);
        struct Chain
        {
            std::vector<Chip> chips;
            std::vector<Join> joins;
            bool crowded = false;           // 0.25.0: the chips narrowed below the designer's full width (chipFullWidth)
            float chipWidth = 0.0f;         // every chip's width
            float link = 0.0f;              // the room between two chips (a chevron's or a bridge's)
            float bracketX = -1.0f;         // the bracket's upright line, from both rows to the master's columns, or -1
            std::array<bool, 2> empty {};   // a layer with no chips
            std::array<float, 2> ends { -1.0f, -1.0f }; // each layer's row's right end, -1 for none
            float right = 0.0f;             // the chain's right end (the last chevron's, into the scope)
            bool single = false;            // 0.32.0 (D647): one layer, its row the plate's full height, the master effects after it
            float masterMark = -1.0f;       // one layer: the upright mark before the first master effect, or -1
            std::array<juce::Rectangle<float>, 2> rows; // each layer's row (its letter to its last chip), empty for none
        };
        /** The chain laid out for a picture (0.25.0, D604): the rows A and B, 42 high, 10 apart, their letters first;
            the master effects after a bracket, in columns of two; a chevron into the scope. Every count: the chips share
            the designer's rows' column evenly (his flex) up to chipFullWidth; at 70 or less the links tighten from 4 to
            1 a side; never under 32 (at the engine's limit the chain takes the 14 before the scope). */
        [[nodiscard]] static Chain layOutChain(const Picture&);
        /** A chip's full width (D604, the designer's flex): five a row with their links fill his rows' column, the chain
            plate's inside (12 of padding) less the scope (180) and its gap (14), from the chips' start (the letter's 12
            and 4); whole pixels. 131 on today's face (20 to 1260), as on his page. A shorter longer row keeps it; with
            more chips or master effects they share the same room, the bracket (3 + 9) and the columns counted. */
        static constexpr float chipFullWidth = static_cast<float>(static_cast<int>(
            ((topLayout::right - topLayout::cardPad - topLayout::fadersWidth - topLayout::platesGap - 12.0f - 180.0f - 14.0f)
             - (topLayout::left + topLayout::cardPad + 12.0f + 12.0f + 4.0f) - 4.0f * 20.0f) / 5.0f));
        /** A type's short name from the approved list (WP10 chunk 2, D412, D413), the type itself where it has none. */
        [[nodiscard]] static juce::String shortNameOf(const juce::String& type);
        /** 0.29.0 (the designer's note of 20 December, item 5): a pinned place's tag as lettered, its module's short name
            from his list where it has one ("A · Ladder" "A · Ldr", "A · Source 2" "A · Src 2"); the tag itself otherwise. */
        [[nodiscard]] static juce::String pinTagShort(const juce::String& tag);
        /** 0.31.0 (the designer's point 5 of 21 December): a module's name in his short form of 20 December, the slot's
            number after it kept ("Reverb" "Rev", "Vintage Chorus 2" "V Cho 2"); the name itself where it has none. A
            folded card's name. */
        [[nodiscard]] static juce::String designerShort(const juce::String& name);
        /** 0.29.0 (item 5): the x of a pinned place (a pin's or a macro's) at its top right; the most right a tag may
            reach in its place, 1.5 times the x's distance from the place's right before the x. */
        [[nodiscard]] static juce::Rectangle<float> placeCrossArea(float placeRight, float placeTop);
        [[nodiscard]] static float tagRightMost(float placeRight);
        [[nodiscard]] static float crossGlyphLeft(float placeRight); // the x's glyph box's left (its advance, centred)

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
        /** Where a chip's bar is drawn (the chip at `area`; `crowded`: its narrow padding), in the strip's coordinates:
            its track. */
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
        /** The links between sources (WP34; D605: a "+" or a flag): each its view, named chain.A.G2.join; its click goes
            to the combine block between the two source cards (that layer, the Editor view shown, the block in hand). */
        class JoinView;
        std::vector<std::unique_ptr<JoinView>> joinViews;
        void showJoins();
        /** The second-line settings of the stages the picture shows, with their values now: one changed, the chain
            follows it. */
        void watchModes();
        void chooseChip(const Chip&);
        void showLetterHints();
        /** The sound's name, and " (edited)" after it while it is edited (D421). */
        [[nodiscard]] juce::String nameShown() const;
        void bindKnobs();
        /** K10, K11: the controller's marks on the macros, the sliders and the faders, and each free macro's tag words,
            as the lid and the page hand the knobs out now; true when any changed (they are in the kept images). */
        bool followController();
        std::array<juce::StringArray, 14> marksShown; // the 8 macros', then the 2 sliders' and the 4 faders' (0.34.0)
        std::array<bool, 8> freeShown {};             // the macros drawn Free
        std::array<int, 8> kindsShown {};             // each knob's InterfaceModel::KnobKind as drawn (WP31)
        std::array<juce::Colour, 8> tagHues {};       // a pin's tag words in its section's colour (WP31)
        /** The voice count 8 before the CPU reading's first letter (D406). */
        void placeVoices();
        /** Volume's turn (D406): the master volume to its top at four fifths, then the boost to +12 dB, as the old
            Master fader and a controller's fader 4 run (D225, D228). */
        [[nodiscard]] coolsynth::controls::Knob::Travel volumeTravel();
        /** 0.25.0 (D604): Save and Revert as the sound is: their words in the ink while it is edited, grey while not;
            0.34.0 (D667): light and dim on the dark block, Save's lamp lit while edited. */
        void followEdited();
        bool editedShown = false;
        int segmentLit = -1; // 0.34.0: the block's segment under the pointer, a step lighter
        /** The top bar's still part (0.25.0: the logo, TAP, the tempo's well, Undo and Redo, Arp, Panic, the gear). */
        void paintTopBar(juce::Graphics&) const;
        /** The bar's middle and right plates (0.25.0, D604), into the lid row's kept image (`row`: that section); 0.34.0
            (D667): the low row's sound unit and block. */
        void paintBar(juce::Graphics&, const Section& row) const;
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
        /** The top card's still part (0.25.0, D604): the card, its two plates, the chain, the scope's box, the faders'
            grooves and meter windows, the sliders' names and grooves, the controller's marks on them. */
        void paintCard(juce::Graphics&) const;
        /** The sliders laid in the low row's room (0.34.0, D667): each its name, its travel and its value, one travel for
            both. With one layer (formTwo false) Brightness and Space are small knobs in the grid's first two cells, and
            the row's knobs and More fill the rest (placeRow). */
        void placeSliders();
        /** 0.34.0 (variant K): a small knob in a grid cell: the panel's knob at 22 (its dial), 6 in from the cell's left
            edge on its line's middle, its name over its value 5 after it (10 px words, 12 high lines). */
        void placeInCell(coolsynth::controls::Knob&, juce::Rectangle<float> cell);
        /** The one-layer row's knobs, More, their names and second names, shown or hidden by the form. */
        void placeRow();
        void nameRow(bool shown);
        /** The row knobs' rest dots (what modulates them): their rings from the routings, in the ink. */
        void followRowModulation();
        bool formTwo = true;
        void paintChain(juce::Graphics&) const;
        void paintChip(juce::Graphics&, const Chip&, bool silent) const;
        /** 0.32.0 (D647): a largest tile's small picture of its type (the drawing's cs-picture kinds): a wave, noise, a
            low-pass curve, a comb, the envelope, echoes, a tail, two waves, a knee, a bump, steps. */
        static void drawTilePicture(juce::Graphics&, const Block&, juce::Rectangle<float> area, juce::Colour);
        void paintJoin(juce::Graphics&, const Join&) const;
        int tabShown = -1; // the tab whose layer letter is in ink
        int pickedShown = -1; // 0.32.0 (D647): the picked layer's row, plated, its letter lit
        /** 0.32.0 (D647): a row at half strength: two layers, a layer's row not picked (the master's never). */
        [[nodiscard]] bool rowDimmed(int row) const noexcept { return ! laid.single && (row == 0 || row == 1) && pickedShown >= 0 && row != pickedShown; }
        /** The chip views of a dimmed row at half strength (their bars), the rest whole. */
        void followPicked();
        /** The chip chosen for the scope, or null (nothing chosen, or the output). */
        [[nodiscard]] const Chip* chosenChip() const;
        /** The layer in view: the tab's, or the last layer's tab while another tab is up. */
        [[nodiscard]] int layerInView() const;
        /** What the scope asks the engine for (LiveTap::askScope): the chosen chip's code, 48 for the output, -1 for the
            default; and the head's words and colour for it. */
        [[nodiscard]] int scopeCodeNow() const;
        [[nodiscard]] juce::String scopeWhoWords() const;
        /** Nothing chosen and the engine showing the tail on the main output (D563): the head says "Output", "Tail". */
        [[nodiscard]] bool defaultOnTail() const;
        [[nodiscard]] juce::Colour scopeHue() const;
        /** The ask sent to the engine when it changed (a chip chosen, the output, the layer in view). */
        void followScopeAsk();
        int askedCode = -2, askedLayer = -1;
        /** The scope clicked while not locked (0.25.0, D604; was "→ Out"): the main output on the scope. */
        void chooseOutput();
        /** The scope's padlock (0.25.0, D604): its click locks and unlocks the trace. */
        class ScopeLock;
        std::unique_ptr<ScopeLock> scopeLock;
        bool lockedScope = false;
        juce::String lockedWords; // "A · Ladder", "Output": what the scope showed when it was locked
        juce::String lockedCard;  // 0.29.0: the stage the lock pins (a chip's card, outputCard), as chosen is
        /** The scope's hint line (0.25.0: the head's and the line's words, gone from the drawing, are said there). */
        void showScopeHint();

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        Actions actions;

        // ‹ and › in the bar's name group (0.25.0); Panic (D404) left of Prefs, the gear since 0.25.0
        CapButton previous, next, prefs, panic;
        CapButton arp; // the arp the Arp and Chord box edits, on and off (WP10 chunk 7, D415); 0.25.0: its lamp pink when on
        bool arpLampShown = false; // the lamp as drawn in the kept image
        CapButton tap; // TAP (0.9.5, D474 A): 10 before the tempo in the app, the tempo from the player's taps
        coolsynth::ui::TapTempo taps;
        bool tapShown = false;
        /** TAP shown or not (the app, or a host): the tempo, Undo, Redo and Arp move by its room, the image made again. */
        void showTap(bool shown);
        TextLine openingLine; // the opening's words to a screen reader and the MCP (play.opening); painted in the strip
        bool openingLineShown = false;
        CapButton revert; // the sound back as loaded (WP10 chunk 6, D430); 0.25.0: always there, grey and idle while not edited
        CapButton saveCap; // Save sound (K12, 0.9.5); 0.25.0: joined with Revert in the bar, grey and idle while not edited
        CapButton initCap; // 0.33.0 (D656): the plain starting sound, in the sound's block
        // 0.33.0 (D653): the navigation in the top bar (the Editor's buttons): its recesses and buttons as last laid out,
        // and where the bar's row (TAP or the tempo) starts, 10 after the last recess
        std::vector<juce::Rectangle<float>> navRecesses, navButtons;
        float rowStartNow = topLayout::navLeft;
        // Undo and Redo (WP15, TODO 53), 0.25.0: the designer's joined pair after the tempo: dim, not hidden, with
        // nothing to undo or redo; each names its step on hover
        CapButton undoCap, redoCap;
        /** Each lit or dim as there is a step, its words naming it; the kept image made again when one changed. */
        void followSteps();
        Readout name;
        std::unique_ptr<Readout> logoSpot;  // 0.34.0 (D662): the logo's click, its hint and its name (logo)
        std::unique_ptr<AboutBox> about;    // 0.34.0 (D662): the About box under the logo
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
        mutable std::array<juce::String, 8> tagsLettered;         // 0.29.0: each place's tag as last lettered (short names)
        /** 0.29.0: a place's tag as lettered: a pin's by the short names, painted or not; a macro's as last painted. */
        [[nodiscard]] juce::String letteredTag(int i, const juce::String& tag) const
        {
            const auto& painted = tagsLettered[static_cast<std::size_t>(i)];
            return painted.isNotEmpty() ? painted : pinTagShort(tag);
        }
        int litPlace = 0; // the place drawn lit (0.11.0 repair): pick mode's knob or a pointed free "+", 1 to 8; 0 none
        int markedMacro = 0; // the selected macro's place, 1 to 8; 0 none
        int armedPlace = 0;  // the armed macro's place (WP35), 1 to 8; 0 none
        void paintHandle(juce::Graphics&, int macro) const; // q14 A's handle, in the kept image
        void showPlaces(); // the kept picture of the lit and the marked place
        void placeMacroNames();
        // 0.34.0 (D667): the low row's sliders, Brightness and Space (0.25.0 to 0.33.0: Balance, Detune, Spread and Glide
        // before them)
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 2> sliders;
        // 0.34.0 (variant K): the one-layer row's knobs (rowKnob) and its "› More" (row.more)
        std::array<std::unique_ptr<coolsynth::controls::Knob>, rowKnobCount> rowKnobs;
        std::unique_ptr<Readout> rowMore;
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 4> faders; // Layer A, Layer B, FX Mix, Volume
        std::array<juce::String, 8> macroTags;                            // each macro's tag as printed
        [[nodiscard]] juce::String macroTagOf(int macro) const;
        Picture picture;
        Chain laid;
        juce::String chosen;
        std::array<juce::String, 8> shownNames;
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
