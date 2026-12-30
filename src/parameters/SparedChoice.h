#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/*
    A host choice list with spare entries at its end (1.0, docs/architecture.md "What 1.0 keeps").

    A DAW's lane stores a choice as a fraction of its list, so a list that grows moves every lane drawn on it. The lists
    that will grow (the slots' Type, the routes' Source, Target and Scaled by, LFO Shape, Curve, the divisions, Arp
    Pattern, Chord) carry their spares from 1.0 on: "Reserved 1", "Reserved 2" and so on, in the host's list only. A
    later version turns a spare into a real entry in place, and the list's length never changes again.

    A spare is never offered: no menu, page, picture or MCP list shows one (offeredChoices, isSpareChoice). Set to one
    (a DAW's lane, a hand-written file), the setting plays and shows its safe choice, Off or the list's default: the
    range snaps a spare's place to it, so the processor's value, the screen and the engine all read the safe choice. A
    host reading the list still reads the spare's own name at its place.
*/
namespace coolsynth::parameters
{
    /** `real` and then "Reserved 1" on, to `total` entries. */
    inline juce::StringArray withSpares(const juce::StringArray& real, int total)
    {
        jassert(total >= real.size());
        auto all = real;
        for (int k = 1; all.size() < total; ++k)
            all.add("Reserved " + juce::String(k));
        return all;
    }

    class SparedChoice : public juce::AudioParameterChoice
    {
    public:
        /** `real`: the entries offered; `total`: the host's list's length; a spare plays as `safeIndex`. */
        SparedChoice(const juce::ParameterID& id, const juce::String& name, const juce::StringArray& real, int total, int defaultIndex,
                     int safeIndex)
            : juce::AudioParameterChoice(id, name, withSpares(real, total), defaultIndex)
            , offeredCount(real.size())
            , safeChoice(safeIndex)
            , sparedRange(makeRange(choices.size(), real.size(), safeIndex))
        {
            jassert(juce::isPositiveAndBelow(safeIndex, real.size()) && juce::isPositiveAndBelow(defaultIndex, real.size()));
        }

        /** The entries offered, the spares after them. */
        [[nodiscard]] int offered() const noexcept { return offeredCount; }
        [[nodiscard]] int safe() const noexcept { return safeChoice; }
        [[nodiscard]] bool isSpare(int index) const noexcept { return index >= offeredCount && index < choices.size(); }

        const juce::NormalisableRange<float>& getNormalisableRange() const override { return sparedRange; }

        /** The entry at the fraction's own place, a spare's name included: a host's list reads every entry. */
        juce::String getText(float normalisedValue, int maximumStringLength) const override
        {
            return choices[placeOf(normalisedValue)].substring(0, maximumStringLength);
        }
        /** getText turned the other way: an entry's name, a spare's included, is its own place (JUCE's own goes through
            the range, which snaps a spare to the safe choice, so "Reserved 1" typed back read "Off": clap-validator's
            param-conversions and tests/ParameterRoundTripTests.cpp). */
        float getValueForText(const juce::String& text) const override
        {
            const int index = choices.indexOf(text);
            return index < 0 ? convertTo0to1(0.0f) : fractionOfPlace(index); // an unknown name: the first entry, as JUCE's own
        }

    protected:
        /** The fraction of the list's place `index`, a spare's included (convertTo0to1 would snap it to the safe choice). */
        [[nodiscard]] float fractionOfPlace(int index) const noexcept
        {
            return choices.size() > 1 ? static_cast<float>(juce::jlimit(0, choices.size() - 1, index)) / static_cast<float>(choices.size() - 1)
                                      : 0.0f;
        }
        /** The list's place a fraction stands for, a spare's place included (the value itself snaps to the safe choice). */
        [[nodiscard]] int placeOf(float normalisedValue) const noexcept
        {
            return juce::roundToInt(juce::jlimit(0.0f, 1.0f, normalisedValue) * static_cast<float>(choices.size() - 1));
        }

    private:
        static juce::NormalisableRange<float> makeRange(int total, int offered, int safe)
        {
            juce::NormalisableRange<float> r { 0.0f, static_cast<float>(total - 1),
                                               [](float, float end, float v) { return juce::jlimit(0.0f, end, v * end); },
                                               [](float, float end, float v) { return juce::jlimit(0.0f, 1.0f, v / end); },
                                               [offered, safe](float start, float end, float v)
                                               {
                                                   const int index = juce::roundToInt(juce::jlimit(start, end, v));
                                                   return static_cast<float>(index >= offered ? safe : index);
                                               } };
            r.interval = 1.0f;
            return r;
        }

        int offeredCount, safeChoice;
        juce::NormalisableRange<float> sparedRange;
    };

    /** How many entries a choice offers: a spared list's without its spares, any other's all; 0 for no choice. */
    [[nodiscard]] inline int offeredChoices(const juce::RangedAudioParameter& parameter)
    {
        if (const auto* spared = dynamic_cast<const SparedChoice*>(&parameter))
            return spared->offered();
        if (const auto* choice = dynamic_cast<const juce::AudioParameterChoice*>(&parameter))
            return choice->choices.size();
        return 0;
    }

    /** A control's travel for a setting's fraction: a spared choice's offered entries over the whole travel (a knob's
        top is its last real entry, never the spares); any other setting's fraction as it is. */
    [[nodiscard]] inline float travelOf(const juce::RangedAudioParameter& parameter, float normalised)
    {
        const auto* spared = dynamic_cast<const SparedChoice*>(&parameter);
        if (spared == nullptr)
            return normalised;
        const int total = spared->choices.size(), offered = spared->offered();
        const int index = juce::jlimit(0, offered - 1, juce::roundToInt(juce::jlimit(0.0f, 1.0f, normalised) * static_cast<float>(total - 1)));
        return offered > 1 ? static_cast<float>(index) / static_cast<float>(offered - 1) : 0.0f;
    }

    /** The setting's fraction for a control's travel, as travelOf turned the other way. */
    [[nodiscard]] inline float fractionOfTravel(const juce::RangedAudioParameter& parameter, float travel)
    {
        const auto* spared = dynamic_cast<const SparedChoice*>(&parameter);
        if (spared == nullptr)
            return travel;
        const int total = spared->choices.size(), offered = spared->offered();
        const int index = juce::roundToInt(juce::jlimit(0.0f, 1.0f, travel) * static_cast<float>(offered - 1));
        return static_cast<float>(index) / static_cast<float>(total - 1);
    }

    /** Whether the choice's entry at `index` is a spare, never offered. */
    [[nodiscard]] inline bool isSpareChoice(const juce::RangedAudioParameter& parameter, int index)
    {
        const auto* spared = dynamic_cast<const SparedChoice*>(&parameter);
        return spared != nullptr && spared->isSpare(index);
    }
}
