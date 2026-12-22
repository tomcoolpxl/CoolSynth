// The app's MCP server (D225): the protocol's handshake and tools as Claude Code uses them, on a real processor, and a
// real request over a socket on this computer.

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
#include "midi/ControllerSetup.h"
#include "mcp/McpServer.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SampleChoices.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/ComputerKeys.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "presets/Ratings.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/SampleLibrary.h"
#include "synth/v3/UserLibrary.h"
#include "ui/controls/Knob.h"
#include "interface/SlotClipboard.h"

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
                                        "list_files", "set_file", "drop_files", "add_files", "play", "panel", "controller", "screenshot", "read_log", "read_screen", "click", "drag", "hover", "keys", "computer_keys", "read_access" })
                expect(names.contains(wanted), juce::String("missing tool ") + wanted);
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

        beginTest("the panel read as text, clicked by name, and one part pictured (D227), through its map of names (WP04)");
        {
            const juce::ScopedJuceInitialiser_GUI gui;
            std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
            auto* panel = dynamic_cast<PanelEditor*>(editor.get());
            expect(panel != nullptr);
            if (panel == nullptr)
                return;
            juce::Component* shown = editor.get();
            coolsynth::mcp::Server panelServer("CoolSynth", "test",
                                               coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
            auto call = [&](const juce::String& arguments) { return panelServer.handleMessage(request(20, "tools/call", json(arguments))); };
            auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
            auto& model = synth->getInterfaceModel();

            // read_screen names every name in the map, with no paint first
            const auto screen = readScreen();
            for (const auto& e : panel->board().map().all())
                expect(screen.contains("  " + e.name + ": "), "read_screen lacks " + e.name);
            for (const char* part : { "PLAY STRIP: ", "SOUND LIST: ", "HINT LINE: ", "macro.1: knob", "row.1: row", "layer.A", "chain.A.<code>", "MINILAB DISPLAY" })
                expect(screen.contains(part), juce::String("read_screen lacks ") + part);
            expect(screen.contains("Basic Saw"), "the sound's name");

            // a sound's row clicked loads it
            model.openHomeFor(0);
            panel->frameNow();
            const auto list = model.list();
            const int at = list.rows.indexOf("Basic Pulse");
            expect(at >= 0, "Basic Pulse in the Workshop's list: " + list.rows.joinIntoString(", "));
            const auto loaded = firstText(call(R"({"name":"click","arguments":{"name":"row.)" + juce::String(at + 1) + R"("}})"));
            expect(loaded.startsWith("Clicked row."), loaded.substring(0, 120));
            expectEquals(synth->getPatchName(), juce::String("Basic Pulse"), "the row's sound loaded");
            expect(loaded.contains("PLAY STRIP: Basic Pulse"), "and the answer shows it");

            // a macro knob set by a value: read_screen shows it, one undo puts it back
            auto* macro = synth->getValueTreeState().getParameter(coolsynth::parameters::v3::macroParameterId(1));
            expect(macro != nullptr);
            const float was = macro->getValue();
            const auto set = firstText(call(R"({"name":"click","arguments":{"name":"macro.1","value":0.5}})"));
            expect(set.startsWith("Clicked macro.1 to 0.500"), set.substring(0, 120));
            expectWithinAbsoluteError(macro->getValue(), 0.5f, 1.0e-4f);
            expect(readScreen().contains("= " + macro->getCurrentValueAsText()), "read_screen shows the new value");
            expect(synth->undo(), "one undo");
            expectWithinAbsoluteError(macro->getValue(), was, 1.0e-4f, "puts it back");
            panel->frameNow();
            expect(readScreen().contains("= " + macro->getCurrentValueAsText()));

            // the view switch's Keys hides the keys (0.25.0, D604: keys.fold went with the fold arrow), and the panel's
            // height follows ViewState; the views shown at the start are this computer's, so the heights are taken from them
            if (synth->getViewState().keysFolded)
                (void) call(R"({"name":"click","arguments":{"name":"view.keys"}})");
            const int tall = editor->getHeight();
            const int keysShownHeight = synth->getViewState().designHeight();
            expect(! synth->getViewState().keysFolded, "the keys shown");
            expect(firstText(call(R"({"name":"click","arguments":{"name":"view.keys"}})")).startsWith("Clicked view.keys"));
            expect(synth->getViewState().keysFolded);
            expectEquals(panel->board().getHeight(), synth->getViewState().designHeight());
            const int keysHiddenHeight = keysShownHeight - juce::roundToInt(coolsynth::ui::designHeights::keys - coolsynth::ui::designHeights::keysHidden);
            expectEquals(panel->board().getHeight(), keysHiddenHeight, "the keys' 69 less the frame's edge, 68 (D604)");
            expectEquals(editor->getHeight(), juce::roundToInt(static_cast<double>(tall) * keysHiddenHeight / keysShownHeight), "the window keeps its scale");
            (void) call(R"({"name":"click","arguments":{"name":"view.keys"}})");
            expect(! synth->getViewState().keysFolded);
            expectEquals(editor->getHeight(), tall);

            // Preferences through the MCP: its buttons named while it shows, the theme switched, the card closed by name
            // and by 'escape'
            expect(firstText(call(R"({"name":"click","arguments":{"name":"prefs"}})")).startsWith("Clicked prefs"));
            auto prefsScreen = readScreen();
            for (const char* nameText : { "prefs.close", "prefs.theme.graphite", "prefs.theme.silver", "prefs.valueArcs.on", "prefs.valueArcs.off",
                                      "prefs.keyboard.25", "prefs.multicore.auto", "prefs.quality.standard", "prefs.quality.high",
                                      "prefs.velocity.soft", "prefs.controller", "prefs.windowSize.75",
                                      "prefs.windowSize.100", "prefs.windowSize.125", "prefs.windowSize.150", "prefs.windowSize.200", "prefs.windowSize.says" })
                expect(prefsScreen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);
            expect(prefsScreen.contains("Not clicked through here"));
            // 0.27.0: Quality clicked by name, and back (a test program writes no settings file)
            expect(firstText(call(R"({"name":"click","arguments":{"name":"prefs.quality.high"}})")).startsWith("Clicked prefs.quality.high"));
            expect(synth->highQuality(), "Quality High through the MCP");
            expect(firstText(call(R"({"name":"click","arguments":{"name":"prefs.quality.standard"}})")).startsWith("Clicked prefs.quality.standard"));
            expect(! synth->highQuality(), "and Standard");
            const auto stripGraphite = call(R"({"name":"screenshot","arguments":{"area":"playStrip","zoom":1}})")["result"]["content"][0]["data"].toString();
            expect(firstText(call(R"({"name":"click","arguments":{"name":"prefs.theme.silver"}})")).startsWith("Clicked prefs.theme.silver"));
            expectEquals(synth->panelTheme(), 1);
            expect(readScreen().upToFirstOccurrenceOf("\n", false, false).contains("ice"), "the first line says ice");
            expect(readScreen().contains("prefs.theme.silver: button, Ice (chosen)")); // its MCP name kept (WP29 renames none here)
            const auto stripSilver = call(R"({"name":"screenshot","arguments":{"area":"playStrip","zoom":1}})")["result"]["content"][0]["data"].toString();
            expect(stripSilver != stripGraphite, "the Play strip pictured in Ice");
            (void) call(R"({"name":"click","arguments":{"name":"prefs.theme.graphite"}})");
            expectEquals(synth->panelTheme(), 0);
            (void) call(R"({"name":"click","arguments":{"name":"prefs.valueArcs.off"}})");
            expect(! synth->panelValueMarks());
            expect(readScreen().upToFirstOccurrenceOf("\n", false, false).contains("no value marks"));
            (void) call(R"({"name":"click","arguments":{"name":"prefs.valueArcs.on"}})");
            expect(synth->panelValueMarks());
            expect(firstText(call(R"({"name":"click","arguments":{"name":"prefs.close"}})")).startsWith("Clicked prefs.close"));
            prefsScreen = readScreen();
            expect(! prefsScreen.contains("prefs.theme") && ! prefsScreen.contains("A card covers"), "closed, and its names gone");
            (void) call(R"({"name":"click","arguments":{"name":"prefs"}})");
            expect(readScreen().contains("prefs.close"));
            expect(firstText(call(R"({"name":"click","arguments":{"name":"escape"}})")).startsWith("Clicked escape (the card closed)"));
            expect(! readScreen().contains("prefs.close"), "escape closed it");

            // Undo and Redo on the top bar (WP15, TODO 53): named in read_screen with the step each would take, clicked
            // through the MCP as the mouse clicks them
            if (auto* macroTwo = synth->getValueTreeState().getParameter("macro2"))
            {
                const float before = macroTwo->getValue();
                macroTwo->beginChangeGesture();
                macroTwo->setValueNotifyingHost(before > 0.5f ? 0.1f : 0.9f);
                macroTwo->endChangeGesture();
                auto screenNow = readScreen();
                expect(screenNow.contains("  undo: button, Undo, lit: "), "read_screen names Undo: " + screenNow.fromFirstOccurrenceOf("  undo: ", false, false).upToFirstOccurrenceOf("\n", false, false));
                expect(screenNow.contains("  redo: button, Redo"), "and Redo");
                expect(firstText(call(R"({"name":"click","arguments":{"name":"undo"}})")).startsWith("Clicked undo"));
                expectWithinAbsoluteError(macroTwo->getValue(), before, 1.0e-6f, "the MCP's click undid it");
                expect(readScreen().contains("  redo: button, Redo, lit: "), "Redo lit now");
                expect(firstText(call(R"({"name":"click","arguments":{"name":"redo"}})")).startsWith("Clicked redo"));
                expect(std::abs(macroTwo->getValue() - before) > 0.1f, "and redid it");
            }

            // an unknown name, and one that can only be read, are the tool's errors
            const auto missing = call(R"({"name":"click","arguments":{"name":"nope"}})");
            expect(static_cast<bool>(missing["result"]["isError"]), "an unknown name is the tool's error");
            expect(firstText(missing).startsWith("Nothing called 'nope'"));
            expect(static_cast<bool>(call(R"({"name":"click","arguments":{"name":"tempo"}})")["result"]["isError"]), "a display is not clicked");

            // the second names the listening pass uses
            expect(firstText(call(R"({"name":"click","arguments":{"name":"chain.A.P1"}})")).startsWith("Clicked chain.A.P1"));
            expect(model.view() == coolsynth::ui::InterfaceModel::View::section && model.section() == 1 && model.slotIndex(1) == 0 && model.part() == 0,
                   "the Shape section on layer A's P1, for the MiniLab's knobs");
            expect(firstText(call(R"({"name":"click","arguments":{"name":"layer.A"}})")).startsWith("Clicked layer.A"));
            expect(model.view() == coolsynth::ui::InterfaceModel::View::home && model.part() == 0, "Home on layer A");
            // 0.10.0: chain.A.P1 is the chain's chip now, its click shows the Editor (0.25.0, D604: the lid's heir); hidden again
            if (synth->getViewState().lidOpen)
                (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
            panel->frameNow();

            // a named section pictured at the zoom asked: its own size times the zoom
            const auto picture = call(R"({"name":"screenshot","arguments":{"area":"playStrip","zoom":2}})");
            expectEquals(picture["result"]["content"][0]["type"].toString(), juce::String("image"));
            const auto playStrip = panel->board().map().find("playStrip");
            expect(playStrip != nullptr);
            if (playStrip != nullptr)
                expect(picture["result"]["content"][1]["text"].toString().contains(juce::String(playStrip->getWidth() * 2) + " x " + juce::String(playStrip->getHeight() * 2)),
                       picture["result"]["content"][1]["text"].toString());
            const auto wrong = call(R"({"name":"screenshot","arguments":{"area":"the moon"}})");
            expect(static_cast<bool>(wrong["result"]["isError"]), "an unknown part is the tool's error");

            // set from outside the panel (set_values, load_preset): the panel follows through the epochs, and a picture
            // taken at once shows it
            const auto pictureOf = [&](const char* area) { return call(R"({"name":"screenshot","arguments":{"area":")" + juce::String(area) + R"(","zoom":1}})")["result"]["content"][0]["data"].toString(); };
            const auto knobBefore = pictureOf("macro.1");
            const auto macroId = macro->getParameterID();
            const auto moved = firstText(call(R"({"name":"set_values","arguments":{"values":{")" + macroId + R"(":"80%"}}})"));
            expect(moved.contains(macroId), moved);
            expect(pictureOf("macro.1") != knobBefore, "the knob's picture changed");
            expect(readScreen().contains("= " + macro->getCurrentValueAsText()) && macro->getCurrentValueAsText().contains("80"), "read_screen says the new value");
            const auto nameBefore = pictureOf("sound.name");
            const auto whole = call(R"({"name":"screenshot","arguments":{}})");
            expectEquals(whole["result"]["content"][0]["type"].toString(), juce::String("image"), "the whole window");
            expect(firstText(call(R"({"name":"load_preset","arguments":{"name":"Juno Pad"}})")).contains("Juno Pad"));
            expect(pictureOf("sound.name") != nameBefore, "the name's picture changed");
            expect(readScreen().contains("PLAY STRIP: Juno Pad"), "read_screen says the new sound's name");

            // D443, WP10 chunks 2 to 5: the glass's blocks, a card's lamp and the Matrix's short curve words, read, clicked
            // and pictured by their names
            const auto lineOf = [](const juce::String& screen, const juce::String& start)
            { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
            const auto isPicture = [&](const juce::String& area)
            {
                const auto shot = call(R"({"name":"screenshot","arguments":{"area":")" + area + R"(","zoom":1}})");
                const bool image = shot["result"]["content"][0]["type"].toString() == "image";
                expect(image, "a picture of " + area + ": " + shot["result"]["content"][0]["text"].toString());
                return image;
            };
            expect(firstText(call(R"({"name":"load_preset","arguments":{"name":"Supersaw"}})")).contains("Supersaw"));
            panel->frameNow();
            if (synth->getViewState().lidOpen)
                (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
            auto screenNow = readScreen();
            for (const auto& e : panel->board().map().all())
                if (e.name.startsWith("chain."))
                {
                    // 0.25.0 (D604): "→ Out" left the chain (a click on the scope shows the output); D605: a link between two
                    // sources (chain.X.Y.join) reads as a link, the rest chips
                    const auto chainLine = lineOf(screenNow, "  " + e.name + ": ");
                    expect(e.name.endsWith(".join") ? chainLine.contains("link between ") : chainLine.contains(": chip, "), e.name + " read as a chip or a link: " + chainLine);
                    (void) isPicture(e.name);
                }
            expect(screenNow.contains("  chain.A.G1: chip, A") && screenNow.contains("  chain.A.amp: chip, A"), "layer A's first source and its Amp");
            expect(! screenNow.contains("  chain.out: "), "chain.out gone (D604)");
            expect(lineOf(screenNow, "  the chain: ").contains("off, left out: none"), lineOf(screenNow, "  the chain: "));

            // a filter's mode after its name (D442 view 2), set through the MCP: the block and the picture's line say it
            (void) call(R"({"name":"set_slot_type","arguments":{"slot":"pA.p1","type":"SVF"}})");
            juce::String modeId;
            for (const auto& line : juce::StringArray::fromLines(firstText(call(R"({"name":"list_parameters","arguments":{"prefix":"pA.p1."}})"))))
                if (line.contains(" | Mode | "))
                    modeId = line.upToFirstOccurrenceOf(" | ", false, false).trim();
            expect(modeId.isNotEmpty(), "the SVF's Mode");
            expect(firstText(call(R"({"name":"set_values","arguments":{"values":{")" + modeId + R"(":"HP"}}})")).contains("HP"));
            panel->frameNow();
            screenNow = readScreen();
            expect(lineOf(screenNow, "  chain.A.P1: ").contains("SVF") && lineOf(screenNow, "  chain.A.P1: ").contains("HP"), lineOf(screenNow, "  chain.A.P1: "));
            // 0.11.0 (WP34 bundle 3): the chain's line by names, "SVF", no "P1"
            expect(lineOf(screenNow, "  the chain: ").contains("SVF") && ! lineOf(screenNow, "  the chain: ").contains("P1 SVF"), lineOf(screenNow, "  the chain: "));
            expect(lineOf(screenNow, "  the chain: ").contains("HP"), "the mode on the chain's line");

            // a block clicked opens the lid on its layer
            expect(firstText(call(R"({"name":"click","arguments":{"name":"chain.A.P1"}})")).startsWith("Clicked chain.A.P1"));
            expect(synth->getViewState().lidOpen && synth->getViewState().tab == 0, "the lid open on layer A");

            // the lamp: read, clicked off and pictured; the glass leaves the slot out; one undo puts it back
            panel->frameNow();
            screenNow = readScreen();
            expect(lineOf(screenNow, "  card.A.G1.lamp: ").contains("lamp, on"), lineOf(screenNow, "  card.A.G1.lamp: "));
            (void) isPicture("card.A.G1.lamp");
            auto* g1On = synth->getValueTreeState().getParameter("pA.g1.on");
            expect(g1On != nullptr, "G1's switch");
            expect(firstText(call(R"({"name":"click","arguments":{"name":"card.A.G1.lamp"}})")).startsWith("Clicked card.A.G1.lamp"));
            if (g1On != nullptr)
                expect(g1On->getValue() < 0.5f, "G1 switched off");
            panel->frameNow();
            screenNow = readScreen();
            expect(lineOf(screenNow, "  card.A.G1.lamp: ").contains("lamp, off"), lineOf(screenNow, "  card.A.G1.lamp: "));
            expect(! lineOf(screenNow, "  the chain: ").contains("off, left out: none") && ! screenNow.contains("  chain.A.G1: "), "G1 left out of the chain");
            expect(synth->undo(), "one undo");
            if (g1On != nullptr)
                expect(g1On->getValue() > 0.5f, "G1 on again");

            // the Matrix's curve: "Exp" where "Exponential" does not fit (D442 view 1), read_screen saying what is printed
            expect(firstText(call(R"({"name":"click","arguments":{"name":"tab.matrix"}})")).startsWith("Clicked tab.matrix"));
            (void) call(R"({"name":"click","arguments":{"name":"matrix.list"}})"); // WP16: the grid shows first
            panel->frameNow();
            const auto curveSet = firstText(call(R"({"name":"click","arguments":{"name":"matrix.row.1.curve","choice":"Exponential"}})"));
            expect(curveSet.startsWith("Clicked matrix.row.1.curve"), curveSet.substring(0, 160));
            panel->frameNow();
            screenNow = readScreen();
            // WP29's sentence case: the whole word fits at today's room, so it is printed whole; "(shown Exp)" only where not
            const bool shortened = coolsynth::panel::Matrix::curveLettered("Exponential") != "Exponential";
            expect(lineOf(screenNow, "  matrix.row.1.curve: ").contains(shortened ? "curve, Exponential (shown Exp)" : "curve, Exponential"),
                   lineOf(screenNow, "  matrix.row.1.curve: "));
            expect(shortened == lineOf(screenNow, "  matrix.row.1.curve: ").contains("(shown"), "read_screen names the short word only when printed");
            (void) isPicture("matrix.row.1.curve");
            while (synth->undo())
                ;
            (void) call(R"({"name":"click","arguments":{"name":"lid"}})");

            // D443, WP10 chunk 7, WP30: the top bar's Arp cap and the Arp and Chord lanes, each name read, clicked and
            // pictured, what a click changed undone; the three lanes pictured whole. 0.25.0 (D604): the lanes are the Play
            // view's, shown by view.play here and hidden again at the end
            {
                panel->frameNow();
                if (synth->getViewState().lidOpen)
                    (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
                const bool playWasShown = synth->getViewState().playOpen;
                if (! playWasShown)
                    expect(firstText(call(R"({"name":"click","arguments":{"name":"view.play"}})")).startsWith("Clicked view.play"), "the Play view shown");
                panel->frameNow();
                expect(synth->getViewState().playOpen && panel->board().arpBox().isVisible(), "the Play lanes in view");
                // 0.29.0 (the designer's note of 20 December): one arp for the sound; every Arp part but its switch pale
                // while it is off. Switched on for the names here, off again at the end; the chord on Custom 1 so Learn
                // takes a click
                screenNow = readScreen();
                expect(lineOf(screenNow, "  arpBox: ").contains("the Arp off, its settings pale"), lineOf(screenNow, "  arpBox: "));
                auto* arpOn = synth->getValueTreeState().getParameter("arpEnabled");
                arpOn->setValueNotifyingHost(1.0f);
                auto* chordType = synth->getValueTreeState().getParameter(coolsynth::parameters::v3::soundChordParameterId("type"));
                auto* chordOnSetting = synth->getValueTreeState().getParameter(coolsynth::parameters::v3::soundChordParameterId("on"));
                const float chordOnWas = chordOnSetting->getValue();
                auto* chordLearn = synth->getValueTreeState().getParameter(coolsynth::parameters::v3::soundChordParameterId("learn"));
                const float chordTypeWas = chordType->getValue();
                // Learn's lamp in read_screen: dimmed with Chord off or a built-in chord, ready on Custom 1, 2 or 3,
                // listening while chord.learn is on; the custom chord the Chord knob's value
                // 0.31.0: the Chord off by its own switch (Chord's choices have no Off); Custom 1 under it
                chordOnSetting->setValueNotifyingHost(0.0f);
                chordType->setValueNotifyingHost(chordType->convertTo0to1(12.0f));
                panel->frameNow();
                expect(lineOf(readScreen(), "  chord.learn: ").contains("switch, Learn: dimmed"), lineOf(readScreen(), "  chord.learn: "));
                expect(firstText(call(R"({"name":"click","arguments":{"name":"chord.learn"}})")).startsWith("Clicked chord.learn"), "dimmed Learn clicked");
                expect(chordLearn->getValue() < 0.5f, "a click on dimmed Learn does nothing");
                chordOnSetting->setValueNotifyingHost(1.0f);
                chordType->setValueNotifyingHost(chordType->convertTo0to1(2.0f)); // Major
                panel->frameNow();
                expect(lineOf(readScreen(), "  chord.learn: ").contains("switch, Learn: dimmed"), "a built-in chord: " + lineOf(readScreen(), "  chord.learn: "));
                chordType->setValueNotifyingHost(chordType->convertTo0to1(12.0f)); // Custom 1
                panel->frameNow();
                expect(lineOf(readScreen(), "  chord.learn: ").contains("switch, Learn: ready"), lineOf(readScreen(), "  chord.learn: "));
                expect(lineOf(readScreen(), "  chord.type: ").contains("= Custom 1"), "a custom chord the Chord knob's value: " + lineOf(readScreen(), "  chord.type: "));
                chordLearn->setValueNotifyingHost(1.0f);
                panel->frameNow();
                expect(lineOf(readScreen(), "  chord.learn: ").contains("switch, Learn: listening"), lineOf(readScreen(), "  chord.learn: "));
                expect(lineOf(readScreen(), "PLAY: ").contains("Learn listening"), lineOf(readScreen(), "PLAY: "));
                chordLearn->setValueNotifyingHost(0.0f);
                panel->frameNow();
                screenNow = readScreen();
                expect(screenNow.contains("PLAY: Arp"), lineOf(screenNow, "PLAY: "));
                expect(lineOf(screenNow, "  arpBox: ").contains("the Arp on"), lineOf(screenNow, "  arpBox: "));
                expect(! screenNow.contains("  closed.arp.grow: ") && ! screenNow.contains("  closed.arp.shrink: "), "the Arp's arrows gone (D604)");
                // gone with 0.29.0: Ratchet, Accent, New Patterns, Own arp, the pattern screen. 0.32.0 (D647): the chord's
                // keys back as a new part, the wide Chord's (hidden while the Chord is normal)
                expect(lineOf(screenNow, "  chord.keys: ").contains("screen, hidden (the Chord is normal"), "0.32.0: " + lineOf(screenNow, "  chord.keys: "));
                for (const char* gone : { "arp.ratchet", "arp.ratchetChance", "arp.accentEvery", "arp.accent", "arp.newPatterns", "tab.ownArp",
                                          "arp.screen" })
                {
                    expect(! screenNow.contains("  " + juce::String(gone) + ": "), juce::String(gone) + " gone from read_screen");
                    expect(! firstText(call(R"({"name":"click","arguments":{"name":")" + juce::String(gone) + R"("}})")).startsWith("Clicked"), juce::String(gone) + " not clicked");
                }
                // the switches: the top bar's Arp, the Arp lane's Arp, Hold and Euclid, the Chord's switch and Learn, the
                // arp's Layers A and B (0.31.0, D640; the Voices lane's Arp of a layer before)
                for (const char* switchName : { "play.arp", "arp.on", "arp.latch", "arp.rhythm", "chord.learn", "chord.on", "arp.layers.a", "arp.layers.b" })
                {
                    const juce::String nameText(switchName);
                    const auto before = lineOf(readScreen(), "  " + nameText + ": ");
                    expect(before.contains(nameText == "play.arp" || nameText.startsWith("arp.layers") ? ": button, " : ": switch, "), before);
                    (void) isPicture(nameText);
                    const auto clicked = firstText(call(R"({"name":"click","arguments":{"name":")" + nameText + R"("}})"));
                    expect(clicked.startsWith("Clicked " + nameText), clicked.substring(0, 120));
                    panel->frameNow();
                    expect(lineOf(readScreen(), "  " + nameText + ": ") != before, nameText + " reads its new state: " + before);
                    expect(synth->undo(), nameText + ": one undo");
                    panel->frameNow();
                    expectEquals(lineOf(readScreen(), "  " + nameText + ": "), before, nameText + " undone");
                }
                expect(lineOf(readScreen(), "  arp.layers.ab: ").contains("button, Arp layers A+B: lit, the arp plays layers A and B"), lineOf(readScreen(), "  arp.layers.ab: "));
                expect(! readScreen().contains("  closed.voices.arp: "), "the Voices lane's Arp gone (0.31.0)");
                // the knobs: Div to Offset, the trigger loop's and the note loop's Length and Triggers, Chord and Strum
                for (const char* knobName : { "arp.rate", "arp.pattern", "arp.octaves", "arp.gate", "arp.swing", "arp.chance", "arp.rotation",
                                              "arp.steps", "arp.pulses", "arp.noteSteps", "arp.notePulses", "chord.type", "chord.strum" })
                {
                    const juce::String nameText(knobName);
                    expect(lineOf(readScreen(), "  " + nameText + ": ").contains(": knob, "), lineOf(readScreen(), "  " + nameText + ": "));
                    auto* k = dynamic_cast<coolsynth::controls::Knob*>(panel->board().map().find(nameText));
                    expect(k != nullptr && k->parameter() != nullptr, nameText + " is a knob with a setting");
                    if (k == nullptr || k->parameter() == nullptr)
                        continue;
                    auto* p = k->parameter();
                    const float valueBefore = p->getValue();
                    const double to = valueBefore > 0.5f ? 0.0 : 1.0;
                    const auto answer = firstText(call(R"({"name":"click","arguments":{"name":")" + nameText + R"(","value":)" + juce::String(to, 1) + "}}"));
                    expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 120));
                    expectWithinAbsoluteError(p->getValue(), static_cast<float>(to), 1.0e-4f, nameText + " set as one drag");
                    panel->frameNow();
                    expect(lineOf(readScreen(), "  " + nameText + ": ").contains("= " + p->getCurrentValueAsText()), lineOf(readScreen(), "  " + nameText + ": "));
                    expect(synth->undo(), nameText + ": one undo");
                    expectWithinAbsoluteError(p->getValue(), valueBefore, 1.0e-4f, nameText + " back");
                    panel->frameNow();
                }
                expect(lineOf(readScreen(), "  arp.noteSteps: ").contains("knob, Note loop Length (printed Length) = "), lineOf(readScreen(), "  arp.noteSteps: "));
                expect(lineOf(readScreen(), "  arp.rotation: ").contains("knob, Offset = "), lineOf(readScreen(), "  arp.rotation: "));
                for (const char* nameText : { "arpBox", "lane.voices", "lane.arp", "lane.chord", "arp.on", "arp.latch", "arp.rhythm", "arp.rate", "arp.pattern",
                                              "arp.octaves", "arp.gate", "arp.swing", "arp.chance", "arp.rotation", "arp.steps", "arp.pulses", "arp.noteSteps",
                                              "arp.notePulses", "chord.on", "chord.learn", "chord.type", "chord.strum", "arp.layers.a", "arp.layers.b", "arp.layers.ab" })
                    (void) isPicture(nameText);
                chordType->setValueNotifyingHost(chordTypeWas);
                chordOnSetting->setValueNotifyingHost(chordOnWas);
                panel->frameNow();
                const auto pictureText = [&](const juce::String& area)
                { return call(R"({"name":"screenshot","arguments":{"area":")" + area + R"(","zoom":1}})")["result"]["content"][1]["text"].toString(); };
                const auto sizeOf = [](juce::Rectangle<float> r) { return juce::String(juce::roundToInt(r.getWidth())) + " x " + juce::String(juce::roundToInt(r.getHeight())); };
                // 0.29.0 (ClosedLid.h): two rows from 20 to 1260, 204 high: the Arp and the Chord, the Voices under them
                // (0.31.0: the Arp 941, the Voices 518)
                namespace lanes = coolsynth::panel::closedLid;
                const auto arpBoxSize = sizeOf({ lanes::left, 0.0f, lanes::right - lanes::left, lanes::laneHeight });
                expect(pictureText("arpBox").contains(arpBoxSize), "the Arp, Chord and Voices lanes " + arpBoxSize + ", " + pictureText("arpBox"));
                expect(pictureText("lane.arp").contains(sizeOf(lanes::arpLane(lanes::lanesTop))), "the Arp lane, " + pictureText("lane.arp"));
                expect(pictureText("lane.chord").contains(sizeOf(lanes::chordLane(lanes::lanesTop))), "the Chord lane, " + pictureText("lane.chord"));
                expect(pictureText("lane.voices").contains(sizeOf(lanes::voicesLane(lanes::lanesTop))), "the Voices lane, " + pictureText("lane.voices"));
                screenNow = readScreen();
                expect(lineOf(screenNow, "  lane.arp: ").contains("lane, Arp"), lineOf(screenNow, "  lane.arp: "));
                expect(lineOf(screenNow, "  lane.chord: ").contains("lane, Chord"), lineOf(screenNow, "  lane.chord: "));
                expect(lineOf(screenNow, "  lane.voices: ").contains("lane, Voices"), lineOf(screenNow, "  lane.voices: "));
                expect(! screenNow.contains("  lane.sounds: "), "the Sounds lane gone (D604)");
                // 0.10.1 bundle 2: the scroll mark pictured and read (read only), the rows' pills read; 0.25.0 (D604): in the
                // sound list's popup, opened by the sound's name for its picture
                if (! panel->board().soundListOpen())
                    expect(firstText(call(R"({"name":"click","arguments":{"name":"sound.name"}})")).startsWith("Clicked sound.name"), "the sound list's popup opened");
                panel->frameNow();
                expect(panel->board().soundListOpen(), "the popup open");
                // 0.25.0: check on the first run (the popup's well is still 148 high, SoundList::plateHeight; the mark 136 as in WP42)
                expect(pictureText("list.scroll").contains("3 x 136"), "the scroll mark (WP42: the list's well 148), " + pictureText("list.scroll"));
                (void) panel->board().closeSoundList();
                panel->frameNow();
                expect(lineOf(screenNow, "  list.scroll: ").contains("rows ") && lineOf(screenNow, "  list.scroll: ").contains(" in view"), lineOf(screenNow, "  list.scroll: "));
                expect(lineOf(screenNow, "  keys.zones: ").contains("zone lines"), lineOf(screenNow, "  keys.zones: "));
                // 0.32.0 (D647): arp.more back as a new part, the Arp's side column opening its full view
                expect(lineOf(screenNow, "  arp.more: ").contains("button, the Arp's side column"), "0.32.0: " + lineOf(screenNow, "  arp.more: "));
                expect(lineOf(screenNow, "PLAY: ").contains("Trigger loop Length ") && lineOf(screenNow, "PLAY: ").contains("Chance "), lineOf(screenNow, "PLAY: "));
                expect(! lineOf(screenNow, "VOICES: ").contains("Arp "), "0.31.0: the Arp pill left the Voices row: " + lineOf(screenNow, "VOICES: "));
                expect(lineOf(screenNow, "PLAY: ").contains("Layers A+B"), "the arp's Layers in the Arp row: " + lineOf(screenNow, "PLAY: "));
                arpOn->setValueNotifyingHost(0.0f);
                panel->frameNow();
                if (! playWasShown)
                    (void) call(R"({"name":"click","arguments":{"name":"view.play"}})");
                panel->frameNow();
            }

            // D443, WP10 chunk 6: the sound list's row menu (the panel's own Menu, not a JUCE PopupMenu) and its rows, the
            // Rename box with "Name already in use", its Replace step, the Delete box, the top bar's Revert; each name read,
            // clicked and pictured, what a click changed undone. Two saved sounds in a folder of the test's, and a folder of
            // the test's for the Recycle Bin. "Show in folder" is read and pictured, never clicked: it opens a window
            {
                using coolsynth::presets::MySounds;
                using Mode = coolsynth::panel::SmallBox::Mode;
                const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory);
                const auto folder = temp.getChildFile("CoolSynth MCP My Sounds test"), bin = temp.getChildFile("CoolSynth MCP Bin test");
                (void) folder.deleteRecursively();
                (void) bin.deleteRecursively();
                (void) bin.createDirectory();
                MySounds::setFolderForTesting(folder);
                bool binWorks = true;
                MySounds::setBinForTesting([bin, &binWorks](const juce::File& f) { return binWorks && f.moveFileTo(bin.getChildFile(f.getFileName())); });
                const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6")), dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
                // a click by name, with a choice typed into a text field; the answer checked and the panel caught up
                const auto clickNamed = [&](const juce::String& nameText, const juce::String& choice = {})
                {
                    auto* arguments = new juce::DynamicObject();
                    arguments->setProperty("name", nameText);
                    if (choice.isNotEmpty())
                        arguments->setProperty("choice", choice);
                    auto* params = new juce::DynamicObject();
                    params->setProperty("name", "click");
                    params->setProperty("arguments", juce::var(arguments));
                    const auto answer = firstText(panelServer.handleMessage(request(21, "tools/call", juce::var(params))));
                    expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
                    panel->frameNow();
                    return answer;
                };
                const auto rowOf = [&](const juce::String& sound)
                {
                    const auto rows = model.browserList().rows;
                    const int at = rows.indexOf(sound);
                    expect(at > 0, sound + " in the list: " + rows.joinIntoString(", "));
                    return "list.row." + juce::String(at + 1) + ".menu";
                };
                const auto soundOf = [&](const juce::String& sound) { return model.browserRowSound(model.browserList().rows.indexOf(sound)); };
                const auto inBin = [&](const juce::String& sound) { return bin.getChildFile(MySounds::fileFor(sound).getFileName()); };
                const auto searchAgain = [&]
                {
                    panel->typeSearch({});
                    panel->typeSearch("Mcp"); // the list reads the folder again
                    panel->frameNow();
                };
                auto& box = panel->board().smallBox();
                auto& menu = panel->board().menu();

                expect(firstText(call(R"({"name":"load_preset","arguments":{"name":"Supersaw"}})")).contains("Supersaw"));
                model.clearLayer(1); // a sound of one layer: the menu's two loads apply to it
                expect(synth->saveMySound("Mcp Lead", false) == SynthAudioProcessor::SaveResult::saved, "a saved sound");
                // the other one not the same values: a load that changes no value leaves no undo step
                // (ParameterUndoHistory keeps only a change)
                if (auto* p = synth->getValueTreeState().getParameter("pA.g1.p1"))
                    p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.15f : 0.85f);
                expect(synth->saveMySound("Mcp Bass", false) == SynthAudioProcessor::SaveResult::saved, "and another");
                panel->frameNow();
                if (synth->getViewState().lidOpen)
                    (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
                // 0.25.0 (D604): the sound list is the sound name's popup; opened for its rows' pictures, closed at the end
                if (! panel->board().soundListOpen())
                    (void) clickNamed("sound.name");
                expect(panel->board().soundListOpen(), "the sound list's popup open");
                (void) clickNamed("search", "Mcp"); // typed into the list's search field: the two found

                // the row's menu opener: read, pictured, clicked; the menu open under the same name, each row named
                auto opener = rowOf("Mcp Lead");
                screenNow = readScreen();
                expect(lineOf(screenNow, "  " + opener + ": ").contains("row menu of \"Mcp Lead\", closed"), lineOf(screenNow, "  " + opener + ": "));
                (void) isPicture(opener);
                (void) clickNamed(opener);
                expect(menu.showing(), "the row menu open");
                screenNow = readScreen();
                expect(lineOf(screenNow, "  " + opener + ": ").contains("menu, open, \"Mcp Lead\""), lineOf(screenNow, "  " + opener + ": "));
                (void) isPicture(opener);
                for (const auto& row : { juce::String("Load into layer A"), juce::String("Load into layer B"), "Rename" + dots, "Delete" + dots,
                                         juce::String("Show in folder"), juce::String("Back") })
                {
                    const auto line = lineOf(screenNow, "  " + opener + "." + row + ": ");
                    expect(line.contains("menu row, " + row) && ! line.contains("dim"), "a saved sound of one layer, every row applies: " + line);
                    (void) isPicture(opener + "." + row);
                }
                expect(firstText(call(R"({"name":"click","arguments":{"name":"escape"}})")).startsWith("Clicked escape (the menu or box closed)"));
                panel->frameNow();
                expect(! menu.showing(), "escape closed it");
                expect(lineOf(readScreen(), "  " + opener + ": ").contains("closed"), "the row's opener named again");
                expect(! readScreen().contains("  " + opener + ".Back: "), "the rows' names gone");

                // WP11: every knob's menu by the knob's name and ".menu", its rows by their words, pictured; a row picked by name
                {
                    expect(firstText(call(R"({"name":"click","arguments":{"name":"macro.1.menu"}})")).startsWith("Clicked macro.1.menu"), "the knob menu by name");
                    panel->frameNow();
                    expect(menu.showing() && menu.spec().mapName == "macro.1.menu", "the knob menu open");
                    const auto knobScreen = readScreen();
                    for (const auto& row : { juce::String("Reset"), "Enter value" + dots, juce::String("MIDI learn"), juce::String("Remove MIDI mapping"),
                                             "MIDI controller setup" + dots, juce::String("Lock through sound changes") })
                    {
                        expect(knobScreen.contains("  macro.1.menu." + row + ": "), "read_screen lacks macro.1.menu." + row);
                        (void) isPicture("macro.1.menu." + row);
                    }
                    expect(lineOf(knobScreen, "  macro.1.menu.Remove MIDI mapping: ").contains("dim"), "Remove dim with nothing mapped");
                    if (auto* m = dynamic_cast<coolsynth::controls::Knob*>(panel->board().map().find("macro.1")); m != nullptr && m->parameter() != nullptr)
                    {
                        m->setFromOutside(0.9f);
                        (void) clickNamed("macro.1.menu.Reset");
                        panel->frameNow();
                        expect(! menu.showing(), "a row picked closes it");
                        expectWithinAbsoluteError(m->parameter()->getValue(), m->parameter()->getDefaultValue(), 1.0e-4f, "Reset by name: as a double-click");
                    }
                    (void) clickNamed("macro.1.menu");
                    expect(firstText(call(R"({"name":"click","arguments":{"name":"escape"}})")).startsWith("Clicked escape (the menu or box closed)"));
                    panel->frameNow();
                    expect(! menu.showing(), "escape closed the knob menu");
                }

                // "Load into layer A" and "Load into layer B": the sound into that layer, one undo step each
                for (const auto& load : { juce::String("Load into layer A"), juce::String("Load into layer B") })
                {
                    opener = rowOf("Mcp Lead");
                    (void) clickNamed(opener);
                    (void) clickNamed(opener + "." + load);
                    expect(! menu.showing(), "a row picked closes the menu");
                    expect(synth->layerSound(load.endsWith("A") ? 0 : 1).name == "Mcp Lead", load + ": " + synth->getPatchName());
                    expect(synth->undo(), load + ": one undo");
                    panel->frameNow();
                }

                // Rename…, a name in use: "Name already in use", Rename asks Replace first; Cancel renames nothing
                opener = rowOf("Mcp Lead");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Rename" + dots);
                expect(box.showing() && box.mode() == Mode::rename, "the Rename box");
                screenNow = readScreen();
                expect(lineOf(screenNow, "  rename: ").contains("small box, Rename sound \"Mcp Lead\""), lineOf(screenNow, "  rename: ")); // WP15 E16: the box names its subject
                expect(lineOf(screenNow, "  rename.field: ").contains("\"Mcp Lead\""), lineOf(screenNow, "  rename.field: "));
                expect(lineOf(screenNow, "  rename.Name already in use: ").contains("not shown"), "its own name is not in use");
                for (const char* nameText : { "rename", "rename.field", "rename.Rename", "rename.Cancel" })
                    (void) isPicture(nameText);
                (void) clickNamed("rename.field", "Mcp Bass");
                screenNow = readScreen();
                expect(lineOf(screenNow, "  rename.Name already in use: ").contains("words, shown"), lineOf(screenNow, "  rename.Name already in use: "));
                expectEquals(box.warning(), juce::String("Name already in use"));
                (void) isPicture("rename.Name already in use");
                (void) clickNamed("rename.Rename");
                expect(box.showing() && box.mode() == Mode::replace, "the Replace step in the same place");
                screenNow = readScreen();
                expect(lineOf(screenNow, "  replace: ").contains("Replace \"Mcp Bass\"?"), lineOf(screenNow, "  replace: "));
                expect(! screenNow.contains("  rename: "), "the Rename box's names gone");
                for (const char* nameText : { "replace", "replace.Replace", "replace.Cancel" })
                    (void) isPicture(nameText);
                (void) clickNamed("replace.Cancel");
                expect(! box.showing(), "Cancel closed it");
                expect(MySounds::fileFor("Mcp Lead").existsAsFile() && MySounds::fileFor("Mcp Bass").existsAsFile(), "nothing renamed");
                expect(! readScreen().contains("  replace: "), "its names gone");

                // Rename… to a new name: renamed; and back, as the box would
                opener = rowOf("Mcp Lead");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Rename" + dots);
                (void) clickNamed("rename.Cancel");
                expect(! box.showing(), "the Rename box's Cancel");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Rename" + dots);
                expect(firstText(call(R"({"name":"click","arguments":{"name":"escape"}})")).startsWith("Clicked escape (the menu or box closed)"));
                panel->frameNow();
                expect(! box.showing(), "escape closed the Rename box");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Rename" + dots);
                (void) clickNamed("rename.field", "Mcp Lead Two");
                (void) clickNamed("rename.Rename");
                expect(! box.showing(), "renamed, closed");
                expect(MySounds::fileFor("Mcp Lead Two").existsAsFile() && ! MySounds::fileFor("Mcp Lead").existsAsFile(), "the file renamed");
                expect(model.browserList().rows.contains("Mcp Lead Two"), "the list follows");
                expect(model.renameSound(soundOf("Mcp Lead Two"), "Mcp Lead", false) == coolsynth::ui::InterfaceModel::FileResult::done, "renamed back");
                panel->frameNow();

                // Replace: the old one to the Bin, the renamed one under its name; undone by hand
                opener = rowOf("Mcp Lead");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Rename" + dots);
                (void) clickNamed("rename.field", "Mcp Bass");
                (void) clickNamed("rename.Rename");
                (void) clickNamed("replace.Replace");
                expect(! box.showing(), "replaced, closed");
                expect(inBin("Mcp Bass").existsAsFile(), "the old Mcp Bass in the Bin");
                expect(MySounds::fileFor("Mcp Bass").existsAsFile() && ! MySounds::fileFor("Mcp Lead").existsAsFile(), "Mcp Lead under its name");
                expect(model.renameSound(soundOf("Mcp Bass"), "Mcp Lead", false) == coolsynth::ui::InterfaceModel::FileResult::done, "renamed back");
                expect(inBin("Mcp Bass").moveFileTo(MySounds::fileFor("Mcp Bass")), "out of the Bin");
                searchAgain();

                // Delete…: Cancel keeps it; a Bin that fails keeps it with the hint line's notice; Delete moves it to the Bin
                opener = rowOf("Mcp Lead");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Delete" + dots);
                expect(box.showing() && box.mode() == Mode::remove, "the Delete box");
                screenNow = readScreen();
                expect(lineOf(screenNow, "  delete: ").contains("small box, Delete \"Mcp Lead\""), lineOf(screenNow, "  delete: "));
                for (const char* nameText : { "delete", "delete.Delete", "delete.Cancel" })
                    (void) isPicture(nameText);
                (void) clickNamed("delete.Cancel");
                expect(! box.showing() && MySounds::fileFor("Mcp Lead").existsAsFile(), "Cancel deletes nothing");
                binWorks = false;
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Delete" + dots);
                (void) clickNamed("delete.Delete");
                expect(! box.showing() && MySounds::fileFor("Mcp Lead").existsAsFile(), "the Bin failed: the file stays");
                expect(model.noticeText().startsWith("Could not move \"Mcp Lead\" to the "), model.noticeText());
                binWorks = true;
                opener = rowOf("Mcp Lead");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Delete" + dots);
                (void) clickNamed("delete.Delete");
                expect(! MySounds::fileFor("Mcp Lead").existsAsFile() && inBin("Mcp Lead").existsAsFile(), "moved to the Bin");
                expect(! model.browserList().rows.contains("Mcp Lead"), "the list follows");
                expect(inBin("Mcp Lead").moveFileTo(MySounds::fileFor("Mcp Lead")), "out of the Bin");
                searchAgain();

                // Back: up one level, as the right-click did; here it ends the search
                opener = rowOf("Mcp Lead");
                (void) clickNamed(opener);
                (void) clickNamed(opener + ".Back");
                expect(model.searchText().isEmpty() && ! menu.showing(), "back from what the search found");
                panel->typeSearch({});

                // Revert: grey and inert on a sound as loaded (0.25.0, D604: the bar's Save and Revert always shown); an edit
                // makes its words dark; a click loads it as loaded; the list's Undo row takes it back
                (void) panel->board().closeSoundList(); // the popup opened for the rows above
                expect(firstText(call(R"({"name":"load_preset","arguments":{"name":"Supersaw"}})")).contains("Supersaw"));
                panel->frameNow();
                expect(! synth->isPatchDirty(), "as loaded");
                expect(lineOf(readScreen(), "  play.revert: ").contains("words grey: nothing to revert, a click does nothing"), lineOf(readScreen(), "  play.revert: "));
                if (auto* revert = panel->board().map().find("play.revert"))
                    expectEquals(revert->getHelpText(), juce::String("Nothing to revert: no edits yet"), "its hint while idle");
                (void) isPicture("play.revert"); // shown while idle too
                {
                    const auto recalledBefore = synth->hasEditRecall() ? synth->editRecallName() : juce::String();
                    (void) clickNamed("play.revert");
                    expect(! synth->isPatchDirty() && (synth->hasEditRecall() ? synth->editRecallName() : juce::String()) == recalledBefore,
                           "a click on the idle Revert changes nothing");
                }
                const float loadedAt = macro->getValue();
                (void) call(R"({"name":"click","arguments":{"name":"macro.1","value":0.8}})");
                panel->frameNow();
                const float editedAt = macro->getValue();
                expect(synth->isPatchDirty(), "edited");
                screenNow = readScreen();
                expect(lineOf(screenNow, "  sound.name: ").contains("(edited)"), lineOf(screenNow, "  sound.name: "));
                expect(lineOf(screenNow, "  play.revert: ").contains("words dark"), lineOf(screenNow, "  play.revert: "));
                if (auto* revert = panel->board().map().find("play.revert"))
                    expectEquals(revert->getHelpText(), "Revert: back to Supersaw as loaded" + dot + "click", "WP11's hint");
                (void) isPicture("play.revert");
                (void) isPicture("sound.name");
                (void) clickNamed("play.revert");
                expect(! synth->isPatchDirty(), "back as loaded");
                expectWithinAbsoluteError(macro->getValue(), loadedAt, 1.0e-4f, "the macro as loaded");
                expect(lineOf(readScreen(), "  play.revert: ").contains("words grey"), "idle again");
                expect(synth->hasEditRecall() && synth->editRecallName() == "Supersaw", "the list's Undo row: " + synth->editRecallName());
                expect(synth->restoreEditRecall(), "the list's Undo row taken");
                expectWithinAbsoluteError(macro->getValue(), editedAt, 1.0e-4f, "the edit back");
                expect(synth->isPatchDirty(), "edited again");
                expect(firstText(call(R"({"name":"load_preset","arguments":{"name":"Supersaw"}})")).contains("Supersaw"));

                MySounds::setBinForTesting({});
                MySounds::setFolderForTesting({});
                (void) folder.deleteRecursively();
                (void) bin.deleteRecursively();
            }

            // D443, WP10 chunks 8 to 10: the browser and Save sound, in their own block (browserByMcp)
            browserByMcp(*synth, *panel, panelServer);
            // WP10 chunk 11: the Samples tab and the browser opened from a card (samplesByMcp)
            samplesByMcp(*synth, *panel, panelServer);
            // WP09, WP36: a modulated knob's rest dot and reach (modulationByMcp)
            modulationByMcp(*synth, *panel, panelServer);
            // WP11 bundle 2: the slot menu, its rows beside it, Copy and Paste (slotMenuByMcp)
            slotMenuByMcp(*synth, *panel, panelServer);
            // WP11 bundle 5: the controller tool, the setup card's names, read_screen's controller line (controllerByMcp)
            controllerByMcp(*synth, *panel, panelServer);
            // WP12: the keys tool, read_screen's FOCUS line, the focus mark pictured (keysByMcp)
            keysByMcp(*synth, *panel, panelServer);
            // WP15 bundle 5: an off slot's idle knobs, the bigger arrow's dot (WP39; "N more"'s before), a macro's Rename box, a Free macro (seeingByMcp)
            seeingByMcp(*synth, *panel, panelServer);
            // WP15 bundle 6: a refused typed value on the hint line, a locked knob's value, the lid's settings' menu (knobPolishByMcp)
            knobPolishByMcp(*synth, *panel, panelServer);
            // WP15 bundle 7: Normalize's idle reason and its file's gain, the tab menu's notices (lastPolishByMcp)
            lastPolishByMcp(*synth, *panel, panelServer);
            // WP15 bundle 8: the Atelier the first room in list_presets and read_screen, the numbers kept (atelierFirstByMcp)
            atelierFirstByMcp(*synth, *panel, panelServer);
            // 0.9.2 K10, K11: the controller's marks and the free macros' hand-off (controllerMarksByMcp)
            controllerMarksByMcp(*synth, *panel, panelServer);
        }
    }

private:
    /** WP12 bundle 1 (D443): the `keys` tool walks Tab from macro.1 to macro.2 and F6 to the next region, answering with
        the focus after each key; read_screen's FOCUS line; `focus.mark` pictured after a Tab. */
    MCP_TEST_APART void keysByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(27, "tools/call", juce::var(params)));
        };
        const auto keys = [&](const juce::StringArray& presses, const juce::String& from)
        {
            auto* arguments = new juce::DynamicObject();
            juce::Array<juce::var> list;
            for (const auto& k : presses)
                list.add(k);
            arguments->setProperty("keys", list);
            if (from.isNotEmpty())
                arguments->setProperty("from", from);
            return firstText(tool("keys", arguments));
        };
        beginTest("MCP: the keys tool walks Tab and F6 and says the focus; read_screen's FOCUS line; the mark pictured (WP12)");
        if (synth.getViewState().lidOpen)
            (void) panel.clickForMcp("lid");
        panel.frameNow();
        auto answer = keys({ "Tab" }, "macro.1");
        expect(answer.contains("From macro.1: macro.1: slider"), answer);
        expect(answer.contains("Tab: macro.2: slider"), answer);
        const auto screen = firstText(tool("read_screen", new juce::DynamicObject()));
        expect(screen.contains("FOCUS: macro.2: slider") && screen.contains("the mark round it"), screen.fromFirstOccurrenceOf("FOCUS: ", false, false).upToFirstOccurrenceOf("\n", false, false));
        expect(screen.contains("  focus.mark: the keys' focus mark round macro.2"), "focus.mark in the names");
        auto* arguments = new juce::DynamicObject();
        arguments->setProperty("area", "focus.mark");
        arguments->setProperty("zoom", 2);
        expectEquals(tool("screenshot", arguments)["result"]["content"][0]["type"].toString(), juce::String("image"), "focus.mark pictured");
        const auto regions = panel.board().regions();
        std::size_t macros = 0; // the region holding macro.1 (Macros since bundle 3); F6 goes to the next one's first
        for (std::size_t r = 0; r < regions.size(); ++r)
            if (coolsynth::panel::focus::stopOf(regions[r].controls, panel.board().map().find("macro.1")) >= 0)
                macros = r;
        answer = keys({ "F6" }, "macro.1");
        expect(regions.size() > 1 && answer.contains("F6: " + panel.board().map().nameOf(*regions[(macros + 1) % regions.size()].controls.front())), answer);
        answer = keys({ "Shift+Tab", "Nope+Q" }, {});
        expect(answer.contains("Not a key: 'Nope+Q'"), answer);
        // bundle 4: Shift+F10 on a focused card's type opens the slot menu; the answers name the menu and its lit row
        (void) panel.clickForMcp("lid");
        panel.frameNow();
        answer = keys({ "Shift+F10", "Down", "Escape" }, "card.A.P2.type");
        expect(answer.contains("Shift+F10: the menu card.A.P2.menu") && answer.contains("lit: menuItem"), answer);
        expect(answer.contains("Escape: card.A.P2.type"), answer);
        (void) panel.clickForMcp("lid");
        panel.frameNow();
        coolsynth::panel::focus::moveTo(panel, coolsynth::panel::focus::How::mouse);
        panel.frameNow();

        beginTest("MCP: read_access reads the panel and a named part as a screen reader gets them (WP12 bundle 3)");
        const auto access = [&](const juce::String& nameText)
        {
            auto* arguments = new juce::DynamicObject();
            if (nameText.isNotEmpty())
                arguments->setProperty("name", nameText);
            return tool("read_access", arguments);
        };
        // 0.25.0 (D604): the sound list is the name's popup and the Arp the Play view's, each in the tree while shown
        if (! panel.board().soundListOpen())
            panel.board().openBrowser();
        const bool playWasShown = synth.getViewState().playOpen;
        if (! playWasShown)
            (void) panel.clickForMcp("view.play");
        panel.frameNow();
        const auto whole = firstText(access({}));
        expect(whole.startsWith("The panel as a screen reader gets it"), whole.upToFirstOccurrenceOf("\n", false, false));
        expect(whole.contains("\"Previous sound\"") && whole.contains("\"Sound list\"") && whole.contains("\"Arp\""), "the regions and names in the tree");
        (void) panel.board().closeSoundList();
        if (! playWasShown)
            (void) panel.clickForMcp("view.play");
        panel.frameNow();
        const auto knob = firstText(access("macro.1"));
        expect(knob.startsWith("macro.1 as a screen reader gets it"), knob.upToFirstOccurrenceOf("\n", false, false));
        expect(knob.contains("slider") && knob.contains("["), knob);
        const auto none = access("no.such.part");
        expect(static_cast<bool>(none["result"]["isError"]) && firstText(none).startsWith("Nothing called"), firstText(none));

        beginTest("MCP: Modulate with by name makes a routing and the notice is said; read_screen's SAID block (WP12 bundle 5)");
        (void) panel.clickForMcp("lid");
        panel.frameNow();
        auto* cutoff = dynamic_cast<coolsynth::controls::Knob*>(panel.board().map().find("card.A.P2.knob.1"));
        expect(cutoff != nullptr, "card.A.P2.knob.1");
        if (cutoff != nullptr && cutoff->parameter() != nullptr)
        {
            auto& routings = panel.board().rack().routings();
            const auto id = cutoff->parameter()->getParameterID();
            const auto before = routings.movers(id).size();
            answer = keys({ "Shift+F10" }, "card.A.P2.knob.1");
            const auto click = [&](const juce::String& nameText)
            {
                auto* a = new juce::DynamicObject();
                a->setProperty("name", nameText);
                const auto said = firstText(tool("click", a));
                panel.frameNow();
                return said;
            };
            (void) click("card.A.P2.knob.1.menu.Modulate with");
            const auto opened = firstText(tool("read_screen", new juce::DynamicObject()));
            expect(opened.contains("  card.A.P2.knob.1.menu.Modulate with.Voice LFO 1: "), "its rows by name in read_screen");
            (void) click("card.A.P2.knob.1.menu.Modulate with.Voice LFO 1");
            expectEquals(static_cast<int>(routings.movers(id).size()), static_cast<int>(before) + 1, "a routing made");
            const auto screenText = firstText(tool("read_screen", new juce::DynamicObject()));
            expect(screenText.contains("SAID (the last") && screenText.contains("Modulation added: Voice LFO 1"), screenText.fromFirstOccurrenceOf("SAID", true, false).substring(0, 240));
            (void) keys({ "Escape" }, {});
            // TODO 56: the knob's description names what moves it; the Matrix's rows a list of list items, the arrows by
            // the keys tool, its lenses named with their amounts
            const auto described = firstText(access("card.A.P2.knob.1"));
            expect(described.contains("(Modulated by ") && described.contains("LFO 1 25 %"), described);
            // WP15 E14: the hover tool on the LFO 1 chip outlines the knob, read_screen's OUTLINE line names it
            {
                auto* a = new juce::DynamicObject();
                a->setProperty("name", "source.lfo1");
                const auto hovered = firstText(tool("hover", a));
                expect(hovered.startsWith("Hovered source.lfo1") && hovered.contains("OUTLINE: Voice LFO 1 moves ") && hovered.contains("card.A.P2.knob.1"),
                       hovered.upToFirstOccurrenceOf("\n", false, false));
                auto* off = new juce::DynamicObject();
                off->setProperty("name", "nothing");
                const auto away = firstText(tool("hover", off));
                expect(! away.contains("OUTLINE:"), "the pointer away: no outline");
            }
            // WP15 E13, 0.25.1 (D619): the knob menu's Remove modulation by name, as its other rows: plain with one
            // modulation, its rows beside it with several
            answer = keys({ "Shift+F10" }, "card.A.P2.knob.1");
            const auto menuScreen = firstText(tool("read_screen", new juce::DynamicObject()));
            expect(menuScreen.contains("  card.A.P2.knob.1.menu.Remove modulation: "), "the Remove modulation row in read_screen");
            (void) click("card.A.P2.knob.1.menu.Remove modulation");
            if (routings.movers(id).size() != before) // several: its rows opened beside it
            {
                const auto sub = firstText(tool("read_screen", new juce::DynamicObject()));
                expect(sub.contains("  card.A.P2.knob.1.menu.Remove modulation.Voice LFO 1: ") && sub.contains("  card.A.P2.knob.1.menu.Remove modulation.All: "),
                       "its rows by name, All last");
                (void) click("card.A.P2.knob.1.menu.Remove modulation.Voice LFO 1");
            }
            expectEquals(static_cast<int>(routings.movers(id).size()), static_cast<int>(before), "removed by name");
            synth.undo(); // the routing back for the Matrix's checks
            panel.frameNow();
            // two on the knob: Remove modulation › lists each source and All; All removes both, one undo step
            {
                const int added = routings.add(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo2), id, 0.3f);
                expect(added >= 0, "Voice LFO 2 added");
                panel.frameNow();
                answer = keys({ "Shift+F10" }, "card.A.P2.knob.1");
                (void) click("card.A.P2.knob.1.menu.Remove modulation");
                const auto sub = firstText(tool("read_screen", new juce::DynamicObject()));
                expect(sub.contains("  card.A.P2.knob.1.menu.Remove modulation.Voice LFO 1: ") && sub.contains("  card.A.P2.knob.1.menu.Remove modulation.Voice LFO 2: ")
                           && sub.contains("  card.A.P2.knob.1.menu.Remove modulation.All: "),
                       "each source and All by name");
                (void) click("card.A.P2.knob.1.menu.Remove modulation.All");
                int left = 0;
                for (const auto& r : routings.movers(id))
                    if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                        ++left;
                expectEquals(left, 0, "All removes every modulation on the knob");
                synth.undo(); // one step: both back
                panel.frameNow();
                expectEquals(static_cast<int>(routings.movers(id).size()), static_cast<int>(before) + 2, "one undo step brings both back");
                synth.undo(); // Voice LFO 2's add, its own step
                panel.frameNow();
            }
            // and with none: the row greyed
            const auto lineOf = [](const juce::String& screen, const juce::String& start)
            { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
            if (auto* bare = dynamic_cast<coolsynth::controls::Knob*>(panel.board().map().find("card.A.P2.knob.2")); bare != nullptr && bare->parameter() != nullptr)
            {
                int on = 0;
                for (const auto& r : routings.movers(bare->parameter()->getParameterID()))
                    if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                        ++on;
                answer = keys({ "Shift+F10" }, "card.A.P2.knob.2");
                const auto bareScreen = firstText(tool("read_screen", new juce::DynamicObject()));
                if (on == 0)
                    expect(bareScreen.contains("  card.A.P2.knob.2.menu.Remove modulation: ") && lineOf(bareScreen, "  card.A.P2.knob.2.menu.Remove modulation: ").contains("dim"),
                           "Remove modulation greyed with none: " + lineOf(bareScreen, "  card.A.P2.knob.2.menu.Remove modulation: "));
                (void) keys({ "Escape" }, {});
            }
            expectEquals(static_cast<int>(routings.movers(id).size()), static_cast<int>(before) + 1, "LFO 1 alone added, for the Matrix's checks");
            (void) click("tab.matrix");
            (void) click("matrix.list"); // WP16: the grid shows first
            const auto rows = firstText(access("matrix.rows"));
            expect(rows.contains("list \"") && rows.contains("routing") && rows.contains("listItem \"Voice LFO 1 ") && rows.contains(", 1 of "), rows);
            answer = keys({ "Down" }, "matrix.row.1");
            expect(answer.contains("Down: matrix.row.") && answer.contains(": listItem"), answer);
            (void) click("matrix.grid");
            // WP16: the grid's knobs sliders with their amounts, its empty sockets buttons "Add …"
            const auto cells = firstText(access("matrix.cells"));
            expect(cells.contains("group \"") && cells.contains("slider \"") && cells.contains(" %\"") && cells.contains("button \"Add "), cells);
            (void) click("matrix.list");
            // a menu's columns: groups named by their heads (TODO 56), the Source menu's as the screen reader reads them
            answer = keys({ "Return" }, "matrix.row.1.source");
            const auto menuTree = firstText(access({}));
            expect(menuTree.contains("group \"Envelopes\"") && menuTree.contains("group \"LFOs and random\"") && menuTree.contains("menuItem \"Env 2\""),
                   menuTree.fromFirstOccurrenceOf("popupMenu", true, false).substring(0, 400));
            (void) keys({ "Escape" }, {});
            (void) click("tab.layerA");
            synth.undo();
            panel.frameNow();
        }
        (void) panel.clickForMcp("lid");
        coolsynth::panel::focus::moveTo(panel, coolsynth::panel::focus::How::mouse);
        panel.frameNow();
    }

    /** WP11 bundle 5 (D443, TODO 28): the `controller` tool sends a CC, a note and a relative step into the controller
        input and says what it reached, landing on the knob the open card's page says; the setup card's rows by name, its
        driver row read and never clicked; read_screen's CONTROLLER line. */
    MCP_TEST_APART void controllerByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        namespace cm = coolsynth::midi;
        auto& model = synth.getInterfaceModel();
        auto& setup = cm::ControllerSetup::instance();
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(26, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto clickNamed = [&](const juce::String& nameText)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            return answer;
        };
        const auto send = [&](const juce::String& kind, int channel, int number, const char* field, int amount)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("kind", kind);
            arguments->setProperty("channel", channel);
            arguments->setProperty("number", number);
            arguments->setProperty(field, amount);
            const auto answer = firstText(tool("controller", arguments));
            panel.frameNow();
            return answer;
        };

        beginTest("MCP: the controller tool sends a CC, a step and a note and says what each reached (WP11 bundle 5, TODO 28)");
        cm::ControllerMap map;
        map.link(cm::Place::knob1, { cm::ControlId::Kind::cc, 2, 21 }, cm::Encoding::binaryOffset);
        map.link(cm::Place::knob2, { cm::ControlId::Kind::cc, 2, 22 }, cm::Encoding::absolute);
        map.link(cm::Place::page, { cm::ControlId::Kind::note, 10, 40 }, cm::Encoding::absolute);
        setup.useForTesting(map); // nothing written to this computer's setup
        if (! synth.getViewState().lidOpen) // 0.25.0 (D604): the Editor view, the lid's heir ("Editor shown" in read_screen)
            (void) panel.clickForMcp("lid");
        (void) clickNamed("tab.layerA");
        (void) clickNamed("card.A.G1");
        expect(model.controllerCard() == coolsynth::ui::InterfaceModel::KnobsCard { 0, 0, 0, false, false }, "the knobs on G1");
        auto* first = model.controllerKnobParameter(1);
        expect(first != nullptr);
        if (first == nullptr)
            return;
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

        beginTest("MCP: read_screen's controller line, the knobs' card, page and settings");
        auto screen = readScreen();
        const auto line = screen.fromFirstOccurrenceOf("CONTROLLER: ", false, false).upToFirstOccurrenceOf("\n", false, false);
        // 0.11.0 (WP34 bundle 3): the panel's words for the card (panelWhere: "A · Ladder"); cardWhere keeps the codes for
        // the DAW's remote control pages
        expect(line.contains("its knobs follow " + model.panelWhere(model.controllerCard())) && line.contains("knob 1 " + model.controllerKnob(1).name)
                   // the faders only where the profile has them (WP26 C19): this one has none
                   && line.contains(model.controllerHasFader(1) ? "faders Layer A" : "; no faders"),
               line);

        const auto lineOf = [](const juce::String& text, const juce::String& start)
        { return text.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        beginTest("MCP: the setup card's rows by name; the driver's row read, never clicked");
        panel.showControllerSetup();
        panel.frameNow();
        screen = readScreen();
        for (const auto* nameText : { "controller.close", "controller.presets", "controller.load", "controller.guided", "controller.single",
                                  "controller.reset", "controller.driver" })
            expect(screen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);
        expect(screen.contains("controller.driver: read only, the MiniLab 3 driver: "), "the driver row read");
        expect(lineOf(screen, "  controller.row.Status: ").startsWith("  controller.row.Status: group, Status"), "its rows as groups by name (TODO 56): " + lineOf(screen, "  controller.row.Status: "));
        expect(clickNamed("controller.driver").startsWith("Not clicked"), "never clicked");
        expect(clickNamed("controller.single").startsWith("Not clicked"), "words only");
        expect(clickNamed("controller.presets").startsWith("Clicked"), "the presets' list opens");
        expect(readScreen().contains("controller.preset.Novation Circuit / Circuit Tracks"), "its rows by name");
        expect(clickNamed("controller.preset.Novation Circuit / Circuit Tracks").startsWith("Clicked"));
        expectEquals(panel.board().controllerCard().chosenController(), juce::String("Novation Circuit / Circuit Tracks"));
        expect(clickNamed("controller.load").startsWith("Clicked"));
        expectEquals(setup.map().profileId, juce::String("novation.circuit"), "Load by name");
        expect(clickNamed("controller.guided").startsWith("Clicked") && panel.board().controllerCard().stepping(), "the guided setup");
        expect(clickNamed("controller.step.skip").startsWith("Clicked"));
        expectEquals(panel.board().controllerCard().stepWords()[0], juce::String("Step 2 of 17"));
        expect(readScreen().contains("controller.step.cancel"), "Cancel by its name (K14)");
        // the step's lines as text elements by name (TODO 56)
        screen = readScreen();
        expect(lineOf(screen, "  controller.step.number: ").contains("text, \"Step 2 of 17\"") && lineOf(screen, "  controller.step.place: ").contains("\"Knob 2\""),
               lineOf(screen, "  controller.step.number: ") + " / " + lineOf(screen, "  controller.step.place: "));
        expect(clickNamed("controller.step.back").startsWith("Clicked"));
        expectEquals(panel.board().controllerCard().stepWords()[0], juce::String("Step 1 of 17"));
        expect(clickNamed("controller.step.done").startsWith("Clicked") && ! panel.board().controllerCard().stepping(), "Done");
        expect(clickNamed("controller.reset").startsWith("Clicked"));
        expect(clickNamed("controller.reset.cancel").startsWith("Clicked") && ! setup.map().empty(), "Cancel keeps them");
        (void) clickNamed("controller.reset");
        expect(clickNamed("controller.reset.remove").startsWith("Clicked") && setup.map().empty(), "Remove: none left");
        expect(clickNamed("controller.close").startsWith("Clicked") && ! panel.board().controllerCard().showing(), "closed");
        expect(! readScreen().contains("controller.load:"), "its names gone with it");
        setup.useForTesting({});
    }

    /** WP15 bundle 6 (D443): a text typed through the keys tool that says no value is refused, its words in read_screen's
        HINT LINE; a locked knob's line gives its value and the padlock on its cap; Balance, Detune and Spread (0.25.0,
        D604: the top card's sliders, their tab.* names kept) open the knob menu by '.menu', its rows by their words, Lock
        clicked by name. */
    MCP_TEST_APART void knobPolishByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(28, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf("  " + start + ": ", false, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto clickNamed = [&](const juce::String& nameText)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            return answer;
        };
        const auto keys = [&](const juce::StringArray& pressed, const juce::String& from)
        {
            auto* arguments = new juce::DynamicObject();
            juce::Array<juce::var> list;
            for (const auto& k : pressed)
                list.add(k);
            arguments->setProperty("keys", list);
            if (from.isNotEmpty())
                arguments->setProperty("from", from);
            const auto answer = firstText(tool("keys", arguments));
            panel.frameNow();
            return answer;
        };
        beginTest("MCP: a refused typed value on the hint line, a locked knob's value beside its padlock, the lid's settings' knob menu (WP15 bundle 6)");
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"));
        }
        synth.clearLocks();
        if (! synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        (void) clickNamed("tab.layerA");

        // a text that says no value, typed by the click tool's choice (as Enter value… then Return): refused in words,
        // the box open; the keys tool's Escape from the knob closes it and the value stays
        const auto before = lineOf(readScreen(), "card.A.P2.knob.1");
        const auto typeInto = [&](const juce::String& nameText, const juce::String& text)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            arguments->setProperty("choice", text);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            return answer;
        };
        const auto typed = typeInto("card.A.P2.knob.1", "abc");
        expect(typed.startsWith("Refused: Cutoff: \"abc\" is not a value"), typed.substring(0, 200));
        auto screen = readScreen();
        const auto hintLine = screen.fromFirstOccurrenceOf("HINT LINE: ", false, false).upToFirstOccurrenceOf("\n", false, false);
        expect(hintLine.contains("Cutoff: \"abc\" is not a value"), "the refusal in read_screen: " + hintLine);
        auto* cutoffKnob = dynamic_cast<coolsynth::controls::Knob*>(panel.board().map().find("card.A.P2.knob.1"));
        expect(cutoffKnob != nullptr && cutoffKnob->typing(), "the box stays open");
        (void) keys({ "Escape" }, "card.A.P2.knob.1");
        expect(cutoffKnob != nullptr && ! cutoffKnob->typing(), "Escape from the knob closed it");
        expectEquals(lineOf(readScreen(), "card.A.P2.knob.1"), before, "the value kept");
        // a value that reads: set, the box closed; Balance (the top card's slider, D604) takes "A 20"
        expect(typeInto("card.A.P2.knob.1", "1.2 kHz").startsWith("Clicked card.A.P2.knob.1"), "1.2 kHz typed");
        expect(lineOf(readScreen(), "card.A.P2.knob.1").contains("1.20 kHz"), lineOf(readScreen(), "card.A.P2.knob.1"));
        expect(typeInto("tab.balance", "A 20").startsWith("Clicked tab.balance"), "A 20 typed on Balance");
        // 0.25.0: check on the first run (Balance is the top card's slider now, D604: its value as the Knob words it)
        expect(lineOf(readScreen(), "tab.balance").contains("Balance = A 20 %"), lineOf(readScreen(), "tab.balance"));
        expect(typeInto("tab.detune", "wide").startsWith("Refused: Detune: \"wide\" is not a value"), "Detune refuses a word");
        (void) keys({ "Escape" }, "tab.detune");

        // a locked knob: its value and its padlock in its line
        (void) clickNamed("card.A.P2.knob.1.menu");
        (void) clickNamed("card.A.P2.knob.1.menu.Lock through sound changes");
        screen = readScreen();
        const auto knobLine = lineOf(screen, "card.A.P2.knob.1");
        expect(knobLine.contains(" = ") && knobLine.contains("locked (a padlock on its cap)"), knobLine);
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("area", "card.A.P2.knob.1");
            arguments->setProperty("zoom", 2);
            expect(tool("screenshot", arguments)["result"]["content"][0]["type"].toString() == "image", "the locked knob pictured");
        }
        synth.clearLocks();
        panel.frameNow();

        // the layer settings, the top card's sliders (0.25.0, D604): the knob menu by name, Lock and MIDI learn among its
        // rows, Lock clicked
        for (const auto* nameText : { "tab.balance", "tab.detune", "tab.spread" })
        {
            const juce::String n(nameText);
            expect(lineOf(readScreen(), n).contains("setting, ") && lineOf(readScreen(), n).contains("(a slider on the top card)"), lineOf(readScreen(), n));
            (void) clickNamed(n + ".menu");
            screen = readScreen();
            expect(screen.contains("  " + n + ".menu.MIDI learn: ") && screen.contains("  " + n + ".menu.Lock through sound changes: "), n + ": its rows in read_screen");
            (void) clickNamed(n + ".menu.Lock through sound changes");
            expect(lineOf(readScreen(), n).contains("locked"), lineOf(readScreen(), n));
        }
        synth.clearLocks();
        panel.frameNow();
    }

    /** WP15 bundle 7 (D443): Normalize's line says "idle: built-in instrument" on a built-in instrument and the gain a
        player's file was levelled by, the file chooser's line too; the tab menu's Double, clicked by name, says on
        read_screen's HINT LINE what it did and to which layer. */
    MCP_TEST_APART void lastPolishByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(29, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf("  " + start + ": ", false, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto lineWith = [](const juce::String& screen, const juce::String& words)
        {
            for (const auto& line : juce::StringArray::fromLines(screen))
                if (line.contains(words))
                    return line;
            return juce::String();
        };
        const auto clickNamed = [&](const juce::String& nameText)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            return answer;
        };
        beginTest("MCP: Normalize's idle reason and its file's gain in read_screen; the tab menu's Double said on the HINT LINE (WP15 bundle 7)");
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"));
        }
        if (! synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        (void) clickNamed("tab.layerA");
        auto& state = synth.getValueTreeState();
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.g1.type")))
            type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Sample"))));
        panel.frameNow();
        // WP39: the bigger arrow opens all settings (0.11.0: the side tab; was "N more"). 0.32.0 (D647): the › widens the
        // card first and opens its full view once the row has no room; Normalize, a switch, is on the full view's head
        // line (card.A.G1.opened.head.Normalize), so its own line is read, not the full view's head words
        for (int i = 0; i < 6 && panel.board().rack().unfolded().source() == nullptr; ++i)
            (void) clickNamed("card.A.G1.grow");
        auto line = lineWith(readScreen(), "card.A.G1.opened.head.Normalize: ");
        expect(line.isNotEmpty(), "Normalize on the full view's head line");
        expect(line.contains("idle: built-in instrument"), "a built-in instrument: " + line);
        synth.setUserFile(0, 1, "McpLastPolish/Mine.wav");
        synth.levelUserFilesNow();
        synth.setUserFileGain(0, 1, 3.3f);
        panel.frameNow();
        auto screen = readScreen();
        line = lineWith(screen, "card.A.G1.opened.head.Normalize: ");
        expect(! line.contains("idle") && line.contains("gain +3.3 dB"), "the player's file: " + line);
        // 0.11.0 (WP34): while the card is open, read_screen names its knobs card.A.G1.opened.knob.N
        expect(lineOf(screen, "card.A.G1.opened.knob.1").contains("gain +3.3 dB"), "the chooser: " + lineOf(screen, "card.A.G1.opened.knob.1"));
        synth.setUserFile(0, 1, {});
        panel.frameNow();

        // the tab menu's Double by name: what it did, on the hint line
        (void) clickNamed("tab.layerA.menu");
        (void) clickNamed("tab.layerA.menu.Double");
        const auto hintLine = readScreen().fromFirstOccurrenceOf("HINT LINE: ", false, false).upToFirstOccurrenceOf("\n", false, false);
        expect(hintLine.contains("Doubled A onto B") && hintLine.contains("Detune 14.0 ct"), "Double said: " + hintLine);
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            (void) tool("load_preset", arguments);
        }
        panel.frameNow();
    }

    /** WP15 bundle 8 (D443, D469): list_presets lists the Atelier's sounds first and the Workshop's after them, each
        with its own number, and load_preset loads by those numbers as 0.9.0 did (K17); read_screen's SOUND LIST names
        the Atelier the first room, the Workshop the second. */
    /** 0.9.2, K10 and K11 (D467, D443): read_screen's CONTROLLER MARKS line says the badges the Play strip draws, the free
        macros' hand-off and the learned settings; hidden with no controller; the CONTROLLER line names knobs 5 to 8
        (Free since WP40). */
    MCP_TEST_APART void controllerMarksByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        namespace cm = coolsynth::midi;
        auto& model = synth.getInterfaceModel();
        auto& setup = cm::ControllerSetup::instance();
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(32, "tools/call", juce::var(params)));
        };
        const auto lineOf = [&](const juce::String& start)
        {
            panel.frameNow();
            const auto screen = firstText(tool("read_screen", new juce::DynamicObject()));
            return screen.fromFirstOccurrenceOf(start, false, false).upToFirstOccurrenceOf("\n", false, false);
        };
        beginTest("MCP: read_screen's CONTROLLER MARKS: the badges, the free macros' hand-off, a learned setting; none without a controller (0.9.2, K10, K11)");
        setup.useForTesting({});
        model.setHardwareConnected(false);
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"), "Supersaw: Warmth, Thickness, Tail, Vibrato; macros 5 to 8 free");
        }
        if (synth.getViewState().lidOpen)
            (void) panel.clickForMcp("lid");
        auto marks = lineOf("CONTROLLER MARKS: ");
        expect(marks.startsWith("hidden, no controller connected") && marks.contains("on the Play strip: none"), marks);

        model.setHardwareConnected(true); // the MiniLab on its driver
        marks = lineOf("CONTROLLER MARKS: ");
        expect(marks.startsWith("shown"), marks);
        for (const auto* wanted : { "Macro 1 Warmth 1", "Macro 4 Vibrato 4", "Macro 5 Free 5", "Macro 8 Free 8", "Layer A F1", "Layer B F2",
                                    "FX send F3", "Volume F4", "pads: not used" })
            expect(marks.contains(wanted), juce::String("lacks \"") + wanted + "\": " + marks);
        // WP31: K10's "→ Glide" words are gone. 0.14.0 (WP40, D566): knobs 5 to 8 free have no default ("Macro 5 Free 5")
        expect(! marks.contains(juce::String(juce::CharPointer_UTF8("\xe2\x86\x92 Glide"))) && ! marks.contains("Glide A 5") && ! marks.contains("Volume 8"),
               "the free knobs without defaults: " + marks);
        const auto controller = lineOf("CONTROLLER: ");
        expect(controller.contains("knob 5 Free = ") && controller.contains("knob 8 Free = "), controller);

        // a learned single setting: its mark, CC 74, beside knob 7's on Space
        cm::ControllerMap map;
        map.link(juce::String(coolsynth::parameters::ids::space), { cm::ControlId::Kind::cc, 1, 74 }, cm::Encoding::absolute);
        setup.useForTesting(map);
        marks = lineOf("CONTROLLER MARKS: ");
        expect(marks.contains("Space CC74") && marks.contains("learned settings: CC74 " + juce::String(coolsynth::parameters::ids::space)), marks);

        // the lid open and no card open: the hand-off stays (0.9.6, K10 follows the card, not the lid)
        (void) panel.clickForMcp("lid");
        model.openHomeFor(0);
        marks = lineOf("CONTROLLER MARKS: ");
        expect(marks.contains("Macro 5 Free 5"), "the lid open, no card: " + marks);
        // a card open: the knobs on the card, the faders' four keep F1 to F4, no free macro's words
        model.openSlot(0, 1, 1);
        marks = lineOf("CONTROLLER MARKS: ");
        expect(marks.contains("Volume F4") && ! marks.contains("Macro 5 Free 5") && ! marks.contains(juce::String(juce::CharPointer_UTF8("\xe2\x86\x92"))), "a card open: " + marks);
        model.openHomeFor(0);
        (void) panel.clickForMcp("lid");

        setup.useForTesting({});
        model.setHardwareConnected(false);
        expect(lineOf("CONTROLLER MARKS: ").contains("on the Play strip: none"), "gone with the controller");
    }

    MCP_TEST_APART void atelierFirstByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(31, "tools/call", juce::var(params)));
        };
        beginTest("MCP: list_presets and read_screen's rooms put the Atelier first, the Workshop second; the numbers are 0.9.0's (WP15 bundle 8)");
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

        // the sound list's rows (0.25.0, D604: read_screen gives them whether its popup shows or not; the Editor hidden as
        // the lid was closed before)
        const bool lidWasOpen = synth.getViewState().lidOpen;
        if (lidWasOpen)
            (void) panel.clickForMcp("lid");
        auto& model = synth.getInterfaceModel();
        model.openHomeFor(0);
        model.browserBack();
        panel.frameNow();
        const auto screen = firstText(tool("read_screen", new juce::DynamicObject()));
        juce::StringArray listed;
        bool inList = false;
        for (const auto& line : juce::StringArray::fromLines(screen))
        {
            if (line.startsWith("SOUND LIST: "))
                inList = true;
            else if (inList && line.startsWith("the list ")) // 0.25.0 (D604): the popup's state on the first line, the list's head on the next
                continue;
            else if (inList && line.startsWith("  "))
                listed.add(line.trim().trimCharactersAtStart("> ").upToFirstOccurrenceOf("   ", false, false));
            else if (inList)
                break;
        }
        int at = listed.indexOf("Show by kind");
        if (at >= 0 && listed[at + 1] == "My Sounds")
            ++at; // the player's own sounds, when there are any, come before the factory's rooms (D180)
        expect(at >= 0 && listed[at + 1] == "Atelier" && listed[at + 2] == "Workshop",
               "read_screen's rooms: " + listed.joinIntoString(", ") + " in " + screen.fromFirstOccurrenceOf("SOUND LIST", true, false).substring(0, 300));
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            (void) tool("load_preset", arguments);
        }
        model.openHomeFor(0);
        if (lidWasOpen)
            (void) panel.clickForMcp("lid");
        panel.frameNow();
    }

    /** WP15 bundle 5 (D443): what the panel holds, read and worked by name. An off slot's knobs say "idle: slot off" in
        read_screen; a card's `.grow.dot` (the modulation dot under its arrows) is read and pictured; a macro's Rename… by `macro.1.menu`, its field filled
        through the click tool's choice; a Free macro turned by the click tool, idle "not assigned"; a row label lit by the
        hover tool. */
    MCP_TEST_APART void seeingByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        namespace sv3 = coolsynth::synth::v3;
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(27, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf("  " + start + ": ", false, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto clickNamed = [&](const juce::String& nameText, const juce::String& choice = {})
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            if (choice.isNotEmpty())
                arguments->setProperty("choice", choice);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            return answer;
        };
        const auto isPicture = [&](const juce::String& area)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("area", area);
            arguments->setProperty("zoom", 2);
            const auto answer = tool("screenshot", arguments);
            const bool image = answer["result"]["content"][0]["type"].toString() == "image";
            expect(image, "a picture of " + area + ": " + answer["result"]["content"][0]["text"].toString());
            return image;
        };
        beginTest("MCP: an off slot's idle knobs, a folded card's dot, a macro renamed by name, a Free macro turned (WP15 bundle 5)");
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"));
        }
        if (! synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        (void) clickNamed("tab.layerA");

        // E11: G1 off, its knobs idle in read_screen; on again
        (void) clickNamed("card.A.G1.lamp");
        auto screen = readScreen();
        expect(lineOf(screen, "card.A.G1.knob.1").contains("idle: slot off"), lineOf(screen, "card.A.G1.knob.1"));
        expect(lineOf(screen, "card.A.G1").contains(", off)"), lineOf(screen, "card.A.G1"));
        (void) clickNamed("card.A.G1.lamp");
        expect(! lineOf(readScreen(), "card.A.G1.knob.1").contains("idle:"), "on again");

        // E15: a hidden setting of G1 modulated: the side column's dot read and pictured (WP29: G2 and G3 filled, so G1 is a card
        // of four knobs with the rest hidden; alone in its lane it would show them all)
        for (int i = 1; i < 3; ++i)
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(synth.getInterfaceModel().slotsOf(0, 0)[static_cast<std::size_t>(i)].typeId)))
                synth.getInterfaceModel().setSlotType(0, 0, i, type->choices.indexOf("VA"));
        panel.frameNow();
        // 0.32.0 (D647): the row may have folded G1 to make room (a folded card's dot is the on/off button's); its Open
        // brings it to its four knobs, the rest hidden
        if (lineOf(readScreen(), "card.A.G1").contains("(folded"))
            (void) clickNamed("card.A.G1.open");
        auto& routings = synth.getModRoutings();
        juce::String hidden;
        for (const auto& s : panel.board().rack().viewOf(0, 0).settings.rest)
            if (hidden.isEmpty() && s.id.isNotEmpty() && ! s.chooser
                && routings.reach(0, static_cast<int>(sv3::ModSource::lfo1), s.id) == coolsynth::ui::ModRoutings::Reach::yes)
                hidden = s.id;
        expect(hidden.isNotEmpty() && routings.add(0, static_cast<int>(sv3::ModSource::lfo1), hidden, 0.25f) >= 0, "a hidden setting modulated");
        panel.frameNow();
        screen = readScreen();
        // WP39: the bigger arrow (card.A.G1.grow; 0.11.0 the side tab .arrow, before it "N more") and its dot card.A.G1.grow.dot
        expect(lineOf(screen, "card.A.G1.grow.dot").startsWith("dot, in the ring colour of ") && lineOf(screen, "card.A.G1.grow.dot").contains("LFO 1"),
               lineOf(screen, "card.A.G1.grow.dot"));
        expect(lineOf(screen, "card.A.G1.grow").contains("modulated: "), lineOf(screen, "card.A.G1.grow"));
        (void) isPicture("card.A.G1.grow.dot");
        for (const auto& r : routings.movers(hidden))
            if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                routings.remove(r);
        panel.frameNow();

        // E15: a row label lit by the hover tool
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "rack.A.sources");
            const auto hovered = firstText(tool("hover", arguments));
            expect(hovered.startsWith("Hovered rack.A.sources"), hovered.substring(0, 160));
            expect(lineOf(readScreen(), "rack.A.sources").contains("lit"), lineOf(readScreen(), "rack.A.sources"));
            auto* off = new juce::DynamicObject();
            off->setProperty("name", "nothing");
            (void) tool("hover", off);
        }

        // E16: Rename… by name, its field filled by the click tool's choice
        const juce::String rename(juce::CharPointer_UTF8("macro.1.menu.Rename\xe2\x80\xa6"));
        (void) clickNamed("macro.1.menu");
        expect(readScreen().contains("  " + rename + ": "), "Rename in read_screen");
        (void) clickNamed(rename);
        screen = readScreen();
        expect(lineOf(screen, "rename").startsWith("small box, Rename macro"), lineOf(screen, "rename"));
        (void) clickNamed("rename.field", "Grit");
        (void) isPicture("rename");
        (void) clickNamed("rename.Rename");
        expectEquals(synth.macroNames()[0], juce::String("Grit"), "renamed by name");
        expect(lineOf(readScreen(), "macro.1").contains("Grit"), lineOf(readScreen(), "macro.1"));
        expect(synth.undo(), "one step back");
        panel.frameNow();

        // E16: a Free macro turned by the click tool, its line idle; a free 5 to 8 shows its default (WP31), so Volume is
        // pinned on knob 7 and knob 8 steps back to Free
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 6);
        panel.frameNow();
        for (int m = 8; m >= 1; --m)
            if (synth.knobIsFree(m - 1) && synth.knobTarget(m - 1) == nullptr)
            {
                const auto nameText = "macro." + juce::String(m);
                expect(lineOf(readScreen(), nameText).contains("idle: not assigned"), lineOf(readScreen(), nameText));
                auto* arguments = new juce::DynamicObject();
                arguments->setProperty("name", nameText);
                arguments->setProperty("value", 0.6);
                const auto answer = firstText(tool("click", arguments));
                expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
                break;
            }
    }

    /** WP11 bundle 2 (D443): a card's slot menu by `card.A.P2.menu`, its rows by their words and pictured, Change type
        and Swap with opening their rows beside it by name, a row of theirs clicked; the modulator row's `modrow.menu`. */
    MCP_TEST_APART void slotMenuByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        namespace clip = coolsynth::ui::clip;
        auto& menu = panel.board().menu();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(25, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto clickNamed = [&](const juce::String& nameText)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            return answer;
        };
        const auto isPicture = [&](const juce::String& area)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("area", area);
            arguments->setProperty("zoom", 1);
            const auto answer = tool("screenshot", arguments);
            const bool image = answer["result"]["content"][0]["type"].toString() == "image";
            expect(image, "a picture of " + area + ": " + answer["result"]["content"][0]["text"].toString());
            return image;
        };
        const auto typeOf = [&](const juce::String& id)
        {
            auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id));
            return t != nullptr ? t->getCurrentChoiceName() : juce::String();
        };
        beginTest("MCP: the slot menu by name, Change type and Swap with beside it, a type and a swap clicked, the modulator row's menu");
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"));
        }
        if (! synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        (void) clickNamed("tab.layerA");
        clip::setText({});
        (void) clickNamed("card.A.P1.menu");
        expect(menu.showing() && menu.spec().mapName == "card.A.P1.menu", "the slot menu open");
        auto screen = readScreen();
        for (const auto& row : { "Cut", "Copy", "Paste", "Duplicate", "Delete", "Copy with modulation", "Change type", "Swap with", "Reset" })
        {
            expect(screen.contains("  card.A.P1.menu." + juce::String(row) + ": "), "read_screen lacks card.A.P1.menu." + juce::String(row));
            (void) isPicture("card.A.P1.menu." + juce::String(row));
        }
        // Change type's rows beside it, named under it; one clicked: the type, one undo step
        (void) clickNamed("card.A.P1.menu.Change type");
        screen = readScreen();
        expect(screen.contains("  card.A.P1.menu.Change type.SVF: "), "the types by name beside it");
        (void) isPicture("card.A.P1.menu.Change type.SVF");
        (void) clickNamed("card.A.P1.menu.Change type.SVF");
        expectEquals(typeOf("pA.p1.type"), juce::String("SVF"));
        expect(! menu.showing(), "picked: closed");
        // Swap with B.P1 by name
        const auto before = typeOf("pB.p1.type");
        (void) clickNamed("card.A.P1.menu");
        (void) clickNamed("card.A.P1.menu.Swap with");
        juce::String partner;
        // 0.11.0 (WP34 bundle 3): the rows name the slots ("B · Ladder", "B · Filter 1 (empty)"); B's first is B.P1
        for (const auto& r : menu.subRows())
            if (r.text.startsWith("B" + dot) && partner.isEmpty())
                partner = r.text;
        expect(partner.isNotEmpty(), "B.P1 among the slots to swap with");
        (void) clickNamed("card.A.P1.menu.Swap with." + partner);
        expectEquals(typeOf("pB.p1.type"), juce::String("SVF"), "swapped");
        expectEquals(typeOf("pA.p1.type"), before);
        expect(synth.undo() && synth.undo(), "the swap and the type: a step each");
        panel.frameNow();
        // WP11 bundle 3: a knob locked from its menu by name; read_screen and get_sound say so; Unlock by name
        (void) clickNamed("card.A.P1.knob.1.menu");
        (void) clickNamed("card.A.P1.knob.1.menu.Lock through sound changes");
        screen = readScreen();
        expect(screen.contains("LOCKED through sound changes: ") && screen.contains("(pA.p1.p1)"), "read_screen lists the lock");
        expect(screen.contains("locked (a padlock on its cap)"), "the knob's own line says it");
        expect(firstText(tool("get_sound", new juce::DynamicObject())).fromFirstOccurrenceOf("\"locked\"", false, false).upToFirstOccurrenceOf("]", false, false).contains("pA.p1.p1"), "get_sound lists it");
        (void) clickNamed("card.A.P1.knob.1.menu");
        (void) clickNamed("card.A.P1.knob.1.menu.Unlock");
        expect(! synth.isLocked("pA.p1.p1"), "unlocked by name");
        // the modulator row's menu (WP29: an envelope's chip shown by + Add modulator). 0.11.0 (WP34): Env 1 and Env 2 are
        // the Amp EG and EG cards, not in + Add modulator; Env 3 is the envelope chosen here (its chip clicked if shown)
        if (readScreen().contains("  source.env3: "))
            (void) clickNamed("source.env3");
        else
            (void) panel.clickForMcp("source.add", std::nullopt, "Env 3");
        panel.frameNow();
        expectEquals(synth.getViewState().selectedModulator, juce::String("env3"), "Env 3 the chosen modulator");
        (void) clickNamed("modrow.menu");
        expect(menu.showing() && menu.spec().mapName == "modrow.menu");
        screen = readScreen();
        for (const auto& row : { "Cut", "Copy", "Paste", "Duplicate", "Delete", "Reset" })
            expect(screen.contains("  modrow.menu." + juce::String(row) + ": "), "read_screen lacks modrow.menu." + juce::String(row));
        (void) clickNamed("modrow.menu.Copy");
        expectEquals(clip::familyOf(clip::text()), juce::String("envelope"), "Copy by name");
        (void) clickNamed("escape");
    }

    /** D443, WP09; WP36: a modulated knob through the MCP. Its rest dot `<knob>.mod` read, pictured and clicked (it opens
        the knob's box); the pointer on it shows its reach; the knob's own line says each modulation and its rest dot. */
    MCP_TEST_APART void modulationByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        namespace sv3 = coolsynth::synth::v3;
        auto& board = panel.board();
        auto& routings = synth.getModRoutings();
        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(24, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf("  " + start + ": ", false, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto isPicture = [&](const juce::String& area)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("area", area);
            arguments->setProperty("zoom", 1);
            const auto answer = tool("screenshot", arguments);
            const bool image = answer["result"]["content"][0]["type"].toString() == "image";
            expect(image, "a picture of " + area + ": " + answer["result"]["content"][0]["text"].toString());
            return image;
        };
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"));
        }
        if (! synth.getViewState().lidOpen)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        // 0.12.0 (WP38): the VA's Detune (p4) is G1's eighth knob now (was the third; the third is Fine)
        const juce::String id = "pA.g1.p4", knob = "card.A.G1.knob.8";
        for (const auto& r : routings.movers(id))
            routings.remove(r);
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo1), id, 0.4f) >= 0);
        expect(routings.add(0, static_cast<int>(sv3::ModSource::env1), id, 0.3f) >= 0);
        expect(routings.add(0, static_cast<int>(sv3::ModSource::key), id, 0.2f) >= 0);
        panel.frameNow();
        const auto screen = readScreen();
        // WP36 (D535): one ring; the knob's line says each modulation and its rest dot (three sources: ink), no ring
        // numbers and no count
        expect(lineOf(screen, knob).contains("LFO 1") && lineOf(screen, knob).contains("(both ways)") && lineOf(screen, knob).contains("rest dot (3 sources, ink)")
                   && ! lineOf(screen, knob).contains("count +"),
               lineOf(screen, knob));
        // its rest dot, .mod, names all three; .ring.1, .ring.2 and .count are gone
        expect(lineOf(screen, knob + ".mod").startsWith("rest dot, modulated by Voice LFO 1") && lineOf(screen, knob + ".mod").contains("Env 1")
                   && lineOf(screen, knob + ".mod").contains("Key"),
               lineOf(screen, knob + ".mod"));
        for (const auto& gone : { knob + ".ring.1", knob + ".ring.2", knob + ".count" })
            expect(! screen.contains("  " + gone + ": "), gone + " gone (WP36)");
        (void) isPicture(knob + ".mod");
        // the pointer on it shows the reach of its modulations together
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", knob);
            const auto answer = firstText(tool("hover", arguments));
            expect(answer.contains("Its reach shown: "), answer.upToFirstOccurrenceOf("\n", false, false));
            auto* off = new juce::DynamicObject();
            off->setProperty("name", "nothing");
            (void) tool("hover", off);
        }
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", knob + ".mod");
            const auto answer = firstText(tool("click", arguments));
            expect(answer.startsWith("Clicked " + knob + ".mod"), answer);
        }
        panel.frameNow();
        expect(board.rack().box().isOpen() && board.rack().box().place().setting.id == id, "the rest dot opens the knob's box");
        (void) panel.clickForMcp("box.close");
        for (const auto& r : routings.movers(id))
            routings.remove(r);
        panel.frameNow();
    }

    /** D443, WP10 chunks 8 to 10: the browser and Save sound through the MCP. Each browser.* and saveSound.* name read,
        clicked and pictured, what a click changed undone; the picture of `browser` (and of `saveSound`) is the dialog's,
        not the panel's behind it; Save sound to its end with a name and a kind. The saved sounds, the Bin and the ratings
        are the test's own. "Show folder" is read and pictured, never clicked: it opens a window. */
    MCP_TEST_APART void browserByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        using coolsynth::presets::MySounds;
        using coolsynth::presets::Ratings;
        using Tab = coolsynth::panel::Browser::Tab;
        using Mode = coolsynth::panel::SmallBox::Mode;
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        auto& save = board.saveSound();
        auto& model = synth.getInterfaceModel();
        auto& menu = board.menu();
        auto& box = board.smallBox();
        const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));

        const auto tool =[&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(22, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto clickAnswer = [&](const juce::String& nameText, const juce::String& choice)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            if (choice.isNotEmpty())
                arguments->setProperty("choice", choice);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            return answer;
        };
        const auto clickNamed = [&](const juce::String& nameText, const juce::String& choice = {})
        {
            const auto answer = clickAnswer(nameText, choice);
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            return answer;
        };
        const auto shot = [&](const juce::String& area)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("area", area);
            arguments->setProperty("zoom", 1);
            return tool("screenshot", arguments);
        };
        const auto isPicture = [&](const juce::String& area)
        {
            const auto answer = shot(area);
            const bool image = answer["result"]["content"][0]["type"].toString() == "image";
            expect(image, "a picture of " + area + ": " + answer["result"]["content"][0]["text"].toString());
            return image;
        };
        const auto pictureData = [&](const juce::String& area) { return shot(area)["result"]["content"][0]["data"].toString(); };
        const auto decoded = [](const juce::String& base64)
        {
            juce::MemoryOutputStream png;
            if (! juce::Base64::convertFromBase64(png, base64))
                return juce::Image();
            return juce::ImageFileFormat::loadFrom(png.getData(), png.getDataSize());
        };
        // a part in view: it and every parent up to the board shown (a picture needs it)
        const auto inView = [&board](juce::Component* c)
        {
            for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return c != nullptr;
        };
        const auto areaOf = [&board](juce::Component* c)
        {
            const auto a = board.getLocalArea(c->getParentComponent(), c->getBounds()).getIntersection(board.getLocalBounds());
            return juce::String(a.getX()) + "," + juce::String(a.getY()) + "," + juce::String(a.getWidth()) + "," + juce::String(a.getHeight());
        };
        // a dialog's picture is its own, not the panel's behind it: its pixels are the dialog's own drawing, and the same
        // area pictured with it closed differs
        const auto dialogPictured = [&](const juce::String& nameText, juce::Component& plate, const std::function<void()>& close)
        {
            auto* named = map.find(nameText);
            expect(named != nullptr, nameText + " named");
            if (named == nullptr)
                return;
            const auto area = areaOf(named);
            const auto open = pictureData(nameText);
            expectEquals(open, pictureData(area), nameText + ": the same picture by its numbers, " + area);
            const auto image = decoded(open), own = plate.createComponentSnapshot(plate.getLocalBounds(), true, 1.0f);
            expect(image.isValid() && own.isValid(), nameText + ": pictures");
            if (image.isValid() && own.isValid())
            {
                const int w = juce::jmin(image.getWidth(), own.getWidth()), h = juce::jmin(image.getHeight(), own.getHeight()) - 12;
                int alike = 0, tried = 0;
                for (const auto at : { juce::Point<int>(w / 2, 20), juce::Point<int>(w / 2, h / 2), juce::Point<int>(w / 4, h / 3), juce::Point<int>(3 * w / 4, 2 * h / 3),
                                       juce::Point<int>(w / 3, h - 20) })
                {
                    const auto a = image.getPixelAt(at.x, at.y), b = own.getPixelAt(at.x, at.y);
                    ++tried;
                    if (std::abs(a.getRed() - b.getRed()) <= 3 && std::abs(a.getGreen() - b.getGreen()) <= 3 && std::abs(a.getBlue() - b.getBlue()) <= 3)
                        ++alike;
                }
                expectEquals(alike, tried, nameText + ": its picture's pixels are the dialog's own");
            }
            close();
            expect(map.find(nameText) == nullptr, nameText + ": closed, its name gone");
            const auto behind = pictureData(area);
            expect(behind.isNotEmpty() && behind != open, nameText + ": the same area with it closed is the panel, another picture");
            if (const auto under = decoded(behind); under.isValid() && image.isValid())
                logMessage(nameText + ": the middle pixel " + image.getPixelAt(image.getWidth() / 2, image.getHeight() / 2).toDisplayString(false)
                           + " open, " + under.getPixelAt(under.getWidth() / 2, under.getHeight() / 2).toDisplayString(false) + " closed");
        };

        const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory);
        const auto folder = temp.getChildFile("CoolSynth MCP browser test"), bin = temp.getChildFile("CoolSynth MCP browser Bin");
        (void) folder.deleteRecursively();
        (void) bin.deleteRecursively();
        (void) bin.createDirectory();
        MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        MySounds::setBinForTesting([bin](const juce::File& f) { return f.moveFileTo(bin.getChildFile(f.getFileName())); });
        Ratings::setFileForTesting(folder.getChildFile("ratings.json"));
        const auto loadSupersaw = [&]
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"));
            panel.frameNow();
        };
        loadSupersaw();
        if (synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        model.setLoadLayer(0);
        panel.frameNow();

        // the sound's name opens the sound list's popup, its Browse… the browser (0.25.0, D604; D427 before: the name
        // opened the browser); the browser's picture is its own
        const auto openBrowserByName = [&]
        {
            (void) clickNamed("sound.name");
            expect(board.soundListOpen(), "the name's click opens the sound list's popup");
            (void) clickNamed("list.browse");
            expect(! board.soundListOpen(), "Browse… closes the popup");
        };
        expect(lineOf(readScreen(), "  sound.name: ").contains("a click opens or closes the sound list's popup"), lineOf(readScreen(), "  sound.name: "));
        expect(lineOf(readScreen(), "  list.browse: ").contains("the full browser"), lineOf(readScreen(), "  list.browse: "));
        openBrowserByName();
        expect(browser.showing(), "open");
        dialogPictured("browser", browser.plateSection(), [&] { (void) clickNamed("browser.close"); });
        expect(! browser.showing(), "Close closed it");
        expect(! readScreen().contains("BROWSER ("), "and read_screen no longer has it");
        openBrowserByName();

        // every name read, and each part in view pictured (the table's rows past the second only read)
        auto screen = readScreen();
        expect(lineOf(screen, "BROWSER (").contains("browser, tab Sounds, Room: All rooms, Kind: All kinds, Made with: Anything"), lineOf(screen, "BROWSER ("));
        for (const char* nameText : { "browser", "browser.close", "browser.tab.sounds", "browser.tab.mine", "browser.tab.samples", "browser.search", "browser.intoWhole",
                                  "browser.intoA", "browser.intoB", "browser.locks", "browser.room.All rooms", "browser.kind.All kinds", "browser.madeWith.Anything", "browser.row.1",
                                  "browser.row.1.play", "browser.row.1.star.1", "browser.row.1.star.5", "browser.row.1.menu", "browser.foot.stop",
                                  "browser.foot.star.1", "browser.foot.star.5", "browser.clear", "browser.hint" })
            expect(screen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);
        expect(screen.contains("  browser.undo: ") == synth.hasEditRecall(), "Undo named exactly while an edit is kept");
        expect(! screen.contains("  browser.showFolder: "), "Show folder only on an empty My sounds");
        juce::StringArray names, beyond, scrolledOut;
        for (const auto& e : map.all())
            if (e.name == "browser" || e.name.startsWith("browser."))
            {
                expect(screen.contains("  " + e.name + ": "), "read_screen lacks " + e.name);
                const auto rest = e.name.fromFirstOccurrenceOf("browser.row.", false, false);
                if (inView(e.component) && (! e.name.startsWith("browser.row.") || rest.getIntValue() <= 2))
                {
                    // 0.25.0 (D604): the window with the Editor hidden is 474 high; every part in view lies inside it (the
                    // filter columns scroll inside their lists, never past the window's foot), and is pictured
                    const auto at = board.getLocalArea(e.component->getParentComponent(), e.component->getBounds());
                    if (! board.getLocalBounds().contains(at))
                        beyond.add(e.name + " " + at.toString());
                    names.add(e.name);
                }
                else if (e.name.startsWith("browser.room.") || e.name.startsWith("browser.kind.") || e.name.startsWith("browser.madeWith."))
                {
                    // a filter row scrolled out of its column's view says so (read, not pictured)
                    expect(lineOf(screen, "  " + e.name + ": ").contains("(scrolled out of view)"), lineOf(screen, "  " + e.name + ": "));
                    scrolledOut.add(e.name.fromFirstOccurrenceOf("browser.", false, false));
                }
            }
        expect(beyond.isEmpty(), "browser parts past the window's foot (" + juce::String(board.getHeight()) + " high): " + beyond.joinIntoString(", "));
        for (const auto& n : names)
            (void) isPicture(n);
        logMessage(juce::String(names.size()) + " browser parts pictured in a board " + juce::String(board.getHeight()) + " high; filter rows scrolled out, read only: "
                   + (scrolledOut.isEmpty() ? juce::String("none") : scrolledOut.joinIntoString(", ")));

        // the tabs: My sounds (no Room column; empty: Show folder read and pictured, never clicked); Samples is chunk 11's
        (void) clickNamed("browser.tab.mine");
        screen = readScreen();
        expect(lineOf(screen, "  browser.tab.mine: ").contains("(shown)"), lineOf(screen, "  browser.tab.mine: "));
        expect(! screen.contains("  browser.room.All rooms: "), "no Room column on My sounds");
        expect(lineOf(screen, "  browser.showFolder: ").contains("button, Show folder"), lineOf(screen, "  browser.showFolder: "));
        expect(screen.contains("No saved sounds yet (Show folder)"));
        (void) isPicture("browser.showFolder");
        (void) isPicture("browser");
        (void) clickNamed("browser.tab.sounds");
        expect(browser.tab() == Tab::sounds && readScreen().contains("  browser.room.All rooms: "), "Sounds again, its Room column back");
        (void) clickNamed("browser.tab.samples");
        expect(browser.tab() == Tab::samples && lineOf(readScreen(), "  browser.tab.samples: ").contains("(shown)"), "Samples shown (chunk 11)");
        (void) clickNamed("browser.tab.sounds");
        expect(browser.tab() == Tab::sounds, "Sounds again");

        // the search typed, and emptied again
        (void) clickNamed("browser.search", "pad");
        expect(lineOf(readScreen(), "  browser.search: ").contains("\"pad\""), lineOf(readScreen(), "  browser.search: "));
        for (const auto& n : browser.namesShown())
            expect(n.containsIgnoreCase("pad"), n);
        browser.typeSearch({});
        expect(lineOf(readScreen(), "  browser.search: ").contains("empty"));

        // Load into: Whole lit at the opening, then B, then A, then Whole again (WP14)
        expect(model.loadTarget() < 0 && lineOf(screen, "  browser.intoWhole: ").endsWith(": lit"), lineOf(screen, "  browser.intoWhole: "));
        (void) clickNamed("browser.intoB");
        screen = readScreen();
        expect(model.loadTarget() == 1 && lineOf(screen, "  browser.intoB: ").endsWith(": lit"), lineOf(screen, "  browser.intoB: "));
        expect(lineOf(screen, "  browser.clear: ").contains("Clear layer B"), lineOf(screen, "  browser.clear: "));
        expect(lineOf(screen, "BROWSER (").contains("Load into: B"), lineOf(screen, "BROWSER ("));
        (void) clickNamed("browser.intoA");
        expect(model.loadTarget() == 0 && lineOf(readScreen(), "  browser.intoA: ").endsWith(": lit"));
        (void) clickNamed("browser.intoWhole");
        expect(model.loadTarget() < 0 && lineOf(readScreen(), "  browser.intoWhole: ").endsWith(": lit"));

        // a filter row of each column, and its "All" row back
        const auto room = coolsynth::presets::getFactoryPreset(synth.playingFactoryProgram()).category;
        for (const auto& [chosen, all] : { std::pair<juce::String, juce::String> { "browser.room." + room, "browser.room.All rooms" },
                                           std::pair<juce::String, juce::String> { "browser.kind.Bass", "browser.kind.All kinds" },
                                           std::pair<juce::String, juce::String> { "browser.madeWith.VA", "browser.madeWith.Anything" } })
        {
            (void) clickNamed(chosen);
            expect(lineOf(readScreen(), "  " + chosen + ": ").contains("(chosen)"), lineOf(readScreen(), "  " + chosen + ": "));
            expect(browser.listSize() < coolsynth::presets::getFactoryPresetCount(), chosen + " leaves fewer");
            (void) isPicture(chosen);
            (void) clickNamed(all);
            expect(lineOf(readScreen(), "  " + all + ": ").contains("(chosen)"), all);
            expectEquals(browser.listSize(), coolsynth::presets::getFactorySoundCount(), all + ": every sound");
        }

        // a row of one layer besides the loaded sound: clicked, its play button, its stars, its menu
        int slot = -1;
        {
            const auto shown = browser.namesShown();
            for (int i = 0; i < juce::jmin(shown.size(), browser.rowsInView()) && slot < 0; ++i)
                for (int p = 0; p < coolsynth::presets::getFactoryPresetCount(); ++p)
                    if (coolsynth::presets::getFactoryPreset(p).name == shown[i] && ! SynthAudioProcessor::isCombination(p) && shown[i] != "Supersaw")
                        slot = i;
        }
        expect(slot >= 0, "a row of one layer in view");
        if (slot < 0)
            slot = 0;
        const auto other = browser.namesShown()[slot];
        const auto row = "browser.row." + juce::String(slot + 1);
        expect(lineOf(readScreen(), "  " + row + ": ").contains("row, " + other), lineOf(readScreen(), "  " + row + ": "));
        (void) clickNamed(row);
        expect(lineOf(readScreen(), "  " + row + ": ").contains("[loaded in A] (the cursor)"), "a click loads it: " + lineOf(readScreen(), "  " + row + ": "));
        expectEquals(synth.layerSound(0).name, other);
        expect(synth.undo(), "one undo");
        panel.frameNow();
        expectEquals(synth.layerSound(0).name, juce::String("Supersaw"), "undone");

        (void) clickNamed(row + ".play");
        screen = readScreen();
        expect(lineOf(screen, "  " + row + ": ").contains("(auditioning"), lineOf(screen, "  " + row + ": "));
        expect(lineOf(screen, "  " + row + ".play: ").contains("stop (lit)"), lineOf(screen, "  " + row + ".play: "));
        expect(lineOf(screen, "BROWSER (").isNotEmpty() && screen.contains("phrase playing: " + other), "the phrase said");
        expect(lineOf(screen, "  browser.layerA: ").contains("display, A  Supersaw"), "the head stays on the sound loaded: " + lineOf(screen, "  browser.layerA: "));
        (void) isPicture(row + ".play");
        browser.pointTo(nullptr); // the pointer leaves the row: the audition goes on (WP14)
        expect(browser.previewSound() >= 0, "the audition goes on");
        (void) clickNamed(row + ".play");
        panel.frameNow();
        expect(! synth.phrasePlaying(), "a click on the lit button stops it");
        expect(browser.previewSound() < 0 && ! synth.previewKeeps(), "and ends the audition");
        expectEquals(synth.layerSound(0).name, juce::String("Supersaw"), "the sound in work back");

        (void) clickNamed(row + ".star.3");
        expect(lineOf(readScreen(), "  " + row + ".star.3: ").contains("star 3, lit (Rating: 3 stars)"), lineOf(readScreen(), "  " + row + ".star.3: "));
        (void) isPicture(row + ".star.3");
        (void) clickNamed(row + ".star.3");
        expect(lineOf(readScreen(), "  " + row + ".star.3: ").contains("star 3, unlit (Rating: none)"), "clicked again: cleared");

        expect(lineOf(readScreen(), "  " + row + ".menu: ").contains("row menu of \"" + other + "\", closed"), lineOf(readScreen(), "  " + row + ".menu: "));
        (void) clickNamed(row + ".menu");
        expect(menu.showing(), "the row menu open");
        screen = readScreen();
        expect(lineOf(screen, "  " + row + ".menu: ").contains("menu, open, \"" + other + "\""), lineOf(screen, "  " + row + ".menu: "));
        (void) isPicture(row + ".menu");
        for (const auto& item : { juce::String("Load into layer A"), juce::String("Load into layer B"), "Rename" + dots, "Delete" + dots, juce::String("Show in folder") })
        {
            const auto line = lineOf(screen, "  " + row + ".menu." + item + ": ");
            expect(line.contains("menu row, " + item), line);
            expect(line.contains("dim") == (item.startsWith("Rename") || item.startsWith("Delete") || item.startsWith("Show")), "a factory sound: " + line);
            (void) isPicture(row + ".menu." + item);
        }
        expect(! screen.contains("  " + row + ".menu.Back: "), "no Back in the browser (D415)");
        (void) clickNamed(row + ".menu.Load into layer B");
        expect(! menu.showing() && synth.layerSound(1).name == other, "Load into layer B: " + synth.layerSound(1).name);
        expect(synth.undo(), "one undo");
        panel.frameNow();

        // the foot: its play button and its stars rate the loaded sound
        (void) clickNamed("browser.foot.stop");
        expect(lineOf(readScreen(), "  browser.foot.stop: ").contains("stop (lit): Preview: Supersaw"), lineOf(readScreen(), "  browser.foot.stop: "));
        (void) isPicture("browser.foot.stop");
        (void) clickNamed("browser.foot.stop");
        expect(! synth.phrasePlaying(), "stopped");
        (void) clickNamed("browser.foot.star.2");
        expect(lineOf(readScreen(), "  browser.foot.star.2: ").contains("star 2, lit (Rating: 2 stars)"), lineOf(readScreen(), "  browser.foot.star.2: "));
        (void) isPicture("browser.foot.star.2");
        (void) clickNamed("browser.foot.star.2");
        expect(lineOf(readScreen(), "  browser.foot.star.2: ").contains("(Rating: none)"), "cleared");

        // the hint line follows the pointer and is only read; a standing notice is over it for its seconds (WP14 F8)
        panel.board().setNotice({}, 0);
        panel.frameNow();
        browser.pointTo(map.find(row));
        expect(lineOf(readScreen(), "  browser.hint: ").contains("click: load"), lineOf(readScreen(), "  browser.hint: "));
        (void) isPicture("browser.hint");
        expect(clickAnswer("browser.hint", {}).startsWith("Not clicked: browser.hint can only be read"), "the hint line is read");
        expect(clickAnswer("browser", {}).startsWith("Not clicked"), "the dialog itself is read and pictured");
        browser.pointTo(nullptr);

        // Clear, on Whole with B playing, empties layer B (WP14), taken back by loading the sound again; Undo after an
        // edit and a load, taking the edit back
        expect(lineOf(readScreen(), "  browser.clear: ").contains("Clear layer B"), lineOf(readScreen(), "  browser.clear: "));
        (void) clickNamed("browser.clear");
        expect(synth.layerSound(1).name.isEmpty() && synth.layerSound(0).name == "Supersaw", "layer B cleared, A kept");
        loadSupersaw();
        auto* arguments = new juce::DynamicObject();
        arguments->setProperty("name", "macro.1");
        arguments->setProperty("value", 0.8);
        (void) tool("click", arguments);
        panel.frameNow();
        expect(synth.isPatchDirty(), "edited");
        (void) clickNamed(row);
        screen = readScreen();
        expect(lineOf(screen, "  browser.undo: ").contains("Undo: back to Supersaw (edited)"), lineOf(screen, "  browser.undo: "));
        (void) isPicture("browser.undo");
        (void) clickNamed("browser.undo");
        expect(synth.getPatchName() == "Supersaw" && synth.isPatchDirty(), "the edit back");
        expect(! readScreen().contains("  browser.undo: "), "nothing kept: Undo gone");

        // My sounds with two saved sounds: the row menu's Rename under its row, the Replace step, Delete in the middle
        model.clearLayer(1);
        expect(synth.saveMySound("Mcp Browse One", false) == SynthAudioProcessor::SaveResult::saved);
        expect(synth.saveMySound("Mcp Browse Two", false) == SynthAudioProcessor::SaveResult::saved);
        (void) clickNamed("browser.close");
        openBrowserByName(); // the folder read again as it opens
        (void) clickNamed("browser.tab.mine");
        expectEquals(browser.namesShown().joinIntoString("|"), juce::String("Mcp Browse One|Mcp Browse Two"));
        const juce::String opener = "browser.row.1.menu";
        (void) clickNamed(opener);
        screen = readScreen();
        for (const auto& item : { juce::String("Load into layer A"), juce::String("Load into layer B"), "Rename" + dots, "Delete" + dots, juce::String("Show in folder") })
            expect(! lineOf(screen, "  " + opener + "." + item + ": ").contains("dim"), "a saved sound of one layer, every row applies: " + item);
        (void) isPicture(opener + ".Show in folder"); // read and pictured, never clicked: it opens a window
        (void) clickNamed(opener + ".Rename" + dots);
        expect(box.showing() && box.mode() == Mode::rename, "the Rename box");
        for (const char* nameText : { "rename", "rename.field", "rename.Rename", "rename.Cancel" })
            (void) isPicture(nameText);
        (void) clickNamed("rename.field", "Mcp Browse Two");
        expect(lineOf(readScreen(), "  rename.Name already in use: ").contains("words, shown"), lineOf(readScreen(), "  rename.Name already in use: "));
        (void) clickNamed("rename.Rename");
        expect(box.mode() == Mode::replace, "the Replace step");
        (void) clickNamed("replace.Cancel");
        expect(! box.showing() && MySounds::fileFor("Mcp Browse One").existsAsFile(), "nothing renamed");
        (void) clickNamed(opener);
        (void) clickNamed(opener + ".Delete" + dots);
        expect(box.showing() && box.mode() == Mode::remove, "the Delete box");
        (void) isPicture("delete");
        (void) clickNamed("delete.Cancel");
        expect(MySounds::fileFor("Mcp Browse One").existsAsFile(), "nothing deleted");
        (void) clickNamed("browser.tab.sounds");
        expect(firstText(tool("click", [] { auto* a = new juce::DynamicObject(); a->setProperty("name", "escape"); return a; }())).startsWith("Clicked escape (the card closed)"),
               "escape closes the browser");
        panel.frameNow();
        expect(! browser.showing());

        // Save sound from Preferences: each name read, clicked and pictured; saved with a name and a kind; the Replace
        // step; Close and escape save nothing
        loadSupersaw();
        (void) clickNamed("prefs");
        expect(lineOf(readScreen(), "  prefs.saveSound: ").isNotEmpty(), "Preferences' Save sound named");
        (void) clickNamed("prefs.saveSound");
        expect(save.showing(), "open");
        expect(! board.prefs().showing(), "Preferences closed as Save sound opened (Prefs.cpp)");
        // Save sound opened again as the player does: Preferences, then its Save sound button
        const auto openSaveSound = [&]
        {
            if (! board.prefs().showing())
                (void) clickNamed("prefs");
            (void) clickNamed("prefs.saveSound");
        };
        screen = readScreen();
        const auto kind = synth.soundKind().isEmpty() ? juce::String("No kind") : synth.soundKind();
        // a factory sound's name proposed with a number, so the saved sound never passes for it (K7)
        expect(lineOf(screen, "SAVE SOUND (").contains("Save sound box: Sound name \"Supersaw 2\", Kind " + kind + " (Save, Cancel)"), lineOf(screen, "SAVE SOUND ("));
        for (const char* nameText : { "saveSound", "saveSound.close", "saveSound.name", "saveSound.kind", "saveSound.save", "saveSound.cancel" })
        {
            expect(screen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);
            (void) isPicture(nameText);
        }
        expect(! screen.contains("  saveSound.replace: "), "Replace only in its step");
        expect(lineOf(screen, "  saveSound.kind: ").contains("menu, " + kind + " (choices: " + coolsynth::presets::soundKinds().joinIntoString(", ") + ")"),
               lineOf(screen, "  saveSound.kind: "));
        dialogPictured("saveSound", save.plateSection(), [&] { (void) clickNamed("saveSound.cancel"); });
        expect(! save.showing(), "Cancel closed it, nothing saved");
        openSaveSound();
        (void) clickNamed("saveSound.kind");
        expect(menu.showing(), "the Kind menu");
        screen = readScreen();
        for (const auto& k : coolsynth::presets::soundKinds())
            expect(lineOf(screen, "  saveSound.kind.menu." + k + ": ").contains("menu row, " + k), "the Kind menu's row " + k);
        (void) isPicture("saveSound.kind.menu");
        (void) clickNamed("saveSound.kind.menu.Pad");
        expect(! menu.showing() && save.kindShown() == "Pad", "Pad picked");
        (void) clickNamed("saveSound.kind", "Lead");
        expect(lineOf(readScreen(), "  saveSound.kind: ").contains("menu, Lead"), lineOf(readScreen(), "  saveSound.kind: "));
        (void) clickNamed("saveSound.name", "Mcp Saved");
        expect(lineOf(readScreen(), "  saveSound.name: ").contains("\"Mcp Saved\"") && ! lineOf(readScreen(), "  saveSound.name: ").contains("in use"));
        (void) clickNamed("saveSound.save");
        expect(! save.showing() && MySounds::fileFor("Mcp Saved").existsAsFile(), "saved, closed");
        if (auto xml = juce::parseXML(MySounds::fileFor("Mcp Saved")))
            expectEquals(xml->getStringAttribute("kind"), juce::String("Lead"), "with its kind");
        expectEquals(synth.getPatchName(), juce::String("Mcp Saved"), "the saved sound plays");
        expect(! readScreen().contains("  saveSound.name: "), "its names gone");

        openSaveSound();
        expect(lineOf(readScreen(), "  saveSound.name: ").contains("(Name already in use)"), lineOf(readScreen(), "  saveSound.name: "));
        // the painted lines as text elements, by name (TODO 56)
        expect(lineOf(readScreen(), "  saveSound.warning: ").contains("text, \"Name already in use\""), lineOf(readScreen(), "  saveSound.warning: "));
        (void) clickNamed("saveSound.save");
        screen = readScreen();
        expect(save.askingToReplace() && screen.contains("  saveSound.replace: ") && ! screen.contains("  saveSound.save: "), "the Replace step, Replace in Save's place");
        expect(lineOf(screen, "  saveSound: ").contains("asking: Replace \"Mcp Saved\"? (Replace, Cancel)"), lineOf(screen, "  saveSound: "));
        expect(lineOf(screen, "  saveSound.question: ").contains("text, \"Replace \"Mcp Saved\"?\""), lineOf(screen, "  saveSound.question: "));
        (void) isPicture("saveSound.replace");
        (void) clickNamed("saveSound.cancel");
        screen = readScreen();
        expect(save.showing() && ! save.askingToReplace() && screen.contains("  saveSound.save: ") && ! screen.contains("  saveSound.replace: "), "Cancel: back to the name");
        (void) clickNamed("saveSound.save");
        (void) clickNamed("saveSound.replace");
        expect(! save.showing() && bin.getChildFile(MySounds::fileFor("Mcp Saved").getFileName()).existsAsFile() && MySounds::fileFor("Mcp Saved").existsAsFile(),
               "Replace: the old one in the Bin, the new one saved");

        openSaveSound();
        (void) clickNamed("saveSound.name", "Mcp Not Saved");
        (void) clickNamed("saveSound.close");
        expect(! save.showing() && ! MySounds::fileFor("Mcp Not Saved").existsAsFile(), "the box's close saves nothing");
        openSaveSound();
        (void) clickNamed("saveSound.name", "Mcp Not Saved");
        const auto escape = [&] { auto* a = new juce::DynamicObject(); a->setProperty("name", "escape"); return firstText(tool("click", a)); };
        expect(escape().startsWith("Clicked escape (the menu or box closed)") && ! save.showing(), "escape cancels it");
        expect(! MySounds::fileFor("Mcp Not Saved").existsAsFile(), "nothing saved");
        expect(! board.prefs().showing(), "Preferences was closed by its Save sound button");
        panel.frameNow();

        loadSupersaw();
        Ratings::setFileForTesting({});
        MySounds::setBinForTesting({});
        MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
        (void) bin.deleteRecursively();
        panel.typeSearch("x"); // the list reads the real folder again
        panel.typeSearch({});
    }

    /** D443, WP10 chunk 11 (D390, D442): the Samples tab through the MCP. A Sample card's knob 1 clicked with no choice
        opens the browser on Samples as the card's; each new name read, clicked and pictured (browser.tab.samples,
        browser.for, browser.source.<name>, browser.family.<name>, a sample's row, its play button, the foot, the card's
        Undo); a choice undone; a player's file chosen and its levelling gain read back through the slot; from a card a
        sound loads into the card's layer; from the sound's name a sample goes into the layer's Sample card. The User
        folder and the ratings and recent files are the test's own; no instrument of the library is chosen. */
    MCP_TEST_APART void samplesByMcp(SynthAudioProcessor& synth, PanelEditor& panel, coolsynth::mcp::Server& server)
    {
        using Tab = coolsynth::panel::Browser::Tab;
        namespace samples = coolsynth::samples;
        auto& board = panel.board();
        auto& map = board.map();
        auto& browser = board.browser();
        auto& model = synth.getInterfaceModel();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

        const auto tool = [&](const juce::String& toolName, juce::DynamicObject* arguments)
        {
            auto* params = new juce::DynamicObject();
            params->setProperty("name", toolName);
            params->setProperty("arguments", juce::var(arguments));
            return server.handleMessage(request(23, "tools/call", juce::var(params)));
        };
        const auto readScreen = [&] { return firstText(tool("read_screen", new juce::DynamicObject())); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto clickNamed = [&](const juce::String& nameText, const juce::String& choice = {})
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", nameText);
            if (choice.isNotEmpty())
                arguments->setProperty("choice", choice);
            const auto answer = firstText(tool("click", arguments));
            panel.frameNow();
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            return answer;
        };
        const auto isPicture = [&](const juce::String& area)
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("area", area);
            arguments->setProperty("zoom", 1);
            const auto answer = tool("screenshot", arguments);
            const bool image = answer["result"]["content"][0]["type"].toString() == "image";
            expect(image, "a picture of " + area + ": " + answer["result"]["content"][0]["text"].toString());
            return image;
        };
        const auto loadSupersaw = [&]
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("name", "Supersaw");
            expect(firstText(tool("load_preset", arguments)).contains("Supersaw"));
            panel.frameNow();
        };
        const auto plays = [&synth] { return samples::playing(synth, { 0, 1 }); };

        // the test's own User folder: one mono file, a 997 Hz sine at 0.4, -7.96 LUFS, 3.54 dB over the target
        const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth MCP samples test");
        (void) temp.deleteRecursively();
        const auto user = temp.getChildFile("User");
        (void) user.createDirectory();
        {
            juce::AudioBuffer<float> loud(1, 48000);
            for (int i = 0; i < loud.getNumSamples(); ++i)
                loud.setSample(0, i, static_cast<float>(0.4 * std::sin(2.0 * juce::MathConstants<double>::pi * 997.0 * i / 48000.0)));
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(user.getChildFile("Mcp Loud.wav"));
            if (auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(48000.0).withNumChannels(1).withBitsPerSample(24)))
                (void) writer->writeFromAudioSampleBuffer(loud, 0, loud.getNumSamples());
        }
        coolsynth::synth::v3::UserLibrary::instance().setFolder(user);
        coolsynth::presets::Ratings::setFileForTesting(temp.getChildFile("ratings.json"));

        // A G1 made a Sample card, its knob 1 read and clicked with no choice: the browser on Samples, the card's
        loadSupersaw();
        if (! synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        (void) clickNamed("tab.layerA");
        (void) clickNamed("card.A.G1.type", "Sample");
        expect(lineOf(readScreen(), "  card.A.G1.knob.1: ").contains("a click opens the browser on Samples for the card"),
               lineOf(readScreen(), "  card.A.G1.knob.1: "));
        (void) isPicture("card.A.G1.knob.1");
        expect(clickNamed("card.A.G1.knob.1").contains("the browser opened on Samples"), "its answer says so");
        expect(browser.showing() && browser.tab() == Tab::samples, "the card's knob 1 opens the browser on Samples (D442)");
        const auto before = plays();
        expect(before.has_value(), "the new Sample card plays a sample");
        if (! before.has_value())
            return;
        const auto forA = "For A" + dot + "Sample"; // 0.11.0 (WP34 bundle 3): the card by its name
        auto screen = readScreen();
        expect(lineOf(screen, "BROWSER (").contains("browser, tab Samples, " + forA + ": " + before->title()), lineOf(screen, "BROWSER ("));
        expect(lineOf(screen, "  browser.for: ").contains("label, " + forA + ": " + before->title()), lineOf(screen, "  browser.for: "));
        if (auto* label = map.find("browser.for"))
            expectEquals(label->getHelpText(), forA + ": " + before->title(), "WP11's words");
        expect(lineOf(screen, "  browser.tab.samples: ").contains("(shown)"), lineOf(screen, "  browser.tab.samples: "));
        expect(lineOf(screen, "  browser.source.Instruments: ").contains("(chosen)"), "Instruments chosen at first");
        for (const char* nameText : { "browser.for", "browser.tab.samples", "browser.source.Instruments", "browser.source.Your files", "browser.source.Recent",
                                  "browser.family.All families", "browser.family.Keys", "browser.family.Mallets and Bells", "browser.row.1",
                                  "browser.row.1.play", "browser.row.1.star.1", "browser.foot.stop", "browser.foot.star.1", "browser.hint" })
        {
            expect(screen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);
            (void) isPicture(nameText);
        }
        for (const char* nameText : { "browser.intoA", "browser.intoB", "browser.clear", "browser.room.All rooms", "browser.kind.All kinds", "browser.source.All" })
            expect(! screen.contains("  " + juce::String(nameText) + ": "), juce::String("from a card, no ") + nameText);
        expect(lineOf(screen, "  browser.row.1.menu: ").contains("no menu on a sample's row"), lineOf(screen, "  browser.row.1.menu: "));
        // the card's Undo shown from the opening on, as questions-7.html?q=5 draws it
        expect(lineOf(screen, "  browser.undo: ").contains("Undo: back to " + before->title()), lineOf(screen, "  browser.undo: "));

        // a family, and all of them again
        (void) clickNamed("browser.family.Keys");
        screen = readScreen();
        expect(lineOf(screen, "  browser.family.Keys: ").contains("(chosen)"), lineOf(screen, "  browser.family.Keys: "));
        expect(browser.listSize() > 0, "the library's keys listed");
        for (int i = 1; i <= browser.rowsInView(); ++i)
            expect(lineOf(screen, "  browser.row." + juce::String(i) + ": ").contains(", Keys, Instruments"), lineOf(screen, "  browser.row." + juce::String(i) + ": "));
        (void) clickNamed("browser.family.All families");
        expect(lineOf(readScreen(), "  browser.family.All families: ").contains("(chosen)"));

        // a made sample chosen: into the card's slot, one undo step; the card's Undo back to what it played
        browser.scrollTo(0); // the five made samples lead the list
        panel.frameNow();
        const auto shown = browser.namesShown();
        int pick = -1;
        for (int i = 0; i < juce::jmin(5, shown.size()) && pick < 0; ++i)
            if (shown[i] != before->name)
                pick = i;
        expect(pick >= 0, "a made sample besides " + before->name + ": " + shown.joinIntoString(", "));
        if (pick < 0)
            return;
        const auto row = "browser.row." + juce::String(pick + 1);
        const auto other = shown[pick];
        expect(lineOf(readScreen(), "  " + row + ": ").contains("row, " + other + ", no family, Instruments"), lineOf(readScreen(), "  " + row + ": "));
        if (auto* r = map.find(row))
            expectEquals(r->getHelpText(), other + dot + "click: choose" + dot + "double-click: choose and close", "WP11's words");
        (void) clickNamed(row);
        expect(plays().has_value() && plays()->name == other, "the slot plays " + other);
        expectEquals(synth.getUndoLabel(), "Sample into " + coolsynth::ui::names::placeOf(synth.getValueTreeState(), "pA.g1"),
                     "one undo step (0.11.0 repair: was \"Sample A G1\")");
        screen = readScreen();
        expect(lineOf(screen, "  " + row + ": ").contains("(the cursor, the card's slot plays it)"), lineOf(screen, "  " + row + ": "));
        expect(lineOf(screen, "  browser.undo: ").contains("Undo: back to " + before->title()), lineOf(screen, "  browser.undo: "));
        (void) isPicture("browser.undo");
        expect(synth.undo(), "undone");
        panel.frameNow();
        expect(plays().has_value() && plays()->name == before->name, "the slot's sample back");
        expect(lineOf(readScreen(), "  browser.undo: ").contains("Undo: back to " + before->title()), "as it was: the card's Undo still shown");
        (void) clickNamed(row);
        (void) clickNamed("browser.undo");
        expect(plays().has_value() && plays()->name == before->name, "the card's Undo: back to " + before->name);

        // a sample's play button: in the slot for an audition, C3 for a second; given back on a second play (WP14)
        (void) clickNamed(row + ".play");
        screen = readScreen();
        expect(lineOf(screen, "  " + row + ": ").contains("(in the slot for a preview)"), lineOf(screen, "  " + row + ": "));
        expect(lineOf(screen, "  " + row + ".play: ").contains("stop (lit): Preview: " + other), lineOf(screen, "  " + row + ".play: "));
        expect(synth.phrasePlaying() && synth.previewKeeps(), "its note sounds, the sound in work kept");
        expect(plays().has_value() && plays()->name == other, "the sample in the slot for the preview");
        (void) isPicture(row + ".play");
        (void) clickNamed(row + ".play");
        expect(! synth.phrasePlaying(), "a click on the lit button stops it");
        browser.pointTo(nullptr);
        panel.frameNow();
        expect(browser.previewSound() < 0 && ! synth.previewKeeps(), "the preview ended");
        expect(plays().has_value() && plays()->name == before->name, "the slot's sample back");

        // the foot: the slot's sample, its play button and its stars
        screen = readScreen();
        expect(lineOf(screen, "  browser.foot.stop: ").contains("play: Preview: " + before->title()), lineOf(screen, "  browser.foot.stop: "));
        (void) clickNamed("browser.foot.stop");
        expect(synth.phrasePlaying(), "the slot's sample plays its note");
        (void) clickNamed("browser.foot.stop");
        expect(! synth.phrasePlaying(), "stopped");
        (void) clickNamed("browser.foot.star.3");
        expect(lineOf(readScreen(), "  browser.foot.star.3: ").contains("star 3, lit (Rating: 3 stars)"), lineOf(readScreen(), "  browser.foot.star.3: "));
        expectEquals(coolsynth::presets::Ratings::stars(before->key()), 3, "rated by its key");
        (void) clickNamed("browser.foot.star.3");
        expect(lineOf(readScreen(), "  browser.foot.star.3: ").contains("(Rating: none)"), "cleared");

        // Your files: the player's file chosen, levelled, its gain read back through the slot; Recent has it first
        (void) clickNamed("browser.source.Your files");
        expect(lineOf(readScreen(), "  browser.source.Your files: ").contains("(chosen)"));
        expectEquals(browser.namesShown().joinIntoString("|"), juce::String("Mcp Loud"));
        expect(lineOf(readScreen(), "  browser.row.1: ").contains("row, Mcp Loud, no family, Your files"), lineOf(readScreen(), "  browser.row.1: "));
        (void) clickNamed("browser.row.1");
        expectEquals(synth.getUserFile(0, 1), juce::String("Mcp Loud.wav"), "the file in the slot");
        expectEquals(synth.getUndoLabel(), "Sample into " + coolsynth::ui::names::placeOf(synth.getValueTreeState(), "pA.g1"),
                     "one undo step (0.11.0 repair: was \"Sample A G1\")");
        synth.levelUserFilesNow(); // the background's measure, here and now
        const float gain = synth.getUserFileGain(0, 1);
        logMessage("Mcp Loud.wav in A G1: levelled by " + juce::String(gain, 2) + " dB");
        expectWithinAbsoluteError(gain, -3.54f, 0.1f, "levelled: its loudest 400 ms to -11.5 LUFS (D445)");
        (void) clickNamed("browser.source.Recent");
        expect(browser.namesShown().size() > 0 && browser.namesShown()[0] == "Mcp Loud", "newest first in Recent: " + browser.namesShown().joinIntoString(", "));
        (void) isPicture("browser.source.Recent");
        expect(synth.undo(), "undone");
        panel.frameNow();
        expect(synth.getUserFile(0, 1).isEmpty() && synth.getUserFileGain(0, 1) == 0.0f, "no file, no gain");
        (void) clickNamed("browser.source.Instruments");

        // from a card, a sound of Sounds loads into the card's layer, and the browser is the sound's again (D442)
        (void) clickNamed("browser.tab.sounds");
        screen = readScreen();
        expect(screen.contains("  browser.for: ") && ! screen.contains("  browser.intoA: "), "still the card's on Sounds");
        model.setLoadTarget(1); // Load into elsewhere: the card's layer wins
        panel.frameNow();
        int soundRow = -1;
        juce::String sound;
        {
            const auto names = browser.namesShown();
            for (int i = 0; i < juce::jmin(names.size(), browser.rowsInView()) && soundRow < 0; ++i)
                for (int p = 0; p < coolsynth::presets::getFactoryPresetCount(); ++p)
                    if (coolsynth::presets::getFactoryPreset(p).name == names[i] && ! SynthAudioProcessor::isCombination(p) && names[i] != "Supersaw")
                    {
                        soundRow = i;
                        sound = names[i];
                        break;
                    }
        }
        expect(soundRow >= 0, "a sound of one layer in view");
        if (soundRow >= 0)
        {
            (void) clickNamed("browser.row." + juce::String(soundRow + 1));
            expectEquals(synth.layerSound(0).name, sound, "into the card's layer A");
            expectEquals(model.loadTarget(), 0, "Load into is the card's layer now");
            screen = readScreen();
            expect(! screen.contains("  browser.for: ") && screen.contains("  browser.intoA: ") && screen.contains("  browser.clear: "),
                   "the sound's browser again: Into and Clear");
            expect(synth.undo(), "undone");
            panel.frameNow();
            expect(samples::cardOf(synth, { 0, 1 }) == samples::Card::sample, "A G1 a Sample card again");
        }

        // from the sound's name, on Samples: a click goes into the layer's first Sample card and the browser becomes its
        (void) clickNamed("browser.close");
        model.setLoadLayer(0);
        if (synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        (void) clickNamed("sound.name"); // 0.25.0 (D604): the sound list's popup, its Browse… the browser
        (void) clickNamed("list.browse");
        expect(browser.showing() && ! board.soundListOpen(), "the sound's browser open, the popup closed");
        (void) clickNamed("browser.tab.samples");
        browser.scrollTo(0);
        panel.frameNow();
        screen = readScreen();
        // 0.11.0 (WP34 bundle 3): the slot by its name, "For A · Sample"
        expect(lineOf(screen, "  browser.for: ").contains("For A" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "Sample (A click puts the sample into A")
                   && screen.contains("  browser.intoA: ") && ! screen.contains("  browser.intoWhole: "),
               "the sound's browser on Samples, its own words: " + lineOf(screen, "  browser.for: "));
        expect(lineOf(screen, "BROWSER (").contains("a click goes into A G1"), lineOf(screen, "BROWSER ("));
        (void) clickNamed(row);
        screen = readScreen();
        expect(plays().has_value() && plays()->name == other, "into A G1");
        expect(lineOf(screen, "  browser.for: ").contains(forA), "the browser became the card's: " + lineOf(screen, "  browser.for: "));
        expect(! screen.contains("  browser.intoA: "), "no Into from a card");
        expect(synth.undo(), "undone");
        panel.frameNow();
        (void) clickNamed("browser.tab.sounds");
        (void) clickNamed("browser.close");

        // D446 on the card: its Sample says the player's file by name; unfolded, Normalize after Key Track, set by value
        if (! synth.getViewState().lidOpen)
            (void) clickNamed("lid");
        (void) clickNamed("tab.layerA");
        if (const auto file = samples::findChoice(samples::Card::sample, "file/Mcp Loud.wav"); file.has_value())
        {
            const auto target = samples::targetOfCard(synth, { 0, 1 });
            expect(target.has_value() && samples::apply(synth, *target, *file, false), "the file into A G1");
            panel.frameNow();
            screen = readScreen();
            expect(lineOf(screen, "  card.A.G1.knob.1: ").contains("Sample = Mcp Loud"), "the file's name: " + lineOf(screen, "  card.A.G1.knob.1: "));
            // WP39: the bigger arrow (card.X.Y.grow) opens the card. 0.32.0 (D647): the › widens the card first and opens its
            // full view once the row has no room; a switch such as Normalize stands on the full view's head line
            // (card.A.G1.opened.head.Normalize), no longer among its knobs
            for (int i = 0; i < 6 && board.rack().unfolded().source() == nullptr; ++i)
                (void) clickNamed("card.A.G1.grow");
            panel.frameNow();
            screen = readScreen();
            const juce::String normalize("card.A.G1.opened.head.Normalize");
            expect(screen.contains("  " + normalize + ": "), "Normalize on the Sample card's full view");
            if (screen.contains("  " + normalize + ": "))
            {
                logMessage(normalize + ": " + lineOf(screen, "  " + normalize + ": "));
                expect(lineOf(screen, "  " + normalize + ": ").contains("switch, Normalize: on"), lineOf(screen, "  " + normalize + ": "));
                (void) isPicture(normalize);
                auto* arguments = new juce::DynamicObject();
                arguments->setProperty("name", normalize);
                expect(firstText(tool("click", arguments)).startsWith("Clicked " + normalize));
                panel.frameNow();
                expectEquals(synth.getValueTreeState().getParameter("pA.g1.norm")->getCurrentValueAsText(), juce::String("Off"), "Normalize off by MCP");
                expect(synth.undo(), "one undo step");
            }
            board.rack().fold();
            panel.frameNow();
        }
        else
            expect(false, "Mcp Loud.wav listed");

        loadSupersaw();
        coolsynth::synth::v3::UserLibrary::instance().setFolder(juce::File());
        coolsynth::presets::Ratings::setFileForTesting({});
        (void) temp.deleteRecursively();
    }
};

static McpServerTests mcpServerTests;

/*
    0.9.3's first minutes through the MCP (D443): the top bar's "No audio" (U2), Preferences' line of the sound output
    (prefs.audio) and the glass's layer letters with a soloed layer (picture.A, picture.B; U6), read, clicked and pictured
    by name.
*/
class McpFirstMinutesTests final : public juce::UnitTest
{
public:
    McpFirstMinutesTests() : juce::UnitTest("MCP server (0.9.3): no audio output, the window, solo", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("U2: read_screen says No audio on the top bar and why on the hint line; a click on it opens Preferences");
        auto synth = std::make_unique<SynthAudioProcessor>();
        juce::String problem = "No audio output: no device is open";
        synth->showAudioSettings = [] {};
        synth->soundOutputProblem = [&problem] { return problem; };
        synth->soundOutputWords = [&problem] { return problem.isNotEmpty() ? problem : juce::String("Windows Audio, Speakers"); };
        int both = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && both < 0; ++i)
            if (SynthAudioProcessor::isCombination(i))
                both = i;
        synth->loadSound(both);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(30, "tools/call", json(arguments))); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto isPicture = [&](const juce::String& area)
        {
            const auto shot = call(R"({"name":"screenshot","arguments":{"area":")" + area + R"(","zoom":1}})");
            const bool image = shot["result"]["content"][0]["type"].toString() == "image";
            expect(image, "a picture of " + area + ": " + shot["result"]["content"][0]["text"].toString());
        };
        panel->frameNow();
        {
            const auto screen = readScreen();
            expect(lineOf(screen, "  load: ").contains("No audio"), lineOf(screen, "  load: "));
            expect(screen.contains("No audio output: choose a device"), "the hint line's words");
            isPicture("load");
            expect(firstText(call(R"({"name":"click","arguments":{"name":"load"}})")).startsWith("Clicked load"), "the reading clicked by name");
            panel->frameNow();
            const auto prefs = readScreen();
            expect(lineOf(prefs, "  prefs.audio: ").contains("No audio output: no device is open"), lineOf(prefs, "  prefs.audio: "));
            isPicture("prefs.audio");
            problem = {};
            panel->frameNow();
            expect(lineOf(readScreen(), "  prefs.audio: ").contains("Windows Audio, Speakers"), "the device named when one plays");
            expect(lineOf(readScreen(), "  load: ").contains("CPU"), "the CPU reading back");
            (void) call(R"({"name":"click","arguments":{"name":"prefs.close"}})");
            panel->frameNow();
            expect(! readScreen().contains("  prefs.audio: "), "gone with Preferences");
        }

        beginTest("U6: the glass's layer letters by name, the muted one said and pictured");
        {
            synth->setSoloLayer(1);
            panel->frameNow();
            const auto screen = readScreen();
            expect(lineOf(screen, "  picture.A: ").containsIgnoreCase("muted"), lineOf(screen, "  picture.A: "));
            expect(lineOf(screen, "  picture.B: ").containsIgnoreCase("solo"), lineOf(screen, "  picture.B: "));
            // 0.25.0 (D604): sound.room went; the room words, Solo B with them, are read in sound.name's line (the popup's head)
            expect(lineOf(screen, "  sound.name: ").contains("Solo B"), lineOf(screen, "  sound.name: "));
            expect(! screen.contains("  sound.room: "), "sound.room gone");
            expect(lineOf(screen, "  the chain: ").contains("(muted, layer B solo)"), lineOf(screen, "  the chain: "));
            isPicture("picture.A");
            synth->setSoloLayer(-1);
            panel->frameNow();
            expect(! lineOf(readScreen(), "  picture.A: ").containsIgnoreCase("muted"), "solo off: not muted");
        }
    }
};

static McpFirstMinutesTests mcpFirstMinutesTests;

/* D443 for 0.9.3's controller repairs: K5's numbers as a screen reader gets the card's knobs, K13's words on the hint
   line, the learn and the Remove on Undo's line, K14's words on the guided setup's line; the messages through the
   processor's MIDI input, as a controller sends them. */
class McpControllerFixesTests final : public juce::UnitTest
{
public:
    McpControllerFixesTests() : juce::UnitTest("MCP server (0.9.3): controllers, a learn, Remove, the guided setup", "Tools") {}

    void runTest() override
    {
        namespace cm = coolsynth::midi;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("K5, K13, undo: read_access, read_screen's hint line and Undo's line");
        auto& setup = cm::ControllerSetup::instance();
        const auto* mpk = cm::readyProfile("akai.mpkmini3");
        expect(mpk != nullptr);
        if (mpk == nullptr)
            return;
        setup.useForTesting(mpk->map);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(31, "tools/call", json(arguments))); };
        auto readScreen = [&] { panel->frameNow(); return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        auto access = [&](const juce::String& nameText) { panel->frameNow(); return firstText(call(R"({"name":"read_access","arguments":{"name":")" + nameText + R"("}})")); };
        auto click = [&](const juce::String& nameText)
        {
            const auto answer = firstText(call(R"({"name":"click","arguments":{"name":")" + nameText + R"("}})"));
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            panel->frameNow();
        };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        const auto play = [&](const juce::MidiMessage& m)
        {
            juce::AudioBuffer<float> buffer(2, 128);
            juce::MidiBuffer midi;
            midi.addEvent(m, 0);
            synth->processBlock(buffer, midi);
            synth->flushMappedControllerEventsSync();
        };
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view, the lid's heir
            click("lid");
        click("tab.layerA");
        synth->getInterfaceModel().openSlot(0, 1, 0);
        panel->frameNow();
        expect(access("card.A.P1.knob.1").contains("Controller knob 1"), access("card.A.P1.knob.1"));

        // 0.11.0 (WP34 bundle 2): Env is P1's second knob; Resonance, learned here, its third
        click("card.A.P1.knob.3.menu");
        click("card.A.P1.knob.3.menu.MIDI learn");
        setup.learnStartedAgoForTesting(5100.0);
        setup.finishLearningNow();
        auto hint = lineOf(readScreen(), "HINT LINE: ");
        expect(hint.contains("Nothing received") && hint.contains("Esc"), "K13 on read_screen: " + hint);
        for (int v : { 60, 61, 62, 63, 62, 61, 60 })
            play(juce::MidiMessage::controllerEvent(1, 70, v));
        setup.finishLearningNow();
        expect(! access("card.A.P1.knob.1").contains("Controller knob 1"), "K5: knob 1 no longer on the card's knob 1: " + access("card.A.P1.knob.1"));
        expect(access("card.A.P1.knob.3").contains("CC 70"), "the learned CC said: " + access("card.A.P1.knob.3"));
        auto undo = lineOf(readScreen(), "  undo: ");
        expect(undo.contains("MIDI learn"), "the learn on Undo's line: " + undo);
        click("card.A.P1.knob.3.menu");
        click("card.A.P1.knob.3.menu.Remove MIDI mapping");
        expect(access("card.A.P1.knob.1").contains("Controller knob 1"), "Remove gives knob 1 back: " + access("card.A.P1.knob.1"));
        undo = lineOf(readScreen(), "  undo: ");
        expect(undo.contains("Remove MIDI mapping"), "the Remove on Undo's line: " + undo);
        click("undo");
        expect(setup.map().settings.size() == 1, "undone by its name: the mapping back");

        beginTest("K14: the guided setup's heard line says a key is no button");
        setup.useForTesting({});
        panel->showControllerSetup();
        panel->frameNow();
        click("controller.guided");
        for (int i = 0; i < 9; ++i) // to Browse knob press, past the knobs and the browse knob (K14, 0.9.6)
            click("controller.step.skip");
        play(juce::MidiMessage::noteOn(1, 64, static_cast<juce::uint8>(100)));
        play(juce::MidiMessage::noteOff(1, 64));
        const auto heard = lineOf(readScreen(), "  controller.step.heard: ");
        expect(heard.contains("That was a key"), heard);
        click("controller.step.done");
        click("controller.close");
        editor.reset();
        setup.useForTesting({});
    }
};

static McpControllerFixesTests mcpControllerFixesTests;

/* 0.10.4: Escape through the keys tool cancels a MIDI learn waiting after a knob's menu closed (TODO 66: a closed menu
   kept the recorded focus and took the key). */
class McpKeysEscapeLearnTests final : public juce::UnitTest
{
public:
    McpKeysEscapeLearnTests() : juce::UnitTest("MCP server (0.10.4): Escape by the keys tool cancels a waiting learn", "Tools") {}

    void runTest() override
    {
        namespace cm = coolsynth::midi;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A learn started from a knob's menu, then Escape through keys: no longer learning");
        auto& setup = cm::ControllerSetup::instance();
        const auto* mpk = cm::readyProfile("akai.mpkmini3");
        expect(mpk != nullptr);
        if (mpk == nullptr)
            return;
        setup.useForTesting(mpk->map);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(32, "tools/call", json(arguments))); };
        auto click = [&](const juce::String& nameText)
        {
            const auto answer = firstText(call(R"({"name":"click","arguments":{"name":")" + nameText + R"("}})"));
            expect(answer.startsWith("Clicked " + nameText), answer.substring(0, 160));
            panel->frameNow();
        };
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view, the lid's heir
            click("lid");
        click("tab.layerA");
        synth->getInterfaceModel().openSlot(0, 1, 0);
        panel->frameNow();
        coolsynth::panel::focus::forgetForTesting();
        click("card.A.P1.knob.3.menu"); // 0.11.0 (WP34 bundle 2): Resonance is P1's third knob, after Env
        click("card.A.P1.knob.3.menu.MIDI learn");
        expect(setup.isLearning(), "the learn waits");
        const auto answer = firstText(call(R"({"name":"keys","arguments":{"keys":["Escape"]}})"));
        logMessage(answer.substring(0, 200));
        panel->frameNow();
        expect(! setup.isLearning(), "Escape cancelled it: " + answer.substring(0, 200));
        setup.stopAllLearning();
        editor.reset();
        setup.useForTesting({});
    }
};

static McpKeysEscapeLearnTests mcpKeysEscapeLearnTests;

/* D443 for 0.9.3's keeping: a saved sound whose library instrument is not installed reads greyed on read_screen's My
   sounds rows, and its row is pictured. */
class McpKeepingFixesTests final : public juce::UnitTest
{
public:
    McpKeepingFixesTests() : juce::UnitTest("MCP server (0.9.3): keeping, a saved sound greyed", "Tools") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("TODO 60: My sounds' row of a saved Steinway Grand reads greyed, and why, with no library");
        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth MCP keeping 093");
        (void) folder.deleteRecursively();
        coolsynth::presets::MySounds::setFolderForTesting(folder.getChildFile("My Sounds"));
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Steinway Grand")
                synth->setCurrentProgram(i);
        expect(synth->saveMySound("My Steinway", false) == SynthAudioProcessor::SaveResult::saved);
        auto& library = sv3::SampleLibrary::instance();
        const auto root = library.root();
        const auto nowhere = folder.getChildFile("no library");
        (void) nowhere.createDirectory();
        library.setRoot(nowhere);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel != nullptr)
        {
            juce::Component* shown = editor.get();
            coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
            auto call = [&](const juce::String& arguments) { return server.handleMessage(request(32, "tools/call", json(arguments))); };
            panel->board().openFullBrowser(); // 0.25.0 (D604): openBrowser() is the sound list's popup now
            panel->frameNow();
            expect(firstText(call(R"({"name":"click","arguments":{"name":"browser.tab.mine"}})")).startsWith("Clicked"), "My sounds by name");
            panel->frameNow();
            const auto screen = firstText(call(R"({"name":"read_screen","arguments":{}})"));
            juce::String line, row; // the browser's row, not the sound list's
            for (const auto& l : juce::StringArray::fromLines(screen))
                if (l.trim().startsWith("browser.row.") && l.contains("My Steinway"))
                {
                    line = l.trim();
                    row = line.upToFirstOccurrenceOf(":", false, false);
                    break;
                }
            logMessage("the row: " + line);
            expect(line.contains("(greyed: Steinway Grand is not installed)"), "read_screen: " + line);
            const auto shot = call(R"({"name":"screenshot","arguments":{"area":")" + row + R"(","zoom":1}})");
            expect(shot["result"]["content"][0]["type"].toString() == "image", "a picture of " + row);
            panel->board().browser().hide();
        }
        library.setRoot(root);
        editor.reset();
        coolsynth::presets::MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
    }
};

static McpKeepingFixesTests mcpKeepingFixesTests;

class McpComputerKeysTests final : public juce::UnitTest
{
public:
    McpComputerKeysTests() : juce::UnitTest("MCP server (0.9.5): the computer keys, their octave, velocity and Hold", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("computer_keys holds keys by their US places; read_screen's COMPUTER KEYS line and the hint line's names follow");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        panel->board().typing().setLayout(coolsynth::panel::ComputerKeys::frenchLayout());
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(30, "tools/call", json(arguments))); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        auto& state = synth->getKeyboardState();
        panel->frameNow();
        {
            const auto screen = readScreen();
            const auto line = lineOf(screen, "COMPUTER KEYS: ");
            expect(line.contains("on, layout French (Q plays C4)") && line.contains("velocity 100") && line.contains("Hold off"), line);
            expect(lineOf(screen, "  keys.computer: ").contains("switch, on"), lineOf(screen, "  keys.computer: "));
            expect(lineOf(screen, "  keys.octave: ").contains("C4 to F5"), lineOf(screen, "  keys.octave: "));
            expect(screen.contains("  keys.octave.down: ") && screen.contains("  keys.octave.up: "), "the octave's arrows by name");
            expect(lineOf(screen, "  keys.velocity: ").contains("display, 100"), lineOf(screen, "  keys.velocity: "));
            expect(lineOf(screen, "  keys.hold: ").contains("switch, off"), lineOf(screen, "  keys.hold: "));
        }
        auto chord = firstText(call(R"({"name":"computer_keys","arguments":{"keys":["A","D","G"]}})"));
        expect(state.isNoteOn(1, 60) && state.isNoteOn(1, 64) && state.isNoteOn(1, 67), chord);
        expect(chord.contains("held A D G") && chord.contains("sounding C4 E4 G4"), chord);
        chord = firstText(call(R"({"name":"computer_keys","arguments":{"keys":["A"]}})"));
        expect(state.isNoteOn(1, 60) && ! state.isNoteOn(1, 64), "D and G let go: " + chord);
        (void) call(R"({"name":"computer_keys","arguments":{"keys":[]}})");
        expect(! state.isNoteOn(1, 60), "an empty list lets go");
        (void) call(R"({"name":"computer_keys","arguments":{"keys":["X"]}})");
        (void) call(R"({"name":"computer_keys","arguments":{"keys":["V"]}})");
        const auto moved = firstText(call(R"({"name":"computer_keys","arguments":{"keys":[]}})"));
        expect(moved.contains("octave C5 to F6") && moved.contains("velocity 120"), moved);
        expect(firstText(call(R"({"name":"click","arguments":{"name":"keys.octave.down"}})")).startsWith("Clicked"), "the arrow clicked by name");
        expect(lineOf(readScreen(), "COMPUTER KEYS: ").contains("octave C4 to F5"), "one down by the arrow");
        const auto held = firstText(call(R"({"name":"computer_keys","arguments":{"keys":[],"hold":true}})"));
        expect(synth->getInterfaceModel().holdOn() && held.contains("Hold on"), held);
        expect(firstText(call(R"({"name":"click","arguments":{"name":"keys.hold"}})")).startsWith("Clicked"), "HOLD clicked by name");
        expect(! synth->getInterfaceModel().holdOn(), "Hold off by the click");
        const auto bad = call(R"({"name":"computer_keys","arguments":{"keys":["Q"]}})");
        expect(firstText(bad).startsWith("Not a computer key"), firstText(bad));
        const auto off = firstText(call(R"({"name":"computer_keys","arguments":{"keys":["A"],"on":false}})"));
        expect(! synth->computerKeysOn() && ! state.isNoteOn(1, 60) && off.contains("off"), off);
        (void) call(R"({"name":"computer_keys","arguments":{"keys":[],"on":true}})");
        const auto picture = call(R"({"name":"screenshot","arguments":{"area":"keys.octave","zoom":2}})");
        expectEquals(picture["result"]["content"][0]["type"].toString(), juce::String("image"), "a picture of the octave");

        beginTest("In a host: no computer keys, the tool says why");
        panel->inHostForTesting = true;
        panel->frameNow();
        expect(firstText(call(R"({"name":"computer_keys","arguments":{"keys":["A"]}})")).startsWith("Not here"), "the host's keys");
        expect(! state.isNoteOn(1, 60), "nothing plays");
        expect(! readScreen().contains("COMPUTER KEYS: "), "no line");
        panel->inHostForTesting = false;
    }
};

static McpComputerKeysTests mcpComputerKeysTests;

class McpTempoAndOpeningTests final : public juce::UnitTest
{
public:
    McpTempoAndOpeningTests() : juce::UnitTest("MCP server (0.9.5): TAP, the app's tempo and the opening's line", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("play.tap clicked, the tempo set by its travel, play.opening read; all in read_screen");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        synth->loadSound(SynthAudioProcessor::startSoundIndex());
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        panel->board().typing().setLayout(coolsynth::panel::ComputerKeys::usLayout()); // the words name the layout's letters
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(31, "tools/call", json(arguments))); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        panel->frameNow();
        {
            const auto screen = readScreen();
            expect(lineOf(screen, "  play.tap: ").isNotEmpty(), "TAP by name");
            expect(lineOf(screen, "  tempo: ").contains("value, 120.0 BPM"), lineOf(screen, "  tempo: "));
            expect(lineOf(screen, "  play.opening: ").contains("Play a note: A S D F G H J K L on your computer keys"), lineOf(screen, "  play.opening: "));
        }
        double now = 50000.0;
        panel->board().playStrip().tapClockForTesting = [&now] { return now; };
        expect(firstText(call(R"({"name":"click","arguments":{"name":"play.tap"}})")).startsWith("Clicked"), "TAP clicked by name");
        now += 500.0;
        (void) call(R"({"name":"click","arguments":{"name":"play.tap"}})");
        expectWithinAbsoluteError(synth->appTempo(), 120.0, 0.01, "two taps 500 ms apart: 120");
        const auto set = firstText(call(R"({"name":"click","arguments":{"name":"tempo","value":0.25}})"));
        expect(set.startsWith("Clicked") && set.contains("90.0 BPM"), set);
        expectWithinAbsoluteError(synth->appTempo(), 90.0, 0.01);
        synth->getKeyboardState().noteOn(1, 60, 0.8f);
        synth->getKeyboardState().noteOff(1, 60, 0.0f);
        panel->frameNow();
        expect(! lineOf(readScreen(), "  play.opening: ").contains("Play a note"), "gone with the first note");
        const auto picture = call(R"({"name":"screenshot","arguments":{"area":"play.tap","zoom":2}})");
        expectEquals(picture["result"]["content"][0]["type"].toString(), juce::String("image"), "a picture of TAP");
        synth->chooseAppTempo(120.0);
    }
};

static McpTempoAndOpeningTests mcpTempoAndOpeningTests;

class McpMacrosAndSaveTests final : public juce::UnitTest
{
public:
    McpMacrosAndSaveTests() : juce::UnitTest("MCP server (0.9.5): a macro's targets by hover, the top bar's Save", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("hover on a macro says what it moves and outlines it with the lid open; play.save clicked opens Save sound");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->loadSound(SynthAudioProcessor::startSoundIndex());
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(32, "tools/call", json(arguments))); };
        panel->frameNow();
        if (! synth->getViewState().lidOpen)
            (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
        // 0.10.0: with the lid open the macros are in the Macros strip, opened by its button
        if (! synth->getViewState().macrosOpen)
            (void) call(R"({"name":"click","arguments":{"name":"macros"}})");
        const auto hovered = firstText(call(R"({"name":"hover","arguments":{"name":"macro.1"}})"));
        expect(hovered.contains("moves A "), hovered.upToFirstOccurrenceOf("\n", false, false));
        expect(hovered.contains("OUTLINE: "), "its targets outlined: " + hovered.upToFirstOccurrenceOf("\n", false, false));
        (void) call(R"({"name":"hover","arguments":{"name":"nothing"}})");
        const auto screen = firstText(call(R"({"name":"read_screen","arguments":{}})"));
        expect(screen.contains("  play.save: button, opens Save sound"), "Save by name");
        // 0.25.0 (D604): Save always in the bar, grey and inert while the sound is not edited; an edit makes it open the box
        if (! synth->dirtyInWork())
        {
            expect(screen.contains("words grey: nothing to save, a click does nothing"), "Save idle as loaded");
            expect(firstText(call(R"({"name":"click","arguments":{"name":"play.save"}})")).startsWith("Clicked"), "the idle Save clicked by name");
            expect(! panel->board().saveSound().showing(), "the idle Save opens nothing");
            (void) call(R"({"name":"click","arguments":{"name":"macro.1","value":0.8}})");
            panel->frameNow();
        }
        expect(synth->dirtyInWork(), "edited");
        expect(firstText(call(R"({"name":"click","arguments":{"name":"play.save"}})")).startsWith("Clicked"), "Save clicked by name");
        expect(panel->board().saveSound().showing(), "the box open");
        expect(firstText(call(R"({"name":"read_screen","arguments":{}})")).contains("SAVE SOUND"), "read_screen says it");
        (void) call(R"({"name":"click","arguments":{"name":"escape"}})");
    }
};

static McpMacrosAndSaveTests mcpMacrosAndSaveTests;

class McpHostNamesTests final : public juce::UnitTest
{
public:
    McpHostNamesTests() : juce::UnitTest("MCP server (0.9.6): the names a DAW lists, Host's two lines", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("list_parameters gives the DAW's name after the screen's; read_screen says Host's two lines (K16)");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(33, "tools/call", json(arguments))); };
        (void) call(R"({"name":"set_slot_type","arguments":{"slot":"pA.p2","type":"Ladder"}})");
        const auto listed = firstText(call(R"({"name":"list_parameters","arguments":{"prefix":"pA.p2.p1"}})"));
        expect(listed.startsWith("pA.p2.p1 | Cutoff | ") && listed.contains(" | in a DAW: A Filter 2 Cutoff"), listed);
        const auto envelope = firstText(call(R"({"name":"list_parameters","arguments":{"prefix":"pB.env1.attack"}})"));
        expect(envelope.contains(" | in a DAW: B Amp EG Attack"), envelope);
        panel->hostMenuForTesting = [](const juce::RangedAudioParameter&)
        {
            juce::PopupMenu host;
            host.addItem("Show automation", [] {});
            return host;
        };
        panel->frameNow();
        if (! synth->getViewState().lidOpen)
            (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
        (void) call(R"({"name":"click","arguments":{"name":"tab.layerA"}})");
        panel->frameNow();
        expect(firstText(call(R"({"name":"click","arguments":{"name":"card.A.P2.knob.1.menu"}})")).startsWith("Clicked"));
        expect(firstText(call(R"({"name":"click","arguments":{"name":"card.A.P2.knob.1.menu.Host"}})")).startsWith("Clicked"));
        const auto screen = firstText(call(R"({"name":"read_screen","arguments":{}})"));
        expect(screen.contains("In your DAW: A Filter 2 Cutoff") && screen.contains("Automation follows Filter 2, whatever type it holds"), "read_screen says both lines");
        (void) call(R"({"name":"click","arguments":{"name":"escape"}})");
        panel->hostMenuForTesting = nullptr;
    }
};

static McpHostNamesTests mcpHostNamesTests;

class McpMatrixGridTests final : public juce::UnitTest
{
public:
    McpMatrixGridTests() : juce::UnitTest("MCP server (0.9.6): the Matrix grid's two lines and a drag from a socket", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("read_screen says a grid row's type over its setting; drag from a socket makes and turns a routing, one undo step");
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(34, "tools/call", json(arguments))); };
        if (! synth->getViewState().lidOpen)
            (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
        (void) call(R"({"name":"click","arguments":{"name":"tab.matrix"}})");
        (void) call(R"({"name":"click","arguments":{"name":"matrix.grid"}})");
        panel->frameNow();
        auto screen = firstText(call(R"({"name":"read_screen","arguments":{}})"));
        // 0.11.0 (WP34 bundle 3): the tag is the slot's name, no type line over it
        expect(screen.contains("; drawn as the tag \"Ladder\" beside \"Cutoff\""), screen.fromFirstOccurrenceOf("the grid:", true, false).substring(0, 800));
        expect(screen.contains("or drag up or down from it (adds and turns)"), "the drag said");
        const auto dragged = firstText(call(R"({"name":"drag","arguments":{"from":"matrix.cell.Thickness.A.P2.Ladder.Cutoff","amount":0.4}})"));
        expect(dragged.startsWith("Dragged matrix.cell.Thickness.A.P2.Ladder.Cutoff to 40 %"), dragged.substring(0, 300));
        bool made = false;
        for (const auto& r : synth->getModRoutings().rows())
            made = made || (r.layer == 0 && r.targetId == "pA.p2.p1" && std::abs(r.amount - 0.4f) < 0.01f);
        expect(made, "Thickness on A P2's cutoff at +40 %");
        expect(synth->undo(), "one undo step");
        made = false;
        for (const auto& r : synth->getModRoutings().rows())
            made = made || (r.layer == 0 && r.targetId == "pA.p2.p1" && std::abs(r.amount - 0.4f) < 0.01f);
        expect(! made, "undone whole");
        panel->frameNow();
        const auto none = firstText(call(R"({"name":"drag","arguments":{"from":"matrix.cell.Warmth.A.P2.Ladder.Cutoff","amount":0.4}})"));
        expect(none.startsWith("Nothing called"), "a knob is no socket: " + none.substring(0, 200));
    }
};

static McpMatrixGridTests mcpMatrixGridTests;

/* 0.10.2 (WP32 bundle 2): read_screen on a chain chip adds its bar's level, peak and state; the chip pictured and clicked
   by name as every part is. The record made up, as the panel's live tests feed it. */
class McpLevelBarTests final : public juce::UnitTest
{
public:
    McpLevelBarTests() : juce::UnitTest("MCP server (0.10.2): the chips' level bars", "Tools") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("read_screen on chain.A.G1 and its neighbours: level, peak and state (rest, lit, hard, silent); each pictured and clicked by name");
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(31, "tools/call", json(arguments))); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        panel->frameNow();
        const auto& chips = panel->board().playStrip().chainShown().chips;
        expect(! chips.empty(), "Supersaw has a chain");
        if (chips.empty())
            return;
        // nothing playing: every chip at rest
        expect(lineOf(readScreen(), "  chain.A.G1: ").contains("bar rest"), lineOf(readScreen(), "  chain.A.G1: "));
        // layer A playing: G1 at -10 dB a voice, the Amp at -4 dBFS (hot), the rest of A quiet (silent after half a second)
        sv3::LiveFrame f {};
        f.layers[0].voices = 1;
        f.meters.layerStage[0][0] = 2.0f * juce::Decibels::decibelsToGain(-10.0f);
        f.meters.layerStage[0][6] = juce::Decibels::decibelsToGain(-4.0f);
        double now = 300.0;
        for (int i = 0; i < 4; ++i)
            panel->board().showLive(f, now += 0.2);
        const auto screen = readScreen();
        expect(lineOf(screen, "  chain.A.G1: ").contains("bar lit: level -10.0 dB a voice, peak -10.0 dB"), lineOf(screen, "  chain.A.G1: "));
        expect(lineOf(screen, "  chain.A.amp: ").contains("bar hard: level -4.0 dB, peak -4.0 dB"), lineOf(screen, "  chain.A.amp: "));
        for (const auto& c : chips)
            if (c.row == 0 && c.block.code.isNotEmpty() && c.block.code != "G1")
            {
                const auto name = "  chain.A." + c.block.code + ": ";
                expect(lineOf(screen, name).contains("bar silent"), lineOf(screen, name));
            }
        const auto shot = call(R"({"name":"screenshot","arguments":{"area":"chain.A.G1","zoom":2}})");
        expect(shot["result"]["content"][0]["type"].toString() == "image", "chain.A.G1 pictured: " + shot["result"]["content"][0]["text"].toString());
        expect(firstText(call(R"({"name":"click","arguments":{"name":"chain.A.G1"}})")).startsWith("Clicked chain.A.G1"), "clicked by name");
        panel->frameNow();
        expect(lineOf(readScreen(), "  chain.A.G1: ").contains("chosen") && lineOf(readScreen(), "  chain.A.G1: ").contains("bar lit"),
               lineOf(readScreen(), "  chain.A.G1: "));
        (void) call(R"({"name":"click","arguments":{"name":"lid"}})");
        panel->board().showLive(sv3::LiveFrame {}, now += 10.0);
        expect(lineOf(readScreen(), "  chain.A.G1: ").contains("bar rest"), "at rest again");
    }
};

static McpLevelBarTests mcpLevelBarTests;

/* 0.10.2 (WP32 bundle 3): read_screen on the scope gives the stage, who, the note, its frequency and synced or free; the
   scope pictured by name. 0.25.0 (D604): "→ Out" (chain.out) left the chain; a click on the scope shows the output. The
   record made up. */
class McpScopeTests final : public juce::UnitTest
{
public:
    McpScopeTests() : juce::UnitTest("MCP server (0.10.2): the scope", "Tools") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("read_screen on scope: stage, who, note, frequency, synced or free; scope pictured; a click on it shows the output");
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(32, "tools/call", json(arguments))); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        // a master effect, so the chain has its bracket (it printed "→ Out" until 0.25.0)
        auto& model = synth->getInterfaceModel();
        {
            const auto slots = model.slotsOf(3, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(slots[6].typeId));
            expect(choice != nullptr);
            if (choice != nullptr)
                model.setSlotType(0, 3, 6, std::max(0, choice->choices.indexOf("Delay")));
        }
        panel->frameNow();
        // at rest
        auto line = lineOf(readScreen(), "  scope: ");
        expect(line.contains("nothing playing") && line.contains("Newest voice"), line);
        // the newest voice's E4 at the default stage, A's Amp
        sv3::LiveFrame f {};
        f.layers[0].voices = 1;
        f.scope.stage = sv3::liveTraceAmp;
        f.scope.who = 1;
        f.scope.note = 64;
        f.scope.hz = 329.63f;
        f.scope.peak = 0.3f;
        for (int c = 0; c < sv3::liveScopeColumns; ++c)
        {
            const auto v = static_cast<std::int8_t>(juce::roundToInt(110.0f * std::sin(juce::MathConstants<float>::twoPi * 2.0f * static_cast<float>(c) / 192.0f)));
            f.scope.minMax[static_cast<std::size_t>(2 * c)] = f.scope.minMax[static_cast<std::size_t>(2 * c + 1)] = v;
        }
        panel->board().showLive(f, 300.0);
        line = lineOf(readScreen(), "  scope: ");
        for (const auto* part : { "Scope \xc2\xb7 A \xc2\xb7 Amp", "Newest voice", "stage code 6", "note E4 (64)", "frequency 329.6 Hz", "synced to its pitch", "its trace moving" })
            expect(line.contains(juce::String(juce::CharPointer_UTF8(part))), juce::String(juce::CharPointer_UTF8(part)) + " in: " + line);
        // pictured and clicked by name; chain.out gone (D604)
        {
            const auto shot = call(R"({"name":"screenshot","arguments":{"area":"scope","zoom":2}})");
            expect(shot["result"]["content"][0]["type"].toString() == "image", "scope pictured: " + shot["result"]["content"][0]["text"].toString());
        }
        expect(! readScreen().contains("  chain.out: "), "chain.out gone");
        expect(firstText(call(R"({"name":"click","arguments":{"name":"scope"}})")).startsWith("Clicked scope"), "the scope clicked by name (D604: Out's heir)");
        panel->frameNow();
        const auto screen = readScreen();
        expect(lineOf(screen, "  scope: ").contains(juce::String(juce::CharPointer_UTF8("Scope \xc2\xb7 Output, All voices"))), lineOf(screen, "  scope: "));
        expect(lineOf(screen, "  scope: ").contains("asked code 48"), lineOf(screen, "  scope: "));
        expect(lineOf(screen, "  scope: ").contains("(the main output, chosen by a click on the scope)"), lineOf(screen, "  scope: "));
        panel->board().showLive(sv3::LiveFrame {}, 310.0);
        while (synth->undo())
            ;
        editor.reset();
    }
};

static McpScopeTests mcpScopeTests;

/* 0.10.2 (WP32 bundle 4): read_screen on fader.layerA, fader.layerB, fader.effects and fader.volume gives its meter's
   level, peak and over (Volume: clip); meter.out stays; each fader pictured by name. The record made up. */
class McpFaderMeterTests final : public juce::UnitTest
{
public:
    McpFaderMeterTests() : juce::UnitTest("MCP server (0.10.2): the faders' meters", "Tools") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("read_screen on fader.*: the meter's level, peak and over or clip; meter.out stays; each pictured by name");
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(33, "tools/call", json(arguments))); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        panel->frameNow();
        {
            const auto screen = readScreen();
            for (const auto* name : { "fader.layerA", "fader.layerB", "fader.effects" })
                expect(lineOf(screen, "  " + juce::String(name) + ": ").contains("meter left -inf dB, right -inf dB, peak -inf dB and -inf dB, not over"),
                       lineOf(screen, "  " + juce::String(name) + ": "));
            expect(lineOf(screen, "  fader.volume: ").contains("meter left -inf dB, right -inf dB, peak -inf dB and -inf dB, no clip"), lineOf(screen, "  fader.volume: "));
            expect(lineOf(screen, "  meter.out: ").contains("meter, Out (on Volume's fader): left -inf dB"), lineOf(screen, "  meter.out: "));
        }
        // Layer A over 0 dBFS (+1 dB left), Layer B at -18 dB, the effects at -24 dB, the output clipped at -1 dB
        sv3::LiveFrame f {};
        f.meters.layerFader[0] = { juce::Decibels::decibelsToGain(1.0f), juce::Decibels::decibelsToGain(-3.0f) };
        f.meters.layerFader[1] = { juce::Decibels::decibelsToGain(-18.0f), juce::Decibels::decibelsToGain(-19.0f) };
        f.meters.effects = { juce::Decibels::decibelsToGain(-24.0f), juce::Decibels::decibelsToGain(-26.0f) };
        f.outputPeakLeft = f.outputPeakRight = juce::Decibels::decibelsToGain(-1.0f);
        f.outputClipped = 1;
        double now = 400.0;
        panel->board().showLive(f, now);
        {
            const auto screen = readScreen();
            // 0.25.0 (D604): the meter's lamp no longer drawn (its triangle and red cell went); still held and said
            expect(lineOf(screen, "  fader.layerA: ").contains("meter left 1.0 dB, right -3.0 dB, peak 1.0 dB and -3.0 dB, over 0 dBFS (held 1.5 s)"),
                   lineOf(screen, "  fader.layerA: "));
            expect(lineOf(screen, "  fader.layerB: ").contains("meter left -18.0 dB, right -19.0 dB, peak -18.0 dB and -19.0 dB, not over"), lineOf(screen, "  fader.layerB: "));
            expect(lineOf(screen, "  fader.effects: ").contains("meter left -24.0 dB, right -26.0 dB, peak -24.0 dB and -26.0 dB, not over"), lineOf(screen, "  fader.effects: "));
            expect(lineOf(screen, "  fader.volume: ").contains("meter left -1.0 dB, right -1.0 dB, peak -1.0 dB and -1.0 dB, clipped: Clip in its value line"),
                   lineOf(screen, "  fader.volume: "));
            expect(lineOf(screen, "  meter.out: ").contains("left -1.0 dB, right -1.0 dB") && lineOf(screen, "  meter.out: ").contains("clipped"), lineOf(screen, "  meter.out: "));
        }
        for (const auto* name : { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume", "meter.out" })
        {
            const auto shot = call(R"({"name":"screenshot","arguments":{"area":")" + juce::String(name) + R"(","zoom":2}})");
            expect(shot["result"]["content"][0]["type"].toString() == "image", juce::String(name) + " pictured: " + shot["result"]["content"][0]["text"].toString());
        }
        // 1.6 s of silence: the lamps out, the levels fallen, the peaks held a second then falling
        panel->board().showLive(sv3::LiveFrame {}, now += 1.6);
        {
            const auto screen = readScreen();
            expect(lineOf(screen, "  fader.layerA: ").contains("not over"), lineOf(screen, "  fader.layerA: "));
            expect(lineOf(screen, "  fader.volume: ").contains("no clip"), lineOf(screen, "  fader.volume: "));
        }
        panel->board().showLive(sv3::LiveFrame {}, now += 10.0);
        editor.reset();
    }
};

static McpFaderMeterTests mcpFaderMeterTests;

/* 0.10.2 (WP32 bundle 5, D504): the last parts' MCP reach. read_screen on a compressor's card gives its input peak and
   reduction (none at rest), pictured and clicked by name; a fader set by a click with a value (the control the faders
   have). The records made up. 0.29.0: arp.screen gone with the pattern screen. */
class McpCompressorArpTests final : public juce::UnitTest
{
public:
    McpCompressorArpTests() : juce::UnitTest("MCP server (0.10.2): the compressor's dot, a fader set, the arp's screen gone (0.29.0)", "Tools") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        namespace ids = coolsynth::parameters::ids;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("read_screen on card.A.I1 (a Compressor): the input peak and the reduction; pictured and clicked by name");
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(34, "tools/call", json(arguments))); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        const auto lineOf = [](const juce::String& screen, const juce::String& start)
        { return screen.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false); };
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        if (! synth->getViewState().lidOpen)
            expect(firstText(call(R"({"name":"click","arguments":{"name":"lid"}})")).startsWith("Clicked"), "the lid opened");
        expect(firstText(call(R"({"name":"click","arguments":{"name":"tab.layerA"}})")).startsWith("Clicked"), "layer A's tab");
        {
            const auto slots = model.slotsOf(3, 0);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[0].typeId));
            expect(choice != nullptr);
            if (choice != nullptr)
                model.setSlotType(0, 3, 0, std::max(0, choice->choices.indexOf("Compressor")));
            if (auto* p = state.getParameter(slots[0].typeId.upToLastOccurrenceOf(".", false, false) + ".p1"))
                p->setValueNotifyingHost(p->convertTo0to1(0.4f));
        }
        panel->frameNow();
        panel->frameNow();
        auto line = lineOf(readScreen(), "  card.A.I1: ");
        expect(line.contains("Compressor") && line.contains("its screen: the curve, no input (no dot)"), line);
        sv3::LiveFrame f {};
        f.layers[0].voices = 1;
        f.meters.compressorIn[0][0] = juce::Decibels::decibelsToGain(-4.0f);
        double now = 500.0;
        panel->board().showLive(f, now += 0.1);
        line = lineOf(readScreen(), "  card.A.I1: ");
        expect(line.contains("its screen: input peak -4.0 dB, turned down 3.7 dB (the dot on the curve at -4.0 dB in, -7.7 dB out)"), line);
        const auto shot = call(R"({"name":"screenshot","arguments":{"area":"card.A.I1","zoom":2}})");
        expect(shot["result"]["content"][0]["type"].toString() == "image", "card.A.I1 pictured: " + shot["result"]["content"][0]["text"].toString());
        expect(firstText(call(R"({"name":"click","arguments":{"name":"card.A.I1"}})")).startsWith("Clicked card.A.I1"), "the card clicked by name");
        panel->board().showLive(sv3::LiveFrame {}, now += 10.0);
        line = lineOf(readScreen(), "  card.A.I1: ");
        expect(line.contains("no input (no dot)"), "fallen to rest: " + line);

        beginTest("A fader set by a click with a value (fader.layerA to 0.5): its parameter follows");
        {
            const auto said = firstText(call(R"({"name":"click","arguments":{"name":"fader.layerA","value":0.5}})"));
            expect(said.startsWith("Clicked fader.layerA to 0.500"), said);
            if (auto* p = state.getParameter("volumeA"))
                expectWithinAbsoluteError(p->getValue(), 0.5f, 0.01f, "Layer A's fader at half");
        }

        // 0.29.0 (the designer's note of 20 December): the pattern screen left the panel; arp.screen is gone from read_screen
        // and refused by name, the Arp lane's switch read in its place
        beginTest("arp.screen gone (0.29.0): not in read_screen, not pictured by name; arp.on read instead");
        expect(firstText(call(R"({"name":"click","arguments":{"name":"lid"}})")).startsWith("Clicked"), "the lid closed");
        const bool playWasShown = synth->getViewState().playOpen;
        if (! playWasShown)
            expect(firstText(call(R"({"name":"click","arguments":{"name":"view.play"}})")).startsWith("Clicked view.play"), "the Play view shown");
        if (auto* p = state.getParameter(ids::arpEnabled))
            p->setValueNotifyingHost(1.0f);
        panel->frameNow();
        const auto screenNow = readScreen();
        // 0.32.0 (D647): chord.keys back as a new part (the wide Chord's keys), so only arp.screen stays gone
        expect(! screenNow.contains("  arp.screen: "), "arp.screen gone");
        expect(lineOf(screenNow, "  arp.on: ").contains("switch, Arp on"), lineOf(screenNow, "  arp.on: "));
        const auto arpShot = call(R"({"name":"screenshot","arguments":{"area":"arp.screen","zoom":2}})");
        expect(arpShot["result"]["content"][0]["type"].toString() != "image", "arp.screen not pictured");
        const auto clicked = firstText(call(R"({"name":"click","arguments":{"name":"arp.screen"}})"));
        expect(! clicked.startsWith("Clicked"), clicked);
        if (auto* p = state.getParameter(ids::arpEnabled))
            p->setValueNotifyingHost(0.0f);
        panel->frameNow();
        if (! playWasShown)
            (void) call(R"({"name":"click","arguments":{"name":"view.play"}})");
        while (synth->undo())
            ;
        editor.reset();
    }
};

static McpCompressorArpTests mcpCompressorArpTests;

class McpPinsTests final : public juce::UnitTest
{
public:
    McpPinsTests() : juce::UnitTest("MCP server (0.10.3): the Pinned strip, Pin to knob, unpin, the badge (WP31)", "Tools") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("pinned button, Pin to knob 1 by name, get_sound's fields, read_screen's PINNED line, the badge, unpin, the refusal");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->loadSound(SynthAudioProcessor::startSoundIndex());
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        auto call = [&](const juce::String& arguments) { return server.handleMessage(request(33, "tools/call", json(arguments))); };
        auto click = [&](const juce::String& name) { return firstText(call(R"({"name":"click","arguments":{"name":")" + name + R"("}})")); };
        auto screen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        auto lineOf = [&](const juce::String& start)
        {
            for (const auto& l : juce::StringArray::fromLines(screen()))
                if (l.trimStart().startsWith(start))
                    return l.trim();
            return juce::String();
        };
        auto& model = synth->getInterfaceModel();
        panel->frameNow();
        if (! synth->getViewState().lidOpen)
            (void) click("lid");
        if (! synth->getViewState().macrosOpen)
            expect(click("pinned").startsWith("Clicked"), "the Pinned button by its new name");
        panel->frameNow();
        expect(synth->getViewState().macrosOpen, "the Pinned strip open");
        // 0.25.0 (D604): the view switch's Controls is the Pinned button's heir ("pinned" and "macros" its second names);
        // on (dark) while the pinned row shows, off when hidden. 0.32.0 (D647): a button of the navigation row with its
        // light, "its light lit (on)" or "its light dark (off)"
        const auto button = lineOf("view.controls:");
        logMessage(button);
        // 0.33.0: in the title bar, with a lamp
        expect(button.contains("button, Controls in the title bar, its lamp lit (on)"), "the switch's words with the row shown: " + button);
        expect(click("pinned").startsWith("Clicked"), "Controls hidden by the old name");
        panel->frameNow();
        expect(! synth->getViewState().macrosOpen && lineOf("view.controls:").contains("button, Controls in the title bar, its lamp dark (off)"), "the switch's words with the row hidden: " + lineOf("view.controls:"));
        expect(click("pinned").startsWith("Clicked"), "Pinned shown again");
        panel->frameNow();
        expect(synth->getViewState().macrosOpen, "the pinned row back");
        expect(panel->board().map().find("macros") != nullptr, "macros kept as its second name");
        // knob 5, free on this sound or not, is a default or a macro; a default reads its Glide
        logMessage(lineOf("PINNED:"));
        if (model.knobKind(5) == coolsynth::ui::InterfaceModel::KnobKind::defaultPin)
            expect(lineOf("PINNED:").contains("(default p") && lineOf("PINNED:").contains(".voice.glide, Default)"), lineOf("PINNED:"));

        // Pin to knob › 1 on layer A's P1 Resonance, by its names (0.11.0, WP34 bundle 2: its knob 3, after Env)
        auto* cardKnob = dynamic_cast<coolsynth::controls::Knob*>(panel->board().map().find("card.A.P1.knob.3"));
        expect(cardKnob != nullptr && cardKnob->parameter() != nullptr, "layer A's P1 knob 3 shows");
        if (cardKnob == nullptr || cardKnob->parameter() == nullptr)
            return;
        const auto id = cardKnob->parameter()->getParameterID();
        expect(click("card.A.P1.knob.3.menu").startsWith("Clicked"), "its menu");
        const auto menu = screen();
        expect(menu.contains("Pin to knob"), "Pin to knob in its menu");
        expect(click("card.A.P1.knob.3.menu.pin").startsWith("Clicked"), "Pin to knob opened by its second name");
        const auto rows = screen();
        expect(rows.contains("1  "), "its eight rows");
        expect(click("card.A.P1.knob.3.menu.pin.1").startsWith("Clicked"), "row 1 by its second name");
        panel->frameNow();
        expectEquals(synth->pinOf(0).parameterId, id, "knob 1 is a pin to it");
        const auto sound = json(firstText(call(R"({"name":"get_sound","arguments":{}})")));
        const auto first = sound["macros"][0];
        expectEquals(first["kind"].toString(), juce::String("pin"));
        expectEquals(first["target"].toString(), id);
        expect(first["where"].toString().startsWith("A " + juce::String(juce::CharPointer_UTF8("\xc2\xb7 "))), "where: " + first["where"].toString());
        expectEquals(first["value"].toString(), cardKnob->parameter()->getCurrentValueAsText(), "the target's value");
        expect(first["type"].toString().isNotEmpty(), "its slot's type");
        const auto pinned = lineOf("PINNED:");
        logMessage(pinned);
        expect(pinned.contains("knob 1 " + cardKnob->name + " (pin " + id), pinned);
        // WP36: the knob's pin number on its cap (no square); read_screen's words kept
        expect(pinned.contains("pin badges: " + cardKnob->name + " 1"), "the pin number on the card's knob: " + pinned);
        expect(cardKnob->pinShown() == 1, "its cap shows 1");
        const auto strip1 = lineOf("macro.1:");
        expect(strip1.contains("a pin to A "), strip1);
        // control on macro.1 moves the setting (through the knob's lane)
        const auto before = cardKnob->parameter()->getValue();
        (void) call(R"({"name":"click","arguments":{"name":"macro.1","value":0.25}})");
        synth->mirrorPinsForTesting();
        expect(std::abs(cardKnob->parameter()->getValue() - before) > 1.0e-4f || std::abs(before - 0.25f) < 1.0e-3f,
               "control on macro.1 moved the setting: " + juce::String(before) + " to " + juce::String(cardKnob->parameter()->getValue()));
        // the screenshot holds the strip
        const auto picture = call(R"({"name":"screenshot","arguments":{}})");
        expectEquals(picture["result"]["content"][0]["type"].toString(), juce::String("image"), "a screenshot");
        // 0.10.4 (WP33): pointing at the strip knob, its line starts with the place and the setting rings with it
        {
            panel->board().setNotice({}, 0); // the pin's notice would stand over the pointer's words
            const auto hovered = firstText(call(R"({"name":"hover","arguments":{"name":"macro.1"}})"));
            logMessage(hovered.upToFirstOccurrenceOf("\n", false, false));
            expect(hovered.contains("Knob 1 " + juce::String(juce::CharPointer_UTF8("\xc2\xb7 "))), "the hint names the knob first: " + hovered.upToFirstOccurrenceOf("\n", false, false));
            const auto ring = lineOf("hover ring:");
            logMessage(ring);
            // 0.11.0 (WP34 bundle 3): the card by its name, no "P1"; WP36: no ring drawn, the strip's place lit and the card
            // knob's pin number inverted (the line keeps its name)
            expect(ring.startsWith("hover ring: knob 1 (its place lit) and A " + juce::String(juce::CharPointer_UTF8("\xc2\xb7 ")))
                       && ! ring.contains(juce::String(juce::CharPointer_UTF8("\xc2\xb7 P1 "))) && ring.endsWith(" " + cardKnob->name),
                   "read_screen's hover ring line: " + ring);
            expect(cardKnob->pinShown() == 1 && cardKnob->pinLit(), "the card knob's pin number lit");
            (void) call(R"({"name":"hover","arguments":{"name":"nothing"}})");
            expect(lineOf("hover ring:").isEmpty(), "no ring with the pointer off");
            expect(cardKnob->pinShown() == 1 && ! cardKnob->pinLit(), "its pin number no longer lit");
        }
        // Modulate with leaves the pinned knob out; the Matrix refuses it as a source
        auto& routings = synth->getModRoutings();
        expect(routings.reach(0, static_cast<int>(coolsynth::synth::v3::macroSource(0)), id) == coolsynth::ui::ModRoutings::Reach::cannot,
               "a pinned knob reaches nothing");
        // the strip knob's menu: Unpin Cutoff, by its second name
        expect(click("macro.1.menu").startsWith("Clicked"), "the strip knob's menu");
        expect(screen().contains("Unpin " + cardKnob->name), "Unpin <name> in it");
        expect(click("macro.1.menu.unpin").startsWith("Clicked"), "unpin by its second name");
        panel->frameNow();
        expect(synth->pinOf(0).empty(), "knob 1 let go");
        expect(screen().contains("unpinned from knob 1"), "the notice on the hint line");
        expect(lineOf("PINNED:").contains("pin badges: none"), lineOf("PINNED:"));
        // another setting on knob 1: the strip menu's second name follows the new row
        if (auto* firstKnob = dynamic_cast<coolsynth::controls::Knob*>(panel->board().map().find("card.A.P1.knob.1"));
            firstKnob != nullptr && firstKnob->parameter() != nullptr && synth->canPin(firstKnob->parameter()->getParameterID()))
        {
            synth->pinToKnob(firstKnob->parameter()->getParameterID(), 0);
            panel->frameNow();
            expect(click("macro.1.menu").startsWith("Clicked"), "the strip knob's menu again");
            expect(click("macro.1.menu.unpin").startsWith("Clicked"), "unpin again by its second name");
            panel->frameNow();
            expect(synth->pinOf(0).empty(), "the second pin let go");
        }
        // a free 1 to 4 clicked: pick mode, read_screen's line names it; Escape ends it
        // 0.11.0 (WP34 bundle 4): the free "+" starts pick mode, no longer a notice on how to pin
        for (int k = 1; k <= 4; ++k)
            if (model.knobKind(k) == coolsynth::ui::InterfaceModel::KnobKind::free)
            {
                (void) click("macro." + juce::String(k));
                expect(lineOf("pick mode: knob " + juce::String(k)).isNotEmpty(), "the free + click: pick mode: " + screen());
                (void) click("escape");
                expect(lineOf("pick mode: knob").isEmpty(), "Escape ends pick mode");
                break;
            }
        editor.reset();
    }
};

static McpPinsTests mcpPinsTests;
