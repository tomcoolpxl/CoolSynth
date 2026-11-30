// What the old panel had and the new one lost (D404, D405, docs/design/interface-packages/OLD-PANEL-AUDIT.md): the
// closed lid's list after a card's click, where a sound loads, Panic, a controller's pads, the layer tabs' menu, the
// loading notice, idle knobs, the sources' names, the menus' columns. Group "Interface". The processors and editors
// live on the heap (MSVC Debug frames).

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/SoundList.h"
#include "presets/FactoryPresets.h"

namespace
{
    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** The list's rows as read_screen has them, without its title line. */
    juce::StringArray listRows(coolsynth::panel::SoundList& list)
    {
        auto lines = juce::StringArray::fromLines(list.says());
        lines.remove(0);
        lines.removeEmptyStrings();
        return lines;
    }
}

class PanelOldPartsTests final : public juce::UnitTest
{
public:
    PanelOldPartsTests() : juce::UnitTest("Panel: the old panel's parts", "Interface") {}

    void runTest() override
    {
        beginTest("The panel opens on Supersaw");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNamed("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& model = synth->getInterfaceModel();
        auto& view = synth->getViewState();

        beginTest("After a click on a source, filter or effect card the closed lid's list still shows the sounds (D404's fault)");
        {
            // the first filled card of each of layer A's rows: a source, a filter, an effect (an insert or a master one)
            juce::StringArray cards;
            for (int section : { 0, 1, 3 })
            {
                const auto slots = model.slotsOf(section, 0);
                for (std::size_t i = 0; i < slots.size(); ++i)
                    if (! slots[i].empty)
                    {
                        cards.add("card." + juce::String(slots[i].code.startsWith("F") ? "M" : "A") + "." + slots[i].code);
                        break;
                    }
            }
            expectEquals(cards.size(), 3, "Supersaw has a source, a filter and an effect: " + cards.joinIntoString(", "));
            for (const auto& card : cards)
            {
                if (! view.lidOpen)
                    expect(panel->clickForMcp("lid").startsWith("Clicked"));
                expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
                const auto said = panel->clickForMcp(card);
                expect(said.startsWith("Clicked"), card + ": " + said);
                expect(model.view() == coolsynth::ui::InterfaceModel::View::section, card + " puts a controller's knobs on it");
                expect(panel->clickForMcp("lid").startsWith("Clicked"));
                expect(! view.lidOpen);
                panel->frameNow();
                const auto rows = listRows(board.soundList());
                expect(rows.size() > 2, card + ": the list has rows: " + board.soundList().says());
                expect(rows.joinIntoString("\n").contains("Supersaw"), card + ": the playing sound's room");
                // the list works as one: a click on its Back row goes to the rooms, though the model is in a section
                expect(panel->clickForMcp("row.1").startsWith("Clicked"));
                panel->frameNow();
                expect(listRows(board.soundList()).joinIntoString("\n").contains("Main Stage"), "the rooms: " + board.soundList().says());
                expect(model.view() == coolsynth::ui::InterfaceModel::View::section, "the controller's knobs stay on the card");
                // and back into the room, by its row
                const auto rooms = model.browserList();
                const int room = rooms.rows.indexOf("Main Stage");
                expect(room >= 0);
                expect(panel->clickForMcp("row." + juce::String(room + 1)).startsWith("Clicked"));
                panel->frameNow();
                expect(model.inCategory() && listRows(board.soundList()).joinIntoString("\n").contains("Supersaw"));
            }
            // the computer's keys work the list too, with the lid closed
            const auto before = model.browserList().cursor;
            expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::downKey)));
            expectEquals(model.browserList().cursor, before + 1, "down moves the list's cursor");
            expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::upKey)));
            expectEquals(model.browserList().cursor, before);
            expect(model.view() == coolsynth::ui::InterfaceModel::View::section);
        }

        beginTest("A single-layer sound loads into the layer whose tab was last in view; a card's click does not change it (D404)");
        {
            const auto loadFromList = [&](const juce::String& sound)
            {
                // found by the search and clicked in the closed lid's list
                board.typeSearch(sound);
                const int row = model.browserList().rows.indexOf(sound);
                expect(row >= 0, sound + " found");
                expect(panel->clickForMcp("row." + juce::String(row + 1)).startsWith("Clicked"));
                board.typeSearch({});
                panel->frameNow();
            };
            for (const char* single : { "Moog Bass", "Glass Bell" })
                expect(presetNamed(single) >= 0 && ! SynthAudioProcessor::isCombination(presetNamed(single)), juce::String(single) + " is one layer's sound");
            expectEquals(model.loadLayer(), 0, "layer A at the start");
            const auto aBefore = synth->layerSound(0).name;
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
            expect(panel->clickForMcp("tab.layerB").startsWith("Clicked"));
            expectEquals(model.loadLayer(), 1, "layer B's tab in view");
            expect(panel->clickForMcp("tab.matrix").startsWith("Clicked"));
            expectEquals(model.loadLayer(), 1, "the Matrix is no layer: still the last layer tab's");
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
            loadFromList("Moog Bass");
            expectEquals(synth->layerSound(1).name, juce::String("Moog Bass"), "into layer B");
            expectEquals(synth->layerSound(0).name, aBefore, "layer A plays on");
            expect(board.soundList().says().contains("Clear layer B") || model.inCategory(), "the list is about layer B");

            // a card of layer A clicked, as the rack does it, and a MiniLab's Home pad: the sounds still load into B
            model.openSlot(0, 0, 0);
            expectEquals(model.part(), 0, "the controller's knobs on layer A's card");
            expectEquals(model.loadLayer(), 1, "a card's click does not move where sounds load");
            model.togglePart();
            expectEquals(model.loadLayer(), 1, "nor the MiniLab's Home pad");
            loadFromList("Glass Bell");
            expectEquals(synth->layerSound(1).name, juce::String("Glass Bell"), "into layer B again");
            expectEquals(synth->layerSound(0).name, aBefore);

            // layer A's tab: into A, and a click on one of its cards keeps it there
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
            expect(panel->clickForMcp("card.A.G1").startsWith("Clicked"));
            expectEquals(model.loadLayer(), 0);
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
            loadFromList("Moog Bass");
            expectEquals(synth->layerSound(0).name, juce::String("Moog Bass"), "into layer A");
            expectEquals(synth->layerSound(1).name, juce::String("Glass Bell"), "layer B plays on");

            // a reset: layer A again
            synth->getViewState().showTab(1);
            expectEquals(model.loadLayer(), 1);
            model.resetView();
            expectEquals(model.loadLayer(), 0, "after a reset, layer A");
            synth->setCurrentProgram(presetNamed("Supersaw"));
            panel->frameNow();
        }
    }
};

static PanelOldPartsTests panelOldPartsTests;
