#pragma once

#include <juce_core/juce_core.h>

/*
    The combine modes a source type uses with the slot before it (WP34 "The combine block"), as the engine's generators
    play them (external/coolsynth-engine, src/synth/v3/*Generator.h): VA and Chip take Sync and FM, FM2, FM4 and
    Wavetable take FM, Grain takes Live, and every type takes Ring and AM. Never Off, in the parameter's order, which is
    the order the block's word steps through them. The panel's block and the idle rules share it. Any thread.
*/
namespace coolsynth::ui::combine
{
    /** The parameter's choices, pX.gN.combine: Off, Sync, Ring, FM, AM, Live. */
    inline const juce::StringArray& modeNames()
    {
        static const juce::StringArray names { "Off", "Sync", "Ring", "FM", "AM", "Live" };
        return names;
    }

    /** The modes `type` ("VA", "Noise") uses, never Off. */
    inline juce::StringArray modesOf(const juce::String& type)
    {
        if (type == "VA" || type == "Chip")
            return { "Sync", "Ring", "FM", "AM" };
        if (type == "FM2" || type == "FM4" || type == "Wavetable")
            return { "Ring", "FM", "AM" };
        if (type == "Grain")
            return { "Ring", "AM", "Live" };
        return { "Ring", "AM" };
    }

    /** The mode a click on the word goes to from `mode`: the next the type uses, round to the first; from Off or a
        mode the type does not use, the first. */
    inline juce::String nextOf(const juce::String& type, const juce::String& mode)
    {
        const auto modes = modesOf(type);
        const int at = modes.indexOf(mode);
        return modes[at < 0 ? 0 : (at + 1) % modes.size()];
    }

    /** The mode before `mode` among the type's, round to the last; from Off or a mode it does not use, the last. */
    inline juce::String previousOf(const juce::String& type, const juce::String& mode)
    {
        const auto modes = modesOf(type);
        const int at = modes.indexOf(mode);
        return modes[at < 0 ? modes.size() - 1 : (at + modes.size() - 1) % modes.size()];
    }
}
