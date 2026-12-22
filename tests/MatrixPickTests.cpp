// The Matrix's grid as the user picked it (WP16 "The pick", D464/D465, docs/design/interface-packages/WP16-matrix-proposals.md):
// a knob in each connected cell, a socket in each empty one, a routing's bypass saved and loaded, the keys, the names.
// Group "Interface". The processors and the editor live on the heap and each test is a function of its own (MSVC
// Debug frames).

#include <cmath>
#include <memory>
#include <optional>
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "interface/SlotClipboard.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/AccessTree.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Part.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define PICK_TEST_APART __declspec(noinline)
#else
 #define PICK_TEST_APART
#endif

namespace
{
    namespace pv = coolsynth::parameters::v3;
    namespace sv3 = coolsynth::synth::v3;
    using RowKind = coolsynth::ui::RoutingRow::Kind;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(plain));
            p->endChangeGesture();
        }
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -999.0f;
    }

    /** Layer A's first matrix row with no source, destination or amount (1 to 24), or 0. */
    int freeRowA(SynthAudioProcessor& synth)
    {
        for (int i = 1; i <= 24; ++i)
            if (plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "src")) == 0.0f && plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "dst")) == 0.0f
                && plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "amount")) == 0.0f)
                return i;
        return 0;
    }

    /** A panel open on the Matrix, on a sound. */
    struct Rig
    {
        explicit Rig(const juce::String& sound)
        {
            synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(juce::jmax(0, presetNamed(sound)));
            editor.reset(synth->createEditorAndMakeActive());
            panel = dynamic_cast<PanelEditor*>(editor.get());
            if (panel == nullptr)
                return;
            if (! synth->getViewState().lidOpen) // 0.25.0 (D604): "lid" toggles the Editor view, shown at first
                (void) panel->clickForMcp("lid");
            (void) panel->clickForMcp("tab.matrix");
            panel->frameNow();
        }

        ~Rig()
        {
            editor.reset();
            synth.reset();
        }

        coolsynth::panel::Matrix& matrix() { return panel->board().matrix(); }
        coolsynth::panel::UiMap& map() { return panel->board().map(); }

        /** Every line a cell of the grid shows, by the cells' names in the map. */
        std::multiset<int> linesInCells()
        {
            std::multiset<int> out;
            for (const auto& e : map().all())
                if (e.name.startsWith("matrix.cell."))
                    if (const int line = matrix().lineOfCell(e.component); line >= 0)
                        out.insert(line);
            return out;
        }

        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };
}

class MatrixPickTests final : public juce::UnitTest
{
public:
    MatrixPickTests() : juce::UnitTest("Matrix (WP16): the knob grid as picked", "Interface") {}

    PICK_TEST_APART void twoRoutingsOfOnePair()
    {
        beginTest("Bug: two routings of one source and one destination are two knobs, the second in a second row of that destination");
        Rig rig("Supersaw");
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        (void) rig.panel->clickForMcp("matrix.grid");
        rig.panel->frameNow();
        // Supersaw's first row, Warmth on A's P2 cutoff, written again in a free row with another amount, as a file or a
        // host can bring it (the panel's own add refuses a doubled row)
        const int free = freeRowA(*rig.synth);
        expect(free > 0, "a free row in layer A");
        for (const char* field : { "src", "dst" })
            setPlain(*rig.synth, pv::matrixParameterId(pv::Part::a, free, field), plainOf(*rig.synth, pv::matrixParameterId(pv::Part::a, 1, field)));
        setPlain(*rig.synth, pv::matrixParameterId(pv::Part::a, free, "amount"), -0.4f);
        rig.panel->frameNow();
        int doubled = 0, routings = 0;
        for (const auto& l : rig.matrix().lines())
            if (! l.fixed)
            {
                ++routings;
                doubled += l.row.layer == 0 && l.row.kind == RowKind::matrix && (l.row.index == 0 || l.row.index == free - 1) ? 1 : 0;
            }
        expectEquals(doubled, 2, "both rows are lines of the Matrix");
        const auto cells = rig.linesInCells();
        int shown = 0;
        for (std::size_t n = 0; n < rig.matrix().lines().size(); ++n)
            if (! rig.matrix().lines()[n].fixed)
            {
                const auto& l = rig.matrix().lines()[n];
                const int count = static_cast<int>(cells.count(static_cast<int>(n)));
                expectEquals(count, 1, "one knob for " + l.source + " -> " + l.row.targetName + " (row " + juce::String(l.row.index + 1) + ")");
                shown += count;
            }
        expectEquals(shown, routings, "every routing has its knob: nothing lost");
    }

    PICK_TEST_APART void gridFirstAndLaidOut()
    {
        beginTest("The grid first, Grid's button before List's; WP42's measures: Grid and List at the box's foot, cells from 258, 70 a column, rows from 64, a row 40, the knob's middle 20 down it");
        Rig rig("Supersaw");
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        using G = coolsynth::panel::Matrix::Grid;
        auto& m = rig.matrix();
        expect(coolsynth::ui::ViewState {}.matrixAsGrid, "a new view shows the grid");
        expect(m.showsGrid(), "the Matrix opens on the grid");
        auto* gridButton = rig.map().find("matrix.grid");
        auto* listButton = rig.map().find("matrix.list");
        expect(gridButton != nullptr && listButton != nullptr && gridButton->getX() < listButton->getX(), "Grid first, at the left");
        // 0.18.0 (WP42): Grid, then List 8 after it, List ending on the content's right line 1244 (0.25.0, D604: 1240)
        expectEquals(listButton != nullptr ? listButton->getRight() : -1, 1240, "List's right edge on the content's right line");
        expectEquals(gridButton != nullptr && listButton != nullptr ? listButton->getX() - gridButton->getRight() : -1, 8, "Grid 8 before List");
        // the columns: the sources in use, the source menu's order (the macros first)
        expect(m.gridColumns().size() > 0 && m.gridColumns()[0] == "Warmth", "Warmth first: " + m.gridColumns().joinIntoString(", "));
        // every cell where the drawing puts it
        const auto& rows = m.gridRows();
        expect(! rows.empty(), "rows");
        if (! rows.empty())
            expectEquals(rows.front().y, G::groupGap + G::headHeight + G::headGap, "the first row 8 + 14 down the rows' window");
        int knobs = 0, sockets = 0;
        for (std::size_t i = 0; i < m.gridCells().size(); ++i)
        {
            const auto& c = m.gridCells()[i];
            const auto box = m.cellBox(static_cast<int>(i));
            const auto& r = rows[static_cast<std::size_t>(c.row)];
            expectEquals(box.getX(), static_cast<float>(258 + 70 * c.column + 13 - m.gridScroll().x), "a cell's knob box 13 into its 70 column");
            expectEquals(box.getCentreY(), static_cast<float>(64 + r.y + 20 - m.gridScroll().y), "its middle 20 down its row");
            if (c.part != nullptr && c.part->isVisible())
            {
                const auto at = m.getLocalArea(c.part, c.part->getLocalBounds()).toFloat();
                expectEquals(at.getX(), box.getX(), "the part on its box");
                expectEquals(at.getY(), box.getY());
                expectEquals(at.getWidth(), 44.0f, "44 across");
            }
            knobs += c.kind == coolsynth::panel::Matrix::GridCell::Kind::knob ? 1 : 0;
            sockets += c.kind == coolsynth::panel::Matrix::GridCell::Kind::socket ? 1 : 0;
        }
        int routings = 0;
        for (const auto& l : m.lines())
            routings += l.fixed ? 0 : 1;
        expectEquals(knobs, routings, "a knob a routing");
        expect(sockets > 0, "and sockets in the empty cells");
        // the number 36 down the knob's box, in the knob's own box (its repaint covers it)
        if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(rig.map().find("matrix.cell.Warmth.A.P2.Ladder.Cutoff")))
        {
            expectEquals(knob->numberArea().getY(), 36.0f, "the number 36 down");
            expect(knob->getLocalBounds().toFloat().contains(knob->numberArea()), "inside the knob's own bounds");
            expectEquals(knob->valueText(), juce::String("-35 %"), "the setting's own text");
            expect(knob->bandFrom == 0.5f, "the band from the top");
        }
        else
            expect(false, "Warmth's knob");
        // 14 columns in view (990 / 70, WP42: 254 to the content's right 1244; 0.25.0, D604: 258 to 1240, 982 / 70)
        expectEquals((1240 - G::cellsX) / G::columnWidth, 14, "14 columns in view");
    }

    PICK_TEST_APART void socketsAdd()
    {
        beginTest("A socket: a button \"Add …\"; a double-click makes the routing at +25 % in one undo step, selected with its box; a full layer fades its sockets and says why");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        auto& m = rig.matrix();
        auto* socket = rig.map().find("matrix.cell.Thickness.A.P2.Ladder.Cutoff");
        expect(socket != nullptr && m.lineOfCell(socket) < 0, "Thickness's socket on P2's cutoff");
        if (socket == nullptr)
            return;
        const auto e = coolsynth::panel::AccessTree::elementOf(*socket);
        // 0.11.0 (WP34 bundle 3): the target by its name, "A · Ladder · Cutoff"
        expect(e.role == juce::AccessibilityRole::button && e.name == juce::String(juce::CharPointer_UTF8("Add Thickness \xe2\x86\x92 A \xc2\xb7 Ladder \xc2\xb7 Cutoff")),
               coolsynth::panel::AccessTree::line(e));
        expect(socket->getHelpText().contains("double-click: add at +25 %"), socket->getHelpText());
        const int before = m.groupCount(0);
        socket->mouseDoubleClick(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), { 22.0f, 22.0f }, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0,
                                                  socket, socket, juce::Time::getCurrentTime(), { 22.0f, 22.0f }, juce::Time::getCurrentTime(), 2, false));
        rig.panel->frameNow();
        expectEquals(m.groupCount(0), before + 1, "one routing more");
        int made = -1;
        for (std::size_t n = 0; n < m.lines().size(); ++n)
            if (m.lines()[n].source == "Thickness" && m.lines()[n].row.targetId == "pA.p2.p1")
                made = static_cast<int>(n);
        expect(made >= 0 && std::abs(m.lines()[static_cast<std::size_t>(made)].row.amount - 0.25f) < 1.0e-4f, "at +25 %");
        expectEquals(m.selection(), made, "the new knob selected");
        expect(m.boxOpen(), "its box open");
        expect(dynamic_cast<coolsynth::controls::Knob*>(rig.map().find("matrix.cell.Thickness.A.P2.Ladder.Cutoff")) != nullptr, "a knob where the socket was");
        expect(rig.synth->undo(), "one undo step");
        rig.panel->frameNow();
        expectEquals(m.groupCount(0), before, "undone at once");

        // layer A full: its sockets fade (35 %) and take nothing
        auto& routings = rig.synth->getModRoutings();
        for (int n = 0; routings.freeRows(0, RowKind::matrix) > 0 && n < 200; ++n)
            (void) routings.add(0, 1 + n % 29, "pA.g1.p" + juce::String(1 + n / 29), 0.1f);
        rig.panel->frameNow();
        int faded = 0, layerA = 0;
        for (const auto& c : m.gridCells())
            if (c.kind == coolsynth::panel::Matrix::GridCell::Kind::socket && m.lines()[static_cast<std::size_t>(m.gridRows()[static_cast<std::size_t>(c.row)].line)].group == 0)
            {
                ++layerA;
                faded += c.full ? 1 : 0;
            }
        expect(layerA > 0 && faded == layerA, "every socket of layer A faded: " + juce::String(faded) + " of " + juce::String(layerA));
        const auto rowsNow = routings.rows().size();
        for (const auto& c : m.gridCells())
            if (c.full)
            {
                juce::String why;
                expect(! m.makeAt(c.column, c.row, why), "nothing made");
                expectEquals(why, juce::String("Layer A: all 24 mod slots in use."));
                break;
            }
        expectEquals(routings.rows().size(), rowsNow, "nothing added");
    }

    PICK_TEST_APART void bypassMovesNothing()
    {
        beginTest("Bypass: kept, its amount kept, the engine gets 0; one undo step; a matrix row and an effect route; the knob at 40 %");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        auto& m = rig.matrix();
        const auto bypassId = pv::matrixParameterId(pv::Part::a, 1, "bypass");
        expect(rig.synth->getValueTreeState().getParameter(bypassId) != nullptr, "a host parameter " + bypassId);
        const auto amountsInEngine = [&rig]
        {
            const auto pointers = pv::bindPartPointers(rig.synth->getValueTreeState(), pv::Part::a);
            sv3::PartSettings settings;
            pv::readPartSettings(pointers, settings);
            return settings;
        };
        const auto before = amountsInEngine();
        int warmth = -1;
        for (std::size_t n = 0; n < m.lines().size(); ++n)
            if (m.lines()[n].row.kind == RowKind::matrix && m.lines()[n].row.layer == 0 && m.lines()[n].row.index == 0)
                warmth = static_cast<int>(n);
        expect(warmth >= 0, "Warmth's row");
        if (warmth < 0)
            return;
        m.setBypass(warmth, true);
        rig.panel->frameNow();
        expect(m.lines()[static_cast<std::size_t>(warmth)].row.bypassed, "bypassed");
        expectWithinAbsoluteError(plainOf(*rig.synth, pv::matrixParameterId(pv::Part::a, 1, "amount")), -0.35f, 1.0e-4f, "its amount kept");
        const auto bypassed = amountsInEngine();
        expectEquals(bypassed.voice.matrix.count, before.voice.matrix.count - 1, "the engine has one modulation less");
        if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(rig.map().find("matrix.cell.Warmth.A.P2.Ladder.Cutoff")))
        {
            expectWithinAbsoluteError(knob->getAlpha(), 0.4f, 1.0e-3f, "the knob at 40 %");
            expect(knob->hint().contains("bypassed"), knob->hint());
        }
        expect(m.says().contains("bypassed"), "read_screen says it");
        expect(rig.synth->undo(), "one undo step");
        rig.panel->frameNow();
        expect(! m.lines()[static_cast<std::size_t>(warmth)].row.bypassed, "undone");
        expectEquals(amountsInEngine().voice.matrix.count, before.voice.matrix.count, "the engine has it again");

        // an effect route the same way
        int route = -1;
        for (std::size_t n = 0; n < m.lines().size() && route < 0; ++n)
            if (m.lines()[n].row.kind == RowKind::effectRoute && m.lines()[n].row.layer == 0 && std::abs(m.lines()[n].row.amount) > 0.0f)
                route = static_cast<int>(n);
        if (route >= 0)
        {
            const int index = m.lines()[static_cast<std::size_t>(route)].row.index;
            const float amount = before.effectRoutes[static_cast<std::size_t>(index)].amount;
            expect(std::abs(amount) > 0.0f, "the route moves its effect");
            m.setBypass(route, true);
            rig.panel->frameNow();
            expectEquals(amountsInEngine().effectRoutes[static_cast<std::size_t>(index)].amount, 0.0f, "bypassed: nothing to the engine");
            expect(plainOf(*rig.synth, pv::effectRouteParameterId(pv::Part::a, index + 1, "bypass")) >= 0.5f, "its host parameter on");
            expect(rig.synth->undo());
            rig.panel->frameNow();
            expectWithinAbsoluteError(amountsInEngine().effectRoutes[static_cast<std::size_t>(index)].amount, amount, 1.0e-6f, "back");
        }
        else
            logMessage("Supersaw has no effect route of layer A with an amount: the route's part not run");

        // the knob's menu and the box: Bypass in both
        if (auto* knob = rig.map().find("matrix.cell.Warmth.A.P2.Ladder.Cutoff"))
        {
            m.showCellMenu(warmth, *knob);
            expect(rig.panel->board().menu().showing(), "the knob's menu");
            const auto said = rig.panel->clickForMcp("matrix.menu.Bypass");
            rig.panel->frameNow();
            expect(said.startsWith("Clicked") && m.lines()[static_cast<std::size_t>(warmth)].row.bypassed, "Bypass from the menu: " + said);
            expect(rig.synth->undo());
            rig.panel->frameNow();
        }
        m.select(warmth);
        expect(m.boxOpen(), "the box open");
        expect(rig.panel->clickForMcp("matrix.box.bypass").startsWith("Clicked"));
        rig.panel->frameNow();
        expect(m.lines()[static_cast<std::size_t>(warmth)].row.bypassed, "Bypass from the box");
        expect(rig.synth->undo());
    }

    PICK_TEST_APART void bypassSavedAndCopied()
    {
        beginTest("Bypass saved with the state and loaded again; Copy with modulation carries it");
        coolsynth::ui::clip::keepInProgramForTesting();
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& routings = synth->getModRoutings();
        // a routing of a playing source on A's P2, bypassed
        int made = -1;
        for (const auto source : { sv3::ModSource::wheel, sv3::ModSource::aftertouch, sv3::ModSource::key })
            if (made < 0)
                made = routings.add(0, static_cast<int>(source), "pA.p2.p2", 0.3f);
        expect(made >= 0, "a routing on A's P2");
        coolsynth::ui::RoutingRow row {};
        for (const auto& r : routings.rows())
            if (r.kind == RowKind::matrix && r.layer == 0 && r.index == made)
                row = r;
        routings.setBypass(row, true);
        juce::MemoryBlock state;
        synth->getStateInformation(state);
        auto again = std::make_unique<SynthAudioProcessor>();
        again->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        bool kept = false;
        for (const auto& r : again->getModRoutings().rows())
            kept = kept || (r.kind == RowKind::matrix && r.layer == 0 && r.index == made && r.bypassed);
        expect(kept, "saved and loaded bypassed");
        int othersBypassed = 0;
        for (const auto& r : again->getModRoutings().rows())
            othersBypassed += r.bypassed && ! (r.kind == RowKind::matrix && r.layer == 0 && r.index == made) ? 1 : 0;
        expectEquals(othersBypassed, 0, "and no other");

        namespace clip = coolsynth::ui::clip;
        const auto a = clip::Spot::ofCard("P2", 0), b = clip::Spot::ofCard("P2", 1);
        expect(a.has_value() && b.has_value());
        if (! a.has_value() || ! b.has_value())
            return;
        const auto text = clip::copy(*synth, *a, true);
        expect(text.contains("bypass=\"1\""), "the copy says it");
        juce::String said;
        expect(clip::paste(*synth, text, *b, said), said);
        const auto target = row.targetId.replace("pA.", "pB.");
        bool pasted = false;
        for (const auto& r : routings.rows())
            if (r.layer == 1 && r.targetId == target && r.source == row.source)
                pasted = r.bypassed;
        expect(pasted, "pasted into B's P2 bypassed: " + said);
    }

    PICK_TEST_APART void oldFilesNotBypassed()
    {
        beginTest("0.9.0's files load with every routing on, the engine's amounts as their settings (sound as before); the formats' versions");
        expectEquals(coolsynth::presets::patchFormatVersion, 32, "a saved sound's format: 32 (0.34.0: one volume per layer; 0.33.0: the arp's step lanes), with a routing's bypass, a Sample by name, EG Target and Wheel (D582), Accent and Slide (D588), EG int's pitch curve (D596)");
        const auto folder = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0");
        const auto check = [this](SynthAudioProcessor& synth, const juce::String& what)
        {
            int routings = 0;
            for (const auto& r : synth.getModRoutings().rows())
            {
                ++routings;
                expect(! r.bypassed, what + ": " + r.targetName + " not bypassed");
            }
            expect(routings > 0, what + ": routings");
            for (const auto part : { pv::Part::a, pv::Part::b })
            {
                const auto pointers = pv::bindPartPointers(synth.getValueTreeState(), part);
                sv3::PartSettings settings;
                pv::readPartSettings(pointers, settings);
                int nonZero = 0;
                for (int i = 1; i <= 24; ++i)
                {
                    nonZero += plainOf(synth, pv::matrixParameterId(part, i, "amount")) != 0.0f ? 1 : 0;
                    expectEquals(plainOf(synth, pv::matrixParameterId(part, i, "bypass")), 0.0f, what + ": row " + juce::String(i) + " on");
                }
                expectEquals(settings.voice.matrix.count, nonZero, what + ": the engine has every row with an amount");
                for (std::size_t i = 0; i < settings.effectRoutes.size(); ++i)
                    expectWithinAbsoluteError(settings.effectRoutes[i].amount, plainOf(synth, pv::effectRouteParameterId(part, static_cast<int>(i) + 1, "amount")), 1.0e-6f,
                                              what + ": effect route " + juce::String(static_cast<int>(i) + 1) + " as its setting");
            }
        };
        for (const char* file : { "kalimba-conservatory.xml", "kalimba-greenhouse.xml", "reese-glass-bell-edited.xml" })
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            const auto xml = juce::parseXML(folder.getChildFile(file));
            expect(xml != nullptr, file);
            if (xml == nullptr)
                continue;
            juce::MemoryBlock block;
            juce::AudioProcessor::copyXmlToBinary(*xml, block);
            synth->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
            check(*synth, file);
        }
        auto synth = std::make_unique<SynthAudioProcessor>();
        expect(synth->loadMySound(folder.getChildFile("piano-with-a-file.cspatch")), "the saved sound loads");
        check(*synth, "piano-with-a-file.cspatch");
    }

    PICK_TEST_APART void keysAndNames()
    {
        beginTest("The keys (APG grid): arrows cell to cell, sockets too; Enter takes a knob, Up and Down turn it, Shift finer, Escape lets go; the names");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        auto& m = rig.matrix();
        // one Tab stop: the cursor's cell
        int stops = 0;
        for (const auto& c : m.gridCells())
            stops += c.part != nullptr && c.part->getWantsKeyboardFocus() ? 1 : 0;
        expectEquals(stops, 1, "one cell a Tab stop");
        auto* knob = dynamic_cast<coolsynth::controls::Knob*>(rig.map().find("matrix.cell.Warmth.A.P2.Ladder.Cutoff"));
        expect(knob != nullptr, "Warmth's knob");
        if (knob == nullptr)
            return;
        const auto e = coolsynth::panel::AccessTree::elementOf(*knob);
        // 0.11.0 (WP34 bundle 3): the target by its name
        expect(e.role == juce::AccessibilityRole::slider && e.name == juce::String(juce::CharPointer_UTF8("Warmth \xe2\x86\x92 A \xc2\xb7 Ladder \xc2\xb7 Cutoff")) && e.value == "-35 %",
               coolsynth::panel::AccessTree::line(e));
        const int start = [&m, knob]
        {
            for (std::size_t i = 0; i < m.gridCells().size(); ++i)
                if (m.gridCells()[i].part == knob)
                    return static_cast<int>(i);
            return -1;
        }();
        expectEquals(m.gridCursor(), start, "the keys start on the first knob");
        // Right: the next cell of its row, a socket here (Thickness's)
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::rightKey)), "Right taken");
        const int right = m.gridCursor();
        expect(right != start && m.gridCells()[static_cast<std::size_t>(right)].row == m.gridCells()[static_cast<std::size_t>(start)].row
                   && m.gridCells()[static_cast<std::size_t>(right)].column == m.gridCells()[static_cast<std::size_t>(start)].column + 1,
               "Right: the next column");
        expect(m.gridCells()[static_cast<std::size_t>(right)].kind == coolsynth::panel::Matrix::GridCell::Kind::socket, "a socket");
        expectEquals(m.selection(), -1, "on a socket nothing is selected");
        auto* there = m.gridCells()[static_cast<std::size_t>(right)].part;
        expect(there != nullptr && there->getWantsKeyboardFocus(), "the Tab stop moved with it");
        expect(there != nullptr && there->keyPressed(juce::KeyPress(juce::KeyPress::leftKey)), "Left taken");
        expectEquals(m.gridCursor(), start, "Left: back");
        expectEquals(m.lines()[static_cast<std::size_t>(m.selection() < 0 ? 0 : m.selection())].source, juce::String("Warmth"), "on a knob its routing selected");
        // Enter takes it; Up turns it up, Shift+Up less; Escape lets go
        auto* amount = rig.synth->getValueTreeState().getParameter("pA.mod1.amount");
        const float was = amount->convertFrom0to1(amount->getValue());
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter taken");
        expect(m.knobTaken(), "the knob taken");
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::upKey)), "Up taken");
        const float up = amount->convertFrom0to1(amount->getValue()) - was;
        expect(up > 0.0f, "Up turns it up: " + juce::String(up));
        expectEquals(m.gridCursor(), start, "and the cursor stays");
        const float before = amount->convertFrom0to1(amount->getValue());
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0)));
        const float fine = amount->convertFrom0to1(amount->getValue()) - before;
        expect(fine > 0.0f && fine < up, "Shift+Up finer: " + juce::String(fine));
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::downKey)));
        expect(amount->convertFrom0to1(amount->getValue()) < before + fine, "Down turns it down");
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape taken");
        expect(! m.knobTaken(), "let go");
        const float after = amount->convertFrom0to1(amount->getValue());
        (void) knob->keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        expectWithinAbsoluteError(amount->convertFrom0to1(amount->getValue()), after, 1.0e-6f, "let go: Down moves the cursor, not the amount");
        while (rig.synth->undo())
            ;
        // the names: every knob and socket named matrix.cell.<source>.<destination>, read by read_screen
        int named = 0;
        for (const auto& entry : rig.map().all())
            if (entry.name.startsWith("matrix.cell."))
            {
                ++named;
                expect(! entry.name.containsChar(' '), "no spaces: " + entry.name);
            }
        expectEquals(named, static_cast<int>(m.gridCells().size()), "a name for every cell");
    }
    PICK_TEST_APART void bypassedBandPale()
    {
        beginTest("A card's knob draws a routing bypassed in the Matrix pale, as the Matrix draws it, and says so (TODO 62)");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        auto& m = rig.matrix();
        int warmth = -1;
        for (std::size_t n = 0; n < m.lines().size(); ++n)
            if (m.lines()[n].row.kind == RowKind::matrix && m.lines()[n].row.layer == 0 && m.lines()[n].row.index == 0)
                warmth = static_cast<int>(n);
        expect(warmth >= 0, "Warmth's row");
        if (warmth < 0)
            return;
        (void) rig.panel->clickForMcp("tab.layerA");
        rig.panel->frameNow();
        // layer A's card knobs with a ring at 40 %
        const auto paleKnobs = [&rig]
        {
            std::vector<coolsynth::controls::Knob*> found;
            int ringed = 0;
            for (const auto& e : rig.map().all())
                if (e.name.startsWith("card.A."))
                    if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(e.component); k != nullptr && ! k->rings.empty())
                    {
                        ++ringed;
                        for (const auto& ring : k->rings)
                            if (std::abs(ring.colour.getFloatAlpha() - 0.4f) < 1.0e-3f)
                            {
                                found.push_back(k);
                                break;
                            }
                    }
            return std::make_pair(found, ringed);
        };
        const auto before = paleKnobs();
        expect(before.second > 0 && before.first.empty(), "ringed knobs, none pale before: " + juce::String(before.second));
        m.setBypass(warmth, true);
        rig.panel->frameNow();
        rig.panel->frameNow();
        const auto after = paleKnobs();
        expect(! after.first.empty(), "Warmth's band at 40 % once bypassed");
        for (auto* k : after.first)
            expect(k->getDescription().contains("bypassed"), "its description: " + k->getDescription());
        expect(rig.synth->undo());
    }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        twoRoutingsOfOnePair();
        gridFirstAndLaidOut();
        socketsAdd();
        bypassMovesNothing();
        bypassSavedAndCopied();
        oldFilesNotBypassed();
        keysAndNames();
        bypassedBandPale();
    }
};

static MatrixPickTests matrixPickTests;

// 0.9.6: a long name in the grid on two lines (WP21 part 2, option A as picked), the grid's group number in Silver, the
// list bar's clicks as a knob's, the drag up from a socket.
class MatrixNamesTests final : public juce::UnitTest
{
public:
    MatrixNamesTests() : juce::UnitTest("Matrix (0.9.6): long names on two lines, the list bar's clicks, a drag up from a socket", "Interface") {}

    PICK_TEST_APART void twoLines()
    {
        beginTest("A grid row: the setting whole on the knob's middle line, a slot's name in its tag (0.11.0), an envelope's or LFO's type 12 over it, quieter, 4.5 to 1; every type's names end before x 207");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        using G = coolsynth::panel::Matrix::Grid;
        auto& m = rig.matrix();
        // routings on A's G3, one a value: each type G3 takes gets one on every setting of it, so every name a type can
        // put in the grid is a row
        auto& routings = rig.synth->getModRoutings();
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(rig.synth->getValueTreeState().getParameter("pA.g3.type"));
        expect(type != nullptr);
        if (type == nullptr)
            return;
        float widest = 0.0f;
        juce::String widestName;
        int checked = 0, wrong = 0;
        for (int look = 0; look < 2; ++look)
        {
            rig.panel->board().setSkin(look, true);
            const auto& p = rig.panel->board().skin().colours;
            const auto quiet = look == 0 ? p.paleLine : p.dim;
            for (const auto stripe : { false, true })
            {
                const auto ground = stripe ? p.panel.overlaidWith(p.stripe) : p.panel;
                const float ratio = coolsynth::kit::contrastRatio(quiet, ground);
                expect(ratio >= 4.5f, juce::String(look == 0 ? "Graphite" : "Silver") + (stripe ? ", striped row" : ", plain row") + ": the type line "
                                          + juce::String(ratio, 2) + " to 1");
                logMessage(juce::String("the type line in ") + (look == 0 ? "Graphite" : "Silver") + (stripe ? " on a striped row " : " on a plain row ")
                           + juce::String(ratio, 2) + " to 1");
            }
            for (int t = 1; t < type->choices.size(); ++t)
            {
                setPlain(*rig.synth, "pA.g3.type", static_cast<float>(t));
                for (int k = 1; k <= pv::genericParameterCount; ++k)
                    (void) routings.add(0, 1, "pA.g3.p" + juce::String(k), 0.1f); // refused where the type has no such setting
                rig.panel->frameNow();
                const auto& rows = m.gridRows();
                for (std::size_t r = 0; r < rows.size(); ++r)
                {
                    const auto& l = m.lines()[static_cast<std::size_t>(rows[r].line)];
                    const auto drawn = m.gridName(static_cast<int>(r));
                    if (drawn.tag.isEmpty())
                        continue;
                    ++checked;
                    const float middle = static_cast<float>(G::top + rows[r].y + G::knobMiddle - m.gridScroll().y);
                    bool ok = std::abs(drawn.settingMiddle - middle) < 1.0e-3f && drawn.setting == l.row.targetSetting
                              && drawn.settingColour == p.ink && std::abs(drawn.settingX - (drawn.tagBox.getRight() + 8.0f)) < 1.0e-3f
                              && drawn.settingRight <= static_cast<float>(G::cellsX - 6);
                    // 0.11.0 (WP34 bundle 3): a slot's tag its name ("VA 2", "Grain FX"), no type line over the setting
                    const bool slot = drawn.code.length() == 2 && juce::String("GPIF").containsChar(drawn.code[0]);
                    if (slot)
                        ok = ok && drawn.type.isEmpty()
                             && drawn.tag == coolsynth::ui::names::nameOf(rig.synth->getValueTreeState(), coolsynth::ui::names::prefixOf(l.row.layer, drawn.code));
                    else if (l.row.targetType.isEmpty())
                        ok = ok && drawn.type.isEmpty(); // AMP · Pitch: one line
                    else
                        ok = ok && drawn.type == l.row.targetType && std::abs(drawn.settingMiddle - drawn.typeMiddle - 12.0f) < 1.0e-3f
                             && drawn.typeColour == quiet && drawn.typeRight <= static_cast<float>(G::cellsX - 6);
                    if (! ok && ++wrong <= 8)
                        expect(false, l.row.targetName + ": setting " + drawn.setting + " at " + juce::String(drawn.settingX) + ".." + juce::String(drawn.settingRight)
                                          + " middle " + juce::String(drawn.settingMiddle) + " (" + juce::String(middle) + "), type " + drawn.type + " to "
                                          + juce::String(drawn.typeRight) + " middle " + juce::String(drawn.typeMiddle));
                    for (const auto right : { drawn.settingRight, drawn.typeRight })
                        if (right > widest)
                        {
                            widest = right;
                            widestName = l.row.targetName;
                        }
                }
            }
        }
        expect(checked > 100, "rows checked: " + juce::String(checked));
        expectEquals(wrong, 0, "rows not as drawn");
        logMessage("the widest name line ends at x " + juce::String(widest, 1) + " (" + widestName + "), " + juce::String(G::cellsX - widest, 1) + " before the cells");
        // read_screen says the two lines
        rig.panel->board().setSkin(0, true);
        setPlain(*rig.synth, "pA.g3.type", 1.0f);
        rig.panel->frameNow();
        // 0.11.0 (WP34 bundle 3): one line, the tag the slot's name beside the setting
        expect(m.says().contains("; drawn as the tag \"" + coolsynth::ui::names::nameOf(rig.synth->getValueTreeState(), "pA.g3") + "\" beside \""),
               m.says().fromFirstOccurrenceOf("the grid:", true, false).substring(0, 600));
        expectEquals(G::cellsX, 258, "the cells at x 258, 196 after the content's left 62 (WP42; 0.25.0, D604)");
        expectEquals((1240 - G::cellsX) / G::columnWidth, 14, "14 columns in view (to the content's right, 1240 since 0.25.0)");
    }

    PICK_TEST_APART void silverGroupNumber()
    {
        beginTest("The grid's group number: the sources' colour in Fresh, the amber in Ice");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        rig.panel->board().setSkin(1, true);
        const auto& p = rig.panel->board().skin().colours;
        expect(p.cellNumber == p.amber, "Ice's grid number: the amber, #8a4400 (WP29)");
        const float ratio = coolsynth::kit::contrastRatio(p.cellNumber, p.panel);
        expect(ratio >= 4.5f, "on Ice's face: " + juce::String(ratio, 2));
        logMessage("Ice's group number " + juce::String(ratio, 2) + " to 1");
        expect(rig.matrix().gridGroupNumberColour() == p.cellNumber, "the group number in it");
        rig.panel->board().setSkin(0, true);
        expect(rig.matrix().gridGroupNumberColour() == rig.panel->board().skin().colours.source, "Fresh's: the sources' colour");
    }

    static juce::MouseEvent mouseOn(juce::Component& c, float y, juce::ModifierKeys mods, bool dragged)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), { 22.0f, y }, mods, 1.0f, 0, 0, 0, 0, &c, &c, now, { 22.0f, 22.0f }, now, 1, dragged);
    }

    /** Down at the socket's middle, then each y in turn, then up at the last. */
    static void dragOn(juce::Component& c, std::initializer_list<float> ys)
    {
        const juce::ModifierKeys left(juce::ModifierKeys::leftButtonModifier);
        c.mouseDown(mouseOn(c, 22.0f, left, false));
        float last = 22.0f;
        for (const float y : ys)
        {
            c.mouseDrag(mouseOn(c, y, left, true));
            last = y;
        }
        c.mouseUp(mouseOn(c, last, {}, true));
    }

    PICK_TEST_APART void dragFromSocket()
    {
        beginTest("A drag up from a socket makes the routing and turns it as a knob (180 px the whole way), one undo step; down goes below 0; under 3 px nothing");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        auto& m = rig.matrix();
        const juce::String cell = "matrix.cell.Thickness.A.P2.Ladder.Cutoff";
        auto amountOn = [&]() -> std::optional<float>
        {
            for (const auto& l : m.lines())
                if (l.source == "Thickness" && l.row.targetId == "pA.p2.p1")
                    return l.row.amount;
            return std::nullopt;
        };
        auto* socket = rig.map().find(cell);
        expect(socket != nullptr && m.lineOfCell(socket) < 0, "Thickness's socket on P2's cutoff");
        if (socket == nullptr)
            return;
        expect(socket->getHelpText().contains("drag: add and turn"), socket->getHelpText());
        const int before = m.groupCount(0);
        dragOn(*socket, { 20.0f });  // 2 px: a click's wobble
        rig.panel->frameNow();
        expectEquals(m.groupCount(0), before, "under 3 px nothing is made");
        dragOn(*socket, { 18.0f, -23.0f }); // 45 px up
        rig.panel->frameNow();
        expectEquals(m.groupCount(0), before + 1, "one routing more");
        expect(amountOn().has_value() && std::abs(*amountOn() - 0.5f) < 1.0e-3f, "45 px up: +50 %");
        expect(dynamic_cast<coolsynth::controls::Knob*>(rig.map().find(cell)) != nullptr, "a knob where the socket was");
        expect(rig.synth->undo(), "undo");
        rig.panel->frameNow();
        expectEquals(m.groupCount(0), before, "the make and the turn undone in one step");
        socket = rig.map().find(cell);
        expect(socket != nullptr && m.lineOfCell(socket) < 0, "the socket back");
        if (socket == nullptr)
            return;
        dragOn(*socket, { 26.0f, 40.0f }); // 18 px down
        rig.panel->frameNow();
        expect(amountOn().has_value() && std::abs(*amountOn() + 0.2f) < 1.0e-3f, "18 px down: -20 %");
        expect(rig.synth->undo());
        rig.panel->frameNow();

        // a full layer: nothing made, and why
        auto& routings = rig.synth->getModRoutings();
        for (int n = 0; routings.freeRows(0, RowKind::matrix) > 0 && n < 200; ++n)
            (void) routings.add(0, 1 + n % 29, "pA.g1.p" + juce::String(1 + n / 29), 0.1f);
        rig.panel->frameNow();
        socket = rig.map().find(cell);
        if (socket == nullptr)
            return;
        const auto rowsNow = routings.rows().size();
        dragOn(*socket, { 18.0f, 0.0f });
        rig.panel->frameNow();
        expectEquals(routings.rows().size(), rowsNow, "nothing added");
        expectEquals(rig.panel->board().hintLine().noticeNow(), juce::String("Layer A: all 24 mod slots in use."));
    }

    PICK_TEST_APART void idleSlotEmpty()
    {
        beginTest("D404's words: a modulation whose target's slot is Off ends its hint line with \"idle: slot empty\"; read_screen says it");
        Rig rig("Supersaw");
        if (rig.panel == nullptr)
            return;
        auto& m = rig.matrix();
        auto& routings = rig.synth->getModRoutings();
        setPlain(*rig.synth, "pA.g3.type", 1.0f);
        expect(routings.add(0, 1, "pA.g3.p1", 0.3f) >= 0, "a routing on A G3's first setting");
        setPlain(*rig.synth, "pA.g3.type", 0.0f); // the slot Off
        (void) rig.panel->clickForMcp("matrix.list");
        rig.panel->frameNow();
        int found = 0;
        for (int n = 1; n <= 40; ++n)
            if (auto* row = rig.map().find("matrix.row." + juce::String(n)); row != nullptr && row->getTitle().contains("Source 3")) // the empty G3 by its name (0.11.0, WP34 bundle 3)
            {
                ++found;
                expect(row->getHelpText().endsWith(juce::String(juce::CharPointer_UTF8("\xc2\xb7 idle: slot empty"))), row->getHelpText());
                const auto said = rig.map().describe().fromFirstOccurrenceOf("matrix.row." + juce::String(n) + ": ", false, false).upToFirstOccurrenceOf("\n", false, false);
                expect(said.contains("idle: slot empty"), "read_screen: " + said);
            }
        expectEquals(found, 1, "the G3 row in the list");
        for (const auto& l : m.lines())
            if (l.row.targetId == "pA.p2.p1")
                expect(! l.row.slotEmpty, "a routing on a slot that plays: no idle words");
    }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        twoLines();
        silverGroupNumber();
        dragFromSocket();
        idleSlotEmpty();
    }
};

static MatrixNamesTests matrixNamesTests;
