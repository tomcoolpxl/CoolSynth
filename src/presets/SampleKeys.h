#pragma once

#include <optional>

#include <juce_core/juce_core.h>

#include "synth/v3/SampleGenerator.h"

/*
    The Sample setting's choice kept by name (WP15 bundle 7). A Sample slot's first setting chooses from a list that can
    grow: the five made samples, then the catalogue's instruments (SampleGenerator::sourceNames). Its value is a fraction of
    that list, so an instrument added would move every saved choice. A saved sound and a project keep the name beside the
    fraction, in the parameter state's SAMPLES child ("pA_g1" = "Kalimba"); a load finds the name in the list it has.

    A fraction saved without a name (0.9.0 and the versions after it, until 22 for a sound and 23 for a project) was saved
    against 0.9.0's list, frozen here: it is read there, and its name found in the list of now. Message thread.
*/
namespace coolsynth::presets::sampleKeys
{
    inline constexpr char tag[] = "SAMPLES";

    /** The list as 0.9.0 had it: never change it. 45 names, the fraction's step 1/44. */
    inline const juce::StringArray& listOf090()
    {
        static const juce::StringArray list {
            "Glass", "Choir", "Strings", "Air", "Harp",
            "Steinway Grand", "Yamaha Upright", "Old Upright", "Flemish Harpsichord", "Italian Harpsichord", "FM Keys",
            "Violins", "Violas", "Cellos", "Double Bass", "Solo Violin", "Folk Harp", "Dan Tranh", "Kalimba", "Horn", "Trumpet",
            "Tuba", "Trombone", "Old Trombone", "Flute", "Clarinet", "Bassoon", "Saxello", "Tenor Sax", "Recorders", "Ocarina",
            "Harmonica", "Didgeridoo", "Pipe Organ", "Renaissance Organ", "Marimba", "Vibraphone", "Xylophone", "Balafon",
            "Glockenspiel", "Tubular Bells", "Tubular Glock", "Hand Chimes", "Wine Glasses", "Timpani" };
        return list;
    }

    namespace detail
    {
        inline std::optional<juce::StringArray>& listForTesting()
        {
            static std::optional<juce::StringArray> list;
            return list;
        }
    }

    /** The list of this version, the engine's (a test may put another in its place: an instrument added in the middle). */
    inline juce::StringArray listNow()
    {
        if (const auto& testing = detail::listForTesting())
            return *testing;
        return juce::StringArray::fromTokens(juce::String(coolsynth::synth::v3::SampleGenerator::sourceNames()), "|", "");
    }

    /** For tests only: `list` in place of the engine's; none gives it back. */
    inline void useListForTesting(std::optional<juce::StringArray> list) { detail::listForTesting() = std::move(list); }

    /** The place in `list` a fraction of it chooses, as the engine reads it (its nearest step). */
    inline int indexIn(const juce::StringArray& list, float fraction)
    {
        const int last = juce::jmax(0, list.size() - 1);
        return juce::jlimit(0, last, juce::roundToInt(juce::jlimit(0.0f, 1.0f, fraction) * static_cast<float>(last)));
    }

    /** The fraction of `list` that chooses its place `index`. */
    inline float fractionIn(const juce::StringArray& list, int index)
    {
        const int last = list.size() - 1;
        return last <= 0 ? 0.0f : static_cast<float>(juce::jlimit(0, last, index)) / static_cast<float>(last);
    }

    /** The name a fraction chooses in the list of now. */
    inline juce::String nameAt(float fraction)
    {
        const auto list = listNow();
        return list[indexIn(list, fraction)];
    }

    /** The fraction that chooses `name` in the list of now; none when the list has no such name. */
    inline std::optional<float> fractionOf(const juce::String& name)
    {
        const auto list = listNow();
        if (const int at = list.indexOf(name); at >= 0)
            return fractionIn(list, at);
        return std::nullopt;
    }

    /** What a load sets: the saved name's place in the list of now (a name the list lacks: the fraction as saved);
        without a name, the fraction read in 0.9.0's list and that name's place now. */
    inline float fractionFor(float saved, const juce::String& savedName)
    {
        const auto name = savedName.isNotEmpty() ? savedName : listOf090()[indexIn(listOf090(), saved)];
        if (nameAt(saved) == name)
            return saved; // the same instrument: the value as saved, to the last digit
        return fractionOf(name).value_or(saved);
    }

    /** The attribute a slot's name is kept under: "pA_g1". */
    inline juce::String keyOf(bool layerB, int slot) { return juce::String(layerB ? "pB_g" : "pA_g") + juce::String(slot); }
}
