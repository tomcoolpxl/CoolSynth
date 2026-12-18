// The top strip of 0.10.0 (WP29 bundle 2, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md): the
// chain of chips per layer and the master's, the scope, the Always plate with Glide, Brightness and Space and the four
// faders, the OUT meter on Volume's fader, the Macros strip behind its button, the lid's button at the tab row's end.
// Read through the map and the MCP's calls, as an agent reads the panel. Groups "Top strip (0.10.0): ...". The
// processors and editors live on the heap (MSVC Debug frames).

#include <cmath>
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/LiveTap.h"
#include "ui/controls/Knob.h"

namespace
{
    using coolsynth::controls::Knob;
    namespace sv3 = coolsynth::synth::v3;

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

    /** The editor on Supersaw, the lid closed; no panel: null. */
    Open openOnSupersaw()
    {
        Open o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            if (o.synth->getViewState().lidOpen)
                (void) o.panel->clickForMcp("lid");
            o.panel->frameNow();
        }
        return o;
    }

    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::MouseEvent mouseOn(juce::Component& c, juce::Point<float> p, juce::Point<float> down, juce::ModifierKeys mods = {}, int clicks = 1, bool dragged = false)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, clicks, dragged);
    }

    /** A layer's slots, or the master's, set by type name (empty: the slot emptied). */
    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** The drawing's typical sound: A G1 VA, P1 Ladder, Amp; B G1 Wavetable, P1 SVF, Amp; the master's F1 Delay. */
    void typical(SynthAudioProcessor& synth)
    {
        for (int layer = 0; layer < 2; ++layer)
        {
            for (int i = 0; i < 3; ++i)
            {
                put(synth, layer, 0, i, i == 0 ? (layer == 0 ? "VA" : "Wavetable") : juce::String());
                put(synth, layer, 1, i, i == 0 ? (layer == 0 ? "Ladder" : "SVF") : juce::String());
            }
            for (int i = 0; i < 6; ++i)
                put(synth, layer, 3, i, {});
        }
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, 6 + i, i == 0 ? "Delay" : "");
    }

    /** Every slot filled: the crowded chain. */
    void crowded(SynthAudioProcessor& synth)
    {
        const juce::StringArray sources { "Wavetable", "String", "Noise" }, shapers { "Ladder", "Formant", "Crusher" };
        const juce::StringArray effects { "Chorus", "Phaser", "Delay", "Reverb", "Flanger", "Compressor" };
        for (int layer = 0; layer < 2; ++layer)
        {
            for (int i = 0; i < 3; ++i)
            {
                put(synth, layer, 0, i, sources[i]);
                put(synth, layer, 1, i, shapers[i]);
            }
            for (int i = 0; i < 6; ++i)
                put(synth, layer, 3, i, effects[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, 6 + i, effects[i]);
    }
}

class TopStripChainTests final : public juce::UnitTest
{
public:
    TopStripChainTests() : juce::UnitTest("Top strip (0.10.0): the chain and the scope", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The typical sound: a chip per stage on rows A and B at 75 and 127, the master's at 101, no glass (0.15.0)");
        auto o = openOnSupersaw();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& view = synth.getViewState();

        typical(synth);
        panel.frameNow();
        for (const auto* name : { "chain.A.G1", "chain.A.P1", "chain.A.amp", "chain.B.G1", "chain.B.P1", "chain.B.amp", "chain.master.F1" })
        {
            auto* chip = map.find(name);
            expect(chip != nullptr && shownOn(chip, &board), juce::String(name) + " shown");
            if (chip == nullptr)
                continue;
            const auto at = board.getLocalArea(chip, chip->getLocalBounds());
            const int row = juce::String(name).startsWith("chain.A") ? 75 : juce::String(name).startsWith("chain.B") ? 127 : 101;
            expectEquals(at.getY(), row, juce::String(name) + " on its row");
            expectEquals(at.getHeight(), 42, juce::String(name) + ": 42 high");
            expect(at.getWidth() >= 36, juce::String(name) + ": 36 wide or more");
        }
        expect(map.find("glass.A.G1") == nullptr, "no glass");
        expect(lineOf(map, "chain.A.G1").contains("VA"), "read_screen names the chip: " + lineOf(map, "chain.A.G1"));
        expect(lineOf(map, "chain.A.P1").contains("Ladder"), lineOf(map, "chain.A.P1"));
        expect(lineOf(map, "chain.master.F1").contains("Delay"), lineOf(map, "chain.master.F1"));
        expect(panel.describeForMcp().contains("  chain.A.G1: "), "read_screen lists chain.A.G1");
        expect(board.playStrip().pictureSays().contains("A: VA"), board.playStrip().pictureSays()); // by its name (0.11.0, WP34 bundle 3)
        logMessage("the typical chain: " + board.playStrip().pictureSays());

        beginTest("Nothing chosen: the scope on the newest voice after A's Amp (WP32); a chip clicked with the lid closed opens it on its layer, the scope and the card in hand follow");
        expect(map.find("scope") != nullptr, "the scope by name");
        expect(lineOf(map, "scope").contains(juce::String(juce::CharPointer_UTF8("Scope \xc2\xb7 A \xc2\xb7 Amp, Newest voice"))), "nothing chosen: " + lineOf(map, "scope"));
        expect(! view.lidOpen, "the lid closed");
        const auto said = panel.clickForMcp("chain.B.P1");
        expect(said.startsWith("Clicked"), said);
        panel.frameNow();
        expect(view.lidOpen, "the lid open");
        expectEquals(view.tab, 1, "on layer B's tab");
        expect(lineOf(map, "scope").contains(juce::String(juce::CharPointer_UTF8("Scope \xc2\xb7 B \xc2\xb7 SVF"))), "the scope names B's SVF: " + lineOf(map, "scope"));
        expectEquals(synth.getInterfaceModel().openSlotOf(1, 1), 0, "B's P1 the card in hand");
        expect(lineOf(map, "chain.B.P1").contains("chosen"), "the chip chosen: " + lineOf(map, "chain.B.P1"));
        expect(panel.clickForMcp("chain.master.F1").startsWith("Clicked"));
        panel.frameNow();
        expect(lineOf(map, "scope").contains(juce::String(juce::CharPointer_UTF8("Scope \xc2\xb7 Master \xc2\xb7 Delay"))), lineOf(map, "scope"));
        expect(! lineOf(map, "chain.B.P1").contains("chosen"), "one chosen at a time");
        expect(panel.clickForMcp("chain.A.P1").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(view.tab, 0, "A's chip: layer A's tab");
        expect(lineOf(map, "scope").contains(juce::String(juce::CharPointer_UTF8("Scope \xc2\xb7 A \xc2\xb7 Ladder"))), lineOf(map, "scope"));
        // the scope's trace: the record's scope, the stage asked for (WP32)
        sv3::LiveFrame f {};
        f.scope.stage = 3;
        f.scope.who = 1;
        f.scope.note = 64;
        f.scope.hz = 329.63f;
        f.scope.peak = 0.5f;
        for (int c = 0; c < sv3::liveScopeColumns; ++c)
        {
            const auto v = static_cast<std::int8_t>(juce::roundToInt(100.0f * std::sin(juce::MathConstants<float>::twoPi * 2.0f * static_cast<float>(c) / 192.0f)));
            f.scope.minMax[static_cast<std::size_t>(2 * c)] = f.scope.minMax[static_cast<std::size_t>(2 * c + 1)] = v;
        }
        board.showLive(f, 20.0);
        const auto peaks = board.playStrip().tracePeaks();
        expect(! peaks.empty() && peaks.front() > 0.5f, "the scope draws A's P1 from the record");
        board.showLive(sv3::LiveFrame {}, 20.04);
        expect(! board.playStrip().tracePeaks().empty() && board.playStrip().tracePeaks().front() < 0.01f, "silence: flat");
        (void) panel.clickForMcp("lid");
        panel.frameNow();

        beginTest("The crowded chain: three lines of 28 with short names, the master after A + B (0.15.0)");
        crowded(synth);
        panel.frameNow();
        expect(board.playStrip().pictureSays().contains("crowded"), board.playStrip().pictureSays());
        for (const auto& [name, row] : { std::pair<const char*, int> { "chain.A.G1", 70 }, { "chain.B.G1", 106 }, { "chain.master.F1", 142 } })
            if (auto* chip = map.find(name))
            {
                const auto at = board.getLocalArea(chip, chip->getLocalBounds());
                expectEquals(at.getY(), row, juce::String(name) + " on its line");
                expectEquals(at.getHeight(), 28, juce::String(name) + ": 28 high");
                expect(at.getRight() <= 590, juce::String(name) + " inside the chain's 546, 12 before the scope: " + at.toString());
            }
            else
                expect(false, juce::String(name) + " shown");
        expect(lineOf(map, "chain.A.G1").contains("WT"), "Wavetable's short name: " + lineOf(map, "chain.A.G1"));
        logMessage("the crowded chain: " + board.playStrip().pictureSays());

        beginTest("A muted layer's row says so; an empty layer B shows its dashed box, no chips");
        typical(synth);
        synth.setSoloLayer(0);
        panel.frameNow();
        expect(lineOf(map, "chain.B.G1").contains("muted"), "B muted: " + lineOf(map, "chain.B.G1"));
        expect(board.playStrip().pictureSays().contains("muted"), board.playStrip().pictureSays());
        synth.setSoloLayer(-1);
        synth.getInterfaceModel().clearLayer(1);
        panel.frameNow();
        expect(map.find("chain.B.G1") == nullptr, "no chip in B");
        expect(board.playStrip().pictureSays().contains("B: empty"), board.playStrip().pictureSays());

        while (synth.undo())
            ;
        o.editor.reset();
    }
};

static TopStripChainTests topStripChainTests;

class TopStripFaderTests final : public juce::UnitTest
{
public:
    TopStripFaderTests() : juce::UnitTest("Top strip (0.10.0): the faders and the meter", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Four faders by name, the old names kept; Always' knobs on one line, the faders' names on another");
        auto o = openOnSupersaw();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();

        const char* const faders[] { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" };
        const char* const oldNames[] { "volumeA", "volumeB", "volumeFx", "volume" };
        for (int i = 0; i < 4; ++i)
        {
            auto* fader = dynamic_cast<Knob*>(map.find(faders[i]));
            expect(fader != nullptr, juce::String(faders[i]) + " a fader");
            expect(fader != nullptr && map.find(oldNames[i]) == fader, juce::String(oldNames[i]) + " finds it too");
            if (fader == nullptr)
                continue;
            const auto c = board.getLocalPoint(fader, fader->centre());
            expectWithinAbsoluteError(c.x, std::round(824.0f + 238.7f + 55.4f * static_cast<float>(i)), 0.51f, juce::String(faders[i]) + "'s track, the designer's pitch of 55.4");
            const auto nameBox = board.getLocalArea(fader, fader->nameArea());
            expectWithinAbsoluteError(nameBox.getY(), 147.0f, 0.51f, juce::String(faders[i]) + "'s name line, the designer's 147");
        }
        for (const auto* name : { "glide", "brightness", "space" })
            if (auto* k = dynamic_cast<Knob*>(map.find(name)))
                expectWithinAbsoluteError(board.getLocalPoint(k, k->centre()).y, 104.5f, 0.51f, juce::String(name) + " on the knobs' line, the designer's dial from 84");
            else
                expect(false, juce::String(name) + " a knob");

        auto* volume = dynamic_cast<Knob*>(map.find("fader.volume"));
        auto* layerA = dynamic_cast<Knob*>(map.find("fader.layerA"));
        if (volume == nullptr || layerA == nullptr)
            return;

        beginTest("A fader works as a knob: dragged, wheeled, double-clicked, typed, each one undo step");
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
                // about cx + 12.5: the meter's second column, where it takes the mouse
                const auto cx = board.getLocalPoint(layerA, layerA->centre());
                const auto onMeter = meterA->getLocalPoint(&board, cx.translated(12.5f, 0.0f));
                expect(meterA->hitTest(juce::roundToInt(onMeter.x), juce::roundToInt(onMeter.y)), "the meter takes the mouse there");
                expect(board.getComponentAt(cx.translated(12.5f, 0.0f).roundToInt()) == meterA, "the meter is what the mouse finds");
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
                const auto words = meterA->getHelpText();
                expect(words.startsWith("Layer A meter: ") && words.endsWith(juce::String(juce::CharPointer_UTF8(" \xc2\xb7 drag: Layer A fader"))), "its hover words: " + words);
                expect(lineOf(map, "fader.layerA").contains("; meter left "), "the fader's line unchanged: " + lineOf(map, "fader.layerA"));
            }
        }

        beginTest("The OUT meter on Volume's fader: its columns 7 and 11 after the track, a clip held 1.5 s, Clip in Volume's value line");
        auto* meter = map.find("meter.out");
        expect(meter != nullptr, "meter.out");
        if (meter == nullptr)
            return;
        const auto vc = board.getLocalPoint(volume, volume->centre());
        const auto meterAt = board.getLocalArea(meter, meter->getLocalBounds());
        expectWithinAbsoluteError(static_cast<float>(meterAt.getX()), vc.x + 7.0f, 1.0f, "the meter's first column 7 after Volume's track");
        expectEquals(meterAt.getY(), 68, "from the track's top, the designer's 68 (0.15.0)");
        expectEquals(meterAt.getHeight(), 76, "as high as the track, 76");
        sv3::LiveFrame f {};
        f.outputPeakLeft = f.outputPeakRight = 1.1f;
        f.outputClipped = 1;
        board.showLive(f, 30.0);
        panel.frameNow();
        expect(board.playStrip().meterClipLit(), "clipped: the clip cell red");
        expect(lineOf(map, "fader.volume").contains("Clip"), "Clip in Volume's line: " + lineOf(map, "fader.volume"));
        board.showLive(sv3::LiveFrame {}, 31.0);
        panel.frameNow();
        expect(board.playStrip().meterClipLit() && lineOf(map, "fader.volume").contains("Clip"), "a second on: held");
        board.showLive(sv3::LiveFrame {}, 31.6);
        panel.frameNow();
        expect(! board.playStrip().meterClipLit(), "1.6 s on: dark");
        expect(! lineOf(map, "fader.volume").contains("Clip"), "and its value again: " + lineOf(map, "fader.volume"));

        while (synth.undo())
            ;
        o.editor.reset();
    }
};

static TopStripFaderTests topStripFaderTests;

class TopStripPlacesTests final : public juce::UnitTest
{
public:
    TopStripPlacesTests() : juce::UnitTest("Top strip (0.10.0): the heights, the tab row, the Macros strip, the MCP's names", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The lid closed (WP30): the lanes under the strip, the buttons at their open-lid places, the Macros strip above the hint line; its height");
        auto o = openOnSupersaw();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        const auto areaOf = [&](const juce::String& name)
        {
            auto* c = map.find(name);
            return c == nullptr ? juce::Rectangle<int>() : board.getLocalArea(c, c->getLocalBounds());
        };

        logMessage("the lid closed: " + juce::String(panel.designHeight()) + " high");
        expectEquals(panel.designHeight(), 592, "the lid closed: 184 + the Pinned bar 98 + the lanes 10 and 192 + 13 + the hint line and the keys 95 (0.18.0)");
        auto lid = areaOf("lid");
        // 0.18.0 (WP42): the designer's column of 130 at the right, from the lanes' top 292: the lid's button 40 high, the
        // Pinned button 10 under it; the open lid's Pinned bar under the band (its plate at 194)
        expectEquals(lid.getY(), 292, "the lid's button at the lanes' top, 292");
        expectEquals(lid.getHeight(), 40, "40 high");
        expectEquals(lid.getRight(), 1264, "16 from the right");
        expect(map.find("macro.1") != nullptr && shownOn(map.find("macro.1"), &board), "the Macros strip shows with the lid closed");
        expect(shownOn(map.find("macros"), &board), "the Macros button with the lid closed too (WP30)");
        expectEquals(areaOf("macros").getY(), lid.getBottom() + 10, "the Pinned button 10 under the lid's button");
        expectEquals(areaOf("macros").getRight(), 1264, "on the right line too");
        if (auto* m1 = dynamic_cast<Knob*>(map.find("macro.1")))
        {
            const auto c = board.getLocalPoint(m1, m1->centre());
            expectWithinAbsoluteError(c.x, 50.0f + 36.0f, 0.51f, "macro 1's knob 36 into its place at 50, as the open bar's");
            expectWithinAbsoluteError(c.y, 194.0f + 12.0f + 32.0f, 0.51f, "the open bar's line: the plate at 194, the place 12 down, the knob 32");
        }

        beginTest("The lid open (WP40): the tab row at 194, Hide pinned and the lid's button at its right end, the Pinned bar under it");
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();
        logMessage("the lid open: " + juce::String(panel.designHeight()) + " high");
        expectEquals(panel.designHeight(), 950, "the lid open, nothing folded: the designer's 950 with the Pinned bar (0.15.0)");
        expectEquals(areaOf("tab.layerA").getY(), 194, "the tabs at 194, 10 under the band");
        lid = areaOf("lid");
        const auto macros = areaOf("macros");
        expectEquals(lid.getY(), 194, "the lid's button in the tab row");
        expectEquals(lid.getRight(), 1264, "16 from the right");
        expectEquals(macros.getRight(), lid.getX() - 8, "Macros 8 before it");
        expectEquals(macros.getY(), 194, "in the row");
        expect(areaOf("tab.other").getRight() <= macros.getX() - 10, "the other layer's box ends 10 before Macros");
        expect(shownOn(map.find("macro.1"), &board), "the Pinned bar shown (WP40: by default)");
        const int rowTop = board.rack().row(0).getY();
        logMessage("the sources row's component at " + juce::String(rowTop));

        beginTest("Hide pinned hides the bar, the lanes 98 up; again shows it (WP40)");
        expect(lineOf(map, "pinned").contains("Pinned bar shown"), lineOf(map, "pinned")); // WP31: macros its second name
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(! shownOn(map.find("macro.1"), &board), "macro.1 hidden");
        expectEquals(panel.designHeight(), 950 - 98, "98 lower");
        expectEquals(board.rack().row(0).getY(), rowTop - 98, "the lanes 98 up");
        expect(lineOf(map, "pinned").contains("Pinned bar hidden"), lineOf(map, "pinned"));
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(panel.designHeight() == 950 && shownOn(map.find("macro.1"), &board), "shown again");

        beginTest("Every new name read, clicked and pictured; the old ones still there");
        const auto screen = panel.describeForMcp();
        for (const auto* name : { "scope", "fader.layerA", "fader.layerB", "fader.effects", "fader.volume", "pinned", "lid", "meter.out",
                                  "macro.1", "macro.8", "macro.1.name", "glide", "brightness", "space", "chain.A.G1", "chain.A.amp" })
        {
            expect(screen.contains("  " + juce::String(name) + ": "), juce::String(name) + " in read_screen");
            juce::String error;
            const auto image = panel.pictureForMcp(name, 2.0f, error);
            expect(image.isValid(), juce::String(name) + " pictured: " + error);
        }
        expect(panel.clickForMcp("fader.volume", 0.5).startsWith("Clicked"), "a fader takes a value");
        expect(panel.clickForMcp("volume", 0.6).startsWith("Clicked"), "by its old name too");
        expect(panel.clickForMcp("scope").startsWith("Not clicked"), "the scope is read only");
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();

        while (synth.undo())
            ;
        o.editor.reset();
    }
};

static TopStripPlacesTests topStripPlacesTests;
