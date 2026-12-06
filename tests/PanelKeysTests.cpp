// Package 12 (WP12, D451): the keys and screen readers. Group "Panel: keys and focus": the focus, its mark, buttons on
// the keys, the list's keys only from the editor itself, Tab and F6; and (bundle 2) every setting from the keys. No
// window: the KeyRouter sends keys as the window's peer does, focus::current() reads where the focus went, and the
// AccessTree reads the handlers as a screen reader gets them. The processor and the editor live on the heap (MSVC Debug
// frames), each part in its own function.

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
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
#include "plugin/panel/Rack.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define KEYS_TEST_APART __declspec(noinline)
#else
 #define KEYS_TEST_APART
#endif

namespace
{
    namespace focus = coolsynth::panel::focus;
    using coolsynth::panel::KeyRouter;

    int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** A processor on Supersaw with its panel, the lid closed and the keys shown. */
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
        beginTest("Tab from the editor lands on Previous sound; Shift+Tab goes back; F6 to the next region's first control");
        focus::moveTo(*rig.panel, focus::How::mouse);
        expect(rig.press("Tab"), "the editor takes Tab");
        expect(focus::current() == rig.named("sound.previous"), "Previous sound first: " + rig.panel->focusSays());
        expect(rig.press("Tab"));
        expect(focus::current() != rig.named("sound.previous"), "Tab moves on");
        expect(rig.press("Shift+Tab"));
        expect(focus::current() == rig.named("sound.previous"), "and back");
        expect(rig.press("Shift+Tab"));
        const auto regions = rig.board().regions();
        expect(regions.size() >= 3, "regions with the lid closed");
        expect(focus::current() == regions.back().controls.back(), "Shift+Tab from the first goes round to the last");
        expect(rig.press("Tab"));
        expect(focus::current() == rig.named("sound.previous"), "and Tab round to the first");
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
        rig.focusOn("lid");
        expect(rig.press("Space") && ! view.lidOpen, "Space presses it");
        // the keys' fold
        rig.focusOn("keys.fold");
        const bool folded = view.keysFolded;
        expect(rig.press("Space") && view.keysFolded != folded, "the keys' fold");
        rig.focusOn("keys.fold");
        expect(rig.press("Return") && view.keysFolded == folded, "and back");
        // a read-out that clicks: the sound's name opens the browser
        rig.focusOn("sound.name");
        expect(rig.press("Return") && rig.board().browser().showing(), "the sound's name opens the browser");
        expect(rig.press("Escape") && ! rig.board().browser().showing(), "Escape closes it");
        // a read-out that only shows takes no keys
        if (auto* tempo = rig.named("tempo"))
            expect(! tempo->getWantsKeyboardFocus(), "the tempo is no stop of the keys");
        // the Arp box's "10 more"
        rig.focusOn("arp.more");
        const bool open = rig.board().arpBox().isOpen();
        expect(rig.press("Return") && rig.board().arpBox().isOpen() != open, "the Arp box's more");
        rig.focusOn("arp.more");
        expect(rig.press("Space") && rig.board().arpBox().isOpen() == open, "and back");
        // a card's spot and the knob's box's links, the lid open on layer A
        rig.openLid(0);
        const auto compactWords = [&] { return rig.valueOf("card.A.P1.compact"); };
        const auto before = compactWords();
        rig.focusOn("card.A.P1.compact");
        expect(rig.press("Return") && compactWords() != before, "a card's compact arrow: " + compactWords());
        rig.focusOn("card.A.P1.compact");
        expect(rig.press("Space") && compactWords() == before, "and back");
        if (auto* name = dynamic_cast<coolsynth::panel::Clickable*>(rig.named("card.A.P1.knob.1.name")))
            name->click();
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
        rig.panel->frameNow();
        focus::moveTo(*rig.panel, focus::How::mouse);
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
        (void) rig.synth->undo();
        focus::moveTo(*rig.panel, focus::How::mouse);
    }

    KEYS_TEST_APART void markPictures(Rig& rig)
    {
        beginTest("Pictures: the mark on a cap, a macro knob, a card knob, a small knob, a glass block, in both looks");
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto shoot = [&](const juce::String& name, const juce::String& file, bool lid, int theme)
        {
            if (lid)
                rig.openLid(0);
            else
                rig.closeLid();
            rig.focusOn(name);
            auto& board = rig.board();
            auto& mark = board.focusMark();
            expect(mark.isVisible(), "the mark round " + name);
            const auto area = mark.getBounds().expanded(18).getIntersection(board.getLocalBounds());
            auto image = board.createComponentSnapshot(area, true, 3.0f);
            const auto out = folder.getChildFile("panel-focus-" + file + (theme == 1 ? "-silver" : "") + ".png");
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
            shoot("glass.A.G1", "glass", false, t);
            shoot("card.A.P1.knob.1", "card-knob", true, t);
        }
        // a small knob: a master effect's card made very narrow (two steps down, as the rack's pictures do)
        rig.openLid(0);
        juce::String slim;
        for (int f = 1; f <= 6 && slim.isEmpty(); ++f)
            if (const auto card = "card.M.F" + juce::String(f); rig.named(card + ".compact") != nullptr && rig.named(card + ".knob.1") != nullptr)
                slim = card;
        expect(slim.isNotEmpty(), "Supersaw has a master effect");
        if (slim.isNotEmpty())
        {
            (void) rig.panel->clickForMcp(slim + ".compact");
            (void) rig.panel->clickForMcp(slim + ".compact");
            rig.panel->frameNow();
            for (int t = 0; t < 2; ++t)
            {
                rig.board().setSkin(t, true);
                shoot(slim + ".knob.1", "small-knob", true, t);
            }
            (void) rig.panel->clickForMcp(slim + ".compact"); // back to whole
            rig.panel->frameNow();
        }
        rig.board().setSkin(0, true);
        rig.closeLid();
    }
};

static PanelKeysTests panelKeysTests;
