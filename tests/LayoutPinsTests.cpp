// The pins of 0.11.0, WP34's bundle 4 (docs/design/interface-packages/WP34-redesign-release-6-layout.md, "Pick mode and
// the drag", q1 A and C, q2b A, "WP33 and WP31"; WP33 "The pins: the hover ring, the hint, the badge and its marks"): a
// click on a free "+" of the Pinned strip starts pick mode (the place lit, the lid open, every pinnable setting on
// screen ringed, a knob by its own dashed empty track since WP36, the next click on one pins it), a free "+" dragged
// onto a setting pins it (WP36: the knob under the pointer dashed, no ring), the way to a pinned setting
// that does not show (its chip, the other layer's tab and the card's bigger arrow ringed while the pinned knob is pointed
// at; WP39: the side tab's pin square went), the combine block's Pin to knob row and ring, and WP33's fader square.
// The drawings: docs/design/mockups/questions-2026-12-12/q1.html and q2b.html. Read through the map, the MCP's calls,
// the drawn parts (kit::listDrawnParts) and pixels, so these fail at run time before the parts exist. WP33's meters
// passing their presses were built in 0.10.4 and are tested in TopStripTests. Groups "Layout (0.11.0 b3): ..." and the
// pictures "PanelSnapshot (0.11.0 b3): the pins". The processors and editors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

namespace
{
namespace pins
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;
    namespace ids = coolsynth::parameters::ids;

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

    /** The editor on Supersaw, the lid open on layer A's tab, the Pinned strip hidden; no panel: null. */
    Opened openLid()
    {
        Opened o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        o.synth->getViewState().macrosOpen = false;
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            if (! o.synth->getViewState().lidOpen)
                (void) o.panel->clickForMcp("lid");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->frameNow();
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

    juce::Rectangle<int> areaOf(Board& board, const juce::String& part)
    {
        auto* c = board.map().find(part);
        return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
    }

    Knob* knobNamed(Board& board, const juce::String& part) { return dynamic_cast<Knob*>(board.map().find(part)); }

    juce::String parameterOf(Board& board, const juce::String& part)
    {
        if (auto* k = knobNamed(board, part))
            if (auto* p = k->parameter())
                return p->getParameterID();
        return {};
    }

    juce::Point<float> centreOf(Board& board, Knob& k) { return board.getLocalPoint(&k, k.centre()); }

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

    /** WP29's typical sound: A two VAs, a Ladder, LoFi and Reverb; B a VA, an SVF, Chorus; the master's Delay and Reverb. */
    void typical(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        masterOf(synth, { "Delay", "Reverb", "", "", "", "" });
    }

    /** Knob `knob` (1 to 8) made free whatever the sound had on it: pinned (a macro's routings and name go) and let go. A
        1 to 4 then shows its "+", a 5 to 8 its default. */
    void freeKnob(SynthAudioProcessor& synth, int knob)
    {
        synth.pinToKnob(ids::space, knob - 1);
        synth.unpinKnob(knob - 1);
    }

    /** The Pinned strip shown in the face in view. */
    void showPinned(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned");
        panel.frameNow();
    }

    /** read_screen's pick mode line ("pick mode: knob 3 (Esc cancels), 42 settings ringed: ..."), empty while it is off. */
    juce::String pickLine(PanelEditor& panel) { return screenLine(panel.describeForMcp(true), "pick mode: knob"); }

    /** The hint line's words and the model's notice, together. */
    juce::String saidOn(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        return panel.board().hintLine().says() + " | " + panel.board().hintLine().noticeNow() + " | " + synth.getInterfaceModel().noticeText();
    }

    /** WP36: the shown knobs whose empty track is dashed for `why` (Knob::dashPick, dashDrag, dashArmed); a knob is no
        longer ringed by a cover, it dashes its own track. */
    std::vector<Knob*> dashedKnobs(Board& board, int why)
    {
        std::vector<Knob*> out;
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            if (auto* k = dynamic_cast<Knob*>(&c); k != nullptr && (k->dashedFor() & why) != 0)
                out.push_back(k);
            for (auto* child : c.getChildren())
                visit(*child);
        };
        for (auto* child : board.getChildren())
            visit(*child);
        return out;
    }

    const juce::ModifierKeys leftButton(juce::ModifierKeys::leftButtonModifier);
    const juce::ModifierKeys rightButton(juce::ModifierKeys::rightButtonModifier);

    juce::MouseEvent mouseOn(juce::Component& target, juce::Point<float> at, juce::Point<float> downAt, juce::ModifierKeys mods, bool dragged)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, downAt, now, 1, dragged);
    }

    /** A left click at a board point as JUCE hands it out: the component there gets it first, then the board, which
        listens to every child (Board::addMouseListener). Returns what was under the point. */
    juce::Component* clickAt(Board& board, juce::Point<int> at)
    {
        juce::Component::SafePointer<juce::Component> target(board.getComponentAt(at));
        if (target == nullptr || target.getComponent() == &board)
            return target.getComponent();
        const auto local = target->getLocalPoint(&board, at).toFloat();
        const auto down = mouseOn(*target, local, local, leftButton, false);
        target->mouseDown(down);
        if (target != nullptr)
            board.mouseDown(down);
        if (target != nullptr)
        {
            const auto up = mouseOn(*target, local, local, leftButton, false);
            target->mouseUp(up);
            if (target != nullptr)
                board.mouseUp(up);
        }
        return target.getComponent();
    }

    /** A press on `part` at `from` (its own coordinates), moved through `path` (board points), let go at the last; each
        event to the part first, then to the board. */
    void pressMoveRelease(Board& board, juce::Component& part, juce::Point<float> from, const std::vector<juce::Point<float>>& path,
                          const std::function<void()>& beforeRelease = nullptr)
    {
        juce::Component::SafePointer<juce::Component> safe(&part);
        const auto down = mouseOn(part, from, from, leftButton, false);
        part.mouseDown(down);
        board.mouseDown(down);
        juce::Point<float> last = from;
        for (const auto& p : path)
        {
            if (safe == nullptr)
                return;
            last = part.getLocalPoint(&board, p);
            const auto e = mouseOn(part, last, from, leftButton, true);
            part.mouseDrag(e);
            board.mouseDrag(e);
        }
        if (beforeRelease)
            beforeRelease();
        if (safe == nullptr)
            return;
        const auto up = mouseOn(part, last, from, leftButton, ! path.empty());
        part.mouseUp(up);
        board.mouseUp(up);
    }

    /** The shown knob of a card (or its opened card) that holds `id`; empty with none. */
    juce::String knobHolding(Board& board, const juce::String& card, const juce::String& id)
    {
        for (int k = 1; k <= 20; ++k)
        {
            const auto name = card + ".knob." + juce::String(k);
            if (parameterOf(board, name) == id && shownOn(board.map().find(name), &board))
                return name;
        }
        return {};
    }
}
}

// ---- Pick mode by the MCP's clicks ---------------------------------------------------------------------------------

class LayoutPinsPickModeTests final : public juce::UnitTest
{
public:
    LayoutPinsPickModeTests() : juce::UnitTest("Layout (0.11.0 b3): pick mode from a free place (q1 A)", "Interface") {}

    void runTest() override
    {
        using namespace pins;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor on the typical sound, knob 3 free, the lid closed with the Pinned strip");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        auto& view = synth.getViewState();
        typical(synth);
        freeKnob(synth, 3);
        panel.frameNow();
        expect(model.knobKind(3) == Kind::free, "knob 3 free");
        // 0.32.0 (D647): Play and Editor are a pair; Play on hides the Editor (a click on the lit Editor keeps it)
        (void) panel.clickForMcp("view.play");
        showPinned(panel, synth);
        expect(! view.lidOpen, "the lid closed");
        expect(shownOn(map.find("macro.3.pick"), &board), "macro.3.pick shows on the free place");

        beginTest("A click starts pick mode: the lid opens, the Pinned strip shows the place lit, the settings marked (knobs dashed, WP36)");
        expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"), "macro.3.pick clicked");
        panel.frameNow();
        expect(view.lidOpen, "the lid opened");
        expect(view.macrosShown(), "the Pinned strip shows (the lit place in view)");
        const auto line = pickLine(panel);
        logMessage(line);
        expect(line.startsWith("pick mode: knob 3 (Esc cancels), "), "read_screen's pick mode line: " + line);
        const int ringed = line.fromFirstOccurrenceOf("(Esc cancels), ", false, false).getIntValue();
        expect(line.contains(" settings ringed"), "it counts the ringed settings: " + line);
        expect(ringed >= 10, "every pinnable setting on screen ringed: " + juce::String(ringed));
        expect(line.contains("card.A.P1.knob.1"), "the Ladder's Cutoff among them: " + line);
        expect(! line.contains("macro.1") && ! line.contains("macro.2"), "the eight themselves never ringed: " + line);

        beginTest("Layer tabs, the lid button and bigger arrows work during the mode and keep it");
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(view.tab, 1, "layer B in view");
        expect(pickLine(panel).isNotEmpty(), "still picking after the tab");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        // 0.32.0 (D647): the Editor hidden by Play, the pair's other button; shown again by the Editor's ("lid")
        expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        panel.frameNow();
        expect(! view.lidOpen && pickLine(panel).isNotEmpty(), "the lid closed, still picking: " + pickLine(panel));
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(view.lidOpen && pickLine(panel).isNotEmpty(), "the lid open again, still picking");
        // 0.32.0 (D647): the › widens the card first and opens its full view once the row has no room for it
        for (int i = 0; i < 6 && board.rack().unfolded().source() == nullptr; ++i)
        {
            expect(panel.clickForMcp("card.A.G2.grow").startsWith("Clicked"), "VA 2's bigger arrow");
            panel.frameNow();
            expect(pickLine(panel).isNotEmpty(), "still picking after VA 2's bigger arrow");
        }
        expect(board.rack().unfolded().source() != nullptr, "VA 2 opened");
        expect(pickLine(panel).isNotEmpty(), "still picking with the card opened");

        beginTest("A hidden setting reached through its bigger arrow and pinned: one undo step, the notice, the mode over");
        const auto fineName = knobHolding(board, "card.A.G2.opened", "pA.g2.fine");
        expect(fineName.isNotEmpty(), "Fine on the opened card");
        if (fineName.isNotEmpty())
        {
            expect(panel.clickForMcp(fineName).startsWith("Clicked"), "Fine clicked: " + fineName);
            panel.frameNow();
            expectEquals(synth.pinOf(2).parameterId, juce::String("pA.g2.fine"), "Fine pinned to knob 3");
            expect(saidOn(panel, synth).contains("Fine pinned to knob 3"), "the notice: " + saidOn(panel, synth));
            expect(pickLine(panel).isEmpty(), "the mode over");
            expect(synth.canUndo() && synth.getUndoLabel().contains("to knob 3"), "one undo step: " + synth.getUndoLabel());
            expect(synth.undo(), "undone");
            panel.frameNow();
            expect(synth.pinOf(2).empty() && model.knobKind(3) == Kind::free, "knob 3 free again");
        }
        board.rack().closeAll();
        panel.frameNow();

        beginTest("A click on the Cutoff pins it; its value does not move");
        auto* cutoff = knobNamed(board, "card.A.P1.knob.1");
        expect(cutoff != nullptr && cutoff->parameter() != nullptr, "the Cutoff");
        if (cutoff != nullptr && cutoff->parameter() != nullptr)
        {
            const auto id = cutoff->parameter()->getParameterID();
            const float before = cutoff->parameter()->getValue();
            expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
            expect(pickLine(panel).isNotEmpty(), "picking");
            expect(panel.clickForMcp("card.A.P1.knob.1").startsWith("Clicked"), "the Cutoff clicked");
            panel.frameNow();
            expectEquals(synth.pinOf(2).parameterId, id, "the Cutoff on knob 3");
            expectWithinAbsoluteError(cutoff->parameter()->getValue(), before, 1.0e-6f, "its value kept");
            expect(saidOn(panel, synth).contains(cutoff->name + " pinned to knob 3"), "the notice: " + saidOn(panel, synth));
            expect(pickLine(panel).isEmpty(), "the mode over");
            expect(shownOn(map.find("macro.3.pick"), &board) == false, "knob 3 no longer free: no \"+\"");
            synth.unpinKnob(2);
            panel.frameNow();
        }

        beginTest("Escape ends it, nothing pinned; a second click on the lit place ends it; any other click ends it");
        expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
        expect(pickLine(panel).isNotEmpty(), "picking");
        logMessage("Escape: " + panel.clickForMcp("escape"));
        panel.frameNow();
        expect(pickLine(panel).isEmpty() && synth.pinOf(2).empty(), "Escape: over, nothing pinned");
        expect(dashedKnobs(board, Knob::dashPick).empty(), "no knob's track left dashed (WP36)");
        expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
        expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
        panel.frameNow();
        expect(pickLine(panel).isEmpty() && synth.pinOf(2).empty(), "a second click on the place: over");
        expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
        (void) panel.clickForMcp("chain.A.G1");
        panel.frameNow();
        expect(pickLine(panel).isEmpty() && synth.pinOf(2).empty(), "a click on a chip: over");

        beginTest("A click on what cannot be pinned says why (4000 ms) and ends it");
        expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
        (void) panel.clickForMcp("card.A.G1.type");
        panel.frameNow();
        expect(saidOn(panel, synth).contains("Knob 3: Type can't be pinned"), "the words: " + saidOn(panel, synth));
        expect(pickLine(panel).isEmpty() && synth.pinOf(2).empty(), "over, nothing pinned");
        board.menu().close(0);

        beginTest("Escape closes pick mode first: an opened card stays");
        expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
        // 0.32.0 (D647): the › widens first, its full view once the row has no room
        for (int i = 0; i < 6 && board.rack().unfolded().source() == nullptr; ++i)
        {
            expect(panel.clickForMcp("card.A.G1.grow").startsWith("Clicked"));
            panel.frameNow();
        }
        expect(board.rack().unfolded().source() != nullptr && pickLine(panel).isNotEmpty(), "a card opened while picking");
        expect(o.editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape taken");
        panel.frameNow();
        expect(pickLine(panel).isEmpty(), "pick mode over");
        expect(board.rack().unfolded().source() != nullptr, "the opened card stays");
        expect(o.editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape again");
        expect(board.rack().unfolded().source() == nullptr, "then the card");

        // 0.14.0 (WP40, D566): no defaults on 5 to 8: a free 5 to 8 is empty and acts as 1 to 4, its ring starts pick mode
        beginTest("Knobs 5 to 8 free have no default; each acts as 1 to 4 (WP40)");
        freeKnob(synth, 5);
        freeKnob(synth, 8);
        panel.frameNow();
        expect(model.knobKind(5) == Kind::free && synth.knobTarget(4) == nullptr, "knob 5 free, moving nothing");
        expect(shownOn(map.find("macro.5.pick"), &board), "knob 5's ring");
        expect(panel.clickForMcp("macro.5.menu").startsWith("Clicked") && board.menu().showing(), "its menu stays");
        board.menu().close(0);
        panel.frameNow();
        expect(model.knobKind(8) == Kind::free && synth.knobTarget(7) == nullptr, "knob 8 free, moving nothing");
        expect(shownOn(map.find("macro.8.pick"), &board), "knob 8's \"+\"");
        expect(panel.clickForMcp("macro.8.pick").startsWith("Clicked"));
        expect(pickLine(panel).startsWith("pick mode: knob 8 (Esc cancels), "), "pick mode for knob 8: " + pickLine(panel));
        expect(panel.clickForMcp("card.A.P1.knob.1").startsWith("Clicked"));
        panel.frameNow();
        expect(cutoff != nullptr && cutoff->parameter() != nullptr && synth.pinOf(7).parameterId == cutoff->parameter()->getParameterID(),
               "the Cutoff on knob 8");
    }
};

static LayoutPinsPickModeTests layoutPinsPickModeTests;

// ---- Pick mode by the mouse; the lit place's colours; MIDI learn ---------------------------------------------------

class LayoutPinsPickMouseTests final : public juce::UnitTest
{
public:
    LayoutPinsPickMouseTests() : juce::UnitTest("Layout (0.11.0 b3): pick mode by the mouse, its lit place, and MIDI learn", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        using namespace pins;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        typical(synth);
        freeKnob(synth, 3);
        showPinned(panel, synth);

        beginTest("A press on the \"+\" that moves 3 px and is let go is a click: pick mode");
        auto* spot = map.find("macro.3.pick");
        expect(spot != nullptr && shownOn(spot, &board), "the free place");
        if (spot != nullptr)
        {
            const auto from = spot->getLocalBounds().getCentre().toFloat();
            pressMoveRelease(board, *spot, from, { board.getLocalPoint(spot, from.translated(3.0f, 0.0f)) });
            panel.frameNow();
            expect(! board.rack().dragOn(), "no drag under 5 px");
            expect(pickLine(panel).startsWith("pick mode: knob 3"), "picking: " + pickLine(panel));
        }

        beginTest("A mouse click on the Cutoff, as JUCE hands it out, pins it and does not turn it");
        auto* cutoff = knobNamed(board, "card.A.P1.knob.1");
        expect(cutoff != nullptr && cutoff->parameter() != nullptr);
        if (cutoff != nullptr && cutoff->parameter() != nullptr)
        {
            const float before = cutoff->parameter()->getValue();
            const auto hit = clickAt(board, centreOf(board, *cutoff).roundToInt());
            logMessage("pressed on " + (hit != nullptr ? map.nameOf(*hit) + " (" + hit->getName() + ")" : juce::String("nothing")));
            panel.frameNow();
            expectEquals(synth.pinOf(2).parameterId, cutoff->parameter()->getParameterID(), "pinned by the mouse");
            expectWithinAbsoluteError(cutoff->parameter()->getValue(), before, 1.0e-6f, "its value kept");
            expect(pickLine(panel).isEmpty(), "the mode over");
            expect(synth.canUndo() && synth.getUndoLabel().contains("to knob 3"), "one undo step: " + synth.getUndoLabel());
            synth.unpinKnob(2);
            panel.frameNow();
        }

        beginTest("A mouse click on a layer tab keeps the mode; a click on the panel's empty ground ends it");
        if (shownOn(map.find("macro.3.pick"), &board))
        {
            (void) clickAt(board, areaOf(board, "macro.3.pick").getCentre());
            panel.frameNow();
            expect(pickLine(panel).isNotEmpty(), "picking after a mouse click on the place");
            (void) clickAt(board, areaOf(board, "tab.layerB").getCentre());
            panel.frameNow();
            expect(synth.getViewState().tab == 1 && pickLine(panel).isNotEmpty(), "layer B in view, still picking");
            (void) clickAt(board, areaOf(board, "tab.layerA").getCentre());
            panel.frameNow();
            expect(pickLine(panel).isNotEmpty(), "back on A, still picking");
            (void) clickAt(board, areaOf(board, "chain.A.G1").getCentre());
            panel.frameNow();
            expect(pickLine(panel).isEmpty() && synth.pinOf(2).empty(), "a click on a chip ends it, nothing pinned");
        }

        beginTest("A right-click on the free place: its menu, as before");
        if (spot != nullptr && shownOn(spot, &board))
        {
            const auto at = spot->getLocalBounds().getCentre().toFloat();
            spot->mouseDown(mouseOn(*spot, at, at, rightButton, false));
            spot->mouseUp(mouseOn(*spot, at, at, rightButton, false));
            panel.frameNow();
            expect(board.menu().showing(), "knob 3's menu");
            expect(pickLine(panel).isEmpty(), "no pick mode");
            board.menu().close(0);
        }

        beginTest("Pick mode cancels a waiting MIDI learn, and MIDI learn ends pick mode");
        if (cutoff != nullptr)
        {
            expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
            expect(panel.clickForMcp("card.A.P1.knob.1.menu.MIDI learn").startsWith("Clicked"));
            panel.frameNow();
            expect(cutoff->learning(), "MIDI learn waits");
            expect(panel.clickForMcp("macro.3.pick").startsWith("Clicked"));
            panel.frameNow();
            expect(! cutoff->learning(), "pick mode cancelled the learn");
            expect(pickLine(panel).isNotEmpty(), "picking");
            expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
            (void) panel.clickForMcp("card.A.P1.knob.1.menu.MIDI learn");
            panel.frameNow();
            expect(pickLine(panel).isEmpty(), "MIDI learn ended pick mode");
            expect(synth.pinOf(2).empty(), "nothing pinned");
            (void) panel.clickForMcp("escape");
            panel.frameNow();
        }
    }
};

static LayoutPinsPickMouseTests layoutPinsPickMouseTests;

// ---- The drag from a free place (q1 C) ----------------------------------------------------------------------------

class LayoutPinsDragTests final : public juce::UnitTest
{
public:
    LayoutPinsDragTests() : juce::UnitTest("Layout (0.11.0 b3): a free place dragged onto a setting (q1 C)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        using namespace pins;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        auto& model = synth.getInterfaceModel();
        typical(synth);
        freeKnob(synth, 3);
        showPinned(panel, synth);
        auto* cutoff = knobNamed(board, "card.A.P1.knob.1");
        expect(cutoff != nullptr && cutoff->parameter() != nullptr, "the Cutoff");
        if (cutoff == nullptr || cutoff->parameter() == nullptr)
            return;
        const auto cutoffId = cutoff->parameter()->getParameterID();
        const auto cutoffAt = centreOf(board, *cutoff);

        beginTest("In the air over the Cutoff: the ghost \"Knob 3\" as the macro's, the dotted line from the place, the Cutoff's track dashed");
        const auto air = panel.dragForMcp("macro.3", "card.A.P1.knob.1", false);
        logMessage(air);
        expect(air.startsWith("In the air"), "the drag tool takes knob 3's free place: " + air);
        panel.frameNow();
        auto& layer = rack.dragLayer();
        expect(rack.dragOn() && layer.on(), "a drag on");
        // WP36: a knob under the pointer dashes its own empty track (dashDrag), no ring on the drag's layer
        expect(layer.litParts().empty(), "no ring lit on the drag's layer");
        {
            const auto dashed = dashedKnobs(board, Knob::dashDrag);
            expectEquals(static_cast<int>(dashed.size()), 1, "only the setting under the pointer dashed");
            expect(! dashed.empty() && dashed[0] == cutoff, "the Cutoff's empty track");
            expect(rack.litNames().contains("card.A.P1.knob.1"), "named lit: " + rack.litNames().joinIntoString(", "));
        }
        expect(saidOn(panel, synth).contains("Knob 3"), "the hint line names the knob: " + saidOn(panel, synth));
        logMessage("Escape: " + panel.clickForMcp("escape"));
        panel.frameNow();
        expect(! rack.dragOn() && synth.pinOf(2).empty(), "Escape: put back, nothing pinned");
        expect(dashedKnobs(board, Knob::dashDrag).empty(), "Escape: no track left dashed");

        beginTest("Over nothing pinnable nothing lights; let go there, nothing happens");
        (void) panel.dragForMcp("macro.3", "nothing", false);
        expect(rack.dragOn() && rack.dragLayer().litParts().empty() && dashedKnobs(board, Knob::dashDrag).empty(),
               "nothing lit or dashed over the top strip's empty corner");
        (void) panel.clickForMcp("escape");
        const auto none = panel.dragForMcp("macro.3", "nothing");
        panel.frameNow();
        logMessage(none);
        expect(synth.pinOf(2).empty() && model.knobKind(3) == Kind::free, "dropped on nothing: knob 3 still free");

        beginTest("Let go on the Cutoff: it is pinned, one undo step");
        const auto dropped = panel.dragForMcp("macro.3", "card.A.P1.knob.1");
        logMessage(dropped);
        panel.frameNow();
        expectEquals(synth.pinOf(2).parameterId, cutoffId, "the Cutoff on knob 3");
        expect(saidOn(panel, synth).contains(cutoff->name + " pinned to knob 3") || dropped.contains(cutoff->name + " pinned to knob 3"),
               "the notice: " + saidOn(panel, synth));
        expect(synth.canUndo() && synth.getUndoLabel().contains("to knob 3"), "one undo step: " + synth.getUndoLabel());
        expect(synth.undo(), "undone");
        panel.frameNow();
        expect(model.knobKind(3) == Kind::free, "knob 3 free again");

        beginTest("The mouse: a press on the \"+\" that moves 5 px drags; let go on the Cutoff pins it");
        auto* spot = map.find("macro.3.pick");
        expect(spot != nullptr && shownOn(spot, &board), "the free place");
        if (spot != nullptr)
        {
            const auto from = spot->getLocalBounds().getCentre().toFloat();
            bool draggedAt3 = true, draggedOver = false, litIsCutoff = false;
            int lit = -1;
            pressMoveRelease(board, *spot, from, { board.getLocalPoint(spot, from.translated(3.0f, 0.0f)) },
                             [&] { draggedAt3 = rack.dragOn(); });
            panel.frameNow();
            expect(! draggedAt3, "3 px: no drag");
            (void) panel.clickForMcp("escape"); // the 3 px press was a click: pick mode, ended
            pressMoveRelease(board, *spot, from, { board.getLocalPoint(spot, from.translated(6.0f, 0.0f)), cutoffAt },
                             [&]
                             {
                                 draggedOver = rack.dragOn();
                                 // WP36: the Cutoff dashes its empty track (was: one ring on the drag's layer)
                                 const auto dashed = dashedKnobs(board, Knob::dashDrag);
                                 lit = static_cast<int>(dashed.size()) + static_cast<int>(rack.dragLayer().litParts().size());
                                 litIsCutoff = dashed.size() == 1 && dashed[0] == cutoff;
                             });
            panel.frameNow();
            expect(draggedOver, "a drag after 5 px");
            expectEquals(lit, 1, "the Cutoff alone marked under the pointer");
            expect(litIsCutoff, "the Cutoff's empty track dashed");
            expectEquals(synth.pinOf(2).parameterId, cutoffId, "pinned by the mouse's drag");
            expect(! rack.dragOn(), "the drag over");
            synth.unpinKnob(2);
            panel.frameNow();

            beginTest("The mouse: Escape during the drag puts it back; the release pins nothing");
            if (auto* again = map.find("macro.3.pick"))
            {
                pressMoveRelease(board, *again, from, { board.getLocalPoint(again, from.translated(6.0f, 0.0f)), cutoffAt },
                                 [&] { expect(o.editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape taken"); });
                panel.frameNow();
                expect(synth.pinOf(2).empty(), "nothing pinned after Escape");
                expect(! rack.dragOn(), "nothing in the air");
            }
        }

        beginTest("A macro's grip drag keeps its meaning: a modulation, no pin");
        {
            auto& routings = synth.getModRoutings();
            if (model.knobKind(2) != Kind::macro)
                (void) routings.add(0, static_cast<int>(coolsynth::synth::v3::macroSource(1)), "pA.g1.pan", 0.3f);
            panel.frameNow();
            expect(model.knobKind(2) == Kind::macro, "knob 2 a macro");
            const auto pinsBefore = synth.pins();
            const auto said = panel.dragForMcp("macro.2.name", "card.A.P1.knob.1");
            logMessage(said);
            panel.frameNow();
            expect(synth.pins() == pinsBefore, "no pin made");
            expect(routings.reach(0, static_cast<int>(coolsynth::synth::v3::macroSource(1)), cutoffId) == coolsynth::ui::ModRoutings::Reach::already,
                   "macro 2 modulates the Cutoff");
        }
    }
};

static LayoutPinsDragTests layoutPinsDragTests;
