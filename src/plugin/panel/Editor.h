#pragma once

#include <array>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/panel/Parts.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"

namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The Editor view's section (D375, WP05; 0.25.0, D604): the ground from the strip's foot to the hint line, and the
    navigation's buttons, which stand in the top bar (0.33.0, D652, D653: hostIn hands them to the Play strip, which
    draws their recesses). From the logo, each group in a recess of its own, 12 apart: Layer A | Layer B joined, the
    picked one filled pale blue ("+ Layer B", paler, while the sound has no layer B), Matrix, Play | Editor joined as a
    pair with exactly one on, the chosen one filled light, then Controls and Keys, 8 apart. Lamps only on Matrix,
    Controls and Keys. A right click on a layer's button
    opens its menu: Copy to the other layer (the whole layer or one card), Delete layer, and the layer actions of D404.
    Solo or Muted is a small tag on a layer's button (D406). The painted eye and the Copy to B button went (0.32.0).
*/
namespace coolsynth::panel
{
    class Editor final : public Section
    {
    public:
        /** What the view buttons ask of the board. */
        struct Views
        {
            std::function<void(bool editor)> showPair; // Play (false) or Editor (true): the pair, exactly one on
            std::function<void()> toggleControls, toggleKeys;
            std::function<void()> addLayerB;           // "+ Layer B": an empty layer B made, Layer B picked
            std::function<void(int layer)> deleteLayer;
            std::function<void(int layer)> pickLayer;  // a layer picked while the Matrix shows: it stays, listing that layer
        };

        Editor(Context, coolsynth::ui::ViewState&, coolsynth::ui::InterfaceModel&, juce::AudioProcessorValueTreeState&, UiMap&,
               std::function<void(int tab)> showTab, Views,
               std::function<void()> changed);
        ~Editor() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void poll() override;

        /** 0.33.0: its buttons into the top bar (`bar`, at the board's top left); `onLaidOut` hears the recesses and the
            buttons' places, in the bar's coordinates, now and each time they move. */
        void hostIn(juce::Component& bar, std::function<void(const std::vector<juce::Rectangle<float>>& recesses, const std::vector<juce::Rectangle<float>>& buttons)> onLaidOut);

        /** "Layer A", "Layer B" or "Matrix", the tab shown. */
        [[nodiscard]] juce::String says() const;

        /** The navigation row's buttons, left to right. */
        enum Button { layerA, layerB, matrix, play, editor, controls, keys, buttonCount };
        /** A button's place in the top bar's (the board's) coordinates. */
        [[nodiscard]] juce::Rectangle<float> buttonArea(Button) const;
        /** Its words as drawn: "+ Layer B" while the sound has no layer B. */
        [[nodiscard]] juce::String wordsOf(Button) const;
        /** On: the layer picked or the Matrix shown, the view chosen or shown. Layer B while it is "+ Layer B" is not. */
        [[nodiscard]] bool lampOn(Button) const;
        [[nodiscard]] bool hasLamp(Button) const;
        /** Layer A or B clicked: the layer's cards, or with the Matrix shown the Matrix on that layer (0.35.1). */
        void pickLayer(int layer);
        /** The recesses as drawn, left to right: the layers, the Matrix, the pair, Controls and Keys (the bar's coordinates). */
        [[nodiscard]] const std::vector<juce::Rectangle<float>>& plates() const noexcept { return plateList; }
        /** The row's left plates as one area (from the first plate's left to the last one's right). */
        [[nodiscard]] juce::Rectangle<float> plateArea() const;

        /** A layer's menu (D404), as a right click on its button opens it: Copy to the other layer, Delete layer, then
            swap, double, the other layer an octave down or up, Solo; Copy layer, Paste into layer A or B through the
            clipboard (WP11, D448); a second column copies one card of the layer into the other's same place. */
        void showLayerMenu(int layer);
        /** Its items' ids, handed back by the menu. */
        enum LayerItem { copyToOther = 1, swap, doubleLayer, octaveDown, octaveUp, solo, deleteIt, copyLayer, pasteIntoA, pasteIntoB,
                         copyNote = 20, copyFirstCard = 30 };
        /** A notice on the hint line: what Copy layer and Paste did (WP11). */
        std::function<void(const juce::String&)> notice;

        class NavButton;
        /** "Solo", "Muted" or nothing: the small tag a layer's button carries now (D406). */
        [[nodiscard]] juce::String tagOf(int layer) const;
        [[nodiscard]] static juce::Colour soloGround(const kit::Palette& p, bool) noexcept { return p.ink; }
        [[nodiscard]] static juce::Colour soloWord(const kit::Palette& p, bool) noexcept { return p.panel; }

        /** The sound has a layer B (InterfaceModel::layerEmpty(1) is false). */
        [[nodiscard]] bool hasLayerB() const;

    private:
        std::function<void(const std::vector<juce::Rectangle<float>>&, const std::vector<juce::Rectangle<float>>&)> laidOut;
        /** The recesses and buttons on whole pixels: each recess 5 round its buttons, a joined pair 1 apart, Controls and
            Keys 8 apart, the recesses 12 apart. */
        void layOutRow();

        coolsynth::ui::ViewState& view;
        coolsynth::ui::InterfaceModel& model;
        juce::AudioProcessorValueTreeState& state;
        UiMap& map;
        std::function<void(int)> showTab;
        Views views;
        std::function<void()> changed;
        std::array<std::unique_ptr<NavButton>, buttonCount> buttons;
        std::vector<juce::Rectangle<float>> plateList;
        std::array<bool, buttonCount> litShown {};
        int shownSolo = -2;
        bool shownB = false;
    };
}
