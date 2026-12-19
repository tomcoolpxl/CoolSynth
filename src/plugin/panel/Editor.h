#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/panel/Parts.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"

namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The Editor view's section (D375, WP05; 0.25.0, D604: the designer's page "Consolidate master stuff"). From the strip's
    foot to the hint line: its top 48 are the bar, whose left plate it draws in every view (the middle and right plates are
    the Play strip's lidRow(), laid over it): Layer A and Layer B as one joined pair, Matrix, and Copy to B (or A) on a
    sunken plate. A right click on a layer's tab opens its menu of layer actions (D404); Solo or Muted is a small tag on a
    layer's tab (D406). Under the bar the pinned row and the Play lanes lie over it when shown, and with the Editor view
    shown the rack's rows (Rack.h, WP06) or the Matrix section (Matrix.h), laid over it by the board.
    0.25.0: Balance, Detune and Spread left the row (the top card's sliders), Own arp went to the Play view's Arp lane,
    the other layer's box went (its two tabs are side by side).
*/
namespace coolsynth::panel
{
    class Editor final : public Section
    {
    public:
        Editor(Context, coolsynth::ui::ViewState&, coolsynth::ui::InterfaceModel&, juce::AudioProcessorValueTreeState&, UiMap&,
               std::function<void(int tab)> showTab,
               std::function<void()> changed);
        ~Editor() override;

        void paintStill(juce::Graphics&) override;
        void lookAgain() override;
        void poll() override;

        /** The bar (D604, topLayout::barHeight): its 9 of ground (0.25.1; 10 before) and the plates' 38. The first section
            under it starts 10 lower. */
        static constexpr int tabRowHeight = topLayout::barHeight;

        /** "Layer A", "Layer B" or "Matrix", the tab shown. */
        [[nodiscard]] juce::String says() const;

        /** The left plate as drawn now, in the section's coordinates: 308 wide, wider while a tab carries Solo or Muted. */
        [[nodiscard]] juce::Rectangle<float> plateArea() const noexcept { return plate; }

        /** A layer's menu (D404), as a right click on its tab opens it, in the panel's menu look: copy to the other
            layer, swap, double, the other layer an octave down or up, Solo, Clear; Copy layer, Paste into layer A or B
            through the clipboard (WP11, D448). */
        void showLayerMenu(int layer);
        /** Its items' ids, handed back by the menu. */
        enum LayerItem { copyToOther = 1, swap, doubleLayer, octaveDown, octaveUp, solo, clear, copyLayer, pasteIntoA, pasteIntoB };
        /** Copy to B or Copy to A (0.16.0, the designer's tab row, after the tabs): its menu, head "Copy into Layer B": the
            whole layer, then each card of the layer in view, each into the same place on the other layer ("over VA" or
            "as a new card"); one undo step each, the notice offering Undo where something was replaced. */
        void showCopyMenu();
        enum CopyItem { copyWholeLayer = 1, copyNote = 2, copyFirstCard = 10 };
        /** "Copy to B" on Layer A (and on the Matrix with Layer A last shown), "Copy to A" on Layer B. */
        [[nodiscard]] juce::String copyWords() const;
        /** A notice on the hint line: what Copy layer and Paste did (WP11). */
        std::function<void(const juce::String&)> notice;

        class Tab;
        /** "Solo", "Muted" or nothing: the small tag a layer's tab carries now (D406). */
        [[nodiscard]] juce::String tagOf(int layer) const;
        /** The Solo tag's ground and word: on an unchosen tab the lettering's ink with the panel's colour on it; on the
            chosen tab dark with a light word (D414). */
        [[nodiscard]] static juce::Colour soloGround(const kit::Palette& p, bool chosen) noexcept { return chosen ? p.hotInk : p.ink; }
        [[nodiscard]] static juce::Colour soloWord(const kit::Palette& p, bool chosen) noexcept { return chosen ? p.tabOn : p.panel; } // on the chosen tab: the tab's own fill (WP29)

    private:
        /** D577: the still picture shows what this names (the Copy words, the chosen tab, the plate's width); a change of
            it shows the picture kept for it, made the first time. */
        [[nodiscard]] juce::String stillLook() const;
        void showLook();
        /** The bar's left plate on whole pixels (D604): the plate 5 in, the pair touching 1 apart, 8 between groups. */
        void layOutRow();

        coolsynth::ui::ViewState& view;
        coolsynth::ui::InterfaceModel& model;
        juce::AudioProcessorValueTreeState& state;
        UiMap& map;
        std::function<void(int)> showTab;
        std::function<void()> changed;
        std::array<std::unique_ptr<Tab>, 3> tabs;
        std::unique_ptr<CapButton> copy;                       // 0.16.0: Copy to B or A, 8 after the Matrix tab
        juce::Rectangle<float> copyArea, plate;
        juce::String shownCopy;
        int shownSolo = -2;
        int shownTab = -1;
    };
}
