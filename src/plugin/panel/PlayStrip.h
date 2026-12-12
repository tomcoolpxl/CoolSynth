#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "interface/TapTempo.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/TempoWell.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }
namespace coolsynth::synth::v3 { struct LiveFrame; }
namespace coolsynth::midi { enum class Place; }

/*
    The Play strip (D375, WP04), always on the board: the top bar (the sound's name with the buttons before and after
    it, its room and kind, the tempo, the processor's load, Undo and Redo, Panic, Prefs), the live picture's glass with everything printed on
    it (laid out as WP10 chunk 2 has it, each block's live trace on it, chunk 3), the eight macro knobs and the smaller row (Glide, Brightness, Space, Layer A, Layer B, Effects, Volume; D406), and the lid's button. As the
    whole-window drawing has it, state "Lid closed"; the voice count and the layer mode as coolsynth-etched-additions.html
    section 1 adds them (docs/design/mockups/coolsynth-etched-window.html).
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
            // a knob's menu (WP11) whose MIDI learn takes its setting: the macros (D448), Glide, Brightness, Space; `label`
            // is the menu's head, the knob's place
            std::function<void(const juce::String& parameterId, const juce::String& label, juce::Component&)> learnSettingMenu;
            // a click on a block of the glass (D415): the lid open on the layer's tab, the block's card unfolded. `card`
            // is the card's name after "card.": "A.G1", "B.AMP", "M.F2"; a master effect's layer is 0, layer A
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

        /** The design's height of the strip: the frame's edge, the top bar, the glass and the knobs (the drawing's
            1, 46, 133 and 144.34, the last 144 here; see the layout notes in PlayStrip.cpp). */
        static constexpr int height = 324;

        /** The live pass (WP08): the "Out" meter from the record's main output, at the pass's time; each block's trace
            from its waveform in the record (WP10). */
        void showLive(const coolsynth::synth::v3::LiveFrame&, double secondsNow);
        /** No record for restAfterSeconds (0.9.7, WP23): the meter falls at its rate from where it stands, every block's
            trace flat, as silence would draw them. */
        void rest(double secondsNow);
        static constexpr double restAfterSeconds = 0.25;
        /** The meter's reading for read_screen and the tests: each column's lit cells, the clip's. */
        [[nodiscard]] juce::String meterSays() const;
        [[nodiscard]] std::array<int, 2> meterCells() const;
        [[nodiscard]] bool meterClipLit() const;

        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** A macro's name with its grip, as something to drag (WP09, macro.N.name): its box in the strip. */
        [[nodiscard]] juce::Rectangle<float> macroNameArea(int macro) const;
        /** The grip before a macro's name (D420, questions-2.html?q=2 way B): 5 wide, 7 high, its right edge 4 before
            the name, on the name's middle. In the strip. */
        [[nodiscard]] juce::Rectangle<float> gripArea(int macro) const;
        /** A macro's name's capitals' middle, in the strip. */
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
        /** The opening's line on the glass's empty layer B row (0.9.5, WP19 Part 3 B), shown until the first note. */
        [[nodiscard]] bool openingShown() const noexcept { return openingLineShown; }
        /** K11: each knob's controller marks as drawn, "Warmth 1, Glide 5, Layer A F1, Volume 8 F4" (none: "none"), and
            K10's free macros' words, "Macro 5 → Glide"; for read_screen and the tests. */
        [[nodiscard]] juce::String controllerMarksSay() const;
        /** K11: where knob n's first mark is drawn, in the strip: a macro's (0-7) on its box's top left, an Always knob's
            (8-14) 14 above its box (the drawing's x MX-7 and AX-2, y 220). */
        [[nodiscard]] static juce::Point<float> marksOrigin(int knob);
        /** The glass as text: each layer's blocks with the name each shows, the master effects, the slots switched off
            and left out. */
        [[nodiscard]] juce::String pictureSays() const;

        /** One block printed on the glass: its tag (empty for Amp), its colour, its name (its type), its trace. */
        struct Block
        {
            juce::String code, name;
            int colour = 0; // 0 a source, 1 a filter or shaper, 2 an effect, 3 the amp
            int wave = -1;  // its waveform in the live record: a layer's traces 0 to 12, the master's 0 to 5
            // a filter's mode after its name (D442 view 2: an SVF's or a Ladder's Mode, "HP", "LP24", the item of the
            // engine's list the card prints); empty for every other type
            juce::String mode;
            // K15 (0.9.6): a source whose own file is not there: its path; the block reads "Missing" in the red
            juce::String missing;
            bool operator==(const Block&) const = default;
        };
        struct Picture
        {
            std::array<std::vector<Block>, 2> layers; // each layer's blocks that sound: sources, filters and shapers, Amp, inserts
            std::vector<Block> effects;               // the master effects that sound
            juce::StringArray off;                    // the filled slots switched off, left out (D417): "A G2 Noise", "Master F1 Delay"
            int muted = -1;                           // the layer not heard while the other is soloed, dimmed (U6); -1 none
            bool operator==(const Picture&) const = default;
        };

        /** The glass's measures (coolsynth-etched-live-picture.html, GX), in the glass's own coordinates. */
        struct Measures
        {
            static constexpr float width = 1246.0f, height = 112.0f;
            static constexpr float traceHeight = 26.0f;                 // gh
            static constexpr float traceTop = 16.0f;                    // the trace under its tag and name
            static constexpr float middle = traceTop + traceHeight / 2; // a row's trace middle under its top (mid)
            static constexpr float firstX = 44.0f;                      // x0
            static constexpr float rowA = 8.0f, rowB = 60.0f, effectsRow = (rowA + rowB) / 2.0f;
            static constexpr float gap = 28.0f, toJoint = 26.0f, toEffects = 46.0f, toMeter = 42.0f, scaleEnd = 42.0f, edge = 16.0f;
            static constexpr float letterX = 16.0f;                     // the layer letters, as far in as the meter's scale ends
            static constexpr float meterX = width - edge - scaleEnd;    // the meter's cells, its scale ending 16 from the right
        };
        /** One block as laid on the glass. */
        struct Laid
        {
            enum class After { none, arrow, plus };
            Block block;
            int row = 0;              // 0 layer A, 1 layer B, 2 the master effects' line
            float x = 0.0f, y = 0.0f, w = 0.0f;
            After after = After::none; // what stands in the gap after it
            int form = 0;              // its name: 0 the full name, 1 the short name, 2 none (the tag alone)
            bool withMode = false;     // form 0 with its mode after it, "SVF · HP" (D442 view 2)
            juce::String shown;        // the name printed, upper case as the glass letters it; empty with the tag alone
            float tagWidth = 0.0f;     // 0 for the Amp, which has no tag
            float nameX = 0.0f;        // where its name starts
        };
        struct Glass
        {
            std::vector<Laid> blocks;          // layer A's, layer B's, the master's
            float w = 0.0f;                    // the one block width
            float jointX = 0.0f, meterX = Measures::meterX;
            std::array<float, 2> ends { -1.0f, -1.0f }; // each layer's line's end, -1 for a layer with no blocks
            std::vector<juce::Rectangle<float>> grounds; // the sources' shared ground of a layer with two or more (D413)
        };
        /** The glass laid out for a picture (D412, D413): its contents span it, one block width shared out over the longer
            layer's blocks and the master's, every gap 28, a short line ending early. */
        [[nodiscard]] static Glass layOut(const Picture&);
        /** A type's short name from the approved list (WP10 chunk 2, D412, D413), the type itself where it has none. */
        [[nodiscard]] static juce::String shortNameOf(const juce::String& type);
        /** The glass in the strip's coordinates. */
        [[nodiscard]] static juce::Rectangle<float> glassBounds();

        [[nodiscard]] const Picture& pictureShown() const noexcept { return picture; }
        [[nodiscard]] const Glass& glassShown() const noexcept { return laid; }
        /** Each shown block's trace as last drawn, its largest swing from the middle line over the swing of 1 (27 of the
            trace's 70): 0.85 for a trace that sounds (D427 way A), 0 for a flat one. In the order of glassShown(). */
        [[nodiscard]] std::vector<float> tracePeaks() const;
        /** How many times a trace asked to be repainted since the strip was made. */
        [[nodiscard]] int traceRepaints() const noexcept { return traceRepaintCount; }

    private:
        void paintGlass(juce::Graphics&, juce::Rectangle<float> glass) const;
        void paintPrint(juce::Graphics&, juce::Point<float> origin, bool shadow) const;
        [[nodiscard]] Picture pictureNow() const;
        /** The picture and its layout taken anew: the blocks' places, names and hints, the kept image. */
        void showPicture(Picture);
        /** The slots' switches, one bit each, on: what the glass leaves out follows them. */
        [[nodiscard]] std::uint64_t switchesNow() const;
        /** The mode settings of the filters the picture shows, with their values now: a mode changed, the glass
            follows it (D442 view 2). */
        void watchModes();
        void openCardOf(const Laid&);
        void showLetterHints();
        [[nodiscard]] juce::String roomNow() const;
        /** The sound's name, and " (edited)" after it while it is edited (D421). */
        [[nodiscard]] juce::String nameShown() const;
        void bindKnobs();
        /** K10, K11: the controller's marks on the macros and the Always knobs and each free macro's value-line words,
            as the lid and the page hand the knobs out now; true when any changed (they are in the kept image). */
        bool followController();
        std::array<juce::StringArray, 15> marksShown; // the 8 macros', then the 7 Always knobs'
        std::array<bool, 8> freeShown {};             // the macros drawn FREE
        /** K10's words in a free macro's value line, at full strength on its value's baseline: an arrow drawn (the
            kit's faces lack "→") and where its controller knob went, in the names' lettering, dim. */
        void paintHandedWords(juce::Graphics&, const coolsynth::controls::Knob&) const;
        /** The voice count 8 before the CPU reading's first letter (D406). */
        void placeVoices();
        /** Volume's turn (D406): the master volume to its top at four fifths, then the boost to +12 dB, as the old
            Master fader and a controller's fader 4 run (D225, D228). */
        [[nodiscard]] coolsynth::controls::Knob::Travel volumeTravel();
        /** The lid's button as the lid is: "Open the lid ▾" unlit, or "Close the lid ▴" lit (WP05). */
        void showLid(bool open);
        [[nodiscard]] juce::Rectangle<float> lidArea() const;

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        Actions actions;

        CapButton previous, next, prefs, panic, lid; // Panic (D404) left of Prefs
        CapButton arp; // the arp the Arp and Chord box edits, on and off (WP10 chunk 7, D415)
        CapButton tap; // TAP (0.9.5, D474 A): 8 before the tempo in the app, the tempo from the player's taps
        coolsynth::ui::TapTempo taps;
        bool tapShown = false;
        /** TAP shown or not (the app, or a host): the Arp cap and the room line move by its room, the image made again. */
        void showTap(bool shown);
        TextLine openingLine; // the opening's words to a screen reader and the MCP (play.opening); painted in the print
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
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 8> macros;
        class MacroName;
        std::array<std::unique_ptr<MacroName>, 8> macroNames; // a macro's name and grip, dragged onto a knob (WP09)
        void placeMacroNames();
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 7> always;
        Picture picture;
        Glass laid;
        std::array<juce::String, 8> shownNames;
        juce::String shownGlideName { "Glide" }; // GLIDE with its layer while both play (WP27 repair)
        bool lidShownOpen = false;
        class Meter;
        std::unique_ptr<Meter> meter;
        // One per block the glass can show (13 a layer, 6 master effects): its trace, its click and its hint; made once,
        // shown or hidden as the picture changes, never deleted
        class BlockView;
        std::vector<std::unique_ptr<BlockView>> blockViews;
        class LetterSpot;
        std::array<std::unique_ptr<LetterSpot>, 2> letters; // the layer letters' hints (WP11)
        std::vector<std::atomic<float>*> switches;          // pA.g1.on … pB.i6.on, f1.on … f6.on
        std::uint64_t shownSwitches = 0;
        std::vector<std::pair<juce::RangedAudioParameter*, float>> modesShown; // each shown filter's Mode and its value
        int traceRepaintCount = 0;
    };
}
