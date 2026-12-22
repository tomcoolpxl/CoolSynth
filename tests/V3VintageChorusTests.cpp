#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "presets/BankFile.h"
#include "synth/v3/VintageChorusInsert.h"
#include "synth/v3/Inserts.h"

namespace
{
    using namespace coolsynth::synth::v3;

    constexpr double kRate = 48000.0;
    constexpr int kBlock = 256;

    /** A stereo signal through the chorus, block by block. `settingsAt` may change the settings as it goes. */
    template <typename SettingsAt>
    juce::AudioBuffer<float> through(VintageChorusInsert& chorus, const juce::AudioBuffer<float>& input, SettingsAt&& settingsAt)
    {
        juce::AudioBuffer<float> out(2, input.getNumSamples());
        for (int start = 0; start < input.getNumSamples(); start += kBlock)
        {
            const int count = std::min(kBlock, input.getNumSamples() - start);
            juce::AudioBuffer<float> block(2, count);
            block.copyFrom(0, 0, input, 0, start, count);
            block.copyFrom(1, 0, input, 1, start, count);
            chorus.process(block, settingsAt(start));
            out.copyFrom(0, start, block, 0, 0, count);
            out.copyFrom(1, start, block, 1, 0, count);
        }
        return out;
    }

    std::unique_ptr<VintageChorusInsert> preparedAt(double rate)
    {
        auto chorus = std::make_unique<VintageChorusInsert>();
        chorus->prepare(rate);
        return chorus;
    }

    juce::AudioBuffer<float> sine(double hz, double rate, int length, float level = 0.5f)
    {
        juce::AudioBuffer<float> b(2, length);
        for (int i = 0; i < length; ++i)
        {
            const auto v = static_cast<float>(level * std::sin(juce::MathConstants<double>::twoPi * hz * static_cast<double>(i) / rate));
            b.setSample(0, i, v);
            b.setSample(1, i, v);
        }
        return b;
    }

    /** Noise, the same on both sides (mono) or each side its own. */
    juce::AudioBuffer<float> noise(int length, bool mono, float level = 0.25f, juce::int64 seed = 20261219)
    {
        juce::AudioBuffer<float> b(2, length);
        juce::Random random(seed);
        for (int i = 0; i < length; ++i)
        {
            const float l = level * (random.nextFloat() * 2.0f - 1.0f);
            b.setSample(0, i, l);
            b.setSample(1, i, mono ? l : level * (random.nextFloat() * 2.0f - 1.0f));
        }
        return b;
    }

    VintageChorusInsert::Settings chorusOf(float rateHz, float depth, float mix, float width = 1.0f, float lowCutHz = 200.0f)
    {
        VintageChorusInsert::Settings s;
        s.rateHz = rateHz;
        s.depth = depth;
        s.mix = mix;
        s.width = width;
        s.lowCutHz = lowCutHz;
        return s;
    }

    double rms(const juce::AudioBuffer<float>& b, int channel, int from, int to)
    {
        double sum = 0.0;
        for (int i = from; i < to; ++i)
            sum += static_cast<double>(b.getSample(channel, i)) * b.getSample(channel, i);
        return std::sqrt(sum / static_cast<double>(std::max(1, to - from)));
    }

    /** The largest departure, in dB, of a channel's level in windows of `window` samples from `reference`. */
    double worstLevelDb(const juce::AudioBuffer<float>& b, int channel, int from, int window, double reference)
    {
        double worst = 0.0;
        for (int start = from; start + window <= b.getNumSamples(); start += window)
            worst = std::max(worst, std::abs(20.0 * std::log10(rms(b, channel, start, start + window) / reference)));
        return worst;
    }

    /** The level's swing: the standard deviation of the level in windows of `window` samples, in dB. */
    double levelSwingDb(const juce::AudioBuffer<float>& b, int channel, int from, int window)
    {
        std::vector<double> levels;
        for (int start = from; start + window <= b.getNumSamples(); start += window)
            levels.push_back(20.0 * std::log10(rms(b, channel, start, start + window) + 1.0e-9));
        double mean = 0.0;
        for (const double l : levels)
            mean += l;
        mean /= static_cast<double>(std::max<std::size_t>(1, levels.size()));
        double variance = 0.0;
        for (const double l : levels)
            variance += (l - mean) * (l - mean);
        return std::sqrt(variance / static_cast<double>(std::max<std::size_t>(1, levels.size())));
    }

    /** The bass test at one sample rate: sines under 100 Hz at full Mix and Depth, every Rate, come out at their level. */
    void bassIsLeftAlone(juce::UnitTest& test, double rate)
    {
        for (const double hz : { 40.0, 70.0 })
            for (const float rateHz : { 0.1f, 0.5f, 2.85f, 10.0f })
            {
                const int length = static_cast<int>(rate * 3.0);
                const auto input = sine(hz, rate, length);
                auto chorus = preparedAt(rate);
                const auto out = through(*chorus, input, [&](int) { return chorusOf(rateHz, 1.0f, 1.0f); });
                // Windows of 100 ms hold whole periods of both tones; the first half second lets the filter settle.
                const int window = static_cast<int>(std::lround(0.1 * rate));
                const double reference = 0.5 / std::sqrt(2.0);
                for (int channel = 0; channel < 2; ++channel)
                {
                    const double worst = worstLevelDb(out, channel, static_cast<int>(rate * 0.5), window, reference);
                    test.expectLessThan(worst, 0.5, juce::String(hz, 0) + " Hz at " + juce::String(rate, 0) + " Hz, rate "
                                                        + juce::String(rateHz, 2) + ": " + juce::String(worst, 3) + " dB");
                }
            }
    }
}

class V3VintageChorusTests final : public juce::UnitTest
{
public:
    V3VintageChorusTests() : juce::UnitTest("V3 Vintage Chorus insert", "V3") {}

    void runTest() override
    {
        beginTest("silence_in_gives_silence_out");
        {
            juce::AudioBuffer<float> input(2, 48000);
            input.clear();
            for (const auto& s : { chorusOf(10.0f, 1.0f, 1.0f, 1.0f, 20.0f), chorusOf(0.1f, 0.0f, 0.5f, 0.0f, 1000.0f), VintageChorusInsert::Settings {} })
            {
                auto chorus = preparedAt(kRate);
                const auto out = through(*chorus, input, [&](int) { return s; });
                float peak = 0.0f;
                for (int i = 0; i < out.getNumSamples(); ++i)
                    peak = std::max(peak, std::max(std::abs(out.getSample(0, i)), std::abs(out.getSample(1, i))));
                expectEquals(peak, 0.0f);
            }
        }

        beginTest("every_value_is_finite_and_bounded_at_the_extremes_and_while_settings_jump");
        {
            const auto input = noise(96000, false, 1.0f);
            juce::Random random(610);
            std::vector<VintageChorusInsert::Settings> jumps;
            for (int b = 0; b < 96000 / kBlock + 1; ++b)
                jumps.push_back(chorusOf(0.1f + 9.9f * random.nextFloat(), random.nextFloat(), random.nextFloat(), random.nextFloat(),
                                         20.0f + 980.0f * random.nextFloat()));
            const std::vector<std::function<VintageChorusInsert::Settings(int)>> cases {
                [](int) { return chorusOf(10.0f, 1.0f, 1.0f, 1.0f, 20.0f); },
                [](int) { return chorusOf(10.0f, 1.0f, 1.0f, 1.0f, 1000.0f); },
                [](int) { return chorusOf(0.1f, 1.0f, 0.5f, 0.0f, 20.0f); },
                [&](int start) { return jumps[static_cast<std::size_t>(start / kBlock)]; },
            };
            for (const auto& settingsAt : cases)
            {
                auto chorus = preparedAt(kRate);
                const auto out = through(*chorus, input, settingsAt);
                bool finite = true;
                float peak = 0.0f;
                for (int i = 0; i < out.getNumSamples(); ++i)
                    for (int channel = 0; channel < 2; ++channel)
                    {
                        const float v = out.getSample(channel, i);
                        finite = finite && std::isfinite(v);
                        peak = std::max(peak, std::abs(v));
                    }
                expect(finite, "no value that is not finite");
                expectLessThan(peak, 4.0f);
            }
        }

        beginTest("a_sine_below_100_hz_keeps_its_level_at_full_mix_and_depth");
        bassIsLeftAlone(*this, kRate);

        beginTest("at_width_0_left_equals_right_and_at_width_1_they_differ");
        {
            const auto input = noise(48000, true);
            auto narrow = preparedAt(kRate);
            const auto mono = through(*narrow, input, [](int) { return chorusOf(2.85f, 1.0f, 1.0f, 0.0f); });
            float worst = 0.0f;
            for (int i = 0; i < mono.getNumSamples(); ++i)
                worst = std::max(worst, std::abs(mono.getSample(0, i) - mono.getSample(1, i)));
            expectEquals(worst, 0.0f, "left and right the same at Width 0");

            auto wide = preparedAt(kRate);
            const auto spread = through(*wide, input, [](int) { return chorusOf(2.85f, 1.0f, 0.5f, 1.0f); });
            double side = 0.0, mid = 0.0;
            for (int i = 4800; i < spread.getNumSamples(); ++i)
            {
                const double l = spread.getSample(0, i), r = spread.getSample(1, i);
                side += (l - r) * (l - r);
                mid += (l + r) * (l + r);
            }
            expectGreaterThan(side, 0.01 * mid, "at Width 1 the two sides carry their own copies");
        }

        beginTest("the_delay_stays_inside_its_range_at_every_rate_and_depth");
        {
            expectWithinAbsoluteError(VintageChorusInsert::shortestMs, 1.0, 1.0e-12);
            expectWithinAbsoluteError(VintageChorusInsert::longestMs, 6.0, 1.0e-12);
            for (const float rateHz : { 0.1f, 0.5f, 2.85f, 10.0f })
                for (const float depth : { 0.0f, 0.25f, 0.5f, 1.0f })
                {
                    // A little more than one whole cycle of the wave, at least a second.
                    const int length = static_cast<int>(kRate * std::max(1.0, 1.1 / static_cast<double>(rateHz)));
                    auto chorus = preparedAt(kRate);
                    through(*chorus, noise(length, true), [&](int) { return chorusOf(rateHz, depth, 0.5f); });
                    const auto [shortest, longest] = chorus->delayRangeMs();
                    const juce::String where = "rate " + juce::String(rateHz, 2) + " depth " + juce::String(depth, 2) + ": "
                                               + juce::String(shortest, 3) + " to " + juce::String(longest, 3) + " ms";
                    expectGreaterOrEqual(shortest, VintageChorusInsert::shortestMs - 1.0e-9, where);
                    expectLessOrEqual(longest, VintageChorusInsert::longestMs + 1.0e-9, where);
                    // and it uses the swing its Depth asks for, both ways
                    expectWithinAbsoluteError(shortest, VintageChorusInsert::delayMs(depth, -1.0), 0.01, where);
                    expectWithinAbsoluteError(longest, VintageChorusInsert::delayMs(depth, 1.0), 0.01, where);
                }

            // Depth and Rate jumping every block: still inside.
            juce::Random random(1985);
            auto chorus = preparedAt(kRate);
            through(*chorus, noise(96000, true), [&](int)
            {
                return chorusOf(0.1f + 9.9f * random.nextFloat(), random.nextFloat(), 0.5f);
            });
            const auto [shortest, longest] = chorus->delayRangeMs();
            expectGreaterOrEqual(shortest, VintageChorusInsert::shortestMs - 1.0e-9);
            expectLessOrEqual(longest, VintageChorusInsert::longestMs + 1.0e-9);
        }

        beginTest("the_same_input_twice_gives_the_same_output");
        {
            const auto input = noise(48000, false);
            const auto settingsAt = [](int start) { return chorusOf(start < 24000 ? 0.5f : 4.0f, 0.7f, 0.6f, 0.8f, 150.0f); };
            auto first = preparedAt(kRate);
            auto second = preparedAt(kRate);
            const auto a = through(*first, input, settingsAt);
            const auto b = through(*second, input, settingsAt);
            first->clear();
            const auto c = through(*first, input, settingsAt); // and again after a clear
            float worst = 0.0f;
            for (int i = 0; i < input.getNumSamples(); ++i)
                for (int channel = 0; channel < 2; ++channel)
                    worst = std::max({ worst, std::abs(a.getSample(channel, i) - b.getSample(channel, i)),
                                       std::abs(a.getSample(channel, i) - c.getSample(channel, i)) });
            expectEquals(worst, 0.0f);
        }

        beginTest("it_swirls_the_middle_of_the_sound");
        {
            // A 349 Hz tone (the Hoover's F4) at the Juno's balance: its level swings with the wave.
            auto chorus = preparedAt(kRate);
            const auto out = through(*chorus, sine(349.0, kRate, 4 * 48000), [](int) { return chorusOf(2.85f, 0.6f, 0.5f, 1.0f, 120.0f); });
            const double swing = levelSwingDb(out, 0, 48000, 480);
            logMessage("349 Hz swings by " + juce::String(swing, 2) + " dB (standard deviation)");
            expectGreaterThan(swing, 3.0);
        }

        beginTest("44_1_48_and_96_khz_behave_alike");
        {
            bassIsLeftAlone(*this, 44100.0);
            bassIsLeftAlone(*this, 96000.0);

            // The same 1 kHz tone at each rate: the same average level, the same swing, the same delays in ms.
            struct Heard { double level, swing, shortest, longest; };
            const auto hear = [](double rate)
            {
                const int length = static_cast<int>(rate * 4.0);
                auto chorus = preparedAt(rate);
                const auto out = through(*chorus, sine(1000.0, rate, length), [](int) { return chorusOf(0.5f, 0.5f, 0.5f, 1.0f); });
                const int from = static_cast<int>(rate);
                const auto [shortest, longest] = chorus->delayRangeMs();
                return Heard { rms(out, 0, from, length), levelSwingDb(out, 0, from, static_cast<int>(std::lround(0.01 * rate))), shortest, longest };
            };
            const auto at48 = hear(48000.0);
            for (const double rate : { 44100.0, 96000.0 })
            {
                const auto other = hear(rate);
                const juce::String where = juce::String(rate, 0) + " Hz";
                expectWithinAbsoluteError(20.0 * std::log10(other.level / at48.level), 0.0, 0.2, where + " level");
                expectWithinAbsoluteError(other.swing, at48.swing, 0.5, where + " swing");
                expectWithinAbsoluteError(other.shortest, at48.shortest, 0.01, where + " shortest delay");
                expectWithinAbsoluteError(other.longest, at48.longest, 0.01, where + " longest delay");
            }
        }

        beginTest("vintage_chorus_is_the_sixteenth_insert_type_and_a_bank_line_sets_it");
        {
            // saved in patches by number: the new type at the end, every other where it was
            expectEquals(static_cast<int>(insertType::chorus), 5);
            expectEquals(juce::String(insertDescriptor(insertType::chorus).name), juce::String("Chorus"));
            expectEquals(insertDescriptor(insertType::chorus).usedParams, 3);
            expectEquals(static_cast<int>(insertType::stutter), 14);
            expectEquals(static_cast<int>(insertType::vintageChorus), 15);
            expectEquals(static_cast<int>(insertType::count), 17); // 0.33.0: the Tremolo after it
            expectEquals(juce::String(insertDescriptor(insertType::vintageChorus).name), juce::String("Vintage Chorus"));
            expectEquals(insertDescriptor(insertType::vintageChorus).usedParams, 5);

            const auto defaults = vintageChorusSettings(InsertSettings::of(insertType::vintageChorus));
            expectWithinAbsoluteError(defaults.rateHz, 0.5f, 1.0e-4f);
            expectWithinAbsoluteError(defaults.lowCutHz, 200.0f, 0.01f);

            const auto parsed = coolsynth::presets::parseBankFile(R"([Swirl]
room = Museum
g1 = VA shape=saw
i1 = VintageChorus rate=2.85 depth=0.6 mix=0.5 width=0.25 lowcut=120
)", "vintage-chorus.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            expectEquals(static_cast<int>(parsed.presets.size()), 1);
            bool typed = false, rated = false, cut = false;
            for (const auto& entry : parsed.presets.front().entries)
            {
                typed = typed || (entry.parameterId == "pA.i1.type" && entry.text == "Vintage Chorus");
                rated = rated || (entry.parameterId == "pA.i1.p1" && entry.text == "2.85");
                cut = cut || (entry.parameterId == "pA.i1.p5" && entry.text == "120");
            }
            expect(typed, "the slot's type is Vintage Chorus");
            expect(rated, "its first value is the rate");
            expect(cut, "its fifth value is the low cut");

            // In a slot it runs: noise through a slot switched to the Vintage Chorus comes out changed, and finite.
            auto slot = std::make_unique<InsertSlot>();
            slot->prepare(kRate, kBlock);
            const auto settings = InsertSettings::of(insertType::vintageChorus, { { 2, 0.5f } });
            const auto input = noise(kBlock * 40, true);
            double changed = 0.0;
            bool finite = true;
            for (int block = 0; block < 40; ++block)
            {
                juce::AudioBuffer<float> buffer(2, kBlock);
                buffer.copyFrom(0, 0, input, 0, block * kBlock, kBlock);
                buffer.copyFrom(1, 0, input, 1, block * kBlock, kBlock);
                slot->process(buffer, settings, InsertContext {});
                for (int i = 0; i < kBlock; ++i)
                {
                    const double d = buffer.getSample(0, i) - input.getSample(0, block * kBlock + i);
                    changed += d * d;
                    finite = finite && std::isfinite(buffer.getSample(0, i)) && std::isfinite(buffer.getSample(1, i));
                }
            }
            expectGreaterThan(changed, 0.01);
            expect(finite);
        }
    }
};

static V3VintageChorusTests v3VintageChorusTests;
