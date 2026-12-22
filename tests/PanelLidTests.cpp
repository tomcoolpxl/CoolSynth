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
#include "ui/kit/Draw.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "PaintTiming.h"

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

    using coolsynth::tests::paintTiming::medianMs;
    using coolsynth::tests::paintTiming::bestMs;

    /** Counts the editor's changes of size: a tab must ask for none. */
    struct SizeWatch final : juce::ComponentListener
    {
        int changes = 0;
        void componentMovedOrResized(juce::Component&, bool, bool resized) override { changes += resized ? 1 : 0; }
    };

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
                expectEquals(board.getHeight(), 994);
                play->click();
                expect(! view.lidOpen && view.playOpen, "Play on, the Editor hidden");
                expectEquals(board.getHeight(), 685);
                expectEquals(editor->getHeight(), juce::roundToInt(halfScale * 685), "the window keeps its scale");
                expect(! nav.lampOn(Nav::editor) && nav.lampOn(Nav::play), "the Editor's light dark, Play's lit");
                expect(! board.rack().row(0).isVisible() && board.editor().isVisible(), "the rack's rows gone, the navigation row kept");
                lid->click();
                expect(view.lidOpen && ! view.playOpen);
                expectEquals(view.tab, 0, "on the tab it had");
                expectEquals(board.getHeight(), 994);
                expectEquals(editor->getHeight(), 497);
                board.toggleKeys();
                expectEquals(board.getHeight(), 932);
                play->click();
                expectEquals(board.getHeight(), 623, "the Play view with the keys hidden");
                expectEquals(editor->getHeight(), juce::roundToInt(halfScale * 623)); // the player's scale kept: a fitted size's whole pixels do not change it (0.10.0)
                lid->click();
                expectEquals(board.getHeight(), 932);
                board.toggleKeys();
                expectEquals(board.getHeight(), 994);
            }
        }

        beginTest("The window asked to open taller than the screen lowers its scale and is no taller than the screen");
        {
            // 0.32.0: from the Play view (685; the Editor hidden alone, 471, went with D647)
            (void) clickOn(*panel, "view.play");
            expectEquals(board.getHeight(), 685, "the Play view");
            const int screen = panel->screenHeight();
            const double scale = 0.95 * screen / 685.0; // the Play view fits; the Editor at that scale would not
            editor->setSize(juce::roundToInt(1280.0 * scale), juce::roundToInt(685.0 * scale));
            expect(scale * 994.0 > screen, "the test's scale is large enough: " + juce::String(scale, 3));
            (void) clickOn(*panel, "lid");
            logMessage("the Editor shown at a scale of " + juce::String(scale, 3) + ": the window " + juce::String(editor->getWidth()) + " x "
                       + juce::String(editor->getHeight()) + " on a screen " + juce::String(screen) + " high");
            expect(editor->getHeight() <= screen, "no taller than the screen");
            expectWithinAbsoluteError(static_cast<double>(editor->getWidth()) / editor->getHeight(), 1280.0 / 994.0, 0.01, "the shape kept");
            editor->setSize(1280, 994);
        }

        beginTest("Layer A, Layer B and the Matrix have the same height; switching between them asks for no new window size");
        {
            expect(view.lidOpen, "the Editor shown");
            SizeWatch watch;
            editor->addComponentListener(&watch);
            const auto bounds = editor->getBounds();
            for (const char* tab : { "tab.matrix", "tab.layerB", "tab.matrix", "tab.layerA", "tab.matrix" })
            {
                expect(clickOn(*panel, tab).startsWith("Clicked"), tab);
                expectEquals(board.getHeight(), 994, tab);
            }
            expectEquals(watch.changes, 0, "no change of the window's size");
            expect(editor->getBounds() == bounds);
            editor->removeComponentListener(&watch);
            expectEquals(view.tab, 2);
            expect(matrix.isVisible() && board.editor().isVisible(), "the Matrix shows under the tabs");
            // 0.22.0 (D591): the modulation lane at the editor's foot, its own foot 13 over the hint line as the effects
            // lane's on a layer tab; the Matrix down to the modulation section, the two lanes apart by their gap alone
            const auto modulation = board.rack().strip().getBounds();
            expectEquals(modulation.getBottom() - 4, board.editor().getBottom() - juce::roundToInt(coolsynth::ui::designHeights::effectsToHint),
                         "the modulation lane's foot 13 over the hint line");
            expectEquals(matrix.getBottom(), modulation.getY(), "the Matrix down to the modulation section");
            {
                // at 175 %, the scale the cost step below draws at: a section keeps its image at the scale of its first
                // paint while the window counts as resizing, and one at 100 % here would be stretched in every frame there
                constexpr float scale = 1.75f;
                const auto shot = board.createComponentSnapshot(board.getLocalBounds(), true, scale);
                const auto at = [&](int y) { return shot.getPixelAt(3, juce::roundToInt(static_cast<float>(y) * scale)); };
                const auto margin = at(matrix.getBottom() - 20);
                // 0.33.0: the two sections meet on a quarter pixel at 175 % (723), where their edges blend a level or two
                // darker (0B0F11 on 0D1114); a rule would be far more, so within 4 levels a channel
                const auto near = [](juce::Colour a, juce::Colour b)
                {
                    return std::abs(a.getRed() - b.getRed()) <= 4 && std::abs(a.getGreen() - b.getGreen()) <= 4 && std::abs(a.getBlue() - b.getBlue()) <= 4;
                };
                for (int y = matrix.getBottom() - 4; y <= modulation.getY() + 4; ++y)
                    expect(near(at(y), margin), "no rule between the Matrix and the modulation lane, in the margin at y " + juce::String(y) + ": "
                                                + at(y).toDisplayString(false) + " (the margin " + margin.toDisplayString(false) + ", the Matrix to " + juce::String(matrix.getBottom()) + ")");
            }
            // WP16: the grid shows first, its button lit; the list's tests below run on the list
            expect(view.matrixAsGrid && matrix.showsGrid(), "the grid first (WP16)");
            expect(clickOn(*panel, "matrix.list").startsWith("Clicked"));
            expect(! view.matrixAsGrid && ! matrix.showsGrid(), "the list a click away");
        }

        auto& routings = synth->getModRoutings();
        beginTest("The Matrix's rows are ModRoutings::rows(): per group, sources, targets and amounts, for three sounds");
        {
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
            // 0.31.0: Env 2 to the cutoff of each of Supersaw's two filters, a row each
            expectEquals(matrix.fixedCount(0), 8, "layer A: eight (0.22.0: the wheel to Layer LFO 1 at 0 too; 0.31.0: EG int on both filters)");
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
            expect(valueOf("matrix.fixed.A").contains("folded: 8 fixed"), valueOf("matrix.fixed.A"));
            auto screen = panel->describeForMcp();
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("\xe2\x96\xb8 8 fixed (matrix.fixed.A, folded)"))), "read_screen prints the fold's line");
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("\xe2\x96\xb8 5 fixed (matrix.fixed.B, folded)"))));
            expect(! screen.contains(juce::String(juce::CharPointer_UTF8("Env 1 \xe2\x86\x92 A \xc2\xb7 Amp \xc2\xb7 Level   always made"))), "and not its rows");
            expect(clickOn(*panel, "matrix.fixed.A").startsWith("Clicked"));
            expect(view.fixedRowsOpen[0] && ! view.fixedRowsOpen[1], "layer A's open, B's folded");
            expectEquals(matrix.rowsListed(), folded + 8, "eight rows more");
            expect(valueOf("matrix.fixed.A").contains("open: 8"), valueOf("matrix.fixed.A"));
            screen = panel->describeForMcp();
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("\xe2\x96\xbe 8 fixed (matrix.fixed.A, open)"))));
            expect(screen.contains(juce::String(juce::CharPointer_UTF8("Env 1 \xe2\x86\x92 A \xc2\xb7 Amp \xc2\xb7 Level   fixed"))), "its rows");
            // the rows numbered as shown: layer A's eight follow its own five
            for (int n = 0; n < matrix.rowsListed(); ++n)
                expect(matrix.lines()[static_cast<std::size_t>(matrix.lineAt(n))].fixed == (n >= 5 && n < 13), "row " + juce::String(n + 1));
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

        auto& repaints = board.repaints();
        board.setShowingForTesting(true);
        double now = 0.0;
        auto frame = [&] { now += 1.0 / 60.0; board.frame(now); };

        beginTest("With the lid open on the Matrix and nothing changing, twenty frames cause no paint call; an amount set from outside repaints only its row's moving part");
        {
            expect(view.lidOpen && view.tab == 2 && ! view.matrixAsGrid);
            matrix.bringIntoView(1); // Thickness's row, which the steps above left scrolled out of view
            frame();
            frame();
            const int before = repaints.asked();
            for (int i = 0; i < 20; ++i)
                frame();
            expectEquals(repaints.asked(), before, "no repaint asked for");
            const int line = 1; // Thickness
            auto* bar = dynamic_cast<Matrix::AmountBar*>(map.find("matrix.row." + juce::String(line + 1) + ".amount"));
            expect(bar != nullptr);
            const auto& r = matrix.lines()[static_cast<std::size_t>(line)].row;
            auto* amount = synth->getValueTreeState().getParameter(coolsynth::parameters::v3::matrixParameterId(coolsynth::parameters::v3::Part::a, r.index + 1, "amount"));
            // The first change also turns the sound edited, and the top bar's name gains " (edited)" (D421): one more
            // repaint, once. Measured from the second change on.
            repaints.forget();
            amount->setValueNotifyingHost(amount->convertTo0to1(0.55f));
            frame();
            bool nameRepainted = false;
            for (auto* c : repaints.since())
                nameRepainted = nameRepainted || map.nameOf(*c) == "sound.name";
            expect(nameRepainted, "the first change: the name reads edited");
            repaints.forget();
            amount->setValueNotifyingHost(amount->convertTo0to1(0.6f)); // as a host's automation, a controller, the MCP
            expect(repaints.since().empty(), "nothing before the frame");
            frame();
            expectEquals(static_cast<int>(repaints.since().size()), 1, "one repaint");
            expect(! repaints.since().empty() && repaints.since().front() == bar, "the row's bar");
            repaints.forget();
            frame();
            expect(repaints.since().empty(), "and nothing on the next frame");
            // the grid: the knob of that routing (its dot and number, in the layer over the cells, repaint with it)
            (void) clickOn(*panel, "matrix.grid");
            frame();
            repaints.forget();
            for (int i = 0; i < 20; ++i)
                frame();
            expect(repaints.since().empty(), "the grid: no repaint with nothing changing");
            amount->setValueNotifyingHost(amount->convertTo0to1(0.2f));
            frame();
            expectEquals(static_cast<int>(repaints.since().size()), 1, "the grid: one repaint");
            expect(! repaints.since().empty() && map.nameOf(*repaints.since().front()).startsWith("matrix.cell."),
                   "a knob: " + (repaints.since().empty() ? juce::String() : map.nameOf(*repaints.since().front())));
            (void) clickOn(*panel, "matrix.list");
            frame();
        }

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
                repaints.forget();
                knob->mouseDown(mouseAt(*knob, at, juce::ModifierKeys::leftButtonModifier));
                for (int i = 1; i <= 30; ++i) // 90 design pixels up: half the knob's 180, a whole unit of the -1 to 1
                    knob->mouseDrag(mouseAt(*knob, at.translated(0.0f, -3.0f * static_cast<float>(i)), juce::ModifierKeys::leftButtonModifier, 1, true));
                knob->mouseUp(mouseAt(*knob, at.translated(0.0f, -90.0f), {}, 1, true));
                expectWithinAbsoluteError(plain(), juce::jmin(1.0f, before + 1.0f), 0.002f, "90 pixels up: a whole unit");
                bool onlyKnob = ! repaints.since().empty();
                for (auto* c : repaints.since())
                    onlyKnob = onlyKnob && c == knob;
                expect(onlyKnob, "only the knob repainted");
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
            if (auto* ring = map.find("matrix.cell.Env1.A.AMP.Level"); ring != nullptr)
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

        beginTest("Every name in the map lies inside its section's bounds and has a size, in each state");
        {
            const auto check = [&](const juce::String& state)
            {
                panel->frameNow();
                int checked = 0;
                for (const auto& e : map.all())
                {
                    auto* c = e.component;
                    if (! visibleWithin(c, &board))
                        continue;
                    expect(! c->getBounds().isEmpty(), state + ": " + e.name + " has a size");
                    const coolsynth::panel::Section* section = nullptr;
                    for (auto* at = c; at != nullptr && section == nullptr; at = at->getParentComponent())
                        section = dynamic_cast<const coolsynth::panel::Section*>(at);
                    if (section == nullptr)
                        continue; // the cards over the board
                    // the part of it in view: clipped by every parent up to the board
                    auto area = board.getLocalArea(c, c->getLocalBounds());
                    for (auto* at = c->getParentComponent(); at != nullptr && at != &board; at = at->getParentComponent())
                        area = area.getIntersection(board.getLocalArea(at, at->getLocalBounds()));
                    expect(! area.isEmpty(), state + ": " + e.name + " is in view");
                    expect(section->getBounds().contains(area), state + ": " + e.name + " " + area.toString() + " inside " + section->getBounds().toString());
                    ++checked;
                }
                logMessage(state + ": " + juce::String(checked) + " names checked");
            };
            // 0.25.0 (D604): the Play view's lanes, where the closed lid's were. 0.32.0 (D647): Play and the Editor a
            // pair, exactly one on: the Editor hidden alone and all four views are no states any more
            (void) clickOn(*panel, "view.play");
            expect(view.playOpen && ! view.lidOpen, "Play on, the Editor off");
            check("the Editor hidden, Play shown");
            (void) clickOn(*panel, "view.controls");
            expect(! view.macrosShown(), "Controls off");
            check("the Play view, Controls hidden");
            (void) clickOn(*panel, "view.controls");
            (void) clickOn(*panel, "lid");
            expect(view.lidOpen && ! view.playOpen, "the Editor on, Play off");
            (void) clickOn(*panel, "tab.layerA");
            check("the Editor shown on layer A");
            (void) clickOn(*panel, "tab.matrix");
            check("the Matrix as a list");
            (void) clickOn(*panel, "matrix.fixed.A");
            check("the Matrix as a list, layer A's fold open");
            (void) clickOn(*panel, "matrix.grid");
            check("the Matrix as a grid");
            (void) clickOn(*panel, "matrix.list");
        }

        beginTest("What the Matrix costs to draw: the software renderer at 175 %, layer A's fold open");
        {
            expect(view.fixedRowsOpen[0], "the fold left open by the step above");
            auto* bar = map.find("matrix.row.1.amount");
            expect(bar != nullptr && matrix.isVisible());
            if (bar != nullptr)
            {
                const auto at = matrix.getLocalPoint(bar, juce::Point<int>());
                // drawn where the window draws it, at its place under the editor's top (164, on whole pixels at 175 %): the
                // Matrix at 198 (0.10.0, where it was 360) falls between two pixels at 175 % and is put on whole ones
                // by its place on the board, as the layer tab's rows are (PanelRackTests)
                // 0.33.0: from a whole pixel of the board at 175 % over the editor's top (265, a quarter pixel there)
                const int dy = matrix.getY() - (board.editor().getY() - board.editor().getY() % 4);
                const int w = matrix.getWidth(), h = matrix.getHeight() + dy;
                // a frame of the Matrix list: its kept still parts with one amount moving over them
                const auto listFrame = [&](juce::Graphics& g)
                {
                    g.setOrigin({ 0, dy });
                    matrix.paint(g);
                    g.setOrigin(at);
                    bar->paint(g);
                };
                // the Matrix made anew: its kept image dropped, then drawn
                const auto anew = [&](juce::Graphics& g)
                {
                    g.setOrigin({ 0, dy });
                    matrix.remake();
                    matrix.paint(g);
                };
                // the whole open window made anew
                const auto whole = [&](juce::Graphics& g)
                {
                    board.setSkin(synth->panelTheme(), synth->panelValueMarks());
                    board.paintEntireComponent(g, false);
                };
                // one amount's repaint, as JUCE does it: the section copies that rectangle from its kept image, the bar
                // draws over it
                const auto barAt = juce::Rectangle<int>(at, at + juce::Point<int>(bar->getWidth(), bar->getHeight()));
                const auto barRepaint = [&](juce::Graphics& g)
                {
                    g.setOrigin(-barAt.getPosition());
                    g.reduceClipRegion(barAt);
                    matrix.paint(g);
                    g.setOrigin(barAt.getPosition());
                    bar->paint(g);
                };
                medianMs(w, h, listFrame); // the kept image made at this scale once
                const double barMs = medianMs(barAt.getWidth(), barAt.getHeight(), barRepaint);
                const double frameMs = bestMs(w, h, listFrame); // held to a limit: the best of five medians
                const double anewMs = medianMs(w, h, anew);
                const double wholeMs = medianMs(board.getWidth(), board.getHeight(), whole);
                logMessage("draw, ms (median of 9, software renderer at 175 %; the frame the best of five medians): one amount's repaint " + juce::String(barMs, 3)
                           + "; a frame of the Matrix list's kept still parts with one amount moving "
                           + juce::String(frameMs, 2) + " (budget 5); the Matrix made anew " + juce::String(anewMs, 1)
                           + " (a section made anew, budget 30, printed); the whole open window made anew " + juce::String(wholeMs, 1)
                           + " (budget 150, printed)");
                expect(frameMs < 7.5, "a frame of the Matrix list with one amount moving: " + juce::String(frameMs, 2) + " ms, over 7.5 (budget 5)");
            }
        }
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
        expect(readScreen().contains("matrix.fixed.A: fold, folded: 8 fixed")); // 0.31.0: EG int on both of Supersaw's filters
        expect(click(R"({"name":"matrix.fixed.A"})").startsWith("Clicked matrix.fixed.A"));
        expect(readScreen().contains("matrix.fixed.A: fold, open: 8"));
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

/*
    D442: a Matrix row's curve word. "Exp" and "Log" where the whole word would come nearer the remove button than a bar's
    name comes to its value (1.95); every other curve whole; no word reaches the button. By the rule and in the drawn
    list. The processor and editor live on the heap (MSVC Debug frames).
*/
class PanelMatrixCurveWordTests final : public juce::UnitTest
{
public:
    PanelMatrixCurveWordTests() : juce::UnitTest("Panel: the Matrix's curve words", "Interface") {}

    void runTest() override
    {
        beginTest("D442: no curve's word reaches the remove button; Exp and Log where the whole word does not fit");
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto& curves = coolsynth::parameters::v3::modCurveNames();
        const float room = Matrix::curveGap({}); // from the word's start to the button
        juce::StringArray wordsShown;
        for (const auto& curve : curves)
        {
            const auto shown = Matrix::curveLettered(curve);
            const float gap = Matrix::curveGap(shown), wholeGap = Matrix::curveGap(curve);
            logMessage(curve + ": lettered " + shown + ", ends " + juce::String(room - gap, 1) + " into a room of " + juce::String(room, 1)
                       + ", " + juce::String(gap, 2) + " before the remove button" + (shown == curve ? juce::String() : " (the whole word " + juce::String(wholeGap, 2) + ")"));
            expect(gap >= 0.0f, curve + ": its word ends before the remove button, " + juce::String(gap, 2));
            // the rule (D442): the whole word where it fits, else Exp and Log; WP29's sentence case lets both fit today
            if ((curve == "Exponential" || curve == "Logarithmic") && wholeGap < Matrix::curveNear)
                expectEquals(shown, juce::String(curve == "Exponential" ? "Exp" : "Log"), curve + ": the short word");
            else
                expectEquals(shown, curve, curve + ": whole, it fits (" + juce::String(wholeGap, 2) + ")");
            wordsShown.add(shown);
        }

        beginTest("D442: in the drawn list, six rows one per curve: every word clear of the remove button, Exp and Log printed");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& matrix = panel->board().matrix();
        auto& map = panel->board().map();
        // 0.25.0 (D604): the Editor shown at first; the Matrix tab shows it in any case
        expect(panel->clickForMcp("tab.matrix").startsWith("Clicked"));
        expect(panel->clickForMcp("matrix.list").startsWith("Clicked"));
        // six rows more on layer A, then every row listed a curve, the six in turn, from the last up (as D431's picture)
        const auto& all = coolsynth::panel::sources::all();
        const char* const targets[] { "pA.g1.p1", "pA.g1.p2", "pA.g1.p3", "pA.g1.p4", "pA.p1.p1", "pA.p1.p2" };
        for (int i = 0; i < 6; ++i)
            (void) synth->getModRoutings().add(0, all[static_cast<std::size_t>(i)].id, targets[i], 0.1f * static_cast<float>(i + 1));
        panel->frameNow();
        for (int n = matrix.rowsListed(); n >= 1; --n)
            (void) panel->clickForMcp("matrix.row." + juce::String(n) + ".curve", std::nullopt, curves[(n - 1) % curves.size()]);
        panel->frameNow();
        auto* remove = map.find("matrix.row.1.remove");
        expect(remove != nullptr, "the first row's remove button");
        if (remove != nullptr)
        {
            // 0.32.0 (D647): with routes in both layers the list stands in two columns, each with its own remove
            // buttons; a word is held to the remove button of its own column (the first one at or after its start)
            std::vector<float> buttonLefts;
            for (int n = 1; n <= matrix.rowsListed(); ++n)
                if (auto* r = map.find("matrix.row." + juce::String(n) + ".remove"))
                    buttonLefts.push_back(static_cast<float>(matrix.getLocalArea(r, r->getLocalBounds()).getX()));
            std::sort(buttonLefts.begin(), buttonLefts.end());
            buttonLefts.erase(std::unique(buttonLefts.begin(), buttonLefts.end()), buttonLefts.end());
            logMessage(juce::String(matrix.inTwoColumns() ? "two columns" : "one column") + ", " + juce::String(static_cast<int>(buttonLefts.size()))
                       + " remove button places");
            const auto buttonAfter = [&buttonLefts](float x)
            {
                for (const float left : buttonLefts)
                    if (left >= x)
                        return left;
                return -1.0f;
            };
            std::vector<coolsynth::kit::DrawnPart> drawn;
            {
                juce::Image image(juce::Image::ARGB, matrix.getWidth(), matrix.getHeight(), true, juce::SoftwareImageType());
                juce::Graphics g(image);
                coolsynth::kit::listDrawnParts(&drawn);
                matrix.paintStill(g);
                coolsynth::kit::listDrawnParts(nullptr);
            }
            juce::StringArray seen;
            for (const auto& part : drawn)
                if (part.kind == "text" && (wordsShown.contains(part.text) || part.text == "Exponential" || part.text == "Logarithmic"))
                {
                    seen.addIfNotAlreadyThere(part.text);
                    const float buttonLeft = buttonAfter(part.area.getX());
                    expect(buttonLeft >= 0.0f && part.area.getRight() <= buttonLeft,
                           part.text + " ends at " + juce::String(part.area.getRight(), 1) + ", its column's button at " + juce::String(buttonLeft));
                }
            logMessage("drawn: " + seen.joinIntoString(", "));
            for (const auto& word : wordsShown)
                expect(seen.contains(word), word + " drawn on a row");
            for (const juce::String whole : { "Exponential", "Logarithmic" })
                expect(seen.contains(whole) == wordsShown.contains(whole), whole + ": drawn whole only where it fits");
        }
        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelMatrixCurveWordTests panelMatrixCurveWordTests;

/* The window's heights of 0.10.0 (WP29 "The totals", bundle 5): 869 with the lid open, 941 with the Macros strip, 923
   and 995 when the modulator chips take a second line (more than 11 sources in use), 539 with the lid closed (0.10.1, WP30; before, 599; earlier
   1082 and 614). The board follows each.
   0.25.0 (D604): the four views stacked under the strip and the bar (280): Controls 86, Play 202, the Editor 522 (50 more
   with a second line of tiles), the hint line 13 and 26, the keys 69. */
class PanelHeightsTests final : public juce::UnitTest
{
public:
    PanelHeightsTests() : juce::UnitTest("Panel: the window's heights (0.10.0)", "Interface") {}

    void runTest() override
    {
        beginTest("908 with the Editor, 994 with Controls, 958 and 1044 with a second line of tiles, 599 with Play instead of the Editor (0.32.0; 385 the Editor hidden alone before)");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        synth->getViewState().macrosOpen = false;
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        const auto height = [&](int wanted, const juce::String& what)
        {
            panel->frameNow();
            expectEquals(panel->designHeight(), wanted, what);
            expectEquals(board.getHeight(), wanted, what + ": the board");
        };
        expect(synth->getViewState().lidOpen && ! synth->getViewState().playOpen, "the Editor shown, Play hidden at first");
        height(908, "the Editor shown, Controls hidden");
        // 0.32.0 (D647): Play and the Editor a pair, exactly one on; the Editor hidden with Play hidden (385) went
        expect(clickOn(*panel, "lid").startsWith("Clicked"));
        height(908, "a click on the lit Editor keeps it");
        expect(clickOn(*panel, "view.play").startsWith("Clicked"));
        expect(synth->getViewState().playOpen && ! synth->getViewState().lidOpen, "Play on, the Editor off");
        height(599, "Play shown");
        expect(clickOn(*panel, "view.play").startsWith("Clicked"));
        height(599, "a click on the lit Play keeps it");
        expect(clickOn(*panel, "lid").startsWith("Clicked"));
        expect(clickOn(*panel, "tab.layerA").startsWith("Clicked"));
        height(908, "the Editor shown");
        expect(clickOn(*panel, "macros").startsWith("Clicked"));
        height(994, "Controls shown");
        expect(clickOn(*panel, "macros").startsWith("Clicked"));
        height(908, "hidden again");
        // more than 11 sources in use: routings onto layer A's card knobs until a second line of chips shows
        const auto chipsShown = [&]
        {
            int n = 0;
            for (const auto& s : coolsynth::panel::sources::all())
                n += visibleWithin(board.map().find("source." + s.key), &board) ? 1 : 0;
            return n;
        };
        for (const char* key : { "env2", "env3", "genv", "lfo1", "lfo2", "glfo1", "step", "chaos", "velocity", "key", "random", "wheel", "bend", "glfo2" })
        {
            panel->frameNow();
            if (chipsShown() >= 13)
                break;
            const auto* s = coolsynth::panel::sources::find(key);
            if (s == nullptr)
                continue;
            bool routed = false;
            for (const char* card : { "card.A.G1", "card.A.P1", "card.A.G2" })
                for (int k = 1; k <= 6 && ! routed; ++k)
                    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(juce::String(card) + ".knob." + juce::String(k)));
                        knob != nullptr && knob->parameter() != nullptr)
                        routed = synth->getModRoutings().add(0, s->id, knob->parameter()->getParameterID(), 0.25f) >= 0;
        }
        panel->frameNow();
        logMessage("chips shown: " + juce::String(chipsShown()));
        expect(chipsShown() > 11, "more than 11 chips");
        height(958, "a second line of chips");
        expect(clickOn(*panel, "macros").startsWith("Clicked"));
        height(1044, "and Controls");
        expect(clickOn(*panel, "macros").startsWith("Clicked"));
        expect(clickOn(*panel, "view.play").startsWith("Clicked"));
        height(599, "the Editor hidden again, Play shown: the second line of tiles is the Editor's alone");
        editor.reset();
    }
};

static PanelHeightsTests panelHeightsTests;
