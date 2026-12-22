// What the old panel had and the new one lost (D404, D405, docs/design/interface-packages/OLD-PANEL-AUDIT.md): the
// closed lid's list after a card's click, where a sound loads, Panic, a controller's pads, the layer tabs' menu, the
// loading notice, idle knobs, the sources' names, the menus' columns. Group "Interface". The processors and editors
// live on the heap (MSVC Debug frames).
// 0.25.0 (D604): the closed lid's list is the sound list's popup under the sound's name; the Always knobs and the tab
// row's Balance, Detune and Spread are the top card's sliders; the closed lid's lanes are the Play view's.

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Sources.h"
#include "synth/v3/Modulation.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/TopLayout.h"
#include "ui/controls/Knob.h"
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

    /** The list's rows as read_screen has them, without its title line (0.25.0, D604: and the popup's line before it,
        open or closed and its room line). */
    juce::StringArray listRows(coolsynth::panel::SoundList& list)
    {
        auto lines = juce::StringArray::fromLines(list.says());
        lines.removeRange(0, 2);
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

        // 0.25.0 (D604): the list is the popup the sound's name opens; the Editor stays shown
        beginTest("After a click on a source, filter or effect card the sound list still shows the sounds (D404's fault)");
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
                (void) board.closeSoundList();
                expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
                const auto said = panel->clickForMcp(card);
                expect(said.startsWith("Clicked"), card + ": " + said);
                expect(model.view() == coolsynth::ui::InterfaceModel::View::section, card + " puts a controller's knobs on it");
                if (! board.soundListOpen())
                    expect(panel->clickForMcp("sound.name").startsWith("Clicked"), "the sound's name opens the list");
                expect(board.soundListOpen(), card + ": the list's popup open");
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
            // the computer's keys work the list too, its popup open and clicked last; the cursor loads the sound it lands on (D389)
            const auto before = model.browserList().cursor;
            expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::downKey)));
            expectEquals(model.browserList().cursor, before + 1, "down moves the list's cursor");
            expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::upKey)));
            expectEquals(model.browserList().cursor, before);
            expect(model.view() == coolsynth::ui::InterfaceModel::View::section);
            // up landed on Supersaw again and loaded it whole (WP14): the whole sound was asked for, no notice of
            // both layers replaced
            panel->frameNow();
            expect(! board.hintLine().says().contains("uses both layers"), board.hintLine().says());
            board.setNotice({}, 0);
            (void) board.closeSoundList();
        }

        beginTest("The sound list loads the whole sound, whichever layer tab was last in view; it has no Into (WP14, was D404)");
        {
            const auto loadFromList = [&](const juce::String& sound)
            {
                // found by the search and clicked in the list's popup (0.25.0; the closed lid's list before)
                if (! board.soundListOpen())
                    expect(panel->clickForMcp("sound.name").startsWith("Clicked"), "the sound's name opens the list");
                board.typeSearch(sound);
                const int row = model.browserList().rows.indexOf(sound);
                expect(row >= 0, sound + " found");
                expect(panel->clickForMcp("row." + juce::String(row + 1)).startsWith("Clicked"));
                board.typeSearch({});
                panel->frameNow();
            };
            for (const char* single : { "Moog Bass", "Glass Bell" })
                expect(presetNamed(single) >= 0 && ! SynthAudioProcessor::isCombination(presetNamed(single)), juce::String(single) + " is one layer's sound");
            synth->loadSoundIntoLayer(presetNamed("Glass Bell"), 1); // two layers playing
            expect(! model.layerEmpty(1), "layer B plays");
            expect(panel->clickForMcp("tab.layerB").startsWith("Clicked"));
            expectEquals(model.loadLayer(), 1, "layer B's tab in view");
            loadFromList("Moog Bass");
            expectEquals(synth->layerSound(0).name, juce::String("Moog Bass"), "the whole sound: Moog Bass in layer A");
            expect(model.layerEmpty(1) && synth->layerSound(1).name.isEmpty(), "and layer B empty, as Moog Bass is saved");
            // 0.32.0 (D647): an empty layer B has no tab ("+ Layer B"), so the view falls back to layer A
            expectEquals(model.loadLayer(), 0, "layer B emptied by the load: its tab gone, layer A in view");
            panel->frameNow();
            const auto screen = panel->describeForMcp();
            expect(! screen.contains("list.intoA") && ! screen.contains("list.intoB"), "no Into on the list");

            // the search field's empty text whole beside By room and By kind (D414)
            {
                auto& field = board.soundList().searchField();
                expectEquals(field.getTextToShowWhenEmpty(), juce::String("Search sounds"));
                const float words = juce::GlyphArrangement::getStringWidth(field.getFont(), field.getTextToShowWhenEmpty());
                const float room = static_cast<float>(field.getWidth() - field.getLeftIndent() - field.getBorder().getLeftAndRight()); // 0.18.1: less the ×'s room
                logMessage("the search field's empty text: " + juce::String(words, 1) + " of " + juce::String(room, 1));
                expect(words <= room, "\"Search sounds\" is never cut: " + juce::String(words, 1) + " of " + juce::String(room, 1));
            }

            (void) board.closeSoundList();
            // a reset: layer A's tab again
            synth->getViewState().showTab(1);
            expectEquals(model.loadLayer(), 1);
            model.resetView();
            expectEquals(model.loadLayer(), 0, "after a reset, layer A");
            synth->setCurrentProgram(presetNamed("Supersaw"));
            panel->frameNow();
        }

        // 0.25.0 (D604): Balance, Detune and Spread left the tab row for the top card's sliders; 0.34.0 (D667): they left
        // the strip for the Layer lane, Brightness and Space the low row's sliders (182 to 210); the tabs on the bar's
        // left plate, shown in every view
        beginTest("Brightness and Space as the low row's sliders, set and undone; Solo and Muted as tags on the tabs (D406, D604, D667)");
        {
            panel->frameNow();
            auto& map = board.map();
            auto& panelEditor = board.editor();
            const std::array<std::pair<const char*, const char*>, 2> settings { std::pair { "brightness", coolsynth::parameters::ids::brightness },
                                                                                { "space", coolsynth::parameters::ids::space } };
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            const auto sliderRow = coolsynth::panel::topLayout::lowRow().getSmallestIntegerContainer();
            for (const auto& [nameText, id] : settings)
            {
                auto* k = dynamic_cast<coolsynth::controls::Knob*>(map.find(nameText));
                auto* p = synth->getValueTreeState().getParameter(id);
                expect(k != nullptr && p != nullptr && k->parameter() == p, juce::String(nameText) + " in the map, a slider bound to its setting");
                if (k == nullptr || p == nullptr)
                    continue;
                // its item (name, slider, value) in the low row
                const auto at = board.getLocalArea(k, k->getLocalBounds());
                expect(at.getY() >= sliderRow.getY() && at.getBottom() <= sliderRow.getBottom(), juce::String(nameText) + " in the low row: " + at.toString());
                const float before = p->getValue();
                k->setFromOutside(0.75f);
                expect(std::abs(p->getValue() - 0.75f) < 1.0e-4f, juce::String(nameText) + " set from outside");
                panel->frameNow();
                // 0.25.0: the value as the slider prints it, with its space ("B 50 %")
                expect(k->hint() == k->name + ": " + k->shownValue() + dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset" + dot + "right-click: menu",
                       k->hint());
                expect(synth->undo(), "one undo step");
                expect(std::abs(p->getValue() - before) < 1.0e-4f, juce::String(nameText) + " back");
            }
            auto* layerA = map.find("tab.layerA");
            auto* layerB = map.find("tab.layerB");
            const int widthBefore = layerA != nullptr ? layerA->getWidth() : 0;
            expect(panelEditor.tagOf(0).isEmpty() && panelEditor.tagOf(1).isEmpty(), "no tags while neither layer is soloed");
            model.doLayerAction(6, 0); // Solo on layer A, as its tab's menu does
            panel->frameNow();
            expectEquals(panelEditor.tagOf(0), juce::String("Solo"));
            expectEquals(panelEditor.tagOf(1), juce::String("Muted"));
            // the Solo tag's word on its ground, on a chosen and an unchosen tab, in both themes: WCAG's 4.5 for small text (D414)
            for (const auto& [palette, theme] : { std::pair { coolsynth::kit::fresh(), "fresh" }, std::pair { coolsynth::kit::ice(), "ice" } })
                for (const bool chosen : { true, false })
                {
                    using coolsynth::panel::Editor;
                    const float ratio = coolsynth::kit::contrastRatio(Editor::soloWord(palette, chosen), Editor::soloGround(palette, chosen));
                    logMessage(juce::String("Solo on ") + (chosen ? "the lit" : "an unlit") + " tab, " + theme + ": contrast " + juce::String(ratio, 2));
                    expect(ratio >= 4.5f, juce::String("Solo's word on its tag, ") + theme + ": " + juce::String(ratio, 2));
                }
            // 0.32.0 (D647): the navigation row's buttons keep one fill, lit or not (the light says it), so the Solo tag
            // has one look on both (WP29's swap on the lit tab went with the tabs' lit fill)
            expect(panelEditor.soloGround(coolsynth::kit::fresh(), true) == panelEditor.soloGround(coolsynth::kit::fresh(), false)
                       && panelEditor.soloWord(coolsynth::kit::fresh(), true) == panelEditor.soloWord(coolsynth::kit::fresh(), false),
                   "Solo's tag alike on the lit and the unlit button");
            // pictures of the row, beside the test program: as it stands, and with Solo's tab the chosen one (D414)
            const int tabBefore = view.tab;
            for (const bool soloLit : { false, true })
            {
                if (soloLit)
                    expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
                for (int t = 0; t < 2; ++t)
                {
                    board.setSkin(t, true);
                    panel->frameNow();
                    auto image = board.createComponentSnapshot({ 0, 232, 1280, 48 }, true, 2.0f); // 0.25.0: the bar (D604)
                    const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory()
                                          .getChildFile(juce::String("panel-tabs-solo") + (soloLit ? "-lit" : "") + (t == 0 ? "" : "-ice") + ".png");
                    file.deleteFile();
                    juce::FileOutputStream out(file);
                    juce::PNGImageFormat().writeImageToStream(image, out);
                }
            }
            board.setSkin(0, true);
            expect(panel->clickForMcp(tabBefore == 1 ? "tab.layerB" : tabBefore == 2 ? "tab.matrix" : "tab.layerA").startsWith("Clicked"));
            panel->frameNow();
            if (layerA != nullptr && layerB != nullptr)
            {
                expect(layerA->getWidth() > widthBefore, "layer A's tab wider with its tag");
                // 0.25.0 (D604, TopLayout.h): Layer A and Layer B one joined pair, touching 1 apart (was 8 apart)
                expectEquals(layerB->getX() - layerA->getRight(), 1, "the pair still joined, 1 apart");
            }
            model.doLayerAction(6, 0); // and off
            panel->frameNow();
            expect(panelEditor.tagOf(0).isEmpty() && panelEditor.tagOf(1).isEmpty(), "Solo off: no tags");
        }

        beginTest("The Pitch and Mod strips left of the keys: Pitch springs back, Mod stays; their hint lines name and value only (D406)");
        {
            auto& map = board.map();
            auto& keysRow = board.keysRow();
            auto* pitch = dynamic_cast<coolsynth::panel::KeysRow::Strip*>(map.find("keys.pitch"));
            auto* mod = dynamic_cast<coolsynth::panel::KeysRow::Strip*>(map.find("keys.mod"));
            expect(pitch != nullptr && mod != nullptr, "keys.pitch and keys.mod in the map");
            if (pitch != nullptr && mod != nullptr)
            {
                expect(pitch->getParentComponent() == &keysRow && pitch->getRight() < keysRow.keyboard().getX() && mod->getRight() < keysRow.keyboard().getX(),
                       "left of the keys, in their row");
                expectEquals(pitch->getHeight(), keysRow.keyboard().getHeight(), "as high as the keys (0.25.1: the designer's 56 each, the keys fill their ground)");
                expectEquals(pitch->getHelpText(), juce::String("Pitch bend: 0"));
                const auto at = [](juce::Component& c, float y) { return juce::Point<float>(static_cast<float>(c.getWidth()) * 0.5f, y); };
                const auto mouse = [](juce::Component& c, juce::Point<float> p, bool dragged)
                {
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent(source, p, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p, now, 1, dragged);
                };
                pitch->mouseDown(mouse(*pitch, at(*pitch, 5.0f), false));
                pitch->mouseDrag(mouse(*pitch, at(*pitch, 4.0f), true));
                expect(pitch->value() > 0.99f && pitch->bendValue() == 16383, "dragged to the top: the bend's top");
                expect(! pitch->getHelpText().contains("drag") && pitch->getHelpText().startsWith("Pitch bend: "), pitch->getHelpText());
                pitch->mouseUp(mouse(*pitch, at(*pitch, 4.0f), true));
                expect(pitch->value() == 0.0f && pitch->bendValue() == 8192, "let go: back at rest");
                expectEquals(pitch->getHelpText(), juce::String("Pitch bend: 0"));
                juce::String said;
                // in semitones by the bend range of the layer in view (D414)
                {
                    const auto& viewState = synth->getViewState();
                    const auto part = (viewState.tab == 2 ? viewState.lastLayerTab : viewState.tab) == 1 ? coolsynth::parameters::v3::Part::b : coolsynth::parameters::v3::Part::a;
                    auto* range = dynamic_cast<juce::RangedAudioParameter*>(synth->getValueTreeState().getParameter(coolsynth::parameters::v3::playParameterId(part, "bendRange")));
                    expect(range != nullptr, "the layer in view's bend range");
                    if (range != nullptr)
                    {
                        const float before = range->getValue();
                        range->setValueNotifyingHost(range->convertTo0to1(2.0f));
                        expect(pitch->setFromOutside(0.875f, said));
                        expectEquals(pitch->getHelpText(), juce::String("Pitch bend: +1.5 st"), "three quarters up, Bend 2");
                        expect(pitch->setFromOutside(0.0f, said));
                        expectEquals(pitch->getHelpText(), juce::String("Pitch bend: -2.0 st"), "all the way down, Bend 2");
                        range->setValueNotifyingHost(range->convertTo0to1(12.0f));
                        expect(pitch->setFromOutside(0.875f, said));
                        expectEquals(pitch->getHelpText(), juce::String("Pitch bend: +9.0 st"), "three quarters up, Bend 12");
                        range->setValueNotifyingHost(range->convertTo0to1(2.0f));
                        keysRow.poll();
                        expectEquals(pitch->getHelpText(), juce::String("Pitch bend: +1.5 st"), "the range changed while bent: the hint follows");
                        range->setValueNotifyingHost(before);
                        expect(pitch->setFromOutside(0.5f, said));
                        expectEquals(pitch->getHelpText(), juce::String("Pitch bend: 0"), "at rest");
                    }
                }
                expect(mod->setFromOutside(0.35f, said));
                expectEquals(mod->getHelpText(), juce::String("Mod wheel: 35 %"));
                mod->mouseUp(mouse(*mod, at(*mod, 30.0f), true));
                expectWithinAbsoluteError(mod->value(), 0.35f, 1.0e-4f, "Mod stays where it was left");
                expect(mod->setFromOutside(0.0f, said));
                board.toggleKeys();
                expect(! pitch->isShowing() && ! keysRow.isVisible(), "folded away with the keys");
                board.toggleKeys();
            }
        }

        beginTest("The card a controller's knobs are on: outlined with 1 to 8 while a controller is set up; the browse knob steps it with the Editor shown, scrolls the list with it hidden (D406, D411, D604)");
        {
            auto& rack = board.rack();
            const auto outlined = [&rack]
            {
                juce::String found;
                for (int r = 0; r < 3; ++r)
                    if (rack.row(r).isVisible() && rack.row(r).outlinedCard().isNotEmpty())
                        found = rack.row(r).outlinedCard();
                return found;
            };
            synth->setCurrentProgram(presetNamed("Supersaw"));
            if (! view.lidOpen)
                expect(panel->clickForMcp("lid").startsWith("Clicked"));
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
            panel->frameNow();
            expect(panel->clickForMcp("card.A.G1").startsWith("Clicked"), "a click puts the knobs on G1");
            panel->frameNow();
            expect(outlined().isEmpty(), "no controller set up: no outline (" + outlined() + ")");
            model.setHardwareConnected(true); // a controller set up: the MiniLab
            panel->frameNow();
            expectEquals(outlined(), juce::String("A.G1 1 2 3 4"), "G1 outlined, its four knobs 1 to 4");
            for (int t = 0; t < 2; ++t) // a picture of the rows, beside the test program
            {
                board.setSkin(t, true);
                panel->frameNow();
                auto image = board.createComponentSnapshot({ 0, 376, 1280, 260 }, true, 1.0f); // 0.25.0: the rows under the pinned row (D604, its card 76)
                const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory()
                                      .getChildFile(juce::String("panel-knobs-card") + (t == 0 ? "" : "-ice") + ".png");
                file.deleteFile();
                juce::FileOutputStream out(file);
                juce::PNGImageFormat().writeImageToStream(image, out);
            }
            // D431's compact G1 with its bars numbered 1 to 4:
            // WP39: compact went; covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
            board.setSkin(0, true);
            // WP11 bundle 4: pages of 8. Unfolded, the card's knobs carry the controller's numbers 1 to 8; on its second page
            // the main four carry none and the rest's knobs from 9 on carry 1 and on.
            {
                const auto numbersOf = [&rack]
                {
                    juce::StringArray n;
                    for (const int x : rack.unfolded().controllerNumbers())
                        n.add(juce::String(x));
                    return n.joinIntoString(" ");
                };
                const auto shootRows = [&](const juce::String& nameText)
                {
                    for (int t = 0; t < 2; ++t)
                    {
                        board.setSkin(t, true);
                        panel->frameNow();
                        auto image = board.createComponentSnapshot({ 0, 366, 1280, 420 }, true, 1.0f); // 0.25.0 (D604): from the editor's top, under the pinned card's 76
                        const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory()
                                              .getChildFile(nameText + (t == 0 ? "" : "-ice") + ".png");
                        file.deleteFile();
                        juce::FileOutputStream out(file);
                        juce::PNGImageFormat().writeImageToStream(image, out);
                    }
                    board.setSkin(0, true);
                };
                // 0.11.0 repair: Supersaw's VA alone shows all 14 (WP39: its bigger arrow dimmed, nothing hidden); a VA
                // in G2 while G1 is opened (G1's settings and pages as before), G2 empty again after
                auto* g2Type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g2.type"));
                if (g2Type != nullptr)
                    model.setSlotType(0, 0, 1, juce::jmax(0, g2Type->choices.indexOf("VA")));
                panel->frameNow();
                // 0.32.0 (D647): the › widens a card by four knobs while the row can; once it cannot (or the card shows
                // all it has), the next click opens its full view
                for (int i = 0; i < 5 && rack.unfolded().source() == nullptr; ++i)
                {
                    expect(panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"), "G1's ›: wider, then its full view");
                    panel->frameNow();
                }
                expect(rack.unfolded().source() != nullptr, "G1 opened (its full view)");
                const auto pages = model.controllerPageCount();
                logMessage("G1 unfolded: " + juce::String(pages) + " pages; its knobs' numbers " + numbersOf());
                expect(numbersOf().startsWith("1 2 3 4 5"), "the first page: the main four, then the rest from 5: " + numbersOf());
                expect(! numbersOf().contains("9"), "no 9");
                shootRows("panel-knobs-card-unfolded");
                if (pages > 1)
                {
                    model.stepControllerPage(1, false);
                    panel->frameNow();
                    expect(numbersOf().startsWith("0 0 0 0 0 0 0 0 1"), "the second page: the main four and the next four none, then 1: " + numbersOf());
                    expectEquals(outlined(), juce::String("A.G1 0 0 0 0"), "the card's own four carry none on page 2");
                    shootRows("panel-knobs-card-page2");
                    model.stepControllerPage(-1, false);
                }
                // WP39: the card's bigger arrow is dimmed while open; the opened card's smaller arrow closes it
                expect(panel->clickForMcp("card.A.G1.opened.shrink").startsWith("Clicked"), "back to normal");
                panel->frameNow();
                expect(rack.unfolded().source() == nullptr, "the opened card closed");
                if (g2Type != nullptr)
                    model.setSlotType(0, 0, 1, 0);
                panel->frameNow();
            }
            // the browse knob with the lid open: Supersaw's layer A has G1, the Amp EG, P1, P2, the EG, then F1 and F2.
            // 0.11.0 (WP34): the Notes card is gone and the EG card (Env 2) is in its place; "Amp EG and EG can be the
            // card in hand" (WP34's MiniLab line). The Amp EG card's code stays "AMP" (its MCP name card.A.AMPEG).
            // 0.11.0 (WP34 bundle 2, D522): the Voices card after EG, where the Notes card was; the panel has no Voices
            // card (its settings are the tab row's), so nothing is outlined on it ("" below)
            const juce::StringArray order { "A.AMP", "A.P1", "A.P2", "A.EG", "", "M.F1", "M.F2" };
            for (const auto& next : order)
            {
                model.browseKnob(1);
                panel->frameNow();
                if (next.isEmpty())
                    expect(outlined().isEmpty() && model.cardWhere(model.knobsCard()).endsWith("Voices"), "one step on: Voices, nothing outlined: " + outlined());
                else
                    expect(outlined().startsWith(next + " "), "one step on: " + next + ", outlined " + outlined());
            }
            model.browseKnob(1);
            panel->frameNow();
            expect(outlined().startsWith("M.F2 "), "it stops at the last card: " + outlined());
            model.browseKnob(-7);
            panel->frameNow();
            expect(outlined().startsWith("A.G1 "), "and back to the first: " + outlined());
            // the Editor hidden (the lid closed before): the list scrolls, the knobs stay where they are. 0.32.0 (D647):
            // Play and the Editor a pair, exactly one on: Play hides the Editor
            expect(panel->clickForMcp("view.play").startsWith("Clicked"));
            panel->frameNow();
            expect(! view.lidOpen, "the Editor hidden");
            const int cursor = model.browserList().cursor;
            model.browseKnob(1);
            expectEquals(model.browserList().cursor, cursor + 1, "the Editor hidden: the sound list one row on");
            model.browseKnob(-1);
            model.setHardwareConnected(false);
            panel->frameNow();
        }

        beginTest("Panic in the top bar left of Prefs ends every sound at once, tails too (D404)");
        {
            auto& map = board.map();
            auto* panic = dynamic_cast<coolsynth::panel::CapButton*>(map.find("play.panic"));
            auto* prefs = map.find("prefs");
            expect(panic != nullptr && prefs != nullptr, "play.panic and prefs are in the map");
            if (panic == nullptr || prefs == nullptr)
                return;
            expectEquals(panic->getHelpText(), juce::String(juce::CharPointer_UTF8("Panic: all sound off \xc2\xb7 click")));
            expectEquals(panic->text(), juce::String("Panic"));
            expect(panic->getParentComponent() == prefs->getParentComponent(), "on the Play strip");
            expectEquals(prefs->getX() - panic->getRight(), 10, "the bar's gap of 10 before Prefs (0.15.0, the designer's), on whole pixels (D406)");
            expectEquals(panic->getHeight(), prefs->getHeight());
            // 0.25.0 (D604): Prefs is the designer's gear, 28 square; Panic the kit's cap, its words and 12 each side
            expectEquals(prefs->getWidth(), 28, "the gear 28 square");
            expectWithinAbsoluteError(static_cast<float>(panic->getWidth()), coolsynth::panel::widthOf(coolsynth::panel::type::cap(), "Panic") + 24.0f,
                                      1.0f, "the kit's cap, its padding 12 each side");

            // nothing in the top bar is pushed out or cut, at the widest each part's words can be; 0.25.0 (D604): the name
            // group in the bar's middle plate (the lid row's section), its own order
            const auto bounds = [&](const char* nameText) { auto* c = map.find(nameText); return c != nullptr ? c->getBounds() : juce::Rectangle<int>(); };
            // 0.33.0 (D653): the sound's name on the block's first line, its arrows on the second
            for (const auto& order : { juce::StringArray { "sound.previous", "sound.next" },
                                       juce::StringArray { "tempo", "undo", "redo", "play.arp", "load", "play.panic", "prefs" } })
                for (int i = 0; i + 1 < order.size(); ++i)
                    expect(bounds(order[i].toRawUTF8()).getRight() <= bounds(order[i + 1].toRawUTF8()).getX(),
                           order[i] + " ends before " + order[i + 1] + " starts: " + bounds(order[i].toRawUTF8()).toString() + " and "
                               + bounds(order[i + 1].toRawUTF8()).toString());
            expect(bounds("prefs").getRight() <= 1280 - 16, "Prefs inside the bar's padding");
            namespace type = coolsynth::panel::type;
            using coolsynth::panel::widthOf;
            const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
            float widestRoom = 0.0f;
            juce::String widestRoomLine;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            {
                const auto& p = coolsynth::presets::getFactoryPreset(i);
                const auto line = (p.category + (p.kind.isNotEmpty() ? dot + p.kind : juce::String()) + dot + "2 layers");
                if (const float w = widthOf(type::silk(), line); w > widestRoom)
                {
                    widestRoom = w;
                    widestRoomLine = line;
                }
            }
            // 0.25.0 (D604): the room line drawn in the popup's head, its plate less its padding each side
            const float roomWidth = board.soundList().plateArea().getWidth() - 2.0f * coolsynth::panel::SoundList::platePad;
            logMessage("the room line's widest: " + widestRoomLine + ", " + juce::String(widestRoom, 1) + " of " + juce::String(roomWidth, 1));
            expect(widestRoom <= roomWidth, "the widest room line fits: " + widestRoomLine);
            const float tempoWords = 11.0f + widthOf(type::wellNumber(), "999.9") + 6.0f + widthOf(type::wellUnit(), "BPM");
            expect(tempoWords <= static_cast<float>(bounds("tempo").getWidth()), "999.9 BPM fits: " + juce::String(tempoWords, 1));
            // 0.13.0 (D560): the wider lettering keeps the old room; a reading that would not fit is drawn smaller, never
            // below 85 % of its size
            const auto loadFont = coolsynth::panel::fittedTo(type::silk(), "CPU 100%", static_cast<float>(bounds("load").getWidth()));
            const float loadWords = widthOf(loadFont, "CPU 100%");
            logMessage("CPU 100%: " + juce::String(loadWords, 1) + " of " + juce::String(bounds("load").getWidth()) + " at " + juce::String(loadFont.getHeight() / type::silk().getHeight() * 100.0f, 0) + " %");
            expect(loadWords <= static_cast<float>(bounds("load").getWidth()), "CPU 100% fits its place before Panic: " + juce::String(loadWords, 1));
            expect(loadFont.getHeight() >= 0.85f * type::silk().getHeight(), "and at 85 % of its size or more");
            expect(bounds("play.panic").getX() - bounds("load").getRight() >= 7, "and the bar's gap after it");
            expect(widthOf(type::cap(), "Panic") + 22.0f <= static_cast<float>(panic->getWidth()) + 0.5f, "its own word fits");

            // its picture in both themes: the top bar
            const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
            for (int t = 0; t < 2; ++t)
            {
                board.setSkin(t, true);
                panel->frameNow();
                auto image = board.createComponentSnapshot({ 0, 0, 1280, 47 }, true, 2.0f);
                const auto file = folder.getChildFile(juce::String("topbar-panic") + (t == 1 ? "-ice" : "") + ".png");
                file.deleteFile();
                juce::FileOutputStream out(file);
                expect(juce::PNGImageFormat().writeImageToStream(image, out));
            }
            board.setSkin(0, true);

            // every sound off: a held note and a ringing tail end at once
            synth->setCurrentProgram(presetNamed("Glass Bell")); // a long release
            synth->prepareToPlay(48000.0, 512);
            juce::AudioBuffer<float> buffer(2, 512);
            const auto run = [&](juce::MidiBuffer midi, int blocks)
            {
                for (int b = 0; b < blocks; ++b)
                {
                    buffer.clear();
                    synth->processBlock(buffer, midi);
                    midi.clear();
                }
            };
            juce::MidiBuffer on, off;
            on.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
            on.addEvent(juce::MidiMessage::noteOn(1, 64, static_cast<juce::uint8>(100)), 0);
            off.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
            run(on, 20);
            run(off, 2);
            const int before = synth->engineForTesting().activeVoiceCount();
            expect(before >= 2, "a held note and a ringing one: " + juce::String(before));
            panic->click();
            run({}, 4);
            expectEquals(synth->engineForTesting().activeVoiceCount(), 0, "every voice ended, the held one and the tail");
            synth->releaseResources();
            synth->setCurrentProgram(presetNamed("Supersaw"));
            panel->frameNow();
        }

        beginTest("A right click on a layer's tab opens its menu; each item does its action (D404)");
        {
            using Editor = coolsynth::panel::Editor;
            auto& menu = board.menu();
            auto& map = board.map();
            const auto value = [&](const juce::String& id) { return synth->getValueTreeState().getRawParameterValue(id)->load(); };
            const auto setUp = [&]
            {
                // two different sounds: Moog Bass on A, Glass Bell on B
                synth->setSoloLayer(-1);
                synth->loadSoundIntoLayer(presetNamed("Moog Bass"), 0);
                synth->loadSoundIntoLayer(presetNamed("Glass Bell"), 1);
                panel->frameNow();
                expectEquals(synth->layerSound(0).name, juce::String("Moog Bass"));
                expectEquals(synth->layerSound(1).name, juce::String("Glass Bell"));
            };
            const auto pick = [&](int layer, int item)
            {
                board.editor().showLayerMenu(layer);
                expect(menu.showing(), "the menu opens");
                menu.close(item);
                panel->frameNow();
            };
            if (! view.lidOpen)
                expect(panel->clickForMcp("lid").startsWith("Clicked"));
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));

            // the right click itself, its words and its hint
            auto* tabA = map.find("tab.layerA");
            auto* tabB = map.find("tab.layerB");
            expect(tabA != nullptr && tabB != nullptr);
            if (tabA == nullptr || tabB == nullptr)
                return;
            expectEquals(tabA->getHelpText(), juce::String(juce::CharPointer_UTF8("Layer A \xc2\xb7 click \xc2\xb7 right-click: menu")));
            expectEquals(tabB->getHelpText(), juce::String(juce::CharPointer_UTF8("Layer B \xc2\xb7 click \xc2\xb7 right-click: menu")));
            expect(! map.find("tab.matrix")->getHelpText().contains("right-click"), "the Matrix tab has no menu");
            {
                const auto now = juce::Time::getCurrentTime();
                const juce::Point<float> at { 10.0f, 10.0f };
                const juce::MouseEvent right(juce::Desktop::getInstance().getMainMouseSource(), at,
                                             juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             tabA, tabA, now, at, now, 1, false);
                tabA->mouseDown(right);
            }
            expect(menu.showing(), "a right click on Layer A's tab opens the menu");
            // 0.32.0 (D647): Copy to Layer B and Delete layer first (Clear went), D404's rows, WP11's clipboard rows; a
            // second column, the Copy to B button's menu before, copies one card into the other layer's same place
            expectEquals(menu.heads().joinIntoString("|"), juce::String("Layer A|Copy one card to Layer B"));
            juce::StringArray texts;
            for (const auto& r : menu.rows())
                texts.add(r.text);
            const juce::String firstColumn("Copy to Layer B|Delete layer|Swap A and B|Double|Other layer: octave down|Other layer: octave up|Solo|Copy layer|Paste into layer A|Paste into layer B");
            expect(texts.joinIntoString("|").startsWith(firstColumn + "|") && texts[texts.size() - 1] == "Routes and pins stay behind",
                   "the layer's rows, then the cards' column with its note: " + texts.joinIntoString("|"));
            std::vector<int> separators;
            for (const auto& column : menu.spec().columns)
            {
                int n = 0;
                for (const auto& i : column.items)
                    n += i.kind == coolsynth::panel::Menu::Item::Kind::separator ? 1 : 0;
                separators.push_back(n);
            }
            expect(separators.size() == 2 && separators[0] == 3 && separators[1] == 1,
                   "a separator before Swap, Solo and Copy layer; one before the cards' note");
            menu.close(0);
            expect(! menu.showing());
            board.editor().showLayerMenu(1);
            expectEquals(menu.heads().joinIntoString("|"), juce::String("Layer B|Copy one card to Layer A"));
            expectEquals(menu.rows().front().text, juce::String("Copy to Layer A"));
            menu.close(0);

            setUp();
            pick(0, Editor::copyToOther);
            expectEquals(synth->layerSound(1).name, juce::String("Moog Bass"), "Copy to layer B");
            expectEquals(value("pB.g1.type"), value("pA.g1.type"));

            setUp();
            pick(0, Editor::swap);
            expect(synth->layerSound(0).name == "Glass Bell" && synth->layerSound(1).name == "Moog Bass", "Swap A and B");

            setUp();
            pick(1, Editor::doubleLayer);
            expectEquals(synth->layerSound(0).name, juce::String("Glass Bell"), "Double from B: A plays B's sound too");
            expectWithinAbsoluteError(value(coolsynth::parameters::v3::layerDetuneParameterId), 14.0f, 1.0e-3f, "detuned apart");

            setUp();
            pick(0, Editor::octaveDown);
            expectEquals(synth->layerSound(1).name, juce::String("Moog Bass"), "the other layer plays A's sound");
            expectWithinAbsoluteError(value("pB.mix.transpose"), value("pA.mix.transpose") - 12.0f, 1.0e-3f, "an octave down");

            setUp();
            pick(0, Editor::octaveUp);
            expectWithinAbsoluteError(value("pB.mix.transpose"), value("pA.mix.transpose") + 12.0f, 1.0e-3f, "an octave up");

            setUp();
            pick(1, Editor::solo);
            expectEquals(synth->soloLayer(), 1, "Solo B");
            board.editor().showLayerMenu(1);
            bool lit = false, lensOnly = true;
            for (const auto& column : menu.spec().columns)
                for (const auto& i : column.items)
                {
                    if (i.text == "Solo")
                        lit = i.lens && i.ticked;
                    else if (i.lens)
                        lensOnly = false;
                }
            expect(lit, "Solo's lens lit while on");
            expect(lensOnly, "no other row has a lens");
            menu.close(Editor::solo);
            expectEquals(synth->soloLayer(), -1, "Solo again: off");
            board.editor().showLayerMenu(0);
            for (const auto& column : menu.spec().columns)
                for (const auto& i : column.items)
                    if (i.text == "Solo")
                        expect(i.lens && ! i.ticked, "unlit while off");
            menu.close(0);

            setUp();
            pick(1, Editor::deleteIt); // 0.32.0 (D647): Delete layer, Clear's place
            expect(model.layerEmpty(1), "Delete layer empties layer B");
            expect(! model.layerEmpty(0), "layer A plays on");
            synth->undo();
            expect(! model.layerEmpty(1), "one undo step brings it back");

            // the menu's picture in both themes
            const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
            synth->setSoloLayer(0);
            for (int t = 0; t < 2; ++t)
            {
                board.setSkin(t, true);
                board.editor().showLayerMenu(0);
                panel->frameNow();
                const auto plate = menu.plateArea().getSmallestIntegerContainer().expanded(20);
                auto image = board.createComponentSnapshot(plate.getUnion({ 0, plate.getY() - 60, 10, 10 }).withX(0).withWidth(400), true, 2.0f);
                const auto file = folder.getChildFile(juce::String("menu-layer") + (t == 1 ? "-ice" : "") + ".png");
                file.deleteFile();
                juce::FileOutputStream out(file);
                expect(juce::PNGImageFormat().writeImageToStream(image, out));
                menu.close(0);
            }
            board.setSkin(0, true);
            synth->setSoloLayer(-1);
            synth->setCurrentProgram(presetNamed("Supersaw"));
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
            panel->frameNow();
        }

        beginTest("A sampled instrument loading: the hint line says so until it is ready (D404)");
        {
            auto& hint = board.hintLine();
            const juce::String dots(juce::CharPointer_UTF8("\xe2\x80\xa6"));
            hint.setNotice({}, 0); // the tab menu's last item said what it did (WP15 bundle 7): its notice gone
            expect(model.loadingInstrumentName().isEmpty(), "nothing loading at first");
            model.standInLoadingForTesting(juce::String("Grand Piano"));
            panel->frameNow();
            const auto says = hint.says();
            expect(says == "Loading Grand Piano" + dots || says == "Loading Grand Piano...", says);
            // it stands over the mouse's words while it loads
            hint.setHover("Panic: all sound off");
            expect(hint.says().startsWith("Loading Grand Piano"), hint.says());
            panel->frameNow();
            expect(hint.says().startsWith("Loading Grand Piano"), "still there a frame later");
            // ready: gone, the mouse's words back
            model.standInLoadingForTesting(juce::String());
            panel->frameNow();
            expectEquals(hint.says(), juce::String("Panic: all sound off"));
            hint.setHover({});
            model.standInLoadingForTesting(std::nullopt);
            panel->frameNow();
            expect(! hint.says().startsWith("Loading"), hint.says());
        }
    }
};

static PanelOldPartsTests panelOldPartsTests;
