// The app's MCP server (D225): the protocol's handshake and tools as Claude Code uses them, on a real processor, and a
// real request over a socket on this computer.

#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "mcp/CoolSynthTools.h"
#include "interface/InterfaceModel.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/panel/Board.h"
#include "plugin/SynthAudioProcessor.h"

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
                                        "list_files", "set_file", "play", "panel", "screenshot", "read_log", "read_screen", "click" })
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

            // the sound's 8 macros and the two Own arp switches (D380)
            const auto turned = firstText(server.handleMessage(request(14, "tools/call",
                json(R"({"name":"set_values","arguments":{"values":{"macro7":"30 %","pB.ownArp":"On"}}})"))));
            expect(turned.contains("macro7 = 30 %") && turned.contains("pB.ownArp = On"), turned);
            const auto again = json(firstText(server.handleMessage(request(15, "tools/call", json(R"({"name":"get_sound","arguments":{}})")))));
            expectEquals(again["macros"].size(), 8, "8 macros");
            expectEquals(again["macros"][6]["id"].toString(), juce::String("macro7"));
            expectEquals(again["macros"][6]["value"].toString(), juce::String("30 %"));
            expectEquals(again["macros"][0]["name"].toString(), synth->macroNames()[0]);
            expectEquals(again["layers"][0]["ownArp"].toString(), juce::String("Off"));

            // the pads do nothing in CoolSynth, the MiniLab's too (D406): the panel tool says so and moves nothing
            const auto revision = synth->getInterfaceModel().revision();
            const auto pad = server.handleMessage(request(16, "tools/call",
                json(R"({"name":"panel","arguments":{"control":"pad","number":2,"action":"press"}})")));
            expect(static_cast<bool>(pad["result"]["isError"]) && firstText(pad).contains("do nothing"), firstText(pad));
            expectEquals(synth->getInterfaceModel().revision(), revision, "the model untouched");
            expectEquals(again["layers"][1]["ownArp"].toString(), juce::String("On"));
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

            // the keys' fold arrow folds the keys, and the panel's height follows ViewState
            const int tall = editor->getHeight();
            expect(firstText(call(R"({"name":"click","arguments":{"name":"keys.fold"}})")).startsWith("Clicked keys.fold"));
            expect(synth->getViewState().keysFolded);
            expectEquals(panel->board().getHeight(), synth->getViewState().designHeight());
            expectEquals(panel->board().getHeight(), 546, "614 less the keys' 68");
            expectEquals(editor->getHeight(), juce::roundToInt(static_cast<double>(tall) * 546 / 614), "the window keeps its scale");
            (void) call(R"({"name":"click","arguments":{"name":"keys.fold"}})");
            expect(! synth->getViewState().keysFolded);
            expectEquals(editor->getHeight(), tall);

            // Preferences through the MCP: its buttons named while it shows, the theme switched, the card closed by name
            // and by 'escape'
            expect(firstText(call(R"({"name":"click","arguments":{"name":"prefs"}})")).startsWith("Clicked prefs"));
            auto prefsScreen = readScreen();
            for (const char* name : { "prefs.close", "prefs.theme.graphite", "prefs.theme.silver", "prefs.valueArcs.on", "prefs.valueArcs.off",
                                      "prefs.keyboard.25", "prefs.multicore.auto", "prefs.velocity.soft", "prefs.controller" })
                expect(prefsScreen.contains("  " + juce::String(name) + ": "), juce::String("read_screen lacks ") + name);
            expect(prefsScreen.contains("Not clicked through here"));
            const auto stripGraphite = call(R"({"name":"screenshot","arguments":{"area":"playStrip","zoom":1}})")["result"]["content"][0]["data"].toString();
            expect(firstText(call(R"({"name":"click","arguments":{"name":"prefs.theme.silver"}})")).startsWith("Clicked prefs.theme.silver"));
            expectEquals(synth->panelTheme(), 1);
            expect(readScreen().upToFirstOccurrenceOf("\n", false, false).contains("silver"), "the first line says silver");
            expect(readScreen().contains("prefs.theme.silver: button, Silver (chosen)"));
            const auto stripSilver = call(R"({"name":"screenshot","arguments":{"area":"playStrip","zoom":1}})")["result"]["content"][0]["data"].toString();
            expect(stripSilver != stripGraphite, "the Play strip pictured in silver");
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
        }
    }
};

static McpServerTests mcpServerTests;
