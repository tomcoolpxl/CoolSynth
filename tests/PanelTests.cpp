// The new panel's shell (D375, interface package WP04): its knobs worked with the mouse, its frames, what it costs to
// draw, and the window's size. Group "Panel".

#include <algorithm>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/FrameClock.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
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

    /** The median of nine paints, in ms, into an image at the window's usual scale (1.75), with the software
        renderer, as WP01's kit test and the 303 measure (D351). */
    template <class Paint>
    double medianMs(int w, int h, Paint&& paint)
    {
        std::vector<double> ms;
        for (int i = 0; i < 9; ++i)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(w) * 1.75f), juce::roundToInt(static_cast<float>(h) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            paint(g);
            ms.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
        }
        std::sort(ms.begin(), ms.end());
        return ms[ms.size() / 2];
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
            // a double-click on the number, and Enter, open the small text box; Escape leaves it
            macro->mouseDoubleClick(mouseAt(*macro, macro->numberArea().getCentre(), juce::ModifierKeys::leftButtonModifier, 2));
            expect(macro->typing(), "the text box over the number");
            expectWithinAbsoluteError(macroParameter->getValue(), 0.5f, 0.005f, "a double-click on the number does not reset");
            // the text box tells of Escape and Enter by a message (JUCE posts them): their handlers are called here
            if (auto* box = dynamic_cast<juce::TextEditor*>(macro->getChildComponent(0)); box != nullptr && box->onEscapeKey)
                box->onEscapeKey();
            expect(! macro->typing(), "Escape left it");
            expect(macro->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Enter opens it");
            expect(macro->typing());
            if (auto* box = dynamic_cast<juce::TextEditor*>(macro->getChildComponent(0)))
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

        auto& repaints = board.repaints();
        board.setShowingForTesting(true);
        double now = 0.0;
        auto frame = [&] { now += 1.0 / 60.0; board.frame(now); };

        beginTest("With nothing changing, twenty frames cause no paint call");
        {
            frame(); // what the steps above left to look at
            frame();
            const int before = repaints.asked();
            for (int i = 0; i < 20; ++i)
                frame();
            expectEquals(repaints.asked(), before, "no repaint asked for");
            expect(synth->getLiveState().wanted(), "a window showing wants the live tap");
        }

        beginTest("Setting one parameter from outside repaints only the knob bound to it");
        {
            repaints.forget();
            auto* p = brightness->parameter();
            expect(p != nullptr);
            if (p != nullptr)
                p->setValueNotifyingHost(p->getValue() > 0.6f ? 0.3f : 0.8f); // as a host's automation, a controller, the MCP
            expect(repaints.since().empty(), "nothing before the frame");
            frame();
            expectEquals(static_cast<int>(repaints.since().size()), 1, "one repaint");
            expect(! repaints.since().empty() && repaints.since().front() == brightness, "Brightness's knob");
            repaints.forget();
            frame();
            expect(repaints.since().empty(), "and nothing on the next frame");
        }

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
        }

        beginTest("A click on a row, a button or the panel's ground leaves the computer's keys with the editor, not the search field");
        {
            // Seen in the running app (WP04's check): JUCE hands the keys of a click on something that takes none to the
            // first control that does, the search field, which then swallows a DAW's space bar and the list's keys.
            using coolsynth::panel::Board;
            auto* search = board.map().find("search");
            expect(search != nullptr);
            for (const char* name : { "row.1", "list.byRoom", "sound.next", "prefs", "lid", "keys.fold", "keyboard", "soundList", "playStrip", "hintLine", "keysRow" })
            {
                auto* c = board.map().find(name);
                expect(c != nullptr, juce::String(name) + " is in the map");
                if (c == nullptr)
                    continue;
                expect(! c->getMouseClickGrabsKeyboardFocus(), juce::String(name) + ": a click on it moves no keys by itself");
                expect(! Board::keepsKeys(c), juce::String(name) + ": the board gives the keys to the editor");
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

        beginTest("What the panel costs to draw: the software renderer at 175 %");
        {
            auto& strip = board.playStrip();
            const auto knobAt = macro->getBounds();
            const int kw = knobAt.getWidth(), kh = knobAt.getHeight();
            const int sw = strip.getWidth(), sh = strip.getHeight();
            // a knob's repaint, as JUCE does it: its section copies that rectangle from its kept image, the knob draws over it
            const auto knobRepaint = [&](juce::Graphics& g)
            {
                g.setOrigin(-knobAt.getPosition());
                g.reduceClipRegion(knobAt);
                strip.paint(g);
                g.setOrigin(knobAt.getPosition());
                macro->paint(g);
            };
            // a frame of the Play strip: its kept still parts with one knob moving over them
            const auto stripFrame = [&](juce::Graphics& g)
            {
                strip.paint(g);
                g.setOrigin(knobAt.getPosition());
                macro->paint(g);
            };
            // the whole window made anew: every kept image dropped, then everything drawn
            const auto whole = [&](juce::Graphics& g)
            {
                board.setSkin(synth->panelTheme(), synth->panelValueMarks());
                board.paintEntireComponent(g, false);
            };
            const double firstWholeMs = medianMs(board.getWidth(), board.getHeight(), whole); // words shaped the first time too
            medianMs(sw, sh, stripFrame); // the kept image made at this scale once
            const double knobMs = medianMs(kw, kh, knobRepaint);
            const double frameMs = medianMs(sw, sh, stripFrame);
            const double wholeMs = medianMs(board.getWidth(), board.getHeight(), whole);
            logMessage("draw, ms (median of 9, software renderer at 175 %): one knob's repaint " + juce::String(knobMs, 3)
                       + "; a frame of the Play strip's kept still parts with one knob moving " + juce::String(frameMs, 2)
                       + "; the whole window made anew " + juce::String(wholeMs, 1) + " (the median of nine, the first of them "
                       + juce::String(firstWholeMs, 1) + " with the shaping); the budget for it 150, printed, not held");
            // the budget, failed at half as much again (the package)
            expect(knobMs < 1.5, "one knob's repaint: " + juce::String(knobMs, 3) + " ms, over 1.5 (budget 1)");
            expect(frameMs < 7.5, "a frame of the Play strip with one knob moving: " + juce::String(frameMs, 2) + " ms, over 7.5 (budget 5)");
        }

        beginTest("The window asked to be taller than the screen comes out no taller than the screen");
        {
            const int screen = panel->screenHeight();
            editor->setSize(PanelEditor::designWidth * 4, panel->designHeight() * 4);
            logMessage("asked for " + juce::String(panel->designHeight() * 4) + " high, got " + juce::String(editor->getHeight()) + " on a screen "
                       + juce::String(screen) + " high");
            expect(editor->getHeight() <= screen, "no taller than the screen");
            expectWithinAbsoluteError(static_cast<double>(editor->getWidth()) / editor->getHeight(),
                                      static_cast<double>(PanelEditor::designWidth) / panel->designHeight(), 0.01, "the shape kept");
            editor->setSize(PanelEditor::designWidth, panel->designHeight());
        }

        beginTest("A window a pixel wider than the board's shape: the board stays at its scale, on a whole pixel");
        {
            // the app's window at 175 % comes out 1281 wide; JUCE's standalone holder hands the editor that width
            editor->setSize(PanelEditor::designWidth + 1, panel->designHeight());
            const auto t = board.getTransform();
            logMessage("editor " + juce::String(editor->getWidth()) + " x " + juce::String(editor->getHeight()) + ": board scale "
                       + juce::String(t.mat00, 6) + ", at " + juce::String(t.mat02, 3) + ", " + juce::String(t.mat12, 3));
            expectEquals(t.mat00, 1.0f, "the scale is exactly 1");
            expectEquals(t.mat02, std::floor(t.mat02), "a whole pixel across");
            expectEquals(t.mat12, std::floor(t.mat12), "and down");
            editor->setSize(PanelEditor::designWidth, panel->designHeight());
            expect(board.getTransform().isIdentity(), "at its design size, no transform at all");
        }
    }
};

static PanelTests panelTests;
