// Package 12 (WP12, D451): the keys and screen readers. Group "Panel: keys and focus": the focus, its mark, buttons on
// the keys, the list's keys only from the editor itself, Tab and F6; and (bundle 2) every setting from the keys. No
// window: the KeyRouter sends keys as the window's peer does, focus::current() reads where the focus went, and the
// AccessTree reads the handlers as a screen reader gets them. The processor and the editor live on the heap (MSVC Debug
// frames), each part in its own function.

#include <memory>
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "interface/SlotClipboard.h"
#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/AccessTree.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeyRouter.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/Announcer.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/SoundList.h"
#include "parameters/v3/PartParameters.h"
#include "synth/v3/Modulation.h"
#include "presets/FactoryPresets.h"
#include "presets/MySounds.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define KEYS_TEST_APART __declspec(noinline)
#else
 #define KEYS_TEST_APART
#endif

namespace
{
    namespace focus = coolsynth::panel::focus;
    using coolsynth::panel::AccessTree;
    using coolsynth::panel::KeyRouter;

    int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** A processor on Supersaw with its panel, the lid closed and the keys shown. 0.25.0 (D604): the closed lid is the
        Editor view hidden with the Play view shown (its Arp, Chord and Voices lanes); the sound list is the popup
        openList() opens. */
    struct Rig
    {
        Rig()
        {
            coolsynth::midi::ControllerSetup::instance().useForTesting({});
            synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(presetIndex("Supersaw"));
            editor.reset(synth->createEditorAndMakeActive());
            panel = dynamic_cast<PanelEditor*>(editor.get());
            if (panel == nullptr)
                return;
            auto& view = synth->getViewState();
            view.lidOpen = false;
            view.playOpen = true;
            view.keysFolded = false;
            panel->board().viewChanged();
            panel->frameNow();
            keys = std::make_unique<KeyRouter>(*panel, [this] { return panel->pressMenuKey(); });
        }
        ~Rig()
        {
            keys = nullptr;
            editor = nullptr;
            synth = nullptr;
        }
        coolsynth::panel::Board& board() { return panel->board(); }
        juce::Component* named(const juce::String& name) { return board().map().find(name); }
        /** A name's value as read_screen prints it. */
        juce::String valueOf(const juce::String& name)
        {
            for (const auto& e : board().map().all())
                if (e.name == name)
                    return e.valueText ? e.valueText() : juce::String();
            return {};
        }
        /** A key by its words, then the frame's work (the mark, the hint line). */
        bool press(const juce::String& words)
        {
            const bool taken = keys->press(*KeyRouter::parse(words));
            panel->frameNow();
            return taken;
        }
        void focusOn(const juce::String& name)
        {
            if (auto* c = named(name))
                focus::moveTo(*c, focus::How::keys);
            panel->frameNow();
        }
        void openLid(int tab)
        {
            (void) board().closeSoundList(); // the popup lies over every section (D604)
            if (! synth->getViewState().lidOpen)
                board().toggleLid();
            board().showTab(tab);
            panel->frameNow();
        }
        void closeLid()
        {
            if (synth->getViewState().lidOpen)
                board().toggleLid();
            panel->frameNow();
        }
        /** The sound list's popup open (D604: the sound's name opens it; before, the closed lid's lane). */
        void openList()
        {
            if (! board().soundListOpen())
                board().openBrowser();
            panel->frameNow();
        }

        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
        std::unique_ptr<KeyRouter> keys;
    };
}

class PanelKeysTests final : public juce::UnitTest
{
public:
    PanelKeysTests() : juce::UnitTest("Panel: keys and focus", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A panel on Supersaw, the lid closed");
        auto rig = std::make_unique<Rig>();
        expect(rig->panel != nullptr);
        if (rig->panel == nullptr)
            return;
        tabAndMark(*rig);
        buttonsOnTheKeys(*rig);
        listKeysFromTheEditor(*rig);
        markPictures(*rig);
        focus::moveTo(*rig->panel, focus::How::mouse);
        rig = nullptr;
    }

private:
    KEYS_TEST_APART void tabAndMark(Rig& rig)
    {
        // 0.25.0 (D604): Previous sound moved from the top bar's start to the bar's middle plate; the first stop is the top
        // bar's first control (the first region's first), whichever it is
        beginTest("Tab from the editor lands on the first region's first control; Shift+Tab goes back; F6 to the next region's first control");
        focus::moveTo(*rig.panel, focus::How::mouse);
        const auto regions = rig.board().regions();
        expect(regions.size() >= 3, "regions with the lid closed");
        if (regions.size() < 3)
            return;
        auto* firstStop = regions.front().controls.front();
        expect(rig.press("Tab"), "the editor takes Tab");
        expect(focus::current() == firstStop, "the first region's first control first: " + rig.panel->focusSays());
        logMessage("the first stop: " + rig.board().map().nameOf(*firstStop));
        expect(rig.press("Tab"));
        expect(focus::current() != firstStop, "Tab moves on");
        expect(rig.press("Shift+Tab"));
        expect(focus::current() == firstStop, "and back");
        expect(rig.press("Shift+Tab"));
        expect(focus::current() == regions.back().controls.back(), "Shift+Tab from the first goes round to the last");
        expect(rig.press("Tab"));
        expect(focus::current() == firstStop, "and Tab round to the first");
        expect(rig.press("F6"));
        expect(focus::current() == regions[1].controls.front(), "F6: the next region's first, " + regions[1].name);
        expect(rig.press("Shift+F6"));
        expect(focus::current() == regions[0].controls.front(), "Shift+F6 back");

        beginTest("The mark shows after a key round the focused control; a mouse press hides it until the next key");
        rig.focusOn("lid");
        auto& mark = rig.board().focusMark();
        expect(mark.isVisible(), "the mark after a key");
        auto* lid = rig.named("lid");
        const auto lidArea = rig.board().getLocalArea(lid, lid->getLocalBounds().toFloat());
        expect(mark.outline().area == lidArea && ! mark.outline().inside, "round the cap's body");
        expectWithinAbsoluteError(mark.lineArea().getX(), lidArea.getX() - 2.0f, 1.0e-3f, "its line's middle 2 outside: 1 apart, 2 wide");
        expect(rig.board().map().find("focus.mark") == &mark, "the MCP's name for it");
        expect(rig.board().map().all().back().name.isNotEmpty());
        focus::noteMouse();
        rig.board().placeFocusMark();
        expect(! mark.isVisible(), "hidden after a mouse press");
        expect(rig.press("Shift+Tab"));
        expect(mark.isVisible(), "back after a key");
        rig.focusOn("macro.1");
        auto* macro = dynamic_cast<coolsynth::controls::Knob*>(rig.named("macro.1"));
        expect(macro != nullptr);
        if (macro != nullptr)
        {
            const auto dial = rig.board().getLocalArea(macro, macro->focusOutline().area);
            expect(mark.outline().area == dial, "a knob's: its dial, not its name and value");
            expect(dial.getHeight() < static_cast<float>(macro->getHeight()), "smaller than the knob with its name");
            expect(rig.board().hintLine().says().contains(macro->name), "the hint line follows the keys: " + rig.board().hintLine().says());
        }
        expect(rig.panel->focusSays().startsWith("macro.1: slider"), rig.panel->focusSays());
    }

    KEYS_TEST_APART void buttonsOnTheKeys(Rig& rig)
    {
        beginTest("Every button kind presses on Return and Space and not on other keys");
        auto& view = rig.synth->getViewState();
        // a cap: the lid
        rig.focusOn("lid");
        expect(! rig.press("a") && ! rig.press("Up") && ! view.lidOpen, "a letter and an arrow do nothing on a button");
        expect(rig.press("Return") && view.lidOpen, "Return presses it");
        // 0.32.0 (D647): Play and the Editor a pair, exactly one on, a press on the lit one keeps it: Space on Play
        // shows the Play view again
        rig.focusOn("view.play");
        expect(rig.press("Space") && view.playOpen && ! view.lidOpen, "Space presses it");
        // the keys' fold (0.25.0, D604: the view switch's Keys, keys.fold gone)
        rig.focusOn("view.keys");
        const bool folded = view.keysFolded;
        expect(rig.press("Space") && view.keysFolded != folded, "the view switch's Keys");
        rig.focusOn("view.keys");
        expect(rig.press("Return") && view.keysFolded == folded, "and back");
        // a read-out that clicks: the sound's name opens the sound list's popup (D604; the browser before)
        rig.focusOn("sound.name");
        expect(rig.press("Return") && rig.board().soundListOpen(), "the sound's name opens the sound list's popup");
        expect(rig.press("Escape") && ! rig.board().soundListOpen(), "Escape closes it");
        // a read-out that only shows takes no keys
        if (auto* tempo = rig.named("tempo"))
            expect(! tempo->getWantsKeyboardFocus(), "the tempo is no stop of the keys");
        // the Arp lane's Latch (0.10.1: nothing folds there, "10 more" gone). 0.12.0 (WP38): Latch is in view only with
        // the arp on (Supersaw's is off): switched on for it, off again after. 0.25.0: the Play view's lanes (the Rig
        // shows Play)
        const bool arpWasOn = rig.board().arpBox().arpOnShown();
        if (! arpWasOn)
            expect(rig.panel->clickForMcp("arp.on").startsWith("Clicked"), "the arp on, so Latch shows");
        rig.panel->frameNow();
        auto* latch = dynamic_cast<coolsynth::panel::CapButton*>(rig.named("arp.latch"));
        rig.focusOn("arp.latch");
        const bool latched = latch != nullptr && latch->isLit();
        expect(rig.press("Return") && latch != nullptr && latch->isLit() != latched, "the Arp lane's Latch");
        rig.focusOn("arp.latch");
        expect(rig.press("Space") && latch != nullptr && latch->isLit() == latched, "and back");
        if (! arpWasOn)
            expect(rig.panel->clickForMcp("arp.on").startsWith("Clicked"), "the arp off again");
        rig.panel->frameNow();
        // a card's spot and the knob's box's links, the lid open on layer A
        rig.openLid(0);
        // WP39 (compact went): Fold folds the card; 0.29.0 (D634): the same button, "Open ›" on the folded card, opens it
        // (was the bigger arrow, which a folded card no longer shows)
        const auto cardWords = [&] { return rig.valueOf("card.A.P1"); };
        const auto before = cardWords();
        rig.focusOn("card.A.P1.shrink");
        expect(rig.press("Return") && cardWords() != before && cardWords().contains("(folded"), "a card's Fold folds it: " + cardWords());
        rig.focusOn("card.A.P1.open");
        // 0.32.0 (D647): Open opens it at four knobs (the load may have laid it out wider), so open, not as before
        expect(rig.press("Space") && ! cardWords().contains("(folded"), "and its Open opens it: " + cardWords());
        if (auto* nameText = dynamic_cast<coolsynth::panel::Clickable*>(rig.named("card.A.P1.knob.1.name")))
            nameText->click();
        rig.panel->frameNow();
        expect(rig.board().rack().box().isOpen(), "the knob's box open");
        if (auto* knobName = rig.named("card.A.P1.knob.1.name"))
            expect(! knobName->getWantsKeyboardFocus(), "a knob's name is no stop: its menu opens the box");
        rig.focusOn("box.close");
        expect(rig.press("Space") && ! rig.board().rack().box().isOpen(), "the box's Close link");
        rig.closeLid();
    }

    KEYS_TEST_APART void listKeysFromTheEditor(Rig& rig)
    {
        beginTest("The list's keys act from the editor itself, not from a focused button");
        auto& model = rig.synth->getInterfaceModel();
        model.openHomeFor(0);
        rig.openList(); // 0.25.0 (D604): its keys work while its popup is open
        focus::moveTo(*rig.panel, focus::How::mouse);
        rig.board().noteListClick(&rig.board().soundList()); // a click on the list: its arrows since 0.9.5 (U5)
        const int at = model.list().cursor;
        expect(rig.press("Down"), "the editor takes Down");
        expect(model.list().cursor != at, "Down moves the list's cursor from the editor");
        const int moved = model.list().cursor;
        rig.focusOn("list.byRoom");
        expect(! rig.press("Down"), "a focused button leaves Down alone");
        expectEquals(model.list().cursor, moved, "and the list stays");
        rig.focusOn("macro.1");
        (void) rig.press("Up");
        expectEquals(model.list().cursor, moved, "Up on a focused knob moves no list");
        // Down loaded the next sound whole (WP14), its master chain too, and Up turned the macro: Supersaw again
        rig.synth->setCurrentProgram(presetIndex("Supersaw"));
        (void) rig.board().closeSoundList();
        rig.panel->frameNow();
        focus::moveTo(*rig.panel, focus::How::mouse);
    }

    KEYS_TEST_APART void markPictures(Rig& rig)
    {
        beginTest("Pictures: the mark on a cap, a macro knob, a card knob, a glass block, in both looks");
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto shoot = [&](const juce::String& nameText, const juce::String& file, bool lid, int theme)
        {
            if (lid)
                rig.openLid(0);
            else
                rig.closeLid();
            rig.focusOn(nameText);
            auto& board = rig.board();
            auto& mark = board.focusMark();
            expect(mark.isVisible(), "the mark round " + nameText);
            const auto area = mark.getBounds().expanded(18).getIntersection(board.getLocalBounds());
            auto image = board.createComponentSnapshot(area, true, 3.0f);
            const auto out = folder.getChildFile("panel-focus-" + file + (theme == 1 ? "-ice" : "") + ".png");
            out.deleteFile();
            juce::FileOutputStream stream(out);
            juce::PNGImageFormat().writeImageToStream(image, stream);
            expect(image.isValid());
        };
        for (int t = 0; t < 2; ++t)
        {
            rig.board().setSkin(t, true);
            shoot("lid", "cap", false, t);
            shoot("macro.1", "macro", false, t);
            shoot("chain.A.G1", "chain", false, t);
            shoot("card.A.P1.knob.1", "card-knob", true, t);
        }
        // WP39: compact went; covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
        // (a folded card has no small knobs, so no small knob's mark to picture)
        rig.board().setSkin(0, true);
        rig.closeLid();
    }
};

static PanelKeysTests panelKeysTests;

/** Bundle 2: every setting from the keys, its value to a screen reader, its value event only after the player's own
    change. */
class PanelSettingKeysTests final : public juce::UnitTest
{
public:
    PanelSettingKeysTests() : juce::UnitTest("Panel: keys and focus, settings", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A panel on Supersaw, the lid open on layer A");
        auto rig = std::make_unique<Rig>();
        expect(rig->panel != nullptr);
        if (rig->panel == nullptr)
            return;
        rig->openLid(0);
        knobKeys(*rig);
        knobValueAndEvents(*rig);
        choiceKeys(*rig);
        otherSettings(*rig);
        amounts(*rig);
        focus::moveTo(*rig->panel, focus::How::mouse);
        rig = nullptr;
    }

private:
    using Knob = coolsynth::controls::Knob;

    static float near(float a, float b) { return std::abs(a - b); }

    /** A card knob with a setting and no stops. */
    static juce::String plainKnob(Rig& rig)
    {
        for (int k = 1; k <= 8; ++k)
            if (auto* knob = dynamic_cast<Knob*>(rig.named("card.A.P1.knob." + juce::String(k))); knob != nullptr && knob->hasSetting() && knob->steps < 2 && ! knob->travel.has_value())
                return "card.A.P1.knob." + juce::String(k);
        return {};
    }

    KEYS_TEST_APART void knobKeys(Rig& rig)
    {
        beginTest("A knob: an arrow 1/50, Shift 1/500, a Page key 1/10, Home and End its ends, Delete its default");
        const auto nameText = plainKnob(rig);
        auto* knob = dynamic_cast<Knob*>(rig.named(nameText));
        expect(knob != nullptr, "a plain knob on P1");
        if (knob == nullptr)
            return;
        auto* p = knob->parameter();
        rig.focusOn(nameText);
        expect(rig.press("Home") && p->getValue() == 0.0f, "Home: its minimum");
        expect(rig.press("Up") && near(p->getValue(), 0.02f) < 1.0e-4f, "Up: 1/50, " + juce::String(p->getValue()));
        expect(rig.press("Right") && near(p->getValue(), 0.04f) < 1.0e-4f, "Right raises too");
        expect(rig.press("Shift+Up") && near(p->getValue(), 0.042f) < 1.0e-4f, "Shift+Up: 1/500, " + juce::String(p->getValue()));
        expect(rig.press("Shift+Down") && rig.press("Left") && near(p->getValue(), 0.02f) < 1.0e-4f, "Shift+Down and Left lower");
        expect(rig.press("PageUp") && near(p->getValue(), 0.12f) < 1.0e-4f, "Page Up: 1/10, " + juce::String(p->getValue()));
        expect(rig.press("PageDown") && near(p->getValue(), 0.02f) < 1.0e-4f, "Page Down");
        expect(rig.press("End") && p->getValue() == 1.0f, "End: its maximum");
        expect(rig.press("Delete") && near(p->getValue(), p->getDefaultValue()) < 1.0e-4f, "Delete: its default");
        expect(! rig.press("Ctrl+Up") && ! rig.press("a"), "Ctrl+Up and a letter are not its keys");

        beginTest("Ten quick arrows are one undo step");
        rig.focusOn(nameText);
        const float from = p->getValue();
        for (int i = 0; i < 10; ++i)
            (void) rig.keys->press(*KeyRouter::parse(from > 0.5f ? "Down" : "Up"));
        rig.panel->frameNow();
        expect(near(p->getValue(), from) > 0.15f, "ten steps moved it");
        expect(rig.synth->undo(), "one undo");
        expect(near(p->getValue(), from) < 1.0e-4f, "one undo takes all ten back: " + juce::String(p->getValue()) + " from " + juce::String(from));
    }

    KEYS_TEST_APART void knobValueAndEvents(Rig& rig)
    {
        beginTest("A knob to a screen reader: its text, its place, range 0 to 1 by the arrow's step; settable; one value event per key, none from the host");
        const auto nameText = plainKnob(rig);
        auto* knob = dynamic_cast<Knob*>(rig.named(nameText));
        if (knob == nullptr)
            return;
        auto* p = knob->parameter();
        auto handler = knob->createAccessibilityHandler();
        auto* value = handler->getValueInterface();
        expect(value != nullptr, "a value interface");
        if (value == nullptr)
            return;
        const auto range = value->getRange();
        expect(range.isValid() && range.getMinimumValue() == 0.0 && range.getMaximumValue() == 1.0 && std::abs(range.getInterval() - 0.02) < 1.0e-9,
               "range 0 to 1 by 0.02");
        expectEquals(value->getCurrentValueAsString(), knob->valueText());
        value->setValue(0.25);
        rig.panel->frameNow();
        expect(near(p->getValue(), 0.25f) < 1.0e-4f, "setValue sets it: " + juce::String(p->getValue()));
        expect(std::abs(value->getCurrentValue() - 0.25) < 1.0e-4, "and reads back its place");
        expect(rig.synth->undo() && near(p->getValue(), 0.25f) > 1.0e-4f, "one undo step");
        // the host moves it: no event; a key: one
        const int before = knob->valueEventsRaised();
        p->setValueNotifyingHost(0.7f);
        rig.panel->frameNow();
        expectEquals(knob->valueEventsRaised(), before, "a host's change raises no value event");
        rig.focusOn(nameText);
        expect(rig.press("Up"));
        expectEquals(knob->valueEventsRaised(), before + 1, "a key's change raises one");
        rig.panel->frameNow();
        expectEquals(knob->valueEventsRaised(), before + 1, "and the next frame none");
        (void) rig.synth->undo();
        // the AccessTree line carries the range
        const auto line = AccessTree::line(AccessTree::elementOf(*knob, 0));
        expect(line.startsWith("slider") && line.contains("0 to 1"), line);
    }

    KEYS_TEST_APART void choiceKeys(Rig& rig)
    {
        beginTest("A choice: one stop an arrow, Shift alike, a tenth of its stops a Page key; its interval one stop");
        Knob* choice = nullptr;
        for (const auto& e : rig.board().map().all())
            if (auto* k = dynamic_cast<Knob*>(e.component); choice == nullptr && k != nullptr && k->hasSetting() && k->steps >= 3
                                                             && ! k->travel.has_value() && focus::shownWithin(k, &rig.board()))
                choice = k;
        expect(choice != nullptr, "a knob with stops on the lid");
        if (choice == nullptr)
            return;
        auto* p = choice->parameter();
        const float stop = 1.0f / static_cast<float>(choice->steps - 1);
        focus::moveTo(*choice, focus::How::keys);
        expect(rig.press("Home") && p->getValue() == 0.0f, "Home: the first");
        expect(rig.press("Up") && near(p->getValue(), stop) < 1.0e-3f, "Up: one stop of " + juce::String(choice->steps) + ", " + juce::String(p->getValue()));
        expect(rig.press("Shift+Up") && near(p->getValue(), 2.0f * stop) < 1.0e-3f, "Shift+Up: one stop too");
        const int page = std::max(1, juce::roundToInt(static_cast<float>(choice->steps) / 10.0f));
        expect(rig.press("PageDown") && near(p->getValue(), juce::jmax(0.0f, 2.0f - static_cast<float>(page)) * stop) < 1.0e-3f, "Page Down: a tenth of its stops");
        auto handler = choice->createAccessibilityHandler();
        expect(std::abs(handler->getValueInterface()->getRange().getInterval() - static_cast<double>(stop)) < 1.0e-6, "its interval one stop");
        (void) rig.press("Delete");
    }

    KEYS_TEST_APART void otherSettings(Rig& rig)
    {
        beginTest("Balance, a step bar, Pitch and Mod take the keys and give their value as a knob does");
        auto& state = rig.synth->getValueTreeState();
        const auto keyed = [&](const juce::String& nameText, juce::RangedAudioParameter* p, float step)
        {
            auto* c = rig.named(nameText);
            expect(c != nullptr && c->getWantsKeyboardFocus(), nameText + " takes the keys");
            if (c == nullptr || p == nullptr)
                return;
            focus::moveTo(*c, focus::How::keys);
            expect(rig.press("Home") && p->getValue() == 0.0f, nameText + ": Home");
            expect(rig.press("Up") && near(p->getValue(), step) < 1.0e-3f, nameText + ": Up, " + juce::String(p->getValue()));
            expect(rig.press("End") && p->getValue() == 1.0f, nameText + ": End");
            expect(rig.press("Delete") && near(p->getValue(), p->getDefaultValue()) < 1.0e-3f, nameText + ": Delete");
            auto handler = c->createAccessibilityHandler();
            auto* value = handler != nullptr ? handler->getValueInterface() : nullptr;
            expect(value != nullptr && ! value->isReadOnly() && value->getRange().isValid(), nameText + ": a settable range");
            if (value != nullptr)
            {
                value->setValue(1.0);
                expect(p->getValue() == 1.0f, nameText + ": setValue");
                (void) rig.press("Delete");
            }
        };
        // WP39: compact went; covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
        // (no compact bars any more: the card's knobs take the keys as every knob does)
        // Balance
        keyed("tab.balance", dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(coolsynth::parameters::v3::layerBalanceParameterId)), 0.02f);
        // a step bar
        (void) rig.panel->clickForMcp("source.add", std::nullopt, "Step Seq"); // WP29: its chip shown by + Add modulator
        rig.panel->frameNow();
        keyed("modrow.step.3", dynamic_cast<juce::RangedAudioParameter*>(state.getParameter("pA.step.s3")), 0.02f);
        if (auto* bar = rig.named("modrow.step.3"))
        {
            const auto line = AccessTree::line(AccessTree::elementOf(*bar, 0));
            expect(line.contains("Step 3"), line);
        }
        // Mod: its own rest at the foot; Pitch springs from the middle
        if (auto* mod = rig.named("keys.mod"))
        {
            focus::moveTo(*mod, focus::How::keys);
            expect(rig.press("Up") && rig.press("Up"), "Mod takes Up");
            expect(near(rig.board().keysRow().modStrip().value(), 0.04f) < 1.0e-4f, "Mod: two arrows, 2/50");
            expect(rig.press("Delete") && rig.board().keysRow().modStrip().value() == 0.0f, "Delete: Mod at rest");
        }
        if (auto* pitch = rig.named("keys.pitch"))
        {
            focus::moveTo(*pitch, focus::How::keys);
            expect(rig.press("Down") && near(rig.board().keysRow().pitchStrip().value(), -0.04f) < 1.0e-4f, "Pitch: an arrow is 1/50 of its travel");
            expect(rig.press("Delete") && rig.board().keysRow().pitchStrip().value() == 0.0f, "Delete: Pitch at rest");
        }
    }

    KEYS_TEST_APART void amounts(Rig& rig)
    {
        beginTest("An amount: 1 % an arrow, 0.1 % with Shift, 10 % a Page key, -100 % and +100 %, Delete 0 %; range -1 to 1");
        namespace sv3 = coolsynth::synth::v3;
        const auto nameText = plainKnob(rig);
        auto* knob = dynamic_cast<Knob*>(rig.named(nameText));
        if (knob == nullptr)
            return;
        auto& routings = rig.synth->getModRoutings();
        const auto id = knob->parameter()->getParameterID();
        for (const auto& r : routings.movers(id))
            routings.remove(r);
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo1), id, 0.25f) >= 0, "LFO 1 on " + id);
        rig.panel->frameNow();
        const auto stepped = [&](const juce::String& where)
        {
            auto* c = rig.named(where);
            expect(c != nullptr && c->getWantsKeyboardFocus(), where + " takes the keys");
            if (c == nullptr)
                return;
            const auto amount = [&]
            {
                for (const auto& r : routings.movers(id))
                    if (r.source == static_cast<int>(sv3::ModSource::lfo1))
                        return r.amount;
                return -9.0f;
            };
            focus::moveTo(*c, focus::How::keys);
            expect(rig.press("Delete") && near(amount(), 0.0f) < 1.0e-4f, where + ": Delete 0 %");
            expect(rig.press("Up") && near(amount(), 0.01f) < 1.0e-3f, where + ": Up 1 %, " + juce::String(amount()));
            expect(rig.press("Shift+Up") && near(amount(), 0.011f) < 1.0e-3f, where + ": Shift+Up 0.1 %");
            expect(rig.press("PageDown") && near(amount(), -0.089f) < 1.0e-3f, where + ": Page Down 10 %, " + juce::String(amount()));
            expect(rig.press("Home") && near(amount(), -1.0f) < 1.0e-4f, where + ": Home -100 %");
            expect(rig.press("End") && near(amount(), 1.0f) < 1.0e-4f, where + ": End +100 %");
            auto handler = c->createAccessibilityHandler();
            auto* value = handler != nullptr ? handler->getValueInterface() : nullptr;
            expect(value != nullptr && value->getRange().getMinimumValue() == -1.0 && value->getRange().getMaximumValue() == 1.0
                       && std::abs(value->getRange().getInterval() - 0.01) < 1.0e-9, where + ": range -1 to 1 by 1 %");
            if (value != nullptr)
            {
                value->setValue(0.25);
                rig.panel->frameNow();
                expect(near(amount(), 0.25f) < 1.0e-3f, where + ": setValue, " + juce::String(amount()));
                expect(value->getCurrentValueAsString().contains("25"), where + ": " + value->getCurrentValueAsString());
            }
        };
        // the knob's box
        if (auto* knobName = dynamic_cast<coolsynth::panel::Clickable*>(rig.named(nameText + ".name")))
            knobName->click();
        rig.panel->frameNow();
        expect(rig.board().rack().box().isOpen(), "the knob's box open");
        stepped("box.row.1.amount");
        if (auto* boxAmount = rig.named("box.row.1.amount"))
            expect(boxAmount->getTitle() == "Voice LFO 1 amount", "its name: " + boxAmount->getTitle());
        (void) rig.panel->clickForMcp("box.close");
        // the Matrix's (its list: WP16 shows the grid first)
        rig.board().showTab(2);
        rig.board().matrix().showGrid(false);
        rig.panel->frameNow();
        juce::String row;
        // 0.11.0 (WP34 bundle 3): the row names the slot by its name ("A · Ladder · Cutoff"), not its code
        const auto slotName = coolsynth::ui::names::nameOf(rig.synth->getValueTreeState(), coolsynth::ui::names::slotOfParameter(id));
        for (int n = 1; n <= 40 && row.isEmpty(); ++n)
            if (auto* bar = dynamic_cast<coolsynth::panel::Matrix::AmountBar*>(rig.named("matrix.row." + juce::String(n) + ".amount"));
                bar != nullptr && bar->getTitle().startsWith("Voice LFO 1") && bar->getTitle().contains(slotName) && bar->getTitle().endsWith(knob->name))
                row = "matrix.row." + juce::String(n) + ".amount";
        expect(row.isNotEmpty(), "the routing's row in the Matrix");
        if (row.isNotEmpty())
        {
            auto* bar = dynamic_cast<coolsynth::panel::Matrix::AmountBar*>(rig.named(row));
            const int before = bar->valueEventsRaised();
            stepped(row);
            expect(bar->valueEventsRaised() > before, "the keys raise its value events");
            const int keyed = bar->valueEventsRaised();
            for (const auto& r : routings.movers(id))
                if (r.source == static_cast<int>(sv3::ModSource::lfo1))
                    routings.setAmount(r, -0.5f); // as a host or an undo would
            rig.panel->frameNow();
            expectEquals(bar->valueEventsRaised(), keyed, "a change from elsewhere raises none");
        }
        for (const auto& r : routings.movers(id))
            routings.remove(r);
        rig.board().showTab(0);
        rig.panel->frameNow();
    }
};

static PanelSettingKeysTests panelSettingKeysTests;

/** WP12 bundle 4: the menus and the sound list from the keys, and what a screen reader gets of them. */
class PanelMenuKeysTests final : public juce::UnitTest
{
public:
    PanelMenuKeysTests() : juce::UnitTest("Panel: menus and lists by keys", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A panel on Supersaw, the lid closed");
        auto rig = std::make_unique<Rig>();
        expect(rig->panel != nullptr);
        if (rig->panel == nullptr)
            return;
        knobMenu(*rig);
        slotMenu(*rig);
        listKeys(*rig);
        stepMenu(*rig);
        pictures(*rig);
        focus::moveTo(*rig->panel, focus::How::mouse);
        rig = nullptr;
    }

private:
    static int litIndex(const coolsynth::panel::Menu& menu)
    {
        const auto rows = menu.rows();
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (rows[i].lit)
                return static_cast<int>(i);
        return -1;
    }

    KEYS_TEST_APART void knobMenu(Rig& rig)
    {
        beginTest("Shift+F10 and the Menu key on a focused knob open its menu beside it: a popup menu of menu items; Down, End, Home, a letter; Escape and Tab back to the knob");
        rig.openLid(0);
        auto& menu = rig.board().menu();
        auto* knob = rig.named("card.A.P2.knob.1");
        expect(knob != nullptr, "card.A.P2.knob.1");
        if (knob == nullptr)
            return;
        focus::moveTo(*knob, focus::How::keys);
        rig.panel->frameNow();
        expect(rig.press("Shift+F10") && menu.showing(), "Shift+F10 opens the knob's menu");
        expect(focus::current() == &menu, "the keys in the menu");
        const auto knobArea = rig.board().getLocalArea(knob, knob->getLocalBounds()).toFloat();
        const auto plate = menu.plateArea();
        expect(plate.getX() <= knobArea.getRight() && plate.getRight() >= knobArea.getX()
                   && std::min(std::abs(plate.getY() - knobArea.getBottom()), std::abs(plate.getBottom() - knobArea.getY())) <= 40.0f,
               "beside the knob: " + plate.toString() + " by " + knobArea.toString());
        if (auto* p = menu.platePart())
        {
            const auto e = AccessTree::elementOf(*p);
            expect(e.role == juce::AccessibilityRole::popupMenu && e.name == menu.spec().head, "the plate: " + AccessTree::line(e));
        }
        else
            expect(false, "the plate's part");
        auto* lit = menu.litPart();
        expect(lit != nullptr && AccessTree::elementOf(*lit).role == juce::AccessibilityRole::menuItem, "opened by the keys: a row lit, a menu item");
        const auto rows = menu.rows();
        const int count = static_cast<int>(rows.size());
        const int first = litIndex(menu);
        (void) rig.press("Down");
        expectEquals(litIndex(menu), (first + 1) % count, "Down: the next row, dim ones too");
        (void) rig.press("End");
        expectEquals(litIndex(menu), count - 1, "End: the last row");
        (void) rig.press("Home");
        expectEquals(litIndex(menu), 0, "Home: the first row");
        for (int i = 1; i < count; ++i)
        {
            const auto letter = rows[static_cast<std::size_t>(i)].text.substring(0, 1);
            if (! juce::CharacterFunctions::isLetter(letter[0]) || rows.front().text.startsWithIgnoreCase(letter))
                continue;
            (void) rig.press(letter.toLowerCase());
            const int now = litIndex(menu);
            expect(now >= 0 && menu.rows()[static_cast<std::size_t>(now)].text.startsWithIgnoreCase(letter), "'" + letter + "': the next row starting with it");
            break;
        }
        // a dim row: lit, said unavailable, Return does nothing
        for (int i = 0; i < count; ++i)
            if (! rows[static_cast<std::size_t>(i)].enabled)
            {
                (void) rig.press("Home");
                for (int k = 0; k < i; ++k)
                    (void) rig.press("Down");
                if (auto* dim = menu.litPart())
                    expect(! AccessTree::elementOf(*dim).enabled, "a dim row lit by the keys is disabled to a screen reader");
                (void) rig.press("Return");
                expect(menu.showing(), "Return on a dim row does nothing");
                break;
            }
        (void) rig.press("Escape");
        expect(! menu.showing() && focus::current() == knob, "Escape: closed, the focus back on the knob");
        expect(rig.press("Shift+F10") && menu.showing(), "again");
        (void) rig.press("Tab");
        expect(! menu.showing() && focus::current() == knob, "Tab: closed, nothing picked, the focus back on the knob");
        expect(rig.keys->press("Menu") && menu.showing(), "the Menu key opens it too");
        (void) rig.press("Escape");
        rig.closeLid();
    }

    KEYS_TEST_APART void slotMenu(Rig& rig)
    {
        beginTest("A card head's menu from the keys: a row with rows of its own expandable, Right opens them lit, Left back; a tab's menu");
        rig.openLid(0);
        auto& menu = rig.board().menu();
        rig.focusOn("card.A.P2.type");
        expect(rig.press("Shift+F10") && menu.showing(), "Shift+F10 on the card's type opens the slot menu");
        int holder = -1;
        const auto rows = menu.rows();
        for (std::size_t i = 0; i < rows.size() && holder < 0; ++i)
            if (rows[i].enabled && rows[i].right == juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")))
                holder = static_cast<int>(i);
        expect(holder >= 0, "a row with rows of its own");
        if (holder >= 0)
        {
            (void) rig.press("Home");
            for (int k = 0; k < holder; ++k)
                (void) rig.press("Down");
            if (auto* row = menu.litPart())
            {
                const auto e = AccessTree::elementOf(*row);
                expect(e.state.isExpandable() && e.state.isCollapsed(), "expandable, collapsed: " + AccessTree::line(e));
            }
            (void) rig.press("Right");
            expect(menu.openRow().isNotEmpty() && ! menu.subRows().empty(), "Right opens its rows");
            if (auto* sub = menu.litPart())
                expectEquals(AccessTree::elementOf(*sub).name, menu.subRows().front().text, "their first lit, a menu item to a screen reader");
            (void) rig.press("Left");
            expect(menu.openRow().isEmpty() && menu.showing(), "Left closes them back to the row");
        }
        (void) rig.press("Escape");
        expect(! menu.showing() && focus::current() == rig.named("card.A.P2.type"), "Escape: the focus back on the type");
        rig.focusOn("tab.layerA");
        expect(rig.press("Shift+F10") && menu.showing() && menu.spec().mapName == "tab.layerA.menu", "Shift+F10 on the tab: its menu");
        (void) rig.press("Escape");
        rig.closeLid();
    }

    KEYS_TEST_APART void listKeys(Rig& rig)
    {
        beginTest("The sound list from the keys: a list of list items, the cursor's selected and focused; the keys move it and the focus follows; a letter; Backspace up; Shift+F10 its menu");
        auto& model = rig.synth->getInterfaceModel();
        auto& board = rig.board();
        rig.closeLid();
        rig.openList(); // 0.25.0 (D604): a region while its popup is open
        juce::Component* row = nullptr;
        for (const auto& r : board.regions())
            if (r.name == "Sound list")
                for (auto* c : r.controls) // 0.25.0 (D604): Browse…, the popup's foot, comes after the rows' one stop
                    if (AccessTree::elementOf(*c).role == juce::AccessibilityRole::listItem)
                        row = c;
        expect(row != nullptr && AccessTree::elementOf(*row).role == juce::AccessibilityRole::listItem, "the list's one stop: a row");
        if (row == nullptr)
            return;
        if (auto* box = row->getParentComponent())
        {
            const auto e = AccessTree::elementOf(*box);
            expect(e.role == juce::AccessibilityRole::list && e.name.isNotEmpty(), "the rows' list: " + AccessTree::line(e));
        }
        focus::moveTo(*row, focus::How::keys);
        rig.panel->frameNow();
        // into a room of sounds
        if (model.browserList().title == "CATEGORIES" || model.browserRowSound(model.browserList().cursor) < 0)
        {
            const auto list = model.browserList();
            const int at = list.rows.indexOf("Main Stage");
            if (at >= 0)
                model.cursorBrowser(at - list.cursor);
            rig.panel->frameNow();
            if (auto* r = focus::current())
                expect(r->getTitle() == "Main Stage", "the focus followed the cursor: " + r->getTitle());
            (void) rig.press("Return");
        }
        const auto focusedTitle = [] { auto* f = focus::current(); return f != nullptr ? f->getTitle() : juce::String("none"); };
        auto list = model.browserList();
        expect(model.browserRowSound(list.cursor) >= 0 || list.rows.size() > 1, "in a room: " + list.title);
        if (auto* box = focus::current() != nullptr ? focus::current()->getParentComponent() : nullptr)
            expect(box->getTitle().contains("sound"), "the list named with its count: " + box->getTitle());
        (void) rig.press("Home");
        list = model.browserList();
        const int top = list.cursor;
        expectEquals(focusedTitle(), list.rows[top], "Home: the focus on the cursor's row");
        if (auto* f = focus::current())
        {
            const auto e = AccessTree::elementOf(*f);
            expect(e.role == juce::AccessibilityRole::listItem && e.state.isSelected(), "the cursor's row selected: " + AccessTree::line(e));
        }
        (void) rig.press("Down");
        list = model.browserList();
        expectEquals(list.cursor, top + 1, "Down: one row");
        expectEquals(focusedTitle(), list.rows[list.cursor], "the focus followed");
        (void) rig.press("Page Down");
        expectEquals(model.browserList().cursor, juce::jmin(list.rows.size() - 1, top + 1 + coolsynth::panel::SoundList::visibleRows), "Page Down: the rows in view");
        (void) rig.press("End");
        list = model.browserList();
        expectEquals(list.cursor, list.rows.size() - 1, "End: the last row");
        // a letter: the next row starting with it
        for (int i = 0; i < list.rows.size(); ++i)
            if (const auto letter = list.rows[i].substring(0, 1); juce::CharacterFunctions::isLetter(letter[0]) && i != list.cursor)
            {
                (void) rig.press(letter.toLowerCase());
                const auto now = model.browserList();
                expect(now.rows[now.cursor].startsWithIgnoreCase(letter), "'" + letter + "': " + now.rows[now.cursor]);
                expectEquals(focusedTitle(), now.rows[now.cursor], "the focus followed the letter");
                break;
            }
        // Shift+F10 on a sound's row: its menu, the focus back on Escape
        list = model.browserList();
        if (model.browserRowSound(list.cursor) >= 0)
        {
            auto& menu = board.menu();
            expect(rig.press("Shift+F10") && menu.showing() && menu.spec().head == model.soundNameOf(model.browserRowSound(list.cursor)), "Shift+F10: the row's menu");
            (void) rig.press("Escape");
            expect(! menu.showing() && focusedTitle() == list.rows[list.cursor], "Escape: back on the row");
        }
        const auto title = list.title;
        (void) rig.press("Backspace");
        expect(model.browserList().title != title, "Backspace: up a level, " + model.browserList().title);
        expect(focus::current() != nullptr && AccessTree::elementOf(*focus::current()).role == juce::AccessibilityRole::listItem, "the focus still on a row");
    }

    KEYS_TEST_APART void stepMenu(Rig& rig)
    {
        beginTest("A step bar's menu: Slide, from the keys and the MCP's name");
        rig.openLid(0);
        (void) rig.panel->clickForMcp("source.add", std::nullopt, "Step Seq"); // WP29: its chip shown by + Add modulator
        rig.panel->frameNow();
        auto& menu = rig.board().menu();
        rig.focusOn("modrow.step.5");
        expect(rig.press("Shift+F10") && menu.showing() && menu.spec().mapName == "modrow.step.5.menu", "Shift+F10 on step 5: its menu");
        const auto before = rig.valueOf("modrow.step.5");
        expect(rig.panel->clickForMcp("modrow.step.5.menu.Slide").startsWith("Clicked"), "modrow.step.5.menu.Slide");
        rig.panel->frameNow();
        expect(rig.valueOf("modrow.step.5") != before, "Slide switched: " + rig.valueOf("modrow.step.5"));
        expect(focus::current() == rig.named("modrow.step.5"), "the focus back on the step");
        synthUndo(rig); // Slide back
        // 0.23.0: the step's accent, from its menu and from its foot's own name
        auto* accent = rig.synth->getValueTreeState().getParameter("pA.step.accent5");
        expect(accent != nullptr && accent->getValue() < 0.5f, "step 5's accent off");
        rig.focusOn("modrow.step.5");
        expect(rig.press("Shift+F10") && menu.showing(), "its menu again");
        expect(rig.panel->clickForMcp("modrow.step.5.menu.Accent").startsWith("Clicked"), "modrow.step.5.menu.Accent");
        rig.panel->frameNow();
        expect(accent != nullptr && accent->getValue() > 0.5f, "Accent on");
        expect(rig.valueOf("modrow.step.5").contains("accented"), "read_screen says it: " + rig.valueOf("modrow.step.5"));
        expect(rig.panel->clickForMcp("modrow.step.5.accent").startsWith("Clicked"), "its foot by name");
        expect(accent != nullptr && accent->getValue() < 0.5f, "the foot's click: Accent off");
        rig.closeLid();
    }

    static void synthUndo(Rig& rig) { rig.synth->undo(); rig.panel->frameNow(); }

    KEYS_TEST_APART void pictures(Rig& rig)
    {
        beginTest("Pictures: the list's focused row with its mark, a menu opened by the keys with a dim row lit, in both looks");
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = rig.board();
        const auto save = [&](juce::Rectangle<int> area, const juce::String& file, int theme)
        {
            auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 2.0f);
            const auto out = folder.getChildFile(file + (theme == 1 ? "-ice" : "") + ".png");
            out.deleteFile();
            juce::FileOutputStream stream(out);
            juce::PNGImageFormat().writeImageToStream(image, stream);
            expect(image.isValid(), file);
        };
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            rig.closeLid();
            rig.openList(); // 0.25.0 (D604): the sound list's popup
            juce::Component* row = nullptr;
            for (const auto& r : board.regions())
                if (r.name == "Sound list")
                    for (auto* c : r.controls) // 0.25.0 (D604): Browse…, the popup's foot, comes after the rows' one stop
                        if (AccessTree::elementOf(*c).role == juce::AccessibilityRole::listItem)
                            row = c;
            if (row != nullptr)
            {
                focus::moveTo(*row, focus::How::keys);
                rig.panel->frameNow();
                expect(board.focusMark().isVisible(), "the mark on the list's row");
                if (auto* list = rig.named("soundList"))
                    save(board.getLocalArea(list, list->getLocalBounds()).expanded(4), "panel-focus-list-row", t);
            }
            rig.openLid(0);
            rig.focusOn("card.A.P2.type");
            auto& menu = board.menu();
            (void) rig.press("Shift+F10");
            const auto rows = menu.rows();
            int dim = -1;
            for (std::size_t i = 0; i < rows.size() && dim < 0; ++i)
                if (! rows[i].enabled)
                    dim = static_cast<int>(i);
            (void) rig.press("Home");
            for (int k = 0; k < juce::jmax(1, dim); ++k)
                (void) rig.press("Down");
            logMessage(dim >= 0 ? "a dim row lit: " + rows[static_cast<std::size_t>(dim)].text : juce::String("no dim row in the slot menu: the second row lit"));
            save(menu.plateArea().toNearestInt().expanded(16), "panel-menu-keys", t);
            (void) rig.press("Escape");
        }
        board.setSkin(0, true);
        rig.closeLid();
    }
};

static PanelMenuKeysTests panelMenuKeysTests;

/** WP12 bundle 5: the dialogs and the knob's box to the keys and a screen reader, Modulate with, what is said. */
class PanelDialogTests final : public juce::UnitTest
{
public:
    PanelDialogTests() : juce::UnitTest("Panel: dialogs and announcements", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A panel on Supersaw, the lid closed");
        auto rig = std::make_unique<Rig>();
        expect(rig->panel != nullptr);
        if (rig->panel == nullptr)
            return;
        dialogs(*rig);
        modulateWith(*rig);
        said(*rig);
        pictures(*rig);
        focus::moveTo(*rig->panel, focus::How::mouse);
        rig = nullptr;
    }

private:
    static juce::String nameOf(Rig& rig, juce::Component* c)
    {
        if (c == nullptr)
            return "none";
        const auto n = rig.board().map().nameOf(*c);
        return n.isNotEmpty() ? n : c->getTitle().isNotEmpty() ? c->getTitle() : juce::String(typeid(*c).name());
    }

    /** One dialog open: its role and name, the focus inside, Tab kept inside, the sections out of the tree. */
    void checkDialog(Rig& rig, juce::Component& dialog, const juce::String& title)
    {
        const auto e = AccessTree::elementOf(dialog);
        expect(e.role == juce::AccessibilityRole::dialogWindow, title + ": a dialog window: " + AccessTree::line(e));
        expectEquals(e.name, title, "its name");
        auto* f = focus::current();
        expect(f != nullptr && (f == &dialog || dialog.isParentOf(f)), title + ": the focus inside it: " + nameOf(rig, f));
        bool inside = true;
        for (int i = 0; i < 30; ++i)
        {
            (void) rig.press("Tab");
            f = focus::current();
            inside = inside && f != nullptr && (f == &dialog || dialog.isParentOf(f));
        }
        expect(inside, title + ": Tab stays inside, 30 presses: " + nameOf(rig, f));
        const AccessTree tree(*rig.panel);
        expect(tree.find(rig.named("sound.previous")) == nullptr, title + ": the sections are out of the screen reader's tree");
        expect(tree.find(&dialog) != nullptr, title + ": the dialog is in it");
    }

    KEYS_TEST_APART void dialogs(Rig& rig)
    {
        beginTest("Each dialog: a named dialog window, the focus in on opening, Tab inside, the sections out of the tree, Escape closes, the focus back on the opener");
        auto& board = rig.board();
        // Preferences from its button, by the keys
        rig.focusOn("prefs");
        auto* prefsButton = rig.named("prefs");
        expect(prefsButton != nullptr && rig.press("Return") && board.prefs().showing(), "Return on the Prefs button opens Preferences");
        checkDialog(rig, board.prefs(), "Preferences");
        // the controller setup over it, from its row
        rig.focusOn("prefs.controller");
        auto* controllerRow = rig.named("prefs.controller");
        (void) rig.press("Return");
        expect(board.controllerCard().showing(), "the controller setup open");
        if (board.controllerCard().showing())
        {
            checkDialog(rig, board.controllerCard(), "MIDI controller setup");
            (void) rig.press("Escape");
            expect(! board.controllerCard().showing(), "Escape closes it");
            if (board.prefs().showing())
                expect(focus::current() == controllerRow, "the focus back on its row in Preferences: " + nameOf(rig, focus::current()));
        }
        if (board.prefs().showing())
            (void) rig.press("Escape");
        expect(! board.prefs().showing(), "Escape closes Preferences");
        expect(focus::current() == prefsButton, "the focus back on the Prefs button: " + nameOf(rig, focus::current()));
        {
            const AccessTree tree(*rig.panel);
            expect(tree.find(rig.named("sound.previous")) != nullptr, "the sections back in the tree");
        }
        // the browser from the sound's name: 0.25.0 (D604) its Return opens the sound list's popup, whose Browse… opens the
        // browser (Board::openFullBrowser, as list.browse's click)
        rig.focusOn("sound.name");
        auto* nameText = rig.named("sound.name");
        (void) rig.press("Return");
        expect(board.soundListOpen(), "Return on the sound's name opens the sound list's popup");
        board.openFullBrowser();
        rig.panel->frameNow();
        expect(board.browser().showing() && ! board.soundListOpen(), "its Browse opens the browser, the popup closed");
        if (board.browser().showing())
        {
            auto* on = focus::current();
            expect(on != nullptr && board.browser().isParentOf(on) && AccessTree::elementOf(*on).role == juce::AccessibilityRole::listItem
                       && AccessTree::elementOf(*on).state.isSelected(),
                   "the browser holds the keys, on its list's cursor row (WP12): " + nameOf(rig, on));
            expectEquals(AccessTree::elementOf(board.browser()).name, juce::String("Sound browser"));
            expect(AccessTree::elementOf(board.browser()).role == juce::AccessibilityRole::dialogWindow, "a dialog window");
            (void) rig.press("Escape");
            expect(! board.browser().showing() && focus::current() == nameText, "Escape: closed, the focus back on the sound's name: " + nameOf(rig, focus::current()));
        }
        // Save sound
        rig.focusOn("sound.name");
        board.saveSound().show();
        rig.panel->frameNow();
        checkDialog(rig, board.saveSound(), "Save sound");
        (void) rig.press("Escape");
        expect(! board.saveSound().showing() && focus::current() == nameText, "Escape: closed, the focus back: " + nameOf(rig, focus::current()));
        // a small box
        rig.focusOn("sound.name");
        board.smallBox().showDelete("Supersaw", board.getLocalBounds().toFloat().withSizeKeepingCentre(200.0f, 40.0f), [] {});
        rig.panel->frameNow();
        checkDialog(rig, board.smallBox(), "Delete sound");
        (void) rig.press("Escape");
        expect(! board.smallBox().showing() && focus::current() == nameText, "Escape: closed, the focus back: " + nameOf(rig, focus::current()));
    }

    KEYS_TEST_APART void modulateWith(Rig& rig)
    {
        beginTest("Modulate with: the knob menu's sources in groups, a pick adds 25 % as a drop does, the box a dialog with the focus on the new amount, Tab inside, Escape back to the knob");
        rig.openLid(0);
        auto& board = rig.board();
        auto& menu = board.menu();
        auto& box = board.rack().box();
        auto* knob = rig.named("card.A.P2.knob.1");
        expect(knob != nullptr, "card.A.P2.knob.1");
        if (knob == nullptr)
            return;
        auto* setting = dynamic_cast<coolsynth::controls::Knob*>(knob)->parameter();
        const auto id = setting != nullptr ? setting->getParameterID() : juce::String();
        auto& routings = board.rack().routings();
        const auto before = routings.movers(id).size();
        focus::moveTo(*knob, focus::How::keys);
        rig.panel->frameNow();
        expect(rig.press("Shift+F10") && menu.showing(), "the knob's menu");
        const auto rows = menu.rows();
        int modulate = -1;
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (rows[i].text == "Modulate with")
                modulate = static_cast<int>(i);
        expect(modulate == 2 && rows[1].text.startsWith("Enter value"), "Modulate with right after Enter value");
        const auto base = "card.A.P2.knob.1.menu.Modulate with";
        expect(rig.panel->clickForMcp(base).startsWith("Clicked"), "its rows open by the MCP's name");
        juce::StringArray offered;
        for (const auto& r : menu.subRows())
            if (r.text.isNotEmpty())
                offered.add(r.text);
        logMessage("offered: " + offered.joinIntoString(", "));
        // 0.34.0 (D664): Env 2 by the Matrix's "Filter Env"
        expect(offered.contains("Voice LFO 1") && offered.contains("Filter Env"), "the sources by the strip's words: " + offered.joinIntoString(", "));
        {
            // 0.9.6 (TODO 57): its groups named for a screen reader, as the Matrix's Source menu has them
            const auto groupOf = [&rig, &base](const char* source)
            {
                auto* r = rig.named(juce::String(base) + "." + source);
                return r != nullptr && r->getParentComponent() != nullptr ? r->getParentComponent()->getTitle() : juce::String("(none)");
            };
            expectEquals(groupOf("Voice LFO 1"), juce::String("LFOs and random"), "LFO 1's group");
            expectEquals(groupOf("Filter Env"), juce::String("Envelopes"), "Env 2's group");
            expectEquals(groupOf("Velocity"), juce::String("Playing"), "Velocity's group");
            if (auto* lfo = rig.named(juce::String(base) + ".Voice LFO 1"); lfo != nullptr && lfo->getParentComponent() != nullptr)
                expect(AccessTree::elementOf(*lfo->getParentComponent()).role == juce::AccessibilityRole::group, "a group");
        }
        const auto said = board.announcer().count();
        expect(rig.panel->clickForMcp(base + juce::String(".Voice LFO 1")).startsWith("Clicked"), base + juce::String(".Voice LFO 1"));
        rig.panel->frameNow();
        expect(! menu.showing(), "the menu closed");
        expectEquals(static_cast<int>(routings.movers(id).size()), static_cast<int>(before) + 1, "one routing added");
        expect(box.isOpen(), "the knob's box open");
        auto* f = focus::current();
        expect(f != nullptr && box.isParentOf(f) && f->getTitle() == "Voice LFO 1 amount", "the focus on the new amount: " + nameOf(rig, f));
        if (f != nullptr)
            expectEquals(AccessTree::elementOf(*f).value, juce::String("25 %"), "at 25 %, the box's words (D450)");
        const auto box1 = AccessTree::elementOf(box);
        expect(box1.role == juce::AccessibilityRole::dialogWindow && box1.name.contains(dynamic_cast<coolsynth::controls::Knob*>(knob)->name),
               "the box a dialog named by the knob's place: " + AccessTree::line(box1));
        expect(board.announcer().count() > said && board.announcer().lines().back().text.startsWith("Modulation added: Voice LFO 1"),
               "the drop's notice said: " + (board.announcer().lines().empty() ? juce::String() : board.announcer().lines().back().text));
        bool inside = true;
        for (int i = 0; i < 8; ++i)
        {
            (void) rig.press("Tab");
            inside = inside && box.isParentOf(focus::current());
        }
        expect(inside, "Tab stays inside the box");
        (void) rig.press("Escape");
        expect(! box.isOpen() && focus::current() == knob, "Escape: the box closed, the focus back on the knob: " + nameOf(rig, focus::current()));
        // a ticked source opens the box on its routing
        expect(rig.press("Shift+F10") && rig.panel->clickForMcp(base).startsWith("Clicked"), "the menu again");
        bool ticked = false;
        for (const auto& r : menu.subRows())
            ticked = ticked || (r.text == "Voice LFO 1" && r.ticked);
        expect(ticked, "LFO 1 ticked now");
        (void) rig.panel->clickForMcp(base + juce::String(".Voice LFO 1"));
        rig.panel->frameNow();
        expectEquals(static_cast<int>(routings.movers(id).size()), static_cast<int>(before) + 1, "nothing doubled");
        expect(box.isOpen() && focus::current() != nullptr && focus::current()->getTitle() == "Voice LFO 1 amount", "the box on its routing");
        (void) rig.press("Escape");
        // undo said
        (void) rig.press("Ctrl+Z");
        expectEquals(static_cast<int>(routings.movers(id).size()), static_cast<int>(before), "Ctrl+Z takes it away");
        expect(board.announcer().lines().back().text.startsWith("Undo: "), "said: " + board.announcer().lines().back().text);
        rig.closeLid();
    }

    KEYS_TEST_APART void said(Rig& rig)
    {
        beginTest("What is said: the notices, the lid, a sound the player loaded, the same words once within 1.5 s; read_screen's SAID block");
        auto& board = rig.board();
        auto& announcer = board.announcer();
        const auto last = [&] { return announcer.lines().empty() ? juce::String() : announcer.lines().back().text; };
        board.setNotice("Test notice", 2000);
        expectEquals(last(), juce::String("Test notice"), "a notice");
        const int count = announcer.count();
        board.setNotice("Test notice", 2000);
        expectEquals(announcer.count(), count, "the same words again at once: said once");
        // 0.25.0 (D604): the lid is the view switch's Editor, said "Editor shown" and "Editor hidden". 0.32.0 (D647): Play
        // and the Editor a pair, exactly one on: the switch says the one shown, "Editor shown" or "Play shown"
        board.toggleLid();
        expectEquals(last(), juce::String("Editor shown"));
        board.toggleLid();
        expectEquals(last(), juce::String("Play shown"));
        rig.focusOn("sound.next");
        (void) rig.press("Return");
        // the next sound's name; with layer B holding a sound, the layer it went into with it (TODO 56)
        const auto& b = rig.synth->layerSound(1).name;
        expectEquals(last(), b.isEmpty() ? rig.synth->getPatchName() : "Layer A: " + rig.synth->layerSound(0).name, "the next sound's name, loaded by the keys");
        const auto screen = rig.panel->describeForMcp(false);
        expect(screen.contains("SAID (the last") && screen.contains("Play shown"), "read_screen's SAID block: " + screen.fromFirstOccurrenceOf("SAID", true, false).substring(0, 200));
        (void) rig.press("Ctrl+Z");
    }

    KEYS_TEST_APART void pictures(Rig& rig)
    {
        beginTest("Pictures: the knob menu with Modulate with open, the box with the focus on its amount, in both looks");
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = rig.board();
        const auto save = [&](juce::Rectangle<int> area, const juce::String& file, int theme)
        {
            auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 2.0f);
            const auto out = folder.getChildFile(file + (theme == 1 ? "-ice" : "") + ".png");
            out.deleteFile();
            juce::FileOutputStream stream(out);
            juce::PNGImageFormat().writeImageToStream(image, stream);
            expect(image.isValid(), file);
        };
        auto* knob = rig.named("card.A.P2.knob.1");
        if (knob == nullptr)
            return;
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            rig.openLid(0);
            focus::moveTo(*knob, focus::How::keys);
            rig.panel->frameNow();
            (void) rig.press("Shift+F10");
            (void) rig.press("Down");
            (void) rig.press("Down");
            (void) rig.press("Right");
            auto& menu = board.menu();
            save(menu.plateArea().toNearestInt().getUnion(menu.subPlateArea().toNearestInt()).expanded(16), "panel-menu-modulate", t);
            (void) rig.press("Return");
            auto& box = board.rack().box();
            const bool added = box.isOpen();
            expect(added, "a source picked by the keys: the box open");
            if (added)
                save(box.getBounds().expanded(8), "panel-box-focus", t);
            (void) rig.press("Escape");
            if (added)
                rig.synth->undo(); // the routing taken away again
            rig.panel->frameNow();
        }
        board.setSkin(0, true);
        rig.closeLid();
    }
};

static PanelDialogTests panelDialogTests;

/** What package 12 left (TODO 56): the browser's list and filter columns and the Matrix's list and grid as lists and
    groups of named items, the arrows moving their cursor with the focus on it; a knob's description; what is said. */
class PanelListTests final : public juce::UnitTest
{
public:
    PanelListTests() : juce::UnitTest("Panel: lists and descriptions", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A panel on Supersaw, the lid closed");
        auto rig = std::make_unique<Rig>();
        expect(rig->panel != nullptr);
        if (rig->panel == nullptr)
            return;
        browser(*rig);
        matrix(*rig);
        knob(*rig);
        said(*rig);
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        focus::moveTo(*rig->panel, focus::How::mouse);
        rig = nullptr;
    }

private:
    static juce::String nameOf(Rig& rig, juce::Component* c)
    {
        if (c == nullptr)
            return "none";
        const auto n = rig.board().map().nameOf(*c);
        return n.isNotEmpty() ? n : c->getTitle();
    }

    juce::String lastSaid(Rig& rig)
    {
        const auto& lines = rig.board().announcer().lines();
        return lines.empty() ? juce::String() : lines.back().text;
    }

    KEYS_TEST_APART void browser(Rig& rig)
    {
        beginTest("The browser: its sounds a list of list items named with its count, the focus on the cursor's row; Down and Up move it; a filter column a list, its arrows choose; the search's count said");
        auto& board = rig.board();
        // 0.25.0 (D604): the sound's name opens the sound list's popup, its Browse… the browser
        rig.focusOn("sound.name");
        (void) rig.press("Return");
        board.openFullBrowser();
        rig.panel->frameNow();
        expect(board.browser().showing(), "the browser open");
        if (! board.browser().showing())
            return;
        auto* row = focus::current();
        auto* list = rig.named("browser.list");
        expect(list != nullptr && row != nullptr && list->isParentOf(row), "the focus on a row of browser.list: " + nameOf(rig, row));
        if (list == nullptr || row == nullptr)
            return;
        const auto listed = AccessTree::elementOf(*list);
        expect(listed.role == juce::AccessibilityRole::list && listed.name.contains("sound"), "a list named with its count: " + AccessTree::line(listed));
        const auto first = AccessTree::elementOf(*row);
        expect(first.role == juce::AccessibilityRole::listItem && first.state.isSelected() && first.description.isNotEmpty(),
               "the cursor's row: a selected list item, its style in the description: " + AccessTree::line(first));
        const auto was = row->getTitle();
        (void) rig.press("Down");
        auto* next = focus::current();
        expect(next != nullptr && list->isParentOf(next) && next->getTitle() != was && AccessTree::elementOf(*next).state.isSelected(),
               "Down: the focus on the next row: " + nameOf(rig, next));
        (void) rig.press("Up");
        expect(focus::current() != nullptr && focus::current()->getTitle() == was, "Up: back: " + nameOf(rig, focus::current()));

        // a filter column: its chosen row a selected list item, the column a list named by its head
        juce::Component* stop = nullptr;
        juce::String stopName;
        for (const auto& e : board.map().all())
            if (auto* c = board.map().find(e.name); stop == nullptr && c != nullptr && e.valueText && e.valueText().startsWith("filter row")
                                                     && c->isVisible() && c->getWantsKeyboardFocus())
            {
                stop = c;
                stopName = e.name + ": " + e.valueText();
            }
        expect(stop != nullptr, "a filter column's stop");
        logMessage("the first filter column's stop: " + stopName);
        if (stop != nullptr)
        {
            const auto column = AccessTree::elementOf(*stop->getParentComponent());
            expect(column.role == juce::AccessibilityRole::list && juce::StringArray { "Room", "Kind", "Made with", "Source", "Family" }.contains(column.name),
                   "the column a list named by its head: " + AccessTree::line(column));
            focus::moveTo(*stop, focus::How::keys);
            rig.panel->frameNow();
            (void) rig.press("Home");
            auto* chosen = focus::current();
            expect(chosen != nullptr && AccessTree::elementOf(*chosen).state.isSelected() && chosen->getWantsKeyboardFocus(),
                   "Home: the first row chosen, selected, the column's one stop: " + nameOf(rig, chosen));
            if (chosen == nullptr)
                return;
            const auto text = chosen->getTitle();
            (void) rig.press("Down");
            auto* moved = focus::current();
            expect(moved != nullptr && moved != chosen && moved->getParentComponent() == chosen->getParentComponent()
                       && AccessTree::elementOf(*moved).state.isSelected(),
                   "Down: the next row chosen, the focus on it: " + nameOf(rig, moved));
            (void) rig.press("Up");
            expect(focus::current() != nullptr && focus::current()->getTitle() == text, "Up: back on " + text + ": " + nameOf(rig, focus::current()));
        }

        // the search's count, said once the typing rests
        board.browser().typeSearch("zzqqxx");
        board.sayWaitingNow();
        expectEquals(lastSaid(rig), juce::String("No sounds found"), "a search with nothing found");
        board.browser().typeSearch("a");
        board.sayWaitingNow();
        expect(lastSaid(rig).endsWith(" sounds") || lastSaid(rig) == "1 sound", "a search's count: " + lastSaid(rig));
        board.browser().typeSearch({});
        (void) rig.press("Escape");
        rig.synth->setCurrentProgram(presetIndex("Supersaw"));
        rig.panel->frameNow();
    }

    static void addRouting(Rig& rig, const juce::String& source)
    {
        rig.openLid(0);
        rig.focusOn("card.A.P2.knob.1");
        (void) rig.press("Shift+F10");
        (void) rig.panel->clickForMcp("card.A.P2.knob.1.menu.Modulate with");
        (void) rig.panel->clickForMcp("card.A.P2.knob.1.menu.Modulate with." + source);
        rig.panel->frameNow();
        (void) rig.press("Escape");
    }

    std::vector<juce::Component*> matrixStops(Rig& rig)
    {
        for (const auto& r : rig.board().regions())
            if (r.name == "Matrix")
                return r.controls;
        return {};
    }

    KEYS_TEST_APART void matrix(Rig& rig)
    {
        beginTest("The Matrix: a list of routings, one Tab stop on the cursor's row and then its own parts in order; the arrows move it; the grid's knobs sliders with their amounts, the arrows between its cells");
        addRouting(rig, "Voice LFO 1");
        addRouting(rig, "Env 3"); // 0.31.0: Env 2 reaches every Ladder's cutoff by EG int already, so Modulate with leaves it out
        rig.openLid(2);
        (void) rig.panel->clickForMcp("matrix.list"); // WP16: the grid shows first
        rig.panel->frameNow();
        auto stops = matrixStops(rig);
        int items = 0;
        for (auto* c : stops)
            items += AccessTree::elementOf(*c).role == juce::AccessibilityRole::listItem ? 1 : 0;
        expectEquals(items, 1, "one row a Tab stop");
        auto* rows = rig.named("matrix.rows");
        expect(rows != nullptr && AccessTree::elementOf(*rows).role == juce::AccessibilityRole::list && AccessTree::elementOf(*rows).name.endsWith("routings"),
               "matrix.rows: " + (rows != nullptr ? AccessTree::line(AccessTree::elementOf(*rows)) : juce::String("none")));
        auto* first = rig.named("matrix.row.1");
        auto* second = rig.named("matrix.row.2");
        expect(first != nullptr && second != nullptr, "two rows");
        if (first == nullptr || second == nullptr)
            return;
        const auto one = AccessTree::elementOf(*first);
        expect(one.role == juce::AccessibilityRole::listItem && one.name.contains(" → ") && one.description.contains(", 1 of "),
               "a row: its routing's name, its place: " + AccessTree::line(one));
        focus::moveTo(*first, focus::How::keys);
        rig.panel->frameNow();
        (void) rig.press("Down");
        expect(focus::current() == second && AccessTree::elementOf(*second).state.isSelected(), "Down: the next routing selected and focused: " + nameOf(rig, focus::current()));
        stops = matrixStops(rig);
        expect(focus::stopOf(stops, second) >= 0 && std::find(stops.begin(), stops.end(), first) == stops.end(), "the Tab stop moved with it");
        juce::StringArray walked;
        for (int i = 0; i < 5; ++i)
        {
            (void) rig.press("Tab");
            walked.add(nameOf(rig, focus::current()));
        }
        expectEquals(walked.joinIntoString(" "), juce::String("matrix.row.2.source matrix.row.2.amount matrix.row.2.via matrix.row.2.curve matrix.row.2.remove"),
                     "Tab from the row: its own parts, left to right");
        focus::moveTo(*second, focus::How::keys);
        (void) rig.press("Home");
        expect(focus::current() == first, "Home: the first row: " + nameOf(rig, focus::current()));

        // the grid
        (void) rig.panel->clickForMcp("matrix.grid");
        rig.panel->frameNow();
        stops = matrixStops(rig);
        juce::Component* lens = nullptr;
        int lenses = 0;
        for (auto* c : stops)
            if (nameOf(rig, c).startsWith("matrix.cell."))
            {
                lens = c;
                ++lenses;
            }
        expectEquals(lenses, 1, "one cell a Tab stop (the APG's grid)");
        auto* group = rig.named("matrix.cells");
        expect(group != nullptr && AccessTree::elementOf(*group).role == juce::AccessibilityRole::group && AccessTree::elementOf(*group).name.endsWith("routings"),
               "matrix.cells: " + (group != nullptr ? AccessTree::line(AccessTree::elementOf(*group)) : juce::String("none")));
        if (lens != nullptr)
        {
            const auto e = AccessTree::elementOf(*lens);
            expect(e.role == juce::AccessibilityRole::slider && e.name.contains(" → ") && e.value.endsWith(" %"),
                   "a knob, a slider named by its routing, its amount its value: " + AccessTree::line(e));
            focus::moveTo(*lens, focus::How::keys);
            rig.panel->frameNow();
            bool moved = false;
            for (const auto* k : { "Right", "Down", "Left", "Up" })
                if (! moved)
                {
                    (void) rig.press(k);
                    moved = focus::current() != lens && nameOf(rig, focus::current()).startsWith("matrix.cell.");
                }
            expect(moved, "an arrow to another lens: " + nameOf(rig, focus::current()));
        }
        (void) rig.panel->clickForMcp("matrix.list");
        rig.panel->frameNow();
    }

    KEYS_TEST_APART void knob(Rig& rig)
    {
        beginTest("A knob's description: what modulates it and by how much; the controller's knob on it; the knobs moving to another card said");
        rig.openLid(0);
        auto* knob = rig.named("card.A.P2.knob.1");
        expect(knob != nullptr, "card.A.P2.knob.1");
        if (knob != nullptr)
        {
            const auto e = AccessTree::elementOf(*knob);
            // Env 3 came by Modulate with on Cutoff at 12 kHz, near its top: -25 % (WP15's polish, the swing kept whole;
            // 0.31.0: Env 3, as Env 2 reaches the cutoff by EG int)
            expect(e.description.contains("Modulated by ") && e.description.contains("LFO 1 25 %") && e.description.contains("Env 3 -25 %"),
                   "its movers: " + AccessTree::line(e));
        }
        namespace cm = coolsynth::midi;
        cm::ControllerMap map;
        map.link(cm::Place::knob1, { cm::ControlId::Kind::cc, 2, 21 }, cm::Encoding::absolute);
        cm::ControllerSetup::instance().useForTesting(map);
        rig.panel->frameNow();
        (void) rig.panel->clickForMcp("card.A.P2"); // the knobs follow the card pressed
        rig.panel->frameNow();
        const auto saidOnce = [&](const juce::String& prefix)
        {
            for (const auto& l : rig.board().announcer().lines())
                if (l.text.startsWith(prefix))
                    return true;
            return false;
        };
        // 0.11.0 (WP34 bundle 3): the card by its name, "Knobs: A · Ladder", not "A · P2 Ladder"
        expect(saidOnce("Knobs: A ") && lastSaid(rig).endsWith(juce::String(juce::CharPointer_UTF8("A \xc2\xb7 Ladder"))), "the knobs moved to the card said: " + lastSaid(rig));
        if (knob != nullptr)
            expect(AccessTree::elementOf(*knob).description.endsWith("Controller knob 1"),
                   "the card's first knob says the controller's knob 1 on it: " + AccessTree::line(AccessTree::elementOf(*knob)));
        rig.closeLid();
        expect(saidOnce("Knobs: Macros"), "the lid closed: the knobs on the macros said: " + lastSaid(rig));
        cm::ControllerSetup::instance().useForTesting({});
        rig.panel->frameNow();
    }

    KEYS_TEST_APART void said(Rig& rig)
    {
        beginTest("What is said: a sound loaded into one layer beside the other's names its layer");
        rig.closeLid();
        focus::moveTo(*rig.panel, focus::How::mouse);
        rig.panel->frameNow();
        int other = -1;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && other < 0; ++i)
            if (coolsynth::presets::getFactoryPreset(i).name != "Supersaw" && coolsynth::presets::getFactoryPreset(i).name != rig.synth->layerSound(0).name)
                other = i;
        focus::noteKeys();
        rig.synth->loadSoundIntoLayer(other, 1);
        rig.panel->frameNow();
        logMessage("A: " + rig.synth->layerSound(0).name + ", B: " + rig.synth->layerSound(1).name + ", the patch: " + rig.synth->getPatchName());
        expectEquals(lastSaid(rig), "Layer B: " + rig.synth->layerSound(1).name, "the layer named");
    }
};

static PanelListTests panelListTests;

/** What package 12 left, part two (TODO 56): the dialogs' painted lines as text elements, their rows as groups, the
    guided setup and the folds said, a menu's columns as groups named by their heads. */
class PanelWordsTests final : public juce::UnitTest
{
public:
    PanelWordsTests() : juce::UnitTest("Panel: dialogs' words, folds and menu columns", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A panel on Supersaw, the lid closed");
        auto rig = std::make_unique<Rig>();
        expect(rig->panel != nullptr);
        if (rig->panel == nullptr)
            return;
        prefsAndController(*rig);
        guided(*rig);
        boxes(*rig);
        folds(*rig);
        menuColumns(*rig);
        focus::moveTo(*rig->panel, focus::How::mouse);
        rig = nullptr;
    }

private:
    juce::String lastSaid(Rig& rig)
    {
        const auto& lines = rig.board().announcer().lines();
        return lines.empty() ? juce::String() : lines.back().text;
    }

    /** The group a control sits in, as a screen reader gets it. */
    AccessTree::Element groupOf(juce::Component& c)
    {
        for (auto* at = c.getParentComponent(); at != nullptr; at = at->getParentComponent())
            if (const auto e = AccessTree::elementOf(*at); e.role == juce::AccessibilityRole::group)
                return e;
        return {};
    }

    KEYS_TEST_APART void prefsAndController(Rig& rig)
    {
        beginTest("Preferences' and the controller card's rows are groups named by their labels; their words text elements; the clicks and Tab as before");
        auto& board = rig.board();
        rig.panel->showPreferences();
        rig.panel->frameNow();
        for (const auto& [partName, row] : { std::pair<const char*, const char*> { "prefs.theme.silver", "Theme" }, { "prefs.velocity.hard", "Velocity curve" },
                                         { "prefs.keyboard.off", "Keyboard size" }, { "prefs.controller", "MIDI controller" } })
            if (auto* c = rig.named(partName))
                expectEquals(groupOf(*c).name, juce::String(row), juce::String(partName) + "'s group");
            else
                expect(false, partName);
        if (auto* row = rig.named("prefs.row.Velocity curve"))
        {
            const AccessTree tree(*row);
            bool words = false;
            for (const auto& e : tree.elements())
                words = words || (e.role == juce::AccessibilityRole::staticText && e.name.isNotEmpty());
            expect(words, "the row's words inside it: " + tree.print());
        }
        else
            expect(false, "prefs.row.Velocity curve");
        // a click by name still reaches a cap inside its group (the curve already chosen: nothing of the player's changed)
        const int curve = rig.synth->velocityCurve();
        const juce::String chosen = curve == 0 ? "soft" : curve == 2 ? "hard" : "normal";
        expect(rig.panel->clickForMcp("prefs.velocity." + chosen).startsWith("Clicked"), "prefs.velocity." + chosen + " clicked");
        expectEquals(rig.synth->velocityCurve(), curve, "the same curve");
        (void) rig.press("Escape");
        expect(! board.prefs().showing(), "Escape closes Preferences");

        rig.panel->showControllerSetup();
        rig.panel->frameNow();
        if (auto* load = rig.named("controller.load"))
            expectEquals(groupOf(*load).name, juce::String("Controller presets"), "Load's group");
        if (auto* row = rig.named("controller.row.Status"))
        {
            const AccessTree tree(*row);
            bool status = false;
            for (const auto& e : tree.elements())
                status = status || (e.role == juce::AccessibilityRole::staticText && e.name.contains("Shared by the app and the plugin"));
            expect(status, "the status words in the Status group: " + tree.print());
        }
        else
            expect(false, "controller.row.Status");
        (void) rig.press("Escape");
    }

    KEYS_TEST_APART void guided(Rig& rig)
    {
        beginTest("The guided setup: its step, place, what to move, Current and what was heard as text elements; the step said, a skip says the next");
        auto& board = rig.board();
        rig.panel->showControllerSetup(true);
        rig.panel->frameNow();
        board.sayWaitingNow();
        const auto line = [&](const char* which) { auto* c = rig.named("controller.step." + juce::String(which)); return c != nullptr && c->isVisible() ? c->getTitle() : juce::String("none"); };
        expectEquals(line("number"), juce::String("Step 1 of 17"));
        expectEquals(line("place"), juce::String("Knob 1"));
        expect(line("how").startsWith("Turn the knob a little right"), line("how"));
        expect(line("current").startsWith("Current: "), line("current"));
        expect(line("heard").startsWith("Waiting for input"), line("heard"));
        if (auto* c = rig.named("controller.step.place"))
            expect(AccessTree::elementOf(*c).role == juce::AccessibilityRole::staticText, "a text element");
        expect(lastSaid(rig).startsWith("Step 1 of 17. Knob 1: Turn the knob a little right"), "the step said: " + lastSaid(rig));
        auto& card = board.controllerCard();
        if (auto* skip = card.capCalled("Skip"))
            skip->click();
        rig.panel->frameNow();
        board.sayWaitingNow();
        expect(lastSaid(rig).startsWith("Step 2 of 17. Knob 2: "), "the next step said: " + lastSaid(rig));
        expectEquals(line("number"), juce::String("Step 2 of 17"));
        // what was heard: on its line and said
        card.hearForTesting("Heard CC 74, channel 1. Now the other way, then let go.");
        rig.panel->frameNow();
        board.sayWaitingNow();
        expectEquals(line("heard"), juce::String("CC 74 ch 1 received. Turn the other way, then release."));
        expectEquals(lastSaid(rig), line("heard"), "and said");
        card.hide();
        rig.panel->frameNow();
        expectEquals(line("number"), juce::String("none"), "the lines gone with the card");
        coolsynth::midi::ControllerSetup::instance().stopAllLearning();
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
    }

    KEYS_TEST_APART void boxes(Rig& rig)
    {
        beginTest("Save sound's \"Name already in use\" and Replace's question, a small box's sound name and question: text elements");
        auto& board = rig.board();
        rig.focusOn("sound.name");
        board.smallBox().showDelete("Supersaw", board.getLocalBounds().toFloat().withSizeKeepingCentre(200.0f, 40.0f), [] {});
        rig.panel->frameNow();
        if (auto* spot = rig.named("delete.name"))
            expect(AccessTree::elementOf(*spot).role == juce::AccessibilityRole::staticText && spot->getTitle() == "Supersaw",
                   "the Delete box's sound name: " + AccessTree::line(AccessTree::elementOf(*spot)));
        else
            expect(false, "delete.name");
        (void) rig.press("Escape");
        // Save sound with a name in use: a sound in My Sounds (a folder of the test's), its name typed again
        using coolsynth::presets::MySounds;
        const juce::TemporaryFile temp;
        const auto folder = temp.getFile();
        (void) folder.createDirectory();
        MySounds::setFolderForTesting(folder);
        board.saveSound().show();
        rig.panel->frameNow();
        if (rig.named("saveSound.name") != nullptr)
        {
            const juce::String taken("Words test");
            const auto file = MySounds::fileFor(taken);
            (void) file.replaceWithText("<CoolSynthPatch name=\"Words test\"/>");
            expect(rig.panel->clickForMcp("saveSound.name", std::nullopt, taken).startsWith("Clicked"), "the name typed");
            rig.panel->frameNow();
            auto* warning = rig.named("saveSound.warning");
            expect(warning != nullptr && warning->isVisible() && AccessTree::elementOf(*warning).role == juce::AccessibilityRole::staticText
                       && warning->getTitle() == "Name already in use",
                   "the warning a text element: " + rig.valueOf("saveSound.warning"));
            board.saveSound().pressSave(); // the Replace step
            rig.panel->frameNow();
            auto* question = rig.named("saveSound.question");
            expect(question != nullptr && question->isVisible() && question->getTitle() == "Replace \"" + taken + "\"?",
                   "Replace's question a text element: " + rig.valueOf("saveSound.question"));
            if (auto* replace = rig.named("saveSound.replace"))
                expectEquals(replace->getDescription(), "Replace \"" + taken + "\"?", "and Replace's description");
        }
        else
            expect(false, "saveSound.name");
        if (board.saveSound().showing())
            board.saveSound().hide();
        rig.panel->frameNow();
        MySounds::setFolderForTesting({});
        (void) folder.deleteRecursively();
    }

    KEYS_TEST_APART void folds(Rig& rig)
    {
        beginTest("A fold opened or closed by the player is said: the keys, a card's all settings; nothing said for a fold the player did not touch");
        auto& board = rig.board();
        rig.closeLid();
        focus::noteKeys();
        board.toggleKeys();
        rig.panel->frameNow();
        expectEquals(lastSaid(rig), juce::String("Keys hidden"));
        focus::noteKeys();
        board.toggleKeys();
        rig.panel->frameNow();
        expectEquals(lastSaid(rig), juce::String("Keys shown"));
        rig.openLid(0);
        // WP39: the effects row no longer folds to a line (Rack::toggleEffects went; its lane strip folds its cards);
        // covered by SideColumnTests (WP39: a lane's name strip folds and unfolds its cards; compact read as folded)
        // 0.32.0 (D647): the › widens a card by four knobs while the row can; once it cannot, it opens the card's full
        // view, which is what is said. A card widened to every setting it has (the Ladder, P2, in the Filters' row) shows
        // its › dimmed and opens nothing, so VA 1 (G1): its 14 settings never fit the Sources' row
        const juce::String opened(" more settings open");
        const juce::String where(juce::CharPointer_UTF8("A \xc2\xb7 VA"));
        for (int i = 0; i < 6 && ! lastSaid(rig).endsWith(opened); ++i)
        {
            focus::noteKeys();
            expect(rig.panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"), "card.A.G1.grow (the ›: wider, then the full view)");
            rig.panel->frameNow();
        }
        expect(lastSaid(rig).contains(where) && lastSaid(rig).endsWith(opened), lastSaid(rig)); // by its name (0.11.0, WP34 bundle 3)
        rig.closeLid();
        // the view restored by a sound or a project: not the player's, not said
        const int count = board.announcer().count();
        focus::noteMouse();
        rig.synth->getViewState().keysFolded = ! rig.synth->getViewState().keysFolded;
        juce::Thread::sleep(2100);
        board.viewChanged();
        rig.panel->frameNow();
        expectEquals(board.announcer().count(), count, "nothing said");
        rig.synth->getViewState().keysFolded = ! rig.synth->getViewState().keysFolded;
        board.viewChanged();
        rig.panel->frameNow();
    }

    KEYS_TEST_APART void menuColumns(Rig& rig)
    {
        beginTest("A menu's columns with heads are groups named by them, their rows menu items inside; a menu without heads keeps its rows on the plate");
        auto& board = rig.board();
        auto& menu = board.menu();
        rig.openLid(2);
        if (rig.named("matrix.row.1.source") == nullptr)
        {
            rig.openLid(0);
            rig.focusOn("card.A.P2.knob.1");
            (void) rig.press("Shift+F10");
            (void) rig.panel->clickForMcp("card.A.P2.knob.1.menu.Modulate with");
            (void) rig.panel->clickForMcp("card.A.P2.knob.1.menu.Modulate with.Voice LFO 1");
            rig.panel->frameNow();
            (void) rig.press("Escape");
            rig.openLid(2);
        }
        rig.board().matrix().showGrid(false); // WP16: the grid shows first; the list's Source menu
        rig.panel->frameNow();
        rig.focusOn("matrix.row.1.source");
        (void) rig.press("Return");
        expect(menu.showing(), "Return on a routing's Source: its menu");
        if (auto* plate = menu.platePart(); plate != nullptr && menu.showing())
        {
            const AccessTree tree(*plate);
            const auto& all = tree.elements();
            juce::StringArray groups;
            bool itemsInside = false;
            for (std::size_t i = 0; i < all.size(); ++i)
                if (all[i].role == juce::AccessibilityRole::group)
                {
                    groups.add(all[i].name);
                    itemsInside = itemsInside || (i + 1 < all.size() && all[i + 1].role == juce::AccessibilityRole::menuItem && all[i + 1].depth == all[i].depth + 1);
                }
            expect(groups.contains("Macros") && groups.contains("Envelopes") && groups.contains("LFOs and random") && groups.contains("Playing"),
                   "the four heads: " + groups.joinIntoString(", "));
            expect(itemsInside, "their rows inside them: " + tree.print().substring(0, 400));
            (void) rig.press("Down");
            expect(menu.litPart() != nullptr && AccessTree::elementOf(*menu.litPart()).role == juce::AccessibilityRole::menuItem, "the keys still light a row");
        }
        (void) rig.press("Escape");
        // the slot menu: no heads, its rows on the plate
        rig.openLid(0);
        rig.focusOn("card.A.P2.type");
        (void) rig.press("Shift+F10");
        if (auto* plate = menu.platePart(); plate != nullptr && menu.showing())
        {
            const AccessTree tree(*plate);
            bool group = false, heads = false;
            for (const auto& e : tree.elements())
                group = group || e.role == juce::AccessibilityRole::group;
            for (const auto& c : menu.spec().columns)
                heads = heads || c.head.isNotEmpty();
            expect(! heads, "the slot menu has no heads");
            expect(! group, "no heads, no groups: " + tree.print().substring(0, 300));
        }
        (void) rig.press("Escape");
        rig.closeLid();
    }
};

static PanelWordsTests panelWordsTests;

/** WP12's "The check at the end": the scripted session, its announcements one exact list (TODO 56). */
class PanelSessionTests final : public juce::UnitTest
{
public:
    PanelSessionTests() : juce::UnitTest("Panel: the scripted session", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The paper's session: a sound loaded, ten Downs, Next sound, twenty arrows, the host's 8 settings for 120 frames, a search, the lid, Modulate with, a refused paste, Ctrl+Z; the lines said are exactly the list");
        auto rig = std::make_unique<Rig>();
        expect(rig->panel != nullptr);
        if (rig->panel != nullptr)
            session(*rig);
        if (rig->panel != nullptr)
            focus::moveTo(*rig->panel, focus::How::mouse);
        rig = nullptr;
    }

private:
    /** Every named knob's value events, each knob once. */
    static int allValueEvents(Rig& rig)
    {
        std::set<coolsynth::controls::Knob*> knobs;
        for (const auto& e : rig.board().map().all())
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(e.component))
                knobs.insert(k);
        int n = 0;
        for (auto* k : knobs)
            n += k->valueEventsRaised();
        return n;
    }

    KEYS_TEST_APART void session(Rig& rig)
    {
        auto& board = rig.board();
        auto& announcer = board.announcer();
        juce::StringArray expected;
        const auto saidSince = [&](int from)
        {
            juce::StringArray out;
            const auto& lines = announcer.lines();
            for (std::size_t i = lines.size() - static_cast<std::size_t>(juce::jmin(static_cast<int>(lines.size()), announcer.count() - from)); i < lines.size(); ++i)
                out.add(lines[i].text);
            return out;
        };
        // opened with a sound loaded: nothing said
        const int start = announcer.count();
        expectEquals(start, 0, "the window opening says nothing");

        // ten Downs in the sound list, the focus on its rows: ten focus moves (as many as the rows allow), nothing said.
        // 0.25.0 (D604): the list is a popup the sound's name opens, said "Sound list open"
        auto& model = rig.synth->getInterfaceModel();
        rig.openList();
        expected.add("Sound list open");
        const int listed = announcer.count();
        juce::Component* row = nullptr;
        for (const auto& r : board.regions())
            if (r.name == "Sound list")
                for (auto* c : r.controls) // 0.25.0 (D604): Browse…, the popup's foot, comes after the rows' one stop
                    if (AccessTree::elementOf(*c).role == juce::AccessibilityRole::listItem)
                        row = c;
        expect(row != nullptr && AccessTree::elementOf(*row).role == juce::AccessibilityRole::listItem, "the list's row");
        if (row == nullptr)
            return;
        focus::moveTo(*row, focus::How::keys);
        rig.panel->frameNow();
        (void) rig.press("Home");
        const int room = model.browserList().rows.size() - 1 - model.browserList().cursor;
        int moves = 0;
        for (int i = 0; i < 10; ++i)
        {
            auto* before = focus::current();
            const auto title = before != nullptr ? before->getTitle() : juce::String();
            (void) rig.press("Down");
            moves += focus::current() != nullptr && (focus::current() != before || focus::current()->getTitle() != title) ? 1 : 0;
        }
        expectEquals(moves, juce::jmin(10, room), "a focus move each Down");
        expectEquals(announcer.count(), listed, "nothing said by the list's keys");
        // the cursor loaded where it landed (D389): Supersaw again by the host's program change, two seconds after the
        // last key, so not said (the cards below are Supersaw's)
        juce::Thread::sleep(2100);
        rig.synth->setCurrentProgram(presetIndex("Supersaw"));
        rig.panel->frameNow();
        expectEquals(announcer.count(), listed, "the host's program change says nothing");

        // twenty arrows on a focused knob: no line, twenty value events from that knob alone
        auto* macro = dynamic_cast<coolsynth::controls::Knob*>(rig.named("macro.1"));
        expect(macro != nullptr, "macro.1");
        if (macro != nullptr)
        {
            const int all = allValueEvents(rig), own = macro->valueEventsRaised();
            rig.focusOn("macro.1");
            for (int i = 0; i < 20; ++i)
                (void) rig.press(i < 10 ? "Up" : "Down");
            expectEquals(macro->valueEventsRaised() - own, 20, "twenty value events from the knob");
            expectEquals(allValueEvents(rig) - all, 20, "none from any other");
        }

        // the host moves eight settings for 120 frames: nothing said, no value event
        {
            std::vector<juce::RangedAudioParameter*> moved;
            for (auto* p : rig.synth->getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p); ranged != nullptr && moved.size() < 8
                    && ranged->getParameterID().contains("cutoff"))
                    moved.push_back(ranged);
            for (auto* p : rig.synth->getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p); ranged != nullptr && moved.size() < 8
                    && std::find(moved.begin(), moved.end(), ranged) == moved.end() && ! ranged->getParameterID().startsWith("macro"))
                    moved.push_back(ranged);
            const int all = allValueEvents(rig), said = announcer.count();
            for (int f = 0; f < 120; ++f)
            {
                for (std::size_t k = 0; k < moved.size(); ++k)
                    moved[k]->setValueNotifyingHost(0.5f + 0.3f * std::sin(0.1f * static_cast<float>(f + 7 * static_cast<int>(k))));
                rig.panel->frameNow();
            }
            expectEquals(allValueEvents(rig), all, "no value event from the host's changes");
            expectEquals(announcer.count(), said, "nothing said");
        }

        // a search typed: one count
        board.typeSearch("lead");
        board.sayWaitingNow();
        {
            const auto list = rig.synth->getInterfaceModel().browserList();
            int n = 0;
            for (int i = 0; i < list.rows.size(); ++i)
                n += rig.synth->getInterfaceModel().browserRowSound(i) >= 0 ? 1 : 0;
            expected.add(n == 0 ? juce::String("No sounds found") : juce::String(n) + (n == 1 ? " sound" : " sounds"));
        }
        board.typeSearch({});
        board.sayWaitingNow();
        // 0.25.0 (D604): the popup closed before the lid (it lies over every section)
        (void) board.closeSoundList();
        expected.add("Sound list closed");

        // the lid opened; Modulate with: one notice; a refused paste: one important line; the lid closed; Ctrl+Z
        // (a line ending in "*" is matched by its start: the notice names the knob, the undo its step). 0.25.0 (D604):
        // the lid is the view switch's Editor, said "Editor shown" and "Editor hidden"
        rig.focusOn("lid");
        (void) rig.press("Return");
        expected.add("Editor shown");
        if (rig.synth->getViewState().tab != 0)
            board.showTab(0);
        rig.panel->frameNow();
        rig.focusOn("card.A.P2.knob.1");
        (void) rig.press("Shift+F10");
        (void) rig.panel->clickForMcp("card.A.P2.knob.1.menu.Modulate with");
        (void) rig.panel->clickForMcp("card.A.P2.knob.1.menu.Modulate with.Voice LFO 1");
        rig.panel->frameNow();
        expected.add("Modulation added: Voice LFO 1*");
        (void) rig.press("Escape"); // the knob's box closed, the focus back on the knob
        coolsynth::ui::clip::setText("not a CoolSynth copy");
        (void) rig.press("Ctrl+V");
        expected.add("Paste: the clipboard holds no CoolSynth copy");
        const bool refusedImportant = ! announcer.lines().empty() && announcer.lines().back().important
                                      && announcer.lines().back().text.startsWith("Paste: ");
        // 0.32.0 (D647): Play and the Editor a pair, exactly one on: Play's button hides the Editor, said "Play shown"
        rig.focusOn("view.play");
        (void) rig.press("Return");
        expected.add("Play shown");
        (void) rig.press("Ctrl+Z");
        expected.add("Undo: *");

        // Next sound: its name once
        rig.focusOn("sound.next");
        (void) rig.press("Return");
        rig.panel->frameNow();
        expected.add(rig.synth->layerSound(1).name.isEmpty() || rig.synth->layerSound(0).combination ? rig.synth->getPatchName()
                                                                                                     : "Layer A: " + rig.synth->layerSound(0).name);

        const auto said = saidSince(start);
        bool same = said.size() == expected.size();
        for (int i = 0; same && i < said.size(); ++i)
            same = expected[i].endsWith("*") ? said[i].startsWith(expected[i].dropLastCharacters(1)) : said[i] == expected[i];
        expect(same, "the lines said, exactly: " + said.joinIntoString(" | ") + "; the list: " + expected.joinIntoString(" | "));
        logMessage("said: " + said.joinIntoString(" | "));
        expect(refusedImportant, "the refused paste said as important");
    }
};

static PanelSessionTests panelSessionTests;

// The lid-open keys that turned the old screen's main knob are gone with the old parts (TODO 55): from the editor
// itself, with the lid open, the list's keys are no one's; with the lid closed they still work the list (0.25.0, D604:
// while the sound list's popup is open).
class PanelLidKeysTests final : public juce::UnitTest
{
public:
    PanelLidKeysTests() : juce::UnitTest("Panel: the open lid's list keys", "Interface") {}

    void runTest() override
    {
        beginTest("With the lid open, Up, Down, the Page keys, Home, End, Return, Escape and Backspace do nothing");
        auto rig = std::make_unique<Rig>();
        if (rig->panel == nullptr)
        {
            expect(false, "no panel");
            return;
        }
        auto& synth = *rig->synth;
        const auto values = [&]
        {
            juce::Array<float> out;
            for (auto* p : synth.getParameters())
                out.add(p->getValue());
            return out;
        };
        rig->openLid(1);
        const auto& view = synth.getViewState();
        const auto before = values();
        const auto sound = synth.getPatchName();
        const bool couldUndo = synth.canUndo();
        const auto undoLabel = synth.getUndoLabel();
        for (const char* key : { "Up", "Down", "PageUp", "PageDown", "Home", "End", "Return", "Escape", "Backspace" })
        {
            focus::moveTo(*rig->panel, focus::How::keys);
            expect(! rig->press(key), juce::String(key) + " is taken with the lid open");
            expect(view.lidOpen && view.tab == 1, juce::String(key) + " left the lid and its tab as they were");
            expect(values() == before, juce::String(key) + " moved a setting");
            expectEquals(synth.getPatchName(), sound, juce::String(key) + " changed the sound");
            expect(synth.canUndo() == couldUndo && synth.getUndoLabel() == undoLabel, juce::String(key) + " left an undo step");
        }
        expect(rig->panel->clickForMcp("escape").contains("nothing to close"), "the MCP's escape says nothing closed");
        expect(view.lidOpen, "the MCP's escape left the lid open");

        // 0.25.0 (D604): the list's keys work while its popup is open (the closed lid's lane before)
        beginTest("With the lid closed and the sound list's popup open, the same keys from the editor work the sound list");
        rig->closeLid();
        rig->openList();
        rig->board().noteListClick(&rig->board().soundList()); // a click on the list: its arrows since 0.9.5 (U5)
        focus::moveTo(*rig->panel, focus::How::keys);
        expect(rig->press("Down"), "Down moves the list");
        focus::moveTo(*rig->panel, focus::How::keys);
        expect(rig->press("Up"), "Up moves the list");
        rig = nullptr;
    }
};

static PanelLidKeysTests panelLidKeysTests;
