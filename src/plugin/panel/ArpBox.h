#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }
namespace coolsynth::synth::v3 { struct LiveFrame; }
namespace coolsynth::panel { class ArpStepGrid; }

/*
    The Play view's Arp, Chord and Voices lanes (0.29.0, the designer's note of 20 December items 1, 8, 12 and 13, his
    page docs/design/prototyping/prototypes/2026-12-20-designer-notes; before, 0.25.0's lanes, D604, and the lid
    closed's: 0.10.1, WP30, WP38, WP42). Two rows of lanes, 10 under the bar or the pinned row (ClosedLid.h).
    The Arp lane, one arp for the sound: the Arp switch (an upright pill), the layers it plays (A, B, A+B: three small
    buttons beside it, 0.31.0, D640), the Hold switch, Div, Pattern, Oct, Gate, Swing,
    Chance and Offset, the Euclid switch, the trigger loop's Length and Triggers, the note loop's Length and Triggers,
    each loop with its upright caption; everything but the Arp switch pale while the arp is off, Offset and both loops
    pale unless Arp and Euclid are both on. The Chord lane: the Chord switch, the round Learn button joined to the Chord
    knob by a line, Chord and Strum (the switch alone turns the chord on and off, 0.31.0). The Voices lane, the second
    row: A | B, then Mode, Voices, Glide, Bend, Accent, Threshold and Slide in one row. The pattern screen
    (ArpScreen) and the chord's keys (ChordKeys) left the panel with 0.29.0; their code stays, unused here. The top
    bar's Arp button (PlayStrip) switches the same arp, through the helpers below.
*/
namespace coolsynth::panel
{
    /** Whether the sound's arp plays (0.29.0: the only arp). */
    [[nodiscard]] bool arpIsOn(SynthAudioProcessor&);
    /** The arp switched on or off, one undo step. */
    void toggleArp(SynthAudioProcessor&);
    /** WP11's line for the top bar's cap and the lane's switch: "Arp: off · click: on". */
    [[nodiscard]] juce::String arpSwitchWords(SynthAudioProcessor&);

    class ArpBox final : public Section
    {
    public:
        struct Actions
        {
            // a knob's right click (D429): the learn menu of its setting, as macros 5 to 8 have it (D380)
            std::function<void(const juce::String& parameterId, const juce::String& label, juce::Component&)> learnSettingMenu;
            std::function<void()> changed; // a click changed the model: look again now
            // 0.33.0 (D655): the Arp card enhanced, folded or normal again: the board lays out anew (the Arp row's
            // height), with the words said
            std::function<void(const juce::String& said)> arpViewMoved;
        };

        ArpBox(Context, SynthAudioProcessor&, coolsynth::ui::InterfaceModel&, UiMap&, Actions);
        ~ArpBox() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        void poll() override;
        /** Only its lanes take the mouse: the ground between them stays the editor's section's. */
        bool hitTest(int x, int y) override;

        /** Its bounds on the board: from the left line to the right one, the lanes' top to the second row's foot. */
        [[nodiscard]] juce::Rectangle<int> boundsOnBoard() const;
        /** The lanes' top on the board (the board's layout: 10 under the bar or the pinned row); every part follows. */
        void setLanesTop(int top);
        /** The lanes and their cards, in its own coordinates. */
        [[nodiscard]] juce::Rectangle<float> arpLane() const;
        [[nodiscard]] juce::Rectangle<float> voicesLane() const;
        [[nodiscard]] juce::Rectangle<float> chordLane() const;
        [[nodiscard]] juce::Rectangle<float> arpCard() const;
        [[nodiscard]] juce::Rectangle<float> voicesCard() const;
        [[nodiscard]] juce::Rectangle<float> chordCard() const;

        /** The arp plays (everything but its switch pale while it does not). */
        [[nodiscard]] bool arpOnShown() const noexcept { return shownOn; }
        /** Arp and Euclid both on: Offset, both loops and their captions take part (page.js's "loops"). */
        [[nodiscard]] bool loopsShown() const noexcept { return shownLoops; }
        /** The Voices lane's layer: 0 A, 1 B (WP38). */
        [[nodiscard]] int voicesLayer() const noexcept { return voicesShown; }
        /** Its seven knobs: Mode, Voices, Glide, Bend, Accent, Threshold, Slide of that layer. */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> voicesKnobs() const;
        /** The Voices lane as text, for read_screen. */
        [[nodiscard]] juce::String voicesSays() const;

        /** Its knobs: the Arp's eleven left to right (Div, Pattern, Oct, Gate, Swing, Chance, Offset, the trigger loop's
            Length and Triggers, the note loop's Length and Triggers), then Chord and Strum. */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** The lanes as text, for read_screen. */
        [[nodiscard]] juce::String says() const;

        /** The Learn button (the designer's note item 8): dimmed on a built-in chord or with Chord off (no clicks),
            ready on Custom 1, 2 or 3, listening while chord.learn is on (its lamp blinks blue, 0.8 s). */
        enum class Learn { dimmed, ready, listening };
        [[nodiscard]] Learn learnState() const noexcept { return shownLearn; }
        /** "dimmed", "ready", "listening": read_screen's words. */
        [[nodiscard]] static juce::String learnWords(Learn);
        /** The lamp's blue dot lit now (it blinks while listening); for tests and pictures `hold` keeps it lit or dark,
            none lets it blink. */
        [[nodiscard]] bool lampLit() const noexcept { return shownLampLit; }
        void holdLamp(std::optional<bool> hold);

        /** The arp's layer choice's three buttons, A, B and A+B, top to bottom (0.31.0, D640). */
        [[nodiscard]] std::array<const CapButton*, 3> layerButtons() const noexcept { return { &arpOnA, &arpOnB, &arpOnBoth }; }
        /** 0.32.0: the Plays switch's pill (the EG card's Target part, its words A, B, A+B) and its words' right end. */
        [[nodiscard]] juce::Rectangle<float> playsTrack() const;
        [[nodiscard]] float playsWordsRight() const;

        /** The parts as drawn, in its own coordinates: a switch's pill (Arp, Hold, Euclid, Chord),
            the Learn lamp, the line from it to the Chord knob, a loop's upright caption (0 the trigger loop's, 1 the
            note loop's) and the separators' hair lines. */
        [[nodiscard]] juce::Rectangle<float> learnLamp() const;
        [[nodiscard]] juce::Rectangle<float> learnLine() const;
        [[nodiscard]] juce::Rectangle<float> captionArea(int loop) const;
        [[nodiscard]] std::vector<juce::Rectangle<float>> separators() const;
        /** An upright switch's pill in its CapButton's room (the MCP's arp.on, arp.latch, arp.rhythm, chord.on), in its
            own coordinates. */
        [[nodiscard]] juce::Rectangle<float> pillTrack(const CapButton&) const;

        static constexpr int arpKnobCount = 11, chordKnobCount = 2, voicesKnobCount = 7;

        // 0.32.0 (D647): the card states here. The Arp's › (its side column) opens its full view: the pattern screen
        // (ArpScreen) large at the left, its knobs in groups, its switches and choices on the head line. The Chord's ›
        // makes it wide, its keys (ChordKeys) beside its settings in the row; wide, its column's › opens its full view
        // (the keys large) and its ‹ makes it normal again. A full view lies over both rows, which dim; ×, Escape or a
        // click on the dimmed rows closes it.
        enum class Full { none, arp, chord };
        void openFull(Full);
        void closeFull();
        [[nodiscard]] Full fullShown() const noexcept { return fullNow; }
        [[nodiscard]] bool chordWideShown() const noexcept { return chordWide; }
        void setChordWide(bool);
        /** The full view's parts for tests and pictures: its card, its screen, its head's words, its knobs. */
        [[nodiscard]] juce::Rectangle<float> fullCard() const;
        [[nodiscard]] juce::Rectangle<float> fullScreenArea() const;
        [[nodiscard]] juce::StringArray fullHeadWords() const;
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> fullKnobs() const;
        /** The wide Chord's keys (in its own coordinates), empty while normal. */
        [[nodiscard]] juce::Rectangle<float> wideKeysArea() const;
        [[nodiscard]] juce::String wideKeysSays() const;

        /** 0.33.0 (D655, D658; the drawing arp-enhanced-2 of 22 December): the Arp card's states. Normal (one row, as
            before); enhanced (âŒ„ centred on its bottom edge: grown down to two rows and their gap in its own row, every
            setting in two rows at the left, Steps among them, the step grid at the right; âŒƒ there goes back, â€¹ Fold
            folds it, â€º opens the full view); folded (the Arp switch alone and Open â€º, back to the state it was left in).
            Kept with the sound (SynthAudioProcessor::arpCardView). */
        enum class ArpView { normal, enhanced, folded };
        [[nodiscard]] ArpView arpViewShown() const noexcept { return arpView; }
        void setArpView(ArpView);
        /** The sound's state read again (a load, an undo of a load): true when it moved. */
        bool readArpView();
        /** The rows' extra height while enhanced: a row and a gap (114), else 0. */
        [[nodiscard]] static float enhancedExtra();
        /** The enhanced card's parts in its own coordinates: the step grid's well, the edge tab (âŒ„ or âŒƒ), â€¹ Fold, Open â€º. */
        [[nodiscard]] juce::Rectangle<float> stepGridArea() const;
        [[nodiscard]] juce::Rectangle<float> edgeTabArea() const;
        [[nodiscard]] const CapButton& foldButton() const noexcept { return fold; }
        [[nodiscard]] const CapButton& openButton() const noexcept { return reopen; }
        [[nodiscard]] coolsynth::controls::Knob& stepsKnob() const noexcept { return *steps; }
        [[nodiscard]] ArpStepGrid& stepGrid() const noexcept { return *grid; }
        /** The live record: the step playing and the notes each step last played (the layer the arp plays, A first). */
        void showLive(const coolsynth::synth::v3::LiveFrame&);
    private:
        class Spot;
        class LampDot;
        class FullView;
        std::unique_ptr<FullView> full;
        Full fullNow = Full::none;
        bool chordWide = false;
        std::unique_ptr<juce::Component> wideKeys; // the ChordKeys of the wide Chord
        std::unique_ptr<juce::Component> arpMore, chordMore, chordLess;
        // 0.33.0: the Arp card's states, the edge tab (⌄ or ⌃), ‹ Fold, Open ›, Steps, the step grid
        ArpView arpView = ArpView::normal;
        std::unique_ptr<juce::Component> edgeTab;
        CapButton fold, reopen;
        std::unique_ptr<coolsynth::controls::Knob> steps;
        std::unique_ptr<ArpStepGrid> grid;
        /** The card's settings at their places for its state (normal, enhanced, folded). */
        void placeArpCard();
        void showWideKeys();
        void paintPlays(juce::Graphics&) const;
        void paintArpCard(juce::Graphics&) const;
        void paintEdgeTab(juce::Graphics&) const;
        void paintChordAndVoices(juce::Graphics&) const;
        void bindKnobs();
        /** Everything placed: its bounds, the lanes' spots, the knobs, the switches. One pass, no frame between. */
        void placeAll();
        /** The Voices lane's seven bound to its layer's settings (WP38). */
        void bindVoices();
        /** The board's point at its own (0, 0). */
        [[nodiscard]] juce::Point<float> origin() const;
        void paintKnob(juce::Graphics&, const coolsynth::controls::Knob&) const;
        /** An upright switch drawn in its room (the CapButton's bounds, 44 wide): `on` its state, `dotLit` its dot in the
            arp's colour, `pale` as an idle knob. */
        void paintPill(juce::Graphics&, const CapButton&, const juce::String& name, bool on, bool dotLit, bool pale) const;
        [[nodiscard]] juce::Rectangle<float> pillNameArea(const CapButton&) const;
        void paintLearn(juce::Graphics&) const;
        void showSwitchWords();
        /** A knob's place and whole name as WP11 words them, "Arp · Trigger loop Length" (its hint line and its learn
            menu's head). */
        [[nodiscard]] juce::String knobPlace(int index) const;
        [[nodiscard]] juce::RangedAudioParameter* parameter(const juce::String& id) const;
        [[nodiscard]] juce::RangedAudioParameter* chordSetting(const juce::String& field) const;
        /** The chord type's index in its choices (0 Octave, 12 to 14 Custom 1 to 3; 0.31.0: no Off). */
        [[nodiscard]] int chordTypeNow() const;
        [[nodiscard]] Learn learnNow() const;
        /** Custom 1 to 3 notes of the chord as set, for its keys. */
        [[nodiscard]] std::array<int, 5> learnedNow() const;
        /** The states that change the still image: the arp on, the loops, Learn, the Chord switch. True when one moved. */
        bool readStates();

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        Actions actions;

        // the switches: the Arp's Arp, its layer choice A, B, A+B (0.31.0), Hold and Euclid, the Chord's Chord, Learn, the
        // Voices' A | B
        CapButton onSwitch, arpOnA, arpOnB, arpOnBoth, hold, euclid, chordOn, learn;
        [[nodiscard]] std::array<CapButton*, 3> layerChoice() noexcept { return { &arpOnA, &arpOnB, &arpOnBoth }; }
        /** The arp's layer choice now: 0 A, 1 B, 2 A+B (`arpLayers`). */
        [[nodiscard]] int layersNow() const;
        /** A click on one of the three: the arp plays that choice; one undo step. */
        void chooseLayers(int choice);
        std::unique_ptr<Spot> arpSpot, chordSpot, voicesSpot, arpLaneSpot, chordLaneSpot, voicesLaneSpot;
        std::unique_ptr<LampDot> lampDot;
        std::array<std::unique_ptr<coolsynth::controls::Knob>, voicesKnobCount> voices;
        int voicesShown = 0, seenTabLayer = -1;
        std::array<std::unique_ptr<coolsynth::controls::Knob>, arpKnobCount + chordKnobCount> pool;
        bool shownOn = false, shownLoops = false, shownChordOn = false, shownLampLit = false;
        Learn shownLearn = Learn::dimmed;
        std::optional<bool> heldLamp;
        float lanesTop = 0.0f; // on the board (setLanesTop)
    };
}
