// 0.28.0 (D627, D630): End on the Sample card. Each source slot's End (pX.gN.end, 0 to 100 %, 100 % by default), six host
// parameters at the very end of the host's list; a destination for each source in the Matrix's list, after the rest;
// sounds saved before it load with End at 100 % and play bit for bit, at Quality Standard and High; the card's knobs
// Sample, Start, End, Loop; End's mark on the card's screen; when End rests (not a Sample, Slices on, a folder's Kit);
// the MCP's set_values, list_parameters and read_screen. Pictures panel-0280-*.png beside the test program. The
// engine's own tests (V3SampleTests, V3NoClickTests) hear the stop itself. Processors and editors on the heap, each
// check in a member function of its own (MSVC Debug frames). No test writes the computer's settings or Documents.

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/UserLibrary.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define SE_TEST_APART __declspec(noinline)
#else
 #define SE_TEST_APART
#endif

namespace
{
namespace se
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;

    constexpr double kRate = 48000.0;
    constexpr int kBlock = 256;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id) { return synth.getValueTreeState().getParameter(id); }

    void setText(SynthAudioProcessor& synth, const juce::String& id, const juce::String& text)
    {
        if (auto* p = parameterOf(synth, id))
            p->setValueNotifyingHost(p->getValueForText(text));
    }

    juce::String textOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->getCurrentValueAsText() : juce::String("(none)");
    }

    std::unique_ptr<SynthAudioProcessor> preparedEmpty(bool high)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setHighQuality(high);
        synth->setPlayConfigDetails(0, 2, kRate, kBlock);
        synth->prepareToPlay(kRate, kBlock);
        synth->ignoreLoadForTesting(true);
        return synth;
    }

    /** Both channels, interleaved: a low note, a chord note over it, a loud high one, then their tails. */
    std::vector<float> play(SynthAudioProcessor& synth, double seconds = 2.0)
    {
        std::vector<float> out;
        juce::AudioBuffer<float> buffer(2, kBlock);
        juce::MidiBuffer midi;
        const int blocks = static_cast<int>(seconds * kRate / kBlock);
        const auto at = [](double s) { return static_cast<int>(s * kRate / kBlock); };
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            if (b == 1)
                midi.addEvent(juce::MidiMessage::noteOn(1, 48, static_cast<juce::uint8>(100)), 0);
            if (b == at(0.2))
                midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(80)), 0);
            if (b == at(0.6))
                midi.addEvent(juce::MidiMessage::noteOn(1, 67, static_cast<juce::uint8>(120)), 0);
            if (b == at(1.0))
                for (const int n : { 48, 60, 67 })
                    midi.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            buffer.clear();
            synth.processBlock(buffer, midi);
            for (int i = 0; i < kBlock; ++i)
            {
                out.push_back(buffer.getSample(0, i));
                out.push_back(buffer.getSample(1, i));
            }
        }
        return out;
    }

    double rmsDb(const std::vector<float>& x, std::size_t from, std::size_t to)
    {
        double sum = 0.0;
        to = std::min(to, x.size());
        for (std::size_t i = from; i < to; ++i)
            sum += static_cast<double>(x[i]) * x[i];
        return 10.0 * std::log10(sum / static_cast<double>(std::max<std::size_t>(1, to - from)) + 1.0e-20);
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    /** The state as 0.27.0 wrote it: version 28, no End. Returns how many End settings it took out. */
    int asBefore(juce::MemoryBlock& block, const juce::String& stateType)
    {
        auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        if (root == nullptr)
            return -1;
        root->setAttribute("formatVersion", 28);
        int taken = 0;
        if (auto* parameters = root->getChildByName(stateType))
        {
            std::vector<juce::XmlElement*> gone;
            for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                if (child->getStringAttribute("id").endsWith(".end"))
                    gone.push_back(child);
            for (auto* g : gone)
                parameters->removeChildElement(g, true);
            taken = static_cast<int>(gone.size());
        }
        block.reset();
        juce::AudioProcessor::copyXmlToBinary(*root, block);
        return taken;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the Editor view shown on layer A. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Sample")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->rememberHighQuality = [](bool) {}; // nothing to this computer's settings
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = true;
        o->synth->getViewState().playOpen = false;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
        }
        return o;
    }

    /** The card's knobs in their order, each its name in the map and the parameter it sets. */
    std::vector<std::pair<juce::String, juce::String>> cardKnobs(PanelEditor& panel, const juce::String& card)
    {
        std::vector<std::pair<juce::String, juce::String>> knobs;
        for (int i = 1; i <= 12; ++i)
        {
            const auto name = card + ".knob." + juce::String(i);
            if (auto* k = dynamic_cast<Knob*>(panel.board().map().find(name)); k != nullptr && k->parameter() != nullptr)
                knobs.push_back({ name, k->parameter()->getParameterID() });
        }
        return knobs;
    }

    juce::String lineOf(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(not in the map)";
    }

    void savePicture(juce::UnitTest& t, PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0280-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    juce::String callTool(coolsynth::mcp::Server& server, const juce::String& name, juce::DynamicObject* args)
    {
        auto* params = new juce::DynamicObject();
        params->setProperty("name", name);
        params->setProperty("arguments", juce::var(args));
        auto* message = new juce::DynamicObject();
        message->setProperty("jsonrpc", "2.0");
        message->setProperty("id", 1);
        message->setProperty("method", "tools/call");
        message->setProperty("params", juce::var(params));
        const auto reply = server.handleMessage(juce::var(message));
        return reply["result"]["content"][0]["text"].toString();
    }

    void writeWav(const juce::File& file, double hz, double seconds)
    {
        file.deleteFile();
        (void) file.getParentDirectory().createDirectory();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions {}.withSampleRate(kRate).withNumChannels(1).withBitsPerSample(24));
        const int n = static_cast<int>(seconds * kRate);
        juce::AudioBuffer<float> buffer(1, n);
        for (int i = 0; i < n; ++i)
            buffer.setSample(0, i, static_cast<float>(0.3 * std::sin(2.0 * juce::MathConstants<double>::pi * hz * i / kRate)));
        writer->writeFromAudioSampleBuffer(buffer, 0, n);
    }
}
}

class SampleEndTests final : public juce::UnitTest
{
public:
    SampleEndTests() : juce::UnitTest("0.28.0: End on the Sample card", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        hostList();
        destinations();
        oldSounds();
        modulated();
        restingWhen();
        onTheCard();
        throughTheMcp();
    }

private:
    SE_TEST_APART void hostList()
    {
        beginTest("End's six settings at the very end of the host's list, after the followers, 100 % by default");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const auto& all = synth->getParameters();
        juce::StringArray last;
        for (int i = all.size() - 6; i < all.size(); ++i)
            if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(all[i]))
                last.add(p->paramID);
        expectEquals(last.joinIntoString(" "), juce::String("pA.g1.end pA.g2.end pA.g3.end pB.g1.end pB.g2.end pB.g3.end"));
        if (auto* before = dynamic_cast<juce::AudioProcessorParameterWithID*>(all[all.size() - 7]))
            expectEquals(before->paramID, juce::String("pB.follow.gain"), "after 0.27.0's last");
        for (const char* id : { "pA.g1.end", "pB.g3.end" })
        {
            auto* p = se::parameterOf(*synth, id);
            expect(p != nullptr, id);
            if (p == nullptr)
                continue;
            expectEquals(p->getCurrentValueAsText(), juce::String("100 %"), "100 % by default");
            expectWithinAbsoluteError(p->getDefaultValue(), 1.0f, 1.0e-6f);
            expectEquals(se::pv::settingNameOf(*p), juce::String("End"), "named End on the card");
        }
        expectEquals(se::parameterOf(*synth, "pA.g1.end")->getName(100), juce::String("A Source 1 End"));
        expectEquals(se::parameterOf(*synth, "pB.g2.end")->getName(100), juce::String("B Source 2 End"));
        se::setText(*synth, "pA.g2.end", "60 %");
        expectEquals(se::textOf(*synth, "pA.g2.end"), juce::String("60 %"), "a typed value reads back");
        expectWithinAbsoluteError(se::parameterOf(*synth, "pA.g2.end")->getValue(), 0.6f, 0.003f);
    }

    SE_TEST_APART void destinations()
    {
        beginTest("G1 End, G2 End and G3 End in the Matrix's destinations after the rest; a routing reaches End");
        const auto& names = coolsynth::parameters::v3::modDestinationNames();
        expect(names.size() >= 5);
        expectEquals(names.joinIntoString("|", names.size() - 5), juce::String("Voices Accent|Voices Slide|Source 1 End|Source 2 End|Source 3 End")); // 0.31.0: the panel's words
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, se::soundNamed("Basic Sample")));
        const int row = synth->getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::ModSource::velocity), "pA.g1.end", -0.5f);
        expect(row >= 0, "a free matrix row takes End");
        bool found = false;
        for (int m = 1; m <= 24 && ! found; ++m)
            found = se::textOf(*synth, "pA.mod" + juce::String(m) + ".dst") == "Source 1 End"; // 0.31.0: the panel's words
        expect(found, "a row's Destination reads G1 End");
        expect(! synth->getModRoutings().movers("pA.g1.end").empty(), "a routing moves A G1 End");
    }

    SE_TEST_APART void oldSounds()
    {
        // the hard requirement (D627): a sound saved before End plays as it did. Factory sounds with a Sample source,
        // and three a player might have saved with Start, Reverse, Loop off and on and the loop points moved. Each is
        // saved, End taken out of the state and its version set to 0.27.0's, loaded in a fresh processor and played
        // against the same sound as saved now
        struct Case
        {
            const char* label;
            const char* sound;
            std::vector<std::pair<const char*, const char*>> settings;
        };
        const std::vector<Case> cases {
            { "Basic Sample", "Basic Sample", {} },
            { "Cartridge Balafon (Loop off)", "Cartridge Balafon", {} },
            { "Mallet Clocks (both layers)", "Mallet Clocks", {} },
            { "Granular Sky (Sample third)", "Granular Sky", {} },
            { "Violins", "Violins", {} },
            { "Glockenspiel", "Glockenspiel", {} },
            { "Start 30 %, Reverse, Loop off", "Basic Sample", { { "pA.g1.p2", "30 %" }, { "pA.g1.p7", "On" }, { "pA.g1.p3", "Off" } } },
            { "loop points moved", "Cello Undertow", { { "pA.g1.p2", "10 %" }, { "pA.g1.p4", "30 %" }, { "pA.g1.p5", "60 %" }, { "pA.g1.p6", "40 %" } } },
            { "Loop on, Reverse", "Basic Sample", { { "pA.g1.p7", "On" }, { "pA.g1.p4", "20 %" }, { "pA.g1.p5", "40 %" } } },
        };
        for (const bool high : { false, true })
            for (const auto& c : cases)
            {
                beginTest(juce::String("a sound from before End plays bit for bit at ") + (high ? "High: " : "Standard: ") + c.label);
                expect(se::soundNamed(c.sound) >= 0, c.sound);
                juce::MemoryBlock saved;
                {
                    auto maker = std::make_unique<SynthAudioProcessor>();
                    maker->setCurrentProgram(juce::jmax(0, se::soundNamed(c.sound)));
                    for (const auto& [id, text] : c.settings)
                        se::setText(*maker, id, text);
                    saved = se::stateOf(*maker);
                }
                auto now = se::preparedEmpty(high);
                auto old = saved;
                expectEquals(se::asBefore(old, now->getParameterStateTypeName()), 6, "its six End taken out");

                now->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
                auto before = se::preparedEmpty(high);
                se::setText(*before, "pA.g1.end", "20 %"); // changed first: the load must set it back
                before->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
                expect(before->takeStateNotice().isEmpty(), "no notice");
                for (const char* id : { "pA.g1.end", "pA.g2.end", "pA.g3.end", "pB.g1.end", "pB.g2.end", "pB.g3.end" })
                    expectEquals(se::textOf(*before, id), juce::String("100 %"), juce::String(id) + " at 100 %");
                expect(now->loadSampledInstrumentsNow() && before->loadSampledInstrumentsNow(), "its instruments read");
                const auto a = se::play(*now);
                const auto b = se::play(*before);
                int differ = 0;
                for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
                    differ += a[i] != b[i] ? 1 : 0;
                const double level = se::rmsDb(a, 0, a.size());
                logMessage(juce::String(c.label) + (high ? " (High)" : " (Standard)") + ": " + juce::String(level, 1) + " dB, "
                           + juce::String(differ) + " samples differ");
                expect(level > -70.0, "it sounds");
                expectEquals(differ, 0, "bit for bit");
            }
    }

    SE_TEST_APART void modulated()
    {
        beginTest("End 0 % stops a one-shot early; velocity routed to End lets it play on");
        std::vector<float> renders[2];
        for (const bool routed : { false, true })
        {
            auto synth = se::preparedEmpty(false);
            synth->setCurrentProgram(juce::jmax(0, se::soundNamed("Basic Sample")));
            se::setText(*synth, "pA.g1.p3", "Off");
            se::setText(*synth, "pA.g1.end", "0 %"); // its least: 1 % of the recording, at least 10 ms
            if (routed)
                expect(synth->getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::ModSource::velocity), "pA.g1.end", 1.0f) >= 0);
            expect(synth->loadSampledInstrumentsNow());
            renders[routed ? 1 : 0] = se::play(*synth, 1.0);
        }
        // 0.9 to 0.99 s, the three notes held: stopped at End without the routing, still sounding with it
        const auto from = static_cast<std::size_t>(0.9 * se::kRate) * 2, to = static_cast<std::size_t>(0.99 * se::kRate) * 2;
        const double stopped = se::rmsDb(renders[0], from, to), playing = se::rmsDb(renders[1], from, to);
        logMessage("0.9 to 0.99 s: End 0 % " + juce::String(stopped, 1) + " dB, routed " + juce::String(playing, 1) + " dB");
        expect(playing > stopped + 30.0, "the routing moves End");
    }

    SE_TEST_APART void restingWhen()
    {
        beginTest("End rests on a slice and a kit's file, with the step that wakes it; on one file it plays");
        const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth sample end test");
        (void) root.deleteRecursively();
        const auto mine = root.getChildFile("My Samples");
        se::writeWav(mine.getChildFile("Hum.wav"), 220.0, 1.0);
        se::writeWav(mine.getChildFile("Kit").getChildFile("Kick.wav"), 60.0, 0.3);
        se::writeWav(mine.getChildFile("Kit").getChildFile("Snare.wav"), 200.0, 0.3);
        coolsynth::synth::v3::UserLibrary::instance().setFolder(mine, root.getChildFile("User"));
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(juce::jmax(0, se::soundNamed("Basic Sample")));
            auto& model = synth->getInterfaceModel();
            expect(! model.idleOf("pA.g1.end").idle(), "a built-in instrument: End plays");
            synth->setUserFile(0, 1, "Hum.wav");
            expect(! model.idleOf("pA.g1.end").idle(), "one file: End plays");
            se::setText(*synth, "pA.g1.p9", "Equal");
            const auto sliced = model.idleOf("pA.g1.end");
            expect(sliced.idle() && sliced.words().contains("Slices"), "Slices on: " + sliced.words());
            se::setText(*synth, "pA.g1.p9", "Off");
            synth->setUserFile(0, 1, "Kit");
            se::setText(*synth, "pA.g1.files", "Kit");
            const auto kit = model.idleOf("pA.g1.end");
            expect(kit.idle() && kit.words().contains("Kit"), "a folder's Kit: " + kit.words());
            se::setText(*synth, "pA.g1.files", "Round Robin");
            expect(! model.idleOf("pA.g1.end").idle(), "a folder's Round Robin: End plays");
            synth->setUserFile(0, 1, {});
        }
        coolsynth::synth::v3::UserLibrary::instance().setFolder(juce::File());
        (void) root.deleteRecursively();
    }

    SE_TEST_APART void onTheCard()
    {
        beginTest("the Sample card: Sample, Start, End, Loop; End's mark on its screen");
        auto o = se::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        const auto knobs = se::cardKnobs(panel, "card.A.G1");
        juce::StringArray ids;
        for (const auto& k : knobs)
            ids.add(k.second);
        logMessage("card.A.G1's knobs: " + ids.joinIntoString(", "));
        const int start = ids.indexOf("pA.g1.p2"), end = ids.indexOf("pA.g1.end"), loop = ids.indexOf("pA.g1.p3");
        expect(start >= 0 && end == start + 1 && loop == end + 1, "End directly after Start, Loop after it");
        // the screen: End moved, its line moves
        namespace screens = coolsynth::panel::screens;
        auto& rack = panel.board().rack();
        (void) screens::waitForReads(10000);
        panel.frameNow();
        const auto atFull = rack.screenOf(0, 0);
        se::setText(*o->synth, "pA.g1.end", "60 %");
        panel.frameNow();
        const auto atSixty = rack.screenOf(0, 0);
        logMessage("the screen at End 100 %: " + atFull.line.getBounds().toString() + ", at 60 %: " + atSixty.line.getBounds().toString());
        expect(atFull.drawn && atSixty.drawn, "drawn");
        expect(! (atFull.line == atSixty.line), "End's mark moves with End");
        if (end >= 0)
            expect(se::lineOf(panel, knobs[static_cast<std::size_t>(end)].first).contains("60 %"), se::lineOf(panel, knobs[static_cast<std::size_t>(end)].first));
    }

    SE_TEST_APART void throughTheMcp()
    {
        beginTest("MCP: set_values sets End, list_parameters lists it, read_screen shows it on the card, get_sound names it");
        auto o = se::open(1);
        if (o->panel == nullptr)
            return;
        juce::Component* shown = o->editor.get();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*o->synth, [shown] { return shown; }, nullptr), nullptr);
        auto* values = new juce::DynamicObject();
        values->setProperty("pA.g1.end", "70 %");
        auto* args = new juce::DynamicObject();
        args->setProperty("values", juce::var(values));
        const auto set = se::callTool(server, "set_values", args);
        expect(set.contains("pA.g1.end = 70 %"), set);
        expectEquals(se::textOf(*o->synth, "pA.g1.end"), juce::String("70 %"));

        auto* listArgs = new juce::DynamicObject();
        listArgs->setProperty("prefix", "pA.g1.end");
        const auto listed = se::callTool(server, "list_parameters", listArgs);
        expect(listed.contains("pA.g1.end | End | 70 % | in a DAW: A Source 1 End"), listed);

        o->panel->frameNow();
        const auto screen = se::callTool(server, "read_screen", new juce::DynamicObject());
        const auto knobs = se::cardKnobs(*o->panel, "card.A.G1");
        juce::String endName;
        for (const auto& k : knobs)
            if (k.second == "pA.g1.end")
                endName = k.first;
        expect(endName.isNotEmpty(), "End's knob on the card");
        expect(screen.contains("  " + endName + ": "), "read_screen lists " + endName);
        expect(screen.contains("70 %"), "with its value");

        se::setText(*o->synth, "pA.g2.type", "VA");
        const auto sound = se::callTool(server, "get_sound", new juce::DynamicObject());
        expect(sound.contains("pA.g1.end") && sound.contains("pA.g2.p1"), "get_sound names End on the Sample");
        expect(! sound.contains("pA.g2.end"), "and on no other source: not the VA's");
    }
};

static SampleEndTests sampleEndTests;

class SampleEndSnapshotTests final : public juce::UnitTest
{
public:
    SampleEndSnapshotTests() : juce::UnitTest("PanelSnapshot (0.28.0): End on the Sample card", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    SE_TEST_APART void pictures(int look)
    {
        beginTest(juce::String("panel-0280-sample-end-loop-off, -loop-on") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto o = se::open(look);
        if (o->panel == nullptr)
            return;
        se::setText(*o->synth, "pA.g1.end", "60 %");
        se::setText(*o->synth, "pA.g1.p3", "Off");
        (void) coolsynth::panel::screens::waitForReads(10000);
        se::savePicture(*this, *o->panel, "sample-end-loop-off", look);
        se::setText(*o->synth, "pA.g1.p3", "On");
        se::setText(*o->synth, "pA.g1.p4", "20 %");
        se::setText(*o->synth, "pA.g1.p5", "50 %");
        (void) coolsynth::panel::screens::waitForReads(10000);
        se::savePicture(*this, *o->panel, "sample-end-loop-on", look);
    }
};

static SampleEndSnapshotTests sampleEndSnapshotTests;
