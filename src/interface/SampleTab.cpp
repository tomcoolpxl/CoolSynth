#include "interface/SampleTab.h"

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/UserLibrary.h"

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

    /** The slot the list fills, a file of the player's in it that is not there (K15): its full path, else empty. */
    juce::String missingFileOf(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        if (forCard.has_value())
            return synth.missingUserFile(forCard->layer, forCard->slot);
        const auto t = target(synth, forCard);
        return t.has_value() && ! t->becomesSample ? synth.missingUserFile(layerOf(synth, forCard), t->slot.slot) : juce::String();
    }

    juce::String forTitle(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        const auto& state = synth.getValueTreeState();
        const int layer = layerOf(synth, forCard);
        // its file missing says so after the slot (K15, 0.43.0): "For A · Sample · kick-07 missing"
        const auto missing = missingFileOf(synth, forCard);
        const auto gone = missing.isEmpty() ? juce::String() : juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + juce::File(missing).getFileNameWithoutExtension() + " missing";
        if (forCard.has_value())
            return "For " + names::placeOf(state, names::prefixOf(forCard->layer, "G" + juce::String(forCard->slot))) + gone;
        const auto t = target(synth, forCard);
        if (! t.has_value())
            return "No Sample slot free in " + juce::String(layer == 1 ? "B" : "A");
        // the slot by its name, "For A · Sample", "For A · Source 3 (empty)" (0.11.0, WP34 bundle 3)
        return "For " + names::placeOf(state, names::prefixOf(layer, "G" + juce::String(t->slot.slot)))
               + (t->becomesSample ? juce::String(" (empty)") : juce::String()) + gone;
    }

    juce::String clickWords(SynthAudioProcessor& synth, std::optional<s::SlotRef> forCard)
    {
        const auto t = target(synth, forCard);
        const int layer = layerOf(synth, forCard);
        if (! t.has_value())
            return "Layer " + juce::String(layer == 1 ? "B" : "A") + " has no Sample or Grain card and no empty slot: a click changes nothing";
        // the file it names and cannot find first (K15): "Missing file: C:\...\kick-07.wav, silent · A click ..."
        const auto missing = missingFileOf(synth, forCard);
        const auto gone = missing.isEmpty() ? juce::String() : "Missing file: " + missing + ", silent" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // the slot by its name, "into A · Source 3, made a Sample" (0.11.0, WP34 bundle 3)
        return gone + "A click puts the sample into " + names::placeOf(synth.getValueTreeState(), names::prefixOf(layer, "G" + juce::String(t->slot.slot)))
               + (t->becomesSample ? ", made a Sample" : juce::String()) + ": an edit of the sound, Revert takes it out";
    }

    int clearLayerOf(SynthAudioProcessor& synth, bool onSamples)
    {
        auto& model = synth.getInterfaceModel();
        if (model.loadTarget() >= 0)
            return model.loadTarget();
        return onSamples ? 0 : model.clearTarget();
    }

    namespace
    {
        constexpr int loadA = 1, loadB = 2, showRow = 3;

        /** Where Load into layer `layer` puts a sample listed for `listed`: the layer's own target, of that card. */
        std::optional<s::Target> loadTargetOf(SynthAudioProcessor& synth, int layer, s::Card listed)
        {
            auto t = s::targetFor(synth, layer);
            if (t.has_value() && t->card != listed)
                return std::nullopt;
            return t;
        }

        juce::File fileOf(const s::Choice& choice)
        {
            using coolsynth::synth::v3::UserLibrary;
            const auto file = UserLibrary::instance().fileFor(choice.file);
            return file.exists() ? file : UserLibrary::instance().folder().getChildFile(choice.file);
        }
    }

    menu::Spec rowMenu(SynthAudioProcessor& synth, const s::Choice& choice, s::Card listed)
    {
        const auto item = [](const juce::String& text, int id, bool enabled, const juce::String& right = {})
        {
            menu::Item i;
            i.text = text;
            i.id = id;
            i.enabled = enabled;
            i.right = right;
            return i;
        };
        menu::Item rule;
        rule.kind = menu::Item::Kind::separator;
        menu::Spec spec;
        spec.head = choice.title();
        menu::Column column;
        for (const int layer : { 0, 1 })
        {
            // the slot it fills at the right, else why none: the layer has no slot for it, or its slot is the other card
            const auto t = loadTargetOf(synth, layer, listed);
            const auto own = s::targetFor(synth, layer);
            const juce::String why = ! own.has_value() ? juce::String("no slot free")
                                   : own->slot.code() + (own->card == s::Card::grain ? " is a Grain" : " is a Sample");
            column.items.push_back(item(juce::String("Load into layer ") + (layer == 1 ? "B" : "A"), layer == 1 ? loadB : loadA, t.has_value(),
                                        t.has_value() ? t->slot.code() : why));
        }
        column.items.push_back(rule);
        const bool shown = choice.isUserFile() && fileOf(choice).exists();
        column.items.push_back(item("Show in folder", showRow, shown,
                                    shown ? juce::String() : choice.isUserFile() ? juce::String("file missing") : juce::String("built in")));
        spec.columns.push_back(std::move(column));
        return spec;
    }

    bool doRowPick(SynthAudioProcessor& synth, const s::Choice& choice, s::Card listed, int menuId)
    {
        if (menuId == loadA || menuId == loadB)
        {
            const auto t = loadTargetOf(synth, menuId == loadB ? 1 : 0, listed);
            return t.has_value() && s::apply(synth, *t, choice);
        }
        if (menuId == showRow)
        {
            if (const auto file = fileOf(choice); file.exists())
            {
                file.revealToUser();
                return true;
            }
        }
        return false;
    }

    juce::String rowKey(int menuId)
    {
        return menuId == loadA ? "loadA" : menuId == loadB ? "loadB" : menuId == showRow ? "show" : juce::String();
    }

    int rowId(const juce::String& key)
    {
        return key == "loadA" ? loadA : key == "loadB" ? loadB : key == "show" ? showRow : 0;
    }
}
