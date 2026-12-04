#pragma once

#include <array>
#include <memory>
#include <vector>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

class SynthAudioProcessor;
namespace coolsynth::ui { class InterfaceModel; }
namespace coolsynth::synth::v3 { struct LiveFrame; }
namespace coolsynth::midi { enum class Place; }

/*
    The Play strip (D375, WP04), always on the board: the top bar (the sound's name with the buttons before and after
    it, its room and kind, the tempo, the processor's load, Panic, Prefs), the live picture's glass with everything printed on
    it, the eight macro knobs and the smaller row (Glide, Brightness, Space, Layer A, Layer B, Effects, Volume; D406), and the lid's button. As the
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
            std::function<void(int knob, juce::Component&)> learnMenu; // the old panel's knob 1 to 8, 9 the Master fader, 10 to 12 faders 1 to 3
            std::function<void()> changed;                             // a click changed the model: look again now
            std::function<void()> toggleLid;                           // the lid's button (WP05)
            // macros 5 to 8 (D380): no old panel's knob stands there, so their menu learns the setting itself
            std::function<void(const juce::String& parameterId, const juce::String& label, juce::Component&)> learnSettingMenu;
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

        /** The live pass (WP08): the "Out" meter from the record's main output, at the pass's time. */
        void showLive(const coolsynth::synth::v3::LiveFrame&, double secondsNow);
        /** The meter's reading for read_screen and the tests: each column's lit cells, the clip's. */
        [[nodiscard]] juce::String meterSays() const;
        [[nodiscard]] std::array<int, 2> meterCells() const;
        [[nodiscard]] bool meterClipLit() const;

        [[nodiscard]] std::vector<coolsynth::controls::Knob*> knobs() const;
        /** The CPU reading's colour (D406): the lettering's ink, yellow from 60 %, red from 90 %, darker on silver. */
        [[nodiscard]] static juce::Colour cpuColour(const kit::Palette&, int percent);
        [[nodiscard]] juce::String says() const;           // the top bar as text: name, room and kind, tempo, load
        [[nodiscard]] juce::String pictureSays() const;    // the glass as text: each layer's blocks, the master effects

        /** One block printed on the glass: its tag (empty for Amp), its colour, its name. */
        struct Block
        {
            juce::String code, name;
            int colour = 0; // 0 a source, 1 a filter or shaper, 2 an effect, 3 the amp
            bool operator==(const Block&) const = default;
        };
        struct Picture
        {
            std::array<std::vector<Block>, 2> layers;
            std::vector<Block> effects;
            bool operator==(const Picture&) const = default;
        };

    private:
        void paintGlass(juce::Graphics&, juce::Rectangle<float> glass) const;
        void paintPrint(juce::Graphics&, juce::Point<float> origin, bool shadow) const;
        [[nodiscard]] Picture pictureNow() const;
        [[nodiscard]] juce::String roomNow() const;
        /** The sound's name, and " (edited)" after it while it is edited (D421). */
        [[nodiscard]] juce::String nameShown() const;
        void bindKnobs();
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
        Readout name, room, tempo, voices, load;
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 8> macros;
        std::array<std::unique_ptr<coolsynth::controls::Knob>, 7> always;
        Picture picture;
        std::array<juce::String, 8> shownNames;
        bool lidShownOpen = false;
        class Meter;
        std::unique_ptr<Meter> meter;
    };
}
