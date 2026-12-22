// 0.32.0 (D647): the panel rebuilt along the owner's rules of 21 and 22 December (docs/design/panel-direction-2026-12-22.md):
// the navigation row with Play and Editor as one pair, Layer B on demand and its menu, the full view, Init in the sound
// list; the Voices card following the picked layer, the Arp's Plays switch. 2026-12-22: the tiles, the card states, the
// Chord's wide state, the Matrix's columns and the pictures "PanelSnapshot (0.32.0)" went (the panel pictures show them).
// Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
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
    using coolsynth::panel::Board;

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

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A panel of the look (1 Ice, 0 Fresh): Controls, the Editor and Keys shown, layer A picked, the sound named. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Saw", bool editor = true)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = true;
        view.playOpen = ! editor;
        view.lidOpen = editor;
        view.keysFolded = false;
        view.showTab(0);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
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

    juce::String said(juce::Rectangle<int> r) { return juce::String(r.getX()) + ", " + juce::String(r.getY()) + ", " + juce::String(r.getWidth()) + " by " + juce::String(r.getHeight()); }

    /** A name's line of read_screen, without its name. */
    juce::String readOf(PanelEditor& panel, const juce::String& name)
    {
        for (auto line : juce::StringArray::fromLines(panel.describeForMcp(true)))
            if ((line = line.trimStart()).startsWith(name + ": "))
                return line.fromFirstOccurrenceOf(": ", false, false);
        return {};
    }

    bool clicked(PanelEditor& panel, const juce::String& name)
    {
        const bool ok = panel.clickForMcp(name).startsWith("Clicked");
        panel.frameNow();
        return ok;
    }
}
    namespace ids = coolsynth::parameters::ids;
}

class Release0320Tests final : public juce::UnitTest
{
public:
    Release0320Tests() : juce::UnitTest("0.32.0: the navigation row, Layer B on demand, tiles, card states and the full view", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        pairOfViews();
        layerOnDemand();
        fullView();
        oldStates();
        voicesFollow();
        plays();
        initInList();
    }

private:
    R320_TEST_APART void pairOfViews()
    {
        beginTest("Play and Editor: one pair, exactly one on; a state kept with both on opens in the Editor");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& view = o->synth->getViewState();
        expect(view.lidOpen && ! view.playOpen, "the Editor on");
        expect(r320::clicked(panel, "view.play"), "Play clicked");
        expect(view.playOpen && ! view.lidOpen, "Play on, the Editor off");
        expect(r320::clicked(panel, "view.play"), "Play clicked again");
        expect(view.playOpen && ! view.lidOpen, "a click on the lit one keeps it, as a pair of radio buttons");
        expect(r320::clicked(panel, "view.editor"), "Editor clicked");
        expect(view.playOpen != view.lidOpen, "exactly one on");
        expect(r320::readOf(panel, "view.controls").isNotEmpty() && r320::readOf(panel, "view.keys").isNotEmpty(), "Controls and Keys apart: " + r320::readOf(panel, "view.controls"));
        // the painted eye went
        expect(panel.board().map().find("view.eye") == nullptr, "no eye");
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
        beginTest("Layer B on demand: \"+ Layer B\" adds it; Delete layer; deleting A makes B the new A");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& model = synth.getInterfaceModel();
        synth.loadInit();
        panel.frameNow();
        expect(model.layerEmpty(1), "Init: no layer B");
        expect(r320::readOf(panel, "tab.layerB").contains("+ Layer B"), "the button reads + Layer B: " + r320::readOf(panel, "tab.layerB"));
        expect(r320::areaOf(panel.board(), "picture.B").isEmpty(), "no B row on the strip");
        expect(r320::clicked(panel, "tab.layerB"), "+ Layer B clicked");
        expect(! model.layerEmpty(1), "layer B added");
        expectEquals(synth.getViewState().tab, 1, "and picked");
        expect(! r320::areaOf(panel.board(), "picture.B").isEmpty(), "its row on the strip");
        // the menu: Copy to Layer B, Delete layer
        panel.board().editor().showLayerMenu(0);
        panel.frameNow();
        expect(panel.board().map().find("tab.layerA.menu") != nullptr, "the layer menu open");
        expect(r320::readOf(panel, "tab.layerA.menu").isNotEmpty(), "read_screen reads it");
        r320::put(synth, 1, 0, 0, "Noise");
        panel.frameNow();
        const auto typeOf = [&synth, &model](int layer)
        {
            const auto slots = model.slotsOf(0, layer);
            auto* p = slots.empty() ? nullptr : synth.getValueTreeState().getParameter(slots.front().typeId);
            return p != nullptr ? p->getCurrentValueAsText() : juce::String("<none>");
        };
        const auto bSound = typeOf(1);
        panel.board().deleteLayer(0);
        panel.frameNow();
        expect(model.layerEmpty(1), "A deleted while B existed: one layer, A");
        const auto aSound = typeOf(0);
        expectEquals(aSound, bSound, "B's sound is the new A");
        expect(r320::readOf(panel, "tab.layerB").contains("+ Layer B"), "+ Layer B again");
    }

    R320_TEST_APART void fullView()
    {
        beginTest("The full view: Amp EG's › opens it over the rows, which dim; ×, Escape and a click on the dimmed rows close it");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        expect(r320::clicked(panel, "card.A.AMPEG.grow"), "Amp EG's › clicked");
        expect(rack.unfolded().source() != nullptr, "its full view open");
        const auto words = r320::readOf(panel, "card.A.AMPEG.opened");
        logMessage(words);
        expect(words.contains("full view"), "read_screen: " + words);
        expect(! r320::areaOf(panel.board(), "card.A.AMPEG.opened.dim").isEmpty(), "the rows dimmed");
        expect(r320::clicked(panel, "card.A.AMPEG.opened.close"), "× clicked");
        expect(rack.unfolded().source() == nullptr, "× closes it");
        expect(r320::clicked(panel, "card.A.AMPEG.grow"), "opened again");
        expect(panel.keysForMcp({ "escape" }).isNotEmpty());
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "Escape closes it");
        expect(r320::clicked(panel, "card.A.AMPEG.grow"), "opened again");
        expect(r320::clicked(panel, "card.A.AMPEG.opened.dim"), "the dimmed rows clicked");
        expect(rack.unfolded().source() == nullptr, "a click on the dimmed rows closes it");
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

    R320_TEST_APART void voicesFollow()
    {
        beginTest("The Voices card follows the layer picked in the navigation row; no A / B of its own");
        auto o = r320::open(1, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        if (synth.getInterfaceModel().layerEmpty(1))
        {
            panel.board().addLayerB();
            panel.board().showPair(false);
            panel.frameNow();
        }
        expect(panel.board().map().find("closed.voices.layerA") == nullptr, "its A | B went");
        expect(r320::clicked(panel, "picture.A"), "Layer A picked on the strip");
        expect(r320::readOf(panel, "lane.layer").contains("Layer A"), r320::readOf(panel, "lane.layer")); // 0.34.0: the Layer lane
        expect(r320::clicked(panel, "picture.B"), "Layer B picked on the strip");
        expect(r320::readOf(panel, "lane.layer").contains("Layer B"), r320::readOf(panel, "lane.layer"));
    }

    R320_TEST_APART void plays()
    {
        beginTest("The Arp's Plays switch: three stops A, B, A+B; arp.layers.a, .b, .ab take theirs");
        auto o = r320::open(1, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        const auto textOf = [&synth] { return synth.getValueTreeState().getParameter(ids::arpLayers)->getCurrentValueAsText(); };
        for (const auto& [name, words] : { std::pair { "arp.layers.a", "A" }, std::pair { "arp.layers.b", "B" }, std::pair { "arp.layers.ab", "A+B" } })
        {
            expect(r320::clicked(panel, name), juce::String(name) + " clicked");
            expectEquals(textOf(), juce::String(words), name);
        }
    }

    R320_TEST_APART void initInList()
    {
        beginTest("Init at the very top of the sound list, under its own heading");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        expect(r320::clicked(panel, "sound.name"), "the sound's name clicked");
        const auto words = r320::readOf(panel, "list.init");
        expect(words.isNotEmpty(), "list.init: " + words);
        const auto init = r320::areaOf(panel.board(), "list.init");
        const auto browse = r320::areaOf(panel.board(), "list.browse");
        expect(! init.isEmpty() && (browse.isEmpty() || init.getY() <= browse.getY() + 40), "Init at the top: " + r320::said(init));
        expect(r320::clicked(panel, "list.init"), "Init clicked");
        expect(o->synth->getInterfaceModel().layerEmpty(1), "Init: one layer");
    }
};

static Release0320Tests release0320Tests;
