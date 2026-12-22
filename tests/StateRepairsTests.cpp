// 0.9.8's repairs of WP27 (the panel's complete state) and the tests it asked for: Ctrl+C and Ctrl+V take the focused
// control only while its mark shows and it is in view; GLIDE names its layer while both play; the Matrix grid's chosen
// knob ringed in ink; read_screen's SOLO and MUTED, outlined card, hint line's kind and CPU band; a controller unplugged
// takes the card's outline away; Ctrl+V after the lid closes; the Matrix's chosen routing across a change of layer; and
// the state list walked once through the MCP's tools (the panel's functions they call), with what they cannot reach.
// Group "Interface"; the processors on the heap.

#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/PartNames.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "ui/controls/Knob.h"

namespace
{
    /** The panel in both looks, panel-<name>.png and panel-<name>-ice.png beside the test program. */
    void shootBothLooks(PanelEditor& panel, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        auto& board = panel.board();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-" + name + (t == 0 ? juce::String() : juce::String("-ice")) + ".png");
            (void) file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        board.setSkin(0, true);
        panel.frameNow();
    }

    juce::String lineOf(const juce::String& text, const juce::String& start)
    {
        return text.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false);
    }

    struct Rig
    {
        std::unique_ptr<SynthAudioProcessor> synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor { synth->createEditorAndMakeActive() };
        PanelEditor* panel = dynamic_cast<PanelEditor*>(editor.get());
        juce::String screen() { return panel->describeForMcp(true); }
        bool click(const juce::String& name) { return panel->clickForMcp(name).startsWith("Clicked"); }
        void lid(bool open)
        {
            // 0.32.0 (D647): Play and Editor are a pair, exactly one on: the Editor hidden by Play, shown by its own button
            // (a click on the lit one keeps it)
            if (synth->getViewState().lidOpen != open)
                (void) click(open ? "view.editor" : "view.play");
            panel->frameNow();
        }
        ~Rig()
        {
            editor.reset();
            synth.reset();
        }
    };
}

class StateRepairsTests final : public juce::UnitTest
{
public:
    StateRepairsTests() : juce::UnitTest("Panel (0.9.8): WP27's repairs, Ctrl+V's target, GLIDE's layer, the Matrix ring, read_screen", "Interface") {}

    void runTest() override
    {
        using coolsynth::controls::Knob;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        setup.useForTesting({});
        beginTest("GLIDE names its layer while both layers play: GLIDE A on the knob, A · Glide on the hint line and read_screen");
        Rig rig;
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& board = rig.panel->board();
        auto& model = rig.synth->getInterfaceModel();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        auto* glide = dynamic_cast<Knob*>(board.map().find("glide"));
        expect(glide != nullptr, "glide");
        if (glide == nullptr)
            return;
        rig.lid(true);
        expect(rig.click("tab.layerA"));
        rig.panel->frameNow();
        expectEquals(glide->name, juce::String("Glide"), "B empty: one layer plays");
        // 0.32.0 (D647): the layer menu's first row, "Copy to Layer B"
        expect(rig.click("tab.layerA.menu") && rig.click("tab.layerA.menu.Copy to Layer B"), "A copied to B");
        rig.panel->frameNow();
        expectEquals(glide->name, juce::String("Glide A"), "both play: its layer");
        expect(glide->hint().startsWith("A" + dot + "Glide: "), glide->hint());
        expect(rig.screen().contains("knob, Glide A = "), "read_screen: " + lineOf(rig.screen(), "glide:"));
        shootBothLooks(*rig.panel, "098-glide-a");
        expect(rig.click("tab.layerB"));
        rig.panel->frameNow();
        expectEquals(glide->name, juce::String("Glide B"), "the tab B: B's glide");
        expect(rig.click("tab.layerB.menu") && rig.click("tab.layerB.menu.Solo"), "B soloed");
        rig.panel->frameNow();
        expectEquals(glide->name, juce::String("Glide"), "one layer heard: no letter");

        // 0.25.0 (D604): the tabs are the bar's, read_screen's BAR line (was "EDITOR (the lid open)")
        beginTest("read_screen: SOLO and MUTED on the BAR line, the hint line's kind, the CPU's band");
        auto screen = rig.screen();
        expect(lineOf(screen, "BAR: the tab ").contains("Solo on layer B, Muted on layer A"), lineOf(screen, "BAR: the tab "));
        expect(lineOf(screen, "HINT LINE: ").endsWith(")"), lineOf(screen, "HINT LINE: "));
        expect(lineOf(screen, "PLAY STRIP: ").contains("(plain, under 60 %)"), lineOf(screen, "PLAY STRIP: "));
        expect(rig.click("tab.layerB.menu") && rig.click("tab.layerB.menu.Solo"), "solo off");
        rig.panel->frameNow();
        expect(lineOf(rig.screen(), "BAR: the tab ").contains("no layer soloed or muted"), lineOf(rig.screen(), "BAR: the tab "));
        board.setNotice("A notice", 6000);
        expect(lineOf(rig.screen(), "HINT LINE: ").contains("A notice (a notice for 6 s)"), lineOf(rig.screen(), "HINT LINE: "));
        board.setNotice({}, 1);

        beginTest("Ctrl+C and Ctrl+V: the focused knob's card only while its mark shows; a click's focus is not the target");
        {
            expect(rig.click("tab.layerA"));
            rig.panel->frameNow();
            auto& hint = board.hintLine();
            // a knob of P1 focused by the keys, its mark shown: Ctrl+C copies P1, Ctrl+V pastes into P1 (both said on
            // the hint line, the card named)
            const juce::KeyPress ctrlC('c', juce::ModifierKeys::commandModifier, 0), ctrlV('v', juce::ModifierKeys::commandModifier, 0);
            (void) rig.panel->keysForMcp({}, "card.A.P1.knob.1");
            board.pointAt(nullptr);
            expect(rig.panel->keyPressed(ctrlC), "Ctrl+C taken");
            logMessage("Ctrl+C: " + hint.noticeNow());
            // 0.11.0 (WP34 bundle 3): the card by its name, "Copied A · Ladder", no "P1"
            const auto p1 = coolsynth::ui::names::placeOf(rig.synth->getValueTreeState(), "pA.p1");
            expect(hint.noticeNow().contains(p1), "copied the focused card: " + hint.noticeNow());
            board.setNotice({}, 1);
            (void) rig.panel->keysForMcp({}, "card.A.P1.knob.3"); // 0.11.0 (WP34 bundle 2): a slot setting of P1's, past Env
            board.pointAt(nullptr);
            expect(rig.panel->keyPressed(ctrlV), "Ctrl+V taken");
            logMessage("Ctrl+V: " + hint.noticeNow());
            expect(hint.noticeNow().contains("into " + p1), "pasted into the focused card: " + hint.noticeNow());
            // a mouse press hides the mark: the focused knob is no longer the target, nothing under the pointer
            board.setNotice({}, 1);
            coolsynth::panel::focus::noteMouse();
            expect(! rig.panel->keyPressed(ctrlV), "after a click: Ctrl+V finds no target");
            expect(hint.noticeNow().isEmpty(), "nothing said: " + hint.noticeNow());
        }

        beginTest("Ctrl+V after the lid closes: the hidden card is not the target (WP27, what could not be checked)");
        {
            (void) rig.panel->keysForMcp({}, "card.A.P1.knob.1");
            (void) rig.panel->keyPressed(juce::KeyPress('c', juce::ModifierKeys::commandModifier, 0));
            rig.lid(false);
            board.pointAt(nullptr);
            board.setNotice({}, 1);
            coolsynth::panel::focus::noteKeys(); // the mark would show: the card is still hidden
            expect(! rig.panel->keyPressed(juce::KeyPress('v', juce::ModifierKeys::commandModifier, 0)), "Ctrl+V finds no target");
            expect(board.hintLine().noticeNow().isEmpty(), "nothing pasted into a card the lid hides: " + board.hintLine().noticeNow());
        }

        beginTest("A controller unplugged: the card's outline and the badges go (WP27, what could not be checked)");
        {
            coolsynth::midi::ControllerMap map;
            map.name = "Your controller";
            map.link(coolsynth::midi::Place::knob1, { coolsynth::midi::ControlId::Kind::cc, 1, 21 }, coolsynth::midi::Encoding::absolute);
            setup.useForTesting(map);
            setup.setOpenInputs({ "Some keyboard" });
            rig.lid(true);
            expect(rig.click("tab.layerA") && rig.click("card.A.P1"), "P1 pressed: the controller's knobs on it");
            rig.panel->frameNow();
            screen = rig.screen();
            // 0.11.0 (WP34 bundle 3): the card by its name ("A · Ladder"), no "P1"
            expect(screen.contains("outlined in ink: A" + dot) && ! screen.contains("outlined in ink: A" + dot + "P1"),
                   screen.fromFirstOccurrenceOf("RACK: ", false, false).upToFirstOccurrenceOf("HINT LINE", false, false).getLastCharacters(200));
            expect(lineOf(screen, "CONTROLLER MARKS: ").contains("shown"), lineOf(screen, "CONTROLLER MARKS: "));
            setup.setOpenInputs({});
            rig.panel->frameNow();
            screen = rig.screen();
            expect(screen.contains("; no card outlined"), screen.fromFirstOccurrenceOf("RACK: ", false, false).upToFirstOccurrenceOf("HINT LINE", false, false).getLastCharacters(200));
            expect(lineOf(screen, "CONTROLLER MARKS: ").contains("hidden"), lineOf(screen, "CONTROLLER MARKS: "));
            setup.forgetOpenInputsForTesting();
            setup.useForTesting({});
        }

        beginTest("The Matrix's chosen routing kept across a change of layer (WP27, what could not be checked); its grid ring in ink");
        {
            rig.lid(true);
            expect(rig.click("tab.layerA"));
            // WP29 bundle 4: LFO 1's chip from "+ Add modulator" where the sound does not use it
            expect(rig.panel->clickForMcp("source.add", std::nullopt, "Voice LFO 1").startsWith("Clicked"), "LFO 1's chip");
            expect(rig.panel->dragForMcp("source.lfo1", "card.A.P1.knob.1").startsWith("Dragged"), "a routing: LFO 1 onto P1's first knob");
            expect(rig.click("tab.matrix"));
            rig.panel->frameNow();
            auto& matrix = board.matrix();
            expect(rig.click("matrix.list"));
            expect(rig.click("matrix.row.1"), "the first routing chosen");
            rig.panel->frameNow();
            const int chosen = matrix.selection();
            const auto said = lineOf(board.matrix().says(), "    1. ");
            logMessage("chosen " + juce::String(chosen) + ": " + said);
            expect(chosen >= 0 && said.contains("(selected)"), "chosen: " + said);
            expect(rig.click("tab.layerB") && rig.click("tab.matrix"), "to layer B and back");
            rig.panel->frameNow();
            expectEquals(matrix.selection(), chosen, "the same routing chosen");
            expect(rig.click("tab.layerA") && rig.click("tab.matrix"), "to layer A and back");
            rig.panel->frameNow();
            expectEquals(matrix.selection(), chosen, "still");
            expect(board.skin().colours.cellRing == board.skin().colours.ink, "the grid's ring in ink on Graphite");
            expect(rig.click("matrix.grid"), "the grid");
            rig.panel->frameNow();
            shootBothLooks(*rig.panel, "098-matrix-ring");
            (void) rig.click("matrix.list");
        }
        setup.useForTesting({});
    }
};

static StateRepairsTests stateRepairsTests;

/* WP27's state list, walked once: each state set through the MCP's tools (clickForMcp, keysForMcp, hoverForMcp,
   computerKeysForMcp, dragForMcp: the functions the server's click, keys, hover, computer keys and drag tools call) and
   read back from read_screen; what they cannot reach is listed with why. */
class StateWalkTests final : public juce::UnitTest
{
public:
    StateWalkTests() : juce::UnitTest("Panel (0.9.8): WP27's state list walked through the MCP's tools", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        setup.useForTesting({});
        beginTest("Each state in and out through the tools, read back from read_screen");
        Rig rig;
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& model = rig.synth->getInterfaceModel();
        juce::ignoreUnused(model);

        struct State
        {
            juce::String name;
            std::function<bool()> in;     // through the tools; false: the way in refused
            juce::String says;            // what read_screen says once in
            std::function<void()> out;    // back, where the walk goes on
        };
        const auto click = [&rig](const juce::String& n) { return [&rig, n] { return rig.click(n); }; };
        const auto clicks = [&rig](juce::StringArray names)
        {
            return [&rig, names]
            {
                bool all = true;
                for (const auto& n : names)
                    all = rig.click(n) && all;
                return all;
            };
        };
        const auto nothing = [] {};
        std::vector<State> states {
            // the window
            // 0.25.0 (D604): the lid is the Editor view (view.editor), the keys' fold the view switch's Keys (view.keys)
            { "Editor shown", [&rig] { rig.lid(false); return rig.click("view.editor"); }, "Editor shown on", nothing },
            { "The tab LAYER B", click("tab.layerB"), "Editor shown on Layer B", [&rig] { (void) rig.click("tab.layerA"); } },
            { "The tab MATRIX", click("tab.matrix"), "MATRIX: ", [&rig] { (void) rig.click("tab.layerA"); } },
            { "The Matrix as a grid", clicks({ "tab.matrix", "matrix.grid" }), "as a grid", [&rig] { (void) rig.click("matrix.list"); (void) rig.click("tab.layerA"); } },
            { "Keys hidden", click("view.keys"), "Keys hidden", [&rig] { (void) rig.click("view.keys"); } },
            // 0.12.0 (WP39): the effects row no longer folds to a line; a lane's strip folds every card of its lane
            { "A lane folded", click("rack.A.sources"), "every card folded", [&rig] { (void) rig.click("rack.A.sources"); } },
            { "Value arcs off", clicks({ "prefs", "prefs.valueArcs.off" }), "no value marks on knobs", [&rig] { (void) rig.click("prefs.valueArcs.on"); (void) rig.click("escape"); } },
            { "Theme Ice", clicks({ "prefs", "prefs.theme.silver" }), ", ice.", [&rig] { (void) rig.click("prefs.theme.graphite"); (void) rig.click("escape"); } },
            // a sound
            { "Edited", [&rig] { return rig.panel->clickForMcp("card.A.P1.knob.1", 0.3).startsWith("Clicked"); }, "(edited)", nothing },
            // 0.25.0 (D604): the name opens the sound list's popup, its Browse… the browser
            { "The browser open", clicks({ "sound.name", "list.browse" }), "BROWSER (over the panel", [&rig] { (void) rig.click("escape"); } },
            { "Save sound open", click("play.save"), "SAVE SOUND (over the panel", [&rig] { (void) rig.click("escape"); } },
            { "Preferences open", click("prefs"), "A card covers the panel: Preferences", [&rig] { (void) rig.click("escape"); } },
            // playing
            { "Arp on", click("play.arp"), "on, lit (a click switches it off)", [&rig] { (void) rig.click("play.arp"); } },
            { "Solo B", clicks({ "tab.layerB.menu", "tab.layerB.menu.Solo" }), "Solo on layer B", [&rig] { (void) rig.click("tab.layerB.menu"); (void) rig.click("tab.layerB.menu.Solo"); } },
            // shaping a layer
            // 0.11.0 (WP34): "unfolded" is the opened card, opened by its side tab (card.X.Y.arrow); read_screen says
            // "opened: card.A.AMPEG, ..."; Escape closes it. 0.11.0 repair: only a card that hides settings has a side tab
            // and the MCP refuses one that has none; Amp EG always hides some. 0.12.0 (WP39): the side tab is the bigger
            // arrow (card.X.Y.grow, .arrow its alias); compact went, a card folds by its smaller arrow (.shrink)
            { "A card opened", click("card.A.AMPEG.grow"), "opened: card.A.AMPEG", [&rig] { (void) rig.click("escape"); } },
            { "A card folded", click("card.A.P1.shrink"), "(folded)", [&rig] { (void) rig.click("card.A.P1.grow"); } },
            { "A knob's typing box, a refused value", [&rig] { return rig.panel->clickForMcp("card.A.P1.knob.1", {}, "abc").isNotEmpty(); }, "is not a value", [&rig] { (void) rig.click("escape"); } },
            { "A menu open", click("card.A.P1.knob.1.menu"), "menu", [&rig] { (void) rig.click("escape"); } },
            // modulation
            { "Hovering a source", [&rig] { return rig.panel->clickForMcp("source.add", std::nullopt, "Voice LFO 1").startsWith("Clicked") && rig.panel->hoverForMcp("source.lfo1").isNotEmpty(); }, "OUTLINE: ", [&rig] { (void) rig.panel->hoverForMcp("nothing"); } },
            { "A drag in progress", [&rig] { return rig.panel->dragForMcp("source.lfo1", "card.A.P1.knob.1", false).isNotEmpty(); }, "DRAG: ", [&rig] { (void) rig.click("escape"); } },
            { "The knob's box open", click("card.A.P1.knob.1.name"), "beside its knob", [&rig] { (void) rig.click("box.close"); } },
            { "The chosen source", [&rig] { return rig.panel->clickForMcp("source.add", std::nullopt, "Voice LFO 2").startsWith("Clicked"); }, "the chosen one Voice LFO 2", nothing }, // WP29: + Add modulator
            // setup and help
            { "MIDI learn waiting", clicks({ "card.A.P1.knob.1.menu", "card.A.P1.knob.1.menu.MIDI learn" }), "tagged Learn", [&rig] { (void) rig.click("escape"); } },
            { "The controller card open", clicks({ "prefs", "prefs.controller" }), "the controller setup", [&rig] { (void) rig.click("escape"); (void) rig.click("escape"); } },
            { "Undo available", [&rig] { return rig.panel->keysForMcp({ "Ctrl+Z" }).isNotEmpty(); }, "Undo", nothing },
            { "Keyboard focus and its mark", [&rig] { return rig.panel->keysForMcp({ "Tab" }).isNotEmpty(); }, "FOCUS", nothing },
        };

        rig.lid(true);
        (void) rig.click("tab.layerA");
        rig.panel->frameNow();
        juce::StringArray reached, notReached;
        for (auto& s : states)
        {
            const auto before = rig.screen();
            const bool in = s.in();
            rig.panel->frameNow();
            const auto after = rig.screen();
            const bool said = in && after != before && after.contains(s.says);
            (said ? reached : notReached).add(s.name + (said ? juce::String() : in ? " (read_screen did not say \"" + s.says + "\")" : juce::String(" (the way in refused)")));
            s.out();
            rig.panel->frameNow();
        }
        logMessage("Reached through the tools and said: " + reached.joinIntoString("; "));
        logMessage("Not reached: " + notReached.joinIntoString("; "));
        // what the tools cannot reach at all, by design or because no device or file is here
        logMessage("Out of the tools' reach: the window's scale (no tool resizes the window; said as design pixels); notes held "
                   "and the computer keys' group (the computer keys are the app's; this test runs the plugin's processor; the "
                   "server's controller tool plays a note, McpServerTests); a host's own "
                   "Ctrl+Z (no host here); NO AUDIO, the OUT meter and the CPU band past 60 % (no audio device runs in a test); "
                   "a sound not installed, a missing file and a library instrument loading (they need files this computer may "
                   "lack); the MiniLab 3 on its driver (no device: the driver's test feeds it); the guided setup's 17 steps "
                   "(walked by its own tests); a knob held in a drag (a held gesture, not said as a state); \"the first key only "
                   "shows the mark\" (not said); the list holding the arrow keys (not said).");
        expect(notReached.isEmpty(), "every state the walk sets is said: " + notReached.joinIntoString("; "));
        setup.useForTesting({});
    }
};

static StateWalkTests stateWalkTests;
