#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "BankFile.h"

namespace coolsynth::presets
{
    using FactoryPreset = BankPreset;

    /** The embedded bank; never empty. 0.9.0's sounds first, in 0.9.0's order (file-name order then), then the sounds
        added up to 0.24.0 in a fixed list of their own (0.25.0), and a sound added since after them, so a host's program
        number and an index kept anywhere name the same sound (K17). */
    int getFactoryPresetCount() noexcept;
    /** The sounds a player can choose: the count less the places kept for sounds that left (D590). */
    int getFactorySoundCount() noexcept;
    const FactoryPreset& getFactoryPreset(int index) noexcept;
    /** 0.9.0's list as "Room/Name", in its order (ProgramOrder090.inc): every one stays in the bank, or keeps its place as
        a stand-in that loads nothing (`retired`, D590). */
    juce::StringArray programOrder090();
    /** The bank's indices in the order the panel lists the sounds (D469): the Atelier's first, then the Workshop's and
        the other rooms' as the bank has them. Only the order shown: an index stays the host's program number (K17). */
    const std::vector<int>& factoryShownOrder();
    /** The order shown from each sound's room (0.9.6, TODO 62): the Atelier's first, then each room where its first
        sound comes, every sound of a room together in the bank's order, so a sound added later to a room is listed
        inside it, never as a second copy of the room at the end. */
    std::vector<int> roomsTogether(const juce::StringArray& roomOfEach);

    /** Problems found while reading the embedded bank files; empty when the bank is clean. */
    const juce::StringArray& getFactoryBankErrors() noexcept;

    /**
        Returns every parameter to its default, then applies the preset's entries in order. Naming
        a slot type also loads that type's defaults into the slot's generic parameters. Returns the
        entries it could not apply (unknown parameter, value it could not read, out of range).
    */
    juce::StringArray applyFactoryPreset(juce::AudioProcessorValueTreeState& apvts, const FactoryPreset& preset);
}
