#pragma once

#include <functional>

#include <juce_core/juce_core.h>

/*
    The source types that left CoolSynth in 0.21.0 (D590, D593): what a sound or project saved by an older version
    plays now. Type numbers are fixed for good (Voice.h), so a saved slot still names 11 to 15:

    - a TB-303 slot plays on a VA saw (a pulse when its Waveform was past half way) at the same pitch;
    - a Kick slot plays on a VA sine;
    - a slot on one of the 808 kit sources (808 Drums, 808 Metal, 808 Snare & Clap) is Off, and silent.

    Where the layer's settings allow it without overwriting anything the player set, the load also brings over what
    made the sound play as it did, the way the factory sounds that replaced Acid and Succession 808 do:

    - the TB-303, the layer's only source, with P1 Off, Env 2 unused, Accent and Slide at 0: the Diode on P1 with the
      TB-303's cutoff and resonance, EG int from its Env Mod, Env 2 falling over its Decay, Accent and Slide from its
      own; the Matrix rows on its Cutoff and Resonance follow them to the Diode;
    - the Kick, with Env 2 unused: its pitch drop through EG int's Target Pitch when it is the layer's only source
      (0.31.0: Pitch 2, which reached slot 2 alone, is gone), over its Punch Time; and while Env 1 holds at full sustain, Env 1 falls over the Kick's Decay.

    Every other Matrix row on such a slot's own settings is bypassed: its numbers named the old source's settings.
    The state is changed in memory only: loading never writes the file.
*/
namespace coolsynth::plugin
{
    struct RetiredSourcesFound
    {
        bool tb303 = false;
        bool tb303Pulse = false; // one played on a pulse
        bool kick = false;
        bool kit = false;
        [[nodiscard]] bool any() const noexcept { return tb303 || kick || kit; }
    };

    /** A saved state's stored value by parameter ID (as the APVTS keeps it: units, a choice's index), and a writer. */
    using StateValueOf = std::function<float(const juce::String& id)>;
    using SetStateValue = std::function<void(const juce::String& id, float value)>;

    /** Converts every slot of a retired type in both layers, as above; what it found. */
    RetiredSourcesFound convertRetiredSources(const StateValueOf& valueOf, const SetStateValue& set);

    /** The notice line for a sound of that name (empty: "This sound"), or empty when nothing was found. */
    [[nodiscard]] juce::String retiredSourcesNotice(const RetiredSourcesFound& found, const juce::String& soundName);
}
