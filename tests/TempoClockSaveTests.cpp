// 0.23.0 (TODO 25, D235; D554's fault 9): MIDI clock in with Auto, the MiniLab's Tap, a tempo per sound, and the save
// that keeps an edit made just before it. The clock follower alone (src/midi/MidiClockFollower.h): a fed clock at 90, 120
// and 174 BPM reads back steadily, exactly and with jitter; a stopped clock is let go and its last tempo kept; Start,
// Stop, Continue and Song Position give the beat. The processor: a clock in its MIDI is the tempo where no host gives
// one, a host's tempo comes first, the app keeps the last clock tempo. Tap: taps at a steady interval give the tempo,
// by the processor and by the MiniLab's Tap button (CC 109). A sound that brings its own tempo sets the app's on load; an
// old one leaves it. A pinned knob's move just before a save is in the saved state. Processors on the heap, each check
// in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/InterfaceModel.h"
#include "interface/MiniLab3Driver.h"
#include "midi/MidiClockFollower.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
namespace tcs
{
    namespace pv3 = coolsynth::parameters::v3;
    using Follower = coolsynth::midi::MidiClockFollower;
    constexpr double rate = 48000.0;

    /** A pulse's place in samples at `bpm`, the n-th from 0, on whole samples as a block places it. */
    double pulseTime(double bpm, long long n, double offset = 0.0)
    {
        return std::round(offset + static_cast<double>(n) * rate * 60.0 / (Follower::pulsesPerQuarter * bpm));
    }

    /** A small steady generator for jitter, the same every run. */
    struct Jitter
    {
        std::uint32_t state = 12345u;
        /** Uniform in [-limit, limit]. */
        double next(double limit)
        {
            state = state * 1664525u + 1013904223u;
            return limit * (2.0 * static_cast<double>(state >> 8) / static_cast<double>(1u << 24) - 1.0);
        }
    };

    juce::RangedAudioParameter* param(SynthAudioProcessor& synth, const juce::String& id) { return synth.getValueTreeState().getParameter(id); }

    std::unique_ptr<juce::XmlElement> stateXml(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    /** A parameter's value as a saved state writes it (its PARAM child), NaN when the state does not name it. */
    double savedValue(const juce::XmlElement& state, const juce::String& id)
    {
        double found = std::numeric_limits<double>::quiet_NaN();
        std::function<void(const juce::XmlElement&)> look = [&](const juce::XmlElement& e)
        {
            for (auto* child : e.getChildIterator())
            {
                if (child->hasTagName("PARAM") && child->getStringAttribute("id") == id)
                {
                    found = child->getDoubleAttribute("value");
                    return;
                }
                if (child->getTagName() != "REVERT") // Revert's record holds the values as loaded, not as played
                    look(*child);
            }
        };
        look(state);
        return found;
    }

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return 0;
    }

    /** A host that gives a tempo and does not play. */
    struct FixedTempoHead final : juce::AudioPlayHead
    {
        double bpm = 100.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm(bpm);
            info.setIsPlaying(false);
            return info;
        }
    };

    /** Blocks of 512 at 48 kHz with a clock at `bpm` in their MIDI from `fromBlock` to `toBlock` (exclusive), a Start
        before the first pulse when `start`. */
    struct ClockRig
    {
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        juce::AudioBuffer<float> buffer { 2, 512 };
        juce::MidiBuffer midi;
        long long block = 0;
        long long pulse = 0;

        ClockRig()
        {
            synth->ignoreLoadForTesting(true);
            synth->prepareToPlay(rate, 512);
        }

        void run(int blocks, double bpm, bool withClock, bool start = false)
        {
            for (int b = 0; b < blocks; ++b, ++block)
            {
                midi.clear();
                const double first = static_cast<double>(block * 512), end = first + 512.0;
                if (withClock)
                {
                    if (start)
                    {
                        midi.addEvent(juce::MidiMessage::midiStart(), 0);
                        start = false;
                    }
                    for (double t = pulseTime(bpm, pulse, clockOrigin); t < end; t = pulseTime(bpm, pulse, clockOrigin))
                    {
                        midi.addEvent(juce::MidiMessage::midiClock(), juce::jlimit(0, 511, static_cast<int>(t - first)));
                        ++pulse;
                    }
                }
                buffer.clear();
                synth->processBlock(buffer, midi);
            }
        }

        /** The clock starts again from the block it is in (after a pause). */
        void restartClock()
        {
            pulse = 0;
            clockOrigin = static_cast<double>(block * 512);
        }

        double clockOrigin = 0.0;
    };
}
using tcs::Follower; // the test classes' own name for it (the builder's repair: it was tcs's alone)
}

// ---- The follower alone --------------------------------------------------------------------------------------------

class TempoClockFollowerTests final : public juce::UnitTest
{
public:
    TempoClockFollowerTests() : juce::UnitTest("Tempo (0.23.0): the MIDI clock follower, steady, jittery, lost, the beat", "Interface") {}

    void runTest() override
    {
        steady();
        jittery();
        lost();
        jump();
        beat();
    }

    /** Four beats in, the reading over the next eight: its error and its spread. */
    void readBack(double bpm, double jitterMs, double tolerance, double spreadAllowed, const juce::String& what)
    {
        Follower f;
        f.prepare(tcs::rate);
        tcs::Jitter jitter;
        const long long settle = 4 * Follower::pulsesPerQuarter, watch = 8 * Follower::pulsesPerQuarter;
        double low = 1.0e9, high = -1.0e9;
        bool followedAll = true;
        for (long long n = 0; n < settle + watch; ++n)
        {
            f.clock(tcs::pulseTime(bpm, n) + std::round(jitter.next(jitterMs * tcs::rate / 1000.0)));
            if (n >= settle)
            {
                followedAll = followedAll && f.following();
                low = juce::jmin(low, f.bpm());
                high = juce::jmax(high, f.bpm());
            }
        }
        expect(followedAll, what + ": followed throughout");
        expectWithinAbsoluteError(low, bpm, tolerance, what + ": the lowest reading");
        expectWithinAbsoluteError(high, bpm, tolerance, what + ": the highest reading");
        expect(high - low <= spreadAllowed + 1.0e-9, what + ": steady, the reading moved " + juce::String(high - low, 3) + " BPM");
        logMessage(what + ": " + juce::String(low, 2) + " to " + juce::String(high, 2) + " BPM, measured " + juce::String(f.measuredBpm(), 4));
    }

    void steady()
    {
        beginTest("A steady clock at 90, 120 and 174 BPM reads back within 0.05 BPM and does not move");
        for (const double bpm : { 90.0, 120.0, 174.0 })
            readBack(bpm, 0.0, 0.05 + 1.0e-6, 0.0, juce::String(bpm, 0) + " BPM, steady");
        Follower f;
        f.prepare(tcs::rate);
        for (long long n = 0; n < Follower::pulsesBeforeFollowing - 1; ++n)
            f.clock(tcs::pulseTime(120.0, n));
        expect(! f.following(), "not before a beat of pulses");
        f.clock(tcs::pulseTime(120.0, Follower::pulsesBeforeFollowing - 1));
        expect(f.following(), "following after a beat");
    }

    void jittery()
    {
        beginTest("A clock whose pulses jitter by up to 0.25 ms reads within 0.15 BPM, moving at most one step");
        for (const double bpm : { 90.0, 120.0, 174.0 })
            readBack(bpm, 0.25, 0.15, 0.2, juce::String(bpm, 0) + " BPM, 0.25 ms of jitter");
    }

    void lost()
    {
        beginTest("A clock silent for 500 ms is let go, its last reading kept; not before");
        Follower f;
        f.prepare(tcs::rate);
        long long n = 0;
        for (; n < 3 * Follower::pulsesPerQuarter; ++n)
            f.clock(tcs::pulseTime(120.0, n));
        const double last = tcs::pulseTime(120.0, n - 1);
        expect(! f.advance(last + 0.4 * tcs::rate), "400 ms: still following");
        expect(f.following());
        expect(f.advance(last + 0.6 * tcs::rate), "600 ms: let go");
        expect(! f.following(), "no longer following");
        expectWithinAbsoluteError(f.bpm(), 0.0, 1.0e-9, "no reading while not following");
        expectWithinAbsoluteError(f.lastReading(), 120.0, 0.05, "the last reading kept for whoever keeps the tempo");
        expect(! f.advance(last + 2.0 * tcs::rate), "said once");
    }

    void jump()
    {
        beginTest("A jump from 120 to 90 BPM is followed within a beat");
        Follower f;
        f.prepare(tcs::rate);
        long long n = 0;
        for (; n < 4 * Follower::pulsesPerQuarter; ++n)
            f.clock(tcs::pulseTime(120.0, n));
        const double from = tcs::pulseTime(120.0, n - 1); // the last pulse at 120; the next comes a 90's interval later
        for (long long k = 0; k < Follower::pulsesPerQuarter; ++k)
            f.clock(from + tcs::pulseTime(90.0, k + 1));
        expectWithinAbsoluteError(f.bpm(), 90.0, 0.15, "90 after a beat at 90");
    }

    void beat()
    {
        beginTest("Start: the next pulse is beat 0, a beat is 24 pulses; Stop keeps the place; Song Position and Continue go on from it");
        Follower f;
        f.prepare(tcs::rate);
        long long n = 0;
        for (; n < 2 * Follower::pulsesPerQuarter; ++n)
            f.clock(tcs::pulseTime(120.0, n)); // running before Start: tempo only
        expect(! f.playing(), "not playing before Start");
        f.start();
        expect(f.playing(), "playing after Start");
        const long long first = n;
        for (; n < first + Follower::pulsesPerQuarter + 1; ++n)
            f.clock(tcs::pulseTime(120.0, n));
        expectWithinAbsoluteError(f.beatsAt(tcs::pulseTime(120.0, first)), 0.0, 1.0e-6, "the first pulse after Start is beat 0");
        expectWithinAbsoluteError(f.beatsAt(tcs::pulseTime(120.0, first + 24)), 1.0, 1.0e-6, "24 pulses on: beat 1");
        const double halfway = 0.5 * (tcs::pulseTime(120.0, first + 24) + tcs::pulseTime(120.0, first + 25));
        expectWithinAbsoluteError(f.beatsAt(halfway), 1.0 + 0.5 / 24.0, 1.0e-3, "between pulses at the measured rate");
        f.stop();
        expect(! f.playing(), "Stop");
        f.songPosition(16); // bar 2 of 4/4: 16 sixteenths, 4 beats
        f.proceed();
        f.clock(tcs::pulseTime(120.0, n));
        expectWithinAbsoluteError(f.beatsAt(tcs::pulseTime(120.0, n)), 4.0, 1.0e-6, "Continue after Song Position 16: beat 4");
    }
};

static TempoClockFollowerTests tempoClockFollowerTests;

// ---- The processor -------------------------------------------------------------------------------------------------

class TempoClockProcessorTests final : public juce::UnitTest
{
public:
    TempoClockProcessorTests() : juce::UnitTest("Tempo (0.23.0): MIDI clock in the processor, Auto, the host first, the fall-back", "Interface") {}

    void runTest() override
    {
        follows();
        hostFirst();
        off();
    }

    void follows()
    {
        beginTest("A clock at 120 in the MIDI: the sound's tempo is the clock's; stopped, the app keeps it");
        auto rig = std::make_unique<tcs::ClockRig>();
        auto& synth = *rig->synth;
        synth.actAsAppForTesting(true);
        synth.chooseMidiClockIn(SynthAudioProcessor::clockTempoAndTransport);
        synth.chooseAppTempo(100.0);
        rig->run(200, 120.0, true, true); // about 2.1 s, four beats of it
        expectWithinAbsoluteError(synth.followedClockTempo(), 120.0, 0.05, "the clock followed");
        expectWithinAbsoluteError(static_cast<double>(synth.tempoBpm()), 120.0, 0.05, "the tempo used is the clock's");
        synth.followClockTempo(); // the timer's tick
        expectWithinAbsoluteError(synth.appTempo(), 120.0, 0.05, "the app's tempo follows it");
        rig->run(60, 120.0, false); // 640 ms with no pulse
        expectWithinAbsoluteError(synth.followedClockTempo(), 0.0, 1.0e-9, "let go after 500 ms");
        synth.followClockTempo();
        expectWithinAbsoluteError(synth.appTempo(), 120.0, 0.05, "the last clock tempo kept (D235)");
        expectWithinAbsoluteError(static_cast<double>(synth.tempoBpm()), 120.0, 0.05, "and used");

        beginTest("The clock comes back at 174: followed again");
        rig->restartClock();
        rig->run(200, 174.0, true);
        expectWithinAbsoluteError(synth.followedClockTempo(), 174.0, 0.15, "174 followed");
        synth.chooseMidiClockIn(SynthAudioProcessor::clockTempoAndTransport);
    }

    void hostFirst()
    {
        beginTest("In a host that gives a tempo, the host's comes first");
        auto rig = std::make_unique<tcs::ClockRig>();
        tcs::FixedTempoHead head;
        rig->synth->setPlayHead(&head);
        rig->run(200, 120.0, true, true);
        expectWithinAbsoluteError(rig->synth->followedClockTempo(), 0.0, 1.0e-9, "no clock followed");
        expectWithinAbsoluteError(static_cast<double>(rig->synth->tempoBpm()), 100.0, 1.0e-3, "the host's 100");
        rig->synth->setPlayHead(nullptr);
    }

    void off()
    {
        beginTest("MIDI clock in Off: the clock is not followed");
        auto rig = std::make_unique<tcs::ClockRig>();
        rig->synth->actAsAppForTesting(true);
        rig->synth->chooseAppTempo(100.0);
        rig->synth->chooseMidiClockIn(SynthAudioProcessor::clockOff);
        rig->run(200, 120.0, true, true);
        expectWithinAbsoluteError(rig->synth->followedClockTempo(), 0.0, 1.0e-9, "none followed");
        expectWithinAbsoluteError(static_cast<double>(rig->synth->tempoBpm()), 100.0, 0.05, "the app's own tempo");
    }
};

static TempoClockProcessorTests tempoClockProcessorTests;

// ---- Tap -----------------------------------------------------------------------------------------------------------

class TempoTapTests final : public juce::UnitTest
{
public:
    TempoTapTests() : juce::UnitTest("Tempo (0.23.0): the MiniLab's Tap button", "Interface") {}

    void runTest() override
    {
        processor();
        button();
    }

    void processor()
    {
        beginTest("Taps every 500 ms give 120; after a pause, every 400 ms give 150; outside the app nothing");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        synth->chooseAppTempo(90.0);
        expect(! synth->tapAppTempo(10000.0).has_value(), "a first tap sets nothing");
        for (int k = 1; k < 6; ++k)
            (void) synth->tapAppTempo(10000.0 + 500.0 * k);
        expectWithinAbsoluteError(synth->appTempo(), 120.0, 0.05, "120");
        for (int k = 0; k < 6; ++k)
            (void) synth->tapAppTempo(20000.0 + 400.0 * k);
        expectWithinAbsoluteError(synth->appTempo(), 150.0, 0.05, "150 after a pause");
        for (int k = 0; k < 4; ++k)
            (void) synth->tapAppTempo(30000.0 + 100.0 * k);
        expectWithinAbsoluteError(synth->appTempo(), 240.0, 0.05, "600 held to the top, 240");
        synth->actAsAppForTesting(false);
        expect(! synth->tapAppTempo(40000.0).has_value() && ! synth->tapAppTempo(40500.0).has_value(), "a plugin's taps set nothing");
    }

    void button()
    {
        beginTest("The MiniLab's Tap button (CC 109, decoded as Tap) taps the app's tempo by the messages' times");
        namespace ml = coolsynth::midi::minilab3;
        expect(ml::decode(juce::MidiMessage::controllerEvent(1, ml::tapController, 127)).kind == ml::Control::Kind::tap, "CC 109 is Tap");
        expect(ml::decode(juce::MidiMessage::controllerEvent(1, ml::tapController, 0)).value == 0, "released");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        synth->chooseAppTempo(90.0);
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(synth->getInterfaceModel(), *synth, coolsynth::ui::MiniLab3Driver::ForTesting {});
        for (int k = 0; k < 4; ++k)
        {
            auto press = juce::MidiMessage::controllerEvent(1, ml::tapController, 127);
            press.setTimeStamp(100.0 + 0.6 * k); // seconds, as a MIDI input stamps them
            driver->feedForTesting(press);
            auto release = juce::MidiMessage::controllerEvent(1, ml::tapController, 0);
            release.setTimeStamp(100.05 + 0.6 * k);
            driver->feedForTesting(release);
        }
        expectWithinAbsoluteError(synth->appTempo(), 100.0, 0.05, "four taps 600 ms apart: 100");
        driver = nullptr;
    }
};

static TempoTapTests tempoTapTests;

// ---- A tempo per sound ---------------------------------------------------------------------------------------------

class TempoPerSoundTests final : public juce::UnitTest
{
public:
    TempoPerSoundTests() : juce::UnitTest("Tempo (0.23.0): a sound that brings its own tempo; an old one leaves the app's", "Interface") {}

    void runTest() override
    {
        beginTest("The flag's parameter is declared");
        auto maker = std::make_unique<SynthAudioProcessor>();
        expect(maker->canKeepTempoWithSound(), juce::String(SynthAudioProcessor::soundOwnTempoId) + " is not declared yet");
        if (! maker->canKeepTempoWithSound())
            return;
        applied(*maker);
        oldSound();
    }

    void applied(SynthAudioProcessor& maker)
    {
        beginTest("Saved with Own tempo at 97: loaded in the app, the app's tempo is 97");
        maker.actAsAppForTesting(true);
        maker.chooseAppTempo(97.0);
        maker.keepTempoWithSound(true);
        expect(maker.soundBringsTempo(), "the sound brings its tempo");
        if (auto* tempo = param(maker, coolsynth::parameters::ids::arpInternalTempoBpm))
            expectWithinAbsoluteError(static_cast<double>(tempo->convertFrom0to1(tempo->getValue())), 97.0, 0.05, "its tempo the one in use");
        juce::MemoryBlock state;
        maker.getStateInformation(state);

        auto loader = std::make_unique<SynthAudioProcessor>();
        loader->actAsAppForTesting(true);
        loader->chooseAppTempo(130.0);
        loader->followSoundTempo(); // what was there before is looked at
        loader->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        loader->followSoundTempo(); // the timer's tick after the load
        expectWithinAbsoluteError(loader->appTempo(), 97.0, 0.05, "97 taken");
        loader->chooseAppTempo(110.0);
        loader->followSoundTempo();
        expectWithinAbsoluteError(loader->appTempo(), 110.0, 0.05, "TAP after it still works: no load, no change");

        beginTest("Own tempo off: the next save brings none");
        maker.keepTempoWithSound(false);
        expect(! maker.soundBringsTempo());
    }

    void oldSound()
    {
        beginTest("A sound without its own tempo, and a factory sound, leave the app's tempo as it is");
        auto maker = std::make_unique<SynthAudioProcessor>();
        if (auto* tempo = param(*maker, coolsynth::parameters::ids::arpInternalTempoBpm))
            tempo->setValueNotifyingHost(tempo->convertTo0to1(80.0f)); // a tempo of its own, not brought
        juce::MemoryBlock state;
        maker->getStateInformation(state);
        auto loader = std::make_unique<SynthAudioProcessor>();
        loader->actAsAppForTesting(true);
        loader->chooseAppTempo(130.0);
        loader->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        loader->followSoundTempo();
        expectWithinAbsoluteError(loader->appTempo(), 130.0, 0.05, "130 kept");
        loader->setCurrentProgram(tcs::presetNamed("Basic Arp"));
        loader->followSoundTempo();
        expectWithinAbsoluteError(loader->appTempo(), 130.0, 0.05, "a factory sound: 130 kept");
    }

    static juce::RangedAudioParameter* param(SynthAudioProcessor& synth, const juce::String& id) { return tcs::param(synth, id); }
};

static TempoPerSoundTests tempoPerSoundTests;

// ---- The save within 10 ms -----------------------------------------------------------------------------------------

class SaveJustAfterMoveTests final : public juce::UnitTest
{
public:
    SaveJustAfterMoveTests() : juce::UnitTest("Save (0.23.0): a pinned knob's move just before a save is in the saved state", "Pins") {}

    void runTest() override
    {
        waiting();
        afterBlock();
    }

    /** A synth with layer A's Volume... a setting pinned on knob 1: Supersaw, the first filter's Cutoff. */
    static std::unique_ptr<SynthAudioProcessor> pinned(const juce::String& id)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(tcs::presetNamed("Supersaw"));
        synth->pinToKnob(id, 0);
        synth->mirrorPinsForTesting(); // settled
        return synth;
    }

    /** The setting's id: the first of these that can be pinned. */
    static juce::String pinnable(SynthAudioProcessor& synth)
    {
        for (const char* id : { "pA.p1.p1", "pA.g1.level", "brightness" })
            if (synth.canPin(id))
                return id;
        return {};
    }

    void waiting()
    {
        beginTest("The host moves knob 1 and saves before any audio block: the setting's new value is saved");
        auto probe = std::make_unique<SynthAudioProcessor>();
        const auto id = pinnable(*probe);
        expect(id.isNotEmpty(), "a setting to pin");
        if (id.isEmpty())
            return;
        auto synth = pinned(id);
        auto* knob = dynamic_cast<tcs::pv3::MacroParameter*>(tcs::param(*synth, tcs::pv3::macroParameterId(1)));
        auto* target = tcs::param(*synth, id);
        expect(knob != nullptr && target != nullptr && knob->target() == target, "knob 1 is " + id);
        if (knob == nullptr || target == nullptr)
            return;
        const float written = target->getValue() < 0.5f ? 0.8f : 0.2f;
        knob->setValueNotifyingHost(written); // as a host's automation writes it
        const auto xml = tcs::stateXml(*synth);
        expect(xml != nullptr);
        if (xml == nullptr)
            return;
        expectWithinAbsoluteError(tcs::savedValue(*xml, id), static_cast<double>(target->convertFrom0to1(written)), 1.0e-4,
                                  "the waiting write saved");
    }

    void afterBlock()
    {
        beginTest("The block took the move and the host has not been told yet: the new value is saved; after, too");
        auto probe = std::make_unique<SynthAudioProcessor>();
        const auto id = pinnable(*probe);
        if (id.isEmpty())
            return;
        auto synth = pinned(id);
        synth->ignoreLoadForTesting(true);
        synth->prepareToPlay(tcs::rate, 512);
        auto* knob = dynamic_cast<tcs::pv3::MacroParameter*>(tcs::param(*synth, tcs::pv3::macroParameterId(1)));
        auto* target = tcs::param(*synth, id);
        if (knob == nullptr || target == nullptr)
            return;
        const float written = target->getValue() < 0.5f ? 0.75f : 0.25f;
        knob->setValueNotifyingHost(written);
        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        synth->processBlock(buffer, midi); // mirrorPins: stored quietly, the host told later (D534)
        const double expected = target->convertFrom0to1(written);
        if (const auto xml = tcs::stateXml(*synth))
            expectWithinAbsoluteError(tcs::savedValue(*xml, id), expected, 1.0e-4, "saved between the block and the telling");
        synth->tellPinMovesForTesting(); // the teller's tick
        if (const auto xml = tcs::stateXml(*synth))
            expectWithinAbsoluteError(tcs::savedValue(*xml, id), expected, 1.0e-4, "and after it");
    }
};

static SaveJustAfterMoveTests saveJustAfterMoveTests;
