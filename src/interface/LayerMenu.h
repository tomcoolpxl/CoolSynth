#pragma once

#include <vector>

#include "interface/MenuSpec.h"
#include "interface/SlotClipboard.h"

class SynthAudioProcessor;

/*
    A layer's menu (the title bar's Layer A or Layer B right-clicked; 0.32.0, D647): Copy to the other layer, Delete
    layer, Swap A and B, Double, the other layer an octave down or up, Solo, the layer through the clipboard (WP11,
    D448); a second column copies one card of the layer into the other's same place. The same for every editor: the
    panel's title bar shows it as its menu, the link as the page's (layer.menu, layer.do). Message thread.
*/
namespace coolsynth::ui::layerMenu
{
    /** Its rows' ids, handed back by a menu. */
    enum Row { copyToOther = 1, swap, doubleLayer, octaveDown, octaveUp, solo, deleteIt, copyLayer, pasteIntoA, pasteIntoB,
               copyNote = 20, copyFirstCard = 30 };

    struct Menu
    {
        menu::Spec spec;
        int layer = 0;
        std::vector<clip::Spot> cards; // the second column's, copyFirstCard on
        std::vector<bool> taken;       // whether the other layer's same place has a card (the copy replaces it)
    };

    [[nodiscard]] Menu of(SynthAudioProcessor&, int layer);
    /** A row picked: done, and its notice's words (an undo offer where it replaced something). Delete layer goes through
        viewSteps::deleteLayer, the picked layer with it. */
    [[nodiscard]] juce::String pick(SynthAudioProcessor&, const Menu&, int id);
    /** A row's key for a page ("copyAcross", "card:pA.g1"), and back; empty and 0 for none. */
    [[nodiscard]] juce::String rowKey(const Menu&, int id);
    [[nodiscard]] int rowId(const Menu&, const juce::String& key);
}
