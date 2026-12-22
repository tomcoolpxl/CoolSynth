// The top strip of 0.10.0 (WP29 bundle 2, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md): the
// faders work as knobs, and Layer A's meter passes its presses to its fader. Read through the map and the MCP's calls,
// as an agent reads the panel. Group "Top strip (0.10.0): ...". The processors and editors live on the heap (MSVC Debug
// frames).

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

namespace
{
    using coolsynth::controls::Knob;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct Open
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The editor on Supersaw, the Editor view hidden (was the lid closed), Controls and Keys shown; no panel: null.
        0.32.0 (D647): Play and Editor are one pair, exactly one on, so the Editor hidden is the Play view (Play's click;
        a click on the lit Editor, "lid", keeps it). */
    Open openOnSupersaw()
    {
        Open o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            const auto& view = o.synth->getViewState();
            if (! view.playOpen || view.lidOpen)
                (void) o.panel->clickForMcp("view.play");
            if (! view.macrosOpen)
                (void) o.panel->clickForMcp("view.controls");
            if (view.keysFolded)
                (void) o.panel->clickForMcp("view.keys");
            o.panel->frameNow();
        }
        return o;
    }

    juce::MouseEvent mouseOn(juce::Component& c, juce::Point<float> p, juce::Point<float> down, juce::ModifierKeys mods = {}, int clicks = 1, bool dragged = false)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, clicks, dragged);
    }
}

class TopStripFaderTests final : public juce::UnitTest
{
public:
    TopStripFaderTests() : juce::UnitTest("Top strip (0.10.0): the faders and the meter", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A fader works as a knob: dragged, wheeled, double-clicked, typed, each one undo step");
        auto o = openOnSupersaw();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();

        auto* layerA = dynamic_cast<Knob*>(map.find("fader.layerA"));
        expect(layerA != nullptr, "fader.layerA a fader");
        if (layerA == nullptr)
            return;

        const auto oneStep = [&](const juce::String& what, const std::function<void()>& gesture)
        {
            panel.frameNow();
            const auto before = layerA->valueText();
            gesture();
            panel.frameNow();
            const auto after = layerA->valueText();
            expect(after != before, what + ": moved from " + before);
            expect(synth.undo(), what + ": an undo step");
            panel.frameNow();
            expectEquals(layerA->valueText(), before, what + ": one undo step back to " + before + " (it read " + after + ")");
        };
        const auto middle = layerA->centre();
        oneStep("dragged", [&]
        {
            layerA->mouseDown(mouseOn(*layerA, middle, middle));
            layerA->mouseDrag(mouseOn(*layerA, middle.translated(0.0f, 20.0f), middle, juce::ModifierKeys::leftButtonModifier, 1, true));
            layerA->mouseDrag(mouseOn(*layerA, middle.translated(0.0f, 40.0f), middle, juce::ModifierKeys::leftButtonModifier, 1, true));
            layerA->mouseUp(mouseOn(*layerA, middle.translated(0.0f, 40.0f), middle, {}, 1, true));
        });
        oneStep("wheeled", [&]
        {
            juce::MouseWheelDetails wheel {};
            wheel.deltaY = -0.234375f;
            for (int i = 0; i < 3; ++i)
                layerA->mouseWheelMove(mouseOn(*layerA, middle, middle), wheel);
        });
        layerA->setFromOutside(0.3f);
        oneStep("double-clicked", [&] { layerA->mouseDoubleClick(mouseOn(*layerA, middle, middle, {}, 2)); });
        oneStep("typed", [&]
        {
            const auto typed = panel.clickForMcp("fader.layerA", std::nullopt, "-12");
            expect(typed.startsWith("Clicked"), typed);
        });
        oneStep("set by the MCP", [&] { expect(panel.clickForMcp("fader.layerA", 0.25).startsWith("Clicked")); });

        beginTest("Layer A's meter passes its presses to the fader (WP33): a drag, the wheel and a double-click as on the track");
        {
            juce::Component* meterA = nullptr;
            for (auto* c : board.playStrip().getChildren())
                if (c->getTitle() == "Layer A meter")
                    meterA = c;
            expect(meterA != nullptr, "Layer A's meter");
            if (meterA != nullptr)
            {
                // 0.25.0 (D604): the meter's bars in their window 5 after the fader's box, from the groove's middle + 18
                // to + 25; cx + 23.5 is on its second column, where it takes the mouse
                const auto cx = board.getLocalPoint(layerA, layerA->centre());
                const auto onMeter = meterA->getLocalPoint(&board, cx.translated(23.5f, 0.0f));
                expect(meterA->hitTest(juce::roundToInt(onMeter.x), juce::roundToInt(onMeter.y)), "the meter takes the mouse there");
                expect(board.getComponentAt(cx.translated(23.5f, 0.0f).roundToInt()) == meterA, "the meter is what the mouse finds");
                const auto dragOn = [&](juce::Component& c, juce::Point<float> at)
                {
                    c.mouseDown(mouseOn(c, at, at));
                    c.mouseDrag(mouseOn(c, at.translated(0.0f, 20.0f), at, juce::ModifierKeys::leftButtonModifier, 1, true));
                    c.mouseDrag(mouseOn(c, at.translated(0.0f, 40.0f), at, juce::ModifierKeys::leftButtonModifier, 1, true));
                    c.mouseUp(mouseOn(c, at.translated(0.0f, 40.0f), at, {}, 1, true));
                };
                layerA->setFromOutside(0.6f);
                panel.frameNow();
                dragOn(*layerA, middle);
                panel.frameNow();
                const float byTrack = layerA->value();
                expect(synth.undo(), "the track's drag undone");
                panel.frameNow();
                oneStep("dragged on the meter", [&] { dragOn(*meterA, onMeter); });
                dragOn(*meterA, onMeter);
                panel.frameNow();
                expectWithinAbsoluteError(layerA->value(), byTrack, 0.001f, "the meter's drag moves the fader as the track's does");
                expect(synth.undo());
                oneStep("wheeled on the meter", [&]
                {
                    juce::MouseWheelDetails wheel {};
                    wheel.deltaY = -0.234375f;
                    for (int i = 0; i < 3; ++i)
                        meterA->mouseWheelMove(mouseOn(*meterA, onMeter, onMeter), wheel);
                });
                layerA->setFromOutside(0.3f);
                oneStep("double-clicked on the meter", [&] { meterA->mouseDoubleClick(mouseOn(*meterA, onMeter, onMeter, {}, 2)); });
            }
        }

        while (synth.undo())
            ;
        o.editor.reset();
    }
};

static TopStripFaderTests topStripFaderTests;
