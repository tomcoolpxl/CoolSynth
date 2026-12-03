#pragma once

#include <array>
#include <memory>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The lid's open face (D375, WP05): what stands in the sound list's place while the lid is open. Its top row holds
    the three tabs, Layer A, Layer B and Matrix (a right click on a layer's tab: its menu of layer actions, D404), and on a
    layer's tab the other layer as a thin box to click
    (coolsynth-etched-window.html, states "Lid open" and "Matrix, list"). Under the row: on a layer's tab the panel's
    ground, with the rack's rows (Rack.h, WP06) laid over it by the board; on the Matrix tab the Matrix section (Matrix.h), which the board lays over
    this one.
*/
namespace coolsynth::panel
{
    class Editor final : public Section
    {
    public:
        Editor(Context, coolsynth::ui::ViewState&, coolsynth::ui::InterfaceModel&, UiMap&, std::function<void(int tab)> showTab,
               std::function<void()> changed);
        ~Editor() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void poll() override;

        /** The tab row: the section's padding 10 and the row's 26. The Matrix lies under it. */
        static constexpr int tabRowHeight = 36;

        /** "Layer A", "Layer B" or "Matrix", and on a layer's tab the other layer's box as text. */
        [[nodiscard]] juce::String says() const;

        /** A layer's menu (D404), as a right click on its tab opens it, in the panel's menu look: copy to the other
            layer, swap, double, the other layer an octave down or up, Solo, Clear. */
        void showLayerMenu(int layer);
        /** Its items' ids, handed back by the menu. */
        enum LayerItem { copyToOther = 1, swap, doubleLayer, octaveDown, octaveUp, solo, clear };

        class Tab;
        class Other;

    private:
        [[nodiscard]] juce::String otherNow() const;
        /** The tab row on whole pixels (D406): the tabs 8 apart from 17, the other layer's box 16 after them to 1263. */
        void layOutRow();
        juce::Rectangle<float> otherArea;

        coolsynth::ui::ViewState& view;
        coolsynth::ui::InterfaceModel& model;
        UiMap& map;
        std::function<void(int)> showTab;
        std::function<void()> changed;
        std::array<std::unique_ptr<Tab>, 3> tabs;
        std::unique_ptr<Other> other;
        int shownTab = -1;
        juce::String shownOther;
    };
}
