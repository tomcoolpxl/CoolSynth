// 0.20.0 (D588, the owner's order: a diode ladder filter type, Accent, Slide): the Diode last in the filter cards' type
// menu with its own knobs and picture; each layer's Accent, Accent Threshold and Slide last in the host's list, on the
// Voices card's second row (Slide under Glide), with their whole names in the hints and the MCP server's names; saved and
// loaded, older projects and sounds opening with them off. Pictures panel-0200-*.png beside the test program. The
// engine's own tests (V3DiodeAccentSlideTests) hear what they do. Processors and editors on the heap, each check in a
// member function of its own (MSVC Debug frames).

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/SparedChoice.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"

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
                expectEquals(coolsynth::parameters::offeredChoices(*type), 9, "the spares after them (1.0)");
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
        expectEquals(patch->getIntAttribute("formatVersion"), 33, "a saved sound: version 33 (0.35.0)");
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
