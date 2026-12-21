#pragma once

#include <cstdint>

#include <clap-juce-extensions/clap-juce-extensions.h>

/*
    A setting a CLAP host may modulate (CoolSynth 0.30.0): the host adds an offset to it without moving it, and the offset
    goes when the host's modulation stops (CLAP's ext/params.h, CLAP_EVENT_PARAM_MOD). Every float parameter carries this;
    the processor says which ones a host may modulate, and how:
        none  switches, choices, whole numbers, and settings nothing reads as a continuous value
        mono  one offset for the whole layer or sound
        poly  also an offset per host note, for the voices that note started (a Matrix destination of the voice)
    The CLAP wrapper reads the kind for each parameter's flags, once, when the host first asks; VST3, the Audio Unit and
    the app never ask. The offsets themselves reach the processor directly (SynthAudioProcessor::handleDirectEvent), so
    the apply functions stay the base's, unused.
*/
namespace coolsynth::parameters
{
    class HostModulatable : public clap_juce_extensions::clap_juce_parameter_capabilities
    {
    public:
        enum class Kind : std::uint8_t { none, mono, poly };

        /** Set once, on the message thread, while the processor is made. */
        void setHostModulationKind(Kind k) noexcept { kind = k; }
        [[nodiscard]] Kind hostModulationKind() const noexcept { return kind; }

        bool supportsMonophonicModulation() override { return kind != Kind::none; }
        bool supportsPolyphonicModulation() override { return kind == Kind::poly; }

    private:
        Kind kind = Kind::none;
    };
}
