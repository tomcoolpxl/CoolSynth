#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "presets/BankFile.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/TremoloInsert.h"

// 0.33.0: the Tremolo effect (TremoloInsert.h), on its own and in an effect slot. A level of 1 on both sides goes in,
// so what comes out is the gain itself.
namespace
{
    using namespace coolsynth::synth::v3;

    constexpr double kRate = 48000.0;
    constexpr int kBlock = 256;

    struct Run
    {
        std::vector<float> left, right;
    };

    /** `blocks` blocks of a level of 1 through the tremolo; `beatAt` gives the host's beat at a block's start (a step of
        0: the host does not play). */
    template <typename BeatAt>
    Run through(TremoloInsert& t, const TremoloInsert::Settings& s, int blocks, double beatStep, BeatAt&& beatAt)
    {
        Run r;
        for (int b = 0; b < blocks; ++b)
        {
            juce::AudioBuffer<float> block(2, kBlock);
            for (int ch = 0; ch < 2; ++ch)
                juce::FloatVectorOperations::fill(block.getWritePointer(ch), 1.0f, kBlock);
            t.process(block, s, beatAt(b), beatStep);
            for (int i = 0; i < kBlock; ++i)
            {
                r.left.push_back(block.getSample(0, i));
                r.right.push_back(block.getSample(1, i));
            }
        }
        return r;
    }

    Run freeRun(const TremoloInsert::Settings& s, int blocks)
    {
        auto t = std::make_unique<TremoloInsert>();
        t->prepare(kRate);
        return through(*t, s, blocks, 0.0, [](int) { return 0.0; });
    }

    float largestStep(const std::vector<float>& v, std::size_t from = 0)
    {
        float most = 0.0f;
        for (std::size_t i = std::max<std::size_t>(1, from); i < v.size(); ++i)
            most = std::max(most, std::abs(v[i] - v[i - 1]));
        return most;
    }
}

class V3TremoloTests final : public juce::UnitTest
{
public:
    V3TremoloTests() : juce::UnitTest("V3 Tremolo insert", "V3") {}

    void runTest() override
    {
        beginTest("tremolo_at_depth_0_or_mix_0_leaves_the_sound_as_it_was");
        {
            for (const auto& [depth, mix] : { std::pair { 0.0f, 1.0f }, std::pair { 1.0f, 0.0f } })
            {
                TremoloInsert::Settings s;
                s.depth = depth;
                s.mix = mix;
                s.shape = 1.0f;
                s.phaseDegrees = 180.0f;
                const auto r = freeRun(s, 20);
                float off = 0.0f;
                for (std::size_t i = 0; i < r.left.size(); ++i)
                    off = std::max({ off, std::abs(r.left[i] - 1.0f), std::abs(r.right[i] - 1.0f) });
                expectEquals(off, 0.0f, "depth " + juce::String(depth) + ", mix " + juce::String(mix));
            }
        }

        beginTest("tremolo_sine_at_full_depth_swings_from_the_dry_level_to_silence_at_its_rate");
        {
            TremoloInsert::Settings s;
            s.rateHz = 4.0f;
            s.depth = 1.0f;
            const auto r = freeRun(s, 400); // 2.1 s, 8 waves
            const auto [low, high] = std::minmax_element(r.left.begin(), r.left.end());
            expectWithinAbsoluteError(*high, 1.0f, 1.0e-3f, "the top: the dry level");
            expectWithinAbsoluteError(*low, 0.0f, 1.0e-3f, "the foot: silence");
            // the tops 12000 samples apart (48000 / 4)
            std::vector<std::size_t> tops; // where the gain rises through a half: a wave apart
            for (std::size_t i = 1; i < r.left.size(); ++i)
                if (r.left[i - 1] < 0.5f && r.left[i] >= 0.5f)
                    tops.push_back(i);
            expect(tops.size() >= 6, "tops found: " + juce::String(static_cast<int>(tops.size())));
            for (std::size_t i = 1; i < tops.size(); ++i)
                expect(std::abs(static_cast<int>(tops[i] - tops[i - 1]) - 12000) <= 2, "a wave 12000 samples long: " + juce::String(static_cast<int>(tops[i] - tops[i - 1])));
            expect(largestStep(r.left) < 0.01f, "a sine at 4 Hz moves smoothly");
        }

        beginTest("tremolo_shape_turns_the_sine_into_a_square_without_a_click");
        {
            for (const float rate : { 1.0f, 10.0f, 20.0f })
            {
                TremoloInsert::Settings s;
                s.rateHz = rate;
                s.depth = 1.0f;
                s.shape = 1.0f;
                const auto r = freeRun(s, 200);
                int atEnds = 0;
                for (const float g : r.left)
                    atEnds += (g < 0.05f || g > 0.95f) ? 1 : 0;
                const float share = static_cast<float>(atEnds) / static_cast<float>(r.left.size());
                const float sine = 2.0f * std::asin(std::sqrt(0.05f)) / juce::MathConstants<float>::pi * 2.0f; // a sine's share there
                expectGreaterThan(share, rate <= 10.0f ? 0.8f : 0.6f, "square at " + juce::String(rate) + " Hz: " + juce::String(share, 3) + " at its ends");
                expectGreaterThan(share, sine, "more than a sine's");
                // no edge faster than the half-millisecond glide allows (a step of 1 over about 24 samples at 48 kHz)
                expectLessThan(largestStep(r.left), 0.05f, "the steepest step at " + juce::String(rate) + " Hz");
            }
        }

        beginTest("tremolo_stereo_phase_180_moves_the_level_from_side_to_side");
        {
            TremoloInsert::Settings s;
            s.rateHz = 2.0f;
            s.depth = 1.0f;
            s.phaseDegrees = 180.0f;
            const auto r = freeRun(s, 200);
            float off = 0.0f, apart = 0.0f;
            for (std::size_t i = 100; i < r.left.size(); ++i)
            {
                off = std::max(off, std::abs(r.left[i] + r.right[i] - 1.0f));
                apart = std::max(apart, std::abs(r.left[i] - r.right[i]));
            }
            expectLessThan(off, 2.0e-3f, "left and right add up to the dry level");
            expectGreaterThan(apart, 0.99f, "each side down while the other is up");
            s.phaseDegrees = 0.0f;
            const auto same = freeRun(s, 50);
            expect(same.left == same.right, "at 0 both sides alike");
        }

        beginTest("tremolo_synced_sits_on_the_hosts_beat_and_a_jump_does_not_click");
        {
            TremoloInsert::Settings s;
            s.depth = 1.0f;
            s.sync = true;
            s.divisionBeats = 1.0; // 1/4
            const double beatStep = 120.0 / (60.0 * kRate); // 120 BPM
            auto t = std::make_unique<TremoloInsert>();
            t->prepare(kRate);
            const auto r = through(*t, s, 480, beatStep, [&](int b) { return 0.25 + b * kBlock * beatStep; }); // 5 beats
            // the beat at sample i: 0.25 + i * beatStep; each whole beat the top, each half beat the foot
            for (int beat = 1; beat <= 4; ++beat)
            {
                const auto top = static_cast<std::size_t>(std::lround((beat - 0.25) / beatStep));
                const auto foot = static_cast<std::size_t>(std::lround((beat + 0.25) / beatStep));
                expectGreaterThan(r.left[top], 0.99f, "the top on beat " + juce::String(beat));
                expectLessThan(r.left[foot], 0.01f, "the foot half a beat later");
            }
            // the host loops back by a third of a beat mid-run: the gain glides there
            auto u = std::make_unique<TremoloInsert>();
            u->prepare(kRate);
            const auto j = through(*u, s, 100, beatStep, [&](int b) { return (b < 50 ? 0.0 : -0.33) + b * kBlock * beatStep; });
            expectLessThan(largestStep(j.left), 0.05f, "no step past the glide's");
            // the host stopped: the wave counts beats at the tempo on its own
            s.bpm = 120.0;
            auto w = std::make_unique<TremoloInsert>();
            w->prepare(kRate);
            const auto own = through(*w, s, 100, 0.0, [](int) { return 0.0; });
            expectGreaterThan(own.left[24000], 0.99f, "a top each 24000 samples at 120 BPM");
            expectLessThan(own.left[12000], 0.01f, "the foot between");
        }

        beginTest("tremolo_is_the_seventeenth_insert_type_and_a_bank_line_sets_it");
        {
            expectEquals(static_cast<int>(insertType::vintageChorus), 15);
            expectEquals(static_cast<int>(insertType::tremolo), 16);
            expectEquals(static_cast<int>(insertType::count), 17);
            expectEquals(juce::String(insertDescriptor(insertType::tremolo).name), juce::String("Tremolo"));
            expectEquals(insertDescriptor(insertType::tremolo).usedParams, 7);
            const auto defaults = tremoloSettings(InsertSettings::of(insertType::tremolo), 120.0);
            expectWithinAbsoluteError(defaults.rateHz, 4.0f, 1.0e-3f);
            expectWithinAbsoluteError(defaults.mix, 1.0f, 1.0e-6f);
            expect(! defaults.sync);
            expectWithinAbsoluteError(defaults.divisionBeats, 0.5, 1.0e-9, "1/8 by default");

            const auto parsed = coolsynth::presets::parseBankFile(R"([Throb]
room = Museum
g1 = VA shape=saw
i1 = Tremolo rate=6 depth=0.8 shape=0.5 phase=90 mix=1
)", "tremolo.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            bool typed = false, phased = false;
            if (! parsed.presets.empty())
                for (const auto& entry : parsed.presets.front().entries)
                {
                    typed = typed || (entry.parameterId == "pA.i1.type" && entry.text == "Tremolo");
                    phased = phased || (entry.parameterId == "pA.i1.p4" && entry.text == "90");
                }
            expect(typed, "the slot's type is Tremolo");
            expect(phased, "its fourth value is the stereo phase");

            // in a slot it runs, finite
            auto slot = std::make_unique<InsertSlot>();
            slot->prepare(kRate, kBlock);
            const auto settings = InsertSettings::of(insertType::tremolo, { { 1, 1.0f } });
            juce::Random random(3);
            double changed = 0.0;
            bool finite = true;
            for (int block = 0; block < 40; ++block)
            {
                juce::AudioBuffer<float> buffer(2, kBlock), input(2, kBlock);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < kBlock; ++i)
                        input.setSample(ch, i, random.nextFloat() * 0.5f - 0.25f);
                buffer.makeCopyOf(input);
                slot->process(buffer, settings, InsertContext {});
                for (int i = 0; i < kBlock; ++i)
                {
                    const double d = buffer.getSample(0, i) - input.getSample(0, i);
                    changed += d * d;
                    finite = finite && std::isfinite(buffer.getSample(0, i)) && std::isfinite(buffer.getSample(1, i));
                }
            }
            expectGreaterThan(changed, 0.01);
            expect(finite);
        }
    }
};

static V3TremoloTests v3TremoloTests;
