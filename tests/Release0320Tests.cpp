// 0.32.0 (D647): the owner's rules of 21 and 22 December (docs/design/panel-direction-2026-12-22.md): Play and Editor as
// one pair, Layer B on demand. 2026-12-22: the tiles, the card states, the Chord's wide state, the Matrix's columns and
// the pictures "PanelSnapshot (0.32.0)" went. 2026-12-27: the panel went; the full view, the Voices card, the Arp's
// Plays switch and Init in the sound list went with it, the pair and Layer B are checked on the view's steps.
// Processors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "interface/ViewSteps.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

#if JUCE_MSVC
 #define R320_TEST_APART __declspec(noinline)
#else
 #define R320_TEST_APART
#endif

namespace
{
namespace r320
{
    namespace steps = coolsynth::ui::viewSteps;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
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

    /** A synth with the Editor and Keys shown, layer A picked, the sound named. */
    std::unique_ptr<SynthAudioProcessor> open(const juce::String& sound = "Basic Saw")
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        auto& view = synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = true;
        view.playOpen = false;
        view.lidOpen = true;
        view.keysFolded = false;
        view.showTab(0);
        return synth;
    }
}
}

class Release0320Tests final : public juce::UnitTest
{
public:
    Release0320Tests() : juce::UnitTest("0.32.0: Play and Editor a pair, Layer B on demand", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        pairOfViews();
        layerOnDemand();
        oldStates();
    }

private:
    R320_TEST_APART void pairOfViews()
    {
        beginTest("Play and Editor: one pair, exactly one on; a state kept with both on opens in the Editor");
        auto synth = r320::open();
        auto& view = synth->getViewState();
        expect(view.lidOpen && ! view.playOpen, "the Editor on");
        expect(r320::steps::showPair(*synth, false), "Play shown");
        expect(view.playOpen && ! view.lidOpen, "Play on, the Editor off");
        expect(! r320::steps::showPair(*synth, false), "Play again: nothing changes");
        expect(view.playOpen && ! view.lidOpen, "it stays on, as a pair of radio buttons");
        expect(r320::steps::showPair(*synth, true), "Editor shown");
        expect(view.playOpen != view.lidOpen, "exactly one on");
        // a kept state with both on
        juce::PropertiesFile::Options options;
        options.applicationName = "CoolSynthTest0320";
        options.filenameSuffix = ".settings";
        options.folderName = juce::File::getSpecialLocation(juce::File::tempDirectory).getFullPathName();
        juce::PropertiesFile file(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-0320-view.settings"), options);
        file.setValue("view.playShown", true);
        file.setValue("view.editorShown", true);
        coolsynth::ui::ViewState restored;
        coolsynth::ui::restoreViewState(restored, file);
        expect(restored.lidOpen && ! restored.playOpen, "both kept on: the Editor");
        file.getFile().deleteFile();
    }

    R320_TEST_APART void layerOnDemand()
    {
        beginTest("Layer B on demand: \"+ Layer B\" adds it; deleting A makes B the new A");
        auto synthOwned = r320::open();
        auto& synth = *synthOwned;
        auto& model = synth.getInterfaceModel();
        synth.loadInit();
        expect(model.layerEmpty(1), "Init: no layer B");
        (void) r320::steps::addLayerB(synth);
        (void) r320::steps::showTab(synth, 1);
        expect(! model.layerEmpty(1), "layer B added");
        expectEquals(synth.getViewState().tab, 1, "and picked");
        r320::put(synth, 1, 0, 0, "Noise");
        const auto typeOf = [&synth, &model](int layer)
        {
            const auto slots = model.slotsOf(0, layer);
            auto* p = slots.empty() ? nullptr : synth.getValueTreeState().getParameter(slots.front().typeId);
            return p != nullptr ? p->getCurrentValueAsText() : juce::String("<none>");
        };
        const auto bSound = typeOf(1);
        (void) r320::steps::deleteLayer(synth, 0);
        expect(model.layerEmpty(1), "A deleted while B existed: one layer, A");
        expectEquals(typeOf(0), bSound, "B's sound is the new A");
    }

    R320_TEST_APART void oldStates()
    {
        beginTest("Saved sounds and projects load as before (no format change)");
        auto maker = std::make_unique<SynthAudioProcessor>();
        maker->setCurrentProgram(juce::jmax(0, r320::soundNamed("Basic Saw")));
        juce::MemoryBlock block;
        maker->getStateInformation(block);
        auto other = std::make_unique<SynthAudioProcessor>();
        other->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        int differ = 0;
        for (auto* p : maker->getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                if (auto* there = other->getValueTreeState().getParameter(ranged->getParameterID()); there == nullptr || std::abs(there->getValue() - ranged->getValue()) > 1.0e-6f)
                    ++differ;
        expectEquals(differ, 0, "a project saved and loaded: every setting as it was");
    }
};

static Release0320Tests release0320Tests;
