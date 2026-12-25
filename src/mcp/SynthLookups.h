#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class SynthAudioProcessor;

/*
    The MCP server's lookups of the sound's settings, shared with the web UI trial's link (src/webtrial/LinkBridge): a
    setting by id, its value as the screen shows it, a set as one undo step, whether a setting is in use by its slot's
    type now, and a slot's change of type as the panel's type list makes it. CoolSynthTools.cpp's tools call these, so
    the MCP and the link read and write the sound the same way.
*/
namespace coolsynth::mcp
{
    /** The setting by its id ("pA.g1.p2", "volumeMaster"), or null. */
    [[nodiscard]] juce::RangedAudioParameter* parameter(SynthAudioProcessor&, const juce::String& id);
    /** Its value as the screen shows it ("21 %", "Mono"), empty for no such setting. */
    [[nodiscard]] juce::String valueOf(SynthAudioProcessor&, const juce::String& id);
    /** A set as one change: begin, set, end (one undo step, a host's one gesture). */
    void setAsOneChange(juce::RangedAudioParameter&, float normalised);

    /** A generator's fixed setting the screen shows only for one type: "end" a Sample's alone (0.28.0); empty for one
        every type shows. */
    [[nodiscard]] juce::String onlyForType(const juce::String& fixedSuffix);
    /** Whether the setting does something with its slot's type now: a slot's generic value its type uses ("Unused 7"
        does not), a fixed setting of its type (End only on a Sample), anything else that exists. False for no such id. */
    [[nodiscard]] bool settingInUse(SynthAudioProcessor&, const juce::String& id);

    /** A slot's change of type, as set_slot_type and the panel's type list make it. */
    struct SlotTypeChange
    {
        bool ok = false;      // false: no such slot or type
        bool changed = false; // false with ok: it already was that type
        juce::String words;   // the MCP's answer, "pA.g1 is now Sample, at its defaults."
    };
    /** `slot` "pA.g1", "f2"; `type` as the screen shows it or as stored ("Saturator", "Drive"). One undo step. */
    SlotTypeChange setSlotType(SynthAudioProcessor&, const juce::String& slot, const juce::String& type);
}
