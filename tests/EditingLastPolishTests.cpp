// The editing review's bundle 7 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md, "Polish"): a Sample
// slot's instrument kept by name in saved sounds and projects. Group "Interface". The processors live on the heap (MSVC
// Debug frames).

#include <memory>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "presets/SampleKeys.h"

#if JUCE_MSVC
 #define LAST_POLISH_APART __declspec(noinline)
#else
 #define LAST_POLISH_APART
#endif

namespace
{
    namespace keys = coolsynth::presets::sampleKeys;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    int typeIndexOf(SynthAudioProcessor& synth, const juce::String& typeId, const juce::String& type)
    {
        auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId));
        return c != nullptr ? c->choices.indexOf(type) : -1;
    }

    juce::MemoryBlock blockOf(const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        return block;
    }

    void restore(SynthAudioProcessor& synth, const juce::MemoryBlock& block) { synth.setStateInformation(block.getData(), static_cast<int>(block.getSize())); }

    /** The list of now with one instrument put in its middle, before Kalimba and Cellos: what a later version could ship. */
    juce::StringArray listWithOneInTheMiddle()
    {
        auto list = keys::listNow();
        list.insert(list.indexOf("Steinway Grand") + 1, "Test Celesta");
        return list;
    }
}

class EditingLastPolishTests final : public juce::UnitTest
{
public:
    EditingLastPolishTests() : juce::UnitTest("Editing (WP15 bundle 7): Normalize's reason and gain, the layer notices, the effects held, the knobs' lettering, the Sample by name", "Interface") {}

    LAST_POLISH_APART void sampleByName()
    {
        beginTest("A Sample slot's instrument by name: 0.9.0's fraction loads to the same instrument; one added in the list's middle shifts nothing saved");
        const juce::ScopedJuceInitialiser_GUI gui;
        // the frozen list is 0.9.0's: every name in it is in the list of now
        const auto now = keys::listNow();
        for (const auto& nameText : keys::listOf090())
            expect(now.contains(nameText), nameText + " in the list of now");
        expectEquals(keys::listOf090().size(), 45, "0.9.0's 45");

        // 0.9.0's own project, Kalimba in A's G1 at the fraction 18/44
        const auto file = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0/kalimba-conservatory.xml");
        const auto xml = juce::parseXML(file);
        expect(xml != nullptr, file.getFullPathName());
        if (xml == nullptr)
            return;
        const auto sampleOf = [](SynthAudioProcessor& synth, const juce::String& prefix) { return keys::nameAt(synth.getValueTreeState().getParameter(prefix + ".p1")->getValue()); };
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            restore(*synth, blockOf(*xml));
            expectEquals(sampleOf(*synth, "pA.g1"), juce::String("Kalimba"), "0.9.0's project: Kalimba");
        }
        keys::useListForTesting(listWithOneInTheMiddle());
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            restore(*synth, blockOf(*xml));
            expectEquals(sampleOf(*synth, "pA.g1"), juce::String("Kalimba"), "0.9.0's project with an instrument added in the middle: still Kalimba");
        }
        keys::useListForTesting(std::nullopt);

        // a project and a sound saved now: the name beside the fraction; loaded where an instrument was added in the middle
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& model = source->getInterfaceModel();
        model.setSlotType(1, 0, 1, typeIndexOf(*source, "pB.g2.type", "Sample"));
        model.setSlotType(0, 0, 0, typeIndexOf(*source, "pA.g1.type", "Sample"));
        source->getValueTreeState().getParameter("pA.g1.p1")->setValueNotifyingHost(keys::fractionOf("Cellos").value_or(0.0f));
        source->getValueTreeState().getParameter("pB.g2.p1")->setValueNotifyingHost(keys::fractionOf("Timpani").value_or(0.0f));
        expectEquals(sampleOf(*source, "pA.g1"), juce::String("Cellos"));
        expectEquals(source->getValueTreeState().getParameter("pA.g1.p1")->getCurrentValueAsText(), juce::String("Cellos"), "the host's text the same");
        juce::MemoryBlock project;
        source->getStateInformation(project);
        const auto projectXml = juce::AudioProcessor::getXmlFromBinary(project.getData(), static_cast<int>(project.getSize()));
        expect(projectXml != nullptr && projectXml->toString().contains("<SAMPLES") && projectXml->toString().contains("pA_g1=\"Cellos\"")
                   && projectXml->toString().contains("pB_g2=\"Timpani\""), "the project names them");
        const auto soundXml = source->createParameterStateXml();
        expect(soundXml != nullptr && soundXml->getChildByName(keys::tag) != nullptr && soundXml->getChildByName(keys::tag)->getStringAttribute("pA_g1") == "Cellos",
               "a saved sound names it");
        keys::useListForTesting(listWithOneInTheMiddle());
        {
            auto target = std::make_unique<SynthAudioProcessor>();
            restore(*target, project);
            expectEquals(sampleOf(*target, "pA.g1"), juce::String("Cellos"), "the project: Cellos");
            expectEquals(sampleOf(*target, "pB.g2"), juce::String("Timpani"), "and Timpani");
            auto other = std::make_unique<SynthAudioProcessor>();
            expect(other->applyParameterStateXml(*soundXml, false), "the sound applies");
            expectEquals(sampleOf(*other, "pA.g1"), juce::String("Cellos"), "the saved sound: Cellos");
        }
        keys::useListForTesting(std::nullopt);
        // the host's automation: the parameter as it was, a value the host sets plays what its text says
        auto* p = source->getValueTreeState().getParameter("pA.g1.p1");
        for (const auto* nameText : { "Glass", "Kalimba", "Timpani" })
        {
            p->setValueNotifyingHost(keys::fractionOf(nameText).value_or(0.0f));
            expectEquals(p->getCurrentValueAsText(), juce::String(nameText), "the host sets it by value");
        }
    }

    void runTest() override
    {
        sampleByName();
    }
};

static EditingLastPolishTests editingLastPolishTests;
