#include "plugin/RetiredSources.h"

#include <algorithm>
#include <cmath>

#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "synth/v3/Voice.h"

namespace coolsynth::plugin
{
    namespace
    {
        namespace pv3 = coolsynth::parameters::v3;
        namespace sv3 = coolsynth::synth::v3;

        // The retired sources' own settings as 0.20.0 had them (the engine's tag machines-last): a saved slot keeps
        // them as 0 to 1, by these laws.
        float logOf(float normalised, float low, float high) { return low * std::pow(high / low, std::clamp(normalised, 0.0f, 1.0f)); }
        float linearOf(float normalised, float low, float high) { return low + std::clamp(normalised, 0.0f, 1.0f) * (high - low); }
        float squaredOf(float normalised, float low, float high)
        {
            const float t = std::clamp(normalised, 0.0f, 1.0f);
            return low + t * t * (high - low);
        }

        // The TB-303's (0.20.0): Waveform, Cutoff 314 to 2394 Hz, Resonance, Env Mod, Decay 200 to 2000 ms, Accent,
        // Slide 0 to 500 ms squared.
        constexpr int tbWave = 0, tbCutoff = 1, tbRes = 2, tbEnvMod = 3, tbDecay = 4, tbAccent = 5, tbSlide = 6;
        constexpr float tbCutoffLow = 314.0f, tbCutoffHigh = 2394.0f;
        // The Kick's: Model, Decay 50 to 10000 ms, Punch 0 to 48 st, Punch Time 1 to 500 ms, ..., Trigger last.
        constexpr int kickDecay = 1, kickPunch = 2, kickPunchTime = 3, kickTrigger = 11;

        // How the factory sounds that replaced them set the new parts (sound-test.csbank, D589, D590): the Acid's Env Mod
        // 0.6 became EG int 0.25, its Accent 0.8 the layer's Accent 0.25; the Succession 808's Punch 12 st became EG int
        // 0.25 on Target Pitch, where 1 is 48 semitones.
        constexpr float egIntPerEnvMod = 0.42f;
        constexpr float accentPerTbAccent = 0.3125f;
        constexpr float pitchTargetSemitones = 48.0f;

        // EG Target as 0.31.0 counts it (Cutoff, Pitch, Cutoff + Pitch): Pitch 2 went, so a Kick beside another source has
        // no Target that reaches it alone
        constexpr int targetCutoff = 0, targetPitch = 1;

        juce::String typeId(pv3::Part part, pv3::SlotKind kind, int slot) { return pv3::typeParameterId({ part, kind, slot }); }
        juce::String genericId(pv3::Part part, pv3::SlotKind kind, int slot, int oneBased)
        {
            return pv3::genericParameterId({ part, kind, slot }, oneBased);
        }

        /** A slot's every setting at a type's defaults, as the type list gives them. */
        void setTypeDefaults(const SetStateValue& set, pv3::Part part, pv3::SlotKind kind, int slot, const sv3::ModuleDescriptor& d)
        {
            for (int i = 0; i < pv3::genericParameterCount; ++i)
                set(genericId(part, kind, slot, i + 1),
                    i < d.usedParams ? sv3::unitsToNormalised(d.params[static_cast<std::size_t>(i)], d.params[static_cast<std::size_t>(i)].def) : 0.0f);
        }

        struct Layer
        {
            const StateValueOf& valueOf;
            const SetStateValue& set;
            pv3::Part part;

            float voice(const char* field) const { return valueOf(pv3::voiceParameterId(part, field)); }
            float env(int envelope, const char* field) const { return valueOf(pv3::envelopeParameterId(part, envelope, field)); }
            int type(int slot) const { return juce::roundToInt(valueOf(typeId(part, pv3::SlotKind::generator, slot))); }
            float generic(int slot, int zeroBased) const { return valueOf(genericId(part, pv3::SlotKind::generator, slot, zeroBased + 1)); }

            /** Env 2 moves nothing: no Matrix row reads it, and EG int is 0 or goes to a cutoff with P1 Off. */
            bool env2Free() const
            {
                const int env2 = pv3::modSourceCodes().indexOf("Env 2"); // "Filter Env" by name since 0.34.0
                for (int row = 1; row <= sv3::matrixSlotCount; ++row)
                {
                    const int source = juce::roundToInt(valueOf(pv3::matrixParameterId(part, row, "src")));
                    const int via = juce::roundToInt(valueOf(pv3::matrixParameterId(part, row, "via")));
                    if (source == env2 || via == env2)
                        return false;
                }
                const bool p1Off = juce::roundToInt(valueOf(typeId(part, pv3::SlotKind::processor, 1))) == sv3::processorType::off;
                return std::abs(voice("env2ToP1")) < 1.0e-6f || (juce::roundToInt(voice("env2Target")) == targetCutoff && p1Off);
            }

            /** No other generator slot plays a source (a retired kit source is silent too). */
            bool onlySource(int slot) const
            {
                for (int other = 1; other <= pv3::partGeneratorSlots; ++other)
                    if (other != slot && type(other) != sv3::generatorType::off && ! (type(other) >= sv3::generatorType::drums808 && type(other) <= sv3::generatorType::snareClap808))
                        return false;
                return true;
            }

            /** The Matrix rows on a slot's own settings: those on `follow`'s settings go to their new place with their
                amount scaled; every other is bypassed. */
            void rowsOnSlot(int slot, const std::function<bool(int setting, int& destination, float& scale)>& follow) const
            {
                for (int row = 1; row <= sv3::matrixSlotCount; ++row)
                {
                    const auto dstId = pv3::matrixParameterId(part, row, "dst");
                    const int destination = juce::roundToInt(valueOf(dstId));
                    for (int setting = 0; setting < sv3::maxSlotParameters; ++setting)
                        if (destination == sv3::modDestination::generatorParameter(slot - 1, setting))
                        {
                            int to = 0;
                            float scale = 1.0f;
                            if (follow && follow(setting, to, scale))
                            {
                                set(dstId, static_cast<float>(to));
                                const auto amountId = pv3::matrixParameterId(part, row, "amount");
                                set(amountId, std::clamp(valueOf(amountId) * scale, -1.0f, 1.0f));
                            }
                            else
                                set(pv3::matrixParameterId(part, row, "bypass"), 1.0f);
                        }
                }
            }

            void envelopeFalls(int envelope, float decayMs) const
            {
                set(pv3::envelopeParameterId(part, envelope, "delay"), 0.0f);
                set(pv3::envelopeParameterId(part, envelope, "attack"), 0.5f); // its knob's bottom
                set(pv3::envelopeParameterId(part, envelope, "hold"), 0.0f);
                set(pv3::envelopeParameterId(part, envelope, "decay"), decayMs);
                set(pv3::envelopeParameterId(part, envelope, "sustain"), 0.0f);
                set(pv3::envelopeParameterId(part, envelope, "release"), decayMs);
            }

            void tb303(int slot, RetiredSourcesFound& found) const
            {
                std::array<float, sv3::maxSlotParameters> was {};
                for (int i = 0; i < sv3::maxSlotParameters; ++i)
                    was[static_cast<std::size_t>(i)] = generic(slot, i);
                const bool full = onlySource(slot) && env2Free()
                                  && juce::roundToInt(valueOf(typeId(part, pv3::SlotKind::processor, 1))) == sv3::processorType::off
                                  && voice("accent") < 1.0e-6f && voice("slide") < 1.0e-3f;

                const auto& va = sv3::VaGenerator::descriptor();
                set(typeId(part, pv3::SlotKind::generator, slot), static_cast<float>(sv3::generatorType::va));
                setTypeDefaults(set, part, pv3::SlotKind::generator, slot, va);
                const bool pulse = was[tbWave] >= 0.5f;
                const auto wave = pulse ? sv3::VaGenerator::Wave::pulse : sv3::VaGenerator::Wave::saw;
                set(genericId(part, pv3::SlotKind::generator, slot, sv3::VaGenerator::shape + 1),
                    sv3::unitsToNormalised(va.params[sv3::VaGenerator::shape], static_cast<float>(wave)));
                set(genericId(part, pv3::SlotKind::generator, slot, sv3::VaGenerator::unison + 1), 0.0f); // one voice
                found.tb303 = true;
                found.tb303Pulse = found.tb303Pulse || pulse;

                if (! full)
                {
                    rowsOnSlot(slot, {});
                    return;
                }
                const auto& diode = sv3::DiodeProcessor::descriptor();
                const float cutoffHz = logOf(was[tbCutoff], tbCutoffLow, tbCutoffHigh);
                set(typeId(part, pv3::SlotKind::processor, 1), static_cast<float>(sv3::processorType::diode));
                setTypeDefaults(set, part, pv3::SlotKind::processor, 1, diode);
                set(pv3::onParameterId({ part, pv3::SlotKind::processor, 1 }), 1.0f);
                const auto diodeSetting = [&](int index, float units)
                {
                    set(genericId(part, pv3::SlotKind::processor, 1, index + 1),
                        sv3::unitsToNormalised(diode.params[static_cast<std::size_t>(index)], units));
                };
                diodeSetting(sv3::DiodeProcessor::cutoff, cutoffHz);
                diodeSetting(sv3::DiodeProcessor::resonance, linearOf(was[tbRes], 0.0f, 1.0f));
                diodeSetting(sv3::DiodeProcessor::drive, 0.0f);
                diodeSetting(sv3::DiodeProcessor::keyTrack, 0.0f);

                set(pv3::voiceParameterId(part, "env2Target"), static_cast<float>(targetCutoff));
                set(pv3::voiceParameterId(part, "env2ToP1"), std::clamp(egIntPerEnvMod * linearOf(was[tbEnvMod], 0.0f, 1.0f), -1.0f, 1.0f));
                envelopeFalls(2, logOf(was[tbDecay], 200.0f, 2000.0f));
                set(pv3::voiceParameterId(part, "accent"), std::clamp(accentPerTbAccent * linearOf(was[tbAccent], 0.0f, 1.0f), 0.0f, 1.0f));
                set(pv3::voiceParameterId(part, "slide"), squaredOf(was[tbSlide], 0.0f, 500.0f));

                // Its Cutoff and Resonance rows move the Diode's; a cutoff row's amount to the Diode's wider range, so a
                // row moves the cutoff by the same ratio as before.
                const float cutoffScale = std::log(tbCutoffHigh / tbCutoffLow) / std::log(diode.params[sv3::DiodeProcessor::cutoff].max / diode.params[sv3::DiodeProcessor::cutoff].min);
                rowsOnSlot(slot, [&](int setting, int& to, float& scale)
                {
                    if (setting == tbCutoff)
                    {
                        to = sv3::modDestination::processorParameter(0, sv3::DiodeProcessor::cutoff);
                        scale = cutoffScale;
                        return true;
                    }
                    if (setting == tbRes)
                    {
                        to = sv3::modDestination::processorParameter(0, sv3::DiodeProcessor::resonance);
                        return true;
                    }
                    return false;
                });
            }

            void kick(int slot, RetiredSourcesFound& found) const
            {
                std::array<float, sv3::maxSlotParameters> was {};
                for (int i = 0; i < sv3::maxSlotParameters; ++i)
                    was[static_cast<std::size_t>(i)] = generic(slot, i);
                // The pitch drop needs Env 2 free, and a Target that reaches this source alone.
                int target = -1;
                if (env2Free())
                    target = onlySource(slot) ? targetPitch : -1;
                const bool ampHeld = env(1, "sustain") >= 0.999f;

                const auto& va = sv3::VaGenerator::descriptor();
                set(typeId(part, pv3::SlotKind::generator, slot), static_cast<float>(sv3::generatorType::va));
                setTypeDefaults(set, part, pv3::SlotKind::generator, slot, va);
                set(genericId(part, pv3::SlotKind::generator, slot, sv3::VaGenerator::shape + 1),
                    sv3::unitsToNormalised(va.params[sv3::VaGenerator::shape], static_cast<float>(sv3::VaGenerator::Wave::sine)));
                set(genericId(part, pv3::SlotKind::generator, slot, sv3::VaGenerator::unison + 1), 0.0f);
                found.kick = true;
                rowsOnSlot(slot, {});

                if (target >= 0)
                {
                    const float punchTime = logOf(was[kickPunchTime], 1.0f, 500.0f);
                    set(pv3::voiceParameterId(part, "env2Target"), static_cast<float>(target));
                    set(pv3::voiceParameterId(part, "env2ToP1"), std::clamp(linearOf(was[kickPunch], 0.0f, 48.0f) / pitchTargetSemitones, -1.0f, 1.0f));
                    envelopeFalls(2, punchTime);
                    set(pv3::envelopeParameterId(part, 2, "oneShot"), 1.0f);
                }
                if (ampHeld)
                {
                    const float decay = logOf(was[kickDecay], 50.0f, 10000.0f);
                    set(pv3::envelopeParameterId(part, 1, "decay"), decay);
                    set(pv3::envelopeParameterId(part, 1, "sustain"), 0.0f);
                    set(pv3::envelopeParameterId(part, 1, "decayCurve"), -1.0f);
                    set(pv3::envelopeParameterId(part, 1, "oneShot"), was[kickTrigger] < 0.5f ? 1.0f : 0.0f); // One Shot | Gate
                }
            }
        };
    }

    RetiredSourcesFound convertRetiredSources(const StateValueOf& valueOf, const SetStateValue& set)
    {
        RetiredSourcesFound found;
        for (const auto part : { pv3::Part::a, pv3::Part::b })
        {
            const Layer layer { valueOf, set, part };
            // the kit sources first: a layer's other source is then its only one
            for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
                if (const int t = layer.type(slot); t >= sv3::generatorType::drums808 && t <= sv3::generatorType::snareClap808)
                {
                    set(typeId(part, pv3::SlotKind::generator, slot), static_cast<float>(sv3::generatorType::off));
                    layer.rowsOnSlot(slot, {});
                    found.kit = true;
                }
            for (int slot = 1; slot <= pv3::partGeneratorSlots; ++slot)
            {
                if (layer.type(slot) == sv3::generatorType::tb303)
                    layer.tb303(slot, found);
                else if (layer.type(slot) == sv3::generatorType::kick)
                    layer.kick(slot, found);
            }
        }
        return found;
    }

    juce::String retiredSourcesNotice(const RetiredSourcesFound& found, const juce::String& soundName)
    {
        if (! found.any())
            return {};
        const juce::String name = soundName.trim().isNotEmpty() ? soundName.trim() : juce::String("This sound");
        juce::StringArray lines;
        if (found.tb303)
            lines.add(name + " used the TB-303 source, which left CoolSynth in 0.21.0; it now plays on a VA "
                      + (found.tb303Pulse ? "pulse" : "saw"));
        if (found.kick)
            lines.add(name + " used the Kick source, which left CoolSynth in 0.21.0; it now plays on a VA sine");
        if (found.kit)
            lines.add((found.tb303 || found.kick ? juce::String("Its") : name + ": its")
                      + " drum-kit source left CoolSynth in 0.21.0 and is silent; drums are in CoolSynth 808");
        return lines.joinIntoString(". ") + ".";
    }
}
