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
    }
};

static PanelOldPartsTests panelOldPartsTests;
