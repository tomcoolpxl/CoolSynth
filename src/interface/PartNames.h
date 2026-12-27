#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/*  A part's shown name (0.11.0, WP34 bundle 3, q9 and q10): the one rule every word on the panel follows,
    "<layer> · <name as the card shows it> · <setting>".

    The name is the type as shown, numbered ("VA 2") only where its group holds two or more of that type, in slot
    order. The groups: a layer's sources, a layer's filters and shapers, a layer's effects, the master's effects. An
    empty slot is "Source 2", "Filter 1", "Effect 3". The effect Drive is shown as "Distortion", the shaper Drive as
    "Saturator"; the stored type stays "Drive". A Grain effect in a layer that also holds a Grain source is "Grain FX"
    in words (inWords); its card and its chip keep "Grain".

    Slots by their parameters' common start: "pA.g2", "pB.p1", "pA.i3", "f2" (a master effect). Since 0.30.0 the
    controller's remote control pages (InterfaceModel::cardWhere) and the MiniLab's screen use these words too; the DAW
    names a slot by its place, "A Filter 2" (hostPlaceOf). */
namespace coolsynth::ui::names
{
    /** The shown word of a stored type: section 0 a source, 1 a filter or shaper, 3 an effect (a layer's or the
        master's). "Drive" is "Saturator" as a shaper, "Distortion" as an effect; every other type is itself. */
    [[nodiscard]] juce::String shownType(int section, const juce::String& storedType);
    /** The stored type of a word a person or the MCP gave: "Saturator" and "Distortion" are "Drive"; else the word. */
    [[nodiscard]] juce::String storedType(const juce::String& word);
    /** The crowded chain's short word: "Sat", "Dist", else the approved list's short name (the old panel's
        PlayStrip passed it in; nothing calls this since the panel went); empty `shortName`: the shown word. */
    [[nodiscard]] juce::String shortOf(int section, const juce::String& storedType, const juce::String& shortName = {});

    /** A slot's section by its prefix: 0 a source ("pA.g2"), 1 a filter or shaper ("pA.p1"), 3 an effect ("pA.i3",
        "f2"); -1 for anything else. */
    [[nodiscard]] int sectionOf(const juce::String& slotPrefix);
    /** A slot's prefix from its layer and its code: (0, "G2") "pA.g2", (1, "P1") "pB.p1", (any, "F2") "f2"; empty
        for any other code. */
    [[nodiscard]] juce::String prefixOf(int layer, const juce::String& code);
    /** The slot a parameter belongs to: "pA.g2.p3" "pA.g2", "f2.mix" "f2"; empty when it is none of a slot's. */
    [[nodiscard]] juce::String slotOfParameter(const juce::String& parameterId);

    /** A slot's name: "VA", "VA 2", "Saturator", "Source 2" (empty), "Grain FX" (inWords). */
    [[nodiscard]] juce::String nameOf(const juce::AudioProcessorValueTreeState&, const juce::String& slotPrefix, bool inWords = true);
    /** Its owner's word: "A", "B", "Master". */
    [[nodiscard]] juce::String ownerOf(const juce::String& slotPrefix);
    /** A slot's place: "A · VA 2", "Master · Reverb 2", "B · Filter 1". */
    [[nodiscard]] juce::String placeOf(const juce::AudioProcessorValueTreeState&, const juce::String& slotPrefix, bool inWords = true);
}
