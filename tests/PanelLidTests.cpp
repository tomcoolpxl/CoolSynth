// The lid and the Matrix tab (D375, interface package WP05): the lid opening the window, the tabs, the Matrix's rows as
// ModRoutings has them, an amount worked with the mouse, removal, scrolling, frames, names, the cost; and the same
// through the MCP. Groups "Panel" and "MCP server". The processors and editors live on the heap (MSVC Debug frames).
// 0.25.0 (D604): the lid is the view switch's Editor ("lid" its old name), shown at first; the closed lid's screen went
// (the Editor hidden leaves the other views).

#include <algorithm>
#include <memory>
#include <set>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "ui/controls/Knob.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"

namespace
{
    using coolsynth::panel::Matrix;
    using coolsynth::ui::RoutingRow;
    namespace sv3 = coolsynth::synth::v3;

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at, juce::ModifierKeys mods, int clicks = 1, bool dragged = false)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, clicks, dragged);
    }

    int presetIndex(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    bool visibleWithin(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::String clickOn(PanelEditor& panel, const juce::String& name) { return panel.clickForMcp(name); }
}

class PanelLidTests final : public juce::UnitTest
{
public:
    PanelLidTests() : juce::UnitTest("Panel: the lid and the Matrix", "Interface") {}

    void runTest() override
    {
        beginTest("The panel opens on Supersaw with Controls, the Editor and the keys shown, Play hidden (D604; before, the lid closed)");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& view = synth->getViewState();
        expect(view.lidOpen && view.macrosOpen && ! view.playOpen && ! view.keysFolded && ! board.soundListOpen() && board.editor().isVisible()
                   && ! board.matrix().isVisible(),
               "the views at first; the sound list's popup closed");
        auto& matrix = board.matrix();
        auto& map = board.map();

        // 0.25.0 (D604): 280 for the strip and the bar, the pinned row 86 (its 10 and 76), the Editor's lanes 522, the hint
        // line 13 and 26, the keys 69 (1 with Keys hidden, 68 less)
        // 0.32.0 (D647): the Editor is the navigation row's view.editor, one of the pair with Play, exactly one on: Play
        // on hides the Editor (the Play view, 685; 623 with the keys hidden); a click on the lit one keeps it. The
        // Editor hidden with Play hidden too (471, 409) is no state any more.
        beginTest("The Editor (the lid's old name) and Play, a pair (0.32.0): Play on hides the Editor, 685 high, the window keeps its scale; the Editor on again, 994; with the keys hidden 623 and 932");
        {
            editor->setSize(640, 497); // half the design size, 994 / 2
            const double halfScale = 0.5;
            using Nav = coolsynth::panel::Editor;
            auto& nav = board.editor();
            auto* lid = dynamic_cast<coolsynth::panel::Clickable*>(map.find("lid"));
            auto* play = dynamic_cast<coolsynth::panel::Clickable*>(map.find("view.play"));
            expect(lid != nullptr, "the Editor's button is in the map as lid");
            expect(play != nullptr, "Play's button in the map");
            if (lid != nullptr && play != nullptr)
            {
                expect(map.find("lid") == map.find("view.editor"), "lid is view.editor");
                expect(nav.lampOn(Nav::editor) && nav.wordsOf(Nav::editor) == "Editor", "shown: " + nav.wordsOf(Nav::editor));
                expectEquals(view.tab, 0, "the first time on layer A");
                expect(board.rack().row(0).isVisible(), "the rack's rows shown");
                lid->click();
                expect(view.lidOpen && ! view.playOpen, "a click on the lit Editor keeps it");
                play->click();
                expect(! view.lidOpen && view.playOpen, "Play on, the Editor hidden");
                expectEquals(editor->getHeight(), juce::roundToInt(halfScale * board.getHeight()), "the window keeps its scale");
                expect(! nav.lampOn(Nav::editor) && nav.lampOn(Nav::play), "the Editor's light dark, Play's lit");
                expect(! board.rack().row(0).isVisible() && board.editor().isVisible(), "the rack's rows gone, the navigation row kept");
                lid->click();
                expect(view.lidOpen && ! view.playOpen);
                expectEquals(view.tab, 0, "on the tab it had");
                expectEquals(editor->getHeight(), juce::roundToInt(halfScale * board.getHeight()), "the Editor again at its scale");
                board.toggleKeys();
                play->click();
                expectEquals(editor->getHeight(), juce::roundToInt(halfScale * board.getHeight())); // the player's scale kept: a fitted size's whole pixels do not change it (0.10.0)
                lid->click();
                board.toggleKeys();
            }
        }

        auto& routings = synth->getModRoutings();
        beginTest("The Matrix's rows are ModRoutings::rows(): per group, sources, targets and amounts, for three sounds");
        {
            // the Matrix tab at full size; WP16: the grid shows first, the list a click away; the steps below run on the list
            editor->setSize(1280, 994);
            expect(clickOn(*panel, "tab.matrix").startsWith("Clicked"));
            expectEquals(view.tab, 2);
            expect(view.matrixAsGrid && matrix.showsGrid(), "the grid first (WP16)");
            expect(clickOn(*panel, "matrix.list").startsWith("Clicked"));
            expect(! view.matrixAsGrid && ! matrix.showsGrid(), "the list a click away");
            for (const char* sound : { "Supersaw", "Reese", "Basic Saw" })
            {
                synth->setCurrentProgram(presetIndex(sound));
                panel->frameNow();
                const auto rows = routings.rows();
                const auto& lines = matrix.lines();
                expectEquals(static_cast<int>(lines.size()), static_cast<int>(rows.size()), sound);
                int routes = 0;
                std::array<int, Matrix::groupTotal> counts {};
                for (const auto& r : rows)
                {
                    routes += r.kind == RoutingRow::Kind::effectRoute ? 1 : 0;
                    // 0.12.2: an insert route under its layer's effects (2, 3), a master one under the master effects (4)
                    if (r.kind != RoutingRow::Kind::builtIn)
                        ++counts[r.kind == RoutingRow::Kind::effectRoute ? (r.targetTag.startsWith("F") ? 4u : 2u + static_cast<std::size_t>(r.layer))
                                                                         : static_cast<std::size_t>(r.layer)];
                }
                for (int g = 0; g < Matrix::groupTotal; ++g)
                    expectEquals(matrix.groupCount(g), counts[static_cast<std::size_t>(g)], juce::String(sound) + ", group " + juce::String(g + 1));
                for (std::size_t i = 0; i < rows.size() && i < lines.size(); ++i)
                {
                    const auto& a = rows[i];
                    const auto& b = lines[i].row;
                    expect(a.kind == b.kind && a.layer == b.layer && a.source == b.source && a.targetName == b.targetName && a.amount == b.amount,
                           juce::String(sound) + ": row " + juce::String(static_cast<int>(i) + 1) + " " + a.targetName);
                    expectEquals(lines[i].source, routings.sourceName(a.layer, a.source));
                }
                // the list numbers the rows it shows: with the connections the engine always makes folded (the start),
                // every routing but those, in order (D378)
                int listedRows = 0;
                for (std::size_t i = 0; i < lines.size(); ++i)
                    if (! lines[i].fixed)
                    {
                        const auto nameText = "matrix.row." + juce::String(listedRows + 1);
                        expect(map.find(nameText) != nullptr, juce::String(sound) + ": " + nameText + " in the map");
                        expectEquals(matrix.lineAt(listedRows), static_cast<int>(i), nameText);
                        ++listedRows;
                    }
                expectEquals(matrix.rowsListed(), listedRows, sound);
                expect(map.find("matrix.row." + juce::String(listedRows + 1)) == nullptr, "no name past the last row");
                logMessage(juce::String(sound) + ": " + juce::String(static_cast<int>(rows.size())) + " rows, " + juce::String(routes) + " effect routes");
                if (juce::String(sound) != "Basic Saw")
                    expect(routes > 0, juce::String(sound) + " has effect routes");
            }
            synth->setCurrentProgram(presetIndex("Supersaw"));
            panel->frameNow();
        }

        beginTest("An amount: one drag is one undo step and Ctrl+Z puts it back; a double-click sets none; a typed value sets it; the wheel nudges");
        {
            auto* bar = dynamic_cast<Matrix::AmountBar*>(map.find("matrix.row.1.amount"));
            expect(bar != nullptr, "the first row's amount");
            const auto& first = matrix.lines().front().row;
            expect(first.kind == RoutingRow::Kind::matrix && matrix.lines().front().source == "Warmth", "Supersaw's Warmth first");
            auto* amount = synth->getValueTreeState().getParameter(coolsynth::parameters::v3::matrixParameterId(coolsynth::parameters::v3::Part::a, first.index + 1, "amount"));
            expect(amount != nullptr);
            if (bar != nullptr && amount != nullptr)
            {
                const auto plain = [amount] { return amount->convertFrom0to1(amount->getValue()); };
                const float before = plain();
                // 0.32.0 (D647): Supersaw's routes stand in two columns, each row half wide, its track 110 (220 in one column)
                const float track = bar->track;
                expectWithinAbsoluteError(track, matrix.inTwoColumns() ? Matrix::AmountBar::groundWidth * 0.5f : Matrix::AmountBar::groundWidth, 0.5f,
                                          "the track 220, or 110 in two columns");
                const float numberRight = track + 12.0f + Matrix::AmountBar::wellWidth; // the value well 12 after the track
                const juce::Point<float> at { Matrix::AmountBar::groundX + 10.0f, 10.0f };
                bar->mouseDown(mouseAt(*bar, at, juce::ModifierKeys::leftButtonModifier));
                for (int i = 1; i <= 30; ++i) // 60 design pixels right: 60 / track of the travel (0.18.0: his 220 track, was 238), which is 2 wide
                    bar->mouseDrag(mouseAt(*bar, at.translated(2.0f * static_cast<float>(i), 0.0f), juce::ModifierKeys::leftButtonModifier, 1, true));
                bar->mouseUp(mouseAt(*bar, at.translated(60.0f, 0.0f), {}, 1, true));
                expectWithinAbsoluteError(plain(), before + 60.0f * 2.0f / track, 0.002f, "the bar's width for the whole travel");
                expectWithinAbsoluteError(bar->amount(), plain(), 1.0e-5f, "the bar shows it at once");
                expect(editor->keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)), "Ctrl+Z");
                expectWithinAbsoluteError(plain(), before, 1.0e-4f, "the whole drag undone at once");
                panel->frameNow();
                expectWithinAbsoluteError(bar->amount(), before, 1.0e-4f, "and shown so");

                const float fine = plain(); // Shift: a quarter as fast
                bar->mouseDown(mouseAt(*bar, at, juce::ModifierKeys::leftButtonModifier));
                bar->mouseDrag(mouseAt(*bar, at.translated(40.0f, 0.0f), juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier), 1, true));
                bar->mouseUp(mouseAt(*bar, at.translated(40.0f, 0.0f), {}, 1, true));
                expectWithinAbsoluteError(plain(), fine + 40.0f * 2.0f / track / 4.0f, 0.002f, "with Shift a quarter");

                bar->mouseDoubleClick(mouseAt(*bar, { Matrix::AmountBar::groundX + track * 0.5f + 9.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier, 2));
                expectWithinAbsoluteError(plain(), 0.0f, 1.0e-6f, "a double-click: none");
                expect(synth->undo(), "one undo step");
                expectWithinAbsoluteError(plain(), fine + 40.0f * 2.0f / track / 4.0f, 0.002f, "puts it back");

                expect(bar->setTypedText("-20"), "a typed value");
                expectWithinAbsoluteError(plain(), -0.2f, 1.0e-4f, "-20 is -20 %");
                expect(bar->setTypedText("12.5 %"));
                expectWithinAbsoluteError(plain(), 0.125f, 1.0e-4f);
                expect(! bar->setTypedText("lots"), "words are refused");
                // 0.9.6 (TODO 62): a double-click on the number resets as anywhere on the bar, as a knob's; a Ctrl-click,
                // and Enter, open the small text box
                bar->mouseDoubleClick(mouseAt(*bar, { numberRight - 10.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier, 2));
                expect(! bar->typing(), "a double-click on the number types no more");
                expectWithinAbsoluteError(plain(), 0.0f, 1.0e-6f, "it resets, as on the bar");
                expect(synth->undo(), "one undo step");
                expectWithinAbsoluteError(plain(), 0.125f, 1.0e-4f, "puts it back");
                expect(bar->getHelpText().contains("double-click: reset") && bar->getHelpText().contains("Ctrl-click: type"), bar->getHelpText());
                const juce::ModifierKeys ctrl(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier);
                bar->mouseDown(mouseAt(*bar, { numberRight - 10.0f, 10.0f }, ctrl));
                bar->mouseUp(mouseAt(*bar, { numberRight - 10.0f, 10.0f }, juce::ModifierKeys(juce::ModifierKeys::commandModifier)));
                expectWithinAbsoluteError(plain(), 0.125f, 1.0e-4f, "a Ctrl-click moves nothing");
                expect(bar->typing(), "a Ctrl-click: the box over the number");
                if (auto* box = dynamic_cast<juce::TextEditor*>(bar->getChildComponent(0)))
                {
                    box->setText("-35");
                    if (box->onReturnKey)
                        box->onReturnKey();
                }
                expect(! bar->typing());
                expectWithinAbsoluteError(plain(), -0.35f, 1.0e-4f, "Enter set -35");

                juce::MouseWheelDetails notch {};
                notch.deltaY = 0.234375f; // one notch up, as Windows gives it
                const float wheeled = plain();
                bar->mouseWheelMove(mouseAt(*bar, at, {}), notch);
               #if JUCE_WINDOWS
                expectWithinAbsoluteError(plain(), wheeled + 0.04f, 1.0e-4f, "a fiftieth of the travel");
               #else
                expect(plain() > wheeled);
               #endif
            }
        }

        beginTest("Remove takes the row away in one undo step, and undo brings it back");
        {
            const auto count = matrix.lines().size();
            const auto target = matrix.lines().front().row.targetName;
            auto* remove = dynamic_cast<coolsynth::panel::Clickable*>(map.find("matrix.row.1.remove"));
            expect(remove != nullptr);
            if (remove != nullptr)
                remove->click();
            expectEquals(static_cast<int>(matrix.lines().size()), static_cast<int>(count) - 1, "a row fewer");
            expect(matrix.lines().front().row.targetName != target || matrix.lines().front().source != "Warmth", "Warmth's row gone");
            expect(synth->undo());
            panel->frameNow();
            expectEquals(static_cast<int>(matrix.lines().size()), static_cast<int>(count), "back");
            expectEquals(matrix.lines().front().source, juce::String("Warmth"));
            expectEquals(matrix.lines().front().row.targetName, target);
        }

        beginTest("The connections the engine always makes fold to one line per layer, folded at first; a click opens them (D378)");
        {
            const int folded = matrix.rowsListed();
            // 0.31.0: Env 2 to the cutoff of each of Supersaw's two filters, a row each; 0.34.0 (D664): Velocity too
            expectEquals(matrix.fixedCount(0), 9, "layer A: nine (0.22.0: the wheel to Layer LFO 1 at 0 too; 0.31.0: Env Amount on both filters; 0.34.0: Velocity to Cutoff on both)");
            expectEquals(matrix.fixedCount(1), 5, "layer B, whose P1 is Off: five");
            auto* foldA = map.find("matrix.fixed.A");
            auto* foldB = map.find("matrix.fixed.B");
            expect(foldA != nullptr && foldB != nullptr, "both folds in the map");
            const auto valueOf = [&map](const juce::String& nameText)
            {
                for (const auto& e : map.all())
                    if (e.name == nameText)
                        return e.valueText ? e.valueText() : juce::String();
                return juce::String();
            };
            expect(valueOf("matrix.fixed.A").contains("folded: 9 fixed"), valueOf("matrix.fixed.A"));
            auto screen = panel->describeForMcp();
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("\xe2\x96\xb8 9 fixed (matrix.fixed.A, folded)"))), "read_screen prints the fold's line");
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("\xe2\x96\xb8 5 fixed (matrix.fixed.B, folded)"))));
            // 0.34.0 (D664): Env 1 is "Amp Env" in the Matrix
            expect(! screen.contains(juce::String(juce::CharPointer_UTF8("Amp Env \xe2\x86\x92 A \xc2\xb7 Amp \xc2\xb7 Level   always made"))), "and not its rows");
            expect(clickOn(*panel, "matrix.fixed.A").startsWith("Clicked"));
            expect(view.fixedRowsOpen[0] && ! view.fixedRowsOpen[1], "layer A's open, B's folded");
            expectEquals(matrix.rowsListed(), folded + 9, "nine rows more");
            expect(valueOf("matrix.fixed.A").contains("open: 9"), valueOf("matrix.fixed.A"));
            screen = panel->describeForMcp();
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("\xe2\x96\xbe 9 fixed (matrix.fixed.A, open)"))));
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("Amp Env \xe2\x86\x92 A \xc2\xb7 Amp \xc2\xb7 Level   fixed"))), "its rows");
            // the rows numbered as shown: layer A's nine follow its own five
            for (int n = 0; n < matrix.rowsListed(); ++n)
                expect(matrix.lines()[static_cast<std::size_t>(matrix.lineAt(n))].fixed == (n >= 5 && n < 14), "row " + juce::String(n + 1));
            // kept per computer with the other folds
            const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-wp05-folds.settings");
            file.deleteFile();
            {
                juce::PropertiesFile::Options o;
                juce::PropertiesFile options(file, o);
                coolsynth::ui::storeViewState(view, options);
                coolsynth::ui::ViewState back;
                coolsynth::ui::restoreViewState(back, options);
                expect(back.fixedRowsOpen[0] && ! back.fixedRowsOpen[1], "stored and read back");
            }
            file.deleteFile();
            expect(clickOn(*panel, "matrix.fixed.A").startsWith("Clicked"));
            expect(! view.fixedRowsOpen[0]);
            expectEquals(matrix.rowsListed(), folded, "folded again");
        }

        beginTest("A built-in row has no amount to drag, no source, no curve and no remove");
        {
            (void) clickOn(*panel, "matrix.fixed.A");
            int place = -1;
            for (int n = 0; n < matrix.rowsListed() && place < 0; ++n)
                if (matrix.lines()[static_cast<std::size_t>(matrix.lineAt(n))].fixed)
                    place = n;
            expect(place >= 0, "Supersaw's built-in rows, the fold open");
            const int fixed = matrix.lineAt(place);
            const auto base = "matrix.row." + juce::String(place + 1);
            expect(map.find(base) != nullptr);
            for (const char* part : { ".amount", ".curve", ".remove", ".via", ".source" })
                expect(map.find(base + part) == nullptr, base + part + " is not there");
            juce::String error;
            expect(! matrix.setAmountFromOutside(fixed, 0.9f, error), "no amount to set");
            expect(panel->clickForMcp(base + ".amount", 0.9).startsWith("Nothing called"));
            const auto rows = routings.rows().size();
            matrix.removeLine(fixed);
            expectEquals(routings.rows().size(), rows, "nothing removed");
            expect(! matrix.choose(fixed, Matrix::Menu::source, "Voice LFO 2", error), "no source to change");
            expect(panel->describeForMcp().contains("always made by the engine"));
            (void) clickOn(*panel, "matrix.fixed.A");
        }

        beginTest("A routing's source from a menu of the sources, without Off, one undo step (D378)");
        {
            const auto first = matrix.lines().front();
            expect(map.find("matrix.row.1.source") != nullptr);
            const auto choices = matrix.choicesFor(0, Matrix::Menu::source);
            expect(! choices.contains("Off") && choices.contains("Voice LFO 2") && choices.contains("Tail"), choices.joinIntoString(", "));
            expectEquals(choices.size(), sv3::ModSources::count - 1);
            juce::String error;
            expect(matrix.choose(0, Matrix::Menu::source, "Tail", error), error);
            panel->frameNow();
            expectEquals(matrix.lines().front().row.source, static_cast<int>(sv3::ModSource::macro3), "Tail is macro 3");
            expectEquals(matrix.lines().front().source, juce::String("Tail"));
            expect(! matrix.choose(0, Matrix::Menu::source, "Off", error), "Off is not a source");
            expect(synth->undo(), "one undo step");
            panel->frameNow();
            expectEquals(matrix.lines().front().row.source, first.row.source, "back to Warmth");
        }

        beginTest("A sound with more routings than fit: the wheel scrolls, and every row can be reached");
        {
            // Layer A's matrix full: 24 rows
            // (one row a source and setting, WP09: each source in turn, then the next setting)
            for (int n = 0; routings.freeRows(0, RoutingRow::Kind::matrix) > 0 && n < 200; ++n)
                (void) routings.add(0, 1 + n % 29, "pA.g1.p" + juce::String(1 + n / 29), 0.05f * static_cast<float>(1 + n % 10));
            expectEquals(routings.freeRows(0, RoutingRow::Kind::matrix), 0);
            panel->frameNow();
            const int n = matrix.rowsListed();
            expect(matrix.maxScroll() > 0, "more rows than fit: " + juce::String(n));
            expectEquals(matrix.groupCount(0), 24);
            std::set<int> seen;
            const auto look = [&]
            {
                for (int i = 1; i <= n; ++i)
                {
                    auto* row = map.find("matrix.row." + juce::String(i));
                    if (row == nullptr || ! visibleWithin(row, &board))
                        continue;
                    const auto inBoard = board.getLocalArea(row, row->getLocalBounds());
                    const auto list = board.getLocalArea(row->getParentComponent(), row->getParentComponent()->getLocalBounds());
                    if (list.contains(inBoard))
                        seen.insert(i); // the whole row in view
                }
            };
            juce::MouseWheelDetails down {};
            down.deltaY = -0.234375f;
            look();
            for (int step = 0; step < 100 && matrix.scrollOffset() < matrix.maxScroll(); ++step)
            {
                matrix.mouseWheelMove(mouseAt(matrix, { 600.0f, 300.0f }, {}), down);
                look();
            }
            expectEquals(matrix.scrollOffset(), matrix.maxScroll(), "the wheel reaches the end");
            expectEquals(static_cast<int>(seen.size()), n, "every row was in view once");
            juce::MouseWheelDetails up {};
            up.deltaY = 0.234375f;
            for (int step = 0; step < 100 && matrix.scrollOffset() > 0; ++step)
                matrix.mouseWheelMove(mouseAt(matrix, { 600.0f, 300.0f }, {}), up);
            expectEquals(matrix.scrollOffset(), 0, "and back to the top");
            // a row worked by name comes into view first
            const auto last = "matrix.row." + juce::String(n);
            if (! matrix.lines()[static_cast<std::size_t>(matrix.lineAt(n - 1))].fixed)
            {
                expect(panel->clickForMcp(last + ".amount", 0.75).startsWith("Clicked"));
                auto* row = map.find(last);
                expect(row != nullptr && visibleWithin(row, &board), "the last row came into view");
            }
            else
            {
                expect(panel->clickForMcp(last).startsWith("Clicked"));
                expectEquals(matrix.selection(), matrix.lineAt(n - 1), "the last row selected");
                expectEquals(matrix.scrollOffset(), matrix.maxScroll(), "and brought into view");
            }
            synth->setCurrentProgram(presetIndex("Supersaw"));
            panel->frameNow();
            expect(matrix.maxScroll() >= 0);
        }

        board.setShowingForTesting(true);
        double now = 0.0;
        auto frame = [&] { now += 1.0 / 60.0; board.frame(now); };

        beginTest("The grid edits (WP16): a drag on a knob is one undo step and repaints only it; a click selects it and opens "
                  "its box; a fixed ring is not dragged; a double-click on a socket makes a routing at +25 %, or says why not");
        {
            synth->setCurrentProgram(presetIndex("Supersaw"));
            (void) clickOn(*panel, "matrix.grid");
            frame();
            auto* knob = map.find("matrix.cell.Warmth.A.P2.Ladder.Cutoff");
            expect(dynamic_cast<coolsynth::controls::Knob*>(knob) != nullptr, "Warmth's knob");
            auto* amount = synth->getValueTreeState().getParameter("pA.mod1.amount");
            const auto plain = [amount] { return amount->convertFrom0to1(amount->getValue()); };
            if (knob != nullptr)
            {
                const float before = plain();
                const juce::Point<float> at { 22.0f, 22.0f };
                knob->mouseDown(mouseAt(*knob, at, juce::ModifierKeys::leftButtonModifier));
                for (int i = 1; i <= 30; ++i) // 90 design pixels up: half the knob's 180, a whole unit of the -1 to 1
                    knob->mouseDrag(mouseAt(*knob, at.translated(0.0f, -3.0f * static_cast<float>(i)), juce::ModifierKeys::leftButtonModifier, 1, true));
                knob->mouseUp(mouseAt(*knob, at.translated(0.0f, -90.0f), {}, 1, true));
                expectWithinAbsoluteError(plain(), juce::jmin(1.0f, before + 1.0f), 0.002f, "90 pixels up: a whole unit");
                expectEquals(matrix.selection(), -1, "a drag selects nothing");
                expect(! matrix.boxOpen(), "and opens no box");
                expect(synth->undo(), "one undo step");
                expectWithinAbsoluteError(plain(), before, 1.0e-4f, "puts it back");
                // Shift: 800 pixels for the whole travel
                knob->mouseDown(mouseAt(*knob, at, juce::ModifierKeys::leftButtonModifier));
                knob->mouseDrag(mouseAt(*knob, at.translated(0.0f, -80.0f), juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier), 1, true));
                knob->mouseUp(mouseAt(*knob, at.translated(0.0f, -80.0f), {}, 1, true));
                expectWithinAbsoluteError(plain(), before + 0.2f, 0.002f, "with Shift, 80 pixels are a tenth of the travel");
                expect(synth->undo());
                // a click selects, and the knob's box opens beside the grid
                knob->mouseDown(mouseAt(*knob, at, juce::ModifierKeys::leftButtonModifier));
                knob->mouseUp(mouseAt(*knob, at, {}));
                expectEquals(matrix.selection(), 0, "a click selects Warmth's routing");
                expect(matrix.boxOpen(), "its box open");
                matrix.deselect();
                expect(! matrix.boxOpen(), "and closed");
            }
            // a ring: a connection the engine always makes, in the grid while its fold is open, has nothing to drag
            matrix.toggleFixed(0);
            panel->frameNow();
            if (auto* ring = map.find("matrix.cell.AmpEnv.A.AMP.Level"); ring != nullptr) // 0.34.0 (D664): Env1 before
            {
                std::vector<float> values;
                for (auto* p : synth->getParameters())
                    values.push_back(p->getValue());
                ring->mouseDown(mouseAt(*ring, { 22.0f, 22.0f }, juce::ModifierKeys::leftButtonModifier));
                ring->mouseDrag(mouseAt(*ring, { 22.0f, -60.0f }, juce::ModifierKeys::leftButtonModifier, 1, true));
                ring->mouseUp(mouseAt(*ring, { 22.0f, -60.0f }, {}, 1, true));
                std::vector<float> after;
                for (auto* p : synth->getParameters())
                    after.push_back(p->getValue());
                expect(after == values, "nothing changed");
            }
            else
                expect(false, "Env 1's ring on A's level, its fold open");
            matrix.toggleFixed(0);
            panel->frameNow();
            // a double-click on a socket: Thickness onto P2's cutoff
            const int before = matrix.groupCount(0);
            auto* socket = map.find("matrix.cell.Thickness.A.P2.Ladder.Cutoff");
            expect(socket != nullptr && matrix.lineOfCell(socket) < 0, "Thickness's socket on P2's cutoff");
            if (socket != nullptr)
            {
                socket->mouseDoubleClick(mouseAt(*socket, { 22.0f, 22.0f }, juce::ModifierKeys::leftButtonModifier, 2));
                panel->frameNow();
                expectEquals(matrix.groupCount(0), before + 1, "a routing made");
                bool made = false;
                for (const auto& l : matrix.lines())
                    made = made || (l.source == "Thickness" && l.row.targetId == "pA.p2.p1" && std::abs(l.row.amount - 0.25f) < 1.0e-4f);
                expect(made, "Thickness on P2's cutoff at +25 %");
                expect(matrix.boxOpen() && matrix.selection() >= 0, "the new knob selected, its box open");
                expect(synth->undo(), "one undo step");
                panel->frameNow();
                expectEquals(matrix.groupCount(0), before, "undone");
            }
            // a whole layer's pitch has no one setting: nothing made, and the hint line says why
            int pitchCell = -1;
            for (std::size_t i = 0; i < matrix.gridCells().size() && pitchCell < 0; ++i)
            {
                const auto& c = matrix.gridCells()[i];
                if (c.kind == Matrix::GridCell::Kind::socket
                    && matrix.lines()[static_cast<std::size_t>(matrix.gridRows()[static_cast<std::size_t>(c.row)].line)].row.targetId.isEmpty())
                    pitchCell = static_cast<int>(i);
            }
            expect(pitchCell >= 0, "a whole layer's target in the grid, with a socket");
            if (pitchCell >= 0)
            {
                const auto c = matrix.gridCells()[static_cast<std::size_t>(pitchCell)];
                juce::String why;
                expect(! matrix.makeAt(c.column, c.row, why) && why.contains("can't be a destination here."), why);
                c.part->mouseDoubleClick(mouseAt(*c.part, { 22.0f, 22.0f }, juce::ModifierKeys::leftButtonModifier, 2));
                expect(board.hintLine().says().contains("can't be a destination here."), board.hintLine().says());
                expectEquals(matrix.groupCount(0), before, "nothing made");
            }
            // a layer with no free row left: its sockets fade and take nothing, and the hint line says why
            for (int n = 0; routings.freeRows(0, RoutingRow::Kind::matrix) > 0 && n < 200; ++n) // one row a source and setting
                (void) routings.add(0, 1 + n % 29, "pA.g1.p" + juce::String(1 + n / 29), 0.1f);
            panel->frameNow();
            const auto rows = routings.rows().size();
            int fullSocket = -1;
            for (std::size_t i = 0; i < matrix.gridCells().size() && fullSocket < 0; ++i)
            {
                const auto& c = matrix.gridCells()[i];
                const auto& line = matrix.lines()[static_cast<std::size_t>(matrix.gridRows()[static_cast<std::size_t>(c.row)].line)];
                if (c.kind == Matrix::GridCell::Kind::socket && line.group == 0 && line.row.targetId.isNotEmpty())
                    fullSocket = static_cast<int>(i);
            }
            expect(fullSocket >= 0, "a socket of layer A");
            if (fullSocket >= 0)
            {
                const auto c = matrix.gridCells()[static_cast<std::size_t>(fullSocket)];
                expect(c.full, "faded: the layer is full");
                juce::String why;
                expect(! matrix.makeAt(c.column, c.row, why) && why.contains("Layer A: all 24 mod slots in use."), why);
                c.part->mouseDoubleClick(mouseAt(*c.part, { 22.0f, 22.0f }, juce::ModifierKeys::leftButtonModifier, 2));
                expect(board.hintLine().says().contains("Layer A: all 24 mod slots in use."), board.hintLine().says());
            }
            expectEquals(routings.rows().size(), rows);
            synth->setCurrentProgram(presetIndex("Supersaw"));
            (void) clickOn(*panel, "matrix.list");
            frame();
        }
        board.setShowingForTesting(false);
    }
};

static PanelLidTests panelLidTests;

namespace
{
    juce::var mcpRequest(int id, const juce::String& method, const juce::var& params = {})
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("jsonrpc", "2.0");
        o->setProperty("id", id);
        o->setProperty("method", method);
        if (! params.isVoid())
            o->setProperty("params", params);
        return juce::var(o);
    }

    juce::String firstText(const juce::var& response) { return response["result"]["content"][0]["text"].toString(); }
}

class McpLidTests final : public juce::UnitTest
{
public:
    McpLidTests() : juce::UnitTest("MCP server: the lid and the Matrix", "Tools") {}

    void runTest() override
    {
        beginTest("lid, tabs, the Matrix's rows read, an amount set, a choice made, a row removed, list and grid, pictures");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        auto server = std::make_unique<coolsynth::mcp::Server>("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        int id = 100;
        auto call = [&](const juce::String& arguments) { return server->handleMessage(mcpRequest(++id, "tools/call", juce::JSON::parse(arguments))); };
        auto click = [&](const juce::String& args) { return firstText(call(R"({"name":"click","arguments":)" + args + "}")); };
        auto readScreen = [&] { return firstText(call(R"({"name":"read_screen","arguments":{}})")); };
        auto firstLine = [&] { return readScreen().upToFirstOccurrenceOf("\n", false, false); };
        auto& matrix = panel->board().matrix();

        // 0.25.0 (D604): the first line names the four views; the Editor (the lid) shown at first
        // 0.32.0 (D647): Play and the Editor a pair, exactly one on: Play hides the Editor, a click on "lid" (the lit
        // Editor) brings it back; the button's light in its words
        expect(firstLine().contains("Editor shown on Layer A"), firstLine());
        expect(click(R"({"name":"view.play"})").startsWith("Clicked view.play"));
        expect(firstLine().contains("Play shown") && firstLine().contains("Editor hidden"), firstLine());
        expect(readScreen().contains("view.editor: button, Editor in the title bar, not chosen"), "the Editor's state in its value"); // 0.33.0
        expect(click(R"({"name":"lid"})").startsWith("Clicked lid"));
        expect(firstLine().contains("Editor shown on Layer A"), firstLine());
        expect(readScreen().contains("view.editor: button, Editor in the title bar, chosen: filled light"), "the Editor's state in its value");
        expect(readScreen().contains("  search: text field, empty (not shown now)"), "a name whose part is hidden says so: the sound list's popup closed");
        {
            // a click answers with what the panel says, not with the list of every name (some 4000 tokens with the Matrix)
            const auto answer = click(R"({"name":"tab.matrix"})");
            expect(answer.contains("MATRIX: ") && answer.contains(" fixed (matrix.fixed."), "what the panel says");
            expect(! answer.contains("NAMES (") && ! answer.contains("matrix.row.1.amount"), "without the names");
            expect(answer.length() < readScreen().length() / 2, "under half of read_screen's length");
        }
        expect(click(R"({"name":"tab.matrix"})").startsWith("Clicked tab.matrix"));
        auto screen = readScreen();
        // WP16: the grid first; its holder, its buttons and the knob's box by name; the list a click away
        expect(screen.upToFirstOccurrenceOf("\n", false, false).contains("Editor shown on the Matrix as a grid"), screen.upToFirstOccurrenceOf("\n", false, false));
        for (const char* said : { "matrix.cells: grid, ", "matrix.grid: button, lit", "matrix.list: button, unlit", "matrix.box: section, the knob's box, closed",
                                  "matrix.cell.Thickness.A.P2.Ladder.Cutoff: socket, empty" })
            expect(screen.contains("  " + juce::String(said)), juce::String("read_screen lacks ") + said);
        expect(screen.contains("the grid: ") && screen.contains("sockets"), "the grid as text");
        expect(click(R"({"name":"matrix.list"})").startsWith("Clicked matrix.list"));
        screen = readScreen();
        expect(screen.upToFirstOccurrenceOf("\n", false, false).contains("Editor shown on the Matrix as a list"), screen.upToFirstOccurrenceOf("\n", false, false));
        expect(screen.contains("MATRIX: "), "the routings as text");
        // 0.11.0 (WP34 bundle 3): the target by its name, "A · Ladder · Cutoff"
        expect(screen.contains(juce::String(juce::CharPointer_UTF8("Warmth \xe2\x86\x92 A \xc2\xb7 Ladder \xc2\xb7 Cutoff   -35 %"))), "Warmth's row: the setting's own text");
        expect(screen.contains("01 Layer A, 5 of 24:") && ! screen.contains("Layer A effects, 0:") && screen.contains("Master effects, 3:"), "the groups (0.12.2: a layer's effects their own; 0.22.0: none without routes)");
        for (const char* nameText : { "tab.layerA", "tab.layerB", "tab.matrix", "matrix", "matrix.list", "matrix.grid", "matrix.row.1", "matrix.row.1.amount",
                                  "matrix.row.1.remove", "matrix.row.1.via", "matrix.row.1.curve", "matrix.cell.Warmth.A.P2.Ladder.Cutoff" })
            expect(screen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);

        // an amount set by a value, one undo puts it back
        auto* amount = synth->getValueTreeState().getParameter("pA.mod1.amount");
        const float was = amount->getValue();
        const auto set = click(R"({"name":"matrix.row.1.amount","value":0.25})");
        expect(set.startsWith("Clicked matrix.row.1.amount to 0.250 (-50 %)"), set.substring(0, 80));
        expectWithinAbsoluteError(amount->convertFrom0to1(amount->getValue()), -0.5f, 1.0e-4f);
        expect(synth->undo(), "one undo");
        expectWithinAbsoluteError(amount->getValue(), was, 1.0e-6f, "puts it back");
        expect(click(R"({"name":"matrix.row.1.amount"})").startsWith("Not set"), "an amount wants a value");

        // what scales it and its curve, by name
        expect(click(R"({"name":"matrix.row.1.via","choice":"Vibrato"})").startsWith("Clicked matrix.row.1.via to Vibrato"));
        expectEquals(matrix.lines().front().via, juce::String("Vibrato"));
        expect(readScreen().contains("scaled by Vibrato"));
        expect(click(R"({"name":"matrix.row.1.via","choice":"Off"})").startsWith("Clicked"));
        expect(matrix.lines().front().via.isEmpty());
        expect(click(R"({"name":"matrix.row.1.curve","choice":"Exponential"})").startsWith("Clicked"));
        expectEquals(matrix.lines().front().curve, juce::String("Exponential"));
        expect(click(R"({"name":"matrix.row.1.curve","choice":"Wobbly"})").startsWith("Not set"), "an unknown choice");
        expect(click(R"({"name":"matrix.row.1.curve"})").contains("Linear, Unipolar"), "no choice: the choices");
        // its source, by name (D378)
        expect(click(R"({"name":"matrix.row.1.source","choice":"Voice LFO 2"})").startsWith("Clicked matrix.row.1.source to Voice LFO 2"));
        expectEquals(matrix.lines().front().source, juce::String("Voice LFO 2"));
        expect(click(R"({"name":"matrix.row.1.source","choice":"Off"})").startsWith("Not set"), "Off is not a source");
        expect(synth->undo(), "one undo");
        panel->frameNow();
        expectEquals(matrix.lines().front().source, juce::String("Warmth"));
        // the connections the engine always makes: folded, opened by name
        // 0.31.0: Env Amount on both of Supersaw's filters; 0.34.0 (D664): Velocity to Cutoff on both too
        expect(readScreen().contains("matrix.fixed.A: fold, folded: 9 fixed"));
        expect(click(R"({"name":"matrix.fixed.A"})").startsWith("Clicked matrix.fixed.A"));
        expect(readScreen().contains("matrix.fixed.A: fold, open: 9"));
        expect(click(R"({"name":"matrix.fixed.A"})").startsWith("Clicked"));
        // a grid knob takes a value as its row's amount does
        expect(click(R"({"name":"matrix.cell.Warmth.A.P2.Ladder.Cutoff","value":0.75})").startsWith("Clicked matrix.cell.Warmth.A.P2.Ladder.Cutoff to 0.750 (50 %)"));
        expectWithinAbsoluteError(amount->convertFrom0to1(amount->getValue()), 0.5f, 1.0e-4f);
        expect(synth->undo());

        // a row removed
        const auto count = matrix.lines().size();
        expect(click(R"({"name":"matrix.row.1.remove"})").startsWith("Clicked matrix.row.1.remove"));
        expectEquals(static_cast<int>(matrix.lines().size()), static_cast<int>(count) - 1);
        expect(synth->undo());
        panel->frameNow();
        expectEquals(static_cast<int>(matrix.lines().size()), static_cast<int>(count));

        // list and grid (WP16): a knob clicked selects it and opens its box; the box's parts by name; a socket adds
        expect(click(R"({"name":"matrix.grid"})").startsWith("Clicked"));
        expect(firstLine().contains("the Matrix as a grid"), firstLine());
        {
            const auto picked = click(R"({"name":"matrix.cell.Warmth.A.P2.Ladder.Cutoff"})");
            expect(picked.startsWith("Clicked") && picked.contains("its box open"), picked.substring(0, 120));
        }
        expectEquals(matrix.selection(), 0, "Warmth's routing selected");
        expect(matrix.boxOpen(), "its box open");
        expect(readScreen().contains(juce::String(juce::CharPointer_UTF8("matrix.box: section, the knob's box of Warmth \xe2\x86\x92 A \xc2\xb7 Ladder \xc2\xb7 Cutoff: -35 %"))), // 0.11.0 (WP34 bundle 3)
               "the box read");
        expect(click(R"({"name":"matrix.box.via","choice":"Vibrato"})").startsWith("Clicked matrix.box.via to Vibrato"));
        panel->frameNow();
        expectEquals(matrix.lines().front().via, juce::String("Vibrato"), "Scaled by from the box");
        expect(synth->undo());
        panel->frameNow();
        expect(click(R"({"name":"matrix.box.bypass"})").startsWith("Clicked"));
        panel->frameNow();
        expect(matrix.lines().front().row.bypassed, "bypassed from the box");
        expect(readScreen().contains("matrix.box.bypass: switch, Bypass, on"), "the switch read");
        expect(synth->undo(), "one undo step");
        panel->frameNow();
        expect(! matrix.lines().front().row.bypassed, "undone");
        {
            const auto groupA = matrix.groupCount(0);
            // after 0.11.0: a click adds nothing and says how; the choice "double-click" adds as the mouse's double-click
            expect(click(R"({"name":"matrix.cell.Thickness.A.P2.Ladder.Cutoff"})").startsWith("Clicked"), "a socket clicked");
            panel->frameNow();
            expectEquals(matrix.groupCount(0), groupA, "a click adds nothing");
            expect(click(R"({"name":"matrix.cell.Thickness.A.P2.Ladder.Cutoff","choice":"double-click"})").startsWith("Clicked"), "a socket double-clicked");
            panel->frameNow();
            expectEquals(matrix.groupCount(0), groupA + 1, "a routing added at the socket");
            expect(synth->undo());
            panel->frameNow();
            expectEquals(matrix.groupCount(0), groupA, "undone");
        }
        expect(click(R"({"name":"matrix.list"})").startsWith("Clicked"));
        expect(! synth->getViewState().matrixAsGrid);

        // a picture of the Matrix has its size; a value set from outside is in a picture taken at once
        const auto picture = call(R"({"name":"screenshot","arguments":{"area":"matrix","zoom":1}})");
        expectEquals(picture["result"]["content"][0]["type"].toString(), juce::String("image"));
        expect(picture["result"]["content"][1]["text"].toString().contains(juce::String(matrix.getWidth()) + " x " + juce::String(matrix.getHeight())),
               picture["result"]["content"][1]["text"].toString());
        const auto pictureOf = [&](const char* area) { return call(R"({"name":"screenshot","arguments":{"area":")" + juce::String(area) + R"(","zoom":1}})")["result"]["content"][0]["data"].toString(); };
        const auto before = pictureOf("matrix.row.2.amount");
        const auto moved = firstText(call(R"({"name":"set_values","arguments":{"values":{"pA.mod2.amount":"90 %"}}})"));
        expect(moved.contains("pA.mod2.amount"), moved);
        expect(pictureOf("matrix.row.2.amount") != before, "the amount's picture changed");
        expect(readScreen().contains("90 %"), "read_screen says it");
        expectWithinAbsoluteError(synth->getValueTreeState().getParameter("pA.mod2.amount")->convertFrom0to1(synth->getValueTreeState().getParameter("pA.mod2.amount")->getValue()), 0.9f, 1.0e-4f, "\"90 %\" is 0.9");
        expect(firstText(call(R"({"name":"set_values","arguments":{"values":{"pA.mod2.amount":"-35"}}})")).contains("pA.mod2.amount = -35 %"), "a bare -35 is -35 %");
        expect(static_cast<bool>(call(R"({"name":"screenshot","arguments":{"area":"soundList"}})")["result"]["isError"]), "the sound list's popup is not in view while closed");

        expect(click(R"({"name":"view.play"})").startsWith("Clicked view.play")); // 0.32.0: Play hides the Editor (D647)
        expect(firstLine().contains("Editor hidden"), firstLine());
        editor.reset();
    }
};

static McpLidTests mcpLidTests;
