#include "PartParameters.h"
#include "parameters/TextToValue.h"

#include <cmath>
#include <map>

namespace coolsynth::parameters::v3
{
    namespace
    {
        namespace sv3 = coolsynth::synth::v3;

        juce::ParameterID makeId(const juce::String& id) { return { id, parameterVersionHint }; }

        juce::NormalisableRange<float> logRange(float minValue, float maxValue)
        {
            return { minValue, maxValue,
                     [](float start, float end, float proportion) { return start * std::pow(end / start, proportion); },
                     [](float start, float end, float value) { return std::log(value / start) / std::log(end / start); },
                     [](float, float, float value) { return value; } };
        }

        juce::NormalisableRange<float> squaredRange(float minValue, float maxValue)
        {
            return { minValue, maxValue,
                     [](float start, float end, float proportion) { return start + (end - start) * proportion * proportion; },
                     [](float start, float end, float value) { return std::sqrt(std::max(0.0f, (value - start) / (end - start))); },
                     [](float, float, float value) { return value; } };
        }

        juce::AudioParameterFloatAttributes msAttributes()
        {
            return juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
            {
                // 10 ms and more as whole milliseconds: juce::String's 0 places are "as many as needed" ("600.001 ms")
                return v < 1000.0f ? (v < 10.0f ? juce::String(v, 1) : juce::String(juce::roundToInt(v))) + " ms" : juce::String(v / 1000.0f, 2) + " s";
            });
        }

        juce::AudioParameterFloatAttributes percentAttributes()
        {
            return juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
            {
                return juce::String(static_cast<int>(std::round(v * 100.0f))) + " %";
            });
        }

        juce::AudioParameterFloatAttributes centsAttributes()
        {
            return juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
            {
                return juce::String(v, 1) + " ct";
            });
        }

        std::unique_ptr<juce::AudioParameterFloat> floatParameter(const juce::String& id, const juce::String& name,
                                                                  juce::NormalisableRange<float> range, float defaultValue,
                                                                  juce::AudioParameterFloatAttributes attributes = {})
        {
            return std::make_unique<Placed<coolsynth::parameters::FloatParameter>>(makeId(id), name, range, defaultValue, attributes);
        }

        /** An envelope's Times as a percentage (D388): "100 %" at rest, "200 %" twice as long, "50 %" half; one decimal
            below 10 % ("6.3 %" for 1/16), as a routing's amount keeps tenths where whole numbers say too little. */
        juce::String timesText(float factor)
        {
            const float tenths = std::round(factor * 1000.0f) / 10.0f;
            return tenths < 10.0f ? juce::String(tenths, 1) + " %" : juce::String(juce::roundToInt(tenths)) + " %";
        }

        /** Times reads typed text the way it shows: "200 %", "200%" and a bare "200" are twice as long, exactly. */
        class TimesParameter : public coolsynth::parameters::FloatParameter
        {
        public:
            using coolsynth::parameters::FloatParameter::FloatParameter;

            float getValueForText(const juce::String& text) const override
            {
                double amount = 0.0;
                if (! coolsynth::parameters::amountOfText(text, amount))
                    return convertTo0to1(get());
                if (! text.containsChar('%'))
                    amount *= 0.01; // a bare number is a percentage, as the display says
                const auto& travel = getNormalisableRange();
                return travel.convertTo0to1(juce::jlimit(travel.start, travel.end, static_cast<float>(amount)));
            }
        };

        /** The layers' Balance reads typed text as it shows it (WP15 bundle 6): "A = B" or 0 the middle, "A 20", "A 20 %"
            or a bare "-20" a fifth toward A, "B 35" or "35" toward B; it showed "A 20%" but read "A 20" as the middle. */
        class BalanceParameter final : public coolsynth::parameters::FloatParameter
        {
        public:
            using coolsynth::parameters::FloatParameter::FloatParameter;

            float getValueForText(const juce::String& text) const override
            {
                const auto bare = text.trim().toUpperCase().removeCharacters(" %");
                const auto& travel = getNormalisableRange();
                const auto at = [&travel](float v) { return travel.convertTo0to1(juce::jlimit(travel.start, travel.end, v)); };
                if (bare == "A=B")
                    return at(0.0f);
                const bool a = bare.startsWithChar('A'), b = bare.startsWithChar('B');
                const auto number = a || b ? bare.substring(1) : bare;
                if (number.isEmpty() || ! number.containsOnly("+-.0123456789"))
                    return FloatParameter::getValueForText(text);
                const float amount = std::abs(number.getFloatValue()) / 100.0f;
                return at(a || (! b && number.startsWithChar('-')) ? -amount : amount);
            }
        };

        struct EnvelopeDefaults
        {
            float attackMs, decayMs, sustain, releaseMs, velocity;
        };

        constexpr std::array<EnvelopeDefaults, partEnvelopes> kEnvelopeDefaults { {
            { 2.0f, 300.0f, 1.0f, 300.0f, 1.0f },  // env1: the amplifier, follows velocity
            { 2.0f, 400.0f, 0.3f, 400.0f, 0.0f },  // env2: P1, usually the filter
            { 5.0f, 500.0f, 0.5f, 500.0f, 0.0f },  // env3: free
        } };

        /** An envelope's curve, -1 to 1, with one decimal as the modulator row's page writes it ("-0.3", WP08). */
        juce::AudioParameterFloatAttributes curveAttributes()
        {
            return juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(v, 1); });
        }

        std::unique_ptr<juce::AudioProcessorParameterGroup> makeEnvelopeGroup(Part part, int envelope)
        {
            const auto& d = kEnvelopeDefaults[static_cast<std::size_t>(envelope - 1)];
            auto id = [&](const char* field) { return envelopeParameterId(part, envelope, field); };
            // the panel's words (0.30.0; 0.34.0, D664): the amplifier's "Amp Env", the filter's "Filter Env"; the free
            // third "Env 3" ("Amp EG" and "EG" before)
            const juce::String title = envelopeName(envelope);
            const juce::String n = title + " ";

            auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".env" + juce::String(envelope),
                                                                              envelope <= 2 ? title : "Envelope " + juce::String(envelope), "|");
            group->addChild(floatParameter(id("delay"), n + "Delay", squaredRange(0.0f, 5000.0f), 0.0f, msAttributes()));
            group->addChild(floatParameter(id("attack"), n + "Attack", logRange(0.5f, 10000.0f), d.attackMs, msAttributes()));
            group->addChild(floatParameter(id("hold"), n + "Hold", squaredRange(0.0f, 5000.0f), 0.0f, msAttributes()));
            group->addChild(floatParameter(id("decay"), n + "Decay", logRange(1.0f, 20000.0f), d.decayMs, msAttributes()));
            group->addChild(floatParameter(id("sustain"), n + "Sustain", { 0.0f, 1.0f }, d.sustain, percentAttributes()));
            group->addChild(floatParameter(id("release"), n + "Release", logRange(1.0f, 20000.0f), d.releaseMs, msAttributes()));
            group->addChild(floatParameter(id("attackCurve"), n + "Attack Curve", { -1.0f, 1.0f }, -0.3f, curveAttributes()));
            group->addChild(floatParameter(id("decayCurve"), n + "Decay Curve", { -1.0f, 1.0f }, -0.6f, curveAttributes()));
            group->addChild(floatParameter(id("releaseCurve"), n + "Release Curve", { -1.0f, 1.0f }, -0.6f, curveAttributes()));
            group->addChild(floatParameter(id("velocity"), n + "Velocity", { 0.0f, 1.0f }, d.velocity, percentAttributes()));
            group->addChild(floatParameter(id("keyTime"), n + "Key Time", { 0.0f, 1.0f }, 0.0f, percentAttributes()));
            group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(id("loop")), n + "Loop", false));
            group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(id("oneShot")), n + "One Shot", false));
            return group;
        }

        juce::AudioParameterFloatAttributes hzAttributes()
        {
            return juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
            {
                return juce::String(v, v < 1.0f ? 3 : 2) + " Hz";
            });
        }

        juce::AudioParameterFloatAttributes degreeAttributes()
        {
            return juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
            {
                return juce::String(static_cast<int>(std::round(v))) + juce::String(juce::CharPointer_UTF8("\xc2\xb0"));
            });
        }

        std::unique_ptr<juce::AudioProcessorParameterGroup> makeLfoGroup(Part part, const juce::String& lfo, const juce::String& title, bool global)
        {
            auto id = [&](const char* field) { return lfoParameterId(part, lfo, field); };
            const juce::String n = title + " ";

            juce::StringArray divisions;
            for (const auto& d : sv3::lfoDivisions)
                divisions.add(d.name);

            auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + "." + lfo, title, "|");
            // 1.0: spares to the lists' lengths (listTotals); a spare plays as the list's default (SparedChoice.h)
            group->addChild(std::make_unique<Placed<SparedChoice>>(makeId(id("shape")), n + "Shape",
                juce::StringArray { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Random", "Steps", "Drawn" },
                listTotals::lfoShape, 0, 0));
            group->addChild(floatParameter(id("rate"), n + "Rate", logRange(0.01f, 50.0f), 2.0f, hzAttributes()));
            group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(id("sync")), n + "Sync", global));
            group->addChild(std::make_unique<Placed<SparedChoice>>(makeId(id("division")), n + "Division", divisions, listTotals::lfoDivision,
                                                                   sv3::lfoDefaultDivision, sv3::lfoDefaultDivision));
            group->addChild(floatParameter(id("phase"), n + "Phase", { 0.0f, 360.0f }, 0.0f, degreeAttributes()));
            group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(id("retrigger")), n + "Retrigger", ! global));
            group->addChild(floatParameter(id("delay"), n + "Delay", squaredRange(0.0f, 10000.0f), 0.0f, msAttributes()));
            group->addChild(floatParameter(id("fade"), n + "Fade", squaredRange(0.0f, 10000.0f), 0.0f, msAttributes()));
            group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(id("oneShot")), n + "One Shot", false));
            // 0.33.0 (D661): the Drawn shape. Smooth a setting as the others; the points and lines are drawn on the
            // picture, not automated: a host lists them but offers no automation lane for them
            group->addChild(floatParameter(id("smooth"), n + "Smooth", { 0.0f, 1.0f }, 0.0f, percentAttributes()));
            const sv3::LfoDrawnShape start;
            const auto drawnId = [&](const juce::String& field) { return lfoParameterId(part, lfo, field.toRawUTF8()); };
            group->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(drawnId("points")), n + "Points", 2, sv3::LfoDrawnShape::mostPoints, start.points,
                                                                               juce::AudioParameterIntAttributes().withAutomatable(false)));
            for (int i = 1; i <= sv3::LfoDrawnShape::mostPoints; ++i)
            {
                const auto at = static_cast<std::size_t>(i - 1);
                const juce::String k(i);
                group->addChild(floatParameter(drawnId("point" + k + "X"), n + "Point " + k + " Phase", { 0.0f, 1.0f }, start.x[at],
                                               percentAttributes().withAutomatable(false)));
                group->addChild(floatParameter(drawnId("point" + k + "Level"), n + "Point " + k + " Level", { 0.0f, 1.0f }, start.level[at],
                                               percentAttributes().withAutomatable(false)));
            }
            for (int i = 1; i < sv3::LfoDrawnShape::mostPoints; ++i)
            {
                const juce::String k(i);
                group->addChild(floatParameter(drawnId("line" + k + "Bend"), n + "Line " + k + " Curve", { -1.0f, 1.0f }, 0.0f,
                                               curveAttributes().withAutomatable(false)));
                group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(drawnId("line" + k + "Step")), n + "Line " + k + " Step", false,
                                                                                    juce::AudioParameterBoolAttributes().withAutomatable(false)));
            }
            return group;
        }

        /** A routing's amount reads as a percentage, as the Matrix shows it (D378): "-35 %", "15 %", one decimal under
            1 % ("0.6 %"). A typed "-35 %" and a bare "-35" both mean -35 %; anything else as every float parameter
            reads its text. Text only: the value is -1 to 1 as before.
            While the row's Target is a pitch it reads in semitones, in cents under one ("12 st", "-7 st", "20 ct"); typed,
            "7 st", "20 ct", "1 oct" and "25 %" are what they say, with a decimal point or comma, and a bare number is in the
            unit shown; any other unit or word leaves the amount as it is, as Times does. */
        class RoutingAmountParameter : public coolsynth::parameters::FloatParameter
        {
        public:
            RoutingAmountParameter(const juce::String& id, const juce::String& label, const juce::AudioParameterChoice* rowTarget = nullptr)
                : FloatParameter(makeId(id), label, juce::NormalisableRange<float> { -1.0f, 1.0f }, 0.0f,
                                 juce::AudioParameterFloatAttributes().withStringFromValueFunction([rowTarget](float v, int)
                                 {
                                     return onPitch(rowTarget) ? pitchAmountText(v) : routingAmountText(v);
                                 })),
                  target(rowTarget)
            {
            }

            float getValueForText(const juce::String& text) const override
            {
                auto bare = text.trim().toLowerCase().replaceCharacter(0x2212, '-').removeCharacters(" ");
                if (onPitch(target))
                {
                    float amount = get();
                    (void) pitchAmountOf(bare, amount);
                    return convertTo0to1(juce::jlimit(-1.0f, 1.0f, amount));
                }
                bare = bare.removeCharacters("%");
                if (bare.isNotEmpty() && bare.containsOnly("+-.0123456789"))
                    return convertTo0to1(juce::jlimit(-1.0f, 1.0f, bare.getFloatValue() / 100.0f));
                return FloatParameter::getValueForText(text);
            }

        private:
            /** A pitch amount's typed words, lower case without spaces: a number and its unit. False, and `amount` as it was
                (the one in use, which says a bare number's unit), when they are no number or the unit is none of a pitch's. */
            static bool pitchAmountOf(const juce::String& typed, float& amount)
            {
                const auto number = typed.initialSectionContainingOnly("+-.,0123456789").replaceCharacter(',', '.');
                const auto unit = typed.substring(number.length());
                const auto digits = number.startsWithChar('+') || number.startsWithChar('-') ? number.substring(1) : number;
                if (! digits.containsAnyOf("0123456789") || ! digits.containsOnly(".0123456789") || digits.indexOfChar('.') != digits.lastIndexOfChar('.'))
                    return false;
                const auto isOneOf = [&unit](std::initializer_list<const char*> names)
                {
                    return std::any_of(names.begin(), names.end(), [&unit](const char* n) { return unit == n; });
                };
                float one = 0.0f; // the number that is an amount of 1, in the unit typed
                if (unit.isEmpty())
                    one = pitchAmountText(amount).endsWith("ct") ? 100.0f * sv3::matrixPitchSemitones : sv3::matrixPitchSemitones;
                else if (isOneOf({ "ct", "c", "cent", "cents" }))
                    one = 100.0f * sv3::matrixPitchSemitones;
                else if (isOneOf({ "st", "semi", "semitone", "semitones" }))
                    one = sv3::matrixPitchSemitones;
                else if (isOneOf({ "oct", "octave", "octaves" }))
                    one = sv3::matrixPitchSemitones / 12.0f;
                else if (unit == "%")
                    one = 100.0f;
                else
                    return false;
                amount = number.getFloatValue() / one;
                return true;
            }

            static bool onPitch(const juce::AudioParameterChoice* rowTarget)
            {
                return rowTarget != nullptr && sv3::isPitchDestination(rowTarget->getIndex());
            }
            const juce::AudioParameterChoice* target; // the row's Target, in the same layout; null for an effect route
        };

        std::unique_ptr<juce::AudioProcessorParameterGroup> makeMatrixGroup(Part part)
        {
            auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".matrix", "Matrix", "|");
            for (int i = 1; i <= sv3::matrixSlotCount; ++i)
            {
                auto id = [&](const char* field) { return makeId(matrixParameterId(part, i, field)); };
                const juce::String n = "Mod " + juce::String(i) + " ";
                auto slot = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".mod" + juce::String(i),
                                                                                 "Mod " + juce::String(i), "|");
                // 0.31.0: the choices in the panel's words ("Voice LFO 1", "Filter 2 Cutoff"); saved by place, as before
                // 1.0: spares to the lists' lengths (listTotals), a spare playing as Off or Linear (SparedChoice.h)
                slot->addChild(std::make_unique<RouteChoiceParameter>(id("src"), n + "Source", modSourceNames(), modSourceCodes(), listTotals::modSource));
                auto target = std::make_unique<RouteChoiceParameter>(id("dst"), n + "Target", modDestinationNames(), modDestinationCodes(),
                                                                     listTotals::modDestination);
                auto amount = std::make_unique<Placed<RoutingAmountParameter>>(matrixParameterId(part, i, "amount"), n + "Amount", target.get());
                slot->addChild(std::move(target));
                slot->addChild(std::move(amount));
                slot->addChild(std::make_unique<RouteChoiceParameter>(id("via"), n + "Scaled by", modSourceNames(), modSourceCodes(), listTotals::modSource));
                slot->addChild(std::make_unique<Placed<SparedChoice>>(id("curve"), n + "Curve", modCurveNames(), listTotals::modCurve, 0, 0));
                group->addChild(std::move(slot));
            }
            return group;
        }

        /** The part's eight effect routes (D179), as the matrix's slots: source, destination, amount, via, curve. */
        std::unique_ptr<juce::AudioProcessorParameterGroup> makeEffectRouteGroup(Part part)
        {
            auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".fxroutes", "Effect Routes", "|");
            for (int i = 1; i <= sv3::effectRouteCount; ++i)
            {
                auto id = [&](const char* field) { return makeId(effectRouteParameterId(part, i, field)); };
                const juce::String n = "FX Route " + juce::String(i) + " ";
                auto route = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".fx" + juce::String(i),
                                                                                  "FX Route " + juce::String(i), "|");
                route->addChild(std::make_unique<RouteChoiceParameter>(id("src"), n + "Source", modSourceNames(), modSourceCodes(), listTotals::modSource));
                route->addChild(std::make_unique<RouteChoiceParameter>(id("dst"), n + "Target", effectDestinationNames(), effectDestinationCodes(),
                                                                       listTotals::effectDestination));
                route->addChild(std::make_unique<Placed<RoutingAmountParameter>>(effectRouteParameterId(part, i, "amount"), n + "Amount"));
                route->addChild(std::make_unique<RouteChoiceParameter>(id("via"), n + "Scaled by", modSourceNames(), modSourceCodes(), listTotals::modSource));
                route->addChild(std::make_unique<Placed<SparedChoice>>(id("curve"), n + "Curve", modCurveNames(), listTotals::modCurve, 0, 0));
                group->addChild(std::move(route));
            }
            return group;
        }

        std::unique_ptr<juce::AudioProcessorParameterGroup> makeGlobalModulatorGroups(Part part)
        {
            auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".global", "Layer Modulators", "|");

            // the panel's words (0.30.0; "Layer Env" since 0.34.0, D664): "Layer Env Attack"
            const juce::String n = juce::String(layerEnvelopeName) + " ";
            auto genv = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".genv", layerEnvelopeName, "|");
            auto g = [&](const char* field) { return globalEnvelopeParameterId(part, field); };
            genv->addChild(floatParameter(g("delay"), n + "Delay", squaredRange(0.0f, 60000.0f), 0.0f, msAttributes()));
            genv->addChild(floatParameter(g("attack"), n + "Attack", logRange(0.5f, 60000.0f), 1000.0f, msAttributes()));
            genv->addChild(floatParameter(g("hold"), n + "Hold", squaredRange(0.0f, 60000.0f), 0.0f, msAttributes()));
            genv->addChild(floatParameter(g("decay"), n + "Decay", logRange(1.0f, 60000.0f), 1000.0f, msAttributes()));
            genv->addChild(floatParameter(g("sustain"), n + "Sustain", { 0.0f, 1.0f }, 1.0f, percentAttributes()));
            genv->addChild(floatParameter(g("release"), n + "Release", logRange(1.0f, 60000.0f), 1000.0f, msAttributes()));
            genv->addChild(floatParameter(g("attackCurve"), n + "Attack Curve", { -1.0f, 1.0f }, 0.0f, curveAttributes()));
            genv->addChild(floatParameter(g("decayCurve"), n + "Decay Curve", { -1.0f, 1.0f }, -0.6f, curveAttributes()));
            genv->addChild(floatParameter(g("releaseCurve"), n + "Release Curve", { -1.0f, 1.0f }, -0.6f, curveAttributes()));
            genv->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(g("loop")), n + "Loop", false));
            genv->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(g("sync")), n + "Sync", false));
            genv->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(makeId(g("trigger")), n + "Trigger",
                                                                        juce::StringArray { "First Note", "Every Note" }, 0));
            group->addChild(std::move(genv));

            auto step = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".step", "Step Seq", "|");
            for (int i = 1; i <= sv3::stepCount; ++i)
                step->addChild(floatParameter(stepParameterId(part, "s" + juce::String(i)), "Step " + juce::String(i), { -1.0f, 1.0f }, 0.0f,
                                              juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return routingAmountText(v); }))); // D720: "25 %", as a route's amount
            for (int i = 1; i <= sv3::stepCount; ++i)
                step->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(stepParameterId(part, "slide" + juce::String(i))),
                                                                          "Step " + juce::String(i) + " Slide", false));
            juce::StringArray divisions;
            for (const auto& d : sv3::lfoDivisions)
                divisions.add(d.name);
            step->addChild(std::make_unique<Placed<SparedChoice>>(makeId(stepParameterId(part, "division")), "Step Seq Division",
                                                                  divisions, listTotals::lfoDivision, sv3::stepDefaultDivision,
                                                                  sv3::stepDefaultDivision));
            step->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(stepParameterId(part, "length")), "Step Seq Length", 1,
                                                                     sv3::stepCount, sv3::stepCount));
            step->addChild(floatParameter(stepParameterId(part, "glide"), "Step Seq Glide", { 0.0f, 1.0f }, 0.5f, percentAttributes()));
            step->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(stepParameterId(part, "retrigger")), "Step Seq Retrigger", true));
            group->addChild(std::move(step));

            auto chaosGroup = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".chaos", "Chaos", "|");
            chaosGroup->addChild(floatParameter(chaosParameterId(part), "Chaos Rate", logRange(0.01f, 10.0f), 0.5f, hzAttributes()));
            group->addChild(std::move(chaosGroup));
            return group;
        }

        /** The sound's chord memory, "chord.type" and so on (D380; since 0.29.0 the only one, with Custom 1 to 3). */
        std::unique_ptr<juce::AudioProcessorParameterGroup> makeChordGroup()
        {
            const auto id = [&](const juce::String& field) { return makeId("chord." + field); };
            auto chord = std::make_unique<juce::AudioProcessorParameterGroup>("chord", "Chord Memory", "|");
            // 0.31.0 (the designer's point 7): the Chord switch alone turns the chord on and off; the knob runs Octave
            // to Custom 3, "Off" no longer one of its choices.
            chord->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(id("on"), "Chord On", false));
            chord->addChild(std::make_unique<Placed<SparedChoice>>(id("type"), "Chord", chordTypeNames(), listTotals::chordType, 0, 0));
            chord->addChild(std::make_unique<Placed<coolsynth::parameters::FloatParameter>>(id("strum"), "Chord Strum", juce::NormalisableRange<float> { -200.0f, 200.0f }, 0.0f,
                                                                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
                                                                                  {
                                                                                      return juce::String(v, 1) + " ms";
                                                                                  })));
            for (int custom = 1; custom <= sv3::chordType::customCount; ++custom)
                for (int i = 1; i <= sv3::learnedIntervalCount; ++i)
                    chord->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(id(customChordNoteField(custom, i)),
                                                                              "Custom " + juce::String(custom) + " Note " + juce::String(i), 0,
                                                                              sv3::maxLearnedInterval, 0));
            chord->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(id("learn"), "Chord Learn", false));
            return chord;
        }

        LfoPointers bindLfoPointers(const RawValues& state, Part part, const juce::String& lfo)
        {
            auto get = [&](const char* field) { return state.getRawParameterValue(lfoParameterId(part, lfo, field)); };
            LfoPointers p;
            p.shape = get("shape");
            p.rate = get("rate");
            p.sync = get("sync");
            p.division = get("division");
            p.phase = get("phase");
            p.retrigger = get("retrigger");
            p.delay = get("delay");
            p.fade = get("fade");
            p.oneShot = get("oneShot");
            p.smooth = get("smooth");
            p.points = get("points");
            for (int i = 0; i < sv3::LfoDrawnShape::mostPoints; ++i)
            {
                const juce::String k(i + 1);
                p.pointX[static_cast<std::size_t>(i)] = get(("point" + k + "X").toRawUTF8());
                p.pointLevel[static_cast<std::size_t>(i)] = get(("point" + k + "Level").toRawUTF8());
                if (i + 1 < sv3::LfoDrawnShape::mostPoints)
                {
                    p.lineBend[static_cast<std::size_t>(i)] = get(("line" + k + "Bend").toRawUTF8());
                    p.lineStep[static_cast<std::size_t>(i)] = get(("line" + k + "Step").toRawUTF8());
                }
            }
            return p;
        }

        float load(const std::atomic<float>* p, float fallback) noexcept { return p != nullptr ? p->load() : fallback; }
        int loadInt(const std::atomic<float>* p, int fallback) noexcept
        {
            return p != nullptr ? static_cast<int>(std::lround(p->load())) : fallback;
        }
    }

    juce::String partPrefix(Part part) { return part == Part::a ? "pA" : "pB"; }

    juce::String envelopeParameterId(Part part, int oneBasedEnvelope, const char* field)
    {
        return partPrefix(part) + ".env" + juce::String(oneBasedEnvelope) + "." + field;
    }

    juce::String voiceParameterId(Part part, const char* field) { return partPrefix(part) + ".voice." + field; }
    juce::String playParameterId(Part part, const char* field) { return partPrefix(part) + ".play." + field; }
    juce::String customChordNoteField(int custom, int oneBasedNote)
    {
        return (custom <= 1 ? juce::String() : "c" + juce::String(custom) + ".") + "n" + juce::String(oneBasedNote);
    }

    juce::String mixParameterId(Part part, const juce::String& field) { return partPrefix(part) + ".mix." + field; }

    const juce::StringArray& mixFields()
    {
        static const juce::StringArray fields { "level", "pan", "transpose", "fine", "keyLow", "keyHigh", "velLow", "velHigh", "fx" };
        return fields;
    }

    juce::String envelopeName(int oneBasedEnvelope)
    {
        return oneBasedEnvelope == 1 ? juce::String("Amp Env") : oneBasedEnvelope == 2 ? juce::String("Filter Env") : "Env " + juce::String(oneBasedEnvelope);
    }

    juce::NormalisableRange<float> layerVolumeRange()
    {
        // The layer fader's feel (D184's cube) over the layer's level: 20 log10(2 p^3) dB, off (-60) where that is -60 or
        // under (p^3 at 0.0005, p about 0.079), +6 at the top (where 20 log10(2) would be 6.02). In doubles; a value
        // within 0.00001 dB of a thousandth of a dB is that thousandth, so 0 dB and a saved "-3.25" come back exactly
        // through the trip to the knob's position and back.
        return { -60.0f, 6.0f,
                 [](float, float, float p)
                 {
                     const double gain = 2.0 * static_cast<double>(p) * p * p;
                     return gain <= 0.001 ? -60.0f : static_cast<float>(std::min(6.0, 20.0 * std::log10(gain)));
                 },
                 [](float, float, float v)
                 {
                     if (v <= -60.0f)
                         return 0.0f;
                     if (v >= 6.0f)
                         return 1.0f;
                     return static_cast<float>(std::cbrt(0.5 * std::pow(10.0, static_cast<double>(v) / 20.0)));
                 },
                 [](float start, float end, float v)
                 {
                     const float within = juce::jlimit(start, end, v);
                     const double thousandth = std::round(static_cast<double>(within) * 1000.0) / 1000.0;
                     return std::abs(static_cast<double>(within) - thousandth) < 1.0e-5 ? static_cast<float>(thousandth) : within;
                 } };
    }

    const juce::StringArray& partModeNames()
    {
        // D190 (was A, Layer, Split, B); "Layer" for "Stack" since 0.34.0 (D664), the panel's word; a bank still
        // writes "stack" (BankFile)
        static const juce::StringArray names { "Layer", "Split", "Velocity" };
        return names;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makePartsGroup()
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("parts", "Parts", "|");
        group->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(makeId(partModeParameterId), "Layer Mode", partModeNames(), 0));
        // Velocity mode (D190): from this velocity up, layer B; over the fade's width A gives way to B.
        group->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(velocitySplitParameterId), "Velocity Split", 2, 127, 64));
        group->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(velocityFadeParameterId), "Velocity Fade", 0, 64, 16));
        // The Layers page (D196): balance, detune and stereo spread between the layers.
        group->addChild(std::make_unique<BalanceParameter>(
            makeId(layerBalanceParameterId), "Layer Balance", juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
            {
                const int percent = juce::roundToInt(100.0f * std::abs(v));
                return percent == 0 ? juce::String("A = B") : (v < 0.0f ? "A " : "B ") + juce::String(percent) + "%";
            })));
        group->addChild(std::make_unique<coolsynth::parameters::FloatParameter>(
            makeId(layerDetuneParameterId), "Layer Detune", juce::NormalisableRange<float>(0.0f, 50.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(v, 1) + " ct"; })));
        group->addChild(std::make_unique<coolsynth::parameters::FloatParameter>(
            makeId(layerSpreadParameterId), "Layer Spread", juce::NormalisableRange<float>(0.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(juce::roundToInt(100.0f * v)) + "%"; })));
        return group;
    }

    const juce::StringArray& chordTypeNames()
    {
        static const juce::StringArray names = []
        {
            juce::StringArray n { "Octave", "Fifth", "Major", "Minor", "Sus2", "Sus4", "Major 7", "Minor 7",
                                  "Dominant 7", "Major 9", "Minor 9", "Minor 11", "Custom 1", "Custom 2", "Custom 3" };
            jassert(n.size() == sv3::chordType::count);
            return n;
        }();
        return names;
    }

    juce::String lfoParameterId(Part part, const juce::String& lfo, const char* field)
    {
        return partPrefix(part) + "." + lfo + "." + field;
    }

    juce::String matrixParameterId(Part part, int oneBasedSlot, const char* field)
    {
        return partPrefix(part) + ".mod" + juce::String(oneBasedSlot) + "." + field;
    }

    juce::String effectRouteParameterId(Part part, int oneBasedRoute, const char* field)
    {
        return partPrefix(part) + ".fx" + juce::String(oneBasedRoute) + "." + field;
    }

    namespace
    {
        /** A code before 0.31.0 in the panel's words: "G1 Param 3" "Source 1 Param 3", "F2 Param 1" "Master Effect 2
            Param 1", "G2 Level" "Source 2 Level", "LFO 1 Rate" "Voice LFO 1 Rate"; else as it was ("Env Follower"). */
        juce::String panelWordsOf(const juce::String& code)
        {
            static const std::map<juce::String, juce::String> whole {
                // the voice's own pitch, level and pan in the standard words (0.43.0; "Amp Pitch" from 0.31.0)
                { "Pitch", "Voice Pitch" }, { "VCA", "Voice Level" }, { "Pan", "Voice Pan" },
                { "LFO 1 Rate", "Voice LFO 1 Rate" }, { "LFO 2 Rate", "Voice LFO 2 Rate" },
                { "Accent", "Voices Accent" }, { "Slide", "Voices Slide" },
                { "Release Velocity", "Rel Velocity" }, { "Note Random", "Random" },
                { "LFO 1", "Voice LFO 1" }, { "LFO 2", "Voice LFO 2" }, { "GLFO 1", "Layer LFO 1" }, { "GLFO 2", "Layer LFO 2" },
                { "Env 1", "Amp Env" }, { "Env 2", "Filter Env" }, // 0.34.0 (D664): the envelopes by their cards' names
                { "Global Env", layerEnvelopeName }, { "Step", "Step Seq" } };
            if (const auto found = whole.find(code); found != whole.end())
                return found->second;
            if (code.startsWith("Env ") && code.endsWith(" Time"))
                return envelopeName(code.substring(4).getIntValue()) + " Times"; // "Amp Env Times", as the Matrix names it
            if (code.length() >= 3 && juce::String("GPIF").containsChar(code[0]) && juce::CharacterFunctions::isDigit(code[1]) && code[2] == ' ')
            {
                const auto kind = code[0] == 'G' ? "Source " : code[0] == 'P' ? "Filter " : code[0] == 'I' ? "Effect " : "Master Effect ";
                return juce::String(kind) + code.substring(1);
            }
            return code;
        }

        juce::StringArray panelWordsOf(const juce::StringArray& codes)
        {
            juce::StringArray n;
            for (const auto& c : codes)
                n.add(panelWordsOf(c));
            return n;
        }
    }

    const juce::StringArray& effectDestinationCodes()
    {
        static const juce::StringArray names = []
        {
            namespace d = sv3::effectDestination;
            juce::StringArray n { "Off" };
            for (int s = 1; s <= d::insertSlots; ++s)
                for (int k = 1; k <= d::perSlot; ++k)
                    n.add("I" + juce::String(s) + " Param " + juce::String(k));
            for (int s = 1; s <= d::masterSlots; ++s)
                for (int k = 1; k <= d::perSlot; ++k)
                    n.add("F" + juce::String(s) + " Param " + juce::String(k));
            jassert(n.size() == d::count);
            return n;
        }();
        return names;
    }

    const juce::StringArray& effectDestinationNames()
    {
        static const juce::StringArray names = panelWordsOf(effectDestinationCodes());
        return names;
    }

    const juce::StringArray& modSourceCodes()
    {
        static const juce::StringArray names = []
        {
            juce::StringArray n { "Off", "Velocity", "Release Velocity", "Key", "Note Random", "Aftertouch", "MPE Pressure",
                                  "MPE Slide", "Drift", "Env 1", "Env 2", "Env 3", "LFO 1", "LFO 2", "GLFO 1", "GLFO 2",
                                  "Global Env", "Step", "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Mod Wheel", "Pitch Bend",
                                  "Expression", "Chaos", "Macro 5", "Macro 6", "Macro 7", "Macro 8",
                                  "Env Follower" }; // 0.27.0, after the rest: a saved choice keeps its meaning
            jassert(n.size() == sv3::ModSources::count);
            return n;
        }();
        return names;
    }

    const juce::StringArray& modSourceNames()
    {
        // 0.31.0: the source strip's names (D405), the host's too: "Voice LFO 1", "Layer LFO 1", "Layer env", "Step Seq"
        static const juce::StringArray names = panelWordsOf(modSourceCodes());
        return names;
    }

    const juce::StringArray& modDestinationNames()
    {
        static const juce::StringArray names = panelWordsOf(modDestinationCodes());
        return names;
    }

    const juce::StringArray& modDestinationCodes()
    {
        static const juce::StringArray names = []
        {
            namespace d = sv3::modDestination;
            juce::StringArray n { "Off", "Pitch", "VCA", "Pan", "LFO 1 Rate", "LFO 2 Rate" };
            for (int g = 1; g <= d::generatorSlots; ++g)
            {
                const juce::String slot = "G" + juce::String(g) + " ";
                n.addArray(juce::StringArray { slot + "Pitch", slot + "Level", slot + "Pan", slot + "Amount" });
                for (int k = 1; k <= d::firstSlotParameters; ++k)
                    n.add(slot + "Param " + juce::String(k));
            }
            for (int p = 1; p <= d::processorSlots; ++p)
                for (int k = 1; k <= d::firstSlotParameters; ++k)
                    n.add("P" + juce::String(p) + " Param " + juce::String(k));
            for (int e = 1; e <= d::envelopeTimes; ++e)
                n.add("Env " + juce::String(e) + " Time");
            // The values a slot gained later, after everything that was there before.
            for (int g = 1; g <= d::generatorSlots; ++g)
                for (int k = d::firstSlotParameters + 1; k <= sv3::maxSlotParameters; ++k)
                    n.add("G" + juce::String(g) + " Param " + juce::String(k));
            for (int p = 1; p <= d::processorSlots; ++p)
                for (int k = d::firstSlotParameters + 1; k <= sv3::maxSlotParameters; ++k)
                    n.add("P" + juce::String(p) + " Param " + juce::String(k));
            // 0.23.0: the layer's Accent amount and Slide time
            n.addArray(juce::StringArray { "Accent", "Slide" });
            // 0.28.0: each source slot's End
            for (int g = 1; g <= d::generatorSlots; ++g)
                n.add("G" + juce::String(g) + " End");
            jassert(n.size() == d::count);
            return n;
        }();
        return names;
    }

    const juce::StringArray& globalEnvelopeFields()
    {
        static const juce::StringArray fields { "delay", "attack", "hold", "decay", "sustain", "release", "attackCurve",
                                                "decayCurve", "releaseCurve", "loop", "sync", "trigger",
                                                "times" }; // D388, its parameter last in the host's list
        return fields;
    }

    const juce::StringArray& stepFields()
    {
        static const juce::StringArray fields { "division", "length", "glide", "retrigger" };
        return fields;
    }

    juce::String globalEnvelopeParameterId(Part part, const char* field) { return partPrefix(part) + ".genv." + field; }
    juce::String stepParameterId(Part part, const juce::String& field) { return partPrefix(part) + ".step." + field; }
    juce::String macroParameterId(int oneBasedMacro) { return "macro" + juce::String(oneBasedMacro); }
    juce::String soundChordParameterId(const juce::String& field) { return "chord." + field; }
    std::unique_ptr<juce::AudioProcessorParameterGroup> makeSoundChordGroup() { return makeChordGroup(); }

    ChordPointers bindChordPointers(juce::AudioProcessorValueTreeState& state) { return bindChordPointers(TreeValues(state)); }

    ChordPointers bindChordPointers(const RawValues& state)
    {
        const auto get = [&](const juce::String& field) { return state.getRawParameterValue(soundChordParameterId(field)); };
        ChordPointers p;
        p.on = get("on");
        p.type = get("type");
        p.strum = get("strum");
        for (int custom = 1; custom <= sv3::chordType::customCount; ++custom)
            for (int i = 0; i < sv3::learnedIntervalCount; ++i)
                p.notes[static_cast<std::size_t>(custom - 1)][static_cast<std::size_t>(i)] = get(customChordNoteField(custom, i + 1));
        p.learn = get("learn");
        return p;
    }

    void readChord(const ChordPointers& pointers, coolsynth::synth::v3::ChordSettings& chord) noexcept
    {
        chord.enabled = load(pointers.on, 0.0f) >= 0.5f;
        chord.type = juce::jlimit(0, sv3::chordType::count - 1, loadInt(pointers.type, 0));
        chord.strumMs = load(pointers.strum, 0.0f);
        for (std::size_t c = 0; c < chord.custom.size(); ++c)
            for (std::size_t i = 0; i < chord.custom[c].size(); ++i)
                chord.custom[c][i] = juce::jlimit(0, sv3::maxLearnedInterval, loadInt(pointers.notes[c][i], 0));
        chord.learn = load(pointers.learn, 0.0f) >= 0.5f;
    }
    juce::String chaosParameterId(Part part) { return partPrefix(part) + ".chaos.rate"; }

    RouteChoiceParameter::RouteChoiceParameter(const juce::ParameterID& id, const juce::String& name, const juce::StringArray& choiceNames,
                                               const juce::StringArray& oldCodes, int total)
        : SparedChoice(id, name, choiceNames, total, 0, 0), codes(oldCodes)
    {
        jassert(codes.size() == choiceNames.size());
    }

    juce::String RouteChoiceParameter::getName(int maximumStringLength) const
    {
        return hostNameOf(paramID, juce::AudioParameterChoice::getName(1024), maximumStringLength);
    }

    juce::String RouteChoiceParameter::textOf(int index) const
    {
        if (! juce::isPositiveAndBelow(index, choices.size()))
            return {};
        const auto& code = codes[index];
        // "P2 Param 1": the slot's setting by its name now, as the host names it ("A Filter 2 Cutoff") without the layer
        if (find && code.length() > 9 && juce::String("GPIF").containsChar(code[0]) && code.substring(2, 9) == " Param ")
        {
            const auto slot = juce::String::charToString(code[0]).toLowerCase() + code.substring(1, 2);
            const auto id = (code[0] == 'F' ? slot : paramID.upToFirstOccurrenceOf(".", false, false) + "." + slot)
                          + ".p" + code.substring(9);
            if (const auto* p = find(id))
            {
                auto text = p->getName(1024);
                if (text.startsWith("A ") || text.startsWith("B "))
                    text = text.substring(2);
                return text;
            }
        }
        return choices[index];
    }

    juce::String RouteChoiceParameter::getText(float normalisedValue, int maximumStringLength) const
    {
        return textOf(placeOf(normalisedValue)).substring(0, maximumStringLength); // a spare by its own name, as SparedChoice
    }

    float RouteChoiceParameter::getValueForText(const juce::String& text) const
    {
        const auto wanted = text.trim();
        for (int i = 0; i < choices.size(); ++i)
            if (textOf(i) == wanted)
                return fractionOfPlace(i);
        // the choice's own words or the code before 0.31.0, in any case and spacing ("filter 2 param 1", "P2 Param 1")
        const auto key = normaliseOptionName(wanted);
        for (const auto* list : { &choices, &codes })
            for (int i = 0; i < list->size(); ++i)
                if (normaliseOptionName((*list)[i]) == key)
                    return fractionOfPlace(i);
        // the voice's targets as 0.31.0 to 0.42.0 named them ("Amp Pitch"): "Voice Pitch" since 0.43.0
        if (key.startsWith("amp") && key.length() > 3)
            for (int i = 0; i < choices.size(); ++i)
                if (choices[i].startsWith("Voice ") && normaliseOptionName(choices[i].substring(6)) == key.substring(3))
                    return fractionOfPlace(i);
        return convertTo0to1(static_cast<float>(juce::jmax(0, choices.indexOf(text)))); // as JUCE's own, which is private
    }

    juce::String routingAmountText(float amount)
    {
        // tenths under 5 %, as the drawing has them (its 0.6 %; a small vibrato of 2.5 % would read 3 % otherwise),
        // without a ".0" on a whole number; whole numbers from 5 % on; never "-0 %"
        const float percent = 100.0f * amount;
        const float tenths = std::round(percent * 10.0f) / 10.0f;
        if (std::abs(tenths) < 0.05f)
            return "0 %";
        if (std::abs(tenths) < 5.0f && std::abs(tenths - std::round(tenths)) > 0.01f)
            return juce::String(tenths, 1) + " %";
        return juce::String(juce::roundToInt(tenths)) + " %";
    }

    juce::String pitchAmountText(float amount)
    {
        // tenths where whole numbers say too little: under 5 ct and on the semitones, without a ".0"; never "-0 st"
        const auto number = [](float tenths)
        {
            return std::abs(tenths - std::round(tenths)) > 0.01f ? juce::String(tenths, 1) : juce::String(juce::roundToInt(tenths));
        };
        const float semitones = sv3::matrixPitchSemitones * amount, cents = 100.0f * semitones;
        if (std::abs(cents) < 0.05f)
            return "0 st";
        if (std::abs(cents) < 4.95f)
            return number(std::round(cents * 10.0f) / 10.0f) + " ct";
        if (std::abs(cents) < 99.5f)
            return juce::String(juce::roundToInt(cents)) + " ct";
        return number(std::round(semitones * 10.0f) / 10.0f) + " st";
    }

    const juce::StringArray& modCurveNames()
    {
        static const juce::StringArray names { "Linear", "Unipolar", "Exponential", "Logarithmic", "S-Curve", "Quantized" };
        return names;
    }

    const juce::StringArray& lfoFields()
    {
        static const juce::StringArray fields { "shape", "rate", "sync", "division", "phase", "retrigger", "delay", "fade", "oneShot" };
        return fields;
    }

    bool isPartParameterId(juce::StringRef parameterId) noexcept
    {
        const juce::String id(parameterId);
        return id.startsWith("pA.") || id.startsWith("pB.");
    }

    MacroParameter::MacroParameter(const juce::ParameterID& parameterId, const juce::String& fixedName, juce::String layerPrefix)
        : coolsynth::parameters::FloatParameter(parameterId, fixedName, juce::NormalisableRange<float>(0.0f, 1.0f), ownStart,
                                                percentAttributes()),
          prefix(std::move(layerPrefix))
    {
    }

    float MacroParameter::getDefaultValue() const
    {
        if (auto* t = target())
            return t->getDefaultValue();
        return ownDefaultValue();
    }

    bool MacroParameter::setSoundName(const juce::String& given)
    {
        const auto trimmed = given.trim();
        const juce::SpinLock::ScopedLockType lock(nameLock);
        if (trimmed == soundName)
            return false;
        soundName = trimmed;
        return true;
    }

    juce::String MacroParameter::getName(int maximumStringLength) const
    {
        juce::String named;
        {
            const juce::SpinLock::ScopedLockType lock(nameLock);
            named = soundName;
        }
        if (named.isEmpty())
            return coolsynth::parameters::FloatParameter::getName(maximumStringLength);
        return (prefix + named).substring(0, maximumStringLength);
    }

    float MacroParameter::getValue() const
    {
        // a pin or a default (WP31): the write waiting to be handed on, else the setting's own value
        if (auto* t = target())
        {
            const float waiting = pending();
            return std::isnan(waiting) ? t->getValue() : waiting;
        }
        return convertTo0to1(get());
    }

    juce::String MacroParameter::getText(float normalised, int maximumStringLength) const
    {
        if (auto* t = target())
            return t->getText(normalised, maximumStringLength); // "1.69 kHz", "Saw": the setting's own words
        return juce::String(static_cast<int>(std::round(convertFrom0to1(normalised) * 100.0f))) + " %"; // percentAttributes'
    }

    float MacroParameter::getValueForText(const juce::String& text) const
    {
        if (auto* t = target())
            return t->getValueForText(text);
        return coolsynth::parameters::FloatParameter::getValueForText(text);
    }

    std::unique_ptr<juce::AudioParameterFloat> makeMacroParameter(int oneBasedMacro)
    {
        // "1 Bite": the number stays, as in Surge XT's macros, so a host's lane is still known when the sound changes.
        // The sound's, so no layer's letter (D380); "1 Warmth" in a host (D390).
        return std::make_unique<MacroParameter>(makeId(macroParameterId(oneBasedMacro)),
                                                "Macro " + juce::String(oneBasedMacro),
                                                juce::String(oneBasedMacro) + " ");
    }

    float ownDefaultOf(const juce::RangedAudioParameter& p)
    {
        if (auto* knob = dynamic_cast<const MacroParameter*>(&p))
            return knob->ownDefaultValue();
        return p.getDefaultValue();
    }

    std::unique_ptr<juce::AudioParameterFloat> makeGlideParameter(Part part)
    {
        return floatParameter(voiceParameterId(part, "glide"), juce::String(part == Part::a ? "A" : "B") + " Glide",
                              squaredRange(0.0f, 5000.0f), 0.0f, msAttributes());
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makePartGroup(Part part, bool withControls)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part), part == Part::a ? "Layer A" : "Layer B", "|");

        for (int i = 1; i <= partGeneratorSlots; ++i)
            group->addChild(makeSlotGroup({ part, SlotKind::generator, i }, sv3::GeneratorSlot::typeTable(),
                                          "Source " + juce::String(i),
                                          i == 1 && part == Part::a ? sv3::generatorType::va : sv3::generatorType::off)); // layer B starts empty (D190)
        for (int i = 1; i <= partProcessorSlots; ++i)
            group->addChild(makeSlotGroup({ part, SlotKind::processor, i }, sv3::ProcessorSlot::typeTable(),
                                          "Filter " + juce::String(i),
                                          i == 1 && part == Part::a ? sv3::processorType::ladder : sv3::processorType::off));
        for (int i = 1; i <= partEnvelopes; ++i)
            group->addChild(makeEnvelopeGroup(part, i));
        for (int i = 1; i <= partLocalLfos; ++i)
            group->addChild(makeLfoGroup(part, "lfo" + juce::String(i), "Voice LFO " + juce::String(i), false));
        for (int i = 1; i <= partGlobalLfos; ++i)
            group->addChild(makeLfoGroup(part, "glfo" + juce::String(i), "Layer LFO " + juce::String(i), true));
        group->addChild(makeMatrixGroup(part));
        group->addChild(makeEffectRouteGroup(part));
        group->addChild(makeGlobalModulatorGroups(part));

        auto voice = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".voice", "Voice", "|");
        // Env 2's amount, "Env Amount" (0.34.0, D664; "EG Int" before); Velocity to Cutoff opens every Ladder, SVF and
        // Diode of the layer since 0.34.0 (it moved Filter 1's first setting whatever its type before)
        voice->addChild(floatParameter(voiceParameterId(part, "env2ToP1"), envAmountName, { -1.0f, 1.0f }, 0.2f, percentAttributes()));
        voice->addChild(floatParameter(voiceParameterId(part, "velToP1"), "Velocity to Cutoff", { -1.0f, 1.0f }, 0.0f, percentAttributes()));
        if (withControls)
            voice->addChild(makeGlideParameter(part));
        voice->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(makeId(voiceParameterId(part, "glideMode")), "Glide Mode",
                                                                    juce::StringArray { "Time", "Rate" }, 0));
        voice->addChild(floatParameter(voiceParameterId(part, "glideDown"), "Glide Down", { 0.25f, 4.0f }, 1.0f,
                                       juce::AudioParameterFloatAttributes()));
        voice->addChild(floatParameter(voiceParameterId(part, "drift"), "Drift", { 0.0f, 25.0f }, 0.0f, centsAttributes()));
        voice->addChild(floatParameter(voiceParameterId(part, "wheelToLfo1"), "Voice LFO 1 Wheel", { 0.0f, 1.0f }, 0.0f, percentAttributes()));
        group->addChild(std::move(voice));

        auto play = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".play", "Play", "|");
        play->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(makeId(playParameterId(part, "mode")), "Play Mode",
                                                                    juce::StringArray { "Poly", "Mono", "Legato", "Unison", "Kit" }, 0));
        play->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(makeId(playParameterId(part, "priority")), "Key Priority",
                                                                    juce::StringArray { "Last", "Low", "High" }, 0));
        play->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(playParameterId(part, "voices")), "Voices", 1,
                                                                 sv3::Part::maxVoices, sv3::Part::maxVoices));
        play->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(playParameterId(part, "unison")), "Unison Voices", 2,
                                                                 sv3::Part::maxUnisonVoices, 4));
        play->addChild(floatParameter(playParameterId(part, "unisonDetune"), "Unison Detune", { 0.0f, 100.0f }, 15.0f, centsAttributes()));
        play->addChild(floatParameter(playParameterId(part, "unisonSpread"), "Unison Spread", { 0.0f, 1.0f }, 0.7f, percentAttributes()));
        play->addChild(floatParameter(playParameterId(part, "voiceSpread"), "Voice Spread", { 0.0f, 1.0f }, 0.0f, percentAttributes()));
        play->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(playParameterId(part, "bendRange")), "Bend Range", 0, 24, 2));
        play->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(playParameterId(part, "glideLegato")), "Glide Legato Only", false));
        group->addChild(std::move(play));

        // Split by default at middle C: part A below it, part B from it upwards. Layer ignores the key range.
        const bool lower = part == Part::a;
        // The layer's own settings in the host's list as "A Layer Volume, A Layer Pan, A Layer Transpose, A Layer Fine"
        // (0.34.0, D664; "Amp Level, Amp Pan, Amp Pitch" before, which the Matrix's voice targets are called).
        auto mix = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".mix", "Layer Mix", "|");
        // The layer's one volume (0.34.0, D664): the layer fader moves it, with the fader's feel (layerVolumeRange)
        mix->addChild(floatParameter(mixParameterId(part, "level"), "Layer Volume", layerVolumeRange(), 0.0f,
                                     juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
                                     {
                                         return v <= -60.0f ? juce::String("off") : juce::String(std::abs(v) < 0.05f ? 0.0f : v, 1) + " dB";
                                     })));
        // two decimals, as the window drawing's Amp card has it ("0.00"; WP06)
        mix->addChild(floatParameter(mixParameterId(part, "pan"), "Layer Pan", { -1.0f, 1.0f }, 0.0f,
                                     juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return panText(v); })));
        mix->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(mixParameterId(part, "transpose")), "Layer Transpose", -36, 36, 0));
        mix->addChild(floatParameter(mixParameterId(part, "fine"), "Layer Fine", { -100.0f, 100.0f }, 0.0f, centsAttributes()));
        mix->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(mixParameterId(part, "keyLow")), "Key Low", 0, 127, lower ? 0 : 60));
        mix->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(mixParameterId(part, "keyHigh")), "Key High", 0, 127, lower ? 59 : 127));
        mix->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(mixParameterId(part, "velLow")), "Velocity Low", 1, 127, 1));
        mix->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(mixParameterId(part, "velHigh")), "Velocity High", 1, 127, 127));
        mix->addChild(floatParameter(mixParameterId(part, "fx"), "Layer Effects", { 0.0f, 1.0f }, 1.0f, percentAttributes()));
        group->addChild(std::move(mix));

        for (int i = 1; i <= partInsertSlots; ++i)
            group->addChild(makeSlotGroup({ part, SlotKind::insert, i }, sv3::insertTypeTable(), "Effect " + juce::String(i),
                                          sv3::insertType::off));

        return group;
    }

    namespace
    {
        /** One envelope's Times (D382, D388): 1/16 to 16, even in octaves so 1 sits in the middle of the knob; one
            matrix route at full (4 octaves) on top of either end reaches the engine's clamp of 1/256 to 256. Exact at
            1: log2 and exp2 of 1 are 0 and 1, so a sound that does not name Times plays bit for bit as before. */
        std::unique_ptr<juce::AudioParameterFloat> timesParameter(const juce::String& id, const juce::String& name)
        {
            static constexpr float octaves = 4.0f;
            const juce::NormalisableRange<float> range { 1.0f / 16.0f, 16.0f,
                [](float, float, float proportion) { return std::exp2(octaves * (2.0f * proportion - 1.0f)); },
                [](float, float, float value) { return (std::log2(value) / octaves + 1.0f) * 0.5f; },
                [](float start, float end, float value) { return juce::jlimit(start, end, value); } };
            return std::make_unique<Placed<TimesParameter>>(makeId(id), name, range, 1.0f,
                                                    juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                                                        [](float v, int) { return timesText(v); }));
        }
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeEnvelopeTimesGroup(Part part)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".times",
                                                                          part == Part::a ? "Layer A Times" : "Layer B Times", "|");
        for (int envelope = 1; envelope <= partEnvelopes; ++envelope)
            group->addChild(timesParameter(envelopeParameterId(part, envelope, "times"), envelopeName(envelope) + " Times"));
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeGlobalEnvelopeTimesGroup(Part part)
    {
        // Named like the layer's Layer Env group and its settings.
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>(partPrefix(part) + ".genvTimes",
                                                                          (part == Part::a ? "Layer A " : "Layer B ") + juce::String(layerEnvelopeName), "|");
        group->addChild(timesParameter(globalEnvelopeParameterId(part, "times"), juce::String(layerEnvelopeName) + " Times"));
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeSlotSwitchesGroup()
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("slotsOn", "Slots On", "|");
        for (const auto part : { Part::a, Part::b })
        {
            for (int i = 1; i <= partGeneratorSlots; ++i)
                group->addChild(makeSlotSwitch({ part, SlotKind::generator, i }));
            for (int i = 1; i <= partProcessorSlots; ++i)
                group->addChild(makeSlotSwitch({ part, SlotKind::processor, i }));
            for (int i = 1; i <= partInsertSlots; ++i)
                group->addChild(makeSlotSwitch({ part, SlotKind::insert, i }));
        }
        for (int i = 1; i <= masterEffectSlots; ++i)
            group->addChild(makeSlotSwitch({ Part::a, SlotKind::master, i }));
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeNormalizeGroup()
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("slotsNorm", "Normalize", "|");
        for (const auto part : { Part::a, Part::b })
            for (int i = 1; i <= partGeneratorSlots; ++i)
                group->addChild(makeSlotNormalize({ part, SlotKind::generator, i }));
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeOwnRecordingsGroup()
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("slotsOwnRecordings", "Own Recordings", "|");
        for (const auto part : { Part::a, Part::b })
            for (int i = 1; i <= partGeneratorSlots; ++i)
            {
                group->addChild(makeSlotTune({ part, SlotKind::generator, i }));
                group->addChild(makeSlotFiles({ part, SlotKind::generator, i }));
            }
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeSampleEndGroup()
    {
        // 0.28.0: every source slot's End, at the very end of the list so nothing before it moves; a state without them
        // loads them at 100 %, the sound it had
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("slotsEnd", "Sample End", "|");
        for (const auto part : { Part::a, Part::b })
            for (int i = 1; i <= partGeneratorSlots; ++i)
                group->addChild(makeSlotEnd({ part, SlotKind::generator, i }));
        return group;
    }

    juce::String followerParameterId(Part part, const char* field) { return partPrefix(part) + ".follow." + field; }

    const juce::StringArray& followerInputNames()
    {
        static const juce::StringArray names { "This layer", "Other layer" };
        return names;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeFollowerGroup()
    {
        // 0.27.0: each layer's envelope follower, at the very end of the list so nothing before it moves; a state without
        // them loads them at their defaults, and nothing reads a follower in it
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("follower", "Env Follower", "|");
        const sv3::FollowerSettings d;
        for (const auto part : { Part::a, Part::b })
        {
            group->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(makeId(followerParameterId(part, "input")), "Env Follower Input",
                                                                                  followerInputNames(), d.input));
            group->addChild(floatParameter(followerParameterId(part, "attack"), "Env Follower Attack", logRange(0.1f, 1000.0f), 1000.0f * d.attackSeconds, msAttributes()));
            group->addChild(floatParameter(followerParameterId(part, "release"), "Env Follower Release", logRange(1.0f, 5000.0f), 1000.0f * d.releaseSeconds, msAttributes()));
            group->addChild(floatParameter(followerParameterId(part, "gain"), "Env Follower Gain", { -24.0f, 24.0f }, d.gainDb,
                                           juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int)
                                           {
                                               return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB";
                                           })));
        }
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeEgTargetWheelGroup()
    {
        // 0.19.0 (D582): the designer's two engine controls. Last, so no parameter before them moves in the host's list
        // (as D382, D390, D446, WP16); a state without them loads them at Cutoff and 0, today's sound. Target's choices
        // are saved by their place. 0.31.0 (the designer's point 8): three, Cutoff (every filter), Pitch (every source)
        // and both; Pitch 2 and Cutoff + Pitch 2 went, an older state converted on load (SynthAudioProcessor). The panel
        // shows the third as "C + P".
        // 0.34.0 (D664): "Filter Env Target", the envelope's name ("EG Target" before)
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("egTargetWheel", "Filter Env Target and Wheel", "|");
        for (const auto part : { Part::a, Part::b })
        {
            group->addChild(std::make_unique<Placed<juce::AudioParameterChoice>>(makeId(voiceParameterId(part, "env2Target")), "Filter Env Target",
                                                                          juce::StringArray { "Cutoff", "Pitch", "Cutoff + Pitch" }, 0));
            group->addChild(floatParameter(voiceParameterId(part, "wheelToGlfo1"), "Layer LFO 1 Wheel", { 0.0f, 1.0f }, 0.0f, percentAttributes()));
        }
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeAccentSlideGroup()
    {
        // 0.20.0 (D588): each layer's Accent, Accent Threshold and Slide. Last, so no parameter before them moves in the
        // host's list; a state without them loads them at 0 %, 100 and 0 ms: Accent and Slide off, today's sound
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("accentSlide", "Accent and Slide", "|");
        for (const auto part : { Part::a, Part::b })
        {
            group->addChild(floatParameter(voiceParameterId(part, "accent"), "Accent", { 0.0f, 1.0f }, 0.0f, percentAttributes()));
            group->addChild(std::make_unique<Placed<juce::AudioParameterInt>>(makeId(voiceParameterId(part, "accentThreshold")),
                                                                         "Accent Threshold", 1, 127, 100));
            group->addChild(floatParameter(voiceParameterId(part, "slide"), "Slide", squaredRange(0.0f, 500.0f), 0.0f, msAttributes()));
        }
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeStepAccentGroup()
    {
        // 0.23.0: each layer's step sequencer's accent per step. Last, so no parameter before them moves in the host's
        // list; a state without them loads them off, today's sound
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("stepAccents", "Step Accents", "|");
        for (const auto part : { Part::a, Part::b })
            for (int i = 1; i <= sv3::stepCount; ++i)
                group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(stepParameterId(part, "accent" + juce::String(i))),
                                                                           "Step " + juce::String(i) + " Accent", false));
        return group;
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeRoutingBypassGroup()
    {
        // WP16 (D464): each matrix row and effect route kept but moving nothing; a state without them (0.9.0's) loads
        // them off. Last, so no parameter before them moves in the host's list (as D382, D390, D446)
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("routingsBypass", "Bypass", "|");
        for (const auto part : { Part::a, Part::b })
        {
            const juce::String layer = part == Part::a ? "A " : "B ";
            for (int i = 1; i <= sv3::matrixSlotCount; ++i)
                group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(matrixParameterId(part, i, "bypass")),
                                                                           layer + "Mod " + juce::String(i) + " Bypass", false));
            for (int i = 1; i <= sv3::effectRouteCount; ++i)
                group->addChild(std::make_unique<Placed<juce::AudioParameterBool>>(makeId(effectRouteParameterId(part, i, "bypass")),
                                                                           layer + "FX Route " + juce::String(i) + " Bypass", false));
        }
        return group;
    }

    PartParameterPointers bindPartPointers(juce::AudioProcessorValueTreeState& state, Part part)
    {
        return bindPartPointers(TreeValues(state), part);
    }

    PartParameterPointers bindPartPointers(const RawValues& state, Part part)
    {
        PartParameterPointers p;
        for (int i = 0; i < partGeneratorSlots; ++i)
            p.generators[static_cast<std::size_t>(i)] = bindSlotPointers(state, { part, SlotKind::generator, i + 1 });
        for (int i = 0; i < partProcessorSlots; ++i)
            p.processors[static_cast<std::size_t>(i)] = bindSlotPointers(state, { part, SlotKind::processor, i + 1 });
        for (int i = 0; i < partInsertSlots; ++i)
            p.inserts[static_cast<std::size_t>(i)] = bindSlotPointers(state, { part, SlotKind::insert, i + 1 });

        for (int i = 0; i < partEnvelopes; ++i)
        {
            auto& e = p.envelopes[static_cast<std::size_t>(i)];
            auto get = [&](const char* field) { return state.getRawParameterValue(envelopeParameterId(part, i + 1, field)); };
            e.delay = get("delay");
            e.attack = get("attack");
            e.hold = get("hold");
            e.decay = get("decay");
            e.sustain = get("sustain");
            e.release = get("release");
            e.attackCurve = get("attackCurve");
            e.decayCurve = get("decayCurve");
            e.releaseCurve = get("releaseCurve");
            e.velocity = get("velocity");
            e.keyTime = get("keyTime");
            e.loop = get("loop");
            e.oneShot = get("oneShot");
            e.times = get("times");
        }

        for (int i = 0; i < partLocalLfos; ++i)
            p.lfos[static_cast<std::size_t>(i)] = bindLfoPointers(state, part, "lfo" + juce::String(i + 1));
        for (int i = 0; i < partGlobalLfos; ++i)
            p.globalLfos[static_cast<std::size_t>(i)] = bindLfoPointers(state, part, "glfo" + juce::String(i + 1));
        p.wheelToLfo1 = state.getRawParameterValue(voiceParameterId(part, "wheelToLfo1"));
        {
            auto& g = p.global;
            auto get = [&](const char* field) { return state.getRawParameterValue(globalEnvelopeParameterId(part, field)); };
            g.envelope.delay = get("delay");
            g.envelope.attack = get("attack");
            g.envelope.hold = get("hold");
            g.envelope.decay = get("decay");
            g.envelope.sustain = get("sustain");
            g.envelope.release = get("release");
            g.envelope.attackCurve = get("attackCurve");
            g.envelope.decayCurve = get("decayCurve");
            g.envelope.releaseCurve = get("releaseCurve");
            g.envelope.loop = get("loop");
            g.envelope.times = get("times");
            g.envelopeSync = get("sync");
            g.envelopeTrigger = get("trigger");
            for (int i = 0; i < sv3::stepCount; ++i)
            {
                g.stepValues[static_cast<std::size_t>(i)] = state.getRawParameterValue(stepParameterId(part, "s" + juce::String(i + 1)));
                g.stepSlides[static_cast<std::size_t>(i)] = state.getRawParameterValue(stepParameterId(part, "slide" + juce::String(i + 1)));
                g.stepAccents[static_cast<std::size_t>(i)] = state.getRawParameterValue(stepParameterId(part, "accent" + juce::String(i + 1)));
            }
            g.stepDivision = state.getRawParameterValue(stepParameterId(part, "division"));
            g.stepLength = state.getRawParameterValue(stepParameterId(part, "length"));
            g.stepGlide = state.getRawParameterValue(stepParameterId(part, "glide"));
            g.stepRetrigger = state.getRawParameterValue(stepParameterId(part, "retrigger"));
            g.chaosRate = state.getRawParameterValue(chaosParameterId(part));
            g.followInput = state.getRawParameterValue(followerParameterId(part, "input"));
            g.followAttack = state.getRawParameterValue(followerParameterId(part, "attack"));
            g.followRelease = state.getRawParameterValue(followerParameterId(part, "release"));
            g.followGain = state.getRawParameterValue(followerParameterId(part, "gain"));
        }

        for (int i = 0; i < sv3::matrixSlotCount; ++i)
        {
            auto& m = p.matrix[static_cast<std::size_t>(i)];
            auto get = [&](const char* field) { return state.getRawParameterValue(matrixParameterId(part, i + 1, field)); };
            m.source = get("src");
            m.destination = get("dst");
            m.amount = get("amount");
            m.via = get("via");
            m.curve = get("curve");
            m.bypass = get("bypass");
        }

        for (int i = 0; i < sv3::effectRouteCount; ++i)
        {
            auto& m = p.effectRoutes[static_cast<std::size_t>(i)];
            auto get = [&](const char* field) { return state.getRawParameterValue(effectRouteParameterId(part, i + 1, field)); };
            m.source = get("src");
            m.destination = get("dst");
            m.amount = get("amount");
            m.via = get("via");
            m.curve = get("curve");
            m.bypass = get("bypass");
        }

        p.env2ToP1 = state.getRawParameterValue(voiceParameterId(part, "env2ToP1"));
        p.env2Target = state.getRawParameterValue(voiceParameterId(part, "env2Target"));
        p.wheelToGlfo1 = state.getRawParameterValue(voiceParameterId(part, "wheelToGlfo1"));
        p.accent = state.getRawParameterValue(voiceParameterId(part, "accent"));
        p.accentThreshold = state.getRawParameterValue(voiceParameterId(part, "accentThreshold"));
        p.slide = state.getRawParameterValue(voiceParameterId(part, "slide"));
        p.velToP1 = state.getRawParameterValue(voiceParameterId(part, "velToP1"));
        p.glide = state.getRawParameterValue(voiceParameterId(part, "glide"));
        p.glideMode = state.getRawParameterValue(voiceParameterId(part, "glideMode"));
        p.glideDown = state.getRawParameterValue(voiceParameterId(part, "glideDown"));
        p.drift = state.getRawParameterValue(voiceParameterId(part, "drift"));
        p.mode = state.getRawParameterValue(playParameterId(part, "mode"));
        p.priority = state.getRawParameterValue(playParameterId(part, "priority"));
        p.voices = state.getRawParameterValue(playParameterId(part, "voices"));
        p.unison = state.getRawParameterValue(playParameterId(part, "unison"));
        p.unisonDetune = state.getRawParameterValue(playParameterId(part, "unisonDetune"));
        p.unisonSpread = state.getRawParameterValue(playParameterId(part, "unisonSpread"));
        p.voiceSpread = state.getRawParameterValue(playParameterId(part, "voiceSpread"));
        p.bendRange = state.getRawParameterValue(playParameterId(part, "bendRange"));
        p.glideLegato = state.getRawParameterValue(playParameterId(part, "glideLegato"));
        p.mix.level = state.getRawParameterValue(mixParameterId(part, "level"));
        p.mix.pan = state.getRawParameterValue(mixParameterId(part, "pan"));
        p.mix.transpose = state.getRawParameterValue(mixParameterId(part, "transpose"));
        p.mix.fine = state.getRawParameterValue(mixParameterId(part, "fine"));
        p.mix.keyLow = state.getRawParameterValue(mixParameterId(part, "keyLow"));
        p.mix.keyHigh = state.getRawParameterValue(mixParameterId(part, "keyHigh"));
        p.mix.velLow = state.getRawParameterValue(mixParameterId(part, "velLow"));
        p.mix.velHigh = state.getRawParameterValue(mixParameterId(part, "velHigh"));
        p.mix.fx = state.getRawParameterValue(mixParameterId(part, "fx"));
        return p;
    }

    void readPartSettings(const PartParameterPointers& pointers, coolsynth::synth::v3::PartSettings& settings) noexcept
    {
        for (std::size_t i = 0; i < settings.voice.generators.size(); ++i)
        {
            const auto t = readSlotTargets(pointers.generators[i]);
            auto& g = settings.voice.generators[i];
            // a source type that left (D590), set by a host's automation of the Type lane: the slot plays as Off
            g.type = isRetiredSourceType(t.typeIndex) ? coolsynth::synth::v3::generatorType::off : t.typeIndex;
            g.p = t.twelve();
            g.level = t.level;
            g.pan = t.pan;
            g.pitchSemitones = t.pitchSemitones;
            g.keyTrack = t.keyTrack;
            g.combine = t.combine;
            g.combineAmount = t.amount;
            g.on = t.on;
        }

        for (std::size_t i = 0; i < settings.voice.processors.size(); ++i)
        {
            const auto t = readSlotTargets(pointers.processors[i]);
            settings.voice.processors[i].type = t.typeIndex;
            settings.voice.processors[i].p = t.twelve();
            settings.voice.processors[i].on = t.on;
        }

        for (std::size_t i = 0; i < settings.voice.envelopes.size(); ++i)
        {
            const auto& e = pointers.envelopes[i];
            auto& out = settings.voice.envelopes[i];
            out.delay = 0.001f * load(e.delay, 0.0f);
            out.attack = 0.001f * load(e.attack, 2.0f);
            out.hold = 0.001f * load(e.hold, 0.0f);
            out.decay = 0.001f * load(e.decay, 300.0f);
            out.sustain = load(e.sustain, 1.0f);
            out.release = 0.001f * load(e.release, 300.0f);
            out.attackCurve = load(e.attackCurve, -0.3f);
            out.decayCurve = load(e.decayCurve, -0.6f);
            out.releaseCurve = load(e.releaseCurve, -0.6f);
            out.velocitySensitivity = load(e.velocity, 0.0f);
            out.keyTimeTracking = load(e.keyTime, 0.0f);
            out.loop = load(e.loop, 0.0f) >= 0.5f;
            out.oneShot = load(e.oneShot, 0.0f) >= 0.5f;
            out.times = load(e.times, 1.0f);
        }

        auto readLfo = [](const LfoPointers& l, bool global)
        {
            sv3::LfoSettings s;
            s.shape = static_cast<sv3::LfoShape>(juce::jlimit(0, sv3::lfoShapeCount - 1, loadInt(l.shape, 0)));
            s.rateHz = load(l.rate, 2.0f);
            s.sync = load(l.sync, global ? 1.0f : 0.0f) >= 0.5f;
            s.division = juce::jlimit(0, static_cast<int>(sv3::lfoDivisions.size()) - 1, loadInt(l.division, sv3::lfoDefaultDivision));
            s.startPhase = load(l.phase, 0.0f) / 360.0f;
            s.retrigger = load(l.retrigger, global ? 0.0f : 1.0f) >= 0.5f;
            s.delaySeconds = 0.001f * load(l.delay, 0.0f);
            s.fadeSeconds = 0.001f * load(l.fade, 0.0f);
            s.oneShot = load(l.oneShot, 0.0f) >= 0.5f;
            if (s.shape == sv3::LfoShape::drawn) // 0.33.0: its points, read only while drawn
            {
                auto& d = s.drawn;
                d.points = loadInt(l.points, d.points);
                d.smooth = load(l.smooth, 0.0f);
                for (std::size_t i = 0; i < d.x.size(); ++i)
                {
                    d.x[i] = load(l.pointX[i], d.x[i]);
                    d.level[i] = load(l.pointLevel[i], d.level[i]);
                }
                for (std::size_t i = 0; i < d.bend.size(); ++i)
                {
                    d.bend[i] = load(l.lineBend[i], 0.0f);
                    d.step[i] = load(l.lineStep[i], 0.0f) >= 0.5f;
                }
                sv3::prepareDrawn(d);
            }
            return s;
        };
        for (std::size_t i = 0; i < settings.voice.lfos.size(); ++i)
            settings.voice.lfos[i] = readLfo(pointers.lfos[i], false);
        for (std::size_t i = 0; i < settings.globalLfos.size(); ++i)
            settings.globalLfos[i] = readLfo(pointers.globalLfos[i], true);
        settings.voice.wheelToLfo1 = load(pointers.wheelToLfo1, 0.0f);

        {
            const auto& g = pointers.global;
            auto& out = settings.globalEnvelope;
            out.delay = 0.001f * load(g.envelope.delay, 0.0f);
            out.attack = 0.001f * load(g.envelope.attack, 1000.0f);
            out.hold = 0.001f * load(g.envelope.hold, 0.0f);
            out.decay = 0.001f * load(g.envelope.decay, 1000.0f);
            out.sustain = load(g.envelope.sustain, 1.0f);
            out.release = 0.001f * load(g.envelope.release, 1000.0f);
            out.attackCurve = load(g.envelope.attackCurve, 0.0f);
            out.decayCurve = load(g.envelope.decayCurve, -0.6f);
            out.releaseCurve = load(g.envelope.releaseCurve, -0.6f);
            out.loop = load(g.envelope.loop, 0.0f) >= 0.5f;
            out.times = load(g.envelope.times, 1.0f);
            out.velocitySensitivity = 0.0f;
            out.keyTimeTracking = 0.0f;
            settings.globalEnvelopeSync = load(g.envelopeSync, 0.0f) >= 0.5f;
            settings.globalEnvelopeTrigger = static_cast<sv3::GenvTrigger>(juce::jlimit(0, 1, loadInt(g.envelopeTrigger, 0)));
            for (std::size_t i = 0; i < settings.step.values.size(); ++i)
            {
                settings.step.values[i] = load(g.stepValues[i], 0.0f);
                settings.step.slides[i] = load(g.stepSlides[i], 0.0f) >= 0.5f;
                settings.step.accents[i] = load(g.stepAccents[i], 0.0f) >= 0.5f; // 0.23.0
            }
            settings.step.division = juce::jlimit(0, static_cast<int>(sv3::lfoDivisions.size()) - 1, loadInt(g.stepDivision, sv3::stepDefaultDivision));
            settings.step.length = juce::jlimit(1, sv3::stepCount, loadInt(g.stepLength, sv3::stepCount));
            settings.step.glide = load(g.stepGlide, 0.5f);
            settings.step.retrigger = load(g.stepRetrigger, 1.0f) >= 0.5f;
            settings.chaosRateHz = load(g.chaosRate, 0.5f);
            const sv3::FollowerSettings d; // 0.27.0
            settings.follower.input = juce::jlimit(0, 1, loadInt(g.followInput, d.input));
            settings.follower.attackSeconds = 0.001f * load(g.followAttack, 1000.0f * d.attackSeconds);
            settings.follower.releaseSeconds = 0.001f * load(g.followRelease, 1000.0f * d.releaseSeconds);
            settings.follower.gainDb = load(g.followGain, d.gainDb);
        }

        settings.voice.matrix = {};
        for (const auto& m : pointers.matrix)
        {
            sv3::MatrixSlot slot;
            slot.source = static_cast<sv3::ModSource>(juce::jlimit(0, sv3::ModSources::count - 1, loadInt(m.source, 0)));
            slot.destination = juce::jlimit(0, sv3::modDestination::count - 1, loadInt(m.destination, 0));
            slot.amount = load(m.bypass, 0.0f) >= 0.5f ? 0.0f : load(m.amount, 0.0f); // bypassed: it moves nothing (WP16)
            slot.via = static_cast<sv3::ModSource>(juce::jlimit(0, sv3::ModSources::count - 1, loadInt(m.via, 0)));
            slot.curve = static_cast<sv3::ModCurve>(juce::jlimit(0, sv3::modCurveCount - 1, loadInt(m.curve, 0)));
            settings.voice.matrix.add(slot);
        }

        for (std::size_t i = 0; i < settings.effectRoutes.size(); ++i)
        {
            const auto& m = pointers.effectRoutes[i];
            auto& route = settings.effectRoutes[i];
            route.source = static_cast<sv3::ModSource>(juce::jlimit(0, sv3::ModSources::count - 1, loadInt(m.source, 0)));
            route.destination = juce::jlimit(0, sv3::effectDestination::count - 1, loadInt(m.destination, 0));
            route.amount = load(m.bypass, 0.0f) >= 0.5f ? 0.0f : load(m.amount, 0.0f); // bypassed: it moves nothing (WP16)
            route.via = static_cast<sv3::ModSource>(juce::jlimit(0, sv3::ModSources::count - 1, loadInt(m.via, 0)));
            route.curve = static_cast<sv3::ModCurve>(juce::jlimit(0, sv3::modCurveCount - 1, loadInt(m.curve, 0)));
        }

        settings.voice.env2ToP1 = load(pointers.env2ToP1, 0.0f);
        settings.voice.env2Target = juce::jlimit(0, sv3::env2Target::count - 1, loadInt(pointers.env2Target, 0)); // D582
        settings.voice.wheelToGlfo1 = load(pointers.wheelToGlfo1, 0.0f);
        settings.voice.accentAmount = juce::jlimit(0.0f, 1.0f, load(pointers.accent, 0.0f)); // D588
        settings.voice.accentThreshold = juce::jlimit(1.0f, 127.0f, load(pointers.accentThreshold, 100.0f)) / 127.0f;
        settings.voice.slideSeconds = 0.001f * load(pointers.slide, 0.0f);
        settings.voice.velocityToP1 = load(pointers.velToP1, 0.0f);
        settings.voice.glideSeconds = 0.001f * load(pointers.glide, 0.0f);
        settings.voice.glideByRate = loadInt(pointers.glideMode, 0) == 1;
        settings.voice.glideDownFactor = load(pointers.glideDown, 1.0f);
        settings.voice.driftCents = load(pointers.drift, 0.0f);

        settings.playMode = static_cast<sv3::PlayMode>(juce::jlimit(0, 4, loadInt(pointers.mode, 0)));
        settings.keyPriority = static_cast<sv3::KeyPriority>(juce::jlimit(0, 2, loadInt(pointers.priority, 0)));
        settings.polyphony = loadInt(pointers.voices, sv3::Part::maxVoices);
        settings.unisonVoices = loadInt(pointers.unison, 4);
        settings.unisonDetuneCents = load(pointers.unisonDetune, 15.0f);
        settings.unisonSpread = load(pointers.unisonSpread, 0.7f);
        settings.voiceSpread = load(pointers.voiceSpread, 0.0f);
        settings.bendRangeSemitones = load(pointers.bendRange, 2.0f);
        settings.glideLegatoOnly = load(pointers.glideLegato, 0.0f) >= 0.5f;
    }

    void readPartMix(const PartParameterPointers& pointers, coolsynth::synth::v3::PartMix& mix) noexcept
    {
        auto value = [](const std::atomic<float>* p, float fallback) { return p != nullptr ? p->load(std::memory_order_relaxed) : fallback; };
        auto whole = [&](const std::atomic<float>* p, int fallback) { return static_cast<int>(std::lround(value(p, static_cast<float>(fallback)))); };
        const auto& m = pointers.mix;
        mix.levelDb = value(m.level, 0.0f);
        mix.pan = value(m.pan, 0.0f);
        mix.transpose = juce::jlimit(-36, 36, whole(m.transpose, 0));
        mix.fineCents = value(m.fine, 0.0f);
        mix.keyLow = juce::jlimit(0, 127, whole(m.keyLow, 0));
        mix.keyHigh = juce::jlimit(0, 127, whole(m.keyHigh, 127));
        mix.velocityLow = juce::jlimit(1, 127, whole(m.velLow, 1));
        mix.velocityHigh = juce::jlimit(1, 127, whole(m.velHigh, 127));
        mix.fx = juce::jlimit(0.0f, 1.0f, value(m.fx, 1.0f));
    }

    void readPartInserts(const PartParameterPointers& pointers,
                         std::array<coolsynth::synth::v3::InsertSettings, partInsertSlots>& inserts) noexcept
    {
        for (std::size_t i = 0; i < inserts.size(); ++i)
        {
            const auto targets = readSlotTargets(pointers.inserts[i]);
            inserts[i].type = juce::jlimit(0, sv3::insertType::count - 1, targets.typeIndex);
            inserts[i].p = targets.p;
            inserts[i].on = targets.on;
        }
    }

    juce::String userFileKey(Part part, int oneBasedGenerator)
    {
        return slotPrefix({ part, SlotKind::generator, oneBasedGenerator }).replaceCharacter('.', '_');
    }

    juce::String userFileKeyForEntry(const juce::String& entryId)
    {
        if (! entryId.endsWith(".file"))
            return {};
        const auto prefix = entryId.dropLastCharacters(5);
        for (const auto part : { Part::a, Part::b })
            for (int g = 1; g <= partGeneratorSlots; ++g)
                if (prefix == slotPrefix({ part, SlotKind::generator, g }))
                    return userFileKey(part, g);
        return {};
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeMasterEffectsGroup()
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("fx", "Master Effects", "|");
        for (int i = 1; i <= masterEffectSlots; ++i)
            group->addChild(makeSlotGroup({ Part::a, SlotKind::master, i }, sv3::insertTypeTable(), "Master Effect " + juce::String(i),
                                          sv3::insertType::off));
        return group;
    }

    bool isMasterEffectParameterId(juce::StringRef parameterId) noexcept
    {
        const juce::String id(parameterId);
        for (int i = 1; i <= masterEffectSlots; ++i)
            if (id.startsWith(slotPrefix({ Part::a, SlotKind::master, i }) + "."))
                return true;
        return false;
    }

    MasterEffectPointers bindMasterEffectPointers(juce::AudioProcessorValueTreeState& state)
    {
        return bindMasterEffectPointers(TreeValues(state));
    }

    MasterEffectPointers bindMasterEffectPointers(const RawValues& state)
    {
        MasterEffectPointers pointers {};
        for (int i = 0; i < masterEffectSlots; ++i)
            pointers[static_cast<std::size_t>(i)] = bindSlotPointers(state, { Part::a, SlotKind::master, i + 1 });
        return pointers;
    }

    void readMasterEffects(const MasterEffectPointers& pointers,
                           std::array<coolsynth::synth::v3::InsertSettings, masterEffectSlots>& slots) noexcept
    {
        for (std::size_t i = 0; i < slots.size(); ++i)
        {
            const auto targets = readSlotTargets(pointers[i]);
            slots[i].type = juce::jlimit(0, sv3::insertType::count - 1, targets.typeIndex);
            slots[i].p = targets.p;
            slots[i].on = targets.on;
        }
    }
}
