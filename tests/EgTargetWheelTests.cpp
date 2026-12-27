// 0.19.0 (D582, the owner's "do the sound thing"): the designer's two parts that waited for the engine. The EG card's
// Target (pX.voice.env2Target: Cutoff, Pitch, Cutoff + Pitch since 0.31.0), what EG int moves, an upright switch of three stops in his
// place, fourth on the card; and the Wheel on Layer LFO 1's settings card (pX.voice.wheelToGlfo1, 0 to 100 %), last,
// as on his card. The Matrix's fixed row, the MCP server's tools, and saving and loading with and without them.
// The engine's own tests (V3VoiceTests, V3PartTests) hear what they do. Processors on the heap, each check in a
// member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>

#include "interface/ModRoutings.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Voice.h"

#if JUCE_MSVC
 #define EGTW_TEST_APART __declspec(noinline)
#else
 #define EGTW_TEST_APART
#endif

namespace
{
namespace egtw
{
    namespace pv = coolsynth::parameters::v3;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::AudioParameterChoice* targetOf(SynthAudioProcessor& synth, pv::Part part = pv::Part::a)
    {
        return dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(pv::voiceParameterId(part, "env2Target")));
    }

    juce::RangedAudioParameter* wheelOf(SynthAudioProcessor& synth, pv::Part part = pv::Part::a)
    {
        return synth.getValueTreeState().getParameter(pv::voiceParameterId(part, "wheelToGlfo1"));
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    std::unique_ptr<juce::XmlElement> xmlOf(const juce::MemoryBlock& block)
    {
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    juce::MemoryBlock blockOf(const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        return block;
    }

    /** Takes the four new settings out of a parameter state, as 0.18.x saved it; how many went. */
    int withoutNewSettings(juce::XmlElement& parameters)
    {
        static const juce::StringArray ids { "pA.voice.env2Target", "pB.voice.env2Target", "pA.voice.wheelToGlfo1", "pB.voice.wheelToGlfo1" };
        int gone = 0;
        for (bool again = true; again;)
        {
            again = false;
            for (auto* child : parameters.getChildWithTagNameIterator("PARAM"))
                if (ids.contains(child->getStringAttribute("id")))
                {
                    parameters.removeChildElement(child, true);
                    ++gone;
                    again = true;
                    break;
                }
        }
        return gone;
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
} // namespace egtw
} // namespace

// ---- The Wheel on Layer LFO 1 ---------------------------------------------------------------------------------------------

class LayerLfoWheelTests final : public juce::UnitTest
{
public:
    LayerLfoWheelTests() : juce::UnitTest("0.19.0: the Wheel on Layer LFO 1's settings card", "Interface") {}

    void runTest() override
    {
        matrixRow();
    }

private:
    EGTW_TEST_APART void matrixRow()
    {
        beginTest("the Matrix lists wheel to Layer LFO 1's depth, at 0 too since 0.22.0; its amount is the setting");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, egtw::soundNamed("Basic Arp")));
        auto routings = std::make_unique<coolsynth::ui::ModRoutings>(*synth);
        auto* wheel = egtw::wheelOf(*synth);
        if (wheel == nullptr)
            return;
        const int wheelSource = static_cast<int>(coolsynth::synth::v3::ModSource::wheel);
        const auto rowOf = [&]() -> std::optional<coolsynth::ui::RoutingRow>
        {
            for (const auto& r : routings->rows())
                if (r.kind == coolsynth::ui::RoutingRow::Kind::builtIn && r.layer == 0 && r.source == wheelSource && r.targetType == "Layer LFO 1")
                    return r;
            return std::nullopt;
        };
        const auto before = routings->rows().size();
        expect(rowOf().has_value() && std::abs(rowOf()->amount) < 1.0e-6f, "listed at 0 too (0.22.0), so it can be found");
        wheel->setValueNotifyingHost(0.5f);
        const auto r = rowOf();
        expect(r.has_value() && std::abs(r->amount - 0.5f) < 1.0e-3f && r->targetName.contains("Layer LFO 1"), "a fixed row at 50 %");
        expectEquals(static_cast<int>(routings->rows().size()), static_cast<int>(before), "the same row, no new one");
        if (r.has_value())
        {
            routings->setAmount(*r, 0.25f); // the Matrix's bar on the row writes the setting
            expectWithinAbsoluteError(wheel->getValue(), 0.25f, 1.0e-3f, "its amount the setting");
            expectWithinAbsoluteError(egtw::wheelOf(*synth, egtw::pv::Part::b)->getValue(), 0.0f, 1.0e-6f, "B's untouched");
        }
        wheel->setValueNotifyingHost(0.0f);
        expect(rowOf().has_value(), "still listed at 0");
    }
};

static LayerLfoWheelTests layerLfoWheelTests;

// ---- Saving, loading, the MCP server ---------------------------------------------------------------------------------------

class EgTargetWheelStateTests final : public juce::UnitTest
{
public:
    EgTargetWheelStateTests() : juce::UnitTest("0.19.0: EG Target and Wheel saved, loaded, older sounds at their defaults; the MCP server", "Parameters") {}

    void runTest() override
    {
        roundTrip();
        olderProject();
        factorySounds();
        mcp();
    }

private:
    EGTW_TEST_APART void roundTrip()
    {
        beginTest("a project with Target and Wheel set opens with them; a saved sound keeps them");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, egtw::soundNamed("Laser Lead")));
        auto* target = egtw::targetOf(*source, egtw::pv::Part::b);
        auto* wheel = egtw::wheelOf(*source);
        expect(target != nullptr && wheel != nullptr);
        if (target == nullptr || wheel == nullptr)
            return;
        target->setValueNotifyingHost(target->convertTo0to1(2.0f));
        wheel->setValueNotifyingHost(0.6f);
        const auto saved = egtw::stateOf(*source);
        expectEquals(egtw::xmlOf(saved)->getIntAttribute("formatVersion"), 34, "this version's (0.35.0)");
        auto opened = std::make_unique<SynthAudioProcessor>();
        opened->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        expect(opened->takeStateNotice().isEmpty(), "no notice");
        expectEquals(egtw::targetOf(*opened, egtw::pv::Part::b)->getIndex(), 2, "B's Target: Cutoff + Pitch");
        expectWithinAbsoluteError(egtw::wheelOf(*opened)->getValue(), 0.6f, 1.0e-5f, "A's Wheel: 60 %");
        expectEquals(egtw::targetOf(*opened)->getIndex(), 0, "A's Target: Cutoff");
        auto patch = coolsynth::presets::createWrappedPatchXml(*source->createParameterStateXml(), source->getParameterStateTypeName());
        expectEquals(patch->getIntAttribute("formatVersion"), 33, "a saved sound: version 33 (0.35.0)");
        const auto parsed = coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName());
        expect(parsed.succeeded() && parsed.parameterStateXml != nullptr, "read back");
        auto reader = std::make_unique<SynthAudioProcessor>();
        if (parsed.parameterStateXml != nullptr)
            expect(reader->applyParameterStateXml(*parsed.parameterStateXml), "applied");
        expectEquals(egtw::targetOf(*reader, egtw::pv::Part::b)->getIndex(), 2, "the sound's Target");
        expectWithinAbsoluteError(egtw::wheelOf(*reader)->getValue(), 0.6f, 1.0e-5f, "the sound's Wheel");
    }

    EGTW_TEST_APART void olderProject()
    {
        beginTest("a 0.18.x project and saved sound without them open with Cutoff and 0 %, no notice; the rest as saved");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, egtw::soundNamed("Sync Lead")));
        auto xml = egtw::xmlOf(egtw::stateOf(*source));
        auto* parameters = xml != nullptr ? xml->getChildByName(source->getParameterStateTypeName()) : nullptr;
        expect(parameters != nullptr);
        if (parameters == nullptr)
            return;
        expectEquals(egtw::withoutNewSettings(*parameters), 4, "the four new settings taken out");
        xml->setAttribute("formatVersion", 23); // 0.18.4's
        auto opened = std::make_unique<SynthAudioProcessor>();
        egtw::targetOf(*opened)->setValueNotifyingHost(1.0f);
        egtw::wheelOf(*opened, egtw::pv::Part::b)->setValueNotifyingHost(1.0f);
        const auto old = egtw::blockOf(*xml);
        opened->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expect(opened->takeStateNotice().isEmpty() && ! opened->keepsRefusedState(), "opened, no notice");
        expectEquals(opened->getPatchName(), source->getPatchName());
        expectEquals(egtw::targetOf(*opened)->getIndex(), 0, "Target at Cutoff");
        expectEquals(egtw::wheelOf(*opened, egtw::pv::Part::b)->getValue(), 0.0f, "Wheel at 0");
        expectWithinAbsoluteError(opened->getValueTreeState().getParameter("pA.voice.env2ToP1")->getValue(),
                                  source->getValueTreeState().getParameter("pA.voice.env2ToP1")->getValue(), 1.0e-6f, "EG int as saved");
        // a saved sound of 0.18.x (version 22) without them
        auto stateXml = source->createParameterStateXml();
        egtw::withoutNewSettings(*stateXml);
        auto patch = coolsynth::presets::createWrappedPatchXml(*stateXml, source->getParameterStateTypeName());
        patch->setAttribute("formatVersion", 22);
        const auto parsed = coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName());
        expect(parsed.succeeded() && parsed.olderVersion, "a 0.18.x sound: read as older");
        auto reader = std::make_unique<SynthAudioProcessor>();
        egtw::targetOf(*reader)->setValueNotifyingHost(1.0f);
        if (parsed.parameterStateXml != nullptr)
            expect(reader->applyParameterStateXml(*parsed.parameterStateXml, true), "applied as an older sound");
        expectEquals(egtw::targetOf(*reader)->getIndex(), 0, "its Target at Cutoff");
        // 0.9.0's own files
        for (const juce::String nameText : { "kalimba-conservatory.xml", "reese-glass-bell-edited.xml" })
            if (const auto file = juce::parseXML(juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0").getChildFile(nameText)))
            {
                auto older = std::make_unique<SynthAudioProcessor>();
                egtw::targetOf(*older)->setValueNotifyingHost(1.0f);
                const auto block = egtw::blockOf(*file);
                older->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
                expect(older->takeStateNotice().isEmpty(), nameText + " opens");
                expectEquals(egtw::targetOf(*older)->getIndex(), 0, nameText + ": Target at Cutoff");
            }
    }

    EGTW_TEST_APART void factorySounds()
    {
        beginTest("the three factory sounds with Env 2 on the cutoff and on source 2's pitch keep their Matrix row; Target Cutoff, Wheel 0");
        for (const juce::String name : { "Laser Lead", "Sync Lead", "Prophet-5 Sync II" })
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            const int index = egtw::soundNamed(name);
            expect(index >= 0, name + " in the bank");
            if (index < 0)
                continue;
            synth->setCurrentProgram(index);
            for (auto part : { egtw::pv::Part::a, egtw::pv::Part::b })
            {
                expectEquals(egtw::targetOf(*synth, part)->getIndex(), 0, name + ": Target at Cutoff");
                expectEquals(egtw::wheelOf(*synth, part)->getValue(), 0.0f, name + ": Wheel at 0");
            }
            coolsynth::ui::ModRoutings routes(*synth);
            bool kept = false;
            for (const auto& r : routes.rows())
                kept = kept || (r.kind == coolsynth::ui::RoutingRow::Kind::matrix && r.source == static_cast<int>(coolsynth::synth::v3::ModSource::env2)
                                && r.targetName.containsIgnoreCase("pitch"));
            expect(kept, name + ": its Env 2 row to source 2's pitch kept");
        }
    }

    EGTW_TEST_APART void mcp()
    {
        beginTest("the MCP server: list_parameters names them, set_values sets them by their words");
        auto synth = std::make_unique<SynthAudioProcessor>();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, nullptr, nullptr), nullptr);
        const auto listed = egtw::firstText(server.handleMessage(egtw::request(1, "tools/call", juce::JSON::parse(R"({"name":"list_parameters","arguments":{"prefix":"pA.voice."}})"))));
        expect(listed.contains("pA.voice.env2Target |") && listed.contains("Cutoff"), listed);
        expect(listed.contains("pA.voice.wheelToGlfo1 |"), listed);
        const auto set = egtw::firstText(server.handleMessage(egtw::request(2, "tools/call",
            juce::JSON::parse(R"({"name":"set_values","arguments":{"values":{"pB.voice.env2Target":"Cutoff + Pitch","pB.voice.wheelToGlfo1":"40 %"}}})"))));
        expect(set.contains("pB.voice.env2Target = Cutoff + Pitch"), set);
        expectEquals(egtw::targetOf(*synth, egtw::pv::Part::b)->getIndex(), 2);
        expectWithinAbsoluteError(egtw::wheelOf(*synth, egtw::pv::Part::b)->getValue(), 0.4f, 1.0e-3f);
    }
};

static EgTargetWheelStateTests egTargetWheelStateTests;
