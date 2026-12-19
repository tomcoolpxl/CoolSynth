// 0.9.8's picks of WP27 (the panel's complete state): the sound list's wheel scrolls and the lit row stays on the sound
// playing (pick 1 A); the chosen source chip filled in its own colour (pick 2 A); a waiting MIDI learn's amber ring and
// LEARN tag (pick 3 A); the knob's box beside the knob with a tail, the knob ringed while it stands (pick 4 A). Each
// through the MCP's names and read_screen, and pictured in both looks. Group "Interface"; the processor on the heap.

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/SoundList.h"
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
}

class PanelStatePicksTests final : public juce::UnitTest
{
public:
    PanelStatePicksTests() : juce::UnitTest("Panel (0.9.8): WP27's picks, the list's wheel, the chosen chip, the learn's mark, the box beside its knob", "Interface") {}

    void runTest() override
    {
        using coolsynth::controls::Knob;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        setup.useForTesting({});
        beginTest("Pick 1 A: the wheel scrolls the sound list; the cursor and the lit row stay on the sound playing");
        auto synth = std::make_unique<SynthAudioProcessor>();
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& model = synth->getInterfaceModel();

        {
            // 0.25.0 (D604): the sound list is a popup the sound's name opens, no longer the closed lid's lane
            if (! board.soundListOpen())
                board.openBrowser();
            panel->frameNow();
            expect(board.soundListOpen(), "the sound list's popup open");
            while (model.inCategory())
                model.browserBack();
            const int room = model.browserList().rows.indexOf("Main Stage");
            expect(room >= 0, "Main Stage among the rooms");
            model.clickBrowserRow(room);
            panel->frameNow();
            const auto list = model.browserList();
            logMessage(juce::String(list.rows.size()) + " rows, the cursor on " + juce::String(list.cursor) + ", playing " + juce::String(list.used));
            expect(list.rows.size() > 7, "a room longer than the list's five rows");
            const auto before = synth->getPatchName();
            const int cursor = list.cursor;
            const auto shownBefore = lineOf(board.soundList().says(), "the list ");
            auto* row = board.map().find("list.row." + juce::String(cursor + 1));
            expect(row != nullptr && row->isVisible(), "the cursor's row in view");
            for (int notch = 0; notch < 3 && row != nullptr; ++notch)
            {
                juce::MouseWheelDetails down {};
                down.deltaY = -0.35f;
                auto mouse = juce::Desktop::getInstance().getMainMouseSource();
                const auto at = row->getLocalBounds().getCentre().toFloat();
                const auto now = juce::Time::getCurrentTime();
                board.soundList().mouseWheelMove(juce::MouseEvent(mouse, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, row, row, now, at, now, 1, false), down);
            }
            panel->frameNow();
            const auto shownAfter = lineOf(board.soundList().says(), "the list ");
            logMessage("before: " + shownBefore);
            logMessage("after: " + shownAfter);
            expect(shownAfter != shownBefore && shownAfter.contains("(scrolled by the wheel)"), "the rows in view moved");
            expectEquals(model.browserList().cursor, cursor, "the cursor stayed");
            expectEquals(synth->getPatchName(), before, "nothing loaded");
            const auto screen = panel->describeForMcp(true);
            expect(screen.contains("scrolled by the wheel"), "read_screen says the list was scrolled");
            shootBothLooks(*panel, "098-list-wheel");
            // the arrows bring the rows back around the cursor, and load
            model.cursorBrowser(1);
            panel->frameNow();
            expect(! board.soundList().says().contains("(scrolled by the wheel)"), "an arrow: around the cursor again");
            auto* lit = board.map().find("list.row." + juce::String(model.browserList().cursor + 1));
            expect(lit != nullptr && lit->isVisible(), "the cursor's row in view again");
        }

        beginTest("Pick 2 A: the chosen chip filled in its own colour; the 2 px ink outline left to the controller's card");
        {
            // 0.25.0 (D604): the popup closed, the Editor view shown (the old lid opened)
            (void) board.closeSoundList();
            if (! synth->getViewState().lidOpen)
                (void) panel->clickForMcp("view.editor");
            (void) panel->clickForMcp("tab.layerA");
            expect(panel->clickForMcp("source.lfo1").startsWith("Clicked"), "LFO 1 chosen by a click");
            panel->frameNow();
            expect(board.rack().strip().says().contains("the chosen one Voice LFO 1"), board.rack().strip().says());
            shootBothLooks(*panel, "098-chosen-chip");
        }

        beginTest("Pick 3 A: a waiting MIDI learn rings its knob in amber and tags it LEARN, until Escape or a control heard");
        {
            auto* cutoff = dynamic_cast<Knob*>(board.map().find("card.A.P1.knob.1"));
            expect(cutoff != nullptr, "P1's first knob");
            if (cutoff != nullptr)
            {
                expect(panel->clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
                expect(panel->clickForMcp("card.A.P1.knob.1.menu.MIDI learn").startsWith("Clicked"));
                panel->frameNow();
                expect(cutoff->learning(), "the knob is marked");
                expect(cutoff->getDescription().contains("MIDI learn waiting"), cutoff->getDescription());
                auto screen = panel->describeForMcp(true);
                expect(lineOf(screen, "CONTROLLER: ").contains("its knob ringed in amber and tagged Learn"), lineOf(screen, "CONTROLLER: "));
                expect(board.hintLine().noticeNow().startsWith("MIDI learn "), "the words held: " + board.hintLine().noticeNow());
                shootBothLooks(*panel, "098-learn");
                logMessage("Escape: " + panel->clickForMcp("escape"));
                panel->frameNow();
                expect(! cutoff->learning(), "Escape: the mark goes");
                // again, and a control heard ends it
                (void) panel->clickForMcp("card.A.P1.knob.1.menu");
                (void) panel->clickForMcp("card.A.P1.knob.1.menu.MIDI learn");
                panel->frameNow();
                expect(cutoff->learning(), "marked again");
                for (int v : { 64, 70, 76, 70, 64 })
                    setup.hear({ { coolsynth::midi::ControlId::Kind::cc, 1, 74 }, v, false }, &synth->getControllerInput());
                setup.finishLearningNow();
                panel->frameNow();
                expect(! cutoff->learning(), "heard: the mark goes");
                expect(setup.map().linkOf(cutoff->parameter()->getParameterID()) != nullptr, "learned");
            }
        }

        beginTest("Pick 4 A: the knob's box opens beside the knob with a tail toward it; the knob ringed while it stands");
        {
            auto& rack = board.rack();
            int rightOf = 0, leftOf = 0;
            // a card at the row's right end: I3 a Phaser
            if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(model.slotsOf(3, 0)[2].typeId)))
                model.setSlotType(0, 3, 2, type->choices.indexOf("Phaser"));
            panel->frameNow();
            for (const auto* name : { "card.A.P1.knob.1", "card.A.G1.knob.4", "card.A.I3.knob.1", "card.A.I3.knob.2",
                                      "card.A.L1.knob.4", "card.A.E1.knob.4", "card.A.P2.knob.4" })
            {
                auto* knob = dynamic_cast<Knob*>(board.map().find(name));
                bool shown = knob != nullptr;
                for (juce::Component* at = knob; shown && at != nullptr && at != &board; at = at->getParentComponent())
                    shown = at->isVisible();
                if (! shown)
                {
                    logMessage(juce::String(name) + ": not on the panel");
                    continue;
                }
                expect(panel->clickForMcp(juce::String(name) + ".name").startsWith("Clicked"), juce::String(name) + "'s name");
                panel->frameNow();
                expect(rack.box().isOpen(), "the box open");
                const auto anchor = board.getLocalArea(knob->getParentComponent(), knob->box().toFloat()).withSizeKeepingCentre(48.0f, static_cast<float>(knob->box().getHeight()));
                const auto box = board.getLocalArea(rack.box().getParentComponent(), rack.box().getBounds()).toFloat();
                // 10 beside the knob's 48 column, 34 from its middle (WP29's knobBox(), D489; 8 in 0.9.8)
                const bool right = std::abs(box.getX() - (anchor.getRight() + 10.0f)) < 1.0f;
                const bool left = std::abs(box.getRight() - (anchor.getX() - 10.0f)) < 1.0f;
                expect(right || left, juce::String(name) + ": 10 beside the knob, at " + box.toString() + ", the knob's column " + anchor.toString());
                expect(! box.intersects(anchor.withHeight(knob->look().size)), "the knob not covered");
                const auto tail = rack.box().tailArea().toFloat();
                const float middle = board.getLocalPoint(knob, knob->centre()).y;
                const bool inGap = right ? tail.getX() >= anchor.getRight() - 0.5f && tail.getRight() <= box.getX() + 1.5f
                                         : tail.getRight() <= anchor.getX() + 0.5f && tail.getX() >= box.getRight() - 1.5f;
                expect(! tail.isEmpty() && inGap && std::abs(tail.getCentreY() - middle) < 1.0f,
                       "the tail in the gap at the knob's middle: " + tail.toString() + ", the knob's middle " + juce::String(middle));
                expect(rack.box().tailPointsLeft() == right, "the tail toward the knob");
                (right ? rightOf : leftOf) += 1;
                expect(knob->boxOpen(), "the knob ringed");
                const auto screen = panel->describeForMcp(true);
                expect(screen.contains("beside its knob") && screen.contains("the knob ringed"), lineOf(screen, "  the knob's box"));
                logMessage(juce::String(name) + ": the box " + (right ? "right" : "left") + " of the knob, at " + box.toString() + ", its tail " + tail.toString());
                if (juce::String(name) == "card.A.P1.knob.1")
                    shootBothLooks(*panel, "098-knob-box");
                rack.box().close();
                panel->frameNow();
                expect(! knob->boxOpen() && rack.box().tailArea().isEmpty(), "closed: the ring and the tail go");
            }
            // the left side at the window's right edge is the drop's own placing (D420), held by PanelRackTests; no card of
            // this sound reaches the edge
            expect(rightOf > 0, "seen: right of " + juce::String(rightOf) + ", left of " + juce::String(leftOf));
        }
        editor.reset();
        setup.useForTesting({});
    }
};

static PanelStatePicksTests panelStatePicksTests;
