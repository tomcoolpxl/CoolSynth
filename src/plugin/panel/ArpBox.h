#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include "plugin/panel/ArpScreen.h"
#include "plugin/panel/ChordKeys.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }
namespace coolsynth::synth::v3 { struct LiveFrame; }

/*
    The Arp, Voices and Chord lanes with the lid closed (0.10.1, WP30; before, WP10 chunk 7's box beside the list, D390,
    D392, D395, D404, D415, D429; WP38, the layout draft's Q5 C and Q6 B). The Arp lane: off, 120 wide, its card only the
    Off switch; on, 400 wide, its card with On, Latch and New patterns in its head, a narrower pattern screen, the six
    settings the factory sounds use most in two rows of three, and a side tab at its right that opens the whole Arp (all
    fourteen settings and the screen at its full width) raised over the lanes; the tab, Escape or a click outside closes
    it. The Voices lane: one layer's Mode, Voices, Glide and Bend, the layer tab last in view's, or the one its head's
    A | B switch chose. The Chord lane in a column under the Macros and the lid's buttons, its card with On, Learn, the
    chord's keys and Chord and Strum. While the layer tab last in view has its Own arp on, the Arp and Chord edit that
    layer's own arp and chord ("Arp · Layer A", "Layer A's own arp"). The top bar's Arp cap (PlayStrip) switches the
    same arp, through the helpers below.
*/
namespace coolsynth::panel
{
    /** The arp the lanes and the top bar's Arp cap edit (D404, D415): the layer tab last in view's own while its Own arp
        is on (0 layer A, 1 layer B), else the sound's (parameters::ids::soundArp). */
    [[nodiscard]] int arpInView(SynthAudioProcessor&);
    /** Its head as the hint line says it: "Arp", or "Arp · layer A" on a layer's own arp. */
    [[nodiscard]] juce::String arpHeadOf(int arp);
    /** The Chord's head: "Chord", or "Chord · layer A" on a layer's own arp (D429). */
    [[nodiscard]] juce::String chordHeadOf(int arp);
    /** Whether that arp plays. */
    [[nodiscard]] bool arpIsOn(SynthAudioProcessor&, int arp);
    /** The arp in view switched on or off, one undo step. */
    void toggleArpInView(SynthAudioProcessor&);
    /** WP11's line for the top bar's cap and the lane's switch: "Arp: off · click: on", "Arp · layer A: on · click: off". */
    [[nodiscard]] juce::String arpSwitchWords(SynthAudioProcessor&);

    class ArpBox final : public Section
    {
    public:
        struct Actions
        {
            // a knob's right click (D429): the learn menu of its setting, as macros 5 to 8 have it (D380)
            std::function<void(const juce::String& parameterId, const juce::String& label, juce::Component&)> learnSettingMenu;
            std::function<void()> changed; // a click changed the model: look again now
            // WP38: the arp in view switched on or off, so the Arp lane's width changed; the Sounds lane follows in the
            // same layout pass
            std::function<void(bool arpOn)> lanesMoved;
        };

        ArpBox(Context, SynthAudioProcessor&, coolsynth::ui::InterfaceModel&, UiMap&, Actions);
        ~ArpBox() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        void poll() override;
        /** Only its lanes take the mouse: the ground between and around them stays the list's section's. */
        bool hitTest(int x, int y) override;

        /** Its bounds on the board: from the Arp lane's left to the right line, the lanes' top to their foot (WP30); with
            the whole Arp open, its raised card's soft shadow too (WP38). */
        [[nodiscard]] juce::Rectangle<int> boundsOnBoard() const;
        /** The lanes and their cards, in its own coordinates. */
        [[nodiscard]] juce::Rectangle<float> arpLane() const;
        [[nodiscard]] juce::Rectangle<float> voicesLane() const;
        [[nodiscard]] juce::Rectangle<float> chordLane() const;
        [[nodiscard]] juce::Rectangle<float> arpCard() const;
        [[nodiscard]] juce::Rectangle<float> voicesCard() const;
        [[nodiscard]] juce::Rectangle<float> chordCard() const;
        /** The pattern screen (WP38: 188 by 141 at the card's 9, 35 on the narrow Arp, 244 on the open one) and the
            Chord's keys (at the card's 9, 32), in its own coordinates. */
        [[nodiscard]] juce::Rectangle<float> screenArea() const;
        [[nodiscard]] juce::Rectangle<float> keysArea() const;
        /** WP38: the side tab at the Arp card's right (14 wide, the card's height), in its own coordinates; empty while
            the arp is off. */
        [[nodiscard]] juce::Rectangle<float> moreArea() const;
        /** WP38: the whole Arp raised over the lanes while open: 638 by 184, its right on the Arp card's (818). In its own
            coordinates; empty while closed. */
        [[nodiscard]] juce::Rectangle<float> openedPlate() const;

        /** WP38: the whole Arp opened over the lanes (the side tab's click), or closed (the tab again, Escape, a click
            outside). It opens only while the arp plays. */
        void setOpened(bool);
        [[nodiscard]] bool isOpened() const noexcept { return opened; }
        /** A press anywhere on the board (Board::mouseDown): outside the open Arp it closes it. True when it closed. */
        bool clickedOn(const juce::Component* clicked, juce::Point<int> onBoard);
        /** The arp in view plays: the Arp lane 400 wide with its six, else 120 with its Off switch (WP38). */
        [[nodiscard]] bool arpOnShown() const noexcept { return shownOn; }
        /** WP42: the Pinned bar shown or hidden moves the lanes' top; every part follows. */
        void setPinnedShown(bool shown);
        /** The Voices lane's layer: 0 A, 1 B (WP38). */
        [[nodiscard]] int voicesLayer() const noexcept { return voicesShown; }
        /** Its four knobs: Mode, Voices, Glide, Bend of that layer. */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> voicesKnobs() const;
        /** The Voices lane as text, for read_screen. */
        [[nodiscard]] juce::String voicesSays() const;
        /** The six the narrow Arp shows, in the full Arp's order (WP38): their index among the fourteen. */
        static constexpr std::array<int, 6> narrowSix { 0, 1, 2, 3, 6, 5 };
        /** The pattern screen (WP30 bundle 3): the pattern as set; 0.10.2 feeds it the notes and the step playing
            (ArpScreen::setNotes, ArpScreen::setPosition). */
        [[nodiscard]] ArpScreen& patternScreen() noexcept { return *screen; }
        /** The Chord's keys (WP30 bundle 4): the chord as set, on C. */
        [[nodiscard]] ChordKeys& chordKeyboard() noexcept { return *chordKeys; }

        /** The arp the lanes show: 0 or 1 a layer's own, ids::soundArp the sound's. */
        [[nodiscard]] int arpShown() const noexcept { return shownArp; }
        /** Its knobs: the Arp's fourteen in the engine's order (D392), then Chord and Strum. */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** The lanes as text, for read_screen. */
        [[nodiscard]] juce::String says() const;

        /** The live pass (0.10.2, D504): the pattern screen follows the arp the lanes show, from the record's arps block:
            a layer's own arp its layer's; the sound's arp the layer tab last in view's, or the other layer's while only
            it holds notes. */
        void showLive(const coolsynth::synth::v3::LiveFrame&);
        /** No record for a while: the screen as set, on C E G, no step. */
        void restLive();
        /** Which layer's record the screen follows: 0 or 1; for tests. */
        [[nodiscard]] int followedLayer() const noexcept { return followed; }

        static constexpr int arpKnobCount = 14, chordKnobCount = 2;

    private:
        class Spot;
        class MoreTab;
        void bindKnobs();
        void layOutHead();
        /** WP38: everything placed for the arp on or off and the Arp open or not: its bounds, the lanes' spots, the knobs
            in view, the screen, the side tab; the Sounds lane told. One pass, no frame between. */
        void placeAll();
        /** The Voices lane's four bound to its layer's settings (WP38). */
        void bindVoices();
        /** The board's point at its own (0, 0). */
        [[nodiscard]] juce::Point<float> origin() const;
        void paintKnob(juce::Graphics&, const coolsynth::controls::Knob&) const;
        void showSwitchWords();
        /** A knob's place and whole name as WP11 words them, "Arp · Ratchet Chance", "Chord · layer B" (its hint line and
            its learn menu's head). */
        [[nodiscard]] juce::String knobPlace(int index) const;
        /** The chord the lanes show: "type", "strum", "learn" of the sound's or the layer's own. */
        [[nodiscard]] juce::RangedAudioParameter* chordSetting(const juce::String& field) const;

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        Actions actions;

        CapButton onSwitch, latch, newPatterns, learn;
        /** 0.13.2 (D566): the Chord card's On switch, over the chord's type: Off sets it to Off, On brings back the type
            last seen on this arp in this session (Octave, the first after Off, when none was). "chord.on". */
        CapButton chordOn;
        std::array<int, 3> chordTypeSeen {}; // per arp (0 A, 1 B, 2 the sound's): the last type other than Off seen
        /** The chord type's index in its choices (0 Off). */
        [[nodiscard]] int chordTypeNow() const;
        /** The Chord switch's click: Off, or the type seen last; one undo step. */
        void switchChord();
        CapButton layerA, layerB; // WP38: the Voices card's A | B
        std::unique_ptr<Spot> arpSpot, arpLaneSpot, chordLaneSpot, voicesLaneSpot, voicesSpot;
        std::unique_ptr<MoreTab> moreTab, lessTab; // the side column's bigger arrow "closed.arp.grow" (alias "closed.arp.more") and smaller "closed.arp.shrink" (WP39)
        // Mode, Voices, Glide, Bend; under them Accent, Threshold and Slide (0.20.0, D588)
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 7> voices;
        int voicesShown = 0, seenTabLayer = -1;
        bool opened = false;
        std::unique_ptr<ArpScreen> screen;   // "arp.screen"
        std::unique_ptr<ChordKeys> chordKeys; // "chord.keys"
        /** The screen shown the arp in view's settings, as the engine gets them. */
        void showPattern();
        std::array<std::unique_ptr<coolsynth::controls::Knob>, arpKnobCount + chordKnobCount> pool;
        // the heads laid out, on whole pixels (D406)
        juce::Rectangle<float> onArea, latchArea, newPatternsArea, learnArea, chordOnArea, layerAArea, layerBArea;
        float whoRight = 0.0f;
        bool shownOn = false;
        bool pinnedShown = true; // WP42: the Pinned bar over the lanes
        int shownArp = -1;
        int followed = 0;
        bool fedLive = false; // the screen follows the records now
    };
}
