// The app's MIDI channel: Omni plays every channel; one channel chosen plays that channel's notes, bend, pressure,
// controllers and program changes from the MIDI inputs and no other's. MIDI clock, a learn and learned controls hear
// every channel; the screen's keys, the MiniLab's own port and the MCP server's play whatever is chosen. A change lets go
// what the inputs hold. The plugin never filters. One UnitTest class each, the processors on the heap.

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/ControllerInput.h"
#include "interface/InterfaceModel.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "plugin/SynthAudioProcessor.h"

namespace
{
namespace midichannel
{
    namespace cm = coolsynth::midi;
    using Message = juce::MidiMessage;

    Message on(int channel, int note = 60) { return Message::noteOn(channel, note, static_cast<juce::uint8>(100)); }

    struct Rig
    {
        explicit Rig(bool app)
        {
            cm::ControllerSetup::instance().useForTesting({});
            synth->loadInit();
            synth->actAsAppForTesting(app);
            synth->prepareToPlay(48000.0, 128);
            run(0.1);
        }
        ~Rig() { cm::ControllerSetup::instance().useForTesting({}); }

        /** One block with these messages at the MIDI input; its loudest sample. */
        float play(std::initializer_list<Message> messages = {})
        {
            juce::AudioBuffer<float> buffer(2, 128);
            juce::MidiBuffer midi;
            for (const auto& m : messages)
                midi.addEvent(m, 0);
            buffer.clear();
            synth->processBlock(buffer, midi);
            synth->flushMappedControllerEventsSync();
            synth->showHeardKeysForTesting();
            return buffer.getMagnitude(0, buffer.getNumSamples());
        }
        /** That long with nothing new; the loudest sample. */
        float run(double seconds)
        {
            float loud = 0.0f;
            for (int i = 0; i < static_cast<int>(seconds * 48000.0 / 128.0); ++i)
                loud = std::max(loud, play());
            return loud;
        }
        /** Something sounds still, long after any release would have ended. */
        bool sounds()
        {
            run(4.0);
            return run(0.1) > 1.0e-4f;
        }
        bool keyLit(int note = 60) const { return synth->getKeyboardState().isNoteOnForChannels(0xffff, note); }

        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
    };
}
}

class MidiChannelFilterTests final : public juce::UnitTest
{
public:
    MidiChannelFilterTests() : juce::UnitTest("MIDI channel: what the app's MIDI inputs play", "CoolSynth") {}

    void runTest() override
    {
        using namespace midichannel;
        const juce::ScopedJuceInitialiser_GUI gui;

        beginTest("Omni, the default: notes, bend, mod wheel and program changes of every channel");
        {
            Rig r(true);
            expectEquals(r.synth->midiChannel(), 0);
            for (const int channel : { 1, 5, 16 })
            {
                r.play({ on(channel) });
                expect(r.keyLit() && r.run(0.1) > 1.0e-4f, "channel " + juce::String(channel));
                r.play({ Message::noteOff(channel, 60) });
                expect(! r.sounds());
                const auto before = r.synth->wheelsHeard();
                r.play({ Message::pitchWheel(channel, 9000), Message::controllerEvent(channel, 1, 20) });
                const auto after = r.synth->wheelsHeard();
                expect(after.bends == before.bends + 1 && after.mods == before.mods + 1);
                r.play({ Message::programChange(channel, 3) });
                expect(r.synth->followProgramChange());
                r.synth->loadInit();
            }
        }

        beginTest("Channel 5: its notes and wheels play; channel 1's do not, and light nothing on the screen");
        {
            Rig r(true);
            r.synth->setMidiChannel(5);
            const auto before = r.synth->wheelsHeard();
            r.play({ on(1), Message::pitchWheel(1, 9000), Message::controllerEvent(1, 1, 20), Message::programChange(1, 3) });
            expect(! r.keyLit() && r.run(0.2) < 1.0e-6f, "channel 1's key is not heard");
            auto after = r.synth->wheelsHeard();
            expect(after.bends == before.bends && after.mods == before.mods, "nor its wheels");
            expect(! r.synth->followProgramChange(), "nor its program change");

            r.play({ on(5), Message::pitchWheel(5, 9000), Message::controllerEvent(5, 1, 20) });
            expect(r.keyLit() && r.run(0.2) > 1.0e-4f, "channel 5 plays");
            after = r.synth->wheelsHeard();
            expect(after.bends == before.bends + 1 && after.mods == before.mods + 1);
            r.play({ Message::noteOff(1, 60), Message::allNotesOff(1) });
            expect(r.keyLit() && r.sounds(), "channel 1's release ends nothing of channel 5's");
            r.play({ Message::noteOff(5, 60) });
            expect(! r.sounds());
            r.play({ Message::programChange(5, 3) });
            expect(r.synth->followProgramChange());
        }

        beginTest("Channel 5: a sustain pedal on channel 1 holds nothing, one on channel 5 does");
        {
            Rig r(true);
            r.synth->setMidiChannel(5);
            r.play({ Message::controllerEvent(1, 64, 127), on(5) });
            r.play({ Message::noteOff(5, 60) });
            expect(! r.sounds());
            r.play({ Message::controllerEvent(5, 64, 127), on(5) });
            r.play({ Message::noteOff(5, 60) });
            expect(r.sounds(), "held by its own pedal");
        }

        beginTest("MIDI clock is followed whatever the channel");
        {
            Rig r(true);
            r.synth->chooseMidiClockIn(SynthAudioProcessor::clockTempo);
            r.synth->setMidiChannel(5);
            // 90 BPM: 36 pulses a second, one each 1333.3 samples
            double next = 0.0;
            for (int block = 0; block < 1500; ++block)
            {
                if (next < (block + 1) * 128.0)
                {
                    r.play({ Message::midiClock() });
                    next += 48000.0 * 60.0 / 90.0 / 24.0;
                }
                else
                    r.play();
            }
            expectWithinAbsoluteError(r.synth->followedClockTempo(), 90.0, 3.0);
        }
    }
};

static MidiChannelFilterTests midiChannelFilterTests;

class MidiChannelOthersTests final : public juce::UnitTest
{
public:
    MidiChannelOthersTests() : juce::UnitTest("MIDI channel: what it never filters", "CoolSynth") {}

    void runTest() override
    {
        using namespace midichannel;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();

        beginTest("Channel 5: a learn hears channel 1, and the control learned there works");
        {
            Rig r(true);
            r.synth->setMidiChannel(5);
            cm::ControllerSetup::Heard heard;
            bool done = false;
            (void) setup.learn(&r.synth->getControllerInput(), cm::ControllerSetup::Expect::turn, [&](const cm::ControllerSetup::Heard& h) { heard = h; done = true; });
            for (const int value : { 10, 40, 80, 120, 80, 40 })
                r.play({ Message::controllerEvent(1, 21, value) });
            setup.finishLearningNow();
            expect(done && heard.control.number == 21 && heard.control.channel == 1, heard.control.describe());

            cm::ControllerMap map;
            map.link(cm::Place::knob7, { cm::ControlId::Kind::cc, 1, 21 }, cm::Encoding::absolute);
            map.link(cm::Place::pad1, { cm::ControlId::Kind::note, 10, 36 }, cm::Encoding::absolute);
            setup.useForTesting(map);
            auto* knob = r.synth->getInterfaceModel().controllerKnobParameter(7);
            expect(knob != nullptr);
            r.play({ Message::controllerEvent(1, 21, 0) });
            r.play({ Message::controllerEvent(1, 21, 127) });
            expectWithinAbsoluteError(knob->getValue(), 1.0f, 1.0e-4f);
            r.play({ on(10, 36) });
            expect(r.run(0.1) < 1.0e-6f, "a linked pad plays no note, as ever");
        }

        beginTest("Channel 5: a key on channel 1 is no key of the player's, so a pad there can be learned (K14)");
        {
            Rig r(true);
            r.synth->setMidiChannel(5);
            r.play({ on(5), on(1, 36) });
            bool done = false;
            (void) setup.learn(&r.synth->getControllerInput(), cm::ControllerSetup::Expect::press, [&](const cm::ControllerSetup::Heard&) { done = true; });
            r.play({ on(5, 62) });
            expect(! done, "channel 5's are the keys");
            r.play({ on(1, 36) });
            expect(done, "channel 1's pad is taken");
            setup.stopAllLearning();
        }

        beginTest("Channel 5: the screen's keys, the MiniLab's port and the panel's strips play");
        {
            Rig r(true);
            r.synth->setMidiChannel(5);
            r.synth->getKeyboardState().noteOn(1, 60, 0.8f);
            expect(r.run(0.2) > 1.0e-4f, "a clicked key");
            r.synth->getKeyboardState().noteOff(1, 60, 0.0f);
            expect(! r.sounds());
            expect(r.synth->pushLiveMidi(on(1)));
            expect(r.run(0.2) > 1.0e-4f, "the MiniLab's own port");
            expect(r.synth->pushLiveMidi(Message::noteOff(1, 60)));
            expect(! r.sounds());
            expect(r.synth->pushPanelMidi(on(1)));
            expect(r.run(0.2) > 1.0e-4f, "the panel's");
        }

        beginTest("Channel 5: the MCP server's keys and its controller moves on channel 1 play, a learned control's too");
        {
            Rig r(true);
            r.synth->setMidiChannel(5);
            r.synth->getKeyboardState().noteOn(1, 64, 0.8f); // its play tool's notes are the screen's keys
            expect(r.run(0.2) > 1.0e-4f);
            const auto before = r.synth->wheelsHeard();
            expect(r.synth->pushToolMidi(Message::controllerEvent(1, 1, 77)));
            r.play();
            const auto after = r.synth->wheelsHeard();
            expect(after.mods == before.mods + 1 && after.mod == 77);
            expect(r.synth->pushToolMidi(Message::controllerEvent(1, 64, 127)));
            r.play();
            r.synth->getKeyboardState().noteOff(1, 64, 0.0f);
            expect(r.sounds(), "its sustain holds the note");

            cm::ControllerMap map;
            map.link(cm::Place::knob7, { cm::ControlId::Kind::cc, 1, 21 }, cm::Encoding::absolute);
            setup.useForTesting(map);
            auto* knob = r.synth->getInterfaceModel().controllerKnobParameter(7);
            expect(r.synth->pushToolMidi(Message::controllerEvent(1, 21, 0)));
            r.play();
            expect(r.synth->pushToolMidi(Message::controllerEvent(1, 21, 127)));
            r.play();
            expect(knob != nullptr && std::abs(knob->getValue() - 1.0f) < 1.0e-4f, "a learned control");
        }

        beginTest("The plugin never filters, whatever the number says");
        {
            Rig r(false);
            r.synth->setMidiChannel(5);
            const auto before = r.synth->wheelsHeard();
            r.play({ on(1), Message::pitchWheel(1, 9000), Message::controllerEvent(1, 1, 20) });
            expect(r.keyLit() && r.run(0.2) > 1.0e-4f);
            const auto after = r.synth->wheelsHeard();
            expect(after.bends == before.bends + 1 && after.mods == before.mods + 1);
            r.synth->setMidiChannel(7);
            expect(r.sounds(), "and a change lets go nothing");
        }
    }
};

static MidiChannelOthersTests midiChannelOthersTests;

class MidiChannelChangeTests final : public juce::UnitTest
{
public:
    MidiChannelChangeTests() : juce::UnitTest("MIDI channel: a change leaves no note held", "CoolSynth") {}

    void runTest() override
    {
        using namespace midichannel;
        const juce::ScopedJuceInitialiser_GUI gui;

        beginTest("A key held as the channel changes ends, on the screen too; its own release later does no harm");
        for (const int from : { 0, 1 })
        {
            Rig r(true);
            r.synth->setMidiChannel(from);
            r.play({ on(1) });
            expect(r.sounds() && r.keyLit(), "it holds until then");
            r.synth->setMidiChannel(5);
            r.play();
            r.play();
            expect(! r.keyLit(), "the key up on the screen");
            expect(! r.sounds());
            r.play({ Message::noteOff(1, 60) });
            r.play({ on(5) });
            expect(r.sounds(), "the same key on channel 5 plays and holds");
            r.play({ Message::noteOff(5, 60) });
            expect(! r.sounds());
        }

        beginTest("The sustain pedal held on the old channel is let go");
        {
            Rig r(true);
            r.play({ Message::controllerEvent(1, 64, 127), on(1) });
            r.play({ Message::noteOff(1, 60) });
            expect(r.sounds(), "the pedal holds it");
            r.synth->setMidiChannel(5);
            expect(! r.sounds());
            r.play({ on(5) });
            r.play({ Message::noteOff(5, 60) });
            expect(! r.sounds(), "and holds nothing after");
        }

        beginTest("A bend held on the old channel goes back to the middle");
        {
            Rig r(true);
            r.play({ Message::pitchWheel(1, 16383) });
            r.synth->setMidiChannel(5);
            r.play();
            expectEquals(r.synth->wheelsHeard().bend, 8192);
        }

        beginTest("A key held on the screen stays");
        {
            Rig r(true);
            r.synth->getKeyboardState().noteOn(1, 67, 0.8f);
            r.play();
            r.synth->setMidiChannel(5);
            expect(r.sounds() && r.keyLit(67));
        }

        beginTest("A note that came twice (D216) before the change leaves no release waiting to be swallowed");
        {
            Rig r(true);
            r.play({ on(1), on(2) }); // the copy, dropped with one release
            r.synth->setMidiChannel(5);
            r.play();
            r.run(0.1);
            r.play({ on(5) });
            r.play({ Message::noteOff(5, 60) });
            expect(! r.sounds());
        }
    }
};

static MidiChannelChangeTests midiChannelChangeTests;
