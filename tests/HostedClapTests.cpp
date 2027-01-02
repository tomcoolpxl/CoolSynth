// A CLAP host's modulation (0.30.0, src/plugin/ClapHostModulation.h). Two parts:
//   "Hosted CLAP": the built CoolSynth.clap loaded as a CLAP host loads it, through its entry and factory, with a
//   small host of our own: the parameters' modulation flags, the note dialect, voice info, notes with ids, a
//   per-note and a whole-plugin offset moving the sound, and each note's end told back.
//   "Host modulation": the processor's side in this program: which settings a host may modulate and how, that with no
//   host modulation a spread of factory sounds plays bit for bit as without the feature, and that an offset moves the
//   sound, sums with the sound's own modulation and returns exactly when the host stops.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <clap/clap.h>

#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/SampleLibrary.h"

namespace
{
    constexpr double rate = 48000.0;
    constexpr int block = 256;

    void setEnvironment(const char* name, const juce::String& value)
    {
       #if JUCE_WINDOWS
        _putenv_s(name, value.toRawUTF8());
       #else
        setenv(name, value.toRawUTF8(), 1);
       #endif
    }

    // ----- a small CLAP host -----

    struct InEvents
    {
        clap_input_events events {};
        std::vector<const clap_event_header_t*> list;

        InEvents()
        {
            events.ctx = this;
            events.size = [](const clap_input_events* e) -> uint32_t { return static_cast<uint32_t>(static_cast<const InEvents*>(e->ctx)->list.size()); };
            events.get = [](const clap_input_events* e, uint32_t i) -> const clap_event_header_t* { return static_cast<const InEvents*>(e->ctx)->list[i]; };
        }
    };

    struct OutEvents
    {
        clap_output_events events {};
        std::vector<clap_event_note> ended;
        int others = 0;

        OutEvents()
        {
            events.ctx = this;
            events.try_push = [](const clap_output_events* e, const clap_event_header_t* event) -> bool
            {
                auto* self = static_cast<OutEvents*>(e->ctx);
                if (event->space_id == CLAP_CORE_EVENT_SPACE_ID && event->type == CLAP_EVENT_NOTE_END)
                    self->ended.push_back(*reinterpret_cast<const clap_event_note*>(event));
                else
                    ++self->others;
                return true;
            };
        }
    };

    clap_event_note clapNote(uint16_t type, int32_t id, int16_t key, uint32_t time = 0)
    {
        clap_event_note e {};
        e.header.size = sizeof(clap_event_note);
        e.header.time = time;
        e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        e.header.type = type;
        e.note_id = id;
        e.port_index = 0;
        e.channel = 0;
        e.key = key;
        e.velocity = 0.8;
        return e;
    }

    clap_event_param_mod clapMod(clap_id param, void* cookie, int32_t noteId, int16_t key, double amount, uint32_t time = 0)
    {
        clap_event_param_mod e {};
        e.header.size = sizeof(clap_event_param_mod);
        e.header.time = time;
        e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        e.header.type = CLAP_EVENT_PARAM_MOD;
        e.param_id = param;
        e.cookie = cookie;
        e.note_id = noteId;
        e.port_index = noteId < 0 && key < 0 ? -1 : 0;
        e.channel = noteId < 0 && key < 0 ? -1 : 0;
        e.key = key;
        e.amount = amount;
        return e;
    }

    float peakOf(const std::vector<float>& x, std::size_t from, std::size_t to)
    {
        float most = 0.0f;
        for (std::size_t i = from; i < std::min(to, x.size()); ++i)
            most = std::max(most, std::abs(x[i]));
        return most;
    }

    // ----- the processor in this program -----

    std::unique_ptr<SynthAudioProcessor> makeSynth()
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setNonRealtime(true);
        synth->ignoreLoadForTesting(true);
        synth->setPlayConfigDetails(0, 2, rate, block);
        synth->prepareToPlay(rate, block);
        return synth;
    }

    int indexOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        for (auto* p : synth.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p); withId != nullptr && withId->paramID == id)
                return p->getParameterIndex();
        return -1;
    }

    /** A host's PARAM_MOD handed to the processor as the CLAP wrapper hands it, its cookie the parameter's. */
    void modulate(SynthAudioProcessor& synth, int index, int32_t noteId, int16_t key, double amount)
    {
        auto* p = synth.getParameters()[index];
        JUCEParameterVariant variant { p, dynamic_cast<juce::RangedAudioParameter*>(p),
                                       dynamic_cast<clap_juce_extensions::clap_juce_parameter_capabilities*>(p) };
        const auto e = clapMod(static_cast<clap_id>(index), &variant, noteId, key, amount);
        synth.handleDirectEvent(&e.header, 0);
    }

    /** A chord held 0.75 s and let go, 1.25 s in all: by MIDI, or (`clap`) as a CLAP host's notes with ids; `during`
        runs before each block. */
    template <typename During>
    std::vector<float> play(SynthAudioProcessor& synth, bool clap, During&& during)
    {
        std::vector<float> out;
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        const int blocks = static_cast<int>(1.25 * rate / block);
        const int release = static_cast<int>(0.75 * rate / block);
        OutEvents ended;
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            during(b);
            int id = 1;
            for (const int key : { 48, 55, 60, 63 })
            {
                if (b == 0 || b == release)
                {
                    if (clap)
                    {
                        const auto e = clapNote(static_cast<uint16_t>(b == 0 ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF), id, static_cast<int16_t>(key));
                        synth.handleDirectEvent(&e.header, 0);
                    }
                    else if (b == 0)
                        midi.addEvent(juce::MidiMessage::noteOn(1, key, 0.8f), 0);
                    else
                        midi.addEvent(juce::MidiMessage::noteOff(1, key, 0.8f), 0);
                }
                ++id;
            }
            buffer.clear();
            synth.processBlock(buffer, midi);
            synth.addOutboundEventsToQueue(&ended.events, midi, 0);
            for (int ch = 0; ch < 2; ++ch)
                out.insert(out.end(), buffer.getReadPointer(ch), buffer.getReadPointer(ch) + block);
        }
        return out;
    }

    bool sameBits(const std::vector<float>& a, const std::vector<float>& b)
    {
        return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
    }
}

class HostedClapTests final : public juce::UnitTest
{
public:
    HostedClapTests() : juce::UnitTest("Hosted CLAP", "Plugin") {}

    void runTest() override
    {
        const auto path = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CLAP", COOLSYNTH_CLAP_FILE);
        beginTest("the built CLAP loads through its entry and factory");
        // One file on Windows and Linux; on the Mac a bundle, whose library is Contents/MacOS/<name>. The entry still
        // gets the bundle's path, as the CLAP standard asks.
        juce::File binary(path);
       #if JUCE_MAC
        if (binary.isDirectory())
            binary = binary.getChildFile("Contents/MacOS/" + binary.getFileNameWithoutExtension());
       #endif
        if (! binary.existsAsFile())
        {
            expect(false, "no CLAP at " + path + " (build CoolSynth_CLAP)");
            return;
        }
        setEnvironment("COOLSYNTH_TEST_HOST", "1");
        setEnvironment("COOLSYNTH_LIBRARY", coolsynth::synth::v3::SampleLibrary::instance().root().getFullPathName());

        // Kept loaded to the program's end: a JUCE plugin's library let go mid-run takes its static objects with it.
        auto* library = new juce::DynamicLibrary();
        if (! library->open(binary.getFullPathName()))
        {
            expect(false, "the library opens");
            return;
        }
        const auto* entry = static_cast<const clap_plugin_entry_t*>(library->getFunction("clap_entry"));
        expect(entry != nullptr, "it has clap_entry");
        if (entry == nullptr || ! entry->init(path.toRawUTF8()))
        {
            expect(false, "its entry starts");
            return;
        }
        const auto* factory = static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
        expect(factory != nullptr && factory->get_plugin_count(factory) == 1, "one plugin in it");
        if (factory == nullptr || factory->get_plugin_count(factory) < 1)
            return;
        const auto* descriptor = factory->get_plugin_descriptor(factory, 0);
        expectEquals(juce::String(descriptor->id), juce::String("com.tomcoolpxl.coolsynth"));

        clap_host_t host {};
        host.clap_version = CLAP_VERSION;
        host.name = "CoolSynth tests";
        host.vendor = "tests";
        host.url = "";
        host.version = "1";
        host.get_extension = [](const clap_host_t*, const char*) -> const void* { return nullptr; };
        host.request_restart = [](const clap_host_t*) {};
        host.request_process = [](const clap_host_t*) {};
        host.request_callback = [](const clap_host_t*) {};
        const auto* plugin = factory->create_plugin(factory, &host, descriptor->id);
        expect(plugin != nullptr && plugin->init(plugin), "made and started");
        if (plugin == nullptr)
            return;

        // a bounce, as the VST3's test: it waits for its sounds, so no key is ignored while a sample loads (D154)
        if (const auto* render = static_cast<const clap_plugin_render_t*>(plugin->get_extension(plugin, CLAP_EXT_RENDER)))
            render->set(plugin, CLAP_RENDER_OFFLINE);

        beginTest("its settings tell the host which it may modulate, and which per note");
        const auto* params = static_cast<const clap_plugin_params_t*>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
        expect(params != nullptr, "it has parameters");
        if (params == nullptr)
            return;
        int perNote = 0, wholeOnly = 0, neither = 0;
        clap_param_info_t gain {}, level[3] {}, sourceOn {};
        bool foundGain = false, foundOn = false;
        int levels = 0;
        for (uint32_t i = 0; i < params->count(plugin); ++i)
        {
            clap_param_info_t info {};
            if (! params->get_info(plugin, i, &info))
                continue;
            const bool mono = (info.flags & CLAP_PARAM_IS_MODULATABLE) != 0;
            const bool poly = (info.flags & CLAP_PARAM_IS_MODULATABLE_PER_NOTE_ID) != 0;
            ++(poly ? perNote : mono ? wholeOnly : neither);
            const juce::String listed(info.name);
            if (listed == "Master Gain")
            {
                gain = info;
                foundGain = true;
            }
            for (int s = 1; s <= 3; ++s)
                if (listed == "A Source " + juce::String(s) + " Level")
                    level[levels++ % 3] = info;
            if (listed == "A Source 1 On")
            {
                sourceOn = info;
                foundOn = true;
            }
        }
        logMessage(juce::String(perNote) + " per note, " + juce::String(wholeOnly) + " for the whole plugin only, "
                   + juce::String(neither) + " not modulatable");
        expectGreaterThan(perNote, 100, "a voice's settings, per note");
        expectGreaterThan(wholeOnly, 100, "the rest of the continuous settings");
        expect(foundGain && (gain.flags & CLAP_PARAM_IS_MODULATABLE) != 0 && (gain.flags & CLAP_PARAM_IS_MODULATABLE_PER_NOTE_ID) == 0,
               "Master Gain: for the whole plugin");
        expectEquals(levels, 3, "the three sources' levels found by their names");
        for (const auto& l : level)
            expect((l.flags & CLAP_PARAM_IS_MODULATABLE_PER_NOTE_ID) != 0 && (l.flags & CLAP_PARAM_IS_MODULATABLE_PER_KEY) != 0,
                   juce::String(l.name) + ": per note");
        expect(foundOn && (sourceOn.flags & CLAP_PARAM_IS_MODULATABLE) == 0, "a switch is not modulatable");

        beginTest("a route's amount reads in st and ct in the host while the route moves a pitch, in percent else");
        {
            clap_param_info_t target {}, amount {};
            bool found[2] {};
            for (uint32_t i = 0; i < params->count(plugin); ++i)
            {
                clap_param_info_t info {};
                if (! params->get_info(plugin, i, &info))
                    continue;
                const juce::String listed(info.name);
                if (listed == "A Mod 24 Target" || listed == "A Mod 24 Destination")
                {
                    target = info;
                    found[0] = true;
                }
                if (listed == "A Mod 24 Amount")
                {
                    amount = info;
                    found[1] = true;
                }
            }
            expect(found[0] && found[1], "the last route's target and amount");
            if (found[0] && found[1])
            {
                const auto words = [&](double share)
                {
                    char text[64] {};
                    params->value_to_text(plugin, amount.id, amount.min_value + share * (amount.max_value - amount.min_value), text, sizeof(text));
                    return juce::String(juce::CharPointer_UTF8(text));
                };
                expectEquals(words(0.625), juce::String("25 %"), "no target yet");
                const auto give = [&](double share)
                {
                    clap_event_param_value e {};
                    e.header.size = sizeof(e);
                    e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
                    e.header.type = CLAP_EVENT_PARAM_VALUE;
                    e.param_id = target.id;
                    e.cookie = target.cookie;
                    e.note_id = e.port_index = e.channel = e.key = -1;
                    e.value = target.min_value + share * (target.max_value - target.min_value);
                    InEvents in;
                    OutEvents out;
                    in.list.push_back(&e.header);
                    params->flush(plugin, &in.events, &out.events);
                };
                // the second of the targets, the layer's pitch
                give(1.0 / (coolsynth::parameters::v3::modDestinationCodes().size() - 1));
                expectEquals(words(0.625), juce::String("12 st"));
                expectEquals(words(0.5 + 0.1 / 48.0), juce::String("20 ct"));
                give(0.0);
                expectEquals(words(0.625), juce::String("25 %"), "and back");
            }
        }

        beginTest("it takes CLAP's notes, and says how many voices it has");
        const auto* notePorts = static_cast<const clap_plugin_note_ports_t*>(plugin->get_extension(plugin, CLAP_EXT_NOTE_PORTS));
        clap_note_port_info_t port {};
        expect(notePorts != nullptr && notePorts->count(plugin, true) >= 1 && notePorts->get(plugin, 0, true, &port)
                   && (port.supported_dialects & CLAP_NOTE_DIALECT_CLAP) != 0,
               "the CLAP note dialect");
        const auto* voiceInfo = static_cast<const clap_plugin_voice_info_t*>(plugin->get_extension(plugin, CLAP_EXT_VOICE_INFO));
        clap_voice_info_t voices {};
        // the wrapper answers voice info only while the plugin is active
        expect(plugin->activate(plugin, rate, 1, block), "activated for voice info");
        expect(voiceInfo != nullptr && voiceInfo->get(plugin, &voices), "voice info");
        plugin->deactivate(plugin);
        expectEquals(static_cast<int>(voices.voice_capacity), 32, "16 voices a layer");
        expect((voices.flags & CLAP_VOICE_INFO_SUPPORTS_OVERLAPPING_NOTES) != 0, "a note struck again overlaps its tail");

        // One note held 0.3 s and let go, played until its end is told (at most 4 s more); `mods` before block 0.
        struct Run
        {
            std::vector<float> sound;
            std::vector<clap_event_note> ended;
            int endBlock = -1;
        };
        const auto run = [&](std::vector<clap_event_param_mod> mods, int returnAt = -1)
        {
            Run r;
            expect(plugin->activate(plugin, rate, 1, block), "activated");
            plugin->start_processing(plugin);
            std::vector<float> left(block), right(block);
            float* channels[2] = { left.data(), right.data() };
            clap_audio_buffer_t output {};
            output.data32 = channels;
            output.channel_count = 2;
            const int releaseBlock = static_cast<int>(0.3 * rate / block);
            const int lastBlock = releaseBlock + static_cast<int>(4.0 * rate / block);
            for (int b = 0; b <= lastBlock; ++b)
            {
                InEvents in;
                OutEvents out;
                const auto on = clapNote(CLAP_EVENT_NOTE_ON, 4711, 57);
                const auto off = clapNote(CLAP_EVENT_NOTE_OFF, 4711, 57);
                std::vector<clap_event_param_mod> back;
                if (b == 0)
                {
                    in.list.push_back(&on.header);
                    for (const auto& m : mods)
                        in.list.push_back(&m.header);
                }
                if (b == returnAt)
                    for (auto m : mods)
                    {
                        m.amount = 0.0;
                        back.push_back(m);
                    }
                for (const auto& m : back)
                    in.list.push_back(&m.header);
                if (b == releaseBlock)
                    in.list.push_back(&off.header);
                clap_process_t process {};
                process.steady_time = -1;
                process.frames_count = block;
                process.audio_outputs = &output;
                process.audio_outputs_count = 1;
                process.in_events = &in.events;
                process.out_events = &out.events;
                std::fill(left.begin(), left.end(), 0.0f);
                std::fill(right.begin(), right.end(), 0.0f);
                plugin->process(plugin, &process);
                if (b < releaseBlock)
                    r.sound.insert(r.sound.end(), left.begin(), left.end());
                for (const auto& e : out.ended)
                {
                    r.ended.push_back(e);
                    if (r.endBlock < 0)
                        r.endBlock = b;
                }
                if (r.endBlock >= 0)
                    break;
            }
            plugin->stop_processing(plugin);
            plugin->deactivate(plugin);
            return r;
        };

        beginTest("a note with an id plays, and its end is told when its voice has ended");
        const auto plain = run({});
        const float plainPeak = peakOf(plain.sound, plain.sound.size() / 2, plain.sound.size());
        expectGreaterThan(plainPeak, 0.001f, "it plays");
        expectEquals(static_cast<int>(plain.ended.size()), 1, "one note, one end");
        if (! plain.ended.empty())
        {
            expectEquals(plain.ended[0].note_id, 4711, "the note's own id");
            expectEquals(static_cast<int>(plain.ended[0].key), 57);
        }
        expectGreaterThan(plain.endBlock, static_cast<int>(0.3 * rate / block) - 1, "not before its key was let go");
        logMessage("its end told " + juce::String(plain.endBlock * block / rate, 2) + " s in");

        beginTest("an offset on that note's sources moves its sound; one for the whole plugin moves it too");
        std::vector<clap_event_param_mod> perNoteMods;
        for (const auto& l : level)
            perNoteMods.push_back(clapMod(l.id, l.cookie, 4711, 57, -1.0));
        const auto silenced = run(perNoteMods);
        const float silencedPeak = peakOf(silenced.sound, silenced.sound.size() / 2, silenced.sound.size());
        logMessage("per note, the three levels down: " + juce::String(juce::Decibels::gainToDecibels(silencedPeak / plainPeak), 1) + " dB");
        expectLessThan(silencedPeak, 0.5f * plainPeak, "layer A's sources down for that note");
        expectEquals(static_cast<int>(silenced.ended.size()), 1, "its end told as well");
        const auto quieter = run({ clapMod(gain.id, gain.cookie, -1, -1, -0.3) });
        const float quieterPeak = peakOf(quieter.sound, quieter.sound.size() / 2, quieter.sound.size());
        logMessage("Master Gain -0.3 for the whole plugin: " + juce::String(juce::Decibels::gainToDecibels(quieterPeak / plainPeak), 1) + " dB");
        expectLessThan(quieterPeak, 0.5f * plainPeak, "quieter");
        const auto back = run({ clapMod(gain.id, gain.cookie, -1, -1, -0.3) }, 5);
        const float backPeak = peakOf(back.sound, back.sound.size() / 2, back.sound.size());
        expectWithinAbsoluteError(juce::Decibels::gainToDecibels(backPeak / plainPeak), 0.0f, 0.5f, "back to its level when the host sends 0");

        plugin->destroy(plugin);
        entry->deinit();
    }
};

class HostModulationTests final : public juce::UnitTest
{
public:
    HostModulationTests() : juce::UnitTest("Host modulation", "Plugin") {}

    void runTest() override
    {
        using Kind = coolsynth::parameters::HostModulatable::Kind;

        beginTest("which settings a CLAP host may modulate, and how");
        {
            auto synth = makeSynth();
            auto& host = synth->hostModulationForTesting();
            logMessage(juce::String(host.counts().poly) + " per note, " + juce::String(host.counts().mono) + " for the whole sound only");
            const auto kindOf = [&](const juce::String& id) { return host.kindOf(indexOf(*synth, id)); };
            for (const auto* id : { "pA.g1.level", "pA.g2.pan", "pA.g3.fine", "pA.g1.amount", "pA.g1.end", "pA.g1.p3", "pA.p1.p1",
                                    "pA.p3.p12", "pA.env1.times", "pA.env3.times", "pA.lfo1.rate", "pA.lfo2.rate", "pA.voice.accent",
                                    "pB.g1.level", "pB.p2.p1" })
                expect(kindOf(id) == Kind::poly, juce::String(id) + " per note");
            for (const auto* id : { "masterGainDb", "macro1", "pA.glfo1.rate", "pA.voice.slide", "pA.mix.fine", "pA.mix.level",
                                    "pA.i1.p1", "f1.p1", "pA.genv.times" })
                expect(kindOf(id) == Kind::mono, juce::String(id) + " for the whole sound");
            for (const auto* id : { "pA.g1.on", "pA.g1.type", "pA.g1.oct", "pA.voice.accentThreshold", coolsynth::parameters::ids::arpInternalTempoBpm })
                expect(kindOf(id) == Kind::none, juce::String(id) + " not");
            // the kind is what the CLAP wrapper reads as the flags
            auto* level = dynamic_cast<coolsynth::parameters::HostModulatable*>(synth->getParameters()[indexOf(*synth, "pA.g1.level")]);
            expect(level != nullptr && level->supportsPolyphonicModulation() && level->supportsMonophonicModulation(), "pA.g1.level's flags");
        }

        beginTest("with no host modulation a spread of factory sounds plays bit for bit as without the feature");
        {
            const int count = coolsynth::presets::getFactoryPresetCount();
            int compared = 0;
            for (int preset = 0; preset < count; preset += std::max(1, count / 12))
            {
                auto without = makeSynth();
                without->engineForTesting().setHostModulation(nullptr); // the engine as it was: no table at all
                without->setCurrentProgram(preset);
                without->loadSampledInstrumentsNow();
                auto with = makeSynth();
                with->setCurrentProgram(preset);
                with->loadSampledInstrumentsNow();
                const auto a = play(*without, false, [](int) {});
                // the host's notes with ids, and an offset set and taken back before the first block
                const int gain = indexOf(*with, "masterGainDb");
                const int level = indexOf(*with, "pA.g1.level");
                const auto b = play(*with, true, [&](int blockIndex)
                {
                    if (blockIndex == 0)
                    {
                        modulate(*with, gain, -1, -1, 0.4);
                        modulate(*with, gain, -1, -1, 0.0);
                    }
                    juce::ignoreUnused(level);
                });
                expect(sameBits(a, b), coolsynth::presets::getFactoryPreset(preset).name + ": the same bit for bit");
                ++compared;
            }
            logMessage(juce::String(compared) + " sounds compared");
        }

        beginTest("a whole-sound offset moves the setting the engine reads, and returns exactly");
        {
            auto synth = makeSynth();
            using Settings = coolsynth::synth::v3::EngineSettings;
            const auto before = std::make_unique<Settings>(synth->engineSettingsForTesting()); // large: off the stack
            const int gain = indexOf(*synth, "masterGainDb");
            const int cutoff = indexOf(*synth, "pA.p1.p1");
            modulate(*synth, gain, -1, -1, -0.25);
            modulate(*synth, cutoff, -1, -1, 0.3);
            const auto moved = std::make_unique<Settings>(synth->engineSettingsForTesting());
            expectLessThan(moved->masterGainLinear, before->masterGainLinear, "Master Gain down");
            expect(moved->parts[0].voice.processors[0].p[0] != before->parts[0].voice.processors[0].p[0], "A Filter 1's first setting moved");
            expectEquals(synth->hostModulationForTesting().monophonicOffset(gain), -0.25f, "kept as an offset");
            modulate(*synth, gain, -1, -1, 0.0);
            modulate(*synth, cutoff, -1, -1, 0.0);
            const auto after = std::make_unique<Settings>(synth->engineSettingsForTesting());
            expect(after->masterGainLinear == before->masterGainLinear
                       && after->parts[0].voice.processors[0].p[0] == before->parts[0].voice.processors[0].p[0],
                   "the same values as before, exactly");
        }

        beginTest("the parameter itself does not move: an offset is not automation");
        {
            auto synth = makeSynth();
            const int gain = indexOf(*synth, "masterGainDb");
            const float value = synth->getParameters()[gain]->getValue();
            modulate(*synth, gain, -1, -1, -0.5);
            (void) synth->engineSettingsForTesting();
            expectEquals(synth->getParameters()[gain]->getValue(), value, "its value, and its knob, stay");
        }

        beginTest("a per-note offset moves that note's voices, sums with the sound's own, and its end is told");
        {
            auto plain = makeSynth();
            auto modulated = makeSynth();
            const auto a = play(*plain, true, [](int) {});
            const int levels[] = { indexOf(*modulated, "pA.g1.level"), indexOf(*modulated, "pA.g2.level"), indexOf(*modulated, "pA.g3.level") };
            const auto b = play(*modulated, true, [&](int blockIndex)
            {
                if (blockIndex == 1) // the notes started in block 0; ids 1 .. 4
                    for (const int i : levels)
                        modulate(*modulated, i, 1, -1, -1.0);
            });
            const auto half = a.size() / 2;
            logMessage("note 1's sources down: the chord's peak " + juce::String(peakOf(a, 0, half), 3) + " to " + juce::String(peakOf(b, 0, half), 3));
            expect(! sameBits(a, b), "the sound moved");
            // played on until every voice has rung out (at most 8 s more): every note told ended
            for (auto* synth : { plain.get(), modulated.get() })
            {
                juce::AudioBuffer<float> buffer(2, block);
                juce::MidiBuffer midi;
                for (int b2 = 0; b2 < static_cast<int>(8.0 * rate / block) && synth->hostModulationForTesting().liveNoteCount() > 0; ++b2)
                {
                    buffer.clear();
                    synth->processBlock(buffer, midi);
                }
                expectEquals(synth->hostModulationForTesting().liveNoteCount(), 0, "every note ended, and was told");
            }
        }
    }
};

// ---- the arp with a host's notes ---------------------------------------------------------------------------------
// A Bitwig user's arp played nothing from his clips. A three-note chord from the host, at sample 0 of a block, with
// the arp switched on as the panel does: held, and repeated each beat as a clip repeats it (the old notes' ends and
// the new notes' starts on one sample), with the transport starting at the chord and with it stopped. The CLAP gets
// notes with ids; the processor in this program gets MIDI, as the VST3 does.

namespace
{
    namespace arphost
    {
        constexpr int keys[] = { 60, 64, 67 };
        constexpr double bpm = 120.0;
        constexpr int warmBlocks = 8;                       // stopped, at the song's start, before the chord
        constexpr int playBlocks = static_cast<int>(2.0 * rate / block); // 2 s measured
        constexpr int tailBlocks = static_cast<int>(0.5 * rate / block);

        struct NoteAt
        {
            int sample = 0; // from the chord's block's start
            bool on = true;
            int key = 0;
            int id = 0;
        };

        /** The chord at sample 0, and each `repeatSeconds` (0: held) its notes ended and struck again on one sample,
            ends first as a host sends them; every note let go at the end of the 2 s. */
        std::vector<NoteAt> chordScript(double repeatSeconds)
        {
            std::vector<NoteAt> script;
            int id = 1;
            std::vector<int> ids;
            for (const int key : keys)
            {
                script.push_back({ 0, true, key, id });
                ids.push_back(id++);
            }
            const int end = playBlocks * block;
            if (repeatSeconds > 0.0)
                for (int at = static_cast<int>(repeatSeconds * rate); at < end; at += static_cast<int>(repeatSeconds * rate))
                {
                    for (std::size_t k = 0; k < ids.size(); ++k)
                        script.push_back({ at, false, keys[k], ids[k] });
                    for (std::size_t k = 0; k < ids.size(); ++k)
                    {
                        script.push_back({ at, true, keys[k], id });
                        ids[k] = id++;
                    }
                }
            for (std::size_t k = 0; k < ids.size(); ++k)
                script.push_back({ end, false, keys[k], ids[k] });
            return script;
        }

        /** Where the sound starts after a gap: its peak over 5 ms windows rising past half its loudest after it fell
            under a sixth (the CLAP's starting sound rings on at about a twentieth between steps). */
        int onsets(const std::vector<float>& x)
        {
            constexpr std::size_t window = 240;
            std::vector<float> env;
            for (std::size_t i = 0; i + window <= x.size(); i += window)
                env.push_back(peakOf(x, i, i + window));
            const float loudest = env.empty() ? 0.0f : *std::max_element(env.begin(), env.end());
            if (loudest <= 1.0e-4f)
                return 0;
            int count = 0;
            bool quiet = true;
            for (const float e : env)
            {
                if (quiet && e > 0.5f * loudest)
                {
                    ++count;
                    quiet = false;
                }
                else if (! quiet && e < loudest / 6.0f)
                    quiet = true;
            }
            return count;
        }

        struct Case
        {
            juce::String name;
            bool arp = true;
            bool playing = true;      // the transport starts at the chord's block, else stays stopped
            double repeatSeconds = 0; // 0: held 2 s
        };

        const Case cases[] = {
            { "arp off, held, playing", false, true, 0.0 },
            { "arp on, held, the transport starting with the chord", true, true, 0.0 },
            { "arp on, held, the transport stopped", true, false, 0.0 },
            { "arp on, struck again each beat as a clip does, playing", true, true, 0.5 },
            { "arp on, struck again each beat, the transport stopped", true, false, 0.5 },
        };

        struct PlayHead final : juce::AudioPlayHead
        {
            bool playing = false;
            double ppq = 0.0;

            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setBpm(bpm);
                p.setTimeSignature(juce::AudioPlayHead::TimeSignature { 4, 4 });
                p.setPpqPosition(ppq);
                p.setPpqPositionOfLastBarStart(std::floor(ppq / 4.0) * 4.0);
                p.setIsPlaying(playing);
                return p;
            }
        };
    }
}

class HostedClapArpTests final : public juce::UnitTest
{
public:
    HostedClapArpTests() : juce::UnitTest("Hosted CLAP arp: a host's chord, held and repeated", "Plugin") {}

    void runTest() override
    {
        throughClap();
        throughMidi();
    }

private:
    void judge(const arphost::Case& c, int count, const juce::String& format)
    {
        logMessage(format + ", " + c.name + ": " + juce::String(count) + " onsets in 2 s");
        if (! c.arp)
            expectLessThan(count, 4, format + ", " + c.name + ": a held chord, no steps");
        else if (c.repeatSeconds > 0.0)
            // 0.31.0 (item G): a note's end and the same key struck again on one sample, as a clip repeats a chord, keeps
            // the key in the arp (Part.cpp skips an end the same key's later strike in the block undoes): 16 steps
            expectWithinAbsoluteError(count, 16, 1, format + ", " + c.name + ": 16 steps, the chord struck again each beat");
        else // 1/16 at 120 BPM: 16 steps in 2 s
            expectGreaterThan(count, 11, format + ", " + c.name + ": the arp steps all through");
    }

    void throughClap()
    {
        using namespace arphost;
        beginTest("CLAP: notes with ids at sample 0; the arp steps through 2 s, held or repeated, playing or stopped");
        const auto path = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CLAP", COOLSYNTH_CLAP_FILE);
        juce::File binary(path);
       #if JUCE_MAC
        if (binary.isDirectory())
            binary = binary.getChildFile("Contents/MacOS/" + binary.getFileNameWithoutExtension());
       #endif
        if (! binary.existsAsFile())
        {
            expect(false, "no CLAP at " + path + " (build CoolSynth_CLAP)");
            return;
        }
        setEnvironment("COOLSYNTH_TEST_HOST", "1");
        setEnvironment("COOLSYNTH_LIBRARY", coolsynth::synth::v3::SampleLibrary::instance().root().getFullPathName());
        auto* library = new juce::DynamicLibrary(); // kept loaded to the program's end, as in "Hosted CLAP"
        if (! library->open(binary.getFullPathName()))
        {
            expect(false, "the library opens");
            return;
        }
        const auto* entry = static_cast<const clap_plugin_entry_t*>(library->getFunction("clap_entry"));
        if (entry == nullptr || ! entry->init(path.toRawUTF8()))
        {
            expect(false, "its entry starts");
            return;
        }
        const auto* factory = static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
        if (factory == nullptr || factory->get_plugin_count(factory) < 1)
        {
            expect(false, "a factory with the plugin");
            return;
        }
        const auto* descriptor = factory->get_plugin_descriptor(factory, 0);
        clap_host_t host {};
        host.clap_version = CLAP_VERSION;
        host.name = "CoolSynth tests";
        host.vendor = "tests";
        host.url = "";
        host.version = "1";
        host.get_extension = [](const clap_host_t*, const char*) -> const void* { return nullptr; };
        host.request_restart = [](const clap_host_t*) {};
        host.request_process = [](const clap_host_t*) {};
        host.request_callback = [](const clap_host_t*) {};

        for (const auto& c : cases)
        {
            // a fresh plugin for each case, as a new track
            const auto* plugin = factory->create_plugin(factory, &host, descriptor->id);
            if (plugin == nullptr || ! plugin->init(plugin))
            {
                expect(false, "made and started");
                return;
            }
            if (const auto* render = static_cast<const clap_plugin_render_t*>(plugin->get_extension(plugin, CLAP_EXT_RENDER)))
                render->set(plugin, CLAP_RENDER_OFFLINE);
            const auto* params = static_cast<const clap_plugin_params_t*>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
            // the wrapper's id of a setting is its JUCE ID's hash
            const auto infoOf = [&](const char* id, clap_param_info_t& info)
            {
                const auto wanted = static_cast<clap_id>(juce::String(id).hashCode());
                for (uint32_t i = 0; params != nullptr && i < params->count(plugin); ++i)
                    if (params->get_info(plugin, i, &info) && info.id == wanted)
                        return true;
                return false;
            };
            // the panel's Arp switch, a short gate and the Amp EG's shortest release, so each step stands apart
            std::vector<clap_event_param_value> values;
            const auto set = [&](const char* id, double fraction)
            {
                clap_param_info_t info {};
                if (! infoOf(id, info))
                {
                    expect(false, juce::String("the CLAP lists ") + id);
                    return;
                }
                clap_event_param_value v {};
                v.header.size = sizeof(clap_event_param_value);
                v.header.time = 0;
                v.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
                v.header.type = CLAP_EVENT_PARAM_VALUE;
                v.param_id = info.id;
                v.cookie = info.cookie;
                v.note_id = -1;
                v.port_index = -1;
                v.channel = -1;
                v.key = -1;
                v.value = info.min_value + fraction * (info.max_value - info.min_value);
                values.push_back(v);
            };
            set(coolsynth::parameters::ids::arpEnabled, c.arp ? 1.0 : 0.0);
            set(coolsynth::parameters::ids::arpGate, 0.25);
            set("pA.env1.release", 0.0);
            set("pB.env1.release", 0.0);
            // what the plugin says its settings are, as a host reads them back
            const auto readBack = [&]
            {
                juce::String line;
                for (const auto* id : { coolsynth::parameters::ids::arpEnabled, coolsynth::parameters::ids::arpLayers,
                                        coolsynth::parameters::ids::arpGate, "pA.env1.release" })
                {
                    clap_param_info_t info {};
                    double value = -1.0;
                    if (infoOf(id, info))
                        params->get_value(plugin, info.id, &value);
                    line << id << "=" << juce::String(value, 3) << " [" << juce::String(info.min_value, 1) << ".."
                         << juce::String(info.max_value, 1) << "] ";
                }
                return line;
            };
            logMessage("  " + c.name + ", sent: " + [&]
            {
                juce::String s;
                for (const auto& v : values)
                    s << juce::String(static_cast<juce::int64>(v.param_id)) << "=" << juce::String(v.value, 3)
                      << (v.cookie != nullptr ? " " : " (no cookie) ");
                return s;
            }());
            logMessage("  before activate: " + readBack());

            const auto script = chordScript(c.repeatSeconds);
            expect(plugin->activate(plugin, rate, 1, block), "activated");
            plugin->start_processing(plugin);
            std::vector<float> left(block), right(block), measured;
            float* channels[2] = { left.data(), right.data() };
            clap_audio_buffer_t output {};
            output.data32 = channels;
            output.channel_count = 2;
            std::size_t next = 0;
            for (int b = 0; b < warmBlocks + playBlocks + tailBlocks; ++b)
            {
                const int played = b - warmBlocks; // blocks since the chord's
                InEvents in;
                OutEvents out;
                if (b == 0)
                    for (const auto& v : values)
                        in.list.push_back(&v.header);
                std::vector<clap_event_note> notes;
                notes.reserve(script.size());
                while (played >= 0 && next < script.size() && script[next].sample < (played + 1) * block)
                {
                    const auto& s = script[next++];
                    notes.push_back(clapNote(static_cast<uint16_t>(s.on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF), s.id,
                                             static_cast<int16_t>(s.key), static_cast<uint32_t>(s.sample - played * block)));
                }
                for (const auto& n : notes)
                    in.list.push_back(&n.header);
                clap_event_transport transport {};
                transport.header.size = sizeof(clap_event_transport);
                transport.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
                transport.header.type = CLAP_EVENT_TRANSPORT;
                const bool playing = c.playing && played >= 0;
                transport.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_SECONDS_TIMELINE
                                | CLAP_TRANSPORT_HAS_TIME_SIGNATURE | (playing ? CLAP_TRANSPORT_IS_PLAYING : 0u);
                const double seconds = playing ? static_cast<double>(played * block) / rate : 0.0;
                transport.song_pos_beats = static_cast<clap_beattime>(std::llround(seconds * bpm / 60.0 * static_cast<double>(CLAP_BEATTIME_FACTOR)));
                transport.song_pos_seconds = static_cast<clap_sectime>(std::llround(seconds * static_cast<double>(CLAP_SECTIME_FACTOR)));
                transport.tempo = bpm;
                transport.bar_number = static_cast<int32_t>(seconds * bpm / 60.0 / 4.0);
                transport.bar_start = static_cast<clap_beattime>(transport.bar_number) * 4 * CLAP_BEATTIME_FACTOR;
                transport.tsig_num = 4;
                transport.tsig_denom = 4;
                clap_process_t process {};
                process.steady_time = -1;
                process.frames_count = block;
                process.transport = &transport;
                process.audio_outputs = &output;
                process.audio_outputs_count = 1;
                process.in_events = &in.events;
                process.out_events = &out.events;
                std::fill(left.begin(), left.end(), 0.0f);
                std::fill(right.begin(), right.end(), 0.0f);
                plugin->process(plugin, &process);
                if (played >= 0 && played < playBlocks)
                    measured.insert(measured.end(), left.begin(), left.end());
                if (b == 0 || b == warmBlocks + playBlocks - 1)
                    logMessage(juce::String(b == 0 ? "  after the value events: " : "  at the run's end: ") + readBack());
            }
            plugin->stop_processing(plugin);
            plugin->deactivate(plugin);
            plugin->destroy(plugin);
            {
                // diagnosis: how deep the sound's gaps go, and whether the arp changed it at all
                static std::vector<float> arpOff;
                if (! c.arp)
                    arpOff = measured;
                float loudest = 0.0f, quietest = 1.0e9f;
                for (std::size_t i = 0; i + 240 <= measured.size(); i += 240)
                {
                    const float e = peakOf(measured, i, i + 240);
                    loudest = std::max(loudest, e);
                    if (i >= 4800)
                        quietest = std::min(quietest, e);
                }
                int differ = 0;
                for (std::size_t i = 0; i < std::min(arpOff.size(), measured.size()); ++i)
                    differ += arpOff[i] != measured[i] ? 1 : 0;
                logMessage("  loudest " + juce::String(loudest, 4) + ", quietest after 0.1 s " + juce::String(quietest, 4)
                           + ", samples unlike arp off: " + juce::String(differ));
                if (c.arp)
                    expectGreaterThan(differ, 0, "CLAP, " + c.name + ": the arp changes the sound");
            }
            judge(c, onsets(measured), "CLAP");
        }
        entry->deinit();
    }

    void throughMidi()
    {
        using namespace arphost;
        beginTest("MIDI, as the VST3 gets it: the same cases");
        for (const auto& c : cases)
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setNonRealtime(true);
            synth->ignoreLoadForTesting(true);
            synth->setPlayConfigDetails(0, 2, rate, block);
            auto head = std::make_unique<PlayHead>();
            synth->setPlayHead(head.get());
            synth->prepareToPlay(rate, block);
            const auto set = [&](const char* id, double fraction)
            {
                auto* p = synth->getValueTreeState().getParameter(id);
                expect(p != nullptr, juce::String("the processor has ") + id);
                if (p != nullptr)
                    p->setValueNotifyingHost(static_cast<float>(fraction));
            };
            set(coolsynth::parameters::ids::arpEnabled, c.arp ? 1.0 : 0.0);
            set(coolsynth::parameters::ids::arpGate, 0.25);
            set("pA.env1.release", 0.0);
            set("pB.env1.release", 0.0);

            const auto script = chordScript(c.repeatSeconds);
            juce::AudioBuffer<float> buffer(2, block);
            juce::MidiBuffer midi;
            std::vector<float> measured;
            std::size_t next = 0;
            for (int b = 0; b < warmBlocks + playBlocks + tailBlocks; ++b)
            {
                const int played = b - warmBlocks;
                midi.clear();
                while (played >= 0 && next < script.size() && script[next].sample < (played + 1) * block)
                {
                    const auto& s = script[next++];
                    midi.addEvent(s.on ? juce::MidiMessage::noteOn(1, s.key, 0.8f) : juce::MidiMessage::noteOff(1, s.key, 0.8f),
                                  s.sample - played * block);
                }
                head->playing = c.playing && played >= 0;
                head->ppq = head->playing ? static_cast<double>(played * block) / rate * bpm / 60.0 : 0.0;
                buffer.clear();
                synth->processBlock(buffer, midi);
                if (played >= 0 && played < playBlocks)
                    measured.insert(measured.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + block);
            }
            synth->releaseResources();
            synth->setPlayHead(nullptr);
            judge(c, onsets(measured), "MIDI");
        }
    }
};

static HostedClapTests hostedClapTests;
static HostModulationTests hostModulationTests;
static HostedClapArpTests hostedClapArpTests;
