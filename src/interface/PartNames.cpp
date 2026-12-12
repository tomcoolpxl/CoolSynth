#include "interface/PartNames.h"

namespace coolsynth::ui::names
{
    namespace
    {
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        /** "pA.g2": the layer's start "pA." and the slot's "g2"; "f2": none and "f2". */
        void split(const juce::String& prefix, juce::String& layerStart, juce::String& slot)
        {
            if (prefix.startsWith("pA.") || prefix.startsWith("pB."))
            {
                layerStart = prefix.substring(0, 3);
                slot = prefix.substring(3);
            }
            else
            {
                layerStart = {};
                slot = prefix;
            }
        }

        bool slotWord(const juce::String& slot)
        {
            return slot.length() >= 2 && juce::String("gpif").containsChar(slot[0]) && slot.substring(1).containsOnly("0123456789");
        }

        juce::String typeAt(const juce::AudioProcessorValueTreeState& state, const juce::String& prefix)
        {
            if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(prefix + ".type")))
                return t->getIndex() == 0 ? juce::String() : t->getCurrentChoiceName();
            return {};
        }
    }

    juce::String shownType(int section, const juce::String& stored)
    {
        if (stored == "Drive")
            return section == 1 ? juce::String("Saturator") : juce::String("Distortion");
        return stored;
    }

    juce::String storedType(const juce::String& word)
    {
        const auto w = word.trim();
        if (w.equalsIgnoreCase("Saturator") || w.equalsIgnoreCase("Distortion"))
            return "Drive";
        return w;
    }

    juce::String shortOf(int section, const juce::String& stored, const juce::String& shortName)
    {
        if (stored == "Drive")
            return section == 1 ? juce::String("Sat") : juce::String("Dist");
        return shortName.isNotEmpty() ? shortName : shownType(section, stored);
    }

    int sectionOf(const juce::String& prefix)
    {
        juce::String layerStart, slot;
        split(prefix, layerStart, slot);
        if (! slotWord(slot))
            return -1;
        if (layerStart.isEmpty())
            return slot.startsWith("f") ? 3 : -1;
        return slot.startsWith("g") ? 0 : slot.startsWith("p") ? 1 : slot.startsWith("i") ? 3 : -1;
    }

    juce::String prefixOf(int layer, const juce::String& code)
    {
        if (code.length() < 2 || ! code.substring(1).containsOnly("0123456789"))
            return {};
        const auto letter = code.substring(0, 1).toLowerCase();
        if (letter == "f")
            return letter + code.substring(1);
        if (letter == "g" || letter == "p" || letter == "i")
            return juce::String(layer == 1 ? "pB." : "pA.") + letter + code.substring(1);
        return {};
    }

    juce::String slotOfParameter(const juce::String& id)
    {
        juce::String layerStart, rest;
        split(id, layerStart, rest);
        const auto slot = rest.upToFirstOccurrenceOf(".", false, false);
        if (! slotWord(slot) || (layerStart.isEmpty() && ! slot.startsWith("f")) || (layerStart.isNotEmpty() && slot.startsWith("f")))
            return {};
        return layerStart + slot;
    }

    juce::String nameOf(const juce::AudioProcessorValueTreeState& state, const juce::String& prefix, bool inWords)
    {
        juce::String layerStart, slot;
        split(prefix, layerStart, slot);
        const int section = sectionOf(prefix);
        if (section < 0)
            return prefix;
        const auto letter = slot.substring(0, 1);
        const int index = slot.substring(1).getIntValue();
        const auto stored = typeAt(state, prefix);
        if (stored.isEmpty())
            return (section == 0 ? juce::String("Source ") : section == 1 ? juce::String("Filter ") : juce::String("Effect ")) + juce::String(index);

        // numbered in slot order where its group holds two or more of the type
        const int count = letter == "g" || letter == "p" ? 3 : 6;
        int same = 0, before = 0;
        for (int i = 1; i <= count; ++i)
            if (typeAt(state, layerStart + letter + juce::String(i)) == stored)
            {
                ++same;
                if (i < index)
                    ++before;
            }
        auto name = shownType(section, stored);
        // a layer's Grain effect beside a Grain source of the same layer: "Grain FX" in words
        if (inWords && letter == "i" && stored == "Grain")
            for (int g = 1; g <= 3; ++g)
                if (typeAt(state, layerStart + "g" + juce::String(g)) == "Grain")
                {
                    name = "Grain FX";
                    break;
                }
        return same > 1 ? name + " " + juce::String(before + 1) : name;
    }

    juce::String ownerOf(const juce::String& prefix)
    {
        if (prefix.startsWith("pA."))
            return "A";
        if (prefix.startsWith("pB."))
            return "B";
        return "Master";
    }

    juce::String placeOf(const juce::AudioProcessorValueTreeState& state, const juce::String& prefix, bool inWords)
    {
        return ownerOf(prefix) + dot + nameOf(state, prefix, inWords);
    }
}
