#pragma once

#include <array>
#include <functional>
#include <memory>

#include <juce_audio_utils/juce_audio_utils.h>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/SettingValue.h"

namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The hint line and the keys (D375, WP04), the foot of the drawing: one line naming what is under the mouse and how
    to work it, with the keys' fold arrow at its right; under it the Pitch and Mod strips left of the keys (D404, D406,
    coolsynth-etched-additions.html section 4), the existing flat keyboard and the line over the player's own keys.
*/
namespace coolsynth::panel
{
    class HintLine final : public Section
    {
    public:
        HintLine(Context, coolsynth::ui::ViewState&, UiMap&, std::function<void()> toggleKeys);
        ~HintLine() override;

        void paintStill(juce::Graphics&) override;
        void poll() override;

        /** What the mouse is over (empty: the drawing's words for nothing), or a notice that stands for a while. */
        void setHover(const juce::String& text);
        /** A notice on the hint line, said; `important`: a refusal, said over what is being said (WP12); `said` false:
            shown only (a sound the list's cursor loaded, its focused row says it). */
        void setNotice(const juce::String& text, int milliseconds, bool important = false, bool said = true);
        /** The notice standing, else "Loading …", else empty (WP14 F8: the open browser's line shows it too). */
        [[nodiscard]] juce::String noticeNow() const { return notice.isNotEmpty() ? notice : loading; }
        /** A sampled instrument being read in (D404): "Loading <instrument>…" stands on the line until it is ready, after
            a notice and over the mouse's words. Empty: none. */
        void setLoading(const juce::String& instrument);
        /** Every notice and "Loading …" as it comes (WP12: the announcer says them). */
        std::function<void(const juce::String&, bool important)> onNotice;
        /** U2: words the line rests on while the mouse is over nothing, in place of its own (the app with no sound
            output); empty: its own. Read on a frame; said once as they come. */
        std::function<juce::String()> resting;
        [[nodiscard]] juce::String says() const;
        /** What it letters: says(), fitted to its room. */
        [[nodiscard]] juce::String lettered() const;

        /** Words as the hint line letters them in `room` design pixels (WP11): whole when they fit; else the "mod:" list
            shortened first ("mod: Warmth -35 %, Env 2 and 3 more"), then cut on a whole character, ending in "…". */
        [[nodiscard]] static juce::String fitted(const juce::String& text, const juce::Font& font, float room);
        /** The room its words have. */
        [[nodiscard]] float room() const { return static_cast<float>(line.getWidth()); }

        /** The fold arrow, as a click on it. */
        void clickFold();

        static constexpr int height = 26;

        class Fold;

    private:
        coolsynth::ui::ViewState& view;
        UiMap& map;
        std::unique_ptr<Fold> fold;
        Readout line;
        juce::String hover, notice, loading, restingNow;
        juce::uint32 noticeUntil = 0;
    };

    class KeysRow final : public Section
    {
    public:
        /** send: a message the strips play, as a keyboard's bend and mod wheels would (the processor's live MIDI).
            bendRange: the bend range in semitones of the layer in view, which the Pitch strip's hint reads by (D414). */
        KeysRow(Context, juce::MidiKeyboardState&, coolsynth::ui::InterfaceModel&, UiMap&, std::function<void(const juce::MidiMessage&)> send,
                std::function<float()> bendRange);
        ~KeysRow() override;

        void paintStill(juce::Graphics&) override;
        void poll() override;
        void lookAgain() override { poll(); }

        /** The keys with their margin under them and the frame's edge: the drawing's 56 and 12, and the 1 of the edge. */
        static constexpr int height = 69;

        [[nodiscard]] juce::Component& keyboard() noexcept;
        [[nodiscard]] juce::String says() const;

        /** Pitch (-1 to 1, 0 at rest, springing back on release) or Mod (0 to 1, staying): a strip of the kit's well,
            upright, with a handle; dragged up or down. It reaches the sound as a keyboard's bend and mod wheels do. */
        class Strip final : public juce::Component, public Settable
        {
        public:
            Strip(KeysRow&, bool isPitch, std::function<void(const juce::MidiMessage&)> send);
            void set(float value);
            [[nodiscard]] float value() const noexcept { return shown; }
            [[nodiscard]] bool isPitch() const noexcept { return pitch; }
            /** The bend as MIDI carries it, 0 to 16383, 8192 at rest. */
            [[nodiscard]] int bendValue() const noexcept;
            /** The MCP's click with a value, 0 to 1 of the travel: Pitch stays where it is set (no mouse to let go). */
            bool setFromOutside(float travel, juce::String& said) override;
            /** Its hint again (the bend range or the layer in view may have changed while bent). */
            void updateWords();
            void mouseDown(const juce::MouseEvent&) override;
            void mouseDrag(const juce::MouseEvent&) override;
            void mouseUp(const juce::MouseEvent&) override;
            void paint(juce::Graphics&) override;
            /** A setting's keys (WP12): the arrows, Page keys, Home, End; Delete back to rest (Pitch's middle, Mod's foot). */
            bool keyPressed(const juce::KeyPress&) override;
            /** Pitch springs back when the keys leave it, as when the mouse lets go. */
            void focusLost(FocusChangeType) override;
            std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
            [[nodiscard]] int valueEventsRaised() const noexcept { return events.raised; }

        private:
            [[nodiscard]] float handleCentre() const;
            void dragTo(float y);

            KeysRow& owner;
            const bool pitch;
            std::function<void(const juce::MidiMessage&)> send;
            float shown = 0.0f;
            bool sent = false;
            controls::ValueEvents events;
        };
        [[nodiscard]] Strip& pitchStrip() noexcept { return *strips[0]; }
        [[nodiscard]] Strip& modStrip() noexcept { return *strips[1]; }

    private:
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        std::unique_ptr<juce::MidiKeyboardComponent> keys;
        std::function<float()> bendRange;
        std::array<std::unique_ptr<Strip>, 2> strips;
        int shownStart = -1, shownLow = -1, shownKeys = -1;
    };
}
