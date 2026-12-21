#pragma once

#include <cmath>
#include <functional>
#include <limits>

#include <juce_core/juce_core.h>

#include "synth/v3/Voice.h"

/*
    EG int towards pitch since CoolSynth 0.23.0: the engine bends the amount through a square law
    (coolsynth::synth::v3::egIntPitchCurve) when EG int's Target is Pitch, Pitch 2 or Cutoff + Pitch 2. A sound or
    project saved before it, whose Target is Pitch or Pitch 2, gets the amount whose square is the old one, so it plays
    exactly as it did: the value found is the float whose curve, after the parameter's own round trip, is the old value
    to the bit (or, where no float is, the nearest). Only an older state is converted, one that names none of 0.23.0's
    settings; the state is changed in memory, the file stays as it was. Cutoff keeps its straight line, so a layer on
    Cutoff keeps its value.
*/
namespace coolsynth::presets
{
    /** The amount to store for `oldValue`: `asPlayed` is the parameter's round trip (units to its normalised value
        and back), what the engine reads for a stored value. */
    [[nodiscard]] inline float egIntForCurve(float oldValue, const std::function<float(float)>& asPlayed)
    {
        namespace sv3 = coolsynth::synth::v3;
        const float wanted = asPlayed(oldValue);
        if (wanted == 0.0f)
            return 0.0f;
        const float start = std::copysign(std::sqrt(std::abs(wanted)), wanted);
        float best = start;
        float bestError = std::numeric_limits<float>::max();
        const auto tryValue = [&](float x)
        {
            const float error = std::abs(sv3::egIntPitchCurve(asPlayed(x)) - wanted);
            if (error < bestError)
            {
                bestError = error;
                best = x;
            }
            return error == 0.0f;
        };
        if (tryValue(start))
            return start;
        float down = start, up = start;
        for (int step = 0; step < 4096; ++step)
        {
            down = std::nextafter(down, -2.0f);
            up = std::nextafter(up, 2.0f);
            if (tryValue(down))
                return down;
            if (tryValue(up))
                return up;
        }
        return best;
    }

    /** A saved state's value by parameter ID (units, a choice's index) and a writer, as RetiredSources.h has them. */
    using EgIntValueOf = std::function<float(const juce::String& id)>;
    using EgIntSetValue = std::function<void(const juce::String& id, float value)>;

    /** Both layers of an older state: a layer whose Target is Pitch or Pitch 2 gets its EG int converted. How many
        layers it converted, and through `exact`, whether every one came out to the bit. */
    inline int convertEgIntForCurve(const EgIntValueOf& valueOf, const EgIntSetValue& set,
                                    const std::function<float(float)>& asPlayed, bool* exact = nullptr)
    {
        namespace sv3 = coolsynth::synth::v3;
        int converted = 0;
        if (exact != nullptr)
            *exact = true;
        for (const juce::String prefix : { "pA", "pB" })
        {
            const int target = juce::roundToInt(valueOf(prefix + ".voice.env2Target"));
            // a state this old counts Target as before 0.31.0: 1 Pitch, 2 Pitch 2 (0.31.0's own conversion runs after)
            constexpr int pitchBefore0310 = 1, pitch2Before0310 = 2;
            if (target != pitchBefore0310 && target != pitch2Before0310)
                continue;
            const float old = valueOf(prefix + ".voice.env2ToP1");
            const float now = egIntForCurve(old, asPlayed);
            if (exact != nullptr && sv3::egIntPitchCurve(asPlayed(now)) != asPlayed(old))
                *exact = false;
            set(prefix + ".voice.env2ToP1", now);
            ++converted;
        }
        return converted;
    }

    /** 0.23.0: the Diode's Mode (its fifth setting, LP, BP or HP) is new. A Diode slot of an older state may hold a
        leftover fifth value (from a Ladder whose Mode is the fifth too, or any type the slot had before): every Diode
        of an older state plays LP, as it did. How many Diodes it set. */
    inline int convertDiodeModes(const EgIntValueOf& valueOf, const EgIntSetValue& set)
    {
        namespace sv3 = coolsynth::synth::v3;
        int set_ = 0;
        for (const juce::String prefix : { "pA.p", "pB.p" })
            for (int slot = 1; slot <= sv3::processorSlotCount; ++slot)
            {
                const auto at = prefix + juce::String(slot);
                if (juce::roundToInt(valueOf(at + ".type")) != sv3::processorType::diode)
                    continue;
                set(at + ".p5", 0.0f); // Mode's first stop, LP, at either end of the slot's range
                ++set_;
            }
        return set_;
    }

    /** The setting whose absence marks a state saved before 0.23.0: the first step's accent, layer A's. */
    inline const char* const egIntCurveMarkerId = "pA.step.accent1";
}
