#include "interface/SlotMenu.h"

#include "interface/InterfaceModel.h"
#include "interface/Notices.h"
#include "interface/PartNames.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::ui::slotMenu
{
    namespace
    {
        namespace pv = coolsynth::parameters::v3;

        /** The slot menu's rows' words for the web page's link (rowKey). */
        const std::vector<std::pair<int, juce::String>>& slotRowKeys()
        {
            static const std::vector<std::pair<int, juce::String>> keys {
                { slotCut, "cut" }, { slotCopy, "copy" }, { slotPaste, "paste" }, { slotDuplicate, "duplicate" }, { slotClear, "delete" },
                { slotCopyWithModulation, "copyMods" }, { slotCopyAcross, "copyAcross" }, { slotChangeType, "type" }, { slotSwapWith, "swap" },
                { slotReset, "reset" }, { slotKeep, "keep" } };
            return keys;
        }

        /** A card's key in ViewState::pinnedCards (Keep this size): "A.I2", "M.F1". */
        juce::String keptKey(const CardView& v) { return v.owner + "." + v.code; }

        int routesIn(const juce::String& text)
        {
            int n = 0;
            for (int at = text.indexOf("<ROUTE"); at >= 0; at = text.indexOf(at + 1, "<ROUTE"))
                ++n;
            return n;
        }
    }

    juce::String copiedWords(const juce::String& where, const juce::String& text, bool withModulation)
    {
        if (! withModulation)
            return "Copied " + where;
        const int n = routesIn(text);
        return "Copied " + where + " with " + (n == 0 ? juce::String("no modulation") : juce::String(n) + (n == 1 ? " modulation" : " modulations"));
    }

    std::optional<Menu> of(SynthAudioProcessor& synth, const CardView& v)
    {
        if (slotless(v)) // 0.34.0: and a Layer lane card
            return std::nullopt;
        const auto spot = clip::Spot::ofCard(v.code, v.layer);
        auto& state = synth.getValueTreeState();
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(v.typeId));
        if (! spot.has_value() || type == nullptr)
            return std::nullopt;
        Menu menu;
        menu.view = v;
        menu.at = *spot;
        const bool filled = ! v.empty;
        // Change type ›: the types of the slot's kind as the card's list has them, Off last, the current one lit
        auto change = menu::row(slotChangeType, "Change type");
        change.choice = true;
        const int current = type->getIndex();
        for (int i = 1; i < type->choices.size(); ++i)
        {
            if (! pv::offersType(*type, i)) // not the sources that left (D590)
                continue;
            auto t = menu::row(slotTypeFirst + i, coolsynth::ui::names::shownType(v.section, type->choices[i])); // "Saturator" (0.11.0, WP34 bundle 3)
            t.ticked = i == current;
            change.children.push_back(t);
        }
        {
            auto off = menu::row(slotTypeFirst, type->choices[0]);
            off.ticked = current == 0;
            change.children.push_back(off);
        }
        // Swap with ›: the slots of the same kind in both layers (D448), each with what it holds; dim where a type does not fit
        menu.partners = clip::swapPartners(*spot);
        const auto& partners = menu.partners;
        auto swapWith = menu::row(slotSwapWith, "Swap with", {}, ! partners.empty());
        for (std::size_t i = 0; i < partners.size(); ++i)
        {
            const auto& other = partners[i];
            auto* otherType = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(other.prefix() + ".type"));
            if (otherType == nullptr)
                continue;
            const auto otherName = otherType->getCurrentChoiceName();
            const bool fits = type->choices.contains(otherName) && otherType->choices.contains(type->getCurrentChoiceName());
            // 0.11.0 (WP34 bundle 3): "B · Ladder", "Master · Effect 2 (empty)"
            const auto otherPlace = coolsynth::ui::names::placeOf(state, other.prefix());
            swapWith.children.push_back(menu::row(slotSwapFirst + static_cast<int>(i), otherPlace + (otherType->getIndex() == 0 ? juce::String(" (empty)") : juce::String()),
                                                {}, fits));
        }
        const bool pastes = clip::fits(synth, clip::text(), *spot);
        const auto twin = filled ? clip::duplicateSlot(synth, *spot) : std::nullopt;
        auto& spec = menu.spec;
        spec.head = v.where().trimEnd();
        spec.mapName = v.nameBase() + ".menu"; // D443: read, clicked and pictured by name, its rows by their words
        spec.columns.push_back({});
        // 0.33.0: Bitwig's five first; an idle Paste or Duplicate with its reason on the right, where the key stands
        auto& items = spec.columns.front().items;
        items = { menu::row(slotCut, "Cut", "Ctrl+X", filled), menu::row(slotCopy, "Copy", "Ctrl+C", filled),
                  menu::row(slotPaste, "Paste", pastes ? juce::String("Ctrl+V") : clip::pasteRefusal(synth, clip::text(), *spot), pastes),
                  menu::row(slotDuplicate, "Duplicate", twin.has_value() || ! filled ? juce::String("Ctrl+D") : juce::String("no empty slot"), twin.has_value()),
                  menu::row(slotClear, "Delete", {}, filled), menu::rule(),
                  menu::row(slotCopyWithModulation, "Copy with modulation", {}, filled) };
        // 0.16.1: "Copy to layer B" (or A): the tab row's Copy menu's row for this card, the same step; not on a master
        // effect, which has no other layer
        if (spot->kind != clip::Spot::Kind::master)
            items.push_back(menu::row(slotCopyAcross, juce::String("Copy to layer ") + (v.layer == 1 ? "A" : "B"), {}, filled));
        items.push_back(menu::rule());
        items.push_back(change);
        items.push_back(swapWith);
        items.push_back(menu::rule());
        items.push_back(menu::row(slotReset, "Reset", {}, filled));
        // Keep this size (v0.35.1 Rack::showSlotMenu, WP29, the pin's heir): a filled effect's card gives way last in its
        // row; ticked while kept (ViewState pinnedCards, kept per computer)
        if (filled && v.kind == mainKnobs::Kind::effect)
        {
            auto keepRow = menu::row(slotKeep, "Keep this size");
            keepRow.ticked = synth.getViewState().pinnedCards.count(keptKey(v)) > 0;
            items.push_back(keepRow);
        }
        return menu;
    }

    juce::String pick(SynthAudioProcessor& synth, const Menu& menu, int chosen)
    {
        const auto& slot = menu.view;
        const auto& at = menu.at;
        const auto where = slot.where().trimEnd();
        juce::String said;
        if (chosen >= slotSwapFirst)
        {
            if (const auto i = static_cast<std::size_t>(chosen - slotSwapFirst); i < menu.partners.size())
                (void) clip::swap(synth, at, menu.partners[i], said);
        }
        else if (chosen >= slotTypeFirst)
        {
            auto& model = synth.getInterfaceModel();
            model.setSlotType(slot.layer, slot.section, slot.slot, chosen - slotTypeFirst); // one undo step
            // what a change of type did beside the type (WP15 E3, E4): "A · Wavetable: your file let go"
            if (const auto& words = model.typeChangeWords(); words.isNotEmpty())
                said = coolsynth::ui::names::placeOf(synth.getValueTreeState(), at.prefix()) + ": " + words;
        }
        else
            switch (chosen)
            {
                case slotCopy:
                case slotCopyWithModulation:
                {
                    const auto text = clip::copy(synth, at, chosen == slotCopyWithModulation);
                    clip::setText(text);
                    said = copiedWords(where, text, chosen == slotCopyWithModulation);
                    break;
                }
                case slotPaste: (void) clip::paste(synth, clip::text(), at, said); break;
                case slotCopyAcross:
                {
                    // 0.16.1: as the Copy menu's card row (Editor::showCopyMenu): one undo step; Undo offered where a
                    // card was replaced
                    auto* there = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(clip::acrossOf(at).prefix() + ".type"));
                    const bool replaced = there != nullptr && there->getIndex() != 0;
                    if (clip::copyAcross(synth, at, said) && replaced)
                        said = undoNotice::of(said);
                    break;
                }
                case slotReset: clip::reset(synth, at); said = "Reset " + where; break;
                case slotKeep:
                {
                    // the old rack's toggleKeep: kept, it gives way only when no other card can; let go, the row's rule again
                    auto& view = synth.getViewState();
                    const auto key = keptKey(slot);
                    const bool now = view.pinnedCards.erase(key) == 0;
                    if (now)
                        view.pinnedCards.insert(key);
                    synth.rememberViewState();
                    said = where + (now ? ": keeps its size" : ": sized by its row again");
                    break;
                }
                case slotCut: cut(synth, at, where, said); break;
                case slotDuplicate: (void) duplicate(synth, at, said); break;
                case slotClear: remove(synth, at, where, said); break;
                default: return {};
            }
        return said;
    }

    void cut(SynthAudioProcessor& synth, const clip::Spot& at, const juce::String& where, juce::String& said)
    {
        clip::setText(clip::copy(synth, at, false));
        remove(synth, at, where, said);
        said = "Cut " + where + said.fromFirstOccurrenceOf(where, false, false);
    }

    void remove(SynthAudioProcessor& synth, const clip::Spot& at, const juce::String& where, juce::String& said)
    {
        const auto also = clip::clear(synth, at); // the routings that went with it (WP15 E3)
        said = undoNotice::of("Deleted " + where + (also.isNotEmpty() ? ": " + also : juce::String())); // as the x's
    }

    bool duplicate(SynthAudioProcessor& synth, const clip::Spot& at, juce::String& said)
    {
        const auto to = clip::duplicateSlot(synth, at);
        if (! to.has_value())
        {
            said = "Duplicate: no empty slot of its kind";
            return false;
        }
        return clip::duplicate(synth, at, *to, said);
    }

    juce::String rowKey(const Menu& menu, int id)
    {
        if (id >= slotSwapFirst)
        {
            const auto i = static_cast<std::size_t>(id - slotSwapFirst);
            return i < menu.partners.size() ? "swap:" + menu.partners[i].prefix() : juce::String();
        }
        if (id >= slotTypeFirst)
            return "type:" + juce::String(id - slotTypeFirst);
        for (const auto& [row, key] : slotRowKeys())
            if (row == id)
                return key;
        return {};
    }

    int rowId(const Menu& menu, const juce::String& key)
    {
        if (key.startsWith("swap:"))
        {
            for (std::size_t i = 0; i < menu.partners.size(); ++i)
                if (menu.partners[i].prefix() == key.fromFirstOccurrenceOf(":", false, false))
                    return slotSwapFirst + static_cast<int>(i);
            return 0;
        }
        if (key.startsWith("type:"))
            return slotTypeFirst + key.fromFirstOccurrenceOf(":", false, false).getIntValue();
        for (const auto& [row, word] : slotRowKeys())
            if (word == key)
                return row;
        return 0;
    }
}
