#include "SynthLookups.h"

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::mcp
{
    juce::RangedAudioParameter* parameter(SynthAudioProcessor& synth, const juce::String& id)
    {
        return synth.getValueTreeState().getParameter(id);
    }

    juce::String valueOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = parameter(synth, id))
            return p->getCurrentValueAsText();
        return {};
    }

    void setAsOneChange(juce::RangedAudioParameter& p, float normalised)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost(normalised);
        p.endChangeGesture();
    }

    juce::String onlyForType(const juce::String& fixedSuffix)
    {
        return fixedSuffix == "end" ? juce::String("Sample") : juce::String();
    }

    bool settingInUse(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameter(synth, id);
        if (p == nullptr)
            return false;
        if (auto* generic = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(p))
            return generic->isUsedByCurrentType();
        if (const auto type = onlyForType(id.fromLastOccurrenceOf(".", false, false)); type.isNotEmpty())
            return valueOf(synth, id.upToLastOccurrenceOf(".", false, false) + ".type") == type;
        return true;
    }

    SlotTypeChange setSlotType(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& typeName)
    {
        auto* type = parameter(synth, prefix + ".type");
        if (type == nullptr)
            return { false, false, "No slot " + prefix };
        // as the panel's type list: the model's one change of type (its file and modulations, WP15)
        auto* choice = dynamic_cast<juce::AudioParameterChoice*>(type);
        // the shown word or the stored one: "Saturator", "Distortion" and "Drive" (0.11.0, WP34 bundle 3)
        const int index = choice != nullptr ? choice->choices.indexOf(coolsynth::ui::names::storedType(typeName), true) : -1;
        if (index < 0 || coolsynth::parameters::isSpareChoice(*type, index)) // a spare is no type (1.0)
            return { false, false, "No type " + typeName + " in " + prefix };
        auto& model = synth.getInterfaceModel();
        // the step by the slot's name as it was, "Type VA"; the type as the panel shows it, "Saturator"
        namespace names = coolsynth::ui::names;
        const auto shown = [&] { return names::shownType(names::sectionOf(prefix), type->getCurrentValueAsText()); };
        const bool changed = model.changeType(prefix + ".type", index, "Type " + names::nameOf(synth.getValueTreeState(), prefix));
        const auto words = changed ? model.typeChangeWords() : juce::String();
        if (! changed)
            return { true, false, prefix + " is " + shown() + " already; nothing changed." };
        return { true, true, prefix + " is now " + shown() + ", at its defaults" + (words.isNotEmpty() ? "; " + words : juce::String()) + "." };
    }
}
