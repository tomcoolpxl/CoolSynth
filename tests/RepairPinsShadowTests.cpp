// The 0.11.0 repair build (D524) and after: an empty Matrix socket's click, the removal notices and their Undo button,
// the macros' handles, click to arm (WP35) and a macro's menu's Clear. Read through the map and the MCP's calls. Groups
// "Repair (0.11.0): ...", "WP35: ..." and "After 0.11.0: ...". The processors and editors live on the heap, each check
// in a member function of its own (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/AccessTree.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/BarDraw.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Skin.h"

namespace
{
namespace repairPins
{
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The editor on Supersaw as it ships, the Editor view shown on layer A's tab (0.25.0, D604: "lid" is view.editor's
        alias), Controls (the pinned row) hidden; no panel: null. */
    std::unique_ptr<Opened> openSupersaw()
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        o->synth->getViewState().macrosOpen = false;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            if (! o->synth->getViewState().lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
        }
        return o;
    }

    /** read_screen's line that starts with `start`, empty with none. */
    juce::String screenLine(const juce::String& text, const juce::String& start)
    {
        if (! text.contains(start))
            return {};
        return text.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false);
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }
}
}

// ---- 7. A socket's click says how; a removal notice names Undo ----------------------------------------------------------
// (the owner's finds after 0.11.0)

class RepairMacroClickTests final : public juce::UnitTest
{
public:
    RepairMacroClickTests()
        : juce::UnitTest("Repair (0.11.0): a macro's click outlines what it moves; a socket's click says how to add; removals name Undo", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        socketClick();
        removalNotices();
    }

private:
    using Board = coolsynth::panel::Board;
    const juce::String dot { juce::CharPointer_UTF8(" \xc2\xb7 ") };

    /** The last words the announcer said (SAID). */
    static juce::String lastSaid(Board& board)
    {
        const auto& lines = board.announcer().lines();
        return lines.empty() ? juce::String() : lines.back().text;
    }

    void socketClick()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& matrix = board.matrix();
        (void) panel.clickForMcp("tab.matrix");
        (void) panel.clickForMcp("matrix.grid");
        panel.frameNow();

        beginTest("An empty socket clicked adds nothing and says how; the choice \"double-click\" adds at +25 %");
        juce::String cell;
        for (const auto& entry : board.map().all())
            if (entry.name.startsWith("matrix.cell.") && cell.isEmpty())
                if (const int at = matrix.socketCellOf(board.map().find(entry.name)); at >= 0 && matrix.socketClickWords(at) == coolsynth::panel::Matrix::socketHowWords())
                    cell = entry.name;
        expect(cell.isNotEmpty(), "an empty socket in the grid");
        if (cell.isEmpty())
            return;
        const auto how = "Drag up or down to add a modulation" + dot + "double-click: add at +25 %";
        expectEquals(coolsynth::panel::Matrix::socketHowWords(), how);
        // the hint line's notices on a clock of the test's own: the checks below read at a known moment, whatever the
        // machine's speed (0.23.0's sound runs: the 5 s words gone on a slow runner before the check)
        auto& hint = board.hintLine();
        juce::uint32 fake = 2000000;
        hint.clock = [&fake] { return fake; };
        const int before = matrix.groupCount(0) + matrix.groupCount(1) + matrix.groupCount(2) + matrix.groupCount(3) + matrix.groupCount(4);
        const auto answer = panel.clickForMcp(cell);
        logMessage(cell + ": " + answer.upToFirstOccurrenceOf("\n", false, false));
        expect(answer.startsWith("Clicked " + cell + " (nothing added: " + how + ")"), answer);
        panel.frameNow();
        expectEquals(matrix.groupCount(0) + matrix.groupCount(1) + matrix.groupCount(2) + matrix.groupCount(3) + matrix.groupCount(4), before, "nothing added");
        expectEquals(board.hintLine().says(), how, "the hint line says how");
        expectEquals(lastSaid(board), how, "SAID");
        expect(panel.describeForMcp(true).contains("  " + cell + ": socket, empty: "), "the socket's map line");

        // a frame held up after the click (6 s of heavy work before the next frame): the words still stand their whole
        // 5 s from the first frame that shows them, then the line rests
        expect(matrix.saySocketClick(matrix.socketCellOf(board.map().find(cell))), "the socket's words again");
        fake += 6000;
        panel.frameNow();
        expectEquals(hint.says(), how, "after a frame held up 6 s: the words still there");
        fake += 4900;
        panel.frameNow();
        expectEquals(hint.says(), how, "4.9 s after the first frame that showed them: still there");
        fake += 200;
        panel.frameNow();
        expect(hint.says() != how, "5.1 s after: gone, " + hint.says());
        hint.clock = nullptr;

        expect(panel.clickForMcp(cell, std::nullopt, "double-click").startsWith("Clicked " + cell + " (double-click: a routing added"), "double-clicked");
        panel.frameNow();
        expectEquals(matrix.groupCount(0) + matrix.groupCount(1) + matrix.groupCount(2) + matrix.groupCount(3) + matrix.groupCount(4), before + 1, "one routing added");
        expect(o->synth->undo(), "one undo step");
    }

    void removalNotices()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& routings = board.rack().routings();
        namespace sv3 = coolsynth::synth::v3;
        const auto closing = coolsynth::panel::undoNotice::closing();
        expectEquals(closing, dot + "Undo brings it back");

        beginTest("The knob menu's Remove and Remove all modulation end the same way");
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo1), "pA.p1.p1", 0.3f) >= 0, "LFO 1 on the Cutoff");
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo2), "pA.p1.p1", 0.2f) >= 0, "LFO 2 on the Cutoff");
        panel.frameNow();
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation.Voice LFO 1").startsWith("Clicked"), "Remove LFO 1");
        panel.frameNow();
        expect(board.hintLine().says().startsWith("Modulation removed: Voice LFO 1") && board.hintLine().says().endsWith(closing), board.hintLine().says());
        expect(synth.undo());
        panel.frameNow();
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation.All").startsWith("Clicked"), "Remove modulation, All");
        panel.frameNow();
        expect(board.hintLine().says().contains("modulations removed from") && board.hintLine().says().endsWith(closing), board.hintLine().says());
        expect(synth.undo());
        panel.frameNow();

        beginTest("The Matrix's Remove gets a notice: \"Modulation removed: LFO 1 → ... · Undo brings it back\"");
        (void) panel.clickForMcp("tab.matrix");
        (void) panel.clickForMcp("matrix.list");
        panel.frameNow();
        auto& matrix = board.matrix();
        // the Cutoff's routing's Remove by its row's name: matrix.row.N, N its place in the list (lineAt(N - 1) its line)
        juce::String removeName, source;
        for (int n = 1; n <= 200 && removeName.isEmpty(); ++n)
            if (const int line = matrix.lineAt(n - 1); line >= 0 && line < static_cast<int>(matrix.lines().size()))
            {
                const auto& l = matrix.lines()[static_cast<std::size_t>(line)];
                if (! l.fixed && l.row.targetId == "pA.p1.p1" && board.map().find("matrix.row." + juce::String(n) + ".remove") != nullptr)
                {
                    removeName = "matrix.row." + juce::String(n) + ".remove";
                    source = l.source;
                }
            }
        expect(removeName.isNotEmpty(), "the Cutoff's routing in the list, with its Remove");
        if (removeName.isNotEmpty())
        {
            board.setNotice({}, 1);
            expect(panel.clickForMcp(removeName).startsWith("Clicked"), "its Remove");
            panel.frameNow();
            const auto said = board.hintLine().says();
            logMessage(said);
            expect(said.startsWith("Modulation removed: " + source + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 "))) && said.endsWith(closing), said);
            expectEquals(lastSaid(board), coolsynth::panel::undoNotice::wordsOf(said) + ". Undo available", "said");
            expect(synth.undo());
        }
    }
};

static RepairMacroClickTests repairMacroClickTests;

// ---- 8. The notice's Undo button (q13 A) and the macros' handles (q14 A), after 0.11.0 -----------------------------------

class RepairUndoHandleTests final : public juce::UnitTest
{
public:
    RepairUndoHandleTests()
        : juce::UnitTest("Repair (0.11.0): the notice's Undo button, the macros' handles, the try pictures", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        undoButton();
        undoAfterEachRemove();
        handles();
    }

private:
    const juce::String dot { juce::CharPointer_UTF8(" \xc2\xb7 ") };

    void undoButton()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& hint = board.hintLine();
        auto& routings = board.rack().routings();
        namespace sv3 = coolsynth::synth::v3;
        juce::uint32 fake = 1000000;
        hint.clock = [&fake] { return fake; };

        beginTest("The card's x: the notice's words without the ending, then Undo 12 after them; 8 s; said with Undo available");
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo1), "pA.p1.p1", 0.3f) >= 0);
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo2), "pA.p1.p1", 0.2f) >= 0);
        panel.frameNow();
        auto* type = synth.getValueTreeState().getParameter("pA.p1.type");
        auto* cutoff = synth.getValueTreeState().getParameter("pA.p1.p1");
        expect(type != nullptr && cutoff != nullptr);
        if (type == nullptr || cutoff == nullptr)
            return;
        cutoff->setValueNotifyingHost(0.37f);
        panel.frameNow();
        const auto typeBefore = type->getCurrentValueAsText();
        const auto cutoffBefore = cutoff->getValue();
        const int rowsBefore = static_cast<int>(routings.rows().size());
        expect(panel.clickForMcp("card.A.P1.clear").startsWith("Clicked"));
        panel.frameNow();
        expect(hint.undoShown(), "the Undo button shows");
        const auto notice = hint.says();
        expect(notice.startsWith("Cleared A" + dot) && notice.contains(": 2 modulations removed") && notice.endsWith(coolsynth::panel::undoNotice::closing()), notice);
        expectEquals(hint.undoSecondsLeft(), 8, "8 s");
        expect(screenLine(panel.describeForMcp(true), "HINT LINE:").contains("(a notice; Undo button shown, 8 s left)"), screenLine(panel.describeForMcp(true), "HINT LINE:"));
        expect(panel.describeForMcp(true).contains("  hint.undo: button, Undo"), "read_screen lists hint.undo");
        const auto& said = board.announcer().lines();
        expect(! said.empty() && said.back().text.endsWith(". Undo available"), said.empty() ? juce::String() : said.back().text);
        expect(hint.undoButton().getWantsKeyboardFocus() && ! hint.undoButton().hasKeyboardFocus(false), "reachable by Tab, not taking the keys");

        beginTest("A click on Undo is the top bar's Undo: type, settings and modulations back; the notice says what came back");
        expect(panel.clickForMcp("hint.undo").startsWith("Clicked"), "hint.undo clicked");
        panel.frameNow();
        expectEquals(type->getCurrentValueAsText(), typeBefore, "the type back");
        expectWithinAbsoluteError(cutoff->getValue(), cutoffBefore, 1.0e-4f, "the settings back");
        expectEquals(static_cast<int>(routings.rows().size()), rowsBefore, "the modulations back");
        expect(hint.says().startsWith("Undo: Clear A" + dot), "the notice names the step: " + hint.says());
        expect(! hint.undoShown(), "the button gone");

        beginTest("The sample file comes back with a Sample card");
        {
            auto& model = synth.getInterfaceModel();
            auto* g1 = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.g1.type"));
            expect(g1 != nullptr);
            if (g1 != nullptr && g1->choices.indexOf("Sample") > 0)
            {
                model.setSlotType(0, 0, 0, g1->choices.indexOf("Sample"));
                synth.setUserFile(0, 1, "Kits/mine.wav");
                panel.frameNow();
                expect(panel.clickForMcp("card.A.G1.clear").startsWith("Clicked"));
                panel.frameNow();
                expectEquals(synth.getUserFile(0, 1), juce::String(), "the file let go with the card");
                expect(hint.undoShown());
                expect(panel.clickForMcp("hint.undo").startsWith("Clicked"));
                panel.frameNow();
                expectEquals(synth.getUserFile(0, 1), juce::String("Kits/mine.wav"), "the file back");
                expectEquals(g1->getCurrentValueAsText(), juce::String("Sample"), "the Sample type back");
            }
        }

        beginTest("Gone after 8 s; the pointer on it keeps it");
        expect(panel.clickForMcp("card.A.P1.clear").startsWith("Clicked"));
        panel.frameNow();
        expect(hint.undoShown());
        fake += 7000;
        panel.frameNow();
        expect(hint.undoShown(), "still there at 7 s");
        expectEquals(hint.undoSecondsLeft(), 1);
        fake += 1100;
        panel.frameNow();
        expect(! hint.undoShown(), "gone after 8 s");
        expect(! hint.says().contains("Cleared"), "the notice gone too: " + hint.says());
        expect(synth.undo());
        panel.frameNow();

        beginTest("Gone on the next action: a key, a knob turned, a press elsewhere");
        const auto clearAgain = [&]
        {
            board.setNotice({}, 1);
            expect(panel.clickForMcp("card.A.P1.clear").startsWith("Clicked"));
            panel.frameNow();
            expect(hint.undoShown());
        };
        clearAgain();
        (void) panel.keyPressed(juce::KeyPress('k', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0));
        panel.frameNow();
        expect(! hint.undoShown(), "a key ends it");
        expect(synth.undo());
        panel.frameNow();
        clearAgain();
        if (auto* volume = synth.getValueTreeState().getParameter(juce::String(coolsynth::parameters::ids::volumeMaster)))
        {
            // a knob turned by the hand: a gesture, one undo step (a controller's turn makes none, as before)
            volume->beginChangeGesture();
            volume->setValueNotifyingHost(volume->getValue() > 0.5f ? 0.3f : 0.7f);
            volume->endChangeGesture();
            panel.frameNow();
            expect(! hint.undoShown(), "a knob turned (a new undo step) ends it");
            expect(synth.undo());
        }
        expect(synth.undo());
        panel.frameNow();
        clearAgain();
        auto* knob = board.map().find("fader.volume");
        expect(knob != nullptr, "fader.volume");
        if (knob != nullptr)
        {
            const auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e(source, { 2.0f, 2.0f }, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, knob, knob, now, { 2.0f, 2.0f }, now, 1, false);
            board.mouseDown(e); // the board's own listener, as a press anywhere reaches it
            panel.frameNow();
            expect(! hint.undoShown(), "a press elsewhere ends it");
        }
        expect(synth.undo());
        panel.frameNow();
        hint.clock = nullptr;
    }

    void undoAfterEachRemove()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& hint = board.hintLine();
        auto& routings = board.rack().routings();
        namespace sv3 = coolsynth::synth::v3;
        const auto shownAfter = [&](const juce::String& what)
        {
            panel.frameNow();
            logMessage(what + ": " + hint.says());
            expect(hint.undoShown(), what + ": the Undo button shows: " + hint.says());
            board.setNotice({}, 1);
            panel.frameNow();
        };
        const auto twoOnCutoff = [&]
        {
            (void) routings.add(0, static_cast<int>(sv3::ModSource::lfo1), "pA.p1.p1", 0.3f);
            (void) routings.add(0, static_cast<int>(sv3::ModSource::lfo2), "pA.p1.p1", 0.2f);
            panel.frameNow();
        };
        beginTest("The Undo button after every remove: the x on a card and an effect, the slot menu's Clear, Remove, Remove all, the Matrix's Remove, an unpin");
        expect(panel.clickForMcp("card.A.P1.clear").startsWith("Clicked"));
        shownAfter("a card's x");
        (void) synth.undo();
        juce::String effect;
        for (const auto& e : board.map().all())
            if (effect.isEmpty() && e.name.startsWith("card.") && e.name.endsWith(".clear") && (e.name.contains(".I") || e.name.contains(".F")))
                effect = e.name;
        if (effect.isNotEmpty())
        {
            expect(panel.clickForMcp(effect).startsWith("Clicked"), effect);
            shownAfter("an effect's x (" + effect + ")");
            (void) synth.undo();
        }
        else
            logMessage("no effect card with an x in view: the effect's x not checked here");
        expect(panel.clickForMcp("card.A.P1.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.menu.Delete").startsWith("Clicked"), "the slot menu's Delete (0.33.0: Clear's heir)");
        shownAfter("the slot menu's Delete");
        (void) synth.undo();
        twoOnCutoff();
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation.Voice LFO 1").startsWith("Clicked"));
        shownAfter("the knob menu's Remove");
        twoOnCutoff(); // LFO 2 and LFO 1 again: two, so the menu offers All
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.Remove modulation.All").startsWith("Clicked"));
        shownAfter("Remove all modulation");
        twoOnCutoff();
        (void) panel.clickForMcp("tab.matrix");
        (void) panel.clickForMcp("matrix.list");
        panel.frameNow();
        juce::String remove;
        for (const auto& e : board.map().all())
            if (remove.isEmpty() && e.name.startsWith("matrix.row.") && e.name.endsWith(".remove"))
                remove = e.name;
        expect(remove.isNotEmpty(), "a Matrix row's Remove");
        if (remove.isNotEmpty())
        {
            expect(panel.clickForMcp(remove).startsWith("Clicked"));
            shownAfter("the Matrix's Remove");
        }
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
        if (panel.clickForMcp("card.A.P1.knob.1.menu.pin").startsWith("Clicked") && panel.clickForMcp("card.A.P1.knob.1.menu.pin.1").startsWith("Clicked"))
        {
            panel.frameNow();
            expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
            expect(panel.clickForMcp("card.A.P1.knob.1.menu.unpin").startsWith("Clicked"), "unpin");
            shownAfter("an unpin");
        }
        else
            logMessage("the pin rows did not answer: the unpin not checked here (PinsTests check its notice)");
    }

    void handles()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned");
        panel.frameNow();

        beginTest("A handle on every macro, none on a default or a free place; its hint; MCP macro.N.handle");
        int knob = 0;
        for (int k = 1; k <= 8; ++k)
        {
            auto* h = board.map().find("macro." + juce::String(k) + ".handle");
            expect(h != nullptr, "macro." + juce::String(k) + ".handle in the map");
            const bool isMacro = model.knobKind(k) == Kind::macro;
            if (h != nullptr)
                expect(h->isVisible() == isMacro, "knob " + juce::String(k) + (isMacro ? ": a macro shows its handle" : ": no handle"));
            if (isMacro && knob == 0)
                knob = k;
        }
        expect(knob > 0, "a macro");
        if (knob == 0)
            return;
        auto* handle = board.map().find("macro." + juce::String(knob) + ".handle");
        auto* nameSpot = board.map().find("macro." + juce::String(knob) + ".name");
        expect(handle != nullptr && nameSpot != nullptr);
        if (handle == nullptr || nameSpot == nullptr)
            return;
        expect(panel.describeForMcp(true).contains("  macro." + juce::String(knob) + ".handle: macro handle, "), "read_screen lists the handle");

        beginTest("The handle dragged onto Cutoff assigns the macro at +25 %, its box open; with the Editor view hidden it shows");
        auto& routings = synth.getModRoutings();
        const int source = static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1));
        const auto onCutoff = [&]
        {
            for (const auto& r : routings.rows())
                if (r.source == source && r.targetId == "pA.p1.p1")
                    return true;
            return false;
        };
        expect(! onCutoff());
        const auto dragged = panel.dragForMcp("macro." + juce::String(knob) + ".handle", "card.A.P1.knob.1");
        logMessage(dragged);
        expect(dragged.startsWith("Dragged macro." + juce::String(knob) + ".handle onto card.A.P1.knob.1"), dragged);
        expect(onCutoff(), "the routing made");
        expect(synth.undo());
        panel.frameNow();
        (void) panel.clickForMcp("escape");
        (void) panel.clickForMcp("view.play"); // 0.32.0 (D647): the Editor hidden by Play, its pair
        panel.frameNow();
        expect(! synth.getViewState().lidOpen, "the Editor view hidden");
        const auto closed = panel.dragForMcp("macro." + juce::String(knob) + ".handle", "card.A.P1.knob.1");
        logMessage(closed);
        expect(synth.getViewState().lidOpen, "the handle's drag showed the Editor view");
        expect(onCutoff(), "and assigned the macro");
        expect(synth.undo());
        (void) panel.clickForMcp("escape");
        panel.frameNow();

        beginTest("A press on the handle without a move arms the macro (WP35, selected too); Escape ends it, then the selection");
        {
            const auto source0 = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const juce::Point<float> at { 7.0f, 7.0f };
            const juce::MouseEvent e(source0, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, handle, handle, now, at, now, 1, false);
            handle->mouseDown(e);
            handle->mouseUp(e);
            panel.frameNow();
            expectEquals(board.armedMacro(), knob, "armed");
            expectEquals(board.selectedMacro(), knob, "selected");
            (void) panel.clickForMcp("escape");
            expectEquals(board.armedMacro(), 0, "Escape ends the armed state");
            expectEquals(board.selectedMacro(), knob, "the macro left selected");
            (void) panel.clickForMcp("escape");
            expectEquals(board.selectedMacro(), 0);
        }
    }
};

static RepairUndoHandleTests repairUndoHandleTests;

/** Click to arm (WP35, q14 C): a macro's handle clicked arms it; a drag on any knob then sets how much it moves there. */
class ArmMacroTests final : public juce::UnitTest
{
public:
    ArmMacroTests() : juce::UnitTest("WP35: click to arm, a macro's amount set on any knob", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        arming();
        dragging();
        keysAndMcp();
        endings();
    }

private:
    using Board = coolsynth::panel::Board;
    using Knob = coolsynth::controls::Knob;
    const juce::String dot { juce::CharPointer_UTF8(" \xc2\xb7 ") };

    static juce::MouseEvent eventAt(juce::Component& c, juce::Point<float> p, juce::ModifierKeys mods = {}, int clicks = 1)
    {
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p, now, clicks, false);
    }

    static int firstMacro(SynthAudioProcessor& synth)
    {
        for (int k = 1; k <= 8; ++k)
            if (synth.getInterfaceModel().knobKind(k) == repairPins::Kind::macro)
                return k;
        return 0;
    }

    static int sourceOf(int knob) { return static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1)); }

    /** The macro's routing on a setting, none when it moves nothing there. */
    static std::optional<coolsynth::ui::RoutingRow> rowOn(SynthAudioProcessor& synth, int knob, const juce::String& id)
    {
        for (const auto& r : synth.getModRoutings().rows())
            if (r.source == sourceOf(knob) && r.targetId == id && r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                return r;
        return std::nullopt;
    }

    /** A ringed card knob of layer A the macro does not move yet, its map name; empty with none. */
    static juce::String ringedCardKnob(Board& board)
    {
        for (const auto& n : board.armRingedNames())
            if (n.startsWith("card.A.") && n.contains(".knob.") && ! n.endsWith(".name") && dynamic_cast<Knob*>(board.map().find(n)) != nullptr)
                return n;
        return {};
    }

    /** A drag on a control through the armed cover, as the mouse: a press at its middle, `pixelsUp` up in steps. */
    void dragOn(Board& board, juce::Component& control, float pixelsUp, bool letGo = true, juce::Component** coverOut = nullptr)
    {
        const auto middle = board.getLocalArea(&control, control.getLocalBounds()).toFloat().getCentre();
        auto* cover = board.getComponentAt(middle.roundToInt());
        expect(cover != nullptr && dynamic_cast<coolsynth::controls::SettingControl*>(cover) == nullptr, "the armed cover takes the press");
        if (cover == nullptr)
            return;
        cover->mouseDown(eventAt(*cover, middle));
        for (int step = 1; step <= 4; ++step)
            cover->mouseDrag(eventAt(*cover, middle.translated(0.0f, -pixelsUp * static_cast<float>(step) / 4.0f)));
        if (letGo)
            cover->mouseUp(eventAt(*cover, middle.translated(0.0f, -pixelsUp)));
        if (coverOut != nullptr)
            *coverOut = cover;
    }

    void arming()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        const int knob = firstMacro(synth);
        expect(knob > 0, "a macro");
        if (knob == 0)
            return;
        const auto name = model.knobName(knob);
        const auto handleName = "macro." + juce::String(knob) + ".handle";

        beginTest("The handle's hint names its click; with the Editor view hidden its click shows it and arms");
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned");
        panel.frameNow();
        auto* handle = board.map().find(handleName);
        expect(handle != nullptr);
        if (handle == nullptr)
            return;
        expect(handle->getWantsKeyboardFocus(), "Tab reaches the handle");
        const auto element = coolsynth::panel::AccessTree::elementOf(*handle);
        expect(element.role == juce::AccessibilityRole::button, "a button to the screen reader: " + coolsynth::panel::AccessTree::line(element));
        (void) panel.clickForMcp("view.play"); // 0.32.0 (D647): the Editor hidden by Play, its pair
        panel.frameNow();
        expect(! synth.getViewState().lidOpen, "the Editor view hidden");
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned"); // the pinned row (Controls, D604), where the handle shows
        panel.frameNow();
        const auto said = panel.clickForMcp(handleName);
        logMessage(said);
        panel.frameNow();
        expect(synth.getViewState().lidOpen, "the Editor view shown");
        expect(synth.getViewState().macrosShown(), "the strip shows");
        expectEquals(board.armedMacro(), knob, "armed");
        expectEquals(board.selectedMacro(), knob, "selected too");
        expect(said.contains("(armed: ") && said.contains(" ringed: "), said);
        const auto ringed = board.armRingedNames();
        expect(ringed.size() > 0, "knobs ringed");
        expect(! ringed.contains("macro." + juce::String(knob)), "the strip's own knobs are not ringed");

        beginTest("The standing words wherever the pointer rests; read_screen's armed line; the reader hears it");
        const auto standing = name + " armed" + dot + "drag on any knob to set how much it moves" + dot + "Esc: done";
        board.pointAtForTesting(board.map().find(ringedCardKnob(board)));
        panel.frameNow();
        expectEquals(board.hintLine().says(), standing);
        board.pointAtForTesting(&board.playStrip());
        panel.frameNow();
        expectEquals(board.hintLine().says(), standing);
        board.pointAtForTesting(nullptr);
        const auto line = screenLine(panel.describeForMcp(true), "armed macro:");
        logMessage(line);
        expect(line.startsWith("armed macro: knob " + juce::String(knob) + " " + name) && line.contains("ringed (" + juce::String(ringed.size()) + ")"), line);
        bool heard = false;
        for (const auto& l : board.announcer().lines())
            heard = heard || l.text == name + " armed";
        expect(heard, "\"" + name + " armed\" said");

        beginTest("A free \"+\" or a default knob cannot arm; the armed handle again ends it, the macro left selected, its selected line said");
        for (int k = 1; k <= 8; ++k)
            if (model.knobKind(k) != Kind::macro)
            {
                expectEquals(board.armMacro(k), juce::String(), "knob " + juce::String(k) + " no macro");
                expectEquals(board.armedMacro(), knob, "still armed");
            }
        (void) panel.clickForMcp(handleName);
        panel.frameNow();
        expectEquals(board.armedMacro(), 0, "ended");
        expectEquals(board.selectedMacro(), knob, "left selected");
        expect(board.hintLine().says().startsWith(name + " moves "), board.hintLine().says());
    }

    void dragging()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& hint = board.hintLine();
        const int knob = firstMacro(synth);
        if (knob == 0)
            return;
        const auto name = synth.getInterfaceModel().knobName(knob);
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned"); // a handle shows only on the Macros strip
        (void) panel.clickForMcp("macro." + juce::String(knob) + ".handle");
        panel.frameNow();
        const auto targetName = ringedCardKnob(board);
        auto* target = dynamic_cast<Knob*>(board.map().find(targetName));
        expect(target != nullptr, "a ringed card knob: " + targetName);
        if (target == nullptr || target->parameter() == nullptr)
            return;
        const auto id = target->parameter()->getParameterID();
        const float valueBefore = target->parameter()->getValue();

        beginTest("A drag up on a ringed knob makes the routing and sets its amount live, the knob never turned; one undo step");
        const auto revision = synth.undoRevision();
        juce::Component* cover = nullptr;
        dragOn(board, *target, 40.0f, false, &cover);
        panel.frameNow();
        const auto live = hint.says();
        logMessage("mid-drag: " + live);
        expect(live.startsWith(name + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 "))) && live.endsWith(": +44 %"), live);
        expect(rowOn(synth, knob, id).has_value(), "the routing made as the drag starts");
        expect(! board.rack().box().isOpen(), "no box opens while armed");
        if (cover != nullptr)
            cover->mouseUp(eventAt(*cover, board.getLocalArea(target, target->getLocalBounds()).toFloat().getCentre().translated(0.0f, -40.0f)));
        panel.frameNow();
        const auto row = rowOn(synth, knob, id);
        expect(row.has_value() && std::abs(row->amount - 0.444f) < 0.01f, "+44 %: " + juce::String(row.has_value() ? row->amount : -9.0f, 3));
        expectWithinAbsoluteError(target->parameter()->getValue(), valueBefore, 1.0e-6f, "the knob not turned");
        expectEquals(static_cast<int>(synth.undoRevision() - revision), 1, "one undo step");
        expectEquals(board.armedMacro(), knob, "still armed");
        expect(synth.undo());
        panel.frameNow();
        expect(! rowOn(synth, knob, id).has_value(), "one undo takes the drag away whole");

        beginTest("Down more than up: a drag past zero gives a negative amount; Shift is fine");
        dragOn(board, *target, -18.0f);
        panel.frameNow();
        auto down = rowOn(synth, knob, id);
        expect(down.has_value() && std::abs(down->amount + 0.2f) < 0.01f, "-20 %: " + juce::String(down.has_value() ? down->amount : -9.0f, 3));
        (void) synth.undo();
        {
            const auto middle = board.getLocalArea(target, target->getLocalBounds()).toFloat().getCentre();
            auto* c = board.getComponentAt(middle.roundToInt());
            if (c != nullptr)
            {
                const auto shift = juce::ModifierKeys(juce::ModifierKeys::shiftModifier);
                c->mouseDown(eventAt(*c, middle, shift));
                c->mouseDrag(eventAt(*c, middle.translated(0.0f, -4.0f), shift));
                c->mouseDrag(eventAt(*c, middle.translated(0.0f, -80.0f), shift)); // 80 px from the press
                c->mouseUp(eventAt(*c, middle.translated(0.0f, -80.0f), shift));
            }
            panel.frameNow();
            const auto fine = rowOn(synth, knob, id);
            expect(fine.has_value() && std::abs(fine->amount - 0.2f) < 0.01f, "Shift: 80 px +20 %: " + juce::String(fine.has_value() ? fine->amount : -9.0f, 3));
        }

        beginTest("Let go at 0 %: the routing it found removed, the notice with Undo; Undo brings the amount back");
        const float had = rowOn(synth, knob, id).has_value() ? rowOn(synth, knob, id)->amount : 0.0f;
        dragOn(board, *target, -18.0f); // +20 % down to 0
        panel.frameNow();
        expect(! rowOn(synth, knob, id).has_value(), "removed at 0 %");
        expect(hint.undoShown(), "the Undo button: " + hint.says());
        expect(hint.says().startsWith("Modulation removed"), hint.says());
        expect(panel.clickForMcp("hint.undo").startsWith("Clicked"));
        panel.frameNow();
        const auto back = rowOn(synth, knob, id);
        expect(back.has_value() && std::abs(back->amount - had) < 0.005f, "the amount back");
        expectEquals(board.armedMacro(), knob, "Undo keeps it armed");

        beginTest("A double-click removes it in one step with the notice; a routing the drag made let go at 0 adds nothing");
        {
            const auto revision2 = synth.undoRevision();
            const auto middle = board.getLocalArea(target, target->getLocalBounds()).toFloat().getCentre();
            auto* c = board.getComponentAt(middle.roundToInt());
            if (c != nullptr)
                c->mouseDoubleClick(eventAt(*c, middle, {}, 2));
            panel.frameNow();
            expect(! rowOn(synth, knob, id).has_value(), "removed");
            expectEquals(static_cast<int>(synth.undoRevision() - revision2), 1, "one step");
            expect(hint.undoShown(), hint.says());
            board.setNotice({}, 1);
            panel.frameNow();
            const auto revision4 = synth.undoRevision();
            juce::Component* c2 = nullptr;
            dragOn(board, *target, 20.0f, false, &c2);
            if (c2 != nullptr)
            {
                const auto m = board.getLocalArea(target, target->getLocalBounds()).toFloat().getCentre();
                c2->mouseDrag(eventAt(*c2, m));
                c2->mouseUp(eventAt(*c2, m));
            }
            panel.frameNow();
            expect(! rowOn(synth, knob, id).has_value(), "nothing added");
            expect(hint.says().contains("nothing added"), hint.says());
            // the drag's step made and taken back: 2 changes, nothing left to undo of it
            expectEquals(static_cast<int>(synth.undoRevision() - revision4), 2, "the drag's step taken back");
        }

        beginTest("A knob that cannot take it does nothing and says why");
        juce::String refusing;
        auto& routings = synth.getModRoutings();
        for (const auto& e : board.map().all())
            if (refusing.isEmpty() && e.name.startsWith("card.A.") && e.name.contains(".knob.") && ! e.name.endsWith(".name") && ! e.name.endsWith(".count"))
                if (auto* k = dynamic_cast<Knob*>(board.map().find(e.name)); k != nullptr && k->parameter() != nullptr && shownOn(k, &board)
                    && routings.reach(0, sourceOf(knob), k->parameter()->getParameterID()) == coolsynth::ui::ModRoutings::Reach::cannot)
                    refusing = e.name;
        if (refusing.isNotEmpty())
        {
            auto* k = dynamic_cast<Knob*>(board.map().find(refusing));
            const float v = k->parameter()->getValue();
            const auto revision5 = synth.undoRevision();
            dragOn(board, *k, 30.0f);
            panel.frameNow();
            logMessage(refusing + ": " + hint.says());
            expect(hint.says().contains("takes no modulation") || hint.says().contains("in use") || hint.says().contains("fixed connection"), hint.says());
            expectWithinAbsoluteError(k->parameter()->getValue(), v, 1.0e-6f, "not turned");
            expectEquals(static_cast<int>(synth.undoRevision() - revision5), 0, "no step");
        }
        else
            logMessage("no card knob in view that cannot take the macro: the refusal is checked by the MCP's click below");

        beginTest("After the mode ends a plain knob turn works at once");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        expectEquals(board.armedMacro(), 0);
        const auto middle = board.getLocalArea(target, target->getLocalBounds()).toFloat().getCentre();
        expect(board.getComponentAt(middle.roundToInt()) == target || target->isParentOf(board.getComponentAt(middle.roundToInt())), "the knob takes the pointer again");
        const float before = target->parameter()->getValue();
        const auto local = target->centre();
        target->mouseDown(eventAt(*target, local));
        target->mouseDrag(eventAt(*target, local.translated(0.0f, -30.0f)));
        target->mouseUp(eventAt(*target, local.translated(0.0f, -30.0f)));
        expect(std::abs(target->parameter()->getValue() - before) > 0.01f, "the knob turned");
    }

    void keysAndMcp()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        const int knob = firstMacro(synth);
        if (knob == 0)
            return;
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned"); // a handle shows only on the Macros strip
        (void) panel.clickForMcp("macro." + juce::String(knob) + ".handle");
        panel.frameNow();
        const auto targetName = ringedCardKnob(board);
        auto* target = dynamic_cast<Knob*>(board.map().find(targetName));
        if (target == nullptr || target->parameter() == nullptr)
            return;
        const auto id = target->parameter()->getParameterID();

        beginTest("A ringed knob's arrows set the amount, 1 % a key, Shift 0.1 %; Delete removes; each said");
        expect(target->keyPressed(juce::KeyPress(juce::KeyPress::upKey)), "Up taken");
        panel.frameNow();
        auto r = rowOn(synth, knob, id);
        expect(r.has_value() && std::abs(r->amount - 0.01f) < 0.001f, "+1 %");
        expect(target->keyPressed(juce::KeyPress(juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0)));
        panel.frameNow();
        r = rowOn(synth, knob, id);
        expect(r.has_value() && std::abs(r->amount - 0.011f) < 0.0005f, "+1.1 %");
        bool heard = false;
        for (const auto& l : board.announcer().lines())
            heard = heard || l.text.contains("%");
        expect(heard, "the amount said");
        expect(target->keyPressed(juce::KeyPress(juce::KeyPress::deleteKey)));
        panel.frameNow();
        expect(! rowOn(synth, knob, id).has_value(), "Delete removes");

        beginTest("MCP: a ringed knob clicked with 0.75 sets +50 %; 0.5 removes; 'remove' removes; 'escape' ends it");
        auto said = panel.clickForMcp(targetName, 0.75);
        logMessage(said);
        r = rowOn(synth, knob, id);
        expect(r.has_value() && std::abs(r->amount - 0.5f) < 0.01f, said);
        said = panel.clickForMcp(targetName, 0.5);
        expect(! rowOn(synth, knob, id).has_value(), "0.5 is none: " + said);
        (void) panel.clickForMcp(targetName, 0.25);
        expect(rowOn(synth, knob, id).has_value());
        said = panel.clickForMcp(targetName, std::nullopt, "remove");
        expect(! rowOn(synth, knob, id).has_value(), "'remove': " + said);
        said = panel.clickForMcp(targetName);
        expect(said.contains("nothing set"), said);
        expectEquals(board.armedMacro(), knob);
        said = panel.clickForMcp("escape");
        expectEquals(board.armedMacro(), 0, "'escape' ends it");
    }

    void endings()
    {
        using namespace repairPins;
        auto o = openSupersaw();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        const int knob = firstMacro(synth);
        if (knob == 0)
            return;
        const auto handle = "macro." + juce::String(knob) + ".handle";
        const auto arm = [&]
        {
            if (! synth.getViewState().macrosShown())
                (void) panel.clickForMcp("pinned"); // a handle shows only on the Macros strip
            if (board.armedMacro() != knob)
                (void) panel.clickForMcp(handle);
            panel.frameNow();
            expectEquals(board.armedMacro(), knob, "armed");
        };

        beginTest("Kept armed: the layer tabs, a card's bigger arrow, a chain chip, the view switch's Editor (\"lid\", D604), the keys");
        arm();
        for (const char* name : { "tab.layerB", "tab.layerA", "lid", "lid" })
        {
            (void) panel.clickForMcp(name);
            panel.frameNow();
            expectEquals(board.armedMacro(), knob, juce::String("after ") + name);
        }
        juce::String arrow, chip;
        for (const auto& e : board.map().all())
        {
            // WP39: the side tab's .arrow is an alias of the bigger arrow, .grow
            if (arrow.isEmpty() && e.name.startsWith("card.") && e.name.endsWith(".grow") && shownOn(board.map().find(e.name), &board))
                arrow = e.name;
            if (chip.isEmpty() && e.name.startsWith("chain.A.") && shownOn(board.map().find(e.name), &board))
                chip = e.name;
        }
        for (const auto& name : { arrow, chip })
            if (name.isNotEmpty())
            {
                (void) panel.clickForMcp(name);
                panel.frameNow();
                expectEquals(board.armedMacro(), knob, "after " + name);
            }
        expect(board.armPasses(&board.keysRow()), "the keys pass");
        expect(board.armPasses(&board.hintLine()), "the hint line passes");

        beginTest("Ended: Escape, the Matrix tab, a load, another macro armed, pick mode, MIDI learn, a press on empty ground");
        (void) panel.clickForMcp("escape");
        expectEquals(board.armedMacro(), 0, "Escape");
        arm();
        (void) panel.clickForMcp("tab.matrix");
        panel.frameNow();
        expectEquals(board.armedMacro(), 0, "the Matrix tab");
        (void) panel.clickForMcp("tab.layerA");
        arm();
        int other = 0;
        for (int k = 1; k <= 8 && other == 0; ++k)
            if (k != knob && model.knobKind(k) == Kind::macro)
                other = k;
        if (other > 0)
        {
            (void) panel.clickForMcp("macro." + juce::String(other) + ".handle");
            panel.frameNow();
            expectEquals(board.armedMacro(), other, "another macro's handle arms that one");
            (void) panel.clickForMcp("escape");
            arm();
        }
        (void) board.armPress(&board.playStrip());
        panel.frameNow();
        expectEquals(board.armedMacro(), 0, "a press on empty ground");
        expectEquals(board.selectedMacro(), knob, "left selected");
        arm();
        (void) panel.clickForMcp("sound.next");
        panel.frameNow();
        expectEquals(board.armedMacro(), 0, "a click on the bar's arrow ends it only (as pick mode's)");
        expect(synth.getCurrentProgram() == repairPins::soundNamed("Supersaw"), "and loads nothing");
        arm();
        synth.setCurrentProgram(synth.getCurrentProgram()); // a load from elsewhere (a controller, the DAW)
        panel.frameNow();
        expectEquals(board.armedMacro(), 0, "a load");
        arm();
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
        (void) panel.clickForMcp("card.A.P1.knob.1.menu.MIDI learn");
        panel.frameNow();
        expectEquals(board.armedMacro(), 0, "MIDI learn ends it");
        (void) panel.clickForMcp("escape");
        arm();
        int free = 0;
        for (int k = 1; k <= 8 && free == 0; ++k)
            if (model.knobKind(k) == Kind::free)
                free = k;
        if (auto* plus = free > 0 ? dynamic_cast<coolsynth::panel::Clickable*>(board.map().find("macro." + juce::String(free) + ".pick")) : nullptr)
        {
            plus->click(); // the "+"'s own click, as a press on it would reach it
            panel.frameNow();
            expectEquals(board.armedMacro(), 0, "pick mode ends it");
            expectEquals(board.pickingKnob(), free);
            (void) board.armMacro(knob);
            panel.frameNow();
            expectEquals(board.pickingKnob(), 0, "arming ends pick mode");
            expectEquals(board.armedMacro(), knob);
        }
        else
            logMessage("no free place on this sound: pick mode against arming not checked here");
        (void) panel.clickForMcp("escape");
    }
};

static ArmMacroTests armMacroTests;

/** A macro's Clear (after 0.11.0): its menu's row empties the place, Free with its "+". */
class ClearMacroTests final : public juce::UnitTest
{
public:
    ClearMacroTests() : juce::UnitTest("After 0.11.0: a macro's menu's Clear", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Juno Pad opened, Swirl on knob 4, held in both layers"); // expect() before any beginTest crashes when this group runs first
        clearing();
    }

private:
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;

    std::unique_ptr<repairPins::Opened> openJunoPad()
    {
        auto o = std::make_unique<repairPins::Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        const int juno = repairPins::soundNamed("Juno Pad");
        expect(juno >= 0, "Juno Pad in the factory bank");
        o->synth->setCurrentProgram(juce::jmax(0, juno));
        o->synth->getViewState().macrosOpen = true;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            if (! o->synth->getViewState().lidOpen)
                (void) o->panel->clickForMcp("lid");
            if (! o->synth->getViewState().macrosShown())
                (void) o->panel->clickForMcp("pinned");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
        }
        return o;
    }

    struct Held
    {
        int routings = 0, scalings = 0, layersWithRoutes = 0, masterRoutes = 0;
    };

    static Held heldBy(SynthAudioProcessor& synth, int knob)
    {
        Held h;
        const int source = static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1));
        bool layer[2] {};
        for (const auto& r : synth.getModRoutings().rows())
        {
            if (r.kind == coolsynth::ui::RoutingRow::Kind::builtIn)
                continue;
            if (r.source == source)
            {
                ++h.routings;
                layer[juce::jlimit(0, 1, r.layer)] = true;
                if (r.targetId.startsWith("f"))
                    ++h.masterRoutes;
            }
            else if (r.via == source)
                ++h.scalings;
        }
        h.layersWithRoutes = (layer[0] ? 1 : 0) + (layer[1] ? 1 : 0);
        return h;
    }

    void clearing()
    {
        auto o = openJunoPad();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        const int knob = 4;
        expect(model.knobKind(knob) == Kind::macro, "Juno Pad's knob 4 a macro");
        const auto name = model.knobName(knob);
        expectEquals(name, juce::String("Swirl"));
        auto* value = synth.getValueTreeState().getParameter(coolsynth::parameters::v3::macroParameterId(knob));
        expect(value != nullptr);
        if (value == nullptr)
            return;
        value->setValueNotifyingHost(0.6f);
        // Since 0.12.1 Juno Pad holds Swirl's master routes once, in layer A; a route of its own in layer B so that Clear
        // still has both layers to empty.
        expect(synth.getModRoutings().add(1, static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1)), "pB.g1.p2", 0.3f) >= 0, "Swirl to a setting of layer B");
        panel.frameNow();
        const auto before = heldBy(synth, knob);
        logMessage("Swirl holds " + juce::String(before.routings) + " routings (" + juce::String(before.masterRoutes) + " to the master, in "
                   + juce::String(before.layersWithRoutes) + " layers) and " + juce::String(before.scalings) + " scalings");
        expect(before.routings > 0 && before.scalings == 2 && before.masterRoutes > 0 && before.layersWithRoutes == 2, "both layers, the master, two scalings");
        const float valueBefore = value->getValue();
        const auto rowsBefore = synth.getModRoutings().rows().size();

        beginTest("The row only on a real macro, after Rename in its own group; read_screen lists it while the menu is open");
        expect(panel.clickForMcp("macro.4.menu").startsWith("Clicked"));
        const auto screen = panel.describeForMcp(true);
        // listed by its words; macro.4.menu.clear is its other name (a click by either)
        expect(screen.contains("macro.4.menu.Clear"), "macro.4.menu.Clear listed");
        expect(screen.indexOf("macro.4.menu.Rename") >= 0 && screen.indexOf("macro.4.menu.Rename") < screen.indexOf("macro.4.menu.Clear"), "after Rename");
        (void) panel.clickForMcp("escape");
        for (int k = 5; k <= 8; ++k)
            if (model.knobKind(k) != Kind::macro)
            {
                (void) panel.clickForMcp("macro." + juce::String(k) + ".menu");
                expect(! panel.describeForMcp(true).contains("macro." + juce::String(k) + ".menu.clear"), "no Clear on knob " + juce::String(k));
                (void) panel.clickForMcp("escape");
            }

        beginTest("Clear: every routing in both layers and the master's, the scalings, the name and the value gone, the place Free with its \"+\"");
        (void) panel.clickForMcp("macro.4.handle"); // armed: Clear ends it
        panel.frameNow();
        expectEquals(board.armedMacro(), knob);
        expect(panel.clickForMcp("macro.4.menu").startsWith("Clicked"));
        const auto said = panel.clickForMcp("macro.4.menu.clear");
        logMessage(said);
        panel.frameNow();
        const auto after = heldBy(synth, knob);
        expectEquals(after.routings, 0, "the routings gone");
        expectEquals(after.scalings, 0, "the scalings back to None");
        expectEquals(synth.macroNames()[static_cast<std::size_t>(knob - 1)], juce::String(), "the plain name back");
        expectWithinAbsoluteError(value->convertFrom0to1(value->getValue()), 0.0f, 1.0e-6f, "the value 0");
        expect(model.knobKind(knob) == Kind::free, "the place free");
        expectEquals(model.knobName(knob), juce::String("Free"));
        auto* plus = board.map().find("macro.4.pick");
        expect(plus != nullptr && repairPins::shownOn(plus, &board), "its \"+\" shows");
        expectEquals(board.armedMacro(), 0, "the armed state ended");
        expectEquals(board.selectedMacro(), 0, "not selected");
        const int count = before.routings + before.scalings;
        const auto notice = board.hintLine().says();
        expect(notice.startsWith("Cleared Swirl: " + juce::String(count) + " modulations removed"), notice);
        expect(board.hintLine().undoShown(), "the Undo button");

        beginTest("Pick mode starts from the place right after");
        (void) panel.clickForMcp("macro.4.pick");
        panel.frameNow();
        expectEquals(board.pickingKnob(), knob, "pick mode on knob 4");
        (void) panel.clickForMcp("escape");
        panel.frameNow();

        beginTest("One undo brings back the name, the value, the routings and the scalings; named \"Clear Swirl\"");
        board.undoStep(false); // the top bar's Undo, as the notice's button is
        panel.frameNow();
        const auto back = heldBy(synth, knob);
        expectEquals(back.routings, before.routings);
        expectEquals(back.scalings, before.scalings);
        expectEquals(synth.getModRoutings().rows().size(), rowsBefore);
        expectEquals(model.knobName(knob), name);
        expectWithinAbsoluteError(value->getValue(), valueBefore, 1.0e-5f, "the value back");
        expect(model.knobKind(knob) == Kind::macro, "a macro again");
        expect(board.hintLine().says().startsWith("Undo: Clear Swirl"), board.hintLine().says());
    }
};

static ClearMacroTests clearMacroTests;
