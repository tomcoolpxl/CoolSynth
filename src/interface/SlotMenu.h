#pragma once

#include <optional>
#include <vector>

#include "interface/Cards.h"
#include "interface/MenuSpec.h"
#include "interface/SlotClipboard.h"

class SynthAudioProcessor;

/*
    A slot's menu (WP11 bundle 2, D402; 0.33.0 as Bitwig's device menu): Cut, Copy, Paste, Duplicate, Delete first, then
    Copy with modulation, Copy to layer, Change type ›, Swap with ›, Reset; each change one undo step (SlotClipboard.h).
    An idle Paste or Duplicate says why on its right. Its rows and their doing, of the synth alone: the panel's rack
    shows it with its own Keep this size row (panel/Rack.h), the web editor's link serves it (slot.menu, slot.do).
*/
namespace coolsynth::ui::slotMenu
{
    /** The slot menu's and the modulator menu's row ids. */
    enum SlotRow { slotCopy = 1, slotCopyWithModulation, slotPaste, slotReset, slotClear, slotChangeType, slotSwapWith, slotKeep, slotCopyAcross,
                   slotCut, slotDuplicate,
                   slotTypeFirst = 100, slotSwapFirst = 200 };

    /** The menu's rows and what a pick needs: the card, its slot and Swap with's slots, in order. */
    struct Menu
    {
        menu::Spec spec;
        CardView view;
        clip::Spot at;
        std::vector<clip::Spot> partners;
    };
    /** The menu of a card's slot; none for a card with no slot. */
    [[nodiscard]] std::optional<Menu> of(SynthAudioProcessor&, const CardView&);
    /** A row picked by its id: done (one undo step); the notice's words, empty for none (and for Keep this size,
        the rack's own). */
    juce::String pick(SynthAudioProcessor&, const Menu&, int id);
    /** A row's word: "cut", "copy", "paste", "duplicate", "delete", "copyMods", "copyAcross", "type", "swap",
        "reset", "keep"; a Swap with row "swap:" and its slot ("swap:pB.g2"), a Change type row "type:" and its
        choice's index; and back (0 for none). */
    [[nodiscard]] juce::String rowKey(const Menu&, int id);
    [[nodiscard]] int rowId(const Menu&, const juce::String& key);
    /** Cut (copied, then deleted), Delete and Duplicate of a slot: a slot's Delete empties it (its routings go);
        Duplicate puts its copy in the next empty slot of its kind. Each says what it did in `said`. */
    void cut(SynthAudioProcessor&, const clip::Spot&, const juce::String& where, juce::String& said);
    void remove(SynthAudioProcessor&, const clip::Spot&, const juce::String& where, juce::String& said);
    bool duplicate(SynthAudioProcessor&, const clip::Spot&, juce::String& said);
    /** Copy's notice: "Copied A · VA", with modulation "Copied A · VA with 2 modulations" (the copy's routes). */
    [[nodiscard]] juce::String copiedWords(const juce::String& where, const juce::String& text, bool withModulation);
}
