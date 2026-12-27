// 0.33.0 (D661, D648; the drawing edit-on-picture-2026-12-22): the drawn LFO behind editing on the picture. The engine's
// output against its points, Smooth, its settings saved and read, old sounds unchanged. Processors on the heap, each
// check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <functional>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Lfo.h"
#include "synth/v3/Part.h"

#if JUCE_MSVC
 #define R330E_TEST_APART __declspec(noinline)
#else
 #define R330E_TEST_APART
#endif

namespace sv3 = coolsynth::synth::v3;
namespace pv = coolsynth::parameters::v3;

namespace
{
namespace r330e
{
    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::RangedAudioParameter* parameter(SynthAudioProcessor& synth, const juce::String& id)
    {
        return dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id));
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameter(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = parameter(synth, id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1.0f;
    }
}
}

class Release0330EditTests final : public juce::UnitTest
{
public:
    Release0330EditTests() : juce::UnitTest("0.33.0: the drawn LFO", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        engineDrawn();
        parametersDrawn();
        oldSounds();
    }

private:
    R330E_TEST_APART void engineDrawn()
    {
        beginTest("The drawn LFO's output against its points, Smooth");
        sv3::LfoDrawnShape d;
        d.points = 3;
        d.x = {};
        d.level = {};
        d.x[0] = 0.0f; d.x[1] = 0.5f; d.x[2] = 1.0f;
        d.level[0] = 0.0f; d.level[1] = 1.0f; d.level[2] = 0.0f;
        sv3::prepareDrawn(d);
        for (const double p : { 0.0, 0.25, 0.5, 0.75 })
        {
            const float tri = p < 0.5 ? static_cast<float>(4.0 * p - 1.0) : static_cast<float>(3.0 - 4.0 * p);
            expectWithinAbsoluteError(sv3::drawnValueAt(d, p), tri, 1.0e-5f, "a straight line at " + juce::String(p));
        }
        auto stepped = d;
        stepped.step[0] = true;
        sv3::prepareDrawn(stepped);
        expectWithinAbsoluteError(sv3::drawnValueAt(stepped, 0.4), -1.0f, 1.0e-6f, "a step holds its level to the next point");
        auto bent = d;
        bent.bend[0] = 0.5f;
        sv3::prepareDrawn(bent);
        expectWithinAbsoluteError(0.5f * (sv3::drawnValueAt(bent, 0.25) + 1.0f), static_cast<float>(sv3::drawnShare(0.5, 0.5f)), 1.0e-5f, "a bend's middle");
        // Smooth: a box average of up to half a cycle; a square's corner becomes a ramp, its middles stay
        sv3::LfoDrawnShape square;
        square.points = 3;
        square.x[0] = 0.0f; square.x[1] = 0.5f; square.x[2] = 1.0f;
        square.level[0] = 1.0f; square.level[1] = 0.0f; square.level[2] = 1.0f;
        square.step[0] = true; square.step[1] = true;
        square.smooth = 0.2f; // a tenth of a cycle wide
        sv3::prepareDrawn(square);
        expectWithinAbsoluteError(sv3::drawnValueAt(square, 0.5), 0.0f, 1.0e-4f, "at the corner: half way");
        expectWithinAbsoluteError(sv3::drawnValueAt(square, 0.25), 1.0f, 1.0e-4f, "inside a half: its level");
        expectWithinAbsoluteError(sv3::drawnValueAt(square, 0.525), -0.5f, 1.0e-4f, "a quarter into the ramp");
        // the engine reads it as any shape: an LFO set to Drawn plays its points at their phases
        sv3::Lfo lfo;
        lfo.prepare(48000.0, 1);
        sv3::LfoSettings s;
        s.shape = sv3::LfoShape::drawn;
        s.rateHz = 1.0f;
        s.drawn = d;
        float lastValue = 0.0f;
        for (int i = 0; i < 12000; i += 32)
            lastValue = lfo.advance(32, s, {});
        expectWithinAbsoluteError(lastValue, sv3::drawnValueAt(d, 0.25), 0.02f, "a quarter cycle in: the line's value");
    }

    R330E_TEST_APART void parametersDrawn()
    {
        beginTest("The drawn shape's settings saved with the sound and read by the engine");
        auto synth = std::make_unique<SynthAudioProcessor>();
        const juce::String lfo = "pA.glfo1.";
        r330e::setPlain(*synth, lfo + "shape", static_cast<float>(static_cast<int>(sv3::LfoShape::drawn)));
        r330e::setPlain(*synth, lfo + "points", 3.0f);
        r330e::setPlain(*synth, lfo + "point2X", 0.4f);
        r330e::setPlain(*synth, lfo + "point2Level", 0.9f);
        r330e::setPlain(*synth, lfo + "point3X", 1.0f);
        r330e::setPlain(*synth, lfo + "line1Step", 1.0f);
        r330e::setPlain(*synth, lfo + "smooth", 0.25f);
        const auto pointers = pv::bindPartPointers(synth->getValueTreeState(), pv::Part::a);
        sv3::PartSettings settings;
        pv::readPartSettings(pointers, settings);
        const auto& d = settings.globalLfos[0].drawn;
        expect(settings.globalLfos[0].shape == sv3::LfoShape::drawn, "Shape Drawn");
        expect(d.prepared, "prepared on reading");
        expectEquals(d.points, 3);
        expectWithinAbsoluteError(d.x[1], 0.4f, 1.0e-4f, "point 2's phase");
        expectWithinAbsoluteError(d.level[1], 0.9f, 1.0e-4f, "point 2's level");
        expect(d.step[0], "line 1 a step");
        expectWithinAbsoluteError(d.smooth, 0.25f, 1.0e-4f, "Smooth");
        // saved and loaded with the sound
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        auto other = std::make_unique<SynthAudioProcessor>();
        other->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        expectWithinAbsoluteError(r330e::plainOf(*other, lfo + "point2X"), 0.4f, 1.0e-4f, "point 2 loaded");
        expectWithinAbsoluteError(r330e::plainOf(*other, lfo + "smooth"), 0.25f, 1.0e-4f, "Smooth loaded");
        expectEquals(juce::roundToInt(r330e::plainOf(*other, lfo + "shape")), static_cast<int>(sv3::LfoShape::drawn), "Drawn loaded");
        // the host sees Smooth; the points are the editor's
        auto* smooth = r330e::parameter(*synth, lfo + "smooth");
        auto* point = r330e::parameter(*synth, lfo + "point2X");
        expect(smooth != nullptr && smooth->isAutomatable(), "Smooth automatable");
        expect(point != nullptr && ! point->isAutomatable(), "a point's place not automated");
    }

    R330E_TEST_APART void oldSounds()
    {
        beginTest("Old sounds unchanged: a state without the drawn shape loads its LFOs as they were, the points at their defaults");
        auto before = std::make_unique<SynthAudioProcessor>();
        before->setCurrentProgram(juce::jmax(0, r330e::soundNamed("Basic Saw")));
        juce::MemoryBlock state;
        before->getStateInformation(state);
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        expect(xml != nullptr, "the state reads");
        if (xml == nullptr)
            return;
        // the new settings taken out, as a sound saved before 0.33.0 has none
        int removed = 0;
        std::function<void(juce::XmlElement&)> strip = [&](juce::XmlElement& e)
        {
            for (auto* child = e.getFirstChildElement(); child != nullptr;)
            {
                auto* next = child->getNextElement();
                const auto id = child->getStringAttribute("id");
                const auto field = id.fromLastOccurrenceOf(".", false, false);
                if ((id.contains(".lfo") || id.contains(".glfo")) && (field == "smooth" || field == "points" || field.startsWith("point") || field.startsWith("line")))
                {
                    e.removeChildElement(child, true);
                    ++removed;
                }
                else
                    strip(*child);
                child = next;
            }
        };
        strip(*xml);
        xml->setAttribute("formatVersion", 31); // 0.32.0's, which had no drawn shape
        expect(removed >= 68 * 4, "the drawn settings found in the state: " + juce::String(removed));
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
        auto after = std::make_unique<SynthAudioProcessor>();
        r330e::setPlain(*after, "pA.lfo1.points", 9.0f); // a drawn shape before: the old sound does not keep it
        r330e::setPlain(*after, "pA.lfo1.smooth", 0.5f);
        after->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        int differ = 0;
        juce::String first;
        for (auto* p : before->getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                if (auto* q = r330e::parameter(*after, ranged->getParameterID()); q != nullptr && std::abs(q->getValue() - ranged->getValue()) > 1.0e-6f)
                {
                    ++differ;
                    if (first.isEmpty())
                        first = ranged->getParameterID();
                }
        expectEquals(differ, 0, "every setting as before (first: " + first + ")");
        expectEquals(juce::roundToInt(r330e::plainOf(*after, "pA.lfo1.points")), 4, "the points at their default");
    }
};

static Release0330EditTests release0330EditTests;
