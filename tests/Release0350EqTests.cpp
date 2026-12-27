// 0.35.0 (the drawing edit-eq-step-2026-12-23): the four-band EQ. An older sound's three-gain EQ converted to bands
// that sound the same (rendered against the old EQ kept in ModernFx.h), with its routes, from an older state and in the
// factory banks. Processors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <algorithm>
#include <functional>
#include <map>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/EqConversion.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/ModernFx.h"
#include "synth/v3/EqInsert.h"
#include "synth/v3/Inserts.h"
#include "synth/v3/Modulation.h"

#if JUCE_MSVC
 #define R350Q_TEST_APART __declspec(noinline)
#else
 #define R350Q_TEST_APART
#endif

namespace sv3 = coolsynth::synth::v3;

namespace
{
namespace r350q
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

    /** An EQ setting's value in its own units (Hz, dB, Q, the type's number): `index` 0 to 16. */
    float eqUnits(SynthAudioProcessor& synth, const juce::String& prefix, int index)
    {
        auto* p = parameter(synth, prefix + ".p" + juce::String(index + 1));
        return p != nullptr ? sv3::descriptorToUnits(sv3::insertDescriptor(sv3::insertType::eq).params[static_cast<std::size_t>(index)], p->getValue()) : -99.0f;
    }

    void chooseEq(SynthAudioProcessor& synth, const juce::String& typeId)
    {
        // as the type list does: the EQ's own starts in its settings
        if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            (void) synth.getInterfaceModel().changeType(typeId, t->choices.indexOf("EQ"), "Type");
    }

    /** The biggest difference between the old EQ and its bands, in dB of the signal's peak, after the first 0.1 s. */
    double renderDifferenceDb(float low, float tilt, float high)
    {
        constexpr double rate = 48000.0;
        constexpr int block = 256, blocks = 160;
        coolsynth::synth::MasterEq old;
        old.prepare(rate, 2);
        sv3::EqInsert now;
        now.prepare(rate);
        const coolsynth::synth::EqParameters p { true, low, tilt, high };
        const auto bands = sv3::EqInsert::oldEqAsBands(low, tilt, high);
        juce::Random random(350);
        double peak = 0.0, most = 0.0;
        for (int b = 0; b < blocks; ++b)
        {
            juce::AudioBuffer<float> a(2, block), c(2, block);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    a.setSample(ch, i, random.nextFloat() * 1.6f - 0.8f);
            c.makeCopyOf(a);
            old.process(a, p);
            now.process(c, bands);
            if (b * block < static_cast<int>(rate * 0.1))
                continue;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                {
                    peak = std::max(peak, static_cast<double>(std::abs(a.getSample(ch, i))));
                    most = std::max(most, static_cast<double>(std::abs(a.getSample(ch, i) - c.getSample(ch, i))));
                }
        }
        return juce::Decibels::gainToDecibels(most / std::max(1.0e-9, peak), -300.0);
    }
}
}

class Release0350EqTests final : public juce::UnitTest
{
public:
    Release0350EqTests() : juce::UnitTest("0.35.0: the four-band EQ", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        renderSame();
        routedSame(0.0f, 0.0f, 0.0f, 0.0f, -0.3f, -0.4f); // SCC Lead's: Tilt and High moved
        routedSame(0.0f, 0.0f, 2.5f, 0.0f, 0.0f, 0.08f);  // Main Stage's Future Chord: High
        routedSame(3.0f, -2.0f, -4.0f, 0.3f, 0.25f, -0.2f); // all three at once
        olderState();
        factorySounds();
    }

private:
    R350Q_TEST_APART void renderSame()
    {
        beginTest("An older EQ and its four bands sound the same: rendered, the biggest difference under -90 dB");
        const float cases[][3] { { 0.0f, 0.0f, 0.0f }, { 6.0f, 0.0f, 0.0f }, { 0.0f, 3.0f, 0.0f }, { 0.0f, 0.0f, -8.0f },
                                 { -12.0f, 1.0f, -6.0f }, { 2.0f, -6.0f, -1.0f }, { 12.0f, 6.0f, 12.0f }, { -1.0f, 0.0f, 2.5f } };
        for (const auto& c : cases)
        {
            const double db = r350q::renderDifferenceDb(c[0], c[1], c[2]);
            expect(db < -90.0, "Low " + juce::String(c[0]) + ", Tilt " + juce::String(c[1]) + ", High " + juce::String(c[2]) + ": " + juce::String(db, 1) + " dB");
        }
    }

    /** An older EQ with routes on Low, Tilt and High (amounts aLow, aTilt, aHigh from Layer LFO 1, swept -1 to 1): the old
        EQ fed the routed values as 0.34.0 worked them out, against the bands with the routes convertOldEqs made, run
        through the engine's applyEffectRoutes. */
    R350Q_TEST_APART void routedSame(float low, float tilt, float high, float aLow, float aTilt, float aHigh)
    {
        beginTest("A route on an older EQ's Low, Tilt or High converted: rendered against the old EQ with the same sweep ("
                  + juce::String(aLow) + ", " + juce::String(aTilt) + ", " + juce::String(aHigh) + ")");
        namespace pv3 = coolsynth::parameters::v3;
        namespace d = sv3::effectDestination;
        std::map<juce::String, float> saved;
        const pv3::SlotPath slot { pv3::Part::a, pv3::SlotKind::insert, 1 };
        saved[pv3::typeParameterId(slot)] = static_cast<float>(sv3::insertType::eq);
        const float nLow = (low + 12.0f) / 24.0f, nTilt = (tilt + 6.0f) / 12.0f, nHigh = (high + 12.0f) / 24.0f;
        saved[pv3::genericParameterId(slot, 1)] = nLow;
        saved[pv3::genericParameterId(slot, 2)] = nTilt;
        saved[pv3::genericParameterId(slot, 3)] = nHigh;
        const float amounts[3] { aLow, aTilt, aHigh };
        int route = 0;
        for (int k = 0; k < 3; ++k)
            if (amounts[k] != 0.0f)
            {
                ++route;
                saved[pv3::effectRouteParameterId(pv3::Part::a, route, "src")] = static_cast<float>(sv3::ModSource::glfo1);
                saved[pv3::effectRouteParameterId(pv3::Part::a, route, "dst")] = static_cast<float>(d::insert(0, k));
                saved[pv3::effectRouteParameterId(pv3::Part::a, route, "amount")] = amounts[k];
            }
        coolsynth::presets::convertOldEqs([&saved](const juce::String& id) { const auto f = saved.find(id); return f != saved.end() ? f->second : 0.0f; },
                                          [&saved](const juce::String& id, float v) { saved[id] = v; });
        sv3::EffectRoutes routes {};
        for (int r = 1; r <= sv3::effectRouteCount; ++r)
        {
            const auto at = [&](const char* field) { return saved[pv3::effectRouteParameterId(pv3::Part::a, r, field)]; };
            auto& e = routes[static_cast<std::size_t>(r - 1)];
            e.source = static_cast<sv3::ModSource>(juce::roundToInt(at("src")));
            e.destination = juce::roundToInt(at("dst"));
            e.amount = at("amount");
        }
        sv3::InsertSettings base;
        base.type = sv3::insertType::eq;
        for (int i = 0; i < sv3::maxEffectParameters; ++i)
            base.p[static_cast<std::size_t>(i)] = saved[pv3::genericParameterId(slot, i + 1)];
        // every route lands on a band's Gain
        for (const auto& e : routes)
            if (e.used())
            {
                const int parameter = d::parameterOf(e.destination);
                expect(parameter == sv3::eqParameter::gain(0) || parameter == sv3::eqParameter::gain(1) || parameter == sv3::eqParameter::gain(2)
                           || parameter == sv3::eqParameter::gain(3), "a band's Gain: P" + juce::String(parameter + 1));
            }
        constexpr double rate = 48000.0;
        constexpr int block = sv3::effectRouteStep, blocks = 3000;
        coolsynth::synth::MasterEq old;
        old.prepare(rate, 2);
        sv3::EqInsert now;
        now.prepare(rate);
        juce::Random random(351);
        sv3::ModSources sources;
        double peak = 0.0, most = 0.0, sweptOld = 0.0;
        for (int b = 0; b < blocks; ++b)
        {
            const float s = std::sin(juce::MathConstants<float>::twoPi * 3.0f * static_cast<float>(b * block) / static_cast<float>(rate));
            sources.set(sv3::ModSource::glfo1, s);
            // 0.34.0: each route added to the setting's normalised value, held inside 0..1
            const auto moved = [s](float n, float a) { return std::clamp(n + a * s, 0.0f, 1.0f); };
            const coolsynth::synth::EqParameters p { true, moved(nLow, aLow) * 24.0f - 12.0f, moved(nTilt, aTilt) * 12.0f - 6.0f, moved(nHigh, aHigh) * 24.0f - 12.0f };
            sweptOld = std::max(sweptOld, static_cast<double>(std::abs(p.highDb - high) + std::abs(p.lowDb - low) + std::abs(p.tiltDb - tilt)));
            auto routed = base;
            sv3::applyEffectRoutes(routed, false, 0, routes, sources);
            juce::AudioBuffer<float> a(2, block), c(2, block);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    a.setSample(ch, i, random.nextFloat() * 1.6f - 0.8f);
            c.makeCopyOf(a);
            old.process(a, p);
            now.process(c, sv3::eqSettings(routed));
            if (b * block < static_cast<int>(rate * 0.1))
                continue;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                {
                    peak = std::max(peak, static_cast<double>(std::abs(a.getSample(ch, i))));
                    most = std::max(most, static_cast<double>(std::abs(a.getSample(ch, i) - c.getSample(ch, i))));
                }
        }
        const double db = juce::Decibels::gainToDecibels(most / std::max(1.0e-9, peak), -300.0);
        expect(sweptOld > 0.5, "the old EQ swept " + juce::String(sweptOld, 2) + " dB");
        expect(db < -80.0, "the difference at most " + juce::String(db, 1) + " dB of the peak");
    }

    R350Q_TEST_APART void olderState()
    {
        beginTest("An older state's EQ (Low, Tilt, High) loads as four bands that sound the same");
        auto before = std::make_unique<SynthAudioProcessor>();
        before->setCurrentProgram(juce::jmax(0, r350q::soundNamed("Basic Saw")));
        r350q::chooseEq(*before, "pA.i1.type");
        juce::MemoryBlock state;
        before->getStateInformation(state);
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
        expect(xml != nullptr, "the state reads");
        if (xml == nullptr)
            return;
        // as 0.34.0 saved it: no P13 to P17, the EQ's P1 to P3 its Low (+6), Tilt (-3) and High (+4), 0 to 1 of their ranges
        int removed = 0;
        std::function<void(juce::XmlElement&)> strip = [&](juce::XmlElement& e)
        {
            for (auto* child = e.getFirstChildElement(); child != nullptr;)
            {
                auto* next = child->getNextElement();
                const auto id = child->getStringAttribute("id");
                const auto field = id.fromLastOccurrenceOf(".", false, false);
                const int n = field.startsWith("p") && field.substring(1).containsOnly("0123456789") ? field.substring(1).getIntValue() : 0;
                if ((id.contains(".i") || id.startsWith("f")) && n >= 13)
                {
                    e.removeChildElement(child, true);
                    ++removed;
                    child = next;
                    continue;
                }
                if (id == "pA.i1.p1")
                    child->setAttribute("value", 0.75);
                else if (id == "pA.i1.p2")
                    child->setAttribute("value", 0.25);
                else if (id == "pA.i1.p3")
                    child->setAttribute("value", 16.0 / 24.0);
                else
                    strip(*child);
                child = next;
            }
        };
        strip(*xml);
        xml->setAttribute("formatVersion", 33);
        expect(removed >= 5 * 12, "P13 to P17 found in the state: " + juce::String(removed));
        juce::MemoryBlock older;
        juce::AudioProcessor::copyXmlToBinary(*xml, older);
        auto after = std::make_unique<SynthAudioProcessor>();
        after->setStateInformation(older.getData(), static_cast<int>(older.getSize()));
        auto& s = *after;
        namespace q = sv3::eqParameter;
        const auto u = [&s](int index) { return r350q::eqUnits(s, "pA.i1", index); };
        expectWithinAbsoluteError(u(q::freq(0)), 150.0f, 0.5f, "band 1 at 150 Hz");
        expectWithinAbsoluteError(u(q::gain(0)), 6.0f, 0.01f, "band 1 +6 dB (Low)");
        expectWithinAbsoluteError(u(q::gain(1)), 1.5f, 0.01f, "band 2 +1.5 dB (minus half the Tilt)");
        expectWithinAbsoluteError(u(q::gain(2)), -1.5f, 0.01f, "band 3 -1.5 dB (half the Tilt)");
        expectWithinAbsoluteError(u(q::gain(3)), 4.0f, 0.01f, "band 4 +4 dB (High)");
        expectWithinAbsoluteError(u(q::freq(3)), 6000.0f, 2.0f, "band 4 at 6 kHz");
        expectEquals(juce::roundToInt(u(q::type(0))), static_cast<int>(sv3::EqInsert::lowShelf), "band 1 a low shelf");
        expectEquals(juce::roundToInt(u(q::type(2))), static_cast<int>(sv3::EqInsert::highShelf), "band 3 a high shelf");
        expectWithinAbsoluteError(u(q::output), 0.0f, 0.01f, "Output 0 dB");
        // the bands from the state as the engine reads them sound as the old EQ did
        const auto settings = sv3::eqSettings([&]
        {
            sv3::InsertSettings i;
            i.type = sv3::insertType::eq;
            for (int k = 0; k < sv3::maxEffectParameters; ++k)
                if (auto* p = r350q::parameter(s, "pA.i1.p" + juce::String(k + 1)))
                    i.p[static_cast<std::size_t>(k)] = p->getValue();
            return i;
        }());
        const auto old = sv3::EqInsert::oldEqAsBands(6.0f, -3.0f, 4.0f);
        double most = 0.0;
        for (double hz = 20.0; hz < 20000.0; hz *= 1.1)
            most = std::max(most, std::abs(sv3::EqInsert::totalDb(settings, hz) - sv3::EqInsert::totalDb(old, hz)));
        expect(most < 0.01, "the response as the old EQ's: " + juce::String(most, 4) + " dB at most");
    }

    R350Q_TEST_APART void factorySounds()
    {
        beginTest("The factory sounds with an EQ: the banks read clean, each loads with four bands");
        expect(coolsynth::presets::getFactoryBankErrors().isEmpty(), coolsynth::presets::getFactoryBankErrors().joinIntoString("\n"));
        int found = 0;
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            const auto& preset = coolsynth::presets::getFactoryPreset(i);
            juce::StringArray eqs;
            for (const auto& e : preset.entries)
                if (e.parameterId.endsWith(".type") && e.text == "EQ")
                    eqs.add(e.parameterId.upToLastOccurrenceOf(".type", false, false));
            if (eqs.isEmpty())
                continue;
            ++found;
            const auto problems = coolsynth::presets::applyFactoryPreset(synth->getValueTreeState(), preset);
            expect(problems.isEmpty(), preset.name + ": " + problems.joinIntoString(", "));
            for (const auto& prefix : eqs)
            {
                namespace q = sv3::eqParameter;
                expectEquals(juce::roundToInt(r350q::eqUnits(*synth, prefix, q::type(0))), static_cast<int>(sv3::EqInsert::lowShelf), preset.name + " " + prefix + " band 1");
                expectEquals(juce::roundToInt(r350q::eqUnits(*synth, prefix, q::type(3))), static_cast<int>(sv3::EqInsert::highShelf), preset.name + " " + prefix + " band 4");
                expectWithinAbsoluteError(r350q::eqUnits(*synth, prefix, q::freq(1)), 1000.0f, 1.0f, preset.name + " " + prefix + " band 2 at 1 kHz");
            }
        }
        expect(found >= 4, "the sounds with an EQ: " + juce::String(found));
    }
};

static Release0350EqTests release0350EqTests;
