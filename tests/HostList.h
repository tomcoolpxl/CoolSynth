#pragma once

// The host's list as text, for the tests that hold it (HostNamesTests against the list of now, CompatibilityTests against
// 1.0.0's): one line per parameter, then the host's programs. Shared so both read the same fields.

#include <juce_audio_processors/juce_audio_processors.h>

#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::testing
{
    inline juce::String hostListNumber(double v) { return juce::String(v, 6); }

    /** One line per parameter: its place in the host's list, ID, version hint, kind, steps, default and range (the
        range's ends, step, skew and five points of its mapping), category and automatable; then the host's programs. */
    inline juce::StringArray hostList(SynthAudioProcessor& synth, bool withPrograms = true)
    {
        namespace pv3 = coolsynth::parameters::v3;
        juce::StringArray lines;
        const auto& all = synth.getParameters();
        for (int i = 0; i < all.size(); ++i)
        {
            auto* p = all[i];
            juce::String line = juce::String(i);
            auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p);
            line << "|" << (withId != nullptr ? withId->paramID + "|" + juce::String(withId->getVersionHint()) : juce::String("?|?"));
            juce::String kind = "other";
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p))
                kind = "choice " + juce::String(choice->choices.size());
            else if (dynamic_cast<juce::AudioParameterInt*>(p) != nullptr)
                kind = "int";
            else if (dynamic_cast<juce::AudioParameterBool*>(p) != nullptr)
                kind = "bool";
            else if (dynamic_cast<juce::AudioParameterFloat*>(p) != nullptr)
                kind = "float";
            line << "|" << kind << "|" << p->getNumSteps() << "|" << (p->isDiscrete() ? 1 : 0) << (p->isBoolean() ? 1 : 0)
                 // a knob's own start: since 0.10.4 a pin's or a default's lane answers its setting's (MacroParameter)
                 << "|" << hostListNumber(dynamic_cast<pv3::MacroParameter*>(p) != nullptr ? static_cast<pv3::MacroParameter*>(p)->ownDefaultValue() : p->getDefaultValue())
                 << "|" << static_cast<int>(p->getCategory()) << (p->isAutomatable() ? 1 : 0);
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
            {
                const auto& r = ranged->getNormalisableRange();
                line << "|" << hostListNumber(r.start) << " " << hostListNumber(r.end) << " " << hostListNumber(r.interval) << " "
                     << hostListNumber(r.skew) << (r.symmetricSkew ? " s" : "");
                for (const float at : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
                    line << " " << hostListNumber(ranged->convertFrom0to1(at));
            }
            lines.add(line);
        }
        if (withPrograms)
        {
            lines.add("programs|" + juce::String(synth.getNumPrograms()));
            for (int i = 0; i < synth.getNumPrograms(); ++i)
                lines.add("program|" + juce::String(i) + "|" + synth.getProgramName(i));
        }
        return lines;
    }
}
