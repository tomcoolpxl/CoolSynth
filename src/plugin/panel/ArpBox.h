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
    The Play view's Arp, Chord and Voices lanes (0.25.0, D604; before, the lid closed's lanes: 0.10.1, WP30, WP38, WP42;
    D390, D392, D395, D404, D415, D429). Across the panel, 10 under the bar or the pinned row (ClosedLid.h). The Arp
    lane: its card with On, Latch, New patterns and the layer's Own arp switch in its head, the pattern screen and all
    fourteen settings in two rows of seven, pale while the arp is off. The Chord lane: On, Learn, the chord's keys,
    Chord and Strum. The Voices lane: one layer's Mode, Voices, Glide and Bend, under them Accent, Threshold and Slide,
    the layer tab last in view's, or the one its head's A | B switch chose. While the layer tab last in view has its Own
    arp on, the Arp and Chord edit that layer's own arp and chord ("Arp · Layer A", "Layer A's own arp"). The top bar's
    Arp button (PlayStrip) switches the same arp, through the helpers below.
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
        };

        ArpBox(Context, SynthAudioProcessor&, coolsynth::ui::InterfaceModel&, UiMap&, Actions);
        ~ArpBox() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void readValues() override;
        void poll() override;
        /** Only its lanes take the mouse: the ground between them stays the editor's section's. */
        bool hitTest(int x, int y) override;

        /** Its bounds on the board: from the left line to the right one, the lanes' top to their foot (D604). */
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
        /** The pattern screen (244 by 141 at the Arp card's 9, 35) and the Chord's keys (at the card's 9, 32), in its own
            coordinates. */
        [[nodiscard]] juce::Rectangle<float> screenArea() const;
        [[nodiscard]] juce::Rectangle<float> keysArea() const;

        /** The arp in view plays (its knobs pale while it does not). */
        [[nodiscard]] bool arpOnShown() const noexcept { return shownOn; }
        /** The Own arp switch (D604: from the editor's row to the Arp's head): the layer tab last in view's own arp and
            chord, else the sound's. "tab.ownArp". */
        [[nodiscard]] bool ownArpOn() const;
        /** The Voices lane's layer: 0 A, 1 B (WP38). */
        [[nodiscard]] int voicesLayer() const noexcept { return voicesShown; }
        /** Its four knobs: Mode, Voices, Glide, Bend of that layer. */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> voicesKnobs() const;
        /** The Voices lane as text, for read_screen. */
        [[nodiscard]] juce::String voicesSays() const;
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
        void bindKnobs();
        void layOutHead();
        /** Everything placed: its bounds, the lanes' spots, the knobs, the screen, the heads. One pass, no frame between. */
        void placeAll();
        /** The Own arp switch's click: the layer tab last in view's Own arp flipped, one undo step "Own arp". */
        void switchOwnArp();
        void ownArpWords();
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
        CapButton ownArp; // D604: the editor's row's Own arp switch, in the Arp's head after New patterns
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
        // Mode, Voices, Glide, Bend; under them Accent, Threshold and Slide (0.20.0, D588)
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 7> voices;
        int voicesShown = 0, seenTabLayer = -1;
        std::unique_ptr<ArpScreen> screen;   // "arp.screen"
        std::unique_ptr<ChordKeys> chordKeys; // "chord.keys"
        /** The screen shown the arp in view's settings, as the engine gets them. */
        void showPattern();
        std::array<std::unique_ptr<coolsynth::controls::Knob>, arpKnobCount + chordKnobCount> pool;
        // the heads laid out, on whole pixels (D406)
        juce::Rectangle<float> onArea, latchArea, newPatternsArea, ownArpArea, learnArea, chordOnArea, layerAArea, layerBArea;
        float whoRight = 0.0f;
        bool shownOn = false;
        float lanesTop = 0.0f; // on the board (setLanesTop)
        int shownArp = -1;
        int followed = 0;
        bool fedLive = false; // the screen follows the records now
    };
}
