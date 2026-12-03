#pragma once

#include <memory>

#include <juce_audio_utils/juce_audio_utils.h>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The hint line and the keys (D375, WP04), the foot of the drawing: one line naming what is under the mouse and how
    to work it, with the keys' fold arrow at its right; under it the existing flat keyboard and the line over the
    player's own keys.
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
        void setNotice(const juce::String& text, int milliseconds);
        /** A sampled instrument being read in (D404): "Loading <instrument>…" stands on the line until it is ready, after
            a notice and over the mouse's words. Empty: none. */
        void setLoading(const juce::String& instrument);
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
        juce::String hover, notice, loading;
        juce::uint32 noticeUntil = 0;
    };

    class KeysRow final : public Section
    {
    public:
        KeysRow(Context, juce::MidiKeyboardState&, coolsynth::ui::InterfaceModel&, UiMap&);
        ~KeysRow() override;

        void paintStill(juce::Graphics&) override;
        void poll() override;
        void lookAgain() override { poll(); }

        /** The keys with their margin under them and the frame's edge: the drawing's 56 and 12, and the 1 of the edge. */
        static constexpr int height = 69;

        [[nodiscard]] juce::Component& keyboard() noexcept;
        [[nodiscard]] juce::String says() const;

    private:
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        std::unique_ptr<juce::MidiKeyboardComponent> keys;
        int shownStart = -1, shownLow = -1, shownKeys = -1;
    };
}
