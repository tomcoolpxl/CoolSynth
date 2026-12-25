// The new panel's shell (D375, interface package WP04): its knobs worked with the mouse, its frames, what it costs to
// draw, and the window's size. Group "Panel".

#include <algorithm>
#include <map>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/SlotClipboard.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/FrameClock.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Menu.h"
#include "midi/ControllerSetup.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

namespace
{
    using coolsynth::controls::Knob;

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at, juce::ModifierKeys mods, int clicks = 1, bool dragged = false)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, clicks, dragged);
    }

    int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }
}

class PanelTests final : public juce::UnitTest
{
public:
    PanelTests() : juce::UnitTest("Panel", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The panel opens on Supersaw with its knobs in the map"); // a part before the first check: first in a run too
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto* macro = dynamic_cast<Knob*>(board.map().find("macro.1"));
        auto* brightness = dynamic_cast<Knob*>(board.map().find("brightness"));
        expect(macro != nullptr && brightness != nullptr, "the knobs are in the map");
        if (macro == nullptr || brightness == nullptr)
            return;
        auto* macroParameter = macro->parameter();
        expect(macroParameter != nullptr, "macro 1 has its setting");
        if (macroParameter == nullptr)
            return;

        beginTest("One drag of a macro knob is one undo step; Ctrl+Z puts it back");
        {
            macro->setFromOutside(0.2f);
            const float before = macroParameter->getValue();
            const auto centre = macro->centre();
            macro->mouseDown(mouseAt(*macro, centre, juce::ModifierKeys::leftButtonModifier));
            for (int i = 1; i <= 30; ++i) // 90 design pixels up: half the range
                macro->mouseDrag(mouseAt(*macro, centre.translated(0.0f, -3.0f * static_cast<float>(i)), juce::ModifierKeys::leftButtonModifier, 1, true));
            macro->mouseUp(mouseAt(*macro, centre.translated(0.0f, -90.0f), {}, 1, true));
            expectWithinAbsoluteError(macroParameter->getValue(), before + 0.5f, 0.01f, "180 design pixels for the whole range");
            expectWithinAbsoluteError(macro->value(), macroParameter->getValue(), 1.0e-6f, "the knob shows it at once, from its own mouse events");
            expect(editor->keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)), "Ctrl+Z");
            expectWithinAbsoluteError(macroParameter->getValue(), before, 1.0e-4f, "the whole drag undone at once");
            expect(editor->keyPressed(juce::KeyPress('y', juce::ModifierKeys::commandModifier, 0)), "Ctrl+Y");
            expectWithinAbsoluteError(macroParameter->getValue(), before + 0.5f, 0.01f, "and done again");

            // Shift: 800 design pixels for the whole range
            const float fine = macroParameter->getValue();
            macro->mouseDown(mouseAt(*macro, centre, juce::ModifierKeys::leftButtonModifier));
            macro->mouseDrag(mouseAt(*macro, centre.translated(0.0f, 80.0f), juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier), 1, true));
            macro->mouseUp(mouseAt(*macro, centre.translated(0.0f, 80.0f), {}, 1, true));
            expectWithinAbsoluteError(macroParameter->getValue(), fine - 0.1f, 0.005f, "with Shift, 80 pixels are a tenth");
        }

        beginTest("Double-click resets; a typed \"50\" sets a percentage knob to half; the wheel nudges by a fiftieth");
        {
            macro->setFromOutside(0.8f);
            macro->mouseDoubleClick(mouseAt(*macro, macro->centre(), juce::ModifierKeys::leftButtonModifier, 2));
            expectWithinAbsoluteError(macroParameter->getValue(), macroParameter->getDefaultValue(), 1.0e-6f, "back to its default");
            expect(macroParameter->getCurrentValueAsText().endsWith("%"), "a percentage: " + macroParameter->getCurrentValueAsText());
            expect(macro->setTypedText("50"));
            expectWithinAbsoluteError(macroParameter->getValue(), 0.5f, 0.005f, "typed 50: " + macroParameter->getCurrentValueAsText());
            // a double-click on the number resets as all over the knob (WP15 bundle 6); Ctrl-click and Enter open the
            // small text box; Escape leaves it
            macro->mouseDoubleClick(mouseAt(*macro, macro->numberArea().getCentre(), juce::ModifierKeys::leftButtonModifier, 2));
            expect(! macro->typing(), "no text box from a double-click on the number");
            expectWithinAbsoluteError(macroParameter->getValue(), macroParameter->getDefaultValue(), 1.0e-6f, "a double-click on the number resets");
            expect(macro->setTypedText("50"));
            macro->mouseDown(mouseAt(*macro, macro->numberArea().getCentre(), juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier)));
            macro->mouseUp(mouseAt(*macro, macro->numberArea().getCentre(), juce::ModifierKeys::commandModifier));
            expect(macro->typing(), "Ctrl-click: the text box over the number");
            expectWithinAbsoluteError(macroParameter->getValue(), 0.5f, 0.005f, "a Ctrl-click does not move it");
            // the text box tells of Escape and Enter by a message (JUCE posts them): their handlers are called here
            if (auto* box = macro->typingEditor(); box != nullptr && box->onEscapeKey)
                box->onEscapeKey();
            expect(! macro->typing(), "Escape left it");
            expect(macro->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter opens it");
            expect(macro->typing());
            if (auto* box = macro->typingEditor())
            {
                box->setText("25");
                if (box->onReturnKey)
                    box->onReturnKey();
            }
            expectWithinAbsoluteError(macroParameter->getValue(), 0.25f, 0.005f, "Enter set 25");
            juce::MouseWheelDetails notch {};
            notch.deltaY = 0.234375f; // one notch up, as Windows gives it
            const float wheeled = macroParameter->getValue();
            macro->mouseWheelMove(mouseAt(*macro, macro->centre(), {}), notch);
           #if JUCE_WINDOWS
            expectWithinAbsoluteError(macroParameter->getValue(), wheeled + 0.02f, 1.0e-4f, "a fiftieth");
           #else
            expect(macroParameter->getValue() > wheeled);
           #endif
        }

        board.setShowingForTesting(true);
        double now = 0.0;
        auto frame = [&] { now += 1.0 / 60.0; board.frame(now); };

        beginTest("Brightness reads a signed number with zero at its middle (D377)");
        {
            auto* p = brightness->parameter();
            expect(p != nullptr);
            if (p != nullptr)
            {
                p->setValueNotifyingHost(0.5f);
                frame();
                expectEquals(brightness->valueText(), juce::String("0 %"), "at the middle");
                expect(brightness->hint().contains("0 %"), "and so on the hint line");
                p->setValueNotifyingHost(0.65f);
                frame();
                expectEquals(brightness->valueText(), juce::String("+30 %"), "above it");
                p->setValueNotifyingHost(0.35f);
                frame();
                expectEquals(brightness->valueText(), juce::String("-30 %"), "below it");
                p->setValueNotifyingHost(0.5f);
                frame();
            }
        }

        beginTest("The mouse rests on a row that a click makes anew: no crash, and the hint line lets the old row's words go");
        {
            auto& model = synth->getInterfaceModel();
            if (! board.soundListOpen())
                board.openBrowser(); // 0.25.0 (D604): the list is the popup under the sound's name
            model.openHomeFor(0);
            model.back(); // the rooms
            frame();
            const auto list = model.list();
            const int at = list.rows.indexOf("Main Stage");
            expect(at >= 0, "a room's row: " + list.rows.joinIntoString(", "));
            auto* row = board.map().find("row." + juce::String(at + 1));
            expect(row != nullptr && row->isVisible(), "the room's row in the map, in view");
            if (row != nullptr)
            {
                const auto words = row->getHelpText();
                board.setNotice({}, 1); // the Ctrl+Z above names its step on the hint line for 4 s (WP15 E9): gone first
                board.mouseEnter(mouseAt(*row, row->getLocalBounds().getCentre().toFloat(), {})); // as the board's mouse listener hears it
                board.mouseMove(mouseAt(*row, row->getLocalBounds().getCentre().toFloat(), {}));
                expectEquals(board.hintLine().says(), words, "the hint line names the row under the mouse");
                if (auto* clickable = dynamic_cast<coolsynth::panel::Clickable*>(row))
                    clickable->click(); // into the room: its rows are made anew, this one deleted inside its own click
                expect(model.inCategory(), "in the room");
                frame();
                frame();
                expect(board.hintLine().says() != words, "the deleted row's words are gone: " + board.hintLine().says());
            }
            (void) board.closeSoundList();
        }

        beginTest("A click on a row, a button or the panel's ground leaves the computer's keys with the editor, not the search field");
        {
            // Seen in the running app (WP04's check): JUCE hands the keys of a click on something that takes none to the
            // first control that does, the search field, which then swallows a DAW's space bar and the list's keys.
            using coolsynth::panel::Board;
            auto* search = board.map().find("search");
            expect(search != nullptr);
            expect(board.map().find("list.row.1") != nullptr && board.map().find("list.row.1") == board.map().find("row.1"), "list.row.1, row.1 its second name (WP10)");
            for (const char* nameText : { "row.1", "list.byRoom", "sound.next", "prefs", "lid", "view.keys", "view.play", "keyboard", "soundList", "playStrip", "hintLine", "keysRow" })
            {
                auto* c = board.map().find(nameText);
                expect(c != nullptr, juce::String(nameText) + " is in the map");
                if (c == nullptr)
                    continue;
                expect(! c->getMouseClickGrabsKeyboardFocus(), juce::String(nameText) + ": a click on it moves no keys by itself");
                expect(! Board::keepsKeys(c), juce::String(nameText) + ": the board gives the keys to the editor");
            }
            expect(Board::keepsKeys(macro), "a knob keeps the keys, for its typed value");
            expect(search != nullptr && Board::keepsKeys(search), "the search field keeps the keys, for its text");
            if (search != nullptr && search->getNumChildComponents() > 0)
                expect(Board::keepsKeys(search->getChildComponent(0)), "and so does what lies inside it");
        }

        beginTest("A window closed but still showing: no paint for half a second, and the clock slows to four frames a second");
        {
            juce::Component dummy;
            int frames = 0;
            coolsynth::panel::FrameClock clock(dummy, [&frames](double) { ++frames; });
            clock.repaintAsked();
            for (int i = 0; i <= 30; ++i) // half a second at 60 frames
                clock.tick(i / 60.0);
            expect(clock.asleep(), "asleep after half a second of repaints with no paint");
            frames = 0;
            for (int i = 31; i < 91; ++i) // one more second
                clock.tick(i / 60.0);
            expect(frames >= 3 && frames <= 5, "about four frames a second: " + juce::String(frames));
            clock.paintArrived();
            expect(! clock.asleep(), "awake when a paint arrives");
        }
        board.setShowingForTesting(false);
        board.frame(now += 1.0); // not showing: the tap is not wanted
        expect(! synth->getLiveState().wanted(), "a window not showing does not want the live tap");
    }
};

static PanelTests panelTests;

#if JUCE_MSVC
 #define HINT_TEST_APART __declspec(noinline)
#else
 #define HINT_TEST_APART
#endif

// Preferences in the etched look, two columns (D399): every row of the old card, in its column, nothing cut at the
// longest words, each control doing what it did, and a click on the CPU reading opening it. Pictures beside the test
// program: prefs-host, prefs-app, prefs-longest, prefs-longest-keys-hidden, each also -silver.
class PanelPrefsTests final : public juce::UnitTest
{
public:
    PanelPrefsTests() : juce::UnitTest("Panel: Preferences", "Interface") {}

    using Prefs = coolsynth::panel::Prefs;
    using CapButton = coolsynth::panel::CapButton;

    /** A cap on the plate, in its row's group or not (the rows are groups since TODO 56). */
    static CapButton* capIn(juce::Component& holder, const juce::String& text)
    {
        for (auto* c : holder.getChildren())
        {
            if (auto* b = dynamic_cast<CapButton*>(c); b != nullptr && b->isVisible() && b->text() == text)
                return b;
            if (c->isVisible())
                if (auto* inside = capIn(*c, text))
                    return inside;
        }
        return nullptr;
    }

    static CapButton* capCalled(Prefs& prefs, const juce::String& text) { return capIn(prefs.plateSection(), text); }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Preferences opens over the panel");
        coolsynth::midi::ControllerSetup::instance().useForTesting({}); // nothing written to this computer's setup
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->rememberMultiCore = [](bool) {};       // nor to its plugin options
        synth->rememberHighQuality = [](bool) {};     // (0.27.0's Quality too)
        synth->rememberVelocityCurve = [](int) {};
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        // 0.25.0 (D604): the closed lid's height and over: Play and Keys shown, Controls and Editor hidden (590)
        auto& view = synth->getViewState();
        view.lidOpen = false;
        view.macrosOpen = false;
        view.playOpen = true;
        view.keysFolded = false;
        panel->board().viewChanged();
        panel->frameNow();
        controls(*panel, *synth, *editor);
        cpuClick(*panel);
    }

    HINT_TEST_APART void controls(PanelEditor& panel, SynthAudioProcessor& synth, juce::AudioProcessorEditor& editor)
    {
        auto& board = panel.board();
        auto& prefs = board.prefs();
        const auto click = [&panel](const juce::String& nameText) { return panel.clickForMcp(nameText).startsWith("Clicked"); };
        int audioOpened = 0, saved = 0, setups = 0, resets = 0, themes = 0;
        bool mcpOn = false;
        synth.showAudioSettings = [&audioOpened] { ++audioOpened; };
        synth.chooseMcpServer = [&mcpOn](bool on) { mcpOn = on; };
        synth.mcpServerOn = [&mcpOn] { return mcpOn; };
        synth.mcpServerStatus = [] { return juce::String("Off"); };
        const auto actions = prefs.actions;
        prefs.actions.saveSound = [&saved] { ++saved; }; // the real one opens the Save sound box (PanelBrowserTests)
        prefs.actions.controllerSetup = [&setups] { ++setups; };
        prefs.actions.resetDone = [&resets, real = actions.resetDone] { ++resets; if (real) real(); };
        prefs.actions.theme = [&themes, real = actions.theme](int t) { ++themes; if (real) real(t); };

        beginTest("Each control does what the old card's did");
        panel.showPreferences();
        for (const char* nameText : { "prefs.close", "prefs.controller", "prefs.saveSound", "prefs.keyboard.off", "prefs.keyboard.61", "prefs.multicore.auto", "prefs.multicore.off",
                                  "prefs.velocity.soft", "prefs.velocity.normal", "prefs.velocity.hard", "prefs.theme.graphite", "prefs.theme.silver",
                                  "prefs.valueArcs.on", "prefs.valueArcs.off", "prefs.windowSize.75", "prefs.windowSize.100", "prefs.windowSize.125",
                                  "prefs.windowSize.150", "prefs.windowSize.200", "prefs.windowSize.says" })
            expect(board.map().find(nameText) != nullptr, juce::String("named ") + nameText);
        expect(click("prefs.keyboard.61"));
        expectEquals(coolsynth::midi::ControllerSetup::instance().keyboardKeys(), 61, "your keyboard's 61 keys");
        panel.frameNow();
        expect(panel.describeForMcp().contains("prefs.keyboard.61: button, 61 (chosen)"), "its lens lit");
        expect(click("prefs.keyboard.off"));
        expectEquals(coolsynth::midi::ControllerSetup::instance().keyboardKeys(), 0);
        expect(click("prefs.multicore.off") && ! synth.multiCore(), "Multicore off");
        expect(click("prefs.multicore.auto") && synth.multiCore(), "and on");
        // 0.27.0: Quality, High prepares the engine again at once when prepared (here not: taken up at the next prepare)
        expect(click("prefs.quality.high") && synth.highQuality(), "Quality High");
        panel.frameNow();
        expect(panel.describeForMcp().contains("prefs.quality.high: button, High (chosen)"), "its lens lit");
        expect(click("prefs.quality.standard") && ! synth.highQuality(), "and Standard");
        expect(click("prefs.velocity.hard") && synth.velocityCurve() == SynthAudioProcessor::hardCurve, "a hard curve");
        expect(click("prefs.velocity.soft") && synth.velocityCurve() == SynthAudioProcessor::softCurve, "a soft curve");
        expect(click("prefs.velocity.normal") && synth.velocityCurve() == SynthAudioProcessor::normalCurve, "normal");
        // WP29: the row reads Fresh and Ice; their MCP names stay prefs.theme.graphite and .silver, the saved number too
        expect(panel.describeForMcp().contains("prefs.theme.graphite: button, Fresh"), "the Theme row's first choice reads Fresh");
        expect(panel.describeForMcp().contains("prefs.theme.silver: button, Ice"), "its second reads Ice");
        expect(click("prefs.theme.silver") && synth.panelTheme() == 1 && themes == 1, "Ice");
        expect(click("prefs.theme.graphite") && synth.panelTheme() == 0, "Fresh");
        expect(click("prefs.valueArcs.off") && ! synth.panelValueMarks() && ! board.skin().valueMarks, "no value arcs");
        expect(click("prefs.valueArcs.on") && synth.panelValueMarks(), "value arcs");
        if (auto* audio = capCalled(prefs, juce::String(juce::CharPointer_UTF8("Audio and MIDI settings\xe2\x80\xa6"))))
            audio->click();
        expectEquals(audioOpened, 1, "Audio and MIDI settings opened");
        expect(prefs.showing(), "Preferences stays open behind them");
        // "On": the arcs' (on already) and the MCP server's
        for (auto* row : prefs.plateSection().getChildren()) // the rows' groups (TODO 56)
            for (auto* c : row->getChildren())
                if (auto* b = dynamic_cast<CapButton*>(c); b != nullptr && b->isVisible() && b->text() == "On")
                    b->click();
        expect(mcpOn, "the MCP server on");
        // Reset: it asks, Cancel goes back, Reset resets and closes
        synth.setCurrentProgram(presetIndex("Supersaw"));
        if (auto* reset = capCalled(prefs, juce::String(juce::CharPointer_UTF8("Reset sound\xe2\x80\xa6"))))
            reset->click();
        expect(prefs.confirmingReset() && capCalled(prefs, "Cancel") != nullptr && capCalled(prefs, "Reset") != nullptr, "Reset asks first");
        if (auto* cancel = capCalled(prefs, "Cancel"))
            cancel->click();
        expect(! prefs.confirmingReset() && synth.getPatchName() == "Supersaw", "Cancel: nothing reset");
        if (auto* reset = capCalled(prefs, juce::String(juce::CharPointer_UTF8("Reset sound\xe2\x80\xa6"))))
            reset->click();
        if (auto* yes = capCalled(prefs, "Reset"))
            yes->click();
        expect(resets == 1 && synth.getPatchName() == SynthAudioProcessor::startSoundName && ! prefs.showing(), "Reset: the start sound, closed");
        // Save sound and the controller setup close it and open theirs
        panel.showPreferences();
        if (auto* save = capCalled(prefs, juce::String(juce::CharPointer_UTF8("Save sound\xe2\x80\xa6"))))
            save->click();
        expect(saved == 1 && ! prefs.showing(), "Save sound");
        panel.showPreferences();
        expect(click("prefs.controller") && setups == 1 && ! prefs.showing(), "the controller setup");
        // closed by its ×, by Escape, by a click beside it
        panel.showPreferences();
        expect(click("prefs.close") && ! prefs.showing(), "the ×");
        expect(board.map().find("prefs.close") == nullptr, "its names gone with it");
        panel.showPreferences();
        expect(editor.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! prefs.showing(), "Escape");
        panel.showPreferences();
        prefs.mouseDown(mouseAt(prefs, { 5.0f, 5.0f }, juce::ModifierKeys::leftButtonModifier));
        expect(! prefs.showing(), "a click beside it");
        prefs.actions = actions;
        synth.showAudioSettings = nullptr;
        synth.chooseMcpServer = nullptr;
        synth.mcpServerOn = nullptr;
        synth.mcpServerStatus = nullptr;
    }

    HINT_TEST_APART void cpuClick(PanelEditor& panel)
    {
        auto& board = panel.board();
        beginTest("A click on the Play strip's CPU reading opens Preferences (D399)");
        auto* load = board.map().find("load");
        expect(load != nullptr && ! board.prefs().showing());
        if (load == nullptr)
            return;
        bool self = false, children = false;
        load->getInterceptsMouseClicks(self, children);
        expect(self, "the mouse finds it");
        load->mouseUp(mouseAt(*load, load->getLocalBounds().getCentre().toFloat(), {}));
        expect(board.prefs().showing(), "a click opens Preferences");
        board.prefs().hide();
        expect(panel.clickForMcp("load").startsWith("Clicked") && board.prefs().showing(), "and the MCP's click");
        board.prefs().hide();
        expect(panel.clickForMcp("tempo").startsWith("Not clicked"), "the tempo only shows");
    }
};

static PanelPrefsTests panelPrefsTests;

// The menus in the etched look (D402): each menu the panel opens, its rows, its current choice's lens, a pick by the
// mouse and by the keys, Escape and a click outside, and that it lies inside the window. Pictures beside the test
// program: menu-type, menu-curve, menu-via, menu-source, menu-sample, menu-learn, each also -silver.
class PanelMenusTests final : public juce::UnitTest
{
public:
    PanelMenusTests() : juce::UnitTest("Panel: menus", "Interface") {}

    using Menu = coolsynth::panel::Menu;

    static const Menu::Shown* rowCalled(Menu& menu, const juce::String& text)
    {
        static Menu::Shown found;
        for (const auto& r : menu.rows())
            if (r.text == text)
            {
                found = r;
                return &found;
            }
        return nullptr;
    }

    void pickByMouse(Menu& menu, const juce::String& text)
    {
        const auto* row = rowCalled(menu, text);
        expect(row != nullptr, "a row " + text);
        if (row == nullptr)
            return;
        const auto at = row->area.getCentre();
        menu.mouseMove(mouseAt(menu, at, {}));
        expect(rowCalled(menu, text)->lit, "the row under the mouse lit");
        menu.mouseDown(mouseAt(menu, at, juce::ModifierKeys::leftButtonModifier));
        menu.mouseUp(mouseAt(menu, at, {}));
    }

    /** Inside the board with its shadow; its sizes logged. */
    void inside(PanelEditor& panel, const juce::String& what)
    {
        auto& board = panel.board();
        auto& menu = board.menu();
        const auto plate = menu.plateArea();
        expect(board.getLocalBounds().toFloat().contains(plate.withHeight(plate.getHeight() + 11.0f)), what + ": inside the window " + plate.toString());
        logMessage(what + ": " + juce::String(plate.getWidth(), 1) + " by " + juce::String(plate.getHeight(), 1) + " in a board " + juce::String(board.getHeight())
                   + " high, " + juce::String(static_cast<int>(menu.spec().columns.size())) + " column(s), at " + plate.toString());
        tallest = juce::jmax(tallest, plate.getHeight());
        widest = juce::jmax(widest, plate.getWidth());
    }

    HINT_TEST_APART void shoot(PanelEditor& panel, const juce::String& state)
    {
        auto& board = panel.board();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto file = folder.getChildFile("menu-" + state + (board.skin().colours.plate == coolsynth::kit::ice().plate ? "-ice" : "") + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
    }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The panel opens");
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        shownEditor = editor.get();
        // 0.25.0 (D604): the closed lid's face: Editor hidden, Controls (the macro knobs the menus open on) and Play shown,
        // Keys shown (676)
        auto& view = synth->getViewState();
        view.lidOpen = false;
        view.macrosOpen = true;
        view.playOpen = true;
        view.keysFolded = false;
        panel->board().viewChanged();
        panel->frameNow();
        for (int theme = 0; theme < 2; ++theme)
        {
            panel->board().prefs().actions.theme(theme);
            learn(*panel);
            knobMenus(*panel, *synth);
            slotMenus(*panel, *synth);
            locks(*panel, *synth);
            types(*panel, *synth);
            matrix(*panel, *synth);
            sample(*panel, *synth);
        }
        panel->board().prefs().actions.theme(0);
        logMessage("the tallest menu " + juce::String(tallest, 1) + ", the widest " + juce::String(widest, 1));
    }

    static juce::StringArray textsOf(const std::vector<Menu::Shown>& rows, bool withDim = false)
    {
        juce::StringArray texts;
        for (const auto& r : rows)
            texts.add(r.text + (withDim && ! r.enabled ? juce::String(" (dim)") : juce::String()));
        return texts;
    }

    HINT_TEST_APART void learn(PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& menu = board.menu();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));
        beginTest("The knob menu (WP11): its rows, the place as its head, Escape, a click outside; inside the window with the Editor hidden");
        // 0.32.0 (D647): each pass from the Play view (Play and the Editor a pair: the passes before left the Editor on),
        // Supersaw loaded again so its rows are laid out afresh (a paste and its undo before leave the cards' sizes held)
        panel.getAudioProcessor()->setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        (void) panel.clickForMcp("view.play");
        panel.frameNow();
        auto* macro = dynamic_cast<Knob*>(board.map().find("macro.1"));
        auto* glide = dynamic_cast<Knob*>(board.map().find("glide"));
        expect(macro != nullptr && glide != nullptr && macro->onMenu != nullptr);
        if (macro == nullptr || glide == nullptr)
            return;
        macro->onMenu();
        expect(menu.showing(), "a right click opens it");
        const auto rows = "Reset | Enter value" + ellipsis + " | MIDI learn | Remove MIDI mapping (dim) | MIDI controller setup" + ellipsis
                          + " | Lock through sound changes";
        // a macro's knob adds Rename… after Enter value… (WP15 E16), a real macro Clear in its own group (after 0.11.0)
        const auto macroRows = rows.replace("Enter value" + ellipsis, "Enter value" + ellipsis + " | Rename" + ellipsis + " | Clear");
        expectEquals(textsOf(menu.rows(), true).joinIntoString(" | "), macroRows, "D402's rows; nothing mapped; no host in a test");
        expectEquals(rowCalled(menu, "Reset")->right, juce::String("Double-click"));
        expectEquals(menu.heads().joinIntoString(" | "), "Macro 1" + dot + macro->name, "the place as its head (D448)");
        expectEquals(menu.spec().mapName, juce::String("macro.1.menu"), "its name for the MCP");
        expect(menu.opener() == macro, "it remembers what opened it (WP12)");
        inside(panel, "learn, the window with the keys");
        shoot(panel, "learn");
        expect(menu.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! menu.showing(), "Escape closes it");
        board.toggleKeys();
        glide->onMenu();
        // WP31: a setting's knob adds Pin to knob › after Enter value…
        expectEquals(textsOf(menu.rows(), true).joinIntoString(" | "), rows.replace("Enter value" + ellipsis, "Enter value" + ellipsis + " | Pin to knob"),
                     "every other knob the same menu, without Rename");
        inside(panel, "learn, the keys hidden");
        menu.mouseDown(mouseAt(menu, { 2.0f, 2.0f }, juce::ModifierKeys::leftButtonModifier));
        expect(! menu.showing(), "a click outside closes it");
        board.toggleKeys();
        // a pick by the keys: down to MIDI learn, Enter: the learn of the macro itself starts and says so (D448)
        macro->onMenu();
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        expect(menu.rows().front().lit, "the first key lights the first row");
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey)); // over Rename… (WP15 E16)
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey)); // over Clear (after 0.11.0)
        expect(rowCalled(menu, "MIDI learn")->lit, "down over the rule to MIDI learn");
        menu.keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
        expect(! menu.showing() && board.hintLine().says().startsWith("MIDI learn " + macro->name), board.hintLine().says());
        expect(editor().keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape stops the learn");
        // Reset by the mouse: as a double-click on its body
        auto* p = macro->parameter();
        if (p != nullptr)
        {
            macro->setFromOutside(0.9f);
            macro->onMenu();
            pickByMouse(menu, "Reset");
            expectWithinAbsoluteError(p->getValue(), p->getDefaultValue(), 1.0e-4f, "Reset: the setting's start, as a double-click");
            expect(! menu.showing());
        }
        // Enter value…: its typing box, its number selected (D394)
        macro->onMenu();
        pickByMouse(menu, "Enter value" + ellipsis);
        expect(macro->typing() && macro->typingEditor() != nullptr, "Enter value opens its typing box");
        if (auto* box = macro->typingEditor(); box != nullptr && box->onEscapeKey)
            box->onEscapeKey();
        expect(! macro->typing(), "closed again");
    }

    HINT_TEST_APART void knobMenus(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& board = panel.board();
        auto& menu = board.menu();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        beginTest("A card knob's menu (WP11): its place as the head, Host with a made-up host's rows beside it, Shift+F10, by name");
        if (! synth.getViewState().lidOpen) // 0.25.0 (D604): the Editor view ("lid" its old name)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.P2.knob.1"));
        expect(knob != nullptr && knob->onMenu != nullptr, "a card knob has its menu: the GAP closed");
        if (knob == nullptr || knob->parameter() == nullptr)
            return;
        expect(knob->hint().contains(dot + "right-click: menu"), knob->hint());
        // a made-up host: a row, a submenu of two, a rule, a dim row
        bool read = false;
        panel.hostMenuForTesting = [&read](const juce::RangedAudioParameter&)
        {
            juce::PopupMenu automation, host;
            automation.addItem("Read", [&read] { read = true; });
            automation.addItem("Write", [] {});
            host.addItem("Show automation", [] {});
            host.addSubMenu("Automation", automation);
            host.addSeparator();
            host.addItem("Edit modulation", false, false, [] {});
            return host;
        };
        expect(panel.clickForMcp("card.A.P2.knob.1.menu").startsWith("Clicked"), "opened by its name");
        expect(menu.showing() && menu.spec().mapName == "card.A.P2.knob.1.menu");
        // 0.11.0 (WP34 bundle 3): the place by the card's name
        expectEquals(menu.heads().joinIntoString(""), "A" + dot + "Ladder" + dot + knob->name, "D448's head: the place");
        const auto shownRows = textsOf(menu.rows());
        expectEquals(shownRows[shownRows.size() - 1], juce::String("Host"), "Host last, as drawn");
        expectEquals(rowCalled(menu, "Host")->right, juce::String(juce::CharPointer_UTF8("\xe2\x80\xba")), "with its arrow");
        expect(panel.describeForMcp().contains("card.A.P2.knob.1.menu.MIDI learn"), "its rows by their words");
        // Host's rows open beside it, the menu staying open (WP12): by its name, then by the keys
        expect(panel.clickForMcp("card.A.P2.knob.1.menu.Host").startsWith("Clicked"));
        expect(menu.showing() && menu.openRow() == "Host", "Host's rows open, the menu still open");
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x80\xba "));
        expectEquals(textsOf(menu.subRows(), true).joinIntoString(" | "),
                     "In your DAW: A Filter 2 " + knob->name + " (dim) | Automation follows Filter 2, whatever type it holds (dim) | Show automation | Automation"
                         + arrow + "Read | Automation" + arrow + "Write | Edit modulation (dim)",
                     "the DAW's name and what the lane follows (K16), then the host's rows, flat");
        expect(menu.subPlateArea().getX() >= menu.plateArea().getRight() - 3.0f || menu.subPlateArea().getRight() <= menu.plateArea().getX() + 3.0f,
               "beside the menu: " + menu.subPlateArea().toString() + " by " + menu.plateArea().toString());
        expect(board.getLocalBounds().toFloat().contains(menu.subPlateArea()), "inside the window");
        inside(panel, "knob, Host open");
        shoot(panel, "knob-host");
        expect(menu.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && menu.showing() && menu.openRow().isEmpty(), "Escape closes Host's rows first");
        expect(menu.openRowNamed("Host"));
        expect(panel.clickForMcp("card.A.P2.knob.1.menu.Host.Automation" + arrow + "Read").startsWith("Clicked"));
        expect(read && ! menu.showing(), "the host's row ran, the menu closed");
        // Right and Left by the keys
        knob->onMenu();
        for (int i = 0; i < 20 && ! rowCalled(menu, "Host")->lit; ++i)
            menu.keyPressed(juce::KeyPress(juce::KeyPress::upKey));
        expect(rowCalled(menu, "Host")->lit, "up round to Host");
        menu.keyPressed(juce::KeyPress(juce::KeyPress::rightKey));
        expect(menu.openRow() == "Host" && ! menu.subRows().empty() && menu.subRows().front().lit, "Right opens its rows, the first lit");
        menu.keyPressed(juce::KeyPress(juce::KeyPress::leftKey));
        expect(menu.openRow().isEmpty() && rowCalled(menu, "Host")->lit, "Left back to Host");
        menu.close();
        panel.hostMenuForTesting = nullptr;

        // Shift+F10 opens the menu of the knob under the pointer; the tab's menu by its name
        board.pointAtForTesting(knob);
        expect(panel.keyPressed(juce::KeyPress(juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0)), "Shift+F10 is taken");
        expect(menu.showing() && menu.spec().mapName == "card.A.P2.knob.1.menu", "Shift+F10: " + menu.spec().mapName);
        expect(panel.clickForMcp("escape").contains("closed"));
        expect(panel.clickForMcp("menuKey").startsWith("Clicked"), "the Menu key, as the MCP presses it");
        expect(menu.showing() && menu.spec().mapName == "card.A.P2.knob.1.menu");
        menu.close();
        board.pointAtForTesting(nullptr);
        expect(panel.clickForMcp("tab.layerA.menu").startsWith("Clicked"));
        expect(menu.showing() && menu.spec().mapName == "tab.layerA.menu", "the tab's menu by its name: " + menu.spec().mapName);
        menu.close();

        // MIDI learn of the card knob's setting, its mapping at the row's right, and Remove
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        auto map = setup.map();
        coolsynth::midi::ControlId cc;
        cc.number = 74;
        map.link(knob->parameter()->getParameterID(), cc, coolsynth::midi::Encoding::absolute);
        setup.setMap(map);
        knob->onMenu();
        expectEquals(rowCalled(menu, "MIDI learn")->right, juce::String("CC 74"), "the mapping at MIDI learn's right (D448)");
        expect(rowCalled(menu, "Remove MIDI mapping")->enabled, "Remove lit when mapped");
        shoot(panel, "knob-card");
        inside(panel, "knob, a card's");
        pickByMouse(menu, "Remove MIDI mapping");
        expect(setup.map().linkOf(knob->parameter()->getParameterID()) == nullptr, "removed");

        // Escape closes the knob's box (TODO 54)
        expect(panel.clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"));
        expect(board.rack().box().isOpen(), "the box open");
        expect(panel.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! board.rack().box().isOpen(), "Escape closes the knob's box");
        (void) synth;
    }

    HINT_TEST_APART void slotMenus(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace clip = coolsynth::ui::clip;
        auto& board = panel.board();
        auto& menu = board.menu();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String arrow(juce::CharPointer_UTF8("\xe2\x80\xba"));
        auto& state = synth.getValueTreeState();
        const auto typeOf = [&](const juce::String& prefix)
        {
            auto* t = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(prefix + ".type"));
            return t != nullptr ? t->getCurrentChoiceName() : juce::String();
        };
        const auto setType = [&](const juce::String& prefix, const juce::String& nameText)
        {
            if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(prefix + ".type")))
                t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(t->choices.indexOf(nameText))));
            panel.frameNow();
        };
        beginTest("The slot menu (WP11 bundle 2): its rows, Paste dim and lit, Change type and Swap with beside it, by name");
        if (! synth.getViewState().lidOpen) // 0.25.0 (D604): the Editor view ("lid" its old name)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        setType("pA.p2", "Ladder");
        clip::setText({});
        expect(panel.clickForMcp("card.A.P2.menu").startsWith("Clicked"), "opened by its name");
        expect(menu.showing() && menu.spec().mapName == "card.A.P2.menu", menu.spec().mapName);
        // 0.11.0 (WP34 bundle 3): the slot by its name
        expectEquals(menu.heads().joinIntoString(""), "A" + dot + "Ladder", "its head: the slot");
        expectEquals(textsOf(menu.rows(), true).joinIntoString(" | "),
                     juce::String("Cut | Copy | Paste (dim) | Duplicate | Delete | Copy with modulation | Copy to layer B | Change type | Swap with | Reset"),
                     "0.33.0's rows, Bitwig's five first; nothing to paste");
        expectEquals(rowCalled(menu, "Copy")->right, juce::String("Ctrl+C"));
        expectEquals(rowCalled(menu, "Paste")->right, juce::String("nothing copied"), "an idle Paste says why");
        expectEquals(rowCalled(menu, "Duplicate")->right, juce::String("Ctrl+D"));
        expectEquals(rowCalled(menu, "Change type")->right, arrow);
        inside(panel, "slot, Paste dim");
        shoot(panel, "slot-paste-dim");
        // Change type ›: the types beside it, Ladder lit; one picked by name
        expect(panel.clickForMcp("card.A.P2.menu.Change type").startsWith("Clicked") && menu.openRow() == "Change type");
        bool ladderLit = false;
        for (const auto& r : menu.subRows())
            ladderLit = ladderLit || (r.text == "Ladder" && r.ticked);
        expect(ladderLit && menu.subRows().back().text == "Off", "the types, Ladder lit, Off last");
        expect(board.getLocalBounds().toFloat().contains(menu.subPlateArea()), "inside the window: " + menu.subPlateArea().toString());
        shoot(panel, "slot-change");
        expect(panel.clickForMcp("card.A.P2.menu.Change type.SVF").startsWith("Clicked"));
        expectEquals(typeOf("pA.p2"), juce::String("SVF"), "the type changed");
        expect(synth.undo() && typeOf("pA.p2") == "Ladder", "one undo step");
        panel.frameNow();
        // Copy by the mouse: the clipboard holds the slot; Paste lit then
        expect(panel.clickForMcp("card.A.P2.menu").startsWith("Clicked"));
        pickByMouse(menu, "Copy");
        expectEquals(clip::familyOf(clip::text()), juce::String("filter or shaper"), "on the clipboard");
        expect(board.hintLine().says().startsWith("Copied A" + dot + "Ladder"), board.hintLine().says()); // 0.11.0 (WP34 bundle 3)
        (void) panel.clickForMcp("card.A.P2.menu");
        expect(rowCalled(menu, "Paste")->enabled, "Paste lit");
        shoot(panel, "slot");
        // Swap with ›: the same kind in both layers, beside it
        expect(menu.openRowNamed("Swap with"));
        // 0.11.0 (WP34 bundle 3): the rows by the slots' names ("A · SVF", "B · Filter 1 (empty)"), no codes; their
        // layers in slot order
        juce::StringArray partners, owners;
        for (const auto& r : menu.subRows())
        {
            partners.add(r.text);
            owners.add(r.text.upToFirstOccurrenceOf(" ", false, false));
            expect(! r.text.fromFirstOccurrenceOf(dot, false, false).startsWith("P"), "no code: " + r.text);
        }
        expectEquals(owners.joinIntoString(" "), juce::String("A A B B B"), "A.P1, A.P3 and layer B's three: " + partners.joinIntoString(", "));
        expect(partners.size() > 2 && panel.describeForMcp().contains("card.A.P2.menu.Swap with." + partners[2]), "its rows by their words");
        shoot(panel, "slot-swap");
        inside(panel, "slot, Swap with open");
        menu.close();
        // Paste into A.P3 by Ctrl+V with the pointer on its card, as Ctrl+C on A.P2's
        board.pointAtForTesting(board.map().find("card.A.P3"));
        expect(panel.keyPressed(juce::KeyPress('v', juce::ModifierKeys::commandModifier, 0)), "Ctrl+V taken over a card");
        expectEquals(typeOf("pA.p3"), juce::String("Ladder"), "pasted into A.P3");
        expect(synth.undo() && typeOf("pA.p3") != "Ladder", "one undo step");
        panel.frameNow();
        board.pointAtForTesting(board.map().find("card.A.P2"));
        clip::setText({});
        expect(panel.keyPressed(juce::KeyPress('c', juce::ModifierKeys::commandModifier, 0)), "Ctrl+C taken over a card");
        expectEquals(clip::familyOf(clip::text()), juce::String("filter or shaper"));
        board.pointAtForTesting(nullptr);
        // Reset and Clear: each one step
        (void) panel.clickForMcp("card.A.P2.menu");
        pickByMouse(menu, "Delete");
        expectEquals(typeOf("pA.p2"), juce::String("Off"), "deleted");
        expect(synth.undo() && typeOf("pA.p2") == "Ladder", "Delete undone");
        panel.frameNow();
        expect(panel.clickForMcp("card.A.AMP.menu").startsWith("Not") || ! menu.showing() || menu.spec().mapName != "card.A.AMP.menu", "no slot menu on the Amp card");
        menu.close();

        beginTest("The modulator row's menu: Copy, Paste and Reset of the source it shows (D448)");
        (void) panel.clickForMcp("source.lfo1");
        panel.frameNow();
        expect(panel.clickForMcp("modrow.menu").startsWith("Clicked"), "opened by its name");
        expect(menu.showing() && menu.spec().mapName == "modrow.menu", menu.spec().mapName);
        expectEquals(menu.heads().joinIntoString(""), "A" + dot + "Voice LFO 1"); // 0.22.0
        expectEquals(textsOf(menu.rows(), true).joinIntoString(" | "), juce::String("Cut | Copy | Paste (dim) | Duplicate | Delete | Reset"), "the clipboard holds a filter");
        expectEquals(rowCalled(menu, "Paste")->right, juce::String("a filter or shaper copied"), "why not");
        shoot(panel, "modrow");
        pickByMouse(menu, "Copy");
        expectEquals(clip::familyOf(clip::text()), juce::String("LFO"));
        (void) panel.clickForMcp("modrow.menu");
        expect(rowCalled(menu, "Paste")->enabled, "an LFO pastes into an LFO");
        menu.close();

        beginTest("The tab menu's Copy layer and Paste into layer B (D448), one undo step");
        expect(panel.clickForMcp("tab.layerA.menu").startsWith("Clicked"));
        const auto tabRows = textsOf(menu.rows(), true).joinIntoString(" | ");
        // 0.32.0 (D647): the layer menu starts with Copy to Layer B and Delete layer (Clear went); its second column copies
        // one card, its note dim at the foot
        expect(tabRows.startsWith("Copy to Layer B | Delete layer | Swap A and B")
                   && tabRows.contains("Solo | Copy layer | Paste into layer A (dim) | Paste into layer B (dim) | ")
                   && tabRows.endsWith("Routes and pins stay behind (dim)") && ! tabRows.contains("Clear"),
               tabRows);
        expect(menu.heads().contains("Copy one card to Layer B"), "the card column's head: " + menu.heads().joinIntoString(" | "));
        pickByMouse(menu, "Copy layer");
        expectEquals(clip::familyOf(clip::text()), juce::String("layer"));
        (void) panel.clickForMcp("tab.layerA.menu");
        shoot(panel, "tab");
        inside(panel, "tab menu");
        pickByMouse(menu, "Paste into layer B");
        expectEquals(typeOf("pB.p2"), juce::String("Ladder"), "layer B as A");
        expect(board.hintLine().says().startsWith("Pasted"), board.hintLine().says());
        expect(synth.undo(), "one step");
        panel.frameNow();
    }

    HINT_TEST_APART void locks(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& board = panel.board();
        auto& menu = board.menu();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        beginTest("Lock through sound changes from the knob menu (WP11 bundle 3): a padlock on its cap (WP15 bundle 6), its value text kept");
        // 0.32.0 (D647): the slot menus pasted into a filter slot and undid it; the row held its cards' sizes, so the
        // Ladder's card may have stepped down. A load lays the rows out afresh (the locks are cleared below)
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
        if (! synth.getViewState().lidOpen) // 0.25.0 (D604): the Editor view ("lid" its old name)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.P2.knob.1"));
        auto* macro = dynamic_cast<Knob*>(board.map().find("macro.1"));
        expect(knob != nullptr && knob->parameter() != nullptr && macro != nullptr);
        if (knob == nullptr || knob->parameter() == nullptr || macro == nullptr)
            return;
        const auto id = knob->parameter()->getParameterID();
        synth.clearLocks();
        panel.frameNow();
        knob->onMenu();
        expect(rowCalled(menu, "Lock through sound changes") != nullptr && rowCalled(menu, "Lock through sound changes")->enabled, "lit since bundle 3");
        pickByMouse(menu, "Lock through sound changes");
        panel.frameNow();
        expect(synth.isLocked(id) && knob->locked(), "locked");
        expect(board.hintLine().says().contains("locked"), board.hintLine().says());
        const auto text = knob->valueText();
        expect(text.isNotEmpty() && ! text.containsIgnoreCase("lock"), "its value text stays its value (WP12): " + text);
        // Locked first (no idle reason here), what modulates it after (TODO 56)
        expect(knob->getDescription().upToFirstOccurrenceOf(", ", false, false) == "Locked", "locked as a state: " + knob->getDescription());
        expect(knob->hint().contains(dot + "locked" + dot + "drag"), knob->hint());
        expect(panel.describeForMcp().contains("LOCKED through sound changes: "), "read_screen lists it");
        knob->onMenu();
        expect(rowCalled(menu, "Unlock") != nullptr, "the row reads Unlock while locked");
        menu.close();
        // the macro
        macro->onMenu();
        pickByMouse(menu, "Lock through sound changes");
        // a very narrow card's small knob's padlock:
        // WP39: compact went; covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
        // (a folded card has no small knobs)
        panel.frameNow();
        expect(macro->locked(), "the macro locked");
        logMessage("the card knob's padlock at " + knob->padlockArea().toString() + " in a knob " + knob->getLocalBounds().toString());
        shoot(panel, "lock");
        synth.clearLocks();
        panel.frameNow();
        expect(! knob->locked() && ! macro->locked() && ! knob->getDescription().contains("Locked"), "let go: " + knob->getDescription());
    }

    juce::AudioProcessorEditor& editor() { return *shownEditor; }

    HINT_TEST_APART void types(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& board = panel.board();
        auto& menu = board.menu();
        beginTest("A slot's type: the types, Off last, the slot's lit; a pick by the mouse and by the keys");
        if (! synth.getViewState().lidOpen) // 0.25.0 (D604): the Editor view ("lid" its old name)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        auto* spot = board.map().find("card.A.P2.type");
        auto* choosable = dynamic_cast<coolsynth::panel::Choosable*>(spot);
        auto* clickable = dynamic_cast<coolsynth::panel::Clickable*>(spot);
        expect(choosable != nullptr && clickable != nullptr);
        if (choosable == nullptr || clickable == nullptr)
            return;
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.p2.type"));
        expect(type != nullptr);
        if (type == nullptr)
            return;
        const auto before = type->getCurrentChoiceName();
        clickable->click();
        expect(menu.showing(), "a click on the type opens it");
        juce::StringArray texts;
        for (const auto& r : menu.rows())
        {
            texts.add(r.text);
            expect(r.lit == false && (r.ticked == (r.text == before)), r.text + ": the slot's own lit");
        }
        expectEquals(texts.joinIntoString(","), choosable->choices().joinIntoString(","), "every type, Off last");
        expect(menu.spec().choice, "a choice menu: a lens on every row");
        // headed by the module's name as its card heads it (0.10.1; 0.10.0 named the slot, P2)
        const auto head = menu.heads().joinIntoString("");
        expect(head.startsWith(before) && head.endsWith(juce::String(juce::CharPointer_UTF8(" \xc2\xb7 Type"))), "the module's name: " + head);
        inside(panel, "type");
        shoot(panel, "type");
        const auto other = texts[0] == before ? texts[1] : texts[0];
        pickByMouse(menu, other);
        expect(! menu.showing() && type->getCurrentChoiceName() == other, "picked by the mouse: " + type->getCurrentChoiceName());
        expect(synth.undo() && type->getCurrentChoiceName() == before, "one undo step");
        panel.frameNow();
        clickable->click();
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey)); // the current one first
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey)); // the next
        juce::String litNow;
        for (const auto& r : menu.rows())
            if (r.lit)
                litNow = r.text;
        expect(litNow.isNotEmpty() && litNow != before, "the keys move the lit row: " + litNow);
        menu.keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
        expect(! menu.showing() && type->getCurrentChoiceName() == litNow, "picked by the keys");
        expect(synth.undo() && type->getCurrentChoiceName() == before);
        panel.frameNow();
        clickable->click();
        menu.mouseDown(mouseAt(menu, { 2.0f, 2.0f }, juce::ModifierKeys::leftButtonModifier));
        expect(! menu.showing() && type->getCurrentChoiceName() == before, "a click outside: nothing picked");
    }

    HINT_TEST_APART void matrix(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& board = panel.board();
        auto& menu = board.menu();
        beginTest("The Matrix's Source in four groups, its Scaled by and its Curve");
        (void) panel.clickForMcp("tab.matrix");
        (void) panel.clickForMcp("matrix.list");
        panel.frameNow();
        const auto open = [&](const juce::String& nameText)
        {
            if (auto* c = dynamic_cast<coolsynth::panel::Clickable*>(board.map().find(nameText)))
                c->click();
            return menu.showing();
        };
        expect(open("matrix.row.1.source"), "the source menu");
        expectEquals(menu.heads().joinIntoString(" | "), juce::String("Macros | Envelopes | LFOs and random | Playing"));
        std::array<int, 4> counts {};
        int lit = 0;
        for (const auto& r : menu.rows())
        {
            ++counts[static_cast<std::size_t>(juce::jlimit(0, 3, r.column))];
            lit += r.ticked ? 1 : 0;
        }
        expect(counts[0] == 8 && counts[1] == 5 && counts[2] == 8 && counts[3] == 9,
               "8, 5, 8 and 9 (Playing with MPE's two; 0.27.0: the Env follower the fifth envelope): "
                   + juce::String(counts[0]) + ", " + juce::String(counts[1]) + ", " + juce::String(counts[2]) + ", " + juce::String(counts[3]));
        expectEquals(lit, 1, "the row's source lit");
        expect(rowCalled(menu, "MPE Pressure") != nullptr || rowCalled(menu, "Pressure") != nullptr || counts[3] == 9, "MPE under Playing");
        inside(panel, "source");
        shoot(panel, "source");
        const auto before = panel.describeForMcp().fromFirstOccurrenceOf("matrix.row.1: ", false, false).upToFirstOccurrenceOf("\n", false, false);
        pickByMouse(menu, "Chaos");
        expect(! menu.showing() && panel.describeForMcp().contains("matrix.row.1.source: source, Chaos"), "picked: Chaos");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        juce::ignoreUnused(before);
        expect(open("matrix.row.1.source"));
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey)); // its source lit
        menu.keyPressed(juce::KeyPress(juce::KeyPress::rightKey)); // the next group
        int litColumn = -1;
        for (const auto& r : menu.rows())
            if (r.lit)
                litColumn = r.column;
        expect(litColumn >= 1, "right goes to the next group");
        menu.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
        expect(! menu.showing());

        expect(open("matrix.row.1.via"), "Scaled by");
        // in the Source menu's four groups, "None" a row above them across the menu (D405)
        expectEquals(menu.heads().joinIntoString(" | "), juce::String("Scaled by | Macros | Envelopes | LFOs and random | Playing"));
        {
            const auto rows = menu.rows();
            expectEquals(rows.front().text, juce::String("None"), "None first");
            expect(rows.front().area.getWidth() >= menu.plateArea().getWidth() - 9.0f, "across the whole menu, inside its padding of 4 (WP41)");
            std::array<int, 4> viaCounts {};
            for (std::size_t n = 1; n < rows.size(); ++n)
            {
                ++viaCounts[static_cast<std::size_t>(juce::jlimit(0, 3, rows[n].column))];
                expect(rows[n].area.getY() >= rows.front().area.getBottom(), rows[n].text + " under None");
            }
            expect(viaCounts == counts, "the same groups as the Source menu");
        }
        inside(panel, "scaled by");
        shoot(panel, "via");
        pickByMouse(menu, "Step Seq");
        expect(! menu.showing() && panel.describeForMcp().contains("Step Seq"), "scaled by Step Seq");
        expect(synth.undo(), "one undo step");
        panel.frameNow();

        expect(open("matrix.row.1.curve"), "Curve");
        juce::StringArray texts;
        for (const auto& r : menu.rows())
            texts.add(r.text);
        expectEquals(texts.joinIntoString(","), coolsynth::parameters::v3::modCurveNames().joinIntoString(","));
        inside(panel, "curve");
        shoot(panel, "curve");
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        menu.keyPressed(juce::KeyPress(juce::KeyPress::downKey));
        menu.keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
        expect(! menu.showing() && panel.describeForMcp().contains("matrix.row.1.curve: curve, " + texts[1]), "the second curve by the keys");
        expect(synth.undo());
        (void) panel.clickForMcp("tab.layerA");
        (void) panel.clickForMcp("view.synth"); // 0.35.1: a layer tab keeps the Matrix open; Synth shows the cards again
    }

    HINT_TEST_APART void sample(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& board = panel.board();
        auto& menu = board.menu();
        beginTest("A setting chosen from a list: a Sample's sample");
        expect(panel.clickForMcp("card.A.G1.type", {}, "Sample").startsWith("Clicked"));
        panel.frameNow();
        juce::Component* chooser = nullptr;
        for (int k = 1; k <= 4 && chooser == nullptr; ++k)
            if (auto* c = board.map().find("card.A.G1.knob." + juce::String(k)); c != nullptr && dynamic_cast<Knob*>(c) == nullptr)
                chooser = c;
        expect(chooser != nullptr, "a sample's list in a knob's place");
        if (chooser != nullptr)
        {
            // since WP10 chunk 11 (D442) a click opens the browser on Samples as the card's, not the old list
            chooser->mouseUp(mouseAt(*chooser, chooser->getLocalBounds().getCentre().toFloat(), {}));
            panel.frameNow();
            auto& browser = board.browser();
            expect(browser.showing(), "a click opens the browser");
            expect(! menu.showing(), "not the old list");
            expect(browser.tab() == coolsynth::panel::Browser::Tab::samples, "on Samples");
            if (auto* forCard = board.map().find("browser.for"))
                logMessage("a Sample's sample clicked: the browser " + browser.getBounds().toString() + ", " + forCard->getHelpText());
            else
                expect(false, "the head names the card (browser.for)");
            shoot(panel, "sample");
            browser.hide();
            panel.frameNow();
        }
        expect(synth.undo(), "the type back");
        (void) panel.clickForMcp("view.play"); // 0.32.0 (D647): Play hides the Editor (a click on the lit Editor keeps it)
        panel.frameNow();
    }

    juce::AudioProcessorEditor* shownEditor = nullptr;
    float tallest = 0.0f, widest = 0.0f;
};

static PanelMenusTests panelMenusTests;

// The MIDI controller setup card in the etched look (D411): its rows in two columns as the page has them, nothing cut,
// at full size in the low window (0.25.0: Play and Keys shown) and with the keys hidden; every function of the old card (D211): the MiniLab
// driver, a known controller loaded, Remove all with its asking step, the guided setup's 17 steps in the page's words (WP11 bundle 4).
// Pictures beside the test program: controller-card, controller-card-longest, controller-step, controller-step-heard,
// each also -silver.
class PanelControllerTests final : public juce::UnitTest
{
public:
    PanelControllerTests() : juce::UnitTest("Panel: controller setup", "Interface") {}

    using Card = coolsynth::panel::ControllerCard;

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The controller setup opens over the panel");
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        setup.useForTesting({}); // nothing written to this computer's setup
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& card = board.controllerCard();
        // 0.25.0 (D604): the closed lid's low window, Play and Keys shown, Controls and Editor hidden (590; 522 with Keys
        // hidden, 2 lower than the old 524)
        // 0.25.0: check on the first run
        auto& view = synth->getViewState();
        view.lidOpen = false;
        view.macrosOpen = false;
        view.playOpen = true;
        view.keysFolded = false;
        board.viewChanged();
        panel->frameNow();
        panel->showControllerSetup();
        expect(card.showing() && ! card.stepping());
        expect(board.map().find("controller.close") != nullptr, "its close button named");
        card.hide();

        beginTest("Each function of the old card: the MiniLab driver, a known controller loaded, Remove all asking first");
        juce::String longest;
        for (const auto& p : coolsynth::midi::readyProfiles())
            if (coolsynth::panel::widthOf(coolsynth::panel::type::item(), p.name) > coolsynth::panel::widthOf(coolsynth::panel::type::item(), longest))
                longest = p.name;
        setup.useForTesting({});
        panel->showControllerSetup();
        if (auto* off = card.capCalled("Off"))
            off->click();
        expect(! setup.miniLabDriverOn(), "the MiniLab driver off");
        if (auto* on = card.capCalled("On"))
            on->click();
        expect(setup.miniLabDriverOn(), "and on");
        expect(card.chooseController(longest) && card.chosenController() == longest);
        if (auto* load = card.capCalled("Load"))
            load->click();
        expect(! setup.map().empty(), "Load: the known controller's setup in use");
        if (auto* remove = card.capCalled(juce::String(juce::CharPointer_UTF8("Remove all mappings\xe2\x80\xa6"))))
            remove->click();
        expect(card.capCalled("Remove") != nullptr && card.capCalled("Cancel") != nullptr, "Remove all asks first");
        if (auto* cancel = card.capCalled("Cancel"))
            cancel->click();
        expect(! setup.map().empty(), "Cancel: nothing removed");
        if (auto* remove = card.capCalled(juce::String(juce::CharPointer_UTF8("Remove all mappings\xe2\x80\xa6"))))
            remove->click();
        if (auto* yes = card.capCalled("Remove"))
            yes->click();
        expect(setup.map().empty(), "Remove: every mapping gone");

        beginTest("The guided setup: 17 steps in the page's words, Back, Skip and Done; Escape ends it, then closes the card");
        const juce::StringArray names { "Knob 1", "Knob 2", "Knob 3", "Knob 4", "Knob 5", "Knob 6", "Knob 7", "Knob 8", "Browse knob",
                                        "Browse knob press", "Page button", "Layer A", "Layer B", "FX Mix", "Volume", "Shift", "Back" }; // WP37: FX send; 0.34.0 (D664): FX Mix
        if (auto* start = card.capCalled(juce::String(juce::CharPointer_UTF8("Start\xe2\x80\xa6"))))
            start->click();
        expect(card.stepping(), "Start: the first step");
        for (int i = 0; i < names.size(); ++i)
        {
            const auto words = card.stepWords();
            expectEquals(words[0], "Step " + juce::String(i + 1) + " of 17");
            expectEquals(words[1], names[i]);
            expect(words.size() >= 5 && words.size() <= 6, names[i] + ": what to do in one or two lines: " + words.joinIntoString(" / "));
            expectEquals(words[words.size() - 2], juce::String("Current: not mapped"));
            expectEquals(words[words.size() - 1], juce::String(juce::CharPointer_UTF8("Waiting for input\xe2\x80\xa6")));
            if (i == 8)
            {
                card.hearForTesting("Heard CC 74, channel 1. Now the other way, then let go.");
                expectEquals(card.stepWords()[card.stepWords().size() - 1], juce::String("CC 74 ch 1 received. Turn the other way, then release."));
            }
            if (i + 1 < names.size())
                if (auto* skip = card.capCalled("Skip"))
                    skip->click();
        }
        if (auto* back = card.capCalled("Back"))
            back->click();
        expectEquals(card.stepWords()[1], juce::String("Shift"), "Back: the step before");
        expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && card.showing() && ! card.stepping(), "Escape: back to the card");
        expect(editor->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! card.showing(), "Escape again: closed");
        expect(board.map().find("controller.close") == nullptr, "its name gone with it");
        panel->showControllerSetup(true);
        expect(card.stepping(), "opened on its first step");
        if (auto* done = card.capCalled("Done"))
            done->click();
        expect(! card.stepping() && card.showing(), "Done: back to the card");
        card.hide();
        setup.stopAllLearning();
        setup.useForTesting({});

        beginTest("With the MiniLab 3 on its driver: Preferences names it, the card says learn and the setup hear it (0.9.2)");
        {
            synth->getInterfaceModel().setHardwareConnected(true);
            const auto prefsWords = board.prefs().words.controller ? board.prefs().words.controller() : juce::String();
            expect(prefsWords != "None" && prefsWords.contains("MiniLab 3"), "Preferences: " + prefsWords);
            panel->showControllerSetup();
            panel->frameNow();
            juce::String status;
            for (const auto& row : card.rows())
                if (row.label == "Status")
                    status = row.says.joinIntoString(" ");
            expect(! status.contains("no setup needed"), "the card: " + status);
            expect(status.contains("MiniLab 3"), "the card names it: " + status);
            card.hide();
            synth->getInterfaceModel().setHardwareConnected(false);
        }
    }
};

static PanelControllerTests panelControllerTests;
