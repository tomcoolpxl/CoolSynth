// The app's MCP server (D225): the protocol's handshake and tools as Claude Code uses them, on a real processor, and a
// real request over a socket on this computer. 2026-12-27: the panel went; the screen's tools (read_screen, click,
// drag, hover, screenshot, computer_keys) work on the page only, so here they are checked only for their answer with no
// window. The tools that work on the processor stay.

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "mcp/CoolSynthTools.h"
#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "mcp/McpServer.h"
#include "interface/ViewState.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"

#if JUCE_MSVC
 #define MCP_TEST_APART __declspec(noinline)
#else
 #define MCP_TEST_APART
#endif

namespace
{
    juce::var request(int id, const juce::String& method, const juce::var& params = {})
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("jsonrpc", "2.0");
        o->setProperty("id", id);
        o->setProperty("method", method);
        if (! params.isVoid())
            o->setProperty("params", params);
        return juce::var(o);
    }

    juce::var json(const juce::String& text) { return juce::JSON::parse(text); }

    juce::String firstText(const juce::var& response)
    {
        return response["result"]["content"][0]["text"].toString();
    }

    /** One message POSTed to 127.0.0.1:port as a client does: the whole HTTP answer, head and body. */
    juce::String postOverSocket(int port, const juce::var& message)
    {
        juce::StreamingSocket client;
        if (! client.connect("127.0.0.1", port, 2000))
            return {};
        const auto body = juce::JSON::toString(message).toStdString();
        const auto head = ("POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nAccept: application/json, text/event-stream\r\n"
                           "Content-Length: " + juce::String(static_cast<juce::int64>(body.size())) + "\r\n\r\n").toStdString();
        client.write(head.data(), static_cast<int>(head.size()));
        client.write(body.data(), static_cast<int>(body.size()));
        juce::MemoryBlock answer;
        char buffer[4096];
        while (client.waitUntilReady(true, 3000) == 1)
        {
            const int n = client.read(buffer, sizeof(buffer), false);
            if (n <= 0)
                break;
            answer.append(buffer, static_cast<std::size_t>(n));
        }
        return answer.toString();
    }
}

class McpServerTests final : public juce::UnitTest
{
public:
    McpServerTests() : juce::UnitTest("MCP server", "Tools") {}

    void runTest() override
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setPlayConfigDetails(0, 2, 48000.0, 256);
        synth->prepareToPlay(48000.0, 256);
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, nullptr, nullptr), nullptr);

        beginTest("the handshake: the client's protocol version, the tools capability, the server's name");
        {
            const auto reply = server.handleMessage(request(1, "initialize", json(R"({"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"t","version":"1"}})")));
            expectEquals(reply["result"]["protocolVersion"].toString(), juce::String("2025-06-18"));
            expect(reply["result"]["capabilities"].hasProperty("tools"));
            expectEquals(reply["result"]["serverInfo"]["name"].toString(), juce::String("CoolSynth"));
            const auto older = server.handleMessage(request(2, "initialize", json(R"({"protocolVersion":"2024-11-05"})")));
            expectEquals(older["result"]["protocolVersion"].toString(), juce::String("2024-11-05"), "an older client gets its own version");
            expect(server.handleMessage(json(R"({"jsonrpc":"2.0","method":"notifications/initialized"})")).isVoid(), "a notification gets no answer");
        }

        beginTest("the tools are listed with their schemas; an unknown method is an error");
        {
            const auto reply = server.handleMessage(request(3, "tools/list"));
            juce::StringArray names;
            if (const auto* list = reply["result"]["tools"].getArray())
                for (const auto& t : *list)
                {
                    names.add(t["name"].toString());
                    expectEquals(t["inputSchema"]["type"].toString(), juce::String("object"));
                }
            for (const char* wanted : { "get_sound", "list_parameters", "set_values", "set_slot_type", "list_presets", "load_preset",
                                        "list_files", "set_file", "drop_files", "add_files", "play", "panel", "controller", "screenshot", "read_log", "read_screen", "click", "drag", "hover", "computer_keys" })
                expect(names.contains(wanted), juce::String("missing tool ") + wanted);
            for (const char* gone : { "keys", "read_access" })
                expect(! names.contains(gone), juce::String("a tool that went: ") + gone);
            expectEquals(static_cast<int>(server.handleMessage(request(4, "no/such"))["error"]["code"]), -32601);
            expectEquals(static_cast<int>(server.handleMessage(request(5, "tools/call", json(R"({"name":"nope"})")))["error"]["code"]), -32602);
        }

        beginTest("the tools read and set the processor, values as the screen shows them");
        {
            const auto loaded = server.handleMessage(request(6, "tools/call", json(R"({"name":"load_preset","arguments":{"name":"Basic Saw"}})")));
            expect(firstText(loaded).contains("Basic Saw"), firstText(loaded));
            const auto set = server.handleMessage(request(7, "tools/call", json(R"({"name":"set_values","arguments":{"values":{"pA.play.mode":"Mono"}}})")));
            expect(firstText(set).contains("pA.play.mode = Mono"), firstText(set));
            expectEquals(synth->getValueTreeState().getParameter("pA.play.mode")->getCurrentValueAsText(), juce::String("Mono"));
            const auto typed = server.handleMessage(request(8, "tools/call", json(R"({"name":"set_slot_type","arguments":{"slot":"pA.g2","type":"Noise"}})")));
            expect(firstText(typed).contains("Noise"), firstText(typed));
            const auto sound = json(firstText(server.handleMessage(request(9, "tools/call", json(R"({"name":"get_sound","arguments":{}})")))));
            expectEquals(sound["layers"][0]["playMode"].toString(), juce::String("Mono"));
            expectEquals(sound["layers"][0]["slots"][1]["type"].toString(), juce::String("Noise"));
            expect(sound["layers"][0]["slots"][1]["values"].size() > 0, "a slot's values by name");
            const auto unknown = server.handleMessage(request(10, "tools/call", json(R"({"name":"set_values","arguments":{"values":{"pA.nope":"1"}}})")));
            expect(static_cast<bool>(unknown["result"]["isError"]), "an unknown id is the tool's error");
            const auto parameters = firstText(server.handleMessage(request(11, "tools/call", json(R"({"name":"list_parameters","arguments":{"prefix":"pA.play"}})"))));
            expect(parameters.contains("pA.play.mode | Play Mode | Mono"), parameters);

            // the sound's 8 macros (D380) and the arp's Layers, whether the arp plays each layer (0.31.0, D640; a switch
            // per layer before)
            const auto turned = firstText(server.handleMessage(request(14, "tools/call",
                json(R"({"name":"set_values","arguments":{"values":{"macro7":"30 %","arpLayers":"A"}}})"))));
            expect(turned.contains("macro7 = 30 %") && turned.contains("arpLayers = A"), turned); // WP40: no default on knob 7
            const auto again = json(firstText(server.handleMessage(request(15, "tools/call", json(R"({"name":"get_sound","arguments":{}})")))));
            expectEquals(again["macros"].size(), 8, "8 macros");
            expectEquals(again["macros"][6]["id"].toString(), juce::String("macro7"));
            expectEquals(again["macros"][6]["value"].toString(), juce::String("30 %"), "a free knob 7 has no default (WP40): its own value");
            expectEquals(again["macros"][0]["name"].toString(), synth->macroNames()[0]);
            expectEquals(again["layers"][0]["arp"].toString(), juce::String("On"), "the arp plays layer A");
            expectEquals(again["arpLayers"].toString(), juce::String("A"), "the arp's Layers");
            expect(! again["layers"][0].hasProperty("ownArp"), "Own arp gone (0.29.0)");

            // the pads do nothing in CoolSynth, the MiniLab's too (D406): the panel tool says so and moves nothing
            const auto revision = synth->getInterfaceModel().revision();
            const auto pad = server.handleMessage(request(16, "tools/call",
                json(R"({"name":"panel","arguments":{"control":"pad","number":2,"action":"press"}})")));
            expect(static_cast<bool>(pad["result"]["isError"]) && firstText(pad).contains("do nothing"), firstText(pad));
            expectEquals(synth->getInterfaceModel().revision(), revision, "the model untouched");
            expectEquals(again["layers"][1]["arp"].toString(), juce::String("Off"), "the arp leaves layer B");
            const auto macros = firstText(server.handleMessage(request(16, "tools/call", json(R"({"name":"list_parameters","arguments":{"prefix":"macro"}})"))));
            expectEquals(juce::StringArray::fromLines(macros).size(), 8, macros);
        }

        beginTest("the screen's tools with no window: each says so at once, none waits for a page");
        {
            const auto started = juce::Time::getMillisecondCounter();
            int id = 900;
            for (const auto* call : { R"({"name":"read_screen","arguments":{}})", R"({"name":"click","arguments":{"name":"sound.next"}})",
                                      R"({"name":"hover","arguments":{"name":"nothing"}})", R"({"name":"drag","arguments":{"from":"source.lfo1","onto":"pA.p1.p1"}})",
                                      R"({"name":"screenshot","arguments":{"area":"fader.volume"}})" })
            {
                const auto answer = server.handleMessage(request(++id, "tools/call", json(call)));
                expect(static_cast<bool>(answer["result"]["isError"]) && firstText(answer).startsWith("No "), call + juce::String(": ") + firstText(answer));
            }
            expect(juce::Time::getMillisecondCounter() - started < 1000, "answered at once");
        }

        beginTest("HTTP: POST only, this computer's pages only, nonsense refused");
        {
            expectEquals(server.handleHttp("GET", "/mcp", {}, {}).status, 405);
            expectEquals(server.handleHttp("POST", "/other", {}, "{}").status, 404);
            expectEquals(server.handleHttp("POST", "/mcp", "https://evil.example", juce::JSON::toString(request(1, "ping"))).status, 403);
            expectEquals(server.handleHttp("POST", "/mcp", "http://localhost:3000", juce::JSON::toString(request(1, "ping"))).status, 200);
            expectEquals(server.handleHttp("POST", "/mcp", {}, "not json").status, 400);
            expectEquals(server.handleHttp("POST", "/mcp", {}, R"({"jsonrpc":"2.0","method":"notifications/initialized"})").status, 202);
        }

        beginTest("a real request over a socket on 127.0.0.1");
        {
            constexpr int port = 47699;
            expect(server.start(port), "the test port is taken");
            const auto text = postOverSocket(port, request(12, "initialize", json(R"({"protocolVersion":"2025-06-18"})")));
            expect(text.startsWith("HTTP/1.1 200 OK"), text.substring(0, 80));
            expect(text.contains("Content-Type: application/json"));
            expectEquals(json(text.fromFirstOccurrenceOf("\r\n\r\n", false, false))["result"]["serverInfo"]["name"].toString(), juce::String("CoolSynth"));
            server.stop();
            expect(! server.listening());
        }

        beginTest("a large answer over a socket comes whole (D272)");
        {
            // A megabyte: more than a socket takes at once. On the Mac a screenshot's 155 KB was cut at 147 KB.
            const auto big = juce::String::repeatedString("0123456789abcdef", 65536);
            std::vector<coolsynth::mcp::Tool> tools;
            tools.push_back({ "big", "A megabyte of text", coolsynth::mcp::objectSchema({}),
                              [big](const juce::var&) { return coolsynth::mcp::textResult(big); } });
            coolsynth::mcp::Server bigServer("CoolSynth", "test", std::move(tools), nullptr);
            constexpr int port = 47698;
            expect(bigServer.start(port), "the test port is taken");
            const auto text = postOverSocket(port, request(13, "tools/call", json(R"({"name":"big","arguments":{}})")));
            const auto body = text.fromFirstOccurrenceOf("\r\n\r\n", false, false);
            const auto content = json(body)["result"]["content"];
            expect(content.isArray(), "the answer came whole: " + juce::String(body.getNumBytesAsUTF8()) + " bytes");
            if (content.isArray())
                expectEquals(content[0]["text"].toString().length(), big.length());
            bigServer.stop();
        }

        beginTest("play with a file writes what it played as a WAV, stereo 32-bit float at the device's rate, its loudest sample the level it reports (D443)");
        {
            (void) server.handleMessage(request(30, "tools/call", json(R"({"name":"load_preset","arguments":{"name":"Basic Saw"}})")));
            // no audio device here: a thread plays the processor's blocks at the real rate, as a device would
            std::atomic<bool> running { true };
            std::thread device([&]
            {
                juce::AudioBuffer<float> block(2, 256);
                juce::MidiBuffer midi;
                const auto start = std::chrono::steady_clock::now();
                for (long long blocks = 1; running.load(); ++blocks)
                {
                    block.clear();
                    midi.clear();
                    synth->processBlock(block, midi);
                    std::this_thread::sleep_until(start + std::chrono::microseconds(blocks * 256 * 1000000LL / 48000));
                }
            });
            const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-mcp-play.wav");
            (void) file.deleteFile();
            const auto reply = firstText(server.handleMessage(request(31, "tools/call",
                json(R"({"name":"play","arguments":{"notes":[60],"seconds":0.4,"release":0.4,"file":")" + file.getFullPathName().replace("\\", "/") + R"("}})"))));
            running = false;
            device.join();
            logMessage(reply);
            expect(reply.contains("Written to "), reply);
            const auto levelAfter = [&reply](const juce::String& words)
            {
                const auto rest = reply.fromFirstOccurrenceOf(words, false, false);
                return rest.startsWith("silence") ? -200.0 : rest.getDoubleValue();
            };
            const double reported = std::max(levelAfter("loudest while held "), levelAfter("after letting go "));
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(file.createInputStream().release(), true));
            expect(reader != nullptr, "the WAV reads back");
            if (reader != nullptr)
            {
                expectEquals(static_cast<int>(reader->numChannels), 2, "stereo");
                expectEquals(static_cast<int>(reader->bitsPerSample), 32, "32 bits");
                expect(reader->usesFloatingPointData, "floating point");
                expectEquals(reader->sampleRate, 48000.0, "the device's rate");
                const double seconds = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
                expect(seconds > 0.7 && seconds < 1.2, "from the first key to the end of the release: " + juce::String(seconds, 3) + " s");
                juce::AudioBuffer<float> audio(2, static_cast<int>(reader->lengthInSamples));
                (void) reader->read(&audio, 0, audio.getNumSamples(), 0, true, true);
                const float peak = std::max(audio.getMagnitude(0, 0, audio.getNumSamples()), audio.getMagnitude(1, 0, audio.getNumSamples()));
                const double peakDb = juce::Decibels::gainToDecibels(static_cast<double>(peak), -200.0);
                logMessage("the WAV's loudest sample " + juce::String(peakDb, 2) + " dBFS, reported " + juce::String(reported, 1));
                expect(peak > 0.01f, "a note in the file");
                expectWithinAbsoluteError(peakDb, reported, 0.051, "the file's loudest sample is the level the tool reports");
            }
            reader.reset();
            (void) file.deleteFile();
        }

        // WP11 bundle 5: the controller tool (controllerByMcp)
        controllerByMcp(*synth, server);
        // WP15 bundle 8: the Atelier the first room in list_presets, the numbers kept (atelierFirstByMcp)
        atelierFirstByMcp(server);
    }

private:
    /** WP11 bundle 5 (D443, TODO 28): the `controller` tool sends a CC, a note and a relative step into the controller
        input and says what it reached, landing on the knob the open card's page says. */
    MCP_TEST_APART void controllerByMcp(SynthAudioProcessor& synth, coolsynth::mcp::Server& server)
    {
        namespace cm = coolsynth::midi;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& model = synth.getInterfaceModel();
        auto& setup = cm::ControllerSetup::instance();
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(26, "tools/call", juce::var(params)));
        };
        const auto send = [&](const juce::String& kind, int channel, int number, const char* field, int amount)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("kind", kind);
            arguments->setProperty("channel", channel);
            arguments->setProperty("number", number);
            arguments->setProperty(field, amount);
            return firstText(tool("controller", arguments));
        };

        beginTest("MCP: the controller tool sends a CC, a step and a note and says what each reached (WP11 bundle 5, TODO 28)");
        cm::ControllerMap map;
        map.link(cm::Place::knob1, { cm::ControlId::Kind::cc, 2, 21 }, cm::Encoding::binaryOffset);
        map.link(cm::Place::knob2, { cm::ControlId::Kind::cc, 2, 22 }, cm::Encoding::absolute);
        map.link(cm::Place::page, { cm::ControlId::Kind::note, 10, 40 }, cm::Encoding::absolute);
        setup.useForTesting(map); // nothing written to this computer's setup
        synth.getViewState().lidOpen = true; // the Editor view: the knobs follow the open card
        model.openSlot(0, 0, 0);
        expect(model.controllerCard() == coolsynth::ui::InterfaceModel::KnobsCard { 0, 0, 0, false, false }, "the knobs on G1");
        auto* first = model.controllerKnobParameter(1);
        expect(first != nullptr);
        if (first == nullptr)
        {
            setup.useForTesting({});
            return;
        }
        const float before = first->getValue();
        auto answer = send("cc", 2, 21, "steps", 12); // a list: a step every six counts (D200)
        expect(answer.contains("value 76") && answer.contains("It reached Knob 1") && answer.contains("Moved: " + model.controllerKnob(1).name),
               answer);
        expect(first->getValue() != before, "the open card's page's knob 1 moved: " + first->getParameterID());
        answer = send("cc", 2, 22, "value", 90);
        expect(answer.contains("It reached Knob 2"), answer);
        answer = send("cc", 5, 21, "value", 64);
        expect(answer.contains("It reached nothing") && answer.contains("Nothing moved"), answer);
        const int pageBefore = model.controllerPageIndex();
        answer = send("note", 10, 40, "value", 100);
        expect(answer.contains("It reached Page button"), answer);
        if (model.controllerPageCount() > 1)
            expect(model.controllerPageIndex() != pageBefore && answer.contains("The knobs follow now"), answer);
        (void) send("note", 10, 40, "value", 0);
        expect(send("cc", 2, 22, "steps", 1).startsWith("Not sent"), "an absolute control takes a value");
        setup.useForTesting({});
    }

    /** WP15 bundle 8 (D443, D469): list_presets lists the Atelier's sounds first and the Workshop's after them, each
        with its own number, and load_preset loads by those numbers as 0.9.0 did (K17). */
    MCP_TEST_APART void atelierFirstByMcp(coolsynth::mcp::Server& server)
    {
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(31, "tools/call", juce::var(params)));
        };
        beginTest("MCP: list_presets puts the Atelier first, the Workshop second; the numbers are 0.9.0's (WP15 bundle 8)");
        const auto lines = juce::StringArray::fromLines(firstText(tool("list_presets", new juce::DynamicObject())));
        expect(lines.size() >= 207, "every sound listed (209 less the two kits that left in 0.21.0, D590): " + juce::String(lines.size()));
        expect(lines[0].startsWith("15 | Atelier |") && lines[0].endsWith("| Chip Bounce"), "the first line: " + lines[0]);
        int firstWorkshop = -1, lastAtelier = -1;
        for (int i = 0; i < lines.size(); ++i)
        {
            if (lines[i].contains(" | Atelier |"))
                lastAtelier = i;
            if (firstWorkshop < 0 && lines[i].contains(" | Workshop |"))
                firstWorkshop = i;
        }
        expectEquals(lastAtelier, 61, "the Atelier's 62 lines first");
        expectEquals(firstWorkshop, 62, "the Workshop's next");
        expect(lines[62].startsWith("0 | Workshop |") && lines[62].endsWith("| Basic Saw"), "Basic Saw keeps number 0: " + lines[62]);
        // 0.21.0 (D590): the Workshop's 14 lines, Basic Kit's place (14) kept but not listed
        expect(lines[76].startsWith("77 | Bedroom |"), "the Bedroom keeps 77 on, after the Workshop: " + lines[76]);
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("index", 15);
            expect(firstText(tool("load_preset", arguments)).startsWith("Loaded 15: Chip Bounce"), "load_preset 15: Chip Bounce, as in 0.9.0");
        }
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("room", "Atelier");
            const auto atelier = juce::StringArray::fromLines(firstText(tool("list_presets", arguments)));
            expectEquals(atelier.size(), 62, "one room's list");
        }
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            (void) tool("load_preset", arguments);
        }
    }
};

static McpServerTests mcpServerTests;

class McpHostNamesTests final : public juce::UnitTest
{
public:
    McpHostNamesTests() : juce::UnitTest("MCP server (0.9.6): the names a DAW lists", "Tools") {}

    void runTest() override
    {
        beginTest("list_parameters gives the DAW's name after the screen's (K16)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, nullptr, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(33, "tools/call", json(arguments))); };
        (void) call(R"({"name":"set_slot_type","arguments":{"slot":"pA.p2","type":"Ladder"}})");
        const auto listed = firstText(call(R"({"name":"list_parameters","arguments":{"prefix":"pA.p2.p1"}})"));
        expect(listed.startsWith("pA.p2.p1 | Cutoff | ") && listed.contains(" | in a DAW: A Filter 2 Cutoff"), listed);
        const auto envelope = firstText(call(R"({"name":"list_parameters","arguments":{"prefix":"pB.env1.attack"}})"));
        expect(envelope.contains(" | in a DAW: B Amp Env Attack"), envelope); // 0.34.0 (D664): "B Amp EG Attack" before
    }
};

static McpHostNamesTests mcpHostNamesTests;

class McpPinsTests final : public juce::UnitTest
{
public:
    McpPinsTests() : juce::UnitTest("MCP server (0.10.3): a pin in get_sound, unpinned (WP31)", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("a setting pinned to knob 1: get_sound's fields, the refusal as a source, unpin");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->loadSound(SynthAudioProcessor::startSoundIndex());
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, nullptr, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(33, "tools/call", json(arguments))); };
        (void) call(R"({"name":"set_slot_type","arguments":{"slot":"pA.p1","type":"Ladder"}})");
        const juce::String id = "pA.p1.p1"; // the Ladder's Cutoff
        auto* setting = synth->getValueTreeState().getParameter(id);
        expect(setting != nullptr && synth->canPin(id), "the Ladder's Cutoff can be pinned");
        if (setting == nullptr || ! synth->canPin(id))
            return;
        synth->pinToKnob(id, 0);
        expectEquals(synth->pinOf(0).parameterId, id, "knob 1 is a pin to it");
        const auto sound = json(firstText(call(R"({"name":"get_sound","arguments":{}})")));
        const auto first = sound["macros"][0];
        expectEquals(first["kind"].toString(), juce::String("pin"));
        expectEquals(first["target"].toString(), id);
        expect(first["where"].toString().startsWith("A " + juce::String(juce::CharPointer_UTF8("\xc2\xb7 "))), "where: " + first["where"].toString());
        expectEquals(first["value"].toString(), setting->getCurrentValueAsText(), "the target's value");
        expect(first["type"].toString().isNotEmpty(), "its slot's type");
        // the Matrix refuses a pinned knob as a source
        expect(synth->getModRoutings().reach(0, static_cast<int>(coolsynth::synth::v3::macroSource(0)), id) == coolsynth::ui::ModRoutings::Reach::cannot,
               "a pinned knob reaches nothing");
        synth->unpinKnob(0);
        expect(synth->pinOf(0).empty(), "knob 1 let go");
        const auto after = json(firstText(call(R"({"name":"get_sound","arguments":{}})")));
        expect(after["macros"][0]["kind"].toString() != "pin", "get_sound: no pin on knob 1");
    }
};

static McpPinsTests mcpPinsTests;
