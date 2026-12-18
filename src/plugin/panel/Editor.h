#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"

namespace coolsynth::ui { class InterfaceModel; struct ViewState; }

/*
    The lid's open face (D375, WP05): what stands in the sound list's place while the lid is open. Its top row holds
    the three tabs, Layer A, Layer B and Matrix (a right click on a layer's tab: its menu of layer actions, D404; Solo
    or Muted as a small tag on a layer's tab, D406), the layers' Balance, Detune and Spread as little wells with a
    position line (D406, coolsynth-etched-additions.html section 3 "way 2"; since WP15 bundle 6 drawn as a compact card's
    bar, worked as a knob: its menu, wheel and typing), and on a layer's tab the other layer as a
    thin box to click
    (coolsynth-etched-window.html, states "Lid open" and "Matrix, list"). Under the row: on a layer's tab the panel's
    ground, with the rack's rows (Rack.h, WP06) laid over it by the board; on the Matrix tab the Matrix section (Matrix.h), which the board lays over
    this one.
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
        void readValues() override;
        void poll() override;

        /** The tab row: 8 over it and the row's 26 (0.10.0, WP29: the tabs at 172 on the board). The Matrix lies under
            it, and under the Macros strip when that is open. */
        static constexpr int tabRowHeight = 38; // WP40: the designer's row, 10 under the strip and 28 high

        /** "Layer A", "Layer B" or "Matrix", and on a layer's tab the other layer's box as text. */
        [[nodiscard]] juce::String says() const;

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
        /** The knob menu for Balance, Detune or Spread (WP15 bundle 6): the board's, with its head. */
        std::function<void(juce::Component&, const juce::String& head)> knobMenu;

        class Tab;
        class Other;
        class LayerSetting;
        /** Balance, Detune and Spread (D404, D406 "way 2"): in the tab row on every tab (WP38: the layer's Mode, Voices,
            Glide and Bend are the closed lid's Voices lane's, ArpBox). */
        [[nodiscard]] LayerSetting& layerSetting(int i) { return *settings[static_cast<std::size_t>(juce::jlimit(0, 2, i))]; }
        /** "Solo", "Muted" or nothing: the small tag a layer's tab carries now (D406). */
        [[nodiscard]] juce::String tagOf(int layer) const;
        /** The Solo tag's ground and word: on an unchosen tab the lettering's ink with the panel's colour on it; on the
            chosen (orange) tab dark with a light word (D414). */
        [[nodiscard]] static juce::Colour soloGround(const kit::Palette& p, bool chosen) noexcept { return chosen ? p.hotInk : p.ink; }
        [[nodiscard]] static juce::Colour soloWord(const kit::Palette& p, bool chosen) noexcept { return chosen ? p.tabOn : p.panel; } // on the chosen tab: the tab's own fill (WP29)

    private:
        [[nodiscard]] juce::String otherNow() const;
        [[nodiscard]] bool ownArpOn() const;
        void ownArpWords();
        /** D577: the still picture shows what this names (the layer in view's Copy words and Own arp switch, the other
            layer's box, the row's places); a change of it shows the picture kept for it, made the first time, so a tab
            seen before is shown without drawing it again. Anything else that changes the picture still makes all anew. */
        [[nodiscard]] juce::String stillLook() const;
        void showLook();
        /** The tab row on whole pixels (D406): the tabs 8 apart from 17, the other layer's box 16 after them to 1263. */
        void layOutRow();
        juce::Rectangle<float> otherArea;

        coolsynth::ui::ViewState& view;
        coolsynth::ui::InterfaceModel& model;
        juce::AudioProcessorValueTreeState& state;
        UiMap& map;
        std::function<void(int)> showTab;
        std::function<void()> changed;
        std::array<std::unique_ptr<Tab>, 3> tabs;
        std::array<std::unique_ptr<LayerSetting>, 3> settings; // Balance, Detune, Spread (WP38: the layer's own four left the row)
        std::unique_ptr<CapButton> ownArp;                     // WP34 (q5 A); WP38: 14 after Spread
        juce::Rectangle<float> ownArpArea;
        std::unique_ptr<CapButton> copy;                       // 0.16.0: Copy to B or A, 8 after the Matrix tab
        juce::Rectangle<float> copyArea;
        juce::String shownCopy;
        int shownOwnLayer = -1;
        std::unique_ptr<Other> other;
        int shownSolo = -2;
        int shownTab = -1;
        juce::String shownOther;
    };
}
