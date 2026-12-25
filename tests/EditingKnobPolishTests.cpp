// The editing review's bundle 6 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md, "Polish"): how a knob
// is worked. A double-click means reset all over a knob (its number typed no more, Ctrl-click types); a typed text that
// says no value is refused with words and the box stays open, on every typing place; a locked knob shows its value
// beside its padlock; BALANCE, DETUNE and SPREAD take the knob grammar: the knob menu with Lock and MIDI learn, a
// knob's wheel, typing, a bar's look. Group "Interface". The processors and the editor live on the heap (MSVC Debug
// frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "midi/ControllerSetup.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Announcer.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Text.h"
#include "ui/kit/TopCard.h"

#if JUCE_MSVC
 #define POLISH_TEST_APART __declspec(noinline)
#else
 #define POLISH_TEST_APART
#endif

namespace
{
    namespace sv3 = coolsynth::synth::v3;
    namespace pv = coolsynth::parameters::v3;
    namespace kit = coolsynth::kit;
    using coolsynth::controls::Knob;
    using coolsynth::controls::SettingControl;
    using coolsynth::ui::RoutingRow;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    int src(sv3::ModSource s) { return static_cast<int>(s); }

    struct Open
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The editor on Supersaw with the lid open on layer A; null when it is no panel. */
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

    juce::MouseEvent mouseOn(juce::Component& c, juce::Point<float> p, juce::ModifierKeys mods = {}, int clicks = 1)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p, now, clicks, false);
    }

    /** A name's line in the map, as read_screen prints it after "name: "; empty when the name is not there. */
    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    /** The typing box a control opened: a text box among its own children or its parent's, visible. */
    juce::TextEditor* typingBoxOf(juce::Component& c)
    {
        for (auto* in : { &c, c.getParentComponent() })
            if (in != nullptr)
                for (auto* child : in->getChildren())
                    if (auto* box = dynamic_cast<juce::TextEditor*>(child); box != nullptr && box->isVisible())
                        return box;
        return nullptr;
    }

    const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));
}

class EditingKnobPolishTests final : public juce::UnitTest
{
public:
    EditingKnobPolishTests() : juce::UnitTest("Editing (WP15 bundle 6): a knob's double-click, a refused value, the value beside the padlock, the layer settings", "Interface") {}

    POLISH_TEST_APART void doubleClickResets()
    {
        beginTest("A double-click resets all over a knob, on its number too; Ctrl-click types; the menu and the knob's box stay");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& map = board.map();
        auto& menu = board.menu();
        for (const auto* nameText : { "card.A.P2.knob.1", "macro.1" })
        {
            auto* k = dynamic_cast<Knob*>(map.find(nameText));
            expect(k != nullptr && k->parameter() != nullptr, nameText);
            if (k == nullptr || k->parameter() == nullptr)
                continue;
            auto& p = *k->parameter();
            const float start = p.getDefaultValue();
            const float away = start < 0.5f ? start + 0.3f : start - 0.3f;
            k->setFromOutside(away);
            k->mouseDoubleClick(mouseOn(*k, k->numberArea().getCentre(), juce::ModifierKeys::leftButtonModifier, 2));
            expect(! k->typing(), juce::String(nameText) + ": a double-click on its number opens no typing box");
            expectWithinAbsoluteError(p.getValue(), start, 1.0e-4f, juce::String(nameText) + ": a double-click on its number resets");
            k->setFromOutside(away);
            k->mouseDoubleClick(mouseOn(*k, k->centre(), juce::ModifierKeys::leftButtonModifier, 2));
            expectWithinAbsoluteError(p.getValue(), start, 1.0e-4f, juce::String(nameText) + ": on its body as before");

            // Ctrl-click (Cmd-click on a Mac): its typing box, nothing moved
            const float before = p.getValue();
            k->mouseDown(mouseOn(*k, k->centre(), juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier)));
            k->mouseUp(mouseOn(*k, k->centre(), juce::ModifierKeys::commandModifier));
            expect(k->typing(), juce::String(nameText) + ": Ctrl-click opens its typing box");
            expectEquals(p.getValue(), before, "nothing moved");
            if (auto* box = k->typingEditor(); box != nullptr && box->onEscapeKey)
                box->onEscapeKey();
            expect(! k->typing());

            // the menu: Reset and Enter value… stay, Enter value… names Ctrl-click
            k->onMenu();
            expect(menu.showing(), "its menu");
            bool reset = false, enter = false;
            for (const auto& r : menu.rows())
            {
                reset = reset || (r.text == "Reset" && r.right == "Double-click");
                enter = enter || (r.text == "Enter value" + ellipsis && (r.right == "Ctrl-click" || r.right == "Cmd-click"));
            }
            expect(reset && enter, "Reset with Double-click, Enter value with Ctrl-click at their right");
            menu.close();
        }
        // the knob's box from its name is still its name's click
        expect(o.panel->clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"));
        o.panel->frameNow();
        expect(board.rack().box().isOpen(), "the knob's box opens from its name");
        (void) o.panel->clickForMcp("escape");
        o.editor.reset();
    }

    /** Types `text` into the box `open` opened on `c` and presses Return; true when the box is still open after. */
    bool typeAndReturn(juce::Component& c, const std::function<void()>& open, const juce::String& text)
    {
        open();
        auto* box = typingBoxOf(c);
        expect(box != nullptr, "a typing box");
        if (box == nullptr)
            return false;
        box->setText(text, false);
        if (box->onReturnKey)
            box->onReturnKey();
        return typingBoxOf(c) != nullptr;
    }

    void closeTyping(juce::Component& c)
    {
        if (auto* box = typingBoxOf(c); box != nullptr && box->onEscapeKey)
            box->onEscapeKey();
    }

    POLISH_TEST_APART void refusedValues()
    {
        beginTest("A typed text that says no value is refused with words, said as a refusal; the box stays open, the value stays");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& map = board.map();
        // card knobs, a macro and Volume
        for (const auto* nameText : { "card.A.P2.knob.1", "card.A.G1.knob.1", "macro.1", "volume" })
        {
            auto* k = dynamic_cast<Knob*>(map.find(nameText));
            expect(k != nullptr && k->parameter() != nullptr, nameText);
            if (k == nullptr || k->parameter() == nullptr)
                continue;
            const float before = k->value();
            const auto text = k->valueText();
            const bool open = typeAndReturn(*k, [k] { k->startTyping(); }, "abc");
            expect(open, juce::String(nameText) + ": the box stays open");
            expectEquals(k->value(), before, juce::String(nameText) + ": nothing set");
            expectEquals(k->valueText(), text);
            o.panel->frameNow();
            const auto says = board.hintLine().says();
            expect(says.contains("\"abc\" is not a value"), juce::String(nameText) + ": the hint line says so: " + says);
            closeTyping(*k);
            expect(! k->typing(), "Escape closes it, the old value kept");
            expectEquals(k->value(), before);
        }
        // the refusal said over what is being said (important)
        bool said = false;
        for (const auto& line : board.announcer().recent(8))
            said = said || line.contains("is not a value");
        expect(said, "said: " + board.announcer().recent(8).joinIntoString(" | "));
        if (auto* k = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1")))
        {
            // a value that reads still sets, and closes the box
            expect(! typeAndReturn(*k, [k] { k->startTyping(); }, k->parameter()->getText(0.25f, 64)), "a value read: the box closes");
            expectWithinAbsoluteError(k->value(), 0.25f, 0.02f, "and it is set");
        }

        // the Matrix: its list's bar and its grid's knob
        auto& routings = o.synth->getModRoutings();
        auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1"));
        const auto cutoffId = cutoff != nullptr && cutoff->parameter() != nullptr ? cutoff->parameter()->getParameterID() : juce::String();
        if (routings.movers(cutoffId).empty())
            (void) routings.add(0, src(sv3::ModSource::lfo1), cutoffId, 0.25f);
        expect(o.panel->clickForMcp("tab.matrix").startsWith("Clicked"));
        (void) o.panel->clickForMcp("matrix.list");
        o.panel->frameNow();
        if (auto* bar = map.find("matrix.row.1.amount"))
        {
            auto* amount = dynamic_cast<SettingControl*>(bar);
            juce::ignoreUnused(amount);
            const auto before = lineOf(map, "matrix.row.1.amount");
            const bool open = typeAndReturn(*bar, [bar] { (void) bar->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)); }, "abc");
            expect(open, "the list's bar: the box stays open");
            o.panel->frameNow();
            expect(board.hintLine().says().contains("\"abc\" is not a value"), "the list's bar: " + board.hintLine().says());
            expectEquals(lineOf(map, "matrix.row.1.amount"), before, "nothing set");
            closeTyping(*bar);
        }
        else
            expect(false, "matrix.row.1.amount");
        (void) o.panel->clickForMcp("matrix.grid");
        o.panel->frameNow();
        Knob* cell = nullptr;
        for (const auto& e : map.all())
            if (auto* k = dynamic_cast<Knob*>(e.component); cell == nullptr && k != nullptr && e.name.startsWith("matrix.cell.") && k->parameter() != nullptr)
                cell = k;
        expect(cell != nullptr, "a grid knob");
        if (cell != nullptr)
        {
            const float before = cell->value();
            const bool open = typeAndReturn(*cell, [cell] { cell->startTyping(); }, "abc");
            expect(open, "the grid's knob: the box stays open");
            expectEquals(cell->value(), before, "the grid's knob: nothing set (it went to 0 %)");
            o.panel->frameNow();
            expect(board.hintLine().says().contains("\"abc\" is not a value"), "the grid's knob: " + board.hintLine().says());
            closeTyping(*cell);
        }
        (void) o.panel->clickForMcp("matrix.list");
        (void) o.panel->clickForMcp("tab.layerA");
        (void) o.panel->clickForMcp("view.synth"); // 0.35.1: a layer tab keeps the Matrix open; Synth shows the cards again
        o.panel->frameNow();
        // the Layers card's Balance, typed (0.34.0: Detune and Spread are past its four knobs)
        for (const auto* nameText : { "tab.balance" })
        {
            auto* c = map.find(nameText);
            auto* control = dynamic_cast<SettingControl*>(c);
            expect(c != nullptr && control != nullptr && control->canType(), juce::String(nameText) + " types");
            if (c == nullptr || control == nullptr || ! control->canType())
                continue;
            const float before = control->parameter()->getValue();
            const bool open = typeAndReturn(*c, [control] { control->startTyping(); }, "abc");
            expect(open, juce::String(nameText) + ": the box stays open");
            expectEquals(control->parameter()->getValue(), before, juce::String(nameText) + ": nothing set");
            o.panel->frameNow();
            expect(board.hintLine().says().contains("\"abc\" is not a value"), juce::String(nameText) + ": " + board.hintLine().says());
            closeTyping(*c);
        }
        o.editor.reset();
    }

    void runTest() override
    {
        doubleClickResets();
        refusedValues();
    }
};

static EditingKnobPolishTests editingKnobPolishTests;
