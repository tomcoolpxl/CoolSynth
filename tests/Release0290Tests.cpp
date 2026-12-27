// 0.29.0 (D633, D634): the designer's note of 20 December 2026. A macro's place cleared by its x. 2026-12-22: the
// layout, colour and ring checks and the pictures "PanelSnapshot (0.29.0)" went. 2026-12-27: the panel went; the
// scope's padlock went with it, the macro's Clear is checked on the model. Processors on the heap, each check in a
// member function of its own (MSVC Debug frames).

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/SettingMenu.h"
#include "interface/ViewState.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"

#if JUCE_MSVC
 #define R290_TEST_APART __declspec(noinline)
#else
 #define R290_TEST_APART
#endif

namespace
{
namespace r290
{
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    void setNormalised(SynthAudioProcessor& synth, const juce::String& id, float normalised)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(normalised);
    }

    void choose(SynthAudioProcessor& synth, const juce::String& id, const juce::String& word)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id)))
            choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(juce::jmax(0, choice->choices.indexOf(word)))));
    }

    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    void layerOf(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        for (int i = 0; i < 3; ++i)
        {
            put(synth, layer, 0, i, sources[i]);
            put(synth, layer, 1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(synth, layer, 3, i, inserts[i]);
    }

    void masterOf(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, 6 + i, effects[i]);
    }

    /** The designer's screen of 20 December: layer A two VAs (the second on FM), a Ladder, LoFi and Reverb; layer B a VA
        and a Ladder; the master's Reverb. Pinned: the Ladder's Cutoff, VA 1's Level, LoFi's Mix, macro 4 on VA 1's Pan,
        B's Ladder Cutoff, Reverb's Size. */
    void designersSound(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        layerOf(synth, 1, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        masterOf(synth, { "", "", "", "", "", "" });
        choose(synth, "pA.g2.combine", "FM");
        setNormalised(synth, "pA.g2.amount", 0.5f);
        int knob = 0;
        for (const auto* id : { "pA.p1.p1", "pA.g1.level", "pA.i1.p4" })
            if (synth.canPin(id))
                synth.pinToKnob(id, knob++);
        (void) synth.getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::macroSource(3)), "pA.g1.pan", 0.3f); // knob 4 a macro
        for (const auto& [id, at] : { std::pair { "pB.p1.p1", 4 }, std::pair { "pA.i2.p1", 5 } })
            if (synth.canPin(id))
                synth.pinToKnob(id, at);
    }

    /** A synth on layer A's tab, the sound as made by `make`. */
    std::unique_ptr<SynthAudioProcessor> open(void (*make)(SynthAudioProcessor&) = designersSound)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        auto& view = synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = true;
        view.playOpen = false;
        view.lidOpen = true;
        view.keysFolded = false;
        view.selectedModulator = "glfo1";
        view.showTab(0);
        if (make != nullptr)
            make(*synth);
        return synth;
    }
}
}

using Kind = r290::Kind;

class Release0290Tests final : public juce::UnitTest
{
public:
    Release0290Tests() : juce::UnitTest("0.29.0: the designer's note of 20 December", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        macroCross();
    }

private:
    R290_TEST_APART void macroCross()
    {
        beginTest("Item 5: a macro's Clear frees the knob, one undo step");
        auto synth = r290::open();
        auto& model = synth->getInterfaceModel();
        expect(model.knobKind(4) == Kind::macro, "knob 4 a macro");
        const auto answer = coolsynth::ui::settingMenu::clearMacro(*synth, 4);
        expect(answer.isNotEmpty(), "the notice's words");
        expect(model.knobKind(4) == Kind::free, "cleared: knob 4 free");
        expect(synth->undo(), "one undo step");
        expect(model.knobKind(4) == Kind::macro, "undone: the macro again");
    }
};

static Release0290Tests release0290Tests;
