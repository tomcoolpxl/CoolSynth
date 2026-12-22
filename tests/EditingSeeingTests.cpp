// The editing review's bundle 5 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md): seeing what the panel
// holds. E10, one layer in view: a tab opened takes the card pressed last, a controller's knobs and GLIDE with it, and the
// arp's sound-wide knobs say so (0.11.0: on the lid closed's Arp lane, the Notes card gone); E11, an off slot's knobs idle and its screen dim; E15, a folded card's "N more"
// with a dot for a hidden modulation and the changed settings in its hint, a chip that unfolds the modulator row, row
// labels that light as buttons; E16, Rename… in a macro's menu and a Free macro that turns. Group "Interface". The
// processors and the editor live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define SEEING_TEST_APART __declspec(noinline)
#else
 #define SEEING_TEST_APART
#endif

namespace
{
    namespace sv3 = coolsynth::synth::v3;
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;
    using coolsynth::ui::RoutingRow;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** The editor on Supersaw with the lid open on layer A; null when it is no panel. */
    struct Open
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    Open openOnLayerA()
    {
        Open o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            o.panel->board().setShowingForTesting(true);
            if (! o.synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view ("lid" leads to view.editor)
                (void) o.panel->clickForMcp("lid");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->frameNow();
        }
        return o;
    }

    void setValue(juce::RangedAudioParameter& p, float v)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost(v);
        p.endChangeGesture();
    }

    /** A name's line in the map, as read_screen prints it after "name: "; empty when the name is not there. */
    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    const juce::String renameRow(juce::CharPointer_UTF8("Rename\xe2\x80\xa6"));
}

class EditingSeeingTests final : public juce::UnitTest
{
public:
    EditingSeeingTests() : juce::UnitTest("Editing (WP15 bundle 5): one layer in view, an off slot idle, folds that show, macros named", "Interface") {}

    SEEING_TEST_APART void chipUnfoldsRow()
    {
        beginTest("E15: a chip clicked with the modulator row folded unfolds the row; the effects keep their place");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& view = o.synth->getViewState();
        expect(o.panel->clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(view.modulatorRowFolded);
        expect(o.panel->clickForMcp("source.lfo1").startsWith("Clicked"));
        o.panel->frameNow();
        // 0.29.0 (item 11): a tile chooses while the card is hidden without showing it; the eye shows it
        expect(view.modulatorRowFolded, "the card stays hidden");
        expect(o.panel->clickForMcp("mods.eye").startsWith("Clicked"));
        o.panel->frameNow();
        expect(! view.modulatorRowFolded, "the eye shows the card");
        expect(board.rack().row(2).isVisible(), "the effects stay");
        expectEquals(view.selectedModulator, juce::String("lfo1"), "on LFO 1");
        o.editor.reset();
    }

    SEEING_TEST_APART void oneLayerInView()
    {
        beginTest("E10: opening a tab moves the card pressed last and a controller's knobs to that layer; GLIDE follows the tab");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& model = synth.getInterfaceModel();
        auto& map = o.panel->board().map();
        synth.copyLayer(0, 1); // B plays what A plays: the same cards
        o.panel->frameNow();
        const auto glideId = [&]
        {
            auto* k = dynamic_cast<Knob*>(map.find("glide"));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };

        // the same slot on the other layer: kept there
        expect(o.panel->clickForMcp("tab.layerB").startsWith("Clicked"));
        o.panel->frameNow();
        expect(o.panel->clickForMcp("card.B.P1").startsWith("Clicked"));
        o.panel->frameNow();
        expectEquals(model.knobsCard().layer, 1, "B's card pressed");
        expectEquals(glideId(), pv::voiceParameterId(pv::Part::b, "glide"), "GLIDE is B's");
        expect(o.panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        o.panel->frameNow();
        const auto onA = model.knobsCard();
        expect(onA.layer == 0 && onA.section == 1 && onA.slot == 0, "A's P1: " + juce::String(onA.layer) + " " + juce::String(onA.section) + " " + juce::String(onA.slot));
        expectEquals(glideId(), pv::voiceParameterId(pv::Part::a, "glide"), "GLIDE follows the tab");
        expect(map.find("card.A.P1") != nullptr && o.panel->board().rack().row(1).outlinedCard().isEmpty() == ! model.controllerSetUp(),
               "the outline on A's card when a controller is set up");

        // a slot the layer does not fill: its first filled card
        setValue(*synth.getValueTreeState().getParameter("pA.p1.type"), 0.0f); // A's P1 Off
        o.panel->frameNow();
        expect(o.panel->clickForMcp("tab.layerB").startsWith("Clicked"));
        o.panel->frameNow();
        expect(o.panel->clickForMcp("card.B.P1").startsWith("Clicked"));
        o.panel->frameNow();
        expect(o.panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        o.panel->frameNow();
        const auto cards = model.cardsOf(0);
        expect(! cards.empty() && model.knobsCard() == cards.front(), "A's first filled card");

        // the Matrix tab leaves it where it is
        expect(o.panel->clickForMcp("tab.matrix").startsWith("Clicked"));
        o.panel->frameNow();
        expectEquals(model.knobsCard().layer, 0, "the Matrix keeps the layer");
        expect(o.panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        o.editor.reset();
    }

    SEEING_TEST_APART void notesSoundWide()
    {
        // 0.11.0 (WP34): the Notes card is gone; the arp's and chord's knobs are on the Arp and Chord lanes only, so the
        // check moved there. 0.29.0: one arp for the sound, whichever layer is in view; each layer's Arp switch (the
        // Voices lane's) says whether it plays that layer. (PanelArpBoxTests walks the lanes' words in full.)
        beginTest("E10: the arp's knobs are the sound's, whichever layer is in view (the Play view's Arp lane, 0.29.0)");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        namespace ids = coolsynth::parameters::ids;
        auto& map = o.panel->board().map();
        // 0.25.0 (D604): the lanes are the Play view's (were the closed lid's)
        if (! o.synth->getViewState().playOpen)
            expect(o.panel->clickForMcp("view.play").startsWith("Clicked"), "the Play view shown");
        const auto boundId = [&map](const char* nameText)
        {
            auto* k = dynamic_cast<Knob*>(map.find(nameText));
            return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
        };
        for (int layer = 0; layer < 2; ++layer)
        {
            o.synth->getInterfaceModel().setLoadLayer(layer);
            o.panel->frameNow();
            expect(lineOf(map, "lane.arp").contains("the sound's arp"), lineOf(map, "lane.arp"));
            expectEquals(boundId("arp.rate"), juce::String(ids::arpRateDivision), "the Arp lane's Div is the sound's");
            expectEquals(boundId("chord.type"), pv::soundChordParameterId("type"), "the Chord lane's Chord is the sound's");
            expect(lineOf(map, "arp.layers.ab").startsWith("button, Arp layers A+B"), lineOf(map, "arp.layers.ab")); // 0.31.0: the arp's Layers, the same on either tab
        }
        o.synth->getInterfaceModel().setLoadLayer(0);
        o.editor.reset();
    }

    SEEING_TEST_APART void renameMacro()
    {
        beginTest("E16: Rename in a macro's menu, kept with the sound, one undo step; an empty name gives the default back");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& board = o.panel->board();
        auto& map = board.map();
        auto& menu = board.menu();
        auto& box = board.smallBox();
        auto* k = dynamic_cast<Knob*>(map.find("macro.1"));
        expect(k != nullptr);
        if (k == nullptr)
            return;
        const auto nameBefore = synth.macroNames()[0];
        const auto shownBefore = k->name;

        expect(o.panel->clickForMcp("macro.1.menu").startsWith("Clicked"));
        expect(menu.showing() && map.find("macro.1.menu." + renameRow) != nullptr, "Rename in the macro's menu");
        expect(o.panel->clickForMcp("macro.1.menu." + renameRow).startsWith("Clicked"));
        expect(box.showing() && box.mode() == coolsynth::panel::SmallBox::Mode::rename, "the Rename box");
        expectEquals(box.getTitle(), juce::String("Rename macro"));
        expectEquals(box.field().getText(), shownBefore, "its name to start from");
        expect(o.panel->clickForMcp("rename.field", {}, "Grit").startsWith("Clicked"));
        expect(lineOf(map, "rename").contains("macro"), lineOf(map, "rename"));
        expect(o.panel->clickForMcp("rename.Rename").startsWith("Clicked"));
        o.panel->frameNow();
        expectEquals(synth.macroNames()[0], juce::String("Grit"));
        expectEquals(k->name, juce::String("Grit"), "the knob's name");
        expect(lineOf(map, "macro.1").contains("Grit"), lineOf(map, "macro.1"));
        expect(synth.getUndoLabel().contains("Rename Macro 1"), synth.getUndoLabel());
        expect(synth.isPatchDirty(), "the sound edited");

        // kept with the sound: the state's names
        {
            juce::MemoryBlock state;
            synth.getStateInformation(state);
            auto other = std::make_unique<SynthAudioProcessor>();
            other->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            expectEquals(other->macroNames()[0], juce::String("Grit"), "a project keeps it");
        }

        // one undo step, and back
        expect(synth.undo());
        o.panel->frameNow();
        expectEquals(synth.macroNames()[0], nameBefore, "undone");
        expect(synth.redo());
        o.panel->frameNow();
        expectEquals(synth.macroNames()[0], juce::String("Grit"), "redone");

        // the name's right click opens the same menu
        expect(o.panel->clickForMcp("macro.1.name.menu").startsWith("Clicked"));
        expect(menu.showing() && menu.spec().mapName == "macro.1.menu", menu.spec().mapName);
        // an empty name: the default back; a comma kept out of the saved list
        expect(o.panel->clickForMcp("macro.1.menu." + renameRow).startsWith("Clicked"));
        expect(o.panel->clickForMcp("rename.field", {}, " ").startsWith("Clicked"));
        expect(o.panel->clickForMcp("rename.Rename").startsWith("Clicked"));
        o.panel->frameNow();
        expect(synth.macroNames()[0].isEmpty(), "no name: " + synth.macroNames()[0]);
        expect(k->name != "Grit" && k->name.isNotEmpty(), "its default: " + k->name);
        synth.renameMacro(1, "Dirt, Grit");
        o.panel->frameNow();
        expectEquals(synth.macroNames()[1], juce::String("Dirt  Grit"), "no comma in a name");
        o.editor.reset();
    }

    void runTest() override
    {
        chipUnfoldsRow();
        oneLayerInView();
        notesSoundWide();
        renameMacro();
    }
};

static EditingSeeingTests editingSeeingTests;
