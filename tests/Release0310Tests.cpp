// 0.31.0 (D640, D641): the arp's Layers A, B and A+B. An older project's arp switches, Chord Off and EG Target convert.
// 2026-12-27: the panel went, and with it the checks of a card's picture and the on-screen keys. Processors on the
// heap, each check in a member function of its own (MSVC Debug frames).

#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

#if JUCE_MSVC
 #define R310_TEST_APART __declspec(noinline)
#else
 #define R310_TEST_APART
#endif

namespace
{
namespace r310
{
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id)))
            return p->convertFrom0to1(p->getValue());
        return -1.0f;
    }

    juce::String textOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            return p->getCurrentValueAsText();
        return "<none>";
    }

    /** A 0.30.0 project: Basic Saw's state with the two old arp switches, the chord's type counted with Off first and
        EG Target counted Cutoff, Pitch, Pitch 2, Cutoff + Pitch, Cutoff + Pitch 2; formatVersion 30. */
    juce::MemoryBlock oldProject(bool arpA, bool arpB, int chordTypeSaved, int targetA, int targetB)
    {
        auto maker = std::make_unique<SynthAudioProcessor>();
        maker->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        juce::MemoryBlock block;
        maker->getStateInformation(block);
        auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        if (root == nullptr)
            return block;
        root->setAttribute("formatVersion", 30);
        if (auto* parameters = root->getChildByName(maker->getParameterStateTypeName()))
        {
            std::vector<juce::XmlElement*> gone;
            for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                if (const auto id = child->getStringAttribute("id"); id == ids::arpLayers || id == pv::soundChordParameterId("on"))
                    gone.push_back(child);
            for (auto* g : gone)
                parameters->removeChildElement(g, true);
            const auto set = [parameters](const juce::String& id, double value)
            {
                for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                    if (child->getStringAttribute("id") == id)
                    {
                        child->setAttribute("value", value);
                        return;
                    }
                auto* added = parameters->createNewChildElement("PARAM");
                added->setAttribute("id", id);
                added->setAttribute("value", value);
            };
            set(ids::arpLayerABefore0310, arpA ? 1.0 : 0.0);
            set(ids::arpLayerBBefore0310, arpB ? 1.0 : 0.0);
            set(pv::soundChordParameterId("type"), static_cast<double>(chordTypeSaved));
            set(pv::voiceParameterId(pv::Part::a, "env2Target"), static_cast<double>(targetA));
            set(pv::voiceParameterId(pv::Part::b, "env2Target"), static_cast<double>(targetB));
        }
        block.reset();
        juce::AudioProcessor::copyXmlToBinary(*root, block);
        return block;
    }
}
}

class Release0310Tests final : public juce::UnitTest
{
public:
    Release0310Tests() : juce::UnitTest("0.31.0: the arp's Layers, an older project converted", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        oldProjects();
    }

private:
    R310_TEST_APART void oldProjects()
    {
        namespace ids = r310::ids;
        namespace pv = r310::pv;
        beginTest("A 0.30.0 project: the two arp switches to Layers, Chord Off to the switch off, EG Target by position");
        struct Case
        {
            bool a, b;
            const char* layers;
        };
        for (const auto& c : { Case { true, false, "A" }, Case { false, true, "B" }, Case { true, true, "A+B" }, Case { false, false, "A+B" } })
        {
            const auto old = r310::oldProject(c.a, c.b, 0, 2, 4);
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
            const auto what = juce::String("A ") + (c.a ? "on" : "off") + ", B " + (c.b ? "on" : "off");
            expectEquals(r310::textOf(*synth, ids::arpLayers), juce::String(c.layers), what);
            expect(r310::plainOf(*synth, pv::soundChordParameterId("on")) < 0.5f, what + ": Chord Off, the switch off");
            expectEquals(r310::textOf(*synth, pv::soundChordParameterId("type")), pv::chordTypeNames()[0], what + ": the first choice");
            expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::a, "env2Target")), juce::String("Pitch"), what + ": Pitch 2 is Pitch");
            expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::b, "env2Target")), juce::String("Cutoff + Pitch"), what + ": Cutoff + Pitch 2 is Cutoff + Pitch");
        }
        // a chord on: Major (0.30.0's 3) is Major, the switch on; Cutoff + Pitch (3) stays; Cutoff stays
        const auto old = r310::oldProject(true, true, 3, 3, 0);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expect(r310::plainOf(*synth, pv::soundChordParameterId("on")) > 0.5f, "Major: the switch on");
        expectEquals(r310::textOf(*synth, pv::soundChordParameterId("type")), juce::String("Major"), "Major kept");
        expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::a, "env2Target")), juce::String("Cutoff + Pitch"));
        expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::b, "env2Target")), juce::String("Cutoff"));
        expect(synth->getValueTreeState().getParameter(ids::arpLayerABefore0310) == nullptr, "the old switches are no settings");
    }
};

static Release0310Tests release0310Tests;
