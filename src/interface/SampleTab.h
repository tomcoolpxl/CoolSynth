#pragma once

#include <map>
#include <optional>
#include <vector>

#include "interface/MenuSpec.h"
#include "plugin/SampleChoices.h"

class SynthAudioProcessor;

/*
    The sound browser's Samples tab (WP10 chunk 11; D390, D442; WP14), the same for every editor: the slot a click fills,
    what the tab lists, its For words and its line, and the layer Clear layer clears. The
    link serves it to the page (the topic browser on its Samples tab). `forCard` is the card the browser was opened from,
    none when it was opened from the sound's name. Message thread.
*/
namespace coolsynth::ui::sampleTab
{
    /** A sample's id on the tab from its key (samples::Choice::key): the same for as long as its keeper lives, whatever
        the list's order; past any sound's (InterfaceModel's mySoundBase is 1000000). */
    class Ids final
    {
    public:
        static constexpr int base = 1 << 28;
        [[nodiscard]] static bool isSample(int id) noexcept { return id >= base; }
        int of(const juce::String& key)
        {
            const auto found = ids.find(key);
            if (found != ids.end())
                return found->second;
            const int id = base + static_cast<int>(ids.size());
            ids.emplace(key, id);
            return id;
        }

    private:
        std::map<juce::String, int> ids;
    };

    /** The layer the tab follows: the card's, else Load into's layer, A for the whole sound. */
    [[nodiscard]] int layerOf(SynthAudioProcessor&, std::optional<samples::SlotRef> forCard);
    /** Where a click on a sample goes: the card's slot from a card, else the layer's first Sample or Grain card, else its
        first empty slot (D442); none, and the click changes nothing. */
    [[nodiscard]] std::optional<samples::Target> target(SynthAudioProcessor&, std::optional<samples::SlotRef> forCard);
    /** The card whose samples the tab lists: the card's, or the one a click would fill, else a Sample card's. */
    [[nodiscard]] samples::Card listedCard(SynthAudioProcessor&, std::optional<samples::SlotRef> forCard);
    /** The rows of Source's choice (samples::sources: Instruments, Your files, Recent) for the card. */
    [[nodiscard]] std::vector<samples::Choice> rowsOf(samples::Card, const juce::String& source);
    /** A row passes Family's choice (none: every family) and the search. */
    [[nodiscard]] bool passes(const samples::Choice&, const juce::String& family, const juce::String& search);
    /** The For label: "For A · Sample", "For A · Source 3 (empty)", "No Sample slot free in A"; from a card "For A · G1 Sample". */
    [[nodiscard]] juce::String forTitle(SynthAudioProcessor&, std::optional<samples::SlotRef> forCard);
    /** What a click does, on the For label's hint and the hint line (WP14). */
    [[nodiscard]] juce::String clickWords(SynthAudioProcessor&, std::optional<samples::SlotRef> forCard);
    /** The layer Clear layer clears: Load into's, or on Whole B while it has a sound, else A (WP14); on Samples, where A
        stands for Whole, the lit layer. */
    [[nodiscard]] int clearLayerOf(SynthAudioProcessor&, bool onSamples);
    /** Add files is offered: on Your files. */
    [[nodiscard]] inline bool addFilesOffered(const juce::String& source) { return source == samples::sources[1]; }

    /** A sample row's right-click menu, after the sound row's (catalog::rowMenu): Load into layer A and B (into the slot
        the For words would name for that layer, its code on the right; dim where the layer has none, or one of another
        card than `listed`, the card whose samples the tab lists), then Show in folder for your own file or kit. A dim
        row's right-hand words say why ("no slot free", "A G1 is a Grain", "built in", "file missing"). */
    [[nodiscard]] coolsynth::ui::menu::Spec rowMenu(SynthAudioProcessor&, const samples::Choice&, samples::Card listed);
    /** The row picked, one undo step for a load; false when it changed nothing. */
    bool doRowPick(SynthAudioProcessor&, const samples::Choice&, samples::Card listed, int menuId);
    /** A row of rowMenu by its key on the page ("loadA", "loadB", "show") and back; empty and 0 for none. */
    [[nodiscard]] juce::String rowKey(int menuId);
    [[nodiscard]] int rowId(const juce::String& key);
}
