// A new sound never needs Stop (CoolSynth 0.10.4): every way a sound is loaded, while notes are held, released notes
// ring, effect tails ring, the pedal or the screen's Hold holds notes, or an arp runs or is latched, played through
// the whole processor. After the load the sound before is gone within its 10 ms fade (EngineV3::killFadeSeconds; the
// output DC blocker's 5 Hz settling, far under it, is over within 150 ms),
// stays gone when the keys and the pedal come up later, the switch is no rougher than the sound itself (the click
// detector's rule, D171), and a key pressed after the load plays the new sound at once.

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

#include "interface/InterfaceModel.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 256;
    constexpr float silentLevel = 1.0e-4f;  // -80 dBFS: nothing of the sound before
    constexpr float settlingLevel = 1.0e-2f; // -40 dBFS: from 20 to 150 ms only the output DC blocker settles (5 Hz, D426)
    constexpr float audibleFloor = 1.0e-3f; // the click detector's: a second difference under it is not heard
    constexpr float clickRatio = 1.5f;      // the click detector's: half again as rough as the sound itself

    std::size_t samplesFor(double seconds) { return static_cast<std::size_t>(std::lround(seconds * rate)); }

    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** A processor whose output is kept. */
    struct Rig
    {
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        juce::AudioBuffer<float> buffer { 2, blockSize };
        juce::MidiBuffer midi;
        std::vector<float> left, right;

        Rig()
        {
            synth->ignoreLoadForTesting(true);
            synth->setPlayConfigDetails(0, 2, rate, blockSize);
            synth->prepareToPlay(rate, blockSize);
            left.reserve(samplesFor(6.0));
            right.reserve(samplesFor(6.0));
        }

        void play(double seconds)
        {
            const auto blocks = (samplesFor(seconds) + blockSize - 1) / blockSize;
            for (std::size_t b = 0; b < blocks; ++b)
            {
                buffer.clear();
                synth->processBlock(buffer, midi);
                midi.clear();
                left.insert(left.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize);
                right.insert(right.end(), buffer.getReadPointer(1), buffer.getReadPointer(1) + blockSize);
            }
        }

        [[nodiscard]] std::size_t now() const noexcept { return left.size(); }

        void load(int program)
        {
            synth->loadSound(program);
            synth->loadSampledInstrumentsNow();
        }

        void keys(std::initializer_list<int> notes, bool down)
        {
            for (const int note : notes)
                midi.addEvent(down ? juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)) : juce::MidiMessage::noteOff(1, note), 0);
        }

        void pedal(bool down) { midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, down ? 127 : 0), 0); }

        bool set(const juce::String& id, float plain)
        {
            auto* p = synth->getValueTreeState().getParameter(id);
            if (p == nullptr)
                return false;
            p->setValueNotifyingHost(p->convertTo0to1(plain));
            return true;
        }

        bool setNormalised(const juce::String& id, float value)
        {
            auto* p = synth->getValueTreeState().getParameter(id);
            if (p == nullptr)
                return false;
            p->setValueNotifyingHost(value);
            return true;
        }

        [[nodiscard]] float peak(std::size_t from, std::size_t to) const noexcept
        {
            float p = 0.0f;
            for (std::size_t i = from; i < std::min(to, left.size()); ++i)
                p = std::max({ p, std::abs(left[i]), std::abs(right[i]) });
            return p;
        }

        [[nodiscard]] float rms(std::size_t from, std::size_t to) const noexcept
        {
            double sum = 0.0;
            std::size_t n = 0;
            for (std::size_t i = from; i < std::min(to, left.size()); ++i, ++n)
                sum += 0.5 * (static_cast<double>(left[i]) * left[i] + static_cast<double>(right[i]) * right[i]);
            return n > 0 ? static_cast<float>(std::sqrt(sum / static_cast<double>(n))) : 0.0f;
        }

        /** The click detector's roughness: the largest second difference in [from, to), both channels. */
        [[nodiscard]] float roughness(std::size_t from, std::size_t to) const noexcept
        {
            from = std::max<std::size_t>(from, 2);
            float worst = 0.0f;
            for (const auto* channel : { &left, &right })
                for (std::size_t i = from; i < std::min(to, channel->size()); ++i)
                    worst = std::max(worst, std::abs((*channel)[i] - 2.0f * (*channel)[i - 1] + (*channel)[i - 2]));
            return worst;
        }

        /** The first sample at or after `from` louder than -60 dBFS, or `to`. */
        [[nodiscard]] std::size_t firstHeard(std::size_t from, std::size_t to) const noexcept
        {
            for (std::size_t i = from; i < std::min(to, left.size()); ++i)
                if (std::max(std::abs(left[i]), std::abs(right[i])) > 1.0e-3f)
                    return i;
            return to;
        }
    };

    juce::String db(float gain) { return juce::String(juce::Decibels::gainToDecibels(gain, -240.0f), 1) + " dBFS"; }

    /** What is set up and played before the load, and let go after it. */
    struct Situation
    {
        juce::String name;
        juce::String sound;                       // the sound loaded first
        std::function<bool(Rig&)> setUp;          // edits after its load (false: a setting was not found)
        std::function<void(Rig&)> before;         // played up to the load (the rig plays `lead` after it)
        std::function<void(Rig&)> after;          // let go after the load
        double lead = 0.5;                        // seconds from `before` to the load
    };

    /** A way a sound is loaded. `load` returns false if the route could not load. */
    struct Route
    {
        juce::String name;
        std::function<void(Rig&)> prepare;        // before the situation's sound (undo and redo need steps first)
        std::function<bool(Rig&)> load;
    };

    std::vector<Situation> situations(bool all)
    {
        std::vector<Situation> list;
        const auto none = [](Rig&) { return true; };
        const auto nothing = [](Rig&) {};
        list.push_back({ "a chord held through the load, let go after it", "Basic Pulse", none,
                         [](Rig& r) { r.keys({ 57, 60, 64 }, true); },
                         [](Rig& r) { r.keys({ 57, 60, 64 }, false); } });
        list.push_back({ "a released chord on a 10 s release", "Basic Pulse",
                         [](Rig& r) { return r.set("pA.env1.release", 10000.0f); },
                         [](Rig& r) { r.keys({ 57, 60, 64 }, true); r.play(0.3); r.keys({ 57, 60, 64 }, false); r.play(0.1); },
                         nothing });
        list.push_back({ "a delay at full feedback and a large reverb ringing, the keys up", "Basic Pulse",
                         [](Rig& r)
                         {
                             // F1 a delay, Feedback at its top (0.85) and Mix 0.6; F2 a reverb, Size at its top and Mix 0.6
                             return r.set("f1.type", 6.0f) && r.setNormalised("f1.p2", 1.0f) && r.setNormalised("f1.p3", 0.6f)
                                    && r.set("f2.type", 7.0f) && r.setNormalised("f2.p1", 1.0f) && r.setNormalised("f2.p3", 0.6f);
                         },
                         [](Rig& r) { r.keys({ 60 }, true); r.play(0.2); r.keys({ 60 }, false); r.play(0.4); },
                         nothing });
        list.push_back({ "notes held by the sustain pedal, the pedal up after the load", "Basic Pulse", none,
                         [](Rig& r) { r.pedal(true); r.keys({ 57, 60 }, true); r.play(0.2); r.keys({ 57, 60 }, false); r.play(0.1); },
                         [](Rig& r) { r.pedal(false); } });
        // the screen's Hold with the arp on is the arp's Hold itself (0.43.0; before, a latch of the processor's own)
        list.push_back({ "an arp latched by the screen's Hold, the keys up", "Basic Pulse",
                         [](Rig& r) { return r.set("arpEnabled", 1.0f) && r.set("arpLatch", 1.0f); },
                         [](Rig& r) { r.keys({ 48, 55 }, true); r.play(0.1); r.keys({ 48, 55 }, false); r.play(0.4); },
                         nothing });
        if (! all)
            return list;
        list.push_back({ "an arp running on held keys", "Basic Arp", none,
                         [](Rig& r) { r.keys({ 48, 55 }, true); r.play(0.3); },
                         [](Rig& r) { r.keys({ 48, 55 }, false); } });
        list.push_back({ "an arp latched by its own Latch, the keys up", "Basic Arp",
                         [](Rig& r) { return r.set("arpLatch", 1.0f); },
                         [](Rig& r) { r.keys({ 48, 55 }, true); r.play(0.1); r.keys({ 48, 55 }, false); r.play(0.4); },
                         nothing });
        list.push_back({ "the screen's Hold as a pedal (arp off), the chord let go", "Basic Pulse",
                         [](Rig& r) { r.synth->setScreenHold(true); return true; },
                         [](Rig& r) { r.keys({ 57, 60, 64 }, true); r.play(0.2); r.keys({ 57, 60, 64 }, false); r.play(0.1); },
                         [](Rig& r) { r.synth->setScreenHold(false); } });
        list.push_back({ "both layers held", "Basic Layers", none,
                         [](Rig& r) { r.keys({ 48, 60, 67 }, true); },
                         [](Rig& r) { r.keys({ 48, 60, 67 }, false); } });
        // the stand-in library's recordings are a quarter of a second (TestSampleLibrary.h): the load comes 0.1 s in
        list.push_back({ "a sampled sound held", "Basic Sample", none,
                         [](Rig& r) { r.keys({ 60, 64 }, true); },
                         [](Rig& r) { r.keys({ 60, 64 }, false); }, 0.1 });
        list.push_back({ "a granular sound held", "Basic Grain", none,
                         [](Rig& r) { r.keys({ 60, 64 }, true); },
                         [](Rig& r) { r.keys({ 60, 64 }, false); } });
        list.push_back({ "keys from the MiniLab's own port held", "Basic Pulse", none,
                         [](Rig& r)
                         {
                             for (const int note : { 57, 60, 64 })
                                 (void) r.synth->pushLiveMidi(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)));
                         },
                         [](Rig& r)
                         {
                             for (const int note : { 57, 60, 64 })
                                 (void) r.synth->pushLiveMidi(juce::MidiMessage::noteOff(1, note));
                         } });
        list.push_back({ "a key held on the screen's keys", "Basic Pulse", none,
                         [](Rig& r) { r.synth->getKeyboardState().noteOn(1, 60, 0.8f); },
                         [](Rig& r) { r.synth->getKeyboardState().noteOff(1, 60, 0.0f); } });
        return list;
    }

    std::vector<Route> routes(bool all)
    {
        const int fm = presetNamed("Basic FM");
        const auto noSteps = [](Rig&) {};
        std::vector<Route> list;
        list.push_back({ "a click in the sounds list", noSteps,
                         [fm](Rig& r) { r.synth->getInterfaceModel().loadSoundTargeted(fm); return r.synth->getCurrentProgram() == fm; } });
        if (! all)
            return list;
        list.push_back({ "the next button", noSteps,
                         [](Rig& r)
                         {
                             const int before = r.synth->getCurrentProgram();
                             r.synth->getInterfaceModel().stepSound(1);
                             return r.synth->getCurrentProgram() != before;
                         } });
        list.push_back({ "the previous button", noSteps,
                         [](Rig& r)
                         {
                             const int before = r.synth->getCurrentProgram();
                             r.synth->getInterfaceModel().stepSound(-1);
                             return r.synth->getCurrentProgram() != before;
                         } });
        list.push_back({ "a load into layer B", noSteps, [fm](Rig& r) { r.synth->loadSoundIntoLayer(fm, 1); return true; } });
        list.push_back({ "Revert", noSteps, [](Rig& r) { return r.synth->revertToLoaded(); } });
        list.push_back({ "Undo of the load", [fm](Rig& r) { r.load(fm); }, [](Rig& r) { return r.synth->undo(); } });
        list.push_back({ "the host's program", noSteps, [fm](Rig& r) { r.synth->setCurrentProgram(fm); return r.synth->getCurrentProgram() == fm; } });
        list.push_back({ "the host's state", noSteps,
                         [fm](Rig& r)
                         {
                             auto other = std::make_unique<SynthAudioProcessor>();
                             other->setCurrentProgram(fm);
                             juce::MemoryBlock state;
                             other->getStateInformation(state);
                             r.synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
                             return r.synth->getCurrentProgram() == fm;
                         } });
        list.push_back({ "the MCP server's load_preset", noSteps,
                         [fm](Rig& r)
                         {
                             coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*r.synth, nullptr, nullptr), nullptr);
                             auto* params = new juce::DynamicObject();
                             params->setProperty("name", "load_preset");
                             auto* arguments = new juce::DynamicObject();
                             arguments->setProperty("index", fm);
                             params->setProperty("arguments", juce::var(arguments));
                             auto* message = new juce::DynamicObject();
                             message->setProperty("jsonrpc", "2.0");
                             message->setProperty("id", 1);
                             message->setProperty("method", "tools/call");
                             message->setProperty("params", juce::var(params));
                             (void) server.handleMessage(juce::var(message));
                             return r.synth->getCurrentProgram() == fm;
                         } });
        return list;
    }

    /** What one load did. */
    struct Outcome
    {
        bool loaded = false, setUp = false;
        float playedBefore = 0.0f; // the sound before, just before the load
        float settling = 0.0f;     // from 20 to 150 ms after the load: the output DC blocker settling, nothing heard
        float leftAfter = 0.0f;    // from 150 ms after the load to the key-ups
        float leftLater = 0.0f;    // after the key-ups and the pedal, 1 s
        float during = 0.0f, own = 0.0f; // the roughness at the switch, and the sound's own before it
        float keyRms = 0.0f, freshRms = 0.0f;
        std::size_t keyDelay = 0, freshDelay = 0; // samples to the new key's first sound
        bool keyLitAfter = false;
        [[nodiscard]] bool clicks() const noexcept { return during > audibleFloor && during > clickRatio * std::max(own, 1.0e-4f); }
    };

    Outcome run(const Route& route, const Situation& situation)
    {
        Outcome o;
        auto r = std::make_unique<Rig>();
        route.prepare(*r);
        r->load(presetNamed(situation.sound));
        if (route.name == "Revert")
            r->setNormalised("pA.g1.level", 0.3f); // an edit, so Revert has something to go back from
        o.setUp = situation.setUp(*r);
        r->play(0.1);
        situation.before(*r);
        r->play(situation.lead);
        const auto at = r->now();
        o.playedBefore = r->peak(at - samplesFor(std::min(0.2, situation.lead * 0.5)), at);
        o.loaded = route.load(*r);
        r->synth->loadSampledInstrumentsNow();
        r->play(0.6);
        o.settling = r->peak(at + samplesFor(0.02), at + samplesFor(0.15));
        o.leftAfter = r->peak(at + samplesFor(0.15), r->now());
        o.during = r->roughness(at, at + samplesFor(0.03));
        o.own = r->roughness(at - samplesFor(0.2), at);
        situation.after(*r);
        r->play(1.0);
        o.leftLater = r->peak(at + samplesFor(0.6), r->now());
        o.keyLitAfter = r->synth->getKeyboardState().isNoteOn(1, 60);

        // A key now: the new sound, as a fresh processor given the same sound plays it.
        r->synth->setScreenHold(false);
        juce::MemoryBlock state;
        r->synth->getStateInformation(state);
        const auto keyAt = r->now();
        r->keys({ 62 }, true);
        r->play(0.3);
        o.keyDelay = r->firstHeard(keyAt, r->now()) - keyAt;
        o.keyRms = r->rms(keyAt, r->now());

        auto fresh = std::make_unique<Rig>();
        fresh->synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        fresh->synth->loadSampledInstrumentsNow();
        fresh->play(0.1);
        const auto freshAt = fresh->now();
        fresh->keys({ 62 }, true);
        fresh->play(0.3);
        o.freshDelay = fresh->firstHeard(freshAt, fresh->now()) - freshAt;
        o.freshRms = fresh->rms(freshAt, fresh->now());
        return o;
    }

    void judge(juce::UnitTest& t, const Route& route, const Situation& situation)
    {
        const auto o = run(route, situation);
        const auto what = situation.name + ", " + route.name;
        t.logMessage(what + ": before " + db(o.playedBefore) + "; 20 to 150 ms after the load " + db(o.settling) + ", then " + db(o.leftAfter) + "; after the key-ups "
                     + db(o.leftLater) + "; switch " + juce::String(o.during, 5) + " against " + juce::String(o.own, 5)
                     + "; a key after " + db(o.keyRms) + " (fresh " + db(o.freshRms) + "), heard after "
                     + juce::String(static_cast<int>(o.keyDelay)) + " samples (fresh " + juce::String(static_cast<int>(o.freshDelay)) + ")");
        t.expect(o.setUp, what + ": a setting it needs was not found");
        t.expect(o.loaded, what + ": the route did not load");
        t.expect(o.playedBefore > 1.0e-3f, what + ": nothing sounded before the load");
        // Since 0.23.0 (D596, D597) a sound loaded into layer B leaves layer A's sound playing, its held notes, tails
        // and arp: the sound before ending is asked of every other route (found by 0.26.0's whole run, D621).
        if (route.name != "a load into layer B")
        {
            t.expect(o.settling < settlingLevel, what + ": the sound before goes on after its 10 ms fade, " + db(o.settling));
            t.expect(o.leftAfter < silentLevel, what + ": something of the sound before is left 150 ms after the load, " + db(o.leftAfter));
            t.expect(o.leftLater < silentLevel, what + ": something sounds after the key-ups, " + db(o.leftLater));
        }
        else
            t.expect(o.settling > settlingLevel, what + ": layer A's sound plays on beside the load into layer B, " + db(o.settling));
        t.expect(! o.clicks(), what + ": the switch is rougher than the sound, " + juce::String(o.during / std::max(o.own, 1.0e-4f), 2) + "x");
        t.expect(! o.keyLitAfter, what + ": a key stays lit after its key-up");
        t.expect(o.keyRms > 1.0e-3f, what + ": a key after the load is not heard");
        t.expect(std::abs(juce::Decibels::gainToDecibels(o.keyRms) - juce::Decibels::gainToDecibels(o.freshRms)) < 1.5f,
                 what + ": a key after the load does not play the new sound as a fresh one does");
        t.expect(o.keyDelay <= o.freshDelay + 48, what + ": a key after the load starts late");
    }
}

/** Every route with the five situations that matter most (a class of its own: MSVC Debug's runTest frames, D-notes). */
class LoadWithoutPanicRouteTests final : public juce::UnitTest
{
public:
    LoadWithoutPanicRouteTests() : juce::UnitTest("Load without Panic (0.10.4): every route", "Audio") {}

    void runTest() override
    {
        for (const auto& route : routes(true))
        {
            beginTest(route.name + ": the sound before ends, nothing hangs, no click, the next key plays the new sound");
            for (const auto& situation : situations(false))
                judge(*this, route, situation);
        }
    }
};

static LoadWithoutPanicRouteTests loadWithoutPanicRouteTests;

/** Every situation through a click in the sounds list, and a MIDI program change in the app. */
class LoadWithoutPanicSituationTests final : public juce::UnitTest
{
public:
    LoadWithoutPanicSituationTests() : juce::UnitTest("Load without Panic (0.10.4): every situation", "Audio") {}

    void runTest() override
    {
        const auto list = routes(false).front();
        for (const auto& situation : situations(true))
        {
            beginTest(situation.name + ", " + list.name);
            judge(*this, list, situation);
        }

        beginTest("A MIDI program change reaching the app changes no sound and leaves nothing hanging");
        {
            auto r = std::make_unique<Rig>();
            r->load(presetNamed("Basic Pulse"));
            const int before = r->synth->getCurrentProgram();
            r->keys({ 60 }, true);
            r->play(0.2);
            r->midi.addEvent(juce::MidiMessage::programChange(1, 5), 0);
            r->play(0.1);
            expectEquals(r->synth->getCurrentProgram(), before, "the app's own MIDI carries no program change to the sound");
            r->keys({ 60 }, false);
            r->play(1.0);
            expectLessThan(r->peak(r->now() - samplesFor(0.3), r->now()), silentLevel, "the key let go ends");
        }
    }
};

static LoadWithoutPanicSituationTests loadWithoutPanicSituationTests;
