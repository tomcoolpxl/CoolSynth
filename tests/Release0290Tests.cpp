// 0.29.0 (D633, D634): the designer's note of 20 December 2026 on the panel. The scope's padlock pinning the module with
// its trace live; a macro's place cleared by its x. 2026-12-22: the layout, colour and ring checks and the pictures
// "PanelSnapshot (0.29.0)" went (the panel pictures show them). Processors and editors on the heap, each check in a
// member function of its own (MSVC Debug frames).

#include <memory>
#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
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
    using coolsynth::panel::Board;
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

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A panel of the look (1 Ice, 0 Fresh): Controls, Editor and Keys open, layer A's tab, the sound as made by `make`. */
    std::unique_ptr<Opened> open(int look, void (*make)(SynthAudioProcessor&) = designersSound)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        auto& view = o->synth->getViewState();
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
            make(*o->synth);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    bool shownOn(const juce::Component* c, const juce::Component* topmost)
    {
        for (auto* at = c; at != nullptr && at != topmost; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> areaOf(Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    /** A name's line of read_screen, without its name. */
    juce::String readOf(PanelEditor& panel, const juce::String& name)
    {
        auto wanted = name; // a second name reads as the name it stands for
        for (const auto& a : panel.board().map().allAliases())
            if (a.alias == name)
                wanted = a.name;
        const auto screen = panel.describeForMcp(true);
        for (auto line : juce::StringArray::fromLines(screen))
            if ((line = line.trimStart()).startsWith(wanted + ": "))
                return line.fromFirstOccurrenceOf(": ", false, false);
        return {};
    }
}
}

using Kind = r290::Kind;

class Release0290Tests final : public juce::UnitTest
{
public:
    Release0290Tests() : juce::UnitTest("0.29.0: the designer's note of 20 December on the panel", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        scopeLock();
        macroCross();
    }

private:
    R290_TEST_APART void scopeLock()
    {
        beginTest("Item 2: the padlock pins the module, a chip or the scope does not move it, read_screen says it");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& play = panel.board().playStrip();
        expect(panel.clickForMcp("chain.A.P1").startsWith("Clicked"), "the Ladder's chip");
        expect(panel.clickForMcp("scope.lock").startsWith("Clicked"), "locked");
        expect(play.scopeLocked() && play.chosenStage() == "A.P1", "locked to the Ladder: " + play.chosenStage());
        (void) panel.clickForMcp("chain.A.G1");
        (void) panel.clickForMcp("scope");
        expect(play.scopeLocked() && play.chosenStage() == "A.P1", "a chip and the scope leave it: " + play.chosenStage());
        const auto lock = r290::readOf(panel, "scope.lock");
        expect(lock.contains("locked to") && lock.contains("the trace live"), lock);
        logMessage("scope.lock: " + lock);
        logMessage("scope: " + r290::readOf(panel, "scope"));
        expect(panel.clickForMcp("scope.lock").startsWith("Clicked") && ! play.scopeLocked(), "unlocked");
        // nothing chosen: the lock pins layer A's Amp
        (void) panel.clickForMcp("chain.A.G1"); // a second click on the chosen chip: the output
        expect(panel.clickForMcp("scope.lock").startsWith("Clicked"));
        logMessage("locked with the output on the scope: " + play.chosenStage());
        (void) panel.clickForMcp("scope.lock");
    }

    R290_TEST_APART void macroCross()
    {
        beginTest("Item 5: a macro's place has the x; a click clears the macro, one undo step; read_screen says Clear");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& model = o->synth->getInterfaceModel();
        expect(model.knobKind(4) == Kind::macro, "knob 4 a macro");
        const auto read = r290::readOf(panel, "macro.4.unpin");
        expect(read.contains("button, x at the place's top right: Clear "), read);
        expect(! r290::areaOf(panel.board(), "macro.4.x").isEmpty(), "macro.4.x names it too");
        const auto answer = panel.clickForMcp("macro.4.unpin");
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(model.knobKind(4) == Kind::free, "cleared: knob 4 free");
        expect(o->synth->undo(), "one undo step");
        panel.frameNow();
        expect(model.knobKind(4) == Kind::macro, "undone: the macro again");
    }
};

static Release0290Tests release0290Tests;
