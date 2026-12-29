#include "ParameterLayout.h"
#include "parameters/TextToValue.h"

#include "synth/SynthParameters.h"

#include <cmath>

#include "ParameterIDs.h"
#include "v3/PartParameters.h"

namespace
{
    juce::NormalisableRange<float> makeLogRange(float minValue, float maxValue)
    {
        return {
            minValue,
            maxValue,
            [] (float start, float end, float proportion)
            {
                return start * std::pow(end / start, proportion);
            },
            [] (float start, float end, float value)
            {
                return std::log(value / start) / std::log(end / start);
            },
            [] (float, float, float value)
            {
                return value;
            }
        };
    }

    juce::String formatMs(float value)
    {
        if (value < 1000.0f)
            return juce::String(static_cast<int>(std::round(value))) + " ms";

        return juce::String(value / 1000.0f, 2) + " s";
    }

    juce::String formatHz(float value)
    {
        if (value < 1000.0f)
            return juce::String(value, value < 100.0f ? 2 : 1) + " Hz";

        return juce::String(value / 1000.0f, 2) + " kHz";
    }

    juce::String formatPercentFromUnit(float value)
    {
        return juce::String(static_cast<int>(std::round(value * 100.0f))) + " %";
    }

    juce::String formatCents(float value)
    {
        return juce::String(static_cast<int>(std::round(value))) + " ct";
    }

    juce::String formatDb(float value)
    {
        return juce::String(value, 1) + " dB";
    }

    juce::String formatSemitones(float value)
    {
        return juce::String(static_cast<int>(std::round(value))) + " st";
    }

    juce::String formatBpm(float value)
    {
        return juce::String(static_cast<int>(std::round(value))) + " BPM";
    }

    juce::String formatOctaveRange(int zeroBasedIndex)
    {
        return juce::String(zeroBasedIndex + 1) + " oct";
    }

    juce::AudioParameterFloatAttributes percentAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float value, int) { return formatPercentFromUnit(value); });
    }

    juce::AudioParameterFloatAttributes millisecondsAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float value, int) { return formatMs(value); });
    }

    juce::AudioParameterFloatAttributes hertzAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float value, int) { return formatHz(value); });
    }

    juce::AudioParameterFloatAttributes dbAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float value, int) { return formatDb(value); });
    }

    juce::ParameterID makeV2ParameterId(const char* id)
    {
        return { id, coolsynth::parameters::ids::parameterVersionHint };
    }

    std::unique_ptr<juce::AudioParameterFloat> makePercentParameter(const char* id,
                                                                    int versionHint,
                                                                    const juce::String& name,
                                                                    float defaultValue)
    {
        return std::make_unique<coolsynth::parameters::FloatParameter>(
            juce::ParameterID { id, versionHint },
            name,
            juce::NormalisableRange<float>(0.0f, 1.0f),
            defaultValue,
            percentAttributes());
    }

    std::unique_ptr<juce::AudioParameterBool> makeBoolParameter(const char* id,
                                                                int versionHint,
                                                                const juce::String& name,
                                                                bool defaultValue)
    {
        // 0.31.0: a switch whose short host name keeps its owner ("Arp On", not "On")
        return std::make_unique<coolsynth::parameters::v3::SwitchParameter>(
            juce::ParameterID { id, versionHint },
            name,
            defaultValue);
    }

    /** The sound's arpeggiator (0.29.0: one for the sound, D380 before it; the layers' own arps of D194 are gone), in the
        panel's order and words: Arp, which layers it plays (0.31.0), Hold and the rest. */
    std::unique_ptr<juce::AudioProcessorParameterGroup> makeArpGroup()
    {
        using namespace coolsynth::parameters;
        using namespace coolsynth::parameters::ids;
        const auto intParameter = [](const char* id, const juce::String& name, int low, int high, int value)
        {
            return std::make_unique<juce::AudioParameterInt>(makeV2ParameterId(id), name, low, high, value);
        };

        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("arp", "Arpeggiator", " / ");
        group->addChild(makeBoolParameter(arpEnabled, parameterVersionHint, "Arp On", false)); // 0.31.0: "Arp" before
        // Which layers the arp plays (0.31.0, D640): A, B or both, beside the Arp switch; both by default
        group->addChild(std::make_unique<juce::AudioParameterChoice>(makeV2ParameterId(arpLayers), "Arp Layers",
                                                                     juce::StringArray { "A", "B", "A+B" }, arpLayerChoice::both));
        group->addChild(makeBoolParameter(arpLatch, parameterVersionHint, "Arp Hold", false));
        // Div: thirteen divisions in the designer's order (0.29.0, his note item 6)
        // 1.0: Division and Pattern carry spares to their lists' lengths (listTotals); a spare plays as the default
        // (SparedChoice.h)
        namespace totals = coolsynth::parameters::v3::listTotals;
        group->addChild(std::make_unique<SparedChoice>(
            makeV2ParameterId(arpRateDivision),
            "Arp Division", // "Arp Div" before 0.43.0: words in full in a host's list
            juce::StringArray { "1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T", "1/32T", "1/4D", "1/8D", "1/16D" },
            totals::arpDivision,
            static_cast<int>(ArpRateChoice::sixteenth), static_cast<int>(ArpRateChoice::sixteenth)));
        group->addChild(std::make_unique<SparedChoice>(
            makeV2ParameterId(arpPattern),
            "Arp Pattern",
            juce::StringArray {
                "Up",
                "Down",
                "Up/Down",
                "As Played",
                "Converge",
                "Diverge",
                "Inside",
                "Outside",
                "Random",
                "Random Walk",
                "Chord",
                // 0.35.0 (D672): after the eleven, so a saved sound keeps its index (ArpPatternChoice)
                "Down/Up",
                "Up then Down",
                "Down then Up",
                "Thumb Up",
                "Thumb Down",
                "Pinky Up",
                "Pinky Down",
                "Diverge Up",
            },
            totals::arpPattern,
            static_cast<int>(ArpPatternChoice::up), static_cast<int>(ArpPatternChoice::up)));
        group->addChild(std::make_unique<juce::AudioParameterInt>(
            makeV2ParameterId(arpOctaveRange),
            "Arp Octaves", // "Arp Oct" before 0.43.0
            1,
            3,
            1,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([](int value, int) { return formatOctaveRange(value - 1); })));
        group->addChild(makePercentParameter(arpGate, parameterVersionHint, "Arp Gate", 0.5f));
        group->addChild(std::make_unique<coolsynth::parameters::FloatParameter>(
            juce::ParameterID { arpSwing, parameterVersionHintV4 },
            "Arp Swing",
            juce::NormalisableRange<float>(0.0f, 0.75f),
            0.0f,
            percentAttributes()));
        group->addChild(makePercentParameter(arpChance, parameterVersionHintV4, "Arp Chance", 1.0f));
        // Offset: whole steps, 8 earlier to 8 later, both loops (his note item 7), shown "−3", "0", "+2" with a real minus;
        // "Arp Rotate" since 0.34.0 (D664), in the Euclid group on the panel, as it acts only with Euclid on
        group->addChild(std::make_unique<juce::AudioParameterInt>(
            makeV2ParameterId(arpOffset), "Arp Rotate", -8, 8, 0,
            juce::AudioParameterIntAttributes()
                .withStringFromValueFunction([](int value, int)
                {
                    return value > 0 ? "+" + juce::String(value) : value < 0 ? juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) + juce::String(-value) : juce::String("0");
                })
                .withValueFromStringFunction([](const juce::String& text)
                {
                    const auto plain = text.trim().replace(juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")), "-");
                    return plain.getIntValue();
                })));
        group->addChild(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { arpRhythm, parameterVersionHintV6 },
            "Arp Euclid On", // a switch says "On", as "Arp On" (0.43.0; "Arp Euclid" before)
            juce::StringArray { "Off", "On" },
            static_cast<int>(ArpRhythmChoice::straight)));
        group->addChild(intParameter(arpEuclideanSteps, "Arp Trigger Loop Length", 1, 16, 8));
        group->addChild(intParameter(arpEuclideanPulses, "Arp Trigger Loop Triggers", 1, 16, 4));
        // the note loop: 8 and 4 as the trigger loop, so Euclid switched on in a fresh sound plays one rhythm
        group->addChild(intParameter(arpNoteSteps, "Arp Note Loop Length", 1, 16, 8));
        group->addChild(intParameter(arpNotePulses, "Arp Note Loop Triggers", 1, 16, 4));
        // 0.33.0 (D658): the step lanes, Steps then each step's on or off, velocity and length; all on at 100 % by
        // default, so a sound saved before plays as it did
        group->addChild(intParameter(arpSteps, "Arp Steps", 1, arpStepCount, arpStepCount));
        for (int i = 0; i < arpStepCount; ++i)
        {
            const auto n = juce::String(i + 1);
            group->addChild(makeBoolParameter(arpStepOnIds[static_cast<std::size_t>(i)], parameterVersionHintV7, "Arp Step " + n + " On", true));
            group->addChild(makePercentParameter(arpStepVelocityIds[static_cast<std::size_t>(i)], parameterVersionHintV7, "Arp Step " + n + " Velocity", 1.0f));
            group->addChild(makePercentParameter(arpStepLengthIds[static_cast<std::size_t>(i)], parameterVersionHintV7, "Arp Step " + n + " Length", 1.0f));
        }
        return group;
    }

    /** The tempo while no host plays, one for the sound. */
    std::unique_ptr<juce::AudioProcessorParameterGroup> makeTempoGroup()
    {
        using namespace coolsynth::parameters::ids;
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("tempo", "Tempo", " / ");
        group->addChild(std::make_unique<coolsynth::parameters::FloatParameter>(
            makeV2ParameterId(arpInternalTempoBpm),
            "Tempo",
            juce::NormalisableRange<float>(40.0f, 240.0f),
            120.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) { return formatBpm(value); })));
        return group;
    }

    // The four faders (D184): volumes over the sound as designed, the top (1) as designed; shown in dB.
    std::unique_ptr<juce::AudioParameterFloat> makeVolume(const char* id, const char* name)
    {
        const auto volume = juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int)
        {
            const float gain = coolsynth::synth::faderGain(value);
            if (gain <= 1.0e-6f)
                return juce::String("off");
            const float db = juce::Decibels::gainToDecibels(gain);
            return db > -0.05f ? juce::String("0.0 dB") : juce::String(db, 1) + " dB";
        });
        return std::make_unique<coolsynth::parameters::FloatParameter>(makeV2ParameterId(id), name, juce::NormalisableRange<float>(0.0f, 1.0f), 1.0f,
                                                          volume);
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeOutputGroup()
    {
        using namespace coolsynth::parameters::ids;

        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("output", "Output", " / ");
        group->addChild(std::make_unique<coolsynth::parameters::FloatParameter>(
            makeV2ParameterId(masterGainDb),
            "Master Gain",
            juce::NormalisableRange<float>(-60.0f, 6.0f),
            -6.0f,
            dbAttributes()));

        // The FX fader (D184; "FX Mix" since 0.34.0, a dry/wet balance, D664); the master volume is in the Controls group,
        // first in the list (D216). The layers' faders move each layer's Layer Volume (0.34.0, D664).
        group->addChild(makeVolume(volumeFx, "FX Mix"));
        // Above the Master fader's top (D225): every preset is levelled to -20 LUFS, as gain staging advises; the
        // player can go up to 12 dB louder here, and nothing changes while it is at 0.
        group->addChild(std::make_unique<coolsynth::parameters::FloatParameter>(
            juce::ParameterID { masterBoost, parameterVersionHintV7 },
            "Master Boost",
            juce::NormalisableRange<float>(0.0f, 12.0f, 0.1f),
            0.0f,
            dbAttributes()));
        return group;
    }

    // Brightness and Space, the same on every page (D176): the sound as designed in the middle, which reads "0 %"
    // (D377: an offset shows a signed number with zero at its middle, as other synths' do; it read "as the sound").
    std::unique_ptr<juce::AudioParameterFloat> makeCentred(const char* id, const char* name)
    {
        const auto centred = juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int)
        {
            const int percent = juce::roundToInt(100.0f * value);
            return (percent > 0 ? "+" : "") + juce::String(percent) + " %";
        });
        return std::make_unique<coolsynth::parameters::FloatParameter>(makeV2ParameterId(id), name, juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f,
                                                          centred);
    }

    /** First in the list, for DAWs that map a controller's first eight knobs to a plugin's first eight parameters
        (Cubase's Quick Controls, Ableton's banks, generic scripts; D216): the sound's 8 macros (D375, D380), then
        Glide, Brightness and Space, and the master volume. */
    std::unique_ptr<juce::AudioProcessorParameterGroup> makeControlsGroup()
    {
        namespace pv = coolsynth::parameters::v3;
        using namespace coolsynth::parameters::ids;
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("controls", "Controls", " / ");
        for (int i = 1; i <= coolsynth::synth::v3::macroCount; ++i)
            group->addChild(pv::makeMacroParameter(i));
        group->addChild(pv::makeGlideParameter(pv::Part::a));
        group->addChild(makeCentred(brightness, "Brightness"));
        group->addChild(makeCentred(space, "Space"));
        group->addChild(makeVolume(volumeMaster, "Volume"));
        return group;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout coolsynth::parameters::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(makeControlsGroup(), // first: the eight macros a DAW maps a controller's knobs to (D216, D380)
               coolsynth::parameters::v3::makePartsGroup(),
               makeArpGroup(), // the sound's arp and chord (D380; the only ones since 0.29.0)
               coolsynth::parameters::v3::makeSoundChordGroup(),
               coolsynth::parameters::v3::makePartGroup(coolsynth::parameters::v3::Part::a, false),
               makeTempoGroup(),
               coolsynth::parameters::v3::makeMasterEffectsGroup(),
               makeOutputGroup(),
               coolsynth::parameters::v3::makePartGroup(coolsynth::parameters::v3::Part::b),
               // Last, so no parameter before them moves in the host's list (D382).
               coolsynth::parameters::v3::makeEnvelopeTimesGroup(coolsynth::parameters::v3::Part::a),
               coolsynth::parameters::v3::makeEnvelopeTimesGroup(coolsynth::parameters::v3::Part::b),
               // and the global envelopes' (D388), after them
               coolsynth::parameters::v3::makeGlobalEnvelopeTimesGroup(coolsynth::parameters::v3::Part::a),
               coolsynth::parameters::v3::makeGlobalEnvelopeTimesGroup(coolsynth::parameters::v3::Part::b),
               // and every slot's switch (WP10, D390), last
               coolsynth::parameters::v3::makeSlotSwitchesGroup(),
               // and every source slot's Normalize (D446), after them
               coolsynth::parameters::v3::makeNormalizeGroup(),
               // and every matrix row's and effect route's Bypass (WP16), after them
               coolsynth::parameters::v3::makeRoutingBypassGroup(),
               // and each layer's EG Target and Wheel on Global LFO 1 (D582), after them
               coolsynth::parameters::v3::makeEgTargetWheelGroup(),
               // and each layer's Accent, Accent Threshold and Slide (D588), after them
               coolsynth::parameters::v3::makeAccentSlideGroup(),
               // and each layer's accent per step (0.23.0), after them
               coolsynth::parameters::v3::makeStepAccentGroup());
    // and the sound's Own Tempo (0.23.0): a sound that brings its tempo (Tempo) to the app, after them
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("soundTempo", "Sound Tempo", " / ");
        group->addChild(makeBoolParameter("soundOwnTempo", coolsynth::parameters::ids::parameterVersionHint, "Own Tempo", false)); // 0.31.0: "Own" in 8, no word cut
        layout.add(std::move(group));
    }
    // and every source slot's Tune and Files (0.26.0), after it: the last, so nothing before them moves
    layout.add(coolsynth::parameters::v3::makeOwnRecordingsGroup());
    // and each layer's envelope follower (0.27.0), after them
    layout.add(coolsynth::parameters::v3::makeFollowerGroup());
    // and every source slot's End (0.28.0), after them
    layout.add(coolsynth::parameters::v3::makeSampleEndGroup());
    return layout;
}
