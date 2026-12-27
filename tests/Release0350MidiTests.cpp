// 0.35.0 (D669, D671): the MIDI learn list on the MIDI controller card. A learned control's range: its controller's
// bottom gives the range's low end and its top the high end, turned round when low is over high; saved with the mapping
// on this computer, a file from before loading as the whole range. The list's rows follow the mapping; × removes one and
// Remove all… the learned ones, each one undo step as a learn is (0.9.3). Behaviour and real faults only. Processors
// on the heap, each group a class of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/ControllerSetupCard.h"
#include "interface/InterfaceModel.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"

namespace
{
namespace r350midi
{
    namespace cm = coolsynth::midi;

    cm::ControlId cc(int number, int channel = 1) { return { cm::ControlId::Kind::cc, channel, number }; }

    /** The processor's MIDI input as a host feeds it, the controller's events handled at once. */
    void play(SynthAudioProcessor& synth, const juce::MidiMessage& message)
    {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        midi.addEvent(message, 0);
        buffer.clear();
        synth.processBlock(buffer, midi);
        synth.flushMappedControllerEventsSync();
    }

    float valueOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            return p->getValue();
        return -1.0f;
    }

    juce::File tempFile()
    {
        return juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("coolsynth-0350-midi", ".json");
    }

    /** Several learned settings, as a player would have them. */
    cm::ControllerMap someLearned(int count)
    {
        static const char* const ids[] { "brightness", "space", "pA.p1.p1", "pA.p1.p2", "pA.env1.attack", "pA.env1.release",
                                         "pA.g1.p3", "pA.lfo1.rate", "pA.voice.glide", "pA.mix.pan", "pA.env2.decay", "pA.g1.fine" };
        cm::ControllerMap map;
        map.name = "Your controller";
        for (int i = 0; i < count; ++i)
        {
            // past the twelve: the second source's and the second filter's settings
            const auto id = i < 12 ? juce::String(ids[i])
                                   : (i < 20 ? "pA.g2.p" + juce::String(1 + (i - 12)) : "pA.p2.p" + juce::String(1 + (i - 20) % 8));
            map.link(id, cc(i < 18 ? 102 + i : 40 + (i - 18)), cm::Encoding::absolute); // none of the reserved numbers
        }
        (void) map.setRange("pA.p1.p2", 0.0f, 0.8f);
        (void) map.setRange("pA.env1.release", 0.05f, 0.7f);
        (void) map.setRange("space", 0.6f, 0.0f); // turned round
        return map;
    }

}
}

using namespace r350midi;

/* A range applied: CC 0 gives its low end, 127 its high end; turned round, the other way. */
class Release0350MidiRangeTests final : public juce::UnitTest
{
public:
    Release0350MidiRangeTests() : juce::UnitTest("0.35.0 MIDI learn list: a range applied", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        const juce::String id = coolsynth::parameters::ids::brightness;
        expect(synth->getValueTreeState().getParameter(id) != nullptr);

        beginTest("a controller's 0 gives the range's lowest, 127 its highest");
        {
            cm::ControllerMap map;
            map.link(id, cc(74), cm::Encoding::absolute);
            expect(map.setRange(id, 0.2f, 0.7f));
            setup.useForTesting(map);
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 64)); // the first value only tells where the knob is
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.7f, 0.002f, "127: the highest");
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 0));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.2f, 0.002f, "0: the lowest");
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.7f, 0.002f, "127 again");
        }

        beginTest("lowest over highest turns it round");
        {
            cm::ControllerMap map;
            map.link(id, cc(75), cm::Encoding::absolute);
            expect(map.setRange(id, 0.9f, 0.1f));
            setup.useForTesting(map);
            play(*synth, juce::MidiMessage::controllerEvent(1, 75, 64));
            play(*synth, juce::MidiMessage::controllerEvent(1, 75, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.1f, 0.002f, "127 gives the low end, 10 %");
            play(*synth, juce::MidiMessage::controllerEvent(1, 75, 0));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.9f, 0.002f, "0 gives 90 %");
        }

        beginTest("the whole range, as before 0.35.0");
        {
            cm::ControllerMap map;
            map.link(id, cc(76), cm::Encoding::absolute);
            setup.useForTesting(map);
            play(*synth, juce::MidiMessage::controllerEvent(1, 76, 64));
            play(*synth, juce::MidiMessage::controllerEvent(1, 76, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 1.0f, 0.002f);
            play(*synth, juce::MidiMessage::controllerEvent(1, 76, 0));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.0f, 0.002f);
        }

        beginTest("an endless knob stays inside the range");
        {
            cm::ControllerMap map;
            map.link(id, cc(77), cm::Encoding::binaryOffset);
            expect(map.setRange(id, 0.3f, 0.4f));
            setup.useForTesting(map);
            for (int i = 0; i < 40; ++i)
                play(*synth, juce::MidiMessage::controllerEvent(1, 77, 64 + 5));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.4f, 0.002f, "turned far right: the highest");
            for (int i = 0; i < 40; ++i)
                play(*synth, juce::MidiMessage::controllerEvent(1, 77, 64 - 5));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.3f, 0.002f, "far left: the lowest");
        }
        setup.useForTesting({});
    }
};

static Release0350MidiRangeTests release0350MidiRangeTests;

/* The range saved with the mapping and loaded again; a file from before without ranges is the whole range. */
class Release0350MidiSavedTests final : public juce::UnitTest
{
public:
    Release0350MidiSavedTests() : juce::UnitTest("0.35.0 MIDI learn list: ranges saved and loaded", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup");
        auto& setup = cm::ControllerSetup::instance();
        const auto file = tempFile();

        beginTest("a range is saved on this computer and read back");
        {
            setup.useFileForTesting(file);
            cm::ControllerMap map;
            map.link("brightness", cc(74), cm::Encoding::absolute);
            map.link("space", cc(75), cm::Encoding::absolute);
            (void) map.setRange("brightness", 0.25f, 0.75f);
            (void) map.setRange("space", 1.0f, 0.0f);
            setup.setMap(map);
            setup.useForTesting({});
            setup.useFileForTesting(file); // as another CoolSynth starting
            const auto* b = setup.map().linkOf(juce::String("brightness"));
            const auto* s = setup.map().linkOf(juce::String("space"));
            expect(b != nullptr && s != nullptr);
            if (b != nullptr && s != nullptr)
            {
                expectWithinAbsoluteError(b->low, 0.25f, 1.0e-5f);
                expectWithinAbsoluteError(b->high, 0.75f, 1.0e-5f);
                expectWithinAbsoluteError(s->low, 1.0f, 1.0e-5f, "turned round kept");
                expectWithinAbsoluteError(s->high, 0.0f, 1.0e-5f);
            }
            setup.useForTesting({});
            file.deleteFile();
        }

        beginTest("an older file without ranges loads as the whole range");
        {
            const juce::String old = R"({"version": 1, "name": "Your controller", "profile": "", "places": [],
                "settings": [{"parameter": "brightness", "control": {"kind": "cc", "channel": 1, "number": 74}, "encoding": "absolute"}],
                "miniLabDriver": true})";
            expect(file.replaceWithText(old));
            setup.useFileForTesting(file);
            const auto* b = setup.map().linkOf(juce::String("brightness"));
            expect(b != nullptr, "the old mapping read");
            if (b != nullptr)
            {
                expect(b->fullRange(), "the whole range");
                expectWithinAbsoluteError(b->low, 0.0f, 1.0e-6f);
                expectWithinAbsoluteError(b->high, 1.0f, 1.0e-6f);
            }
            setup.useForTesting({});
            file.deleteFile();
        }

        beginTest("a whole range writes nothing more than before; a setting learned again keeps its range and its row");
        {
            cm::ControllerMap map;
            map.link("brightness", cc(74), cm::Encoding::absolute);
            map.link("space", cc(75), cm::Encoding::absolute);
            const auto text = juce::JSON::toString(map.toVar());
            expect(! text.contains("\"low\"") && ! text.contains("\"high\""), "no range written for a whole one");
            (void) map.setRange("brightness", 0.1f, 0.2f);
            map.link("brightness", cc(80), cm::Encoding::absolute);
            expect(map.settings.size() == 2 && map.settings[0].parameterId == "brightness", "its row kept");
            expect(map.settings[0].control == cc(80));
            expectWithinAbsoluteError(map.settings[0].low, 0.1f, 1.0e-6f, "its range kept");
        }
    }
};

static Release0350MidiSavedTests release0350MidiSavedTests;

/* The learned list: its lines are the mapping's; × removes one, Remove all… the learned ones, each one undo step. */
class Release0350MidiListTests final : public juce::UnitTest
{
public:
    Release0350MidiListTests() : juce::UnitTest("0.35.0 MIDI learn list: the rows, remove one, remove all", "CoolSynth") {}

    void runTest() override
    {
        namespace card = coolsynth::ui::controllerCard;
        beginTest("Setup");
        auto& setup = cm::ControllerSetup::instance();
        auto map = someLearned(5);
        map.link(cm::Place::knob1, cc(90), cm::Encoding::absolute); // a guided setup's knob, which Remove all keeps
        setup.useForTesting(map);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        auto& model = synth->getInterfaceModel();

        beginTest("the list's rows match the mapping");
        {
            const auto rows = card::learnedLines(model);
            expectEquals(static_cast<int>(rows.size()), static_cast<int>(setup.map().settings.size()));
            for (std::size_t i = 0; i < rows.size() && i < setup.map().settings.size(); ++i)
            {
                const auto& s = setup.map().settings[i];
                expectEquals(rows[i].id, s.parameterId);
                expectEquals(rows[i].control, s.control.describe().replace(", channel ", " ch "));
                expectWithinAbsoluteError(rows[i].low, s.low, 1.0e-6f, "row " + juce::String(i + 1) + "'s lowest");
                expectWithinAbsoluteError(rows[i].high, s.high, 1.0e-6f, "row " + juce::String(i + 1) + "'s highest");
                expect(rows[i].moves.isNotEmpty());
            }
        }

        beginTest("a range set sets the mapping, one undo step");
        {
            const auto first = card::learnedLines(model).front();
            expect(card::setRange(*synth, first.id, first.moves, first.low, 0.5f));
            const auto* l = setup.map().linkOf(first.id);
            expect(l != nullptr && std::abs(l->high - 0.5f) < 1.0e-4f, "highest 50 %");
            expect(synth->undo());
            l = setup.map().linkOf(first.id);
            expect(l != nullptr && l->fullRange(), "undone: the whole range");
        }

        beginTest("x removes its row and the mapping; undo brings it back");
        {
            const auto second = card::learnedLines(model)[1];
            card::removeLearned(*synth, second.id, second.moves);
            expect(setup.map().linkOf(second.id) == nullptr, "removed");
            expectEquals(static_cast<int>(card::learnedLines(model).size()), 4);
            expectEquals(static_cast<int>(setup.map().settings.size()), 4);
            expect(synth->undo());
            expect(setup.map().linkOf(second.id) != nullptr, "back");
            expectEquals(static_cast<int>(card::learnedLines(model).size()), 5);
        }

        beginTest("Remove all removes the learned ones and keeps the guided setup's");
        {
            expect(card::removeAllLearned(*synth));
            expect(setup.map().settings.empty(), "the learned ones gone");
            expect(setup.map().linkOf(cm::Place::knob1) != nullptr, "the guided setup's knob kept");
            expect(card::learnedLines(model).empty());
            expect(synth->undo());
            expectEquals(static_cast<int>(setup.map().settings.size()), 5, "undone: all five back");
            expectEquals(static_cast<int>(card::learnedLines(model).size()), 5);
        }

        synth.reset();
        setup.useForTesting({});
    }
};

static Release0350MidiListTests release0350MidiListTests;
