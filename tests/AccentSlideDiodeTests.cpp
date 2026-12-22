// 0.20.0 (D588, the owner's order: a diode ladder filter type, Accent, Slide): the Diode last in the filter cards' type
// menu with its own knobs and picture; each layer's Accent, Accent Threshold and Slide last in the host's list, on the
// Voices card's second row (Slide under Glide), with their whole names in the hints and the MCP server's names; saved and
// loaded, older projects and sounds opening with them off. Pictures panel-0200-*.png beside the test program. The
// engine's own tests (V3DiodeAccentSlideTests) hear what they do. Processors and editors on the heap, each check in a
// member function of its own (MSVC Debug frames).

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define ASD_TEST_APART __declspec(noinline)
#else
 #define ASD_TEST_APART
#endif

namespace
{
namespace asd
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id) { return synth.getValueTreeState().getParameter(id); }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameterOf(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameterOf(synth, id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1.0f;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** Basic Arp in a panel of the look (1 Ice, 0 Fresh), its first filter the Diode when asked; the Editor view shown,
        or (0.25.0, D604: the closed lid's place) the Editor hidden and the Play view with the Voices lane shown. */
    std::unique_ptr<Opened> open(int look, bool lidOpen, bool diode)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Arp")));
        if (diode)
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(parameterOf(*o->synth, "pA.p1.type")))
                type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(type->choices.indexOf("Diode"))));
        o->synth->getViewState().macrosOpen = true;
        o->synth->getViewState().playOpen = ! lidOpen; // 0.25.0 (D604): the Voices lane is the Play view's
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
            if (view.lidOpen != lidOpen) // 0.32.0 (D647): Play and Editor a pair; a click on the lit Editor keeps it
                (void) o->panel->clickForMcp(lidOpen ? "view.editor" : "view.play");
            if (lidOpen)
                (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
        }
        return o;
    }

    Knob* knobAt(PanelEditor& panel, const juce::String& name) { return dynamic_cast<Knob*>(panel.board().map().find(name)); }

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
        const auto file = folder.getChildFile("panel-0200-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    juce::var request(int id, const juce::String& method, const juce::var& params)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("jsonrpc", "2.0");
        o->setProperty("id", id);
        o->setProperty("method", method);
        o->setProperty("params", params);
        return juce::var(o);
    }

    juce::String firstText(const juce::var& response) { return response["result"]["content"][0]["text"].toString(); }

    const juce::StringArray newIds { "pA.voice.accent", "pA.voice.accentThreshold", "pA.voice.slide",
                                     "pB.voice.accent", "pB.voice.accentThreshold", "pB.voice.slide" };
} // namespace asd
} // namespace

class AccentSlideDiodeTests final : public juce::UnitTest
{
public:
    AccentSlideDiodeTests() : juce::UnitTest("0.20.0: the Diode filter, Accent and Slide", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        settings();
        diodeCard();
        voicesCard();
        saving();
        mcp();
    }

private:
    ASD_TEST_APART void settings()
    {
        beginTest("the six settings by their names, off by default; the Diode last among the filter types");
        auto synth = std::make_unique<SynthAudioProcessor>();
        expectEquals(asd::parameterOf(*synth, "pA.voice.accent")->getName(64), juce::String("A Accent"));
        expectEquals(asd::parameterOf(*synth, "pA.voice.accentThreshold")->getName(64), juce::String("A Accent Threshold"));
        expectEquals(asd::parameterOf(*synth, "pB.voice.slide")->getName(64), juce::String("B Slide"));
        expectEquals(asd::plainOf(*synth, "pA.voice.accent"), 0.0f, "Accent off");
        expectEquals(asd::plainOf(*synth, "pA.voice.accentThreshold"), 100.0f, "the threshold at 100, the TB-303's");
        expectEquals(asd::plainOf(*synth, "pB.voice.slide"), 0.0f, "Slide off");
        for (const auto* id : { "pA.p1.type", "pB.p3.type" })
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(asd::parameterOf(*synth, id)))
            {
                expectEquals(type->choices.size(), 9);
                expectEquals(type->choices[8], juce::String("Diode"), "at the end");
                expectEquals(type->choices[7], juce::String("Comb"), "the Comb where it was");
            }
            else
                expect(false, id);
        // every factory sound plays with them off, but Acid, on its own parts since 0.21.0 (D590): its Accent and
        // Slide in layer A
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            synth->setCurrentProgram(i);
            const bool acid = coolsynth::presets::getFactoryPreset(i).name == "Acid";
            for (const auto& id : asd::newIds)
                if (! id.endsWith("Threshold"))
                {
                    if (acid && id.startsWith("pA.") && (id.endsWith(".accent") || id.endsWith(".slide")))
                        expect(asd::plainOf(*synth, id) > 0.0f, synth->getProgramName(i) + ": " + id + " set");
                    else
                        expectEquals(asd::plainOf(*synth, id), 0.0f, synth->getProgramName(i) + ": " + id);
                }
        }
    }

    ASD_TEST_APART void diodeCard()
    {
        beginTest("the Diode's card: Cutoff, Env, Resonance, Drive; Key Track behind the arrow; its picture drawn");
        auto o = asd::open(1, true, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        juce::StringArray names;
        for (int k = 1; k <= 4; ++k)
            if (auto* knob = asd::knobAt(panel, "card.A.P1.knob." + juce::String(k)))
                names.add(knob->name);
        logMessage("the Diode card's knobs: " + names.joinIntoString(", "));
        expect(names.contains("Cutoff") && names.contains("Resonance"), names.joinIntoString(", "));
        expect(names.contains("Mode"), "0.23.0: its Mode on the card, as the Ladder's: " + names.joinIntoString(", "));
        if (auto* mode = asd::knobAt(panel, "card.A.P1.knob." + juce::String(names.indexOf("Mode") + 1)))
        {
            expect(mode->parameter() != nullptr && mode->parameter()->getParameterID() == "pA.p1.p5", "the Diode's fifth setting");
            if (auto* p = mode->parameter())
            {
                p->setValueNotifyingHost(0.5f); // BP
                expectEquals(p->getCurrentValueAsText(), juce::String("BP"));
                panel.frameNow();
                expect(asd::lineOf(panel, "card.A.P1.knob." + juce::String(names.indexOf("Mode") + 1)).contains("BP"), "read_screen says BP");
                p->setValueNotifyingHost(0.0f);
            }
        }
        expect(asd::lineOf(panel, "card.A.P1").contains("Diode"), asd::lineOf(panel, "card.A.P1"));
        auto* cutoff = asd::knobAt(panel, "card.A.P1.knob.1");
        expect(cutoff != nullptr && cutoff->hint().contains("Cutoff"), cutoff != nullptr ? cutoff->hint() : juce::String("no knob"));
    }

    ASD_TEST_APART void voicesCard()
    {
        // 0.34.0 (D665): the Voices card is the Layer lane's (layer.voices); its first four Mode, Voices, Glide, Bend, its
        // "›" widens it to show Accent, Threshold and Slide after Bend; the old closed.voices.* names lead to its knobs
        beginTest("the Voices card: Accent, Threshold and Slide after Bend in one row (0.29.0; the Layer lane's since 0.34.0); whole names in the hints; set by name");
        auto o = asd::open(1, false, false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        if (o->synth->getInterfaceModel().layerEmpty(1)) // 0.34.0: the Layer lane only with two layers; layer A picked
        {
            const bool editor = o->synth->getViewState().lidOpen;
            board.addLayerB();
            board.showTab(0);
            board.showPair(editor);
            panel.frameNow();
        }
        expect(panel.clickForMcp("layer.voices.grow").startsWith("Clicked"), "the Voices card widened");
        panel.frameNow();
        const auto areaOf = [&board](const juce::String& name)
        {
            auto* c = board.map().find(name);
            return c != nullptr ? board.getLocalArea(c->getParentComponent(), c->getBounds()).toFloat() : juce::Rectangle<float>();
        };
        const auto mode = areaOf("closed.voices.mode"), bend = areaOf("closed.voices.bend");
        const auto accent = areaOf("closed.voices.accent"), threshold = areaOf("closed.voices.threshold"), slide = areaOf("closed.voices.slide");
        expect(! accent.isEmpty() && ! threshold.isEmpty() && ! slide.isEmpty(), "the three knobs in the map");
        // 0.29.0 (the designer's note, item 13): Voices in one row, the knobs 54 apart
        expectWithinAbsoluteError(accent.getCentreX() - bend.getCentreX(), 54.0f, 0.5f, "Accent after Bend");
        expectWithinAbsoluteError(threshold.getCentreX() - accent.getCentreX(), 54.0f, 0.5f, "Threshold after Accent");
        expectWithinAbsoluteError(slide.getCentreX() - threshold.getCentreX(), 54.0f, 0.5f, "Slide after Threshold");
        expectWithinAbsoluteError(slide.getCentreY(), mode.getCentreY(), 0.5f, "on Mode's row");
        expect(asd::lineOf(panel, "layer.voices.knob.6").contains("Threshold = 100"), asd::lineOf(panel, "layer.voices.knob.6"));
        if (auto* k = asd::knobAt(panel, "closed.voices.threshold"))
        {
            expect(k->hint().contains("Threshold: 100"), k->hint());
            expect(k->idle(), "idle while Accent is 0: " + k->idleWords());
        }
        expect(panel.clickForMcp("closed.voices.slide", 0.5).startsWith("Clicked"));
        expect(asd::plainOf(*o->synth, "pA.voice.slide") > 0.0f, "Slide set");
        expect(panel.clickForMcp("closed.voices.accent", 1.0).startsWith("Clicked"));
        expectEquals(asd::plainOf(*o->synth, "pA.voice.accent"), 1.0f, "Accent to its most");
        panel.frameNow();
        if (auto* k = asd::knobAt(panel, "closed.voices.threshold"))
            expect(! k->idle(), "the threshold in use once Accent is up");
    }

    ASD_TEST_APART void saving()
    {
        beginTest("a project and a saved sound keep them; older ones open with them off, no notice");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, asd::soundNamed("Basic Arp")));
        asd::setPlain(*source, "pA.voice.accent", 0.6f);
        asd::setPlain(*source, "pA.voice.accentThreshold", 90.0f);
        asd::setPlain(*source, "pB.voice.slide", 60.0f);
        const auto saved = asd::stateOf(*source);
        auto opened = std::make_unique<SynthAudioProcessor>();
        opened->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        expect(opened->takeStateNotice().isEmpty());
        expectWithinAbsoluteError(asd::plainOf(*opened, "pA.voice.accent"), 0.6f, 1.0e-4f);
        expectEquals(asd::plainOf(*opened, "pA.voice.accentThreshold"), 90.0f);
        expectWithinAbsoluteError(asd::plainOf(*opened, "pB.voice.slide"), 60.0f, 0.01f);

        auto patch = coolsynth::presets::createWrappedPatchXml(*source->createParameterStateXml(), source->getParameterStateTypeName());
        expectEquals(patch->getIntAttribute("formatVersion"), 32, "a saved sound: version 32 (0.34.0)");
        const auto parsed = coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName());
        auto reader = std::make_unique<SynthAudioProcessor>();
        if (parsed.parameterStateXml != nullptr)
            expect(reader->applyParameterStateXml(*parsed.parameterStateXml), "applied");
        expectWithinAbsoluteError(asd::plainOf(*reader, "pB.voice.slide"), 60.0f, 0.01f, "the sound's Slide");

        // a 0.19.0 project: without the six, version 24
        auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
        auto* parameters = xml != nullptr ? xml->getChildByName(source->getParameterStateTypeName()) : nullptr;
        expect(parameters != nullptr);
        if (parameters == nullptr)
            return;
        for (bool again = true; again;)
        {
            again = false;
            for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                if (asd::newIds.contains(child->getStringAttribute("id")))
                {
                    parameters->removeChildElement(child, true);
                    again = true;
                    break;
                }
        }
        xml->setAttribute("formatVersion", 24);
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
        auto older = std::make_unique<SynthAudioProcessor>();
        asd::setPlain(*older, "pA.voice.accent", 1.0f);
        asd::setPlain(*older, "pB.voice.slide", 100.0f);
        older->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expect(older->takeStateNotice().isEmpty() && ! older->keepsRefusedState(), "a 0.19.0 project opens");
        expectEquals(asd::plainOf(*older, "pA.voice.accent"), 0.0f, "Accent off");
        expectEquals(asd::plainOf(*older, "pA.voice.accentThreshold"), 100.0f, "the threshold at 100");
        expectEquals(asd::plainOf(*older, "pB.voice.slide"), 0.0f, "Slide off");
    }

    ASD_TEST_APART void mcp()
    {
        beginTest("the MCP server: list_parameters names them, set_values sets them by their words");
        auto synth = std::make_unique<SynthAudioProcessor>();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, nullptr, nullptr), nullptr);
        const auto listed = asd::firstText(server.handleMessage(asd::request(1, "tools/call", juce::JSON::parse(R"({"name":"list_parameters","arguments":{"prefix":"pA.voice."}})"))));
        for (const auto* id : { "pA.voice.accent |", "pA.voice.accentThreshold |", "pA.voice.slide |" })
            expect(listed.contains(id), listed);
        const auto set = asd::firstText(server.handleMessage(asd::request(2, "tools/call",
            juce::JSON::parse(R"({"name":"set_values","arguments":{"values":{"pB.voice.accent":"50 %","pB.voice.slide":"60 ms","pA.p2.type":"Diode"}}})"))));
        expect(set.contains("pB.voice.accent = 50"), set);
        expectWithinAbsoluteError(asd::plainOf(*synth, "pB.voice.slide"), 60.0f, 0.5f, set);
        expectEquals(asd::plainOf(*synth, "pA.p2.type"), 8.0f, set);
    }
};

static AccentSlideDiodeTests accentSlideDiodeTests;

class AccentSlideDiodeSnapshotTests final : public juce::UnitTest
{
public:
    AccentSlideDiodeSnapshotTests() : juce::UnitTest("PanelSnapshot (0.20.0): the Diode card and the Voices card", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    ASD_TEST_APART void pictures(int look)
    {
        beginTest(juce::String("panel-0200-diode, -diode-unfolded, -voices") + (look == 0 ? " (Fresh)" : " (Ice)"));
        {
            auto o = asd::open(look, true, true);
            if (o->panel == nullptr)
                return;
            asd::setPlain(*o->synth, "pA.p1.p2", 0.8f);
            asd::savePicture(*this, *o->panel, "diode", look);
            (void) o->panel->clickForMcp("card.A.P1.grow");
            asd::savePicture(*this, *o->panel, "diode-unfolded", look);
        }
        auto o = asd::open(look, false, false);
        if (o->panel == nullptr)
            return;
        asd::setPlain(*o->synth, "pA.voice.accent", 0.75f);
        asd::setPlain(*o->synth, "pA.voice.slide", 60.0f);
        asd::savePicture(*this, *o->panel, "voices", look);
    }
};

static AccentSlideDiodeSnapshotTests accentSlideDiodeSnapshotTests;
