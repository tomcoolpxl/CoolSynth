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

    /** What a control's own paint draws, as the kit notes it. */
    std::vector<kit::DrawnPart> drawnBy(juce::Component& c)
    {
        std::vector<kit::DrawnPart> parts;
        juce::Image image(juce::Image::ARGB, juce::jmax(1, c.getWidth()), juce::jmax(1, c.getHeight()), true);
        juce::Graphics g(image);
        kit::listDrawnParts(&parts);
        c.paint(g);
        kit::listDrawnParts(nullptr);
        return parts;
    }

    std::vector<kit::DrawnPart> ofKind(const std::vector<kit::DrawnPart>& parts, const juce::String& kind)
    {
        std::vector<kit::DrawnPart> out;
        for (const auto& p : parts)
            if (p.kind == kind)
                out.push_back(p);
        return out;
    }

    /** A part of the board pictured at 200 %, both looks, as panel-<name>.png and panel-<name>-ice.png. */
    bool picture(coolsynth::panel::Board& board, PanelEditor& panel, juce::Rectangle<int> area, const juce::String& name, const std::function<void()>& before = {})
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        bool ok = true;
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            if (before)
                before();
            auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 2.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 1 ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            ok = juce::PNGImageFormat().writeImageToStream(image, out) && ok;
        }
        board.setSkin(0, true);
        panel.frameNow();
        return ok;
    }

    juce::Rectangle<int> onBoard(coolsynth::panel::Board& board, juce::Component& c) { return board.getLocalArea(&c, c.getLocalBounds()); }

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
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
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
            expect(k->hint(true).contains(dot + "double-click: reset") && ! k->hint(true).contains("type a value"), "its number's hint: " + k->hint(true));
            expect(k->hintAt(k->numberArea().getCentre()).contains("double-click: reset"), k->hintAt(k->numberArea().getCentre()));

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
            // the picture: the box open on the refused text, the hint line under it
            const bool open = typeAndReturn(*k, [k] { k->startTyping(); }, "abc");
            expect(open);
            o.panel->frameNow();
            auto area = onBoard(board, *k).expanded(20).getUnion(onBoard(board, board.hintLine()));
            expect(picture(board, *o.panel, area.withX(0).withWidth(board.getWidth() / 2), "typed-refused", [&] { if (k->typing() == false) (void) typeAndReturn(*k, [k] { k->startTyping(); }, "abc"); o.panel->frameNow(); }));
            closeTyping(*k);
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
        o.panel->frameNow();
        // the layer row's Balance, Detune and Spread, typed (see layerSettings for what they set)
        for (const auto* nameText : { "tab.balance", "tab.detune", "tab.spread" })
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

    POLISH_TEST_APART void lockedShowsValue()
    {
        beginTest("A locked knob shows its value whole on its line and its padlock on its cap, as a small knob's; the longest values measured");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& board = o.panel->board();
        auto& map = board.map();
        synth.clearLocks();
        for (const auto* nameText : { "card.A.P2.knob.1", "card.A.G1.knob.2", "macro.1", "glide" })
        {
            auto* k = dynamic_cast<Knob*>(map.find(nameText));
            expect(k != nullptr && k->parameter() != nullptr, nameText);
            if (k == nullptr || k->parameter() == nullptr)
                continue;
            synth.setLocked(k->parameter()->getParameterID(), true);
            o.panel->frameNow();
            expect(k->locked(), juce::String(nameText) + " locked");
            // 0.25.0 (D604): Glide is a top card's slider, its padlock on its handle (Knob::padlockArea), not on a cap
            const bool slider = k->placement.has_value() && k->placement->track.getWidth() > k->placement->track.getHeight();
            const auto lockAt = slider ? coolsynth::kit::topCard::sliderHandle(k->placement->track, k->value()).getCentre() : k->centre();
            const auto parts = drawnBy(*k);
            const auto locks = ofKind(parts, "padlock"), texts = ofKind(parts, "text");
            expect(locks.size() == 1, juce::String(nameText) + ": one padlock");
            bool value = false;
            for (const auto& t : texts)
                value = value || t.text == k->valueText();
            expect(value, juce::String(nameText) + ": its value lettered, \"" + k->valueText() + "\"");
            if (locks.size() == 1 && value)
            {
                const auto lock = locks.front().area;
                const auto line = k->numberArea();
                juce::Rectangle<float> at;
                for (const auto& t : texts)
                    if (t.text == k->valueText())
                        at = t.area;
                // the value where it stands unlocked, the whole of its line; the padlock on the cap's middle, off the line
                expect(at == line, juce::String(nameText) + ": the value on its whole line, as unlocked: " + at.toString() + " " + line.toString());
                expect(lock.getCentre().getDistanceFrom(lockAt) < 0.01f, juce::String(nameText) + (slider ? ": the padlock on the handle's middle " : ": the padlock on the cap's middle ") + lock.toString());
                expect(! lock.intersects(line), juce::String(nameText) + ": the padlock off the number's line");
                logMessage(juce::String(nameText) + ": the line " + line.toString() + ", the padlock " + lock.toString() + (slider ? " on the handle at " : " on the cap at ") + lockAt.toString()
                           + ", the value \"" + k->valueText() + "\"");
            }
            expect(lineOf(map, nameText).contains(slider ? "locked (a padlock on its handle)" : "locked (a padlock on its cap)"), lineOf(map, nameText));
            expect(k->hint().contains("locked"), k->hint());
        }
        // the longest values of every slot type's settings against the card knob's number line
        if (auto* k = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1")))
        {
            const float room = k->numberArea().getWidth();
            const auto font = Knob::numberFont();
            float widest = 0.0f;
            juce::String widestText;
            int tooLong = 0, values = 0, newlyCut = 0;
            float widestWhole = 0.0f;
            juce::String widestWholeText;
            auto measure = std::make_unique<SynthAudioProcessor>();
            juce::StringArray tables;
            for (auto* param : measure->getParameters())
            {
                auto* type = dynamic_cast<juce::AudioParameterChoice*>(param);
                if (type == nullptr || ! type->getParameterID().endsWith(".type"))
                    continue;
                const auto prefix = type->getParameterID().upToLastOccurrenceOf(".", false, false);
                if (dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(measure->getValueTreeState().getParameter(prefix + ".p1")) == nullptr)
                    continue;
                const auto key = type->choices.joinIntoString(",");
                if (tables.contains(key))
                    continue;
                tables.add(key);
                for (int t = 0; t < type->choices.size(); ++t)
                {
                    type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(t)));
                    for (int i = 1; i <= 12; ++i)
                        if (auto* g = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(measure->getValueTreeState().getParameter(prefix + ".p" + juce::String(i)));
                            g != nullptr && g->isUsedByCurrentType())
                            for (int s = 0; s <= 40; ++s)
                            {
                                const auto text = g->getText(static_cast<float>(s) / 40.0f, 1024);
                                const float w = kit::shapedWidth(font, text);
                                ++values;
                                if (w > widest)
                                {
                                    widest = w;
                                    widestText = type->choices[t] + " " + g->getName(64) + " \"" + text + "\"";
                                }
                                if (w + Knob::padlockWidth + Knob::padlockGap > room)
                                    ++tooLong;
                                if (w <= room && w + Knob::padlockWidth + Knob::padlockGap > room)
                                    ++newlyCut;
                                if (w <= room && w + Knob::padlockWidth + Knob::padlockGap > room && w > widestWhole)
                                {
                                    widestWhole = w;
                                    widestWholeText = text;
                                }
                            }
                }
            }
            logMessage("the card knob's number line " + juce::String(room, 1) + " wide; of " + juce::String(values) + " values over " + juce::String(tables.size())
                       + " tables the widest " + juce::String(widest, 1) + ", " + widestText + "; " + juce::String(tooLong)
                       + " would leave no room for a padlock beside them; " + juce::String(newlyCut)
                       + " of those fit whole unlocked (the widest " + juce::String(widestWhole, 1) + ", \"" + widestWholeText + "\")");
            expect(values > 1000, "measured");
            // the padlock beside the value (the first way built) would have cut every value counted above; on the cap it
            // cuts none: a locked knob's value has the line an unlocked one has
        }
        // the picture: the P2 card with Cutoff locked, both looks
        if (auto* k = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1")))
            expect(picture(board, *o.panel, onBoard(board, *k).expanded(70, 16), "lock-value"));
        synth.clearLocks();
        o.panel->frameNow();
        if (auto* k = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1")))
            expect(ofKind(drawnBy(*k), "padlock").empty(), "unlocked: no padlock");
        o.editor.reset();
    }

    POLISH_TEST_APART void layerSettings()
    {
        beginTest("BALANCE, DETUNE and SPREAD: the knob menu with Lock and MIDI learn, a knob's wheel, typing, a bar's look");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& board = o.panel->board();
        auto& map = board.map();
        auto& menu = board.menu();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        synth.clearLocks();
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        const char* const names[] { "tab.balance", "tab.detune", "tab.spread" };
        const char* const ids[] { pv::layerBalanceParameterId, pv::layerDetuneParameterId, pv::layerSpreadParameterId };
        for (int i = 0; i < 3; ++i)
        {
            const juce::String nameText(names[i]);
            auto* c = map.find(nameText);
            auto* p = synth.getValueTreeState().getParameter(ids[i]);
            expect(c != nullptr && p != nullptr, nameText);
            if (c == nullptr || p == nullptr)
                continue;
            // the knob menu, by its name and by a right click
            expect(o.panel->clickForMcp(nameText + ".menu").startsWith("Clicked"), nameText + ".menu");
            expect(menu.showing() && menu.spec().mapName == nameText + ".menu", nameText + ": its menu: " + menu.spec().mapName);
            juce::StringArray rows;
            for (const auto& r : menu.rows())
                rows.add(r.text);
            for (const auto& wanted : { juce::String("Reset"), "Enter value" + ellipsis, juce::String("MIDI learn"), juce::String("Lock through sound changes") })
                expect(rows.contains(wanted), nameText + ": " + wanted + " in " + rows.joinIntoString(" | "));
            menu.close();
            c->mouseDown(mouseOn(*c, c->getLocalBounds().getCentre().toFloat(), juce::ModifierKeys::rightButtonModifier));
            c->mouseUp(mouseOn(*c, c->getLocalBounds().getCentre().toFloat(), juce::ModifierKeys::rightButtonModifier));
            expect(menu.showing() && menu.spec().mapName == nameText + ".menu", nameText + ": a right click opens it");
            menu.close();
            expect(c->getHelpText().endsWith(dot + "double-click: reset" + dot + "right-click: menu"), c->getHelpText());

            // Reset from the menu
            if (auto* control = dynamic_cast<SettingControl*>(c))
            {
                p->setValueNotifyingHost(0.8f);
                o.panel->frameNow();
                expect(o.panel->clickForMcp(nameText + ".menu").startsWith("Clicked"));
                expect(o.panel->clickForMcp(nameText + ".menu.Reset").startsWith("Clicked"), nameText + ": Reset by name");
                expectWithinAbsoluteError(p->getValue(), p->getDefaultValue(), 1.0e-4f, nameText + ": reset");
            }

            // the wheel as a knob's: a smooth wheel's small deltas add up to one step, a notch is a step
            const float start = p->getValue();
            const juce::MouseWheelDetails smooth { 0.0f, 0.04f, false, true, false };
            for (int n = 0; n < 3; ++n)
                c->mouseWheelMove(mouseOn(*c, c->getLocalBounds().getCentre().toFloat()), smooth);
            o.panel->frameNow();
            expectWithinAbsoluteError(p->getValue(), juce::jmin(1.0f, start + Knob::wheelStep), 0.004f, nameText + ": three small smooth deltas, one step");
            const juce::MouseWheelDetails twoNotches { 0.0f, 2.0f * 0.234375f, false, false, false };
            const float before = p->getValue();
            c->mouseWheelMove(mouseOn(*c, c->getLocalBounds().getCentre().toFloat()), twoNotches);
           #if JUCE_WINDOWS
            expectWithinAbsoluteError(p->getValue(), juce::jmin(1.0f, before + 2.0f * Knob::wheelStep), 0.004f, nameText + ": two notches in one event, two steps");
           #else
            juce::ignoreUnused(before);
           #endif
            p->setValueNotifyingHost(p->getDefaultValue());
            o.panel->frameNow();

            // 0.25.0 (D604): a top card's slider (was WP29's dark well in the lid's tab row): its handle, no well, no bar
            const auto parts = drawnBy(*c);
            expect(ofKind(parts, "bar").empty() && ofKind(parts, "well").empty() && ofKind(parts, "thumb").size() == 1, nameText + ": drawn as a slider");
        }

        // typing: Detune 12, Balance "A 20", Spread 40
        const auto typed = [&](const char* nameText, const juce::String& text)
        {
            auto* c = map.find(nameText);
            auto* control = dynamic_cast<SettingControl*>(c);
            if (c == nullptr || control == nullptr || ! control->canType())
            {
                expect(false, juce::String(nameText) + " types");
                return juce::String();
            }
            control->startTyping();
            auto* box = typingBoxOf(*c);
            expect(box != nullptr, juce::String(nameText) + ": its box");
            if (box == nullptr)
                return juce::String();
            box->setText(text, false);
            box->onReturnKey();
            expect(typingBoxOf(*c) == nullptr, juce::String(nameText) + ": closed");
            o.panel->frameNow();
            return control->parameter()->getCurrentValueAsText();
        };
        expectEquals(typed("tab.detune", "12"), juce::String("12.0 ct"));
        expectEquals(typed("tab.balance", "A 20"), juce::String("A 20%"));
        expectEquals(typed("tab.balance", "B 35 %"), juce::String("B 35%"));
        expectEquals(typed("tab.balance", "-10"), juce::String("A 10%"), "a bare minus is A's side");
        expectEquals(typed("tab.balance", "A = B"), juce::String("A = B"));
        expectEquals(typed("tab.spread", "40"), juce::String("40%"));
        if (auto* c = map.find("tab.detune"))
        {
            (void) c->keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
            expect(typingBoxOf(*c) != nullptr, "Return types, as on a knob");
            closeTyping(*c);
        }

        // Lock through sound changes: kept over a load, the padlock drawn, the line says so
        const auto detuneId = juce::String(pv::layerDetuneParameterId);
        auto* detune = synth.getValueTreeState().getParameter(detuneId);
        expect(o.panel->clickForMcp("tab.detune.menu").startsWith("Clicked"));
        expect(o.panel->clickForMcp("tab.detune.menu.Lock through sound changes").startsWith("Clicked"), "Lock by name");
        o.panel->frameNow();
        expect(synth.isLocked(detuneId), "Detune locked");
        if (auto* c = map.find("tab.detune"))
        {
            expect(ofKind(drawnBy(*c), "padlock").size() == 1, "its padlock");
            expect(lineOf(map, "tab.detune").contains("locked"), lineOf(map, "tab.detune"));
            expect(c->getHelpText().contains(dot + "locked" + dot), c->getHelpText());
            expect(picture(board, *o.panel, onBoard(board, *map.find("tab.balance")).getUnion(onBoard(board, *c)).getUnion(onBoard(board, *map.find("tab.spread"))).expanded(8),
                           "layer-settings"));
        }
        const float kept = detune != nullptr ? detune->getValue() : 0.0f;
        synth.setCurrentProgram(juce::jmax(0, presetNamed("Bass Lead") >= 0 ? presetNamed("Bass Lead") : 1));
        o.panel->frameNow();
        expectWithinAbsoluteError(detune != nullptr ? detune->getValue() : -1.0f, kept, 1.0e-5f, "kept over a load");
        expect(o.panel->clickForMcp("tab.detune.menu").startsWith("Clicked"));
        bool unlock = false;
        for (const auto& r : menu.rows())
            unlock = unlock || r.text == "Unlock";
        expect(unlock, "Unlock while locked");
        if (auto* c = map.find("tab.detune"))
            expect(picture(board, *o.panel, onBoard(board, *c).getUnion(onBoard(board, menu)).expanded(8), "layer-settings-menu"));
        menu.close();
        synth.clearLocks();

        // MIDI learn: the setting's own mapping
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        expect(o.panel->clickForMcp("tab.spread.menu").startsWith("Clicked"));
        expect(o.panel->clickForMcp("tab.spread.menu.MIDI learn").startsWith("Clicked"));
        o.panel->frameNow();
        expect(board.hintLine().says().startsWith("MIDI learn Spread"), board.hintLine().says());
        coolsynth::midi::ControlId cc;
        cc.number = 23;
        for (int v : { 10, 30, 60, 40, 20 })
            setup.hear({ cc, v, false }, &synth.getControllerInput());
        setup.finishLearningNow();
        o.panel->frameNow();
        expect(setup.map().linkOf(pv::layerSpreadParameterId) != nullptr, "Spread learned CC 23: " + board.hintLine().says());
        setup.useForTesting({});
        o.editor.reset();
    }

    void runTest() override
    {
        doubleClickResets();
        refusedValues();
        lockedShowsValue();
        layerSettings();
    }
};

static EditingKnobPolishTests editingKnobPolishTests;
