#include "interface/SampleTab.h"

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::ui::sampleTab
{
    namespace s = coolsynth::samples;

    int layerOf(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        return forCard.has_value() ? forCard->layer : synth.getInterfaceModel().loadTarget() == 1 ? 1 : 0;
    }

    std::optional<s::Target> target(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        return forCard.has_value() ? s::targetOfCard(synth, *forCard) : s::targetFor(synth, layerOf(synth, forCard));
    }

    s::Card listedCard(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        if (const auto t = target(synth, forCard))
            return t->card;
        return s::Card::sample;
    }

    std::vector<s::Choice> rowsOf(s::Card card, const juce::String& source)
    {
        if (source == s::sources[1])
            return s::userFiles(card);
        if (source == s::sources[2])
            return s::recentFor(card);
        std::vector<s::Choice> choices;
        for (auto& c : s::choicesFor(card))
            if (c.source == s::sources[0])
                choices.push_back(std::move(c));
        return choices;
    }

    bool passes(const s::Choice& c, const juce::String& family, const juce::String& search)
    {
        if (family.isNotEmpty() && c.family != family)
            return false;
        return search.isEmpty() || c.title().containsIgnoreCase(search);
    }

    juce::String forTitle(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        const auto& state = synth.getValueTreeState();
        const int layer = layerOf(synth, forCard);
        if (forCard.has_value())
            return "For " + names::placeOf(state, names::prefixOf(forCard->layer, "G" + juce::String(forCard->slot)));
        const auto t = target(synth, forCard);
        if (! t.has_value())
            return "No Sample slot free in " + juce::String(layer == 1 ? "B" : "A");
        // the slot by its name, "For A · Sample", "For A · Source 3 (empty)" (0.11.0, WP34 bundle 3)
        return "For " + names::placeOf(state, names::prefixOf(layer, "G" + juce::String(t->slot.slot)))
               + (t->becomesSample ? juce::String(" (empty)") : juce::String());
    }

    juce::String clickWords(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        const auto t = target(synth, forCard);
        const int layer = layerOf(synth, forCard);
        if (! t.has_value())
            return "Layer " + juce::String(layer == 1 ? "B" : "A") + " has no Sample or Grain card and no empty slot: a click changes nothing";
        // the slot by its name, "into A · Source 3, made a Sample" (0.11.0, WP34 bundle 3)
        return "A click puts the sample into " + names::placeOf(synth.getValueTreeState(), names::prefixOf(layer, "G" + juce::String(t->slot.slot)))
               + (t->becomesSample ? ", made a Sample" : juce::String()) + ": an edit of the sound, Revert takes it out";
    }

    int clearLayerOf(SynthAudioProcessor& synth, bool onSamples)
    {
        auto& model = synth.getInterfaceModel();
        if (model.loadTarget() >= 0)
            return model.loadTarget();
        return onSamples ? 0 : model.clearTarget();
    }
}
