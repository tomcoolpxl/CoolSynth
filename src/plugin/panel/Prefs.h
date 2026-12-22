#pragma once

#include <array>
#include <memory>
#include <vector>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

class SynthAudioProcessor;

/*
    Preferences in the etched look, two columns (D399, WP11's words): the board dimmed, and over it the kit's plate
    with the unfolded card's shadow, measured on docs/design/mockups/coolsynth-etched-prefs.html at one CSS pixel on
    one device pixel (build/wp11-prefs-measure/). Left: Sound, Audio and MIDI (the app), MIDI controller, Keyboard size,
    Reset; right: Multicore, Velocity curve, Theme, Knob value arcs, MCP server (the app); the CPU's two lines at the
    foot. A set of choices is the drawing's caps side by side, the chosen one's lens lit. Every row of the old card
    (D197) does what it did. Message thread.
*/
namespace coolsynth::panel
{
    class Prefs final : public juce::Component
    {
    public:
        /** What the card hands to the editor round the board: windows it opens, the skin it changes. */
        struct Actions
        {
            std::function<void()> saveSound;        // the Save sound window
            std::function<void()> controllerSetup;  // the controller setup's card (D211)
            std::function<void()> resetDone;        // the panel goes back to Home, layer A
            std::function<void(int)> theme;         // 0 graphite, 1 silver
            std::function<void(bool)> valueArcs;    // the value arcs on knobs
            std::function<void(int)> windowSize;    // WINDOW SIZE in per cent (0.10.1): the window at it, kept for new ones
        };

        /** Where its changing words come from; tests put the longest ones in. */
        struct Words
        {
            std::function<juce::String()> controller, mcp, cpuLoad, cpuCores;
            /** WINDOW SIZE's second line (0.10.1): the sizes too large for this screen, "Too large here: 150, 200. The
                open lid is fitted."; empty where all fit. */
            std::function<juce::String()> windowSize;
        };

        Prefs(Section::Context, SynthAudioProcessor&, UiMap&);
        ~Prefs() override;

        Actions actions;
        Words words;

        /** WINDOW SIZE's caps, in per cent (WP22 pick 1 A). */
        static constexpr std::array<int, 5> windowSizes { 75, 100, 125, 150, 200 };

        void show();
        void hide();
        [[nodiscard]] bool showing() const noexcept { return isVisible(); }

        /** The board's size changed: the plate centred again. */
        void resized() override;
        /** On a frame while it shows: the lenses, the says lines, the CPU's lines. */
        void poll();
        /** The skin changed: its kept image made again. */
        void remake();
        /** Its kept image's section, for the board's repaints after a change of scale. */
        [[nodiscard]] Section& plateSection() noexcept;

        void paint(juce::Graphics&) override;
        /** A dialog to a screen reader (WP12), "Preferences". */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return focus::dialogHandler(*this); }
        void mouseDown(const juce::MouseEvent&) override;

        // ---- For tests ----
        struct Row
        {
            juce::String label;
            int column = 0;
            juce::Rectangle<float> area;   // in the board
            juce::String says;             // the line under it, empty where none
        };
        [[nodiscard]] std::vector<Row> rows() const;
        [[nodiscard]] juce::Rectangle<float> plateArea() const;      // in the board
        [[nodiscard]] juce::Rectangle<float> columnArea(int c) const; // in the board
        [[nodiscard]] juce::StringArray footLines() const;
        /** 0.34.0 (D662): the version line as shown ("Version 0.34.0", the About box's), and its place in the board: at
            the foot's right in two columns, in the head before the x in three. */
        [[nodiscard]] juce::String versionShown() const;
        [[nodiscard]] juce::Rectangle<float> versionArea() const;
        [[nodiscard]] bool confirmingReset() const noexcept;
        /** A line as it is lettered in its room (the room's width, cut with "…" only past it). */
        [[nodiscard]] static juce::Font saysFont();

        class Plate;

    private:
        SynthAudioProcessor& synth;
        UiMap& map;
        std::unique_ptr<Plate> plate;
        std::unique_ptr<juce::Component> plateShadow; // 0.18.0: the menus' soft shadow behind the plate (FloatShadow.h), after it so it goes first
    };
}
