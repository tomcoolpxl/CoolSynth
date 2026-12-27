// 0.35.0 (D672, the drawing arp-notes of 23 December): the arp's new orders and its own notes per step. The eight new
// orders' notes for 3 and 4 held notes; Up with no edits as before; a step's own note played, counted round past the
// notes held, kept through a change of order; the edits saved with the sound, Clear edits, undo. Processors and arps on
// the heap, each check in a class or member function of its own (MSVC Debug frames).

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/ArpChoices.h"
#include "synth/Arpeggiator.h"

namespace
{
namespace r350arp
{
    using Pattern = coolsynth::parameters::ArpPatternChoice;
    constexpr double sampleRate = 48000.0;
    constexpr int block = 256;

    /** The first `count` notes an arp plays over `held` (pressed low to high), one octave, 1/16 at 120 BPM. */
    std::vector<int> play(Pattern pattern, const std::vector<int>& held, int count, const std::function<void(coolsynth::synth::ArpParametersV2&)>& more = {})
    {
        auto arp = std::make_unique<coolsynth::synth::Arpeggiator>();
        arp->prepare(sampleRate, 0x1234u);
        auto p = std::make_unique<coolsynth::synth::ArpParametersV2>();
        p->enabled = true;
        p->pattern = pattern;
        p->octaveRange = 1;
        if (more)
            more(*p);
        arp->setParameters(*p);
        for (const int note : held)
            arp->onNoteOn(note, 0.8f);
        std::vector<int> played;
        std::array<coolsynth::synth::EngineMidiEvent, coolsynth::synth::maxArpEventsPerBlock> events {};
        for (int b = 0; b < 4000 && static_cast<int>(played.size()) < count; ++b)
        {
            const int n = arp->generateEventsForBlock(block, sampleRate, events.data(), static_cast<int>(events.size()));
            for (int i = 0; i < n; ++i)
                if (events[static_cast<std::size_t>(i)].type == coolsynth::synth::EngineMidiEventType::noteOn)
                    played.push_back(events[static_cast<std::size_t>(i)].noteNumber);
        }
        played.resize(std::min<std::size_t>(played.size(), static_cast<std::size_t>(count)));
        return played;
    }

    /** The notes as indices among `held` (0 the lowest), -1 for a note not held. */
    std::vector<int> asIndices(const std::vector<int>& notes, const std::vector<int>& held)
    {
        std::vector<int> out;
        for (const int n : notes)
        {
            const auto at = std::find(held.begin(), held.end(), n);
            out.push_back(at == held.end() ? -1 : static_cast<int>(at - held.begin()));
        }
        return out;
    }

    juce::String words(const std::vector<int>& v)
    {
        juce::StringArray s;
        for (const int i : v)
            s.add(juce::String(i));
        return s.joinIntoString(",");
    }

    int patternNow(SynthAudioProcessor& synth)
    {
        auto* p = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(coolsynth::parameters::ids::arpPattern));
        return p != nullptr ? p->getIndex() : -1;
    }
}
}

// ---- The new orders -----------------------------------------------------------------------------------------------------

class Release0350ArpOrderTests final : public juce::UnitTest
{
public:
    Release0350ArpOrderTests() : juce::UnitTest("0.35.0 arp: the eight new orders' notes for 3 and 4 held notes; Up as before", "Arp") {}

    void runTest() override
    {
        beginTest("Setup");
        orders();
        upAsBefore();
    }

private:
    void orders()
    {
        beginTest("Each new order plays its notes over 3 and over 4 held notes (two whole cycles)");
        struct Case
        {
            r350arp::Pattern pattern;
            std::vector<int> three, four;
        };
        const std::vector<Case> cases {
            { r350arp::Pattern::downUp, { 2, 1, 0, 1 }, { 3, 2, 1, 0, 1, 2 } },
            { r350arp::Pattern::upThenDown, { 0, 1, 2, 2, 1, 0 }, { 0, 1, 2, 3, 3, 2, 1, 0 } },
            { r350arp::Pattern::downThenUp, { 2, 1, 0, 0, 1, 2 }, { 3, 2, 1, 0, 0, 1, 2, 3 } },
            { r350arp::Pattern::thumbUp, { 0, 1, 0, 2 }, { 0, 1, 0, 2, 0, 3 } },
            { r350arp::Pattern::thumbDown, { 0, 2, 0, 1 }, { 0, 3, 0, 2, 0, 1 } },
            { r350arp::Pattern::pinkyUp, { 0, 2, 1, 2 }, { 0, 3, 1, 3, 2, 3 } },
            { r350arp::Pattern::pinkyDown, { 1, 2, 0, 2 }, { 2, 3, 1, 3, 0, 3 } },
            { r350arp::Pattern::divergeUp, { 1, 2, 0 }, { 1, 2, 0, 3 } },
        };
        const std::vector<int> three { 60, 64, 67 }, four { 60, 64, 67, 71 };
        for (const auto& c : cases)
            for (const bool fourHeld : { false, true })
            {
                const auto& held = fourHeld ? four : three;
                const auto& cycle = fourHeld ? c.four : c.three;
                std::vector<int> expected = cycle;
                expected.insert(expected.end(), cycle.begin(), cycle.end());
                const auto got = r350arp::asIndices(r350arp::play(c.pattern, held, static_cast<int>(expected.size())), held);
                expect(got == expected, "order " + juce::String(static_cast<int>(c.pattern)) + " over " + juce::String(static_cast<int>(held.size()))
                                            + ": " + r350arp::words(got) + ", wanted " + r350arp::words(expected));
            }
    }

    void upAsBefore()
    {
        beginTest("Up, Down and Up/Down with no edits play as before (two octaves)");
        const std::vector<int> held { 60, 64, 67 };
        const auto twoOctaves = [](coolsynth::synth::ArpParametersV2& p) { p.octaveRange = 2; };
        const std::vector<int> up { 60, 64, 67, 72, 76, 79, 60, 64, 67, 72, 76, 79 };
        const std::vector<int> down { 79, 76, 72, 67, 64, 60, 79, 76, 72, 67, 64, 60 };
        const std::vector<int> upDown { 60, 64, 67, 72, 76, 79, 76, 72, 67, 64, 60, 64 };
        expect(r350arp::play(r350arp::Pattern::up, held, 12, twoOctaves) == up, "Up: " + r350arp::words(r350arp::play(r350arp::Pattern::up, held, 12, twoOctaves)));
        expect(r350arp::play(r350arp::Pattern::down, held, 12, twoOctaves) == down, "Down: " + r350arp::words(r350arp::play(r350arp::Pattern::down, held, 12, twoOctaves)));
        expect(r350arp::play(r350arp::Pattern::upDown, held, 12, twoOctaves) == upDown, "Up/Down: " + r350arp::words(r350arp::play(r350arp::Pattern::upDown, held, 12, twoOctaves)));
    }
};

static Release0350ArpOrderTests release0350ArpOrderTests;

// ---- A step's own note in the engine ------------------------------------------------------------------------------------

class Release0350ArpOwnNoteTests final : public juce::UnitTest
{
public:
    Release0350ArpOwnNoteTests() : juce::UnitTest("0.35.0 arp: a step's own note plays, counts round past the notes held, stays through a change of order", "Arp") {}

    void runTest() override
    {
        beginTest("Setup");
        plays();
        wraps();
        survives();
    }

private:
    void plays()
    {
        beginTest("Step 2 set to the 3rd note an octave up plays it; the other steps keep the order's");
        const auto edit = [](coolsynth::synth::ArpParametersV2& p) { p.stepNote[1] = 2; p.stepOctave[1] = 1; };
        const auto got = r350arp::play(r350arp::Pattern::up, { 60, 64, 67 }, 6, edit);
        const std::vector<int> wanted { 60, 79, 67, 60, 64, 67 };
        expect(got == wanted, r350arp::words(got));
    }

    void wraps()
    {
        beginTest("A step asking for the 5th note with 3 held plays the 2nd, in the same octave");
        const auto edit = [](coolsynth::synth::ArpParametersV2& p) { p.stepNote[0] = 4; };
        const auto got = r350arp::play(r350arp::Pattern::up, { 60, 64, 67 }, 3, edit);
        expect(! got.empty() && got[0] == 64, r350arp::words(got));
    }

    void survives()
    {
        beginTest("The edit stays when the order changes: Down plays it on step 2 too");
        const auto edit = [](coolsynth::synth::ArpParametersV2& p) { p.stepNote[1] = 2; p.stepOctave[1] = 1; };
        const auto got = r350arp::play(r350arp::Pattern::down, { 60, 64, 67 }, 4, edit);
        const std::vector<int> wanted { 67, 79, 60, 67 };
        expect(got == wanted, r350arp::words(got));
    }
};

static Release0350ArpOwnNoteTests release0350ArpOwnNoteTests;

// ---- The edits kept with the sound -------------------------------------------------------------------------------------

class Release0350ArpSavedTests final : public juce::UnitTest
{
public:
    Release0350ArpSavedTests() : juce::UnitTest("0.35.0 arp: the step notes saved with the sound, Clear edits, undo", "Arp") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        roundTrip();
        clearAndUndo();
    }

private:
    void roundTrip()
    {
        beginTest("A saved state brings the edits back; a state without them (every sound before) has none; the order's change keeps them");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setArpStepNote(4, { 2, 1 });
        synth->setArpStepNote(9, { 0, -2 });
        expectEquals(synth->arpStepNoteCount(), 2, "two steps edited");
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(coolsynth::parameters::ids::arpPattern)))
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(r350arp::Pattern::thumbUp)));
        expect(synth->arpStepNote(4) == SynthAudioProcessor::ArpStepNote { 2, 1 }, "a change of order keeps the edit");
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        auto other = std::make_unique<SynthAudioProcessor>();
        juce::MemoryBlock plain;
        other->getStateInformation(plain); // a state with no edits
        other->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        expect(other->arpStepNote(4) == SynthAudioProcessor::ArpStepNote { 2, 1 }, "step 5 back");
        expect(other->arpStepNote(9) == SynthAudioProcessor::ArpStepNote { 0, -2 }, "step 10 back");
        expectEquals(r350arp::patternNow(*other), static_cast<int>(r350arp::Pattern::thumbUp), "Thumb Up kept by its index");
        other->setStateInformation(plain.getData(), static_cast<int>(plain.getSize()));
        expectEquals(other->arpStepNoteCount(), 0, "a state without the edits: none");
        synth->loadInit();
        expectEquals(synth->arpStepNoteCount(), 0, "Init: none");
    }

    void clearAndUndo()
    {
        beginTest("An edit is one undo step, Clear edits one step");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setArpStepNote(0, { 1, 0 });
        synth->setArpStepNote(3, { 2, 1 });
        synth->undo();
        expect(synth->arpStepNote(3).note < 0, "undo: step 4 the order's again");
        expect(synth->arpStepNote(0) == SynthAudioProcessor::ArpStepNote { 1, 0 }, "step 1 kept");
        synth->redo();
        expectEquals(synth->arpStepNoteCount(), 2, "redo: both");
        synth->clearArpStepNotes();
        expectEquals(synth->arpStepNoteCount(), 0, "Clear edits: none");
        synth->undo();
        expectEquals(synth->arpStepNoteCount(), 2, "undo Clear edits: both back");
        expect(synth->arpStepNote(3) == SynthAudioProcessor::ArpStepNote { 2, 1 }, "step 4 as it was");
    }
};

static Release0350ArpSavedTests release0350ArpSavedTests;
