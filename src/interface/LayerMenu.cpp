#include "interface/LayerMenu.h"

#include <array>

#include "interface/InterfaceModel.h"
#include "interface/Notices.h"
#include "interface/PartNames.h"
#include "interface/ViewSteps.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::ui::layerMenu
{
    namespace
    {
        constexpr std::array<std::pair<int, const char*>, 11> rowKeys { {
            { copyToOther, "copyAcross" }, { deleteIt, "delete" }, { swap, "swap" }, { doubleLayer, "double" },
            { octaveDown, "octaveDown" }, { octaveUp, "octaveUp" }, { solo, "solo" }, { copyLayer, "copy" },
            { pasteIntoA, "pasteA" }, { pasteIntoB, "pasteB" }, { copyNote, "note" },
        } };
    }

    Menu of(SynthAudioProcessor& synth, int layer)
    {
        auto& model = synth.getInterfaceModel();
        const auto& state = synth.getValueTreeState();
        Menu m;
        m.layer = layer = juce::jlimit(0, 1, layer);
        const int across = 1 - layer;
        const bool hasB = ! model.layerEmpty(1);
        const juce::String to = across == 1 ? "B" : "A";
        using Item = menu::Item;
        auto& spec = m.spec;
        spec.head = layer == 0 ? "Layer A" : "Layer B";
        spec.mapName = layer == 0 ? "tab.layerA.menu" : "tab.layerB.menu"; // WP11: read, clicked and pictured by name (D443)
        spec.columns.push_back({});
        {
            auto& items = spec.columns.back().items;
            // 0.32.0 (D647): the two the direction names first; a single layer is always A, so the only layer stays
            items.push_back({ Item::Kind::row, "Copy to Layer " + to, model.layerEmpty(across) ? juce::String() : "over Layer " + to, copyToOther });
            items.push_back({ Item::Kind::row, "Delete layer", {}, deleteIt, hasB });
            items.push_back({ Item::Kind::separator });
            items.push_back({ Item::Kind::row, "Swap A and B", {}, swap, hasB });
            items.push_back({ Item::Kind::row, "Double", {}, doubleLayer });
            items.push_back({ Item::Kind::row, "Other layer: octave down", {}, octaveDown });
            items.push_back({ Item::Kind::row, "Other layer: octave up", {}, octaveUp });
            items.push_back({ Item::Kind::separator });
            items.push_back({ Item::Kind::row, "Solo", {}, solo, hasB, model.soloLayer() == layer, true });
            // a layer through the clipboard, into this CoolSynth or another (D235, D448)
            const bool layerOnClipboard = clip::familyOf(clip::text()) == "layer";
            items.push_back({ Item::Kind::separator });
            items.push_back({ Item::Kind::row, "Copy layer", {}, copyLayer });
            items.push_back({ Item::Kind::row, "Paste into layer A", {}, pasteIntoA, layerOnClipboard });
            items.push_back({ Item::Kind::row, "Paste into layer B", {}, pasteIntoB, layerOnClipboard });
        }
        // the Copy to B button's menu before 0.32.0 (0.16.0): one card of the layer into the other's same place
        spec.columns.push_back({});
        auto& column = spec.columns.back();
        column.head = "Copy one card to Layer " + to;
        for (const int section : { 0, 1, 3 })
        {
            const auto there = model.slotsOf(section, across);
            const auto here = model.slotsOf(section, layer);
            for (std::size_t i = 0; i < here.size(); ++i)
                if (const auto spot = clip::Spot::ofCard(here[i].code, layer); spot.has_value() && spot->kind != clip::Spot::Kind::master && ! here[i].empty)
                {
                    const bool full = i < there.size() && ! there[i].empty;
                    column.items.push_back({ Item::Kind::row, names::nameOf(state, spot->prefix()),
                                             full ? "over " + names::nameOf(state, clip::acrossOf(*spot).prefix()) : juce::String("as a new card"),
                                             copyFirstCard + static_cast<int>(m.cards.size()) });
                    m.cards.push_back(*spot);
                    m.taken.push_back(full);
                }
        }
        column.items.push_back({ Item::Kind::separator });
        column.items.push_back({ Item::Kind::row, "Routes and pins stay behind", {}, copyNote, false });
        return m;
    }

    juce::String pick(SynthAudioProcessor& synth, const Menu& m, int chosen)
    {
        auto& model = synth.getInterfaceModel();
        const int layer = m.layer, across = 1 - layer;
        juce::String said;
        if (chosen >= copyFirstCard)
        {
            const auto at = static_cast<std::size_t>(chosen - copyFirstCard);
            if (at < m.cards.size() && clip::copyAcross(synth, m.cards[at], said) && m.taken[at])
                return undoNotice::of(said);
            return said;
        }
        if (chosen == copyLayer)
        {
            clip::setText(clip::copyLayer(synth, layer));
            return "Copied layer " + juce::String(layer == 0 ? "A" : "B");
        }
        if (chosen == pasteIntoA || chosen == pasteIntoB)
        {
            (void) clip::pasteLayer(synth, clip::text(), chosen == pasteIntoA ? 0 : 1, said);
            return said;
        }
        if (chosen == deleteIt)
            return viewSteps::deleteLayer(synth, layer);
        // the model's actions of the Layers page (D196), for this layer
        int action = -1;
        switch (chosen)
        {
            case copyToOther: action = 0; break;
            case swap:        action = 2; break;
            case doubleLayer: action = 3; break;
            case octaveDown:  action = 4; break;
            case octaveUp:    action = 5; break;
            case solo:        action = 6; break;
            default:          return {};
        }
        const bool replaced = action == 0 && ! model.layerEmpty(across);
        model.doLayerAction(action, layer);
        // what it did and to which layer, on the hint line and said (WP15 bundle 7): the other layer is out of sight
        const auto words = model.layerActionNotice(action, layer);
        return replaced && words.isNotEmpty() ? undoNotice::of(words) : words;
    }

    juce::String rowKey(const Menu& m, int id)
    {
        if (id >= copyFirstCard && static_cast<std::size_t>(id - copyFirstCard) < m.cards.size())
            return "card:" + m.cards[static_cast<std::size_t>(id - copyFirstCard)].prefix();
        for (const auto& [rowId, key] : rowKeys)
            if (rowId == id)
                return key;
        return {};
    }

    int rowId(const Menu& m, const juce::String& key)
    {
        for (std::size_t i = 0; i < m.cards.size(); ++i)
            if (key == "card:" + m.cards[i].prefix())
                return copyFirstCard + static_cast<int>(i);
        for (const auto& [id, k] : rowKeys)
            if (key == k)
                return id;
        return 0;
    }
}
