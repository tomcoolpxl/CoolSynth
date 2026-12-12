#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }

/*
    The Arp and Chord box (WP10 chunk 7, D390, D392, D395, D404, D415, D429) in the closed lid's body, beside the sound
    list, as coolsynth-etched-window.html "Lid closed" places it and coolsynth-etched-arp-box.html way A draws it: the
    Arp plate (its switch, Latch, Rate, Pattern, Octaves, Gate, Swing, and "10 more", which unfolds the plate one line
    downward, floating, with nine knobs and New Patterns) and the Chord plate (Chord, Strum, Learn). While the layer
    tab last in view has its Own arp on, both edit that layer's own arp and chord, headed "Arp · layer A" and
    "Chord · layer A". The top bar's Arp cap (PlayStrip) switches the same arp, through the helpers below.
*/
namespace coolsynth::panel
{
    /** The arp the box and the top bar's Arp cap edit (D404, D415): the layer tab last in view's own while its Own arp is
        on (0 layer A, 1 layer B), else the sound's (parameters::ids::soundArp). */
    [[nodiscard]] int arpInView(SynthAudioProcessor&);
    /** Its plate's head as printed: "Arp", or "Arp · layer A" on a layer's own arp. */
    [[nodiscard]] juce::String arpHeadOf(int arp);
    /** The Chord plate's head: "Chord", or "Chord · layer A" on a layer's own arp (D429). */
    [[nodiscard]] juce::String chordHeadOf(int arp);
    /** Whether that arp plays. */
    [[nodiscard]] bool arpIsOn(SynthAudioProcessor&, int arp);
    /** The arp in view switched on or off, one undo step. */
    void toggleArpInView(SynthAudioProcessor&);
    /** WP11's line for the top bar's cap and the box's switch: "Arp: off · click: on", "Arp · layer A: on · click: off". */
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
        /** Only its plates take the mouse: the list's panel and the hint line around and under them stay theirs. */
        bool hitTest(int x, int y) override;

        // Its place on the board (design pixels): the plates' top 10 under the sound list's top (270 since 0.10.0's top
        // strip, the lid's row and the Macros strip, WP29), the Arp plate from
        // 495, the Chord plate 8 after it ending on the panel's right line 1263 (D406); 470, 550 and 210 wide with the
        // list, measured on the arp-box page at one CSS pixel a device pixel
        static constexpr int boardX = 495, boardY = 280, width = 768;
        static constexpr float arpWidth = 550.0f, chordX = 558.0f, chordWidth = 210.0f;
        static constexpr float foldedHeight = 120.0f, openHeight = 198.0f; // the page's 119.84 and 197.69 on whole pixels
        /** The box's bounds on the board, folded or open, with room for its shadow under it. */
        [[nodiscard]] juce::Rectangle<int> boundsOnBoard() const;
        /** The plates in its own coordinates. */
        [[nodiscard]] juce::Rectangle<float> arpPlate() const;
        [[nodiscard]] juce::Rectangle<float> chordPlate() const;

        /** "10 more" and "Less" (D395): the box unfolded one line downward, or folded. */
        void setOpen(bool);
        [[nodiscard]] bool isOpen() const noexcept { return open; }
        /** The arp the box shows: 0 or 1 a layer's own, ids::soundArp the sound's. */
        [[nodiscard]] int arpShown() const noexcept { return shownArp; }
        /** Its knobs: the first five, the nine "10 more" unfolds, Chord and Strum. */
        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** The box as text, for read_screen. */
        [[nodiscard]] juce::String says() const;

        static constexpr int arpKnobCount = 14, chordKnobCount = 2;

    private:
        class Spot;
        void bindKnobs();
        void layOutHead();
        void showSwitchWords();
        /** A knob's place and whole name as WP11 words them, "Arp · Ratchet Chance", "Chord · layer B" (its hint line and
            its learn menu's head). */
        [[nodiscard]] juce::String knobPlace(int index) const;
        /** The chord the box shows: "type", "strum", "learn" of the sound's or the layer's own. */
        [[nodiscard]] juce::RangedAudioParameter* chordSetting(const juce::String& field) const;

        SynthAudioProcessor& synth;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        Actions actions;

        CapButton onSwitch, latch, newPatterns, learn;
        std::unique_ptr<Spot> more, arpSpot;
        std::array<std::unique_ptr<coolsynth::controls::Knob>, arpKnobCount + chordKnobCount> pool;
        // the head laid out (D406: on whole pixels, the drawing's gaps)
        juce::Rectangle<float> onArea, latchArea, newPatternsArea, learnArea;
        float moreX = 0.0f, setsX = 0.0f;
        bool open = false, shownOn = false;
        int shownArp = -1;
    };
}
