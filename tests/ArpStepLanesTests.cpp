// 0.33.0 (D658): the arp's step lanes in the engine's Arpeggiator: Steps, each step on or off, its velocity and its
// length. All on at full velocity and length plays as before; an off step is a rest; with Euclid on a step sounds only
// where its trigger loop and its mark both allow it; a step's velocity scales the key's, its length the gate.

#include <cmath>
#include <memory>
#include <vector>

#include <juce_core/juce_core.h>

#include "synth/Arpeggiator.h"

namespace
{
    using namespace coolsynth::synth;

    constexpr double kRate = 48000.0;
    constexpr int kBlock = 256;

    struct Hit
    {
        long long at = 0;  // the note-on's sample from the start
        int note = 0;
        float velocity = 0.0f;
        long long length = 0; // to its note-off
    };

    /** The arp's notes over `blocks` blocks with C, E and G held from the first sample, on its own clock at 120 BPM in
        sixteenths (6000 samples a step). */
    std::vector<Hit> play(const ArpParametersV2& p, int blocks)
    {
        auto arp = std::make_unique<Arpeggiator>();
        arp->prepare(kRate);
        arp->setParameters(p);
        for (const int n : { 60, 64, 67 })
            arp->onNoteOn(n, 0.8f, 0);
        std::vector<EngineMidiEvent> events(static_cast<std::size_t>(maxArpEventsPerBlock));
        std::vector<Hit> hits;
        for (int b = 0; b < blocks; ++b)
        {
            const int written = arp->generateEventsForBlock(kBlock, kRate, events.data(), static_cast<int>(events.size()));
            for (int i = 0; i < written; ++i)
            {
                const auto& e = events[static_cast<std::size_t>(i)];
                const long long at = static_cast<long long>(b) * kBlock + e.sampleOffset;
                if (e.type == EngineMidiEventType::noteOn)
                    hits.push_back({ at, e.noteNumber, e.value, -1 });
                else if (e.type == EngineMidiEventType::noteOff)
                    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
                        if (it->note == e.noteNumber && it->length < 0)
                        {
                            it->length = at - it->at;
                            break;
                        }
            }
        }
        return hits;
    }

    ArpParametersV2 base()
    {
        ArpParametersV2 p;
        p.enabled = true;
        p.internalTempoBpm = 120.0f;
        p.gateLength = 0.5f;
        return p;
    }

    constexpr long long stepSamples = 6000; // a sixteenth at 120 BPM and 48 kHz
    constexpr long long fullGate = 5700;    // Gate 100 %: the arp's longest note, 95 % of a step (as before)
}

class ArpStepLanesTests final : public juce::UnitTest
{
public:
    ArpStepLanesTests() : juce::UnitTest("Arp step lanes (0.33.0)", "V3") {}

    void runTest() override
    {
        const int blocks = static_cast<int>(stepSamples * 20 / kBlock); // 20 steps

        beginTest("All steps on at full velocity and length: the arp as before");
        {
            auto before = base();
            const auto plain = play(before, blocks);
            auto drawn = base();
            drawn.steps = 16;
            const auto same = play(drawn, blocks);
            expectEquals(static_cast<int>(same.size()), static_cast<int>(plain.size()));
            bool alike = same.size() == plain.size();
            for (std::size_t i = 0; alike && i < same.size(); ++i)
                alike = same[i].at == plain[i].at && same[i].note == plain[i].note && same[i].velocity == plain[i].velocity && same[i].length == plain[i].length;
            expect(alike, "every note at its sample, pitch, velocity and length");
            expect(plain.size() >= 19, "a note a step: " + juce::String(static_cast<int>(plain.size())));
        }

        beginTest("An off step is a rest, the walk still moves on; Steps loops the lanes");
        {
            auto p = base();
            p.steps = 4;
            p.stepOn[1] = false; // the second of every four
            const auto hits = play(p, blocks);
            const auto all = play(base(), blocks);
            for (const auto& h : hits)
            {
                const long long step = h.at / stepSamples;
                expect(step % 4 != 1, "no note on an off step: step " + juce::String(step));
            }
            // the notes left are those of the plain arp at the same steps (the walk moved on through the rests)
            int matched = 0;
            for (const auto& h : hits)
                for (const auto& a : all)
                    if (a.at == h.at)
                        matched += a.note == h.note ? 1 : 0;
            expectEquals(matched, static_cast<int>(hits.size()), "each note the plain arp's at that step");
            expect(hits.size() >= 14 && hits.size() <= 16, "15 of 20 steps sound: " + juce::String(static_cast<int>(hits.size())));
        }

        beginTest("A step's velocity scales the key's; its length the gate (Gate 100 % as drawn)");
        {
            auto p = base();
            p.gateLength = 1.0f;
            p.stepVelocity[2] = 0.5f;
            p.stepLength[3] = 0.25f;
            const auto hits = play(p, blocks);
            for (const auto& h : hits)
            {
                const long long step = (h.at / stepSamples) % 16;
                if (step == 2)
                    expectWithinAbsoluteError(h.velocity, 0.4f, 1.0e-4f, "half the key's 0.8");
                else
                    expectWithinAbsoluteError(h.velocity, 0.8f, 1.0e-4f, "the key's");
                if (h.length >= 0 && step == 3)
                    expect(std::abs(h.length - fullGate / 4) <= 2, "a quarter of the full gate: " + juce::String(h.length));
                else if (h.length >= 0 && step == 1)
                    expect(std::abs(h.length - fullGate) <= 2, "the full gate at Gate 100 %: " + juce::String(h.length));
            }
            auto half = p;
            half.gateLength = 0.5f;
            for (const auto& h : play(half, blocks))
                if (h.length >= 0 && (h.at / stepSamples) % 16 == 3)
                    expect(std::abs(h.length - stepSamples / 8) <= 2, "Gate 50 % halves the drawn quarter: " + juce::String(h.length));
        }

        beginTest("Euclid on: a step sounds only where the trigger loop and its mark both allow it");
        {
            auto p = base();
            p.rhythm = coolsynth::parameters::ArpRhythmChoice::euclidean;
            p.euclideanSteps = 4;
            p.euclideanPulses = 2; // steps 0 and 2 of every 4
            p.steps = 4;
            p.stepOn[2] = false;
            const auto hits = play(p, blocks);
            for (const auto& h : hits)
                expectEquals(static_cast<int>((h.at / stepSamples) % 4), 0, "only step 0 of every four");
            expect(hits.size() >= 4, "it plays: " + juce::String(static_cast<int>(hits.size())));
        }

        beginTest("The live view: the step just played and the note each step last played");
        {
            auto p = base();
            p.steps = 8;
            auto arp = std::make_unique<Arpeggiator>();
            arp->prepare(kRate);
            arp->setParameters(p);
            arp->onNoteOn(60, 0.8f, 0);
            std::vector<EngineMidiEvent> events(static_cast<std::size_t>(maxArpEventsPerBlock));
            const int upTo = static_cast<int>(stepSamples * 3 / kBlock) + 1; // into the fourth step
            for (int b = 0; b < upTo; ++b)
                (void) arp->generateEventsForBlock(kBlock, kRate, events.data(), static_cast<int>(events.size()));
            const auto view = arp->liveView(kBlock, kRate);
            expectEquals(view.stepSlot, 3, "the fourth step playing");
            expectEquals(view.stepNotes[0], 60);
            expectEquals(view.stepNotes[3], 60);
            expectEquals(view.stepNotes[4], -1, "not played yet");
        }
    }
};

static ArpStepLanesTests arpStepLanesTests;
