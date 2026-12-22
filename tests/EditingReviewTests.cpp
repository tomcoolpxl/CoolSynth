// The editing review (WP15, docs/design/interface-packages/WP15-ux-review-editing.md): each fault the review found in
// how a player edits a sound, held by a check that failed before its repair. Each check's message names the paper's
// fault (E1, E3, ...). Group "Interface". The processors and the editor live on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define EDITING_TEST_APART __declspec(noinline)
#else
 #define EDITING_TEST_APART
#endif

namespace
{
    namespace pv = coolsynth::parameters::v3;

    juce::RangedAudioParameter* parameterOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        return synth.getValueTreeState().getParameter(id);
    }

    /** The index of a type by its name in a slot's type list, -1 if it has none of that name. */
    int typeIndexOf(SynthAudioProcessor& synth, const juce::String& typeId, const juce::String& name)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameterOf(synth, typeId)))
            return choice->choices.indexOf(name, true);
        return -1;
    }

    /** The slot setting of that name under a slot's prefix ("pA.i1", "Mix"), or null. */
    pv::GenericSlotParameter* settingNamed(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& name)
    {
        for (int i = 1; i <= pv::genericParameterCount; ++i)
            if (auto* g = dynamic_cast<pv::GenericSlotParameter*>(parameterOf(synth, prefix + ".p" + juce::String(i))); g != nullptr && g->settingName() == name)
                return g;
        return nullptr;
    }

    void gestured(juce::RangedAudioParameter& p, float value)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost(value);
        p.endChangeGesture();
    }

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }
}

/** Bundle 1, the sound and the panel agree: E1, E4, E7, E8. */
class EditingAgreeTests final : public juce::UnitTest
{
public:
    EditingAgreeTests() : juce::UnitTest("Editing (WP15 bundle 1): Reset, a file, the padlock, a controller's steps", "Interface") {}

    EDITING_TEST_APART void resetGoesToTheTypesStart()
    {
        beginTest("E1: Reset puts a setting at its type's start, for the panel and for a host");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        struct Case { int layer, section, slot; const char* prefix; const char* type; const char* setting; };
        for (const auto& c : { Case { 1, 1, 0, "pB.p1", "Ladder", "Cutoff" }, Case { 0, 1, 0, "pA.p1", "SVF", "Cutoff" },
                               Case { 0, 3, 0, "pA.i1", "Delay", "Mix" } })
        {
            const int type = typeIndexOf(*synth, juce::String(c.prefix) + ".type", c.type);
            expect(type > 0, juce::String(c.prefix) + " has a " + c.type);
            model.setSlotType(c.layer, c.section, c.slot, type);
            auto* setting = settingNamed(*synth, c.prefix, c.setting);
            expect(setting != nullptr, juce::String(c.prefix) + " " + c.type + " has " + c.setting);
            if (setting == nullptr)
                continue;
            const float start = setting->currentTypeDefault();
            gestured(*setting, start > 0.5f ? 0.1f : 0.9f);
            model.resetToDefault(*setting);
            expectWithinAbsoluteError(static_cast<juce::RangedAudioParameter*>(setting)->getValue(), start, 1.0e-5f,
                                      juce::String("E1: ") + c.prefix + " " + c.type + " " + c.setting + " back at its type's start, not the bottom");
            expectWithinAbsoluteError(setting->getDefaultValue(), start, 1.0e-5f,
                                      juce::String("E1: a host's default for ") + c.prefix + " " + c.setting + " is the type's start");
        }
    }

    EDITING_TEST_APART void changeTypeLetsTheFileGo()
    {
        beginTest("E4: Change type lets the slot's own file go, except between Sample and Grain; Undo brings it back");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int sample = typeIndexOf(*synth, "pA.g1.type", "Sample"), grain = typeIndexOf(*synth, "pA.g1.type", "Grain"),
                  wavetable = typeIndexOf(*synth, "pA.g1.type", "Wavetable");
        expect(sample > 0 && grain > 0 && wavetable > 0, "the source types are there");
        model.setSlotType(0, 0, 0, sample);
        synth->setUserFile(0, 1, "Kits/mine.wav");
        model.setSlotType(0, 0, 0, grain);
        expectEquals(synth->getUserFile(0, 1), juce::String("Kits/mine.wav"), "Sample to Grain keeps the file: both play files");
        model.setSlotType(0, 0, 0, wavetable);
        expectEquals(synth->getUserFile(0, 1), juce::String(), "E4: Grain to Wavetable lets the file go, so no hidden file plays as a table");
        expect(synth->undo(), "one undo step");
        expectEquals(synth->getUserFile(0, 1), juce::String("Kits/mine.wav"), "E4: Undo brings the file back with the type");
        expectEquals(parameterOf(*synth, "pA.g1.type")->getCurrentValueAsText(), juce::String("Grain"));
    }

    EDITING_TEST_APART void padlockOnlyOnItsType()
    {
        beginTest("E7: the padlock shows only while the slot holds the type it was locked on");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        const int ladder = typeIndexOf(*synth, "pA.p1.type", "Ladder"), comb = typeIndexOf(*synth, "pA.p1.type", "Comb");
        expect(ladder > 0 && comb > 0, "the filter types are there");
        model.setSlotType(0, 1, 0, ladder);
        auto* first = parameterOf(*synth, "pA.p1.p1");
        synth->setLocked("pA.p1.p1", true);
        expect(synth->isLocked("pA.p1.p1") && model.isLocked(*first), "locked on Ladder");
        model.setSlotType(0, 1, 0, comb);
        expect(! synth->isLocked("pA.p1.p1"), "E7: the Comb's first setting is not the locked Cutoff");
        expect(! model.isLocked(*first), "E7: so its knob shows no padlock");
        expectEquals(synth->lockedOnType("pA.p1.p1"), juce::String("Ladder"), "the lock waits for the next Ladder");
        expectEquals(model.lockElsewhere(*first), juce::String("locked on Ladder"), "E7: the hint says where the lock is");
        model.setSlotType(0, 1, 0, ladder);
        expect(synth->isLocked("pA.p1.p1") && model.lockElsewhere(*first).isEmpty(), "a Ladder again: the padlock is back");
        // a lock set on another type takes the setting's place: one lock a setting
        model.setSlotType(0, 1, 0, comb);
        synth->setLocked("pA.p1.p1", true);
        expect(synth->isLocked("pA.p1.p1"), "locked on Comb now");
        expectEquals(synth->lockedOnType("pA.p1.p1"), juce::String("Comb"), "the Comb's lock replaced the Ladder's");
    }

    EDITING_TEST_APART void controllerMovesJoin()
    {
        beginTest("E8: a controller's sweep of one setting is one undo step, as the wheel's notches are");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        while (synth->canUndo())
            (void) synth->undo();
        // the knobs on no card hold the 8 macros: knob 1 turned 30 counts
        auto* macro = parameterOf(*synth, pv::macroParameterId(1));
        expect(macro != nullptr, "macro 1");
        if (macro == nullptr)
            return;
        gestured(*macro, 0.2f);
        const float before = macro->getValue();
        for (int i = 0; i < 30; ++i)
            model.turnKnobFromDevice(1, 1, false);
        expect(macro->getValue() > before + 0.1f, "the knob moved the macro");
        expect(synth->undo(), "an undo step");
        expectWithinAbsoluteError(macro->getValue(), before, 1.0e-5f, "E8: one undo takes the whole sweep back");
        expect(synth->canUndo(), "the step before the sweep is still there");

        // a knob with end stops tied to one setting, and a fader
        auto* cutoff = parameterOf(*synth, "pA.p1.p1");
        const float cutoffBefore = cutoff->getValue();
        for (int i = 1; i <= 20; ++i)
            model.moveSettingFromController("pA.p1.p1", (i - 1) * 3, i * 3);
        expect(std::abs(cutoff->getValue() - cutoffBefore) > 1.0e-3f, "the setting moved");
        expect(synth->undo(), "an undo step");
        expectWithinAbsoluteError(cutoff->getValue(), cutoffBefore, 1.0e-5f, "E8: one undo takes a controller's sweep of one setting back");
        auto* fader = parameterOf(*synth, coolsynth::parameters::ids::layerVolumeA);
        const float faderBefore = fader->getValue();
        for (int i = 1; i <= 20; ++i)
            model.moveFader(0, faderBefore * (1.0f - 0.02f * static_cast<float>(i)), false);
        expect(synth->undo(), "an undo step");
        expectWithinAbsoluteError(fader->getValue(), faderBefore, 1.0e-5f, "E8: one undo takes a fader's sweep back");
    }

    EDITING_TEST_APART void volumeKeysJoin()
    {
        beginTest("E8: Volume's arrow keys and wheel join into one undo step, as every other knob's do");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto* volume = dynamic_cast<coolsynth::controls::Knob*>(panel->board().map().find("volume"));
        auto* master = parameterOf(*synth, coolsynth::parameters::ids::volumeMaster);
        expect(volume != nullptr && master != nullptr, "the Volume knob");
        if (volume == nullptr || master == nullptr)
            return;
        volume->setFromOutside(0.5f);
        const float before = master->getValue();
        for (int i = 0; i < 10; ++i)
            (void) volume->keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        expect(master->getValue() < before - 1.0e-3f, "the keys turned Volume down");
        expect(synth->undo(), "an undo step");
        expectWithinAbsoluteError(master->getValue(), before, 1.0e-5f, "E8: one undo takes ten key steps on Volume back");
        editor.reset();
    }

    void runTest() override
    {
        resetGoesToTheTypesStart();
        changeTypeLetsTheFileGo();
        padlockOnlyOnItsType();
        controllerMovesJoin();
        volumeKeysJoin();
    }
};

static EditingAgreeTests editingAgreeTests;
