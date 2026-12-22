// The top strip of 0.10.0 (WP29 bundle 2, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md): the
// chain of chips per layer and the master's, the scope, the Always plate with Glide, Brightness and Space and the four
// faders, the OUT meter on Volume's fader, the Macros strip behind its button, the lid's button at the tab row's end.
// 0.25.0 (D604, TopLayout.h): the top card (the chain's rows at 80 and 132, the master in columns after a bracket, the
// scope 180 by 94 at 804, 80), the faders plate's four lettered faders with their meter windows, the six sliders under
// them, the bar's view switch (Controls, Play, Editor, Keys) in place of the lid's and the Pinned buttons.
// 0.32.0 (D647): the navigation row under the top bar (the layer buttons, Matrix, the Play and Editor pair, Controls,
// Keys, the sound's plate at its right end); the top card 48 lower (the rows at 128 and 180, the scope at 804, 128).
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
        // 0.25.0 (D604, PlayStrip::layOutChain): the rows A and B 42 high at 80 and 132, centred in the chain plate (64 to
        // 191); one master effect a column alone, centred on both rows (106); three a row and one master column fit at the
        // designer's full width (five a row filling his rows' column: its 752 less 4 x 4, by 5, less 16; 131)
        // 0.32.0 (D647): the top card 48 lower under the navigation row, the rows at 128 and 180, the lone master effect
        // at 154; every tile one width, shared evenly up to the largest, 140 (PlayStrip::tileLargest): three a row and a
        // master column take it
        beginTest("The typical sound: a chip per stage on rows A and B at 80 and 132, the master's at 106, the designer's full width, no glass (0.25.0)");
        const auto chainPlate = coolsynth::panel::topLayout::chainPlate();
        const int rowA = static_cast<int>(std::floor(chainPlate.getCentreY() - 42.0f - 5.0f)), rowB = rowA + 52; // 128 and 180
        const int fullChip = static_cast<int>(coolsynth::panel::PlayStrip::tileLargest);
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
            const int row = juce::String(name).startsWith("chain.A") ? rowA : juce::String(name).startsWith("chain.B") ? rowB : rowA + 26;
            expectEquals(at.getY(), row, juce::String(name) + " on its row");
            expectEquals(at.getHeight(), 42, juce::String(name) + ": 42 high");
            expectEquals(at.getWidth(), fullChip, juce::String(name) + ": the designer's full width");
            expect(at.getRight() <= juce::roundToInt(coolsynth::panel::PlayStrip::scopeBoxArea().getX()), juce::String(name) + " before the scope: " + at.toString());
        }
        expect(board.playStrip().pictureSays().contains("chips full width"), board.playStrip().pictureSays());
        expect(map.find("glass.A.G1") == nullptr, "no glass");
        expect(lineOf(map, "chain.A.G1").contains("VA"), "read_screen names the chip: " + lineOf(map, "chain.A.G1"));
        expect(lineOf(map, "chain.A.P1").contains("Ladder"), lineOf(map, "chain.A.P1"));
        expect(lineOf(map, "chain.master.F1").contains("Delay"), lineOf(map, "chain.master.F1"));
        expect(panel.describeForMcp().contains("  chain.A.G1: "), "read_screen lists chain.A.G1");
        expect(board.playStrip().pictureSays().contains("A: VA"), board.playStrip().pictureSays()); // by its name (0.11.0, WP34 bundle 3)
        logMessage("the typical chain: " + board.playStrip().pictureSays());

        beginTest("Nothing chosen: the scope on the newest voice after A's Amp (WP32); a chip clicked with the Editor hidden shows it on its layer, the scope and the card in hand follow");
        expect(map.find("scope") != nullptr, "the scope by name");
        expect(lineOf(map, "scope").contains(juce::String(juce::CharPointer_UTF8("Scope \xc2\xb7 A \xc2\xb7 Amp, Newest voice"))), "nothing chosen: " + lineOf(map, "scope"));
        expect(! view.lidOpen, "the Editor hidden");
        const auto said = panel.clickForMcp("chain.B.P1");
        expect(said.startsWith("Clicked"), said);
        panel.frameNow();
        expect(view.lidOpen, "the Editor shown");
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
        (void) panel.clickForMcp("view.play"); // 0.32.0 (D647): the pair's other one hides the Editor
        panel.frameNow();

        // 0.25.0 (D604): no third line; every chip narrows alike, the rows stay at 80 and 132, the master's six in three
        // columns of two after the bracket (F1 on row A's line, F2 under it on row B's), all before the scope at 804.
        // 0.32.0 (D647): the rows at 128 and 180; the fullest chain at the floor, 34 (PlayStrip::tileFloor), the links 10;
        // the smallest step's short name from the designer's list (designerShort), else its first three letters
        beginTest("The narrowed chain: every chip one width, the rows at 80 and 132 and 42 high, the master in columns of two, short names (0.25.0)");
        crowded(synth);
        panel.frameNow();
        expect(board.playStrip().pictureSays().contains("narrowed: chips "), board.playStrip().pictureSays());
        const auto& laid = board.playStrip().chainShown();
        expect(laid.crowded && laid.chipWidth < coolsynth::panel::PlayStrip::tileMiddle, "narrowed to the smallest step: " + juce::String(laid.chipWidth));
        expect(laid.chipWidth >= coolsynth::panel::PlayStrip::tileFloor, "never under 34: " + juce::String(laid.chipWidth));
        const int scopeLeft = juce::roundToInt(coolsynth::panel::PlayStrip::scopeBoxArea().getX());
        for (const auto& [name, row] : { std::pair<const char*, int> { "chain.A.G1", rowA }, { "chain.B.G1", rowB }, { "chain.master.F1", rowA }, { "chain.master.F2", rowB } })
            if (auto* chip = map.find(name))
            {
                const auto at = board.getLocalArea(chip, chip->getLocalBounds());
                expectEquals(at.getY(), row, juce::String(name) + " on its line");
                expectEquals(at.getHeight(), 42, juce::String(name) + ": 42 high");
                expectEquals(at.getWidth(), juce::roundToInt(laid.chipWidth), juce::String(name) + ": the chain's one width");
                expect(at.getRight() <= scopeLeft, juce::String(name) + " before the scope at " + juce::String(scopeLeft) + ": " + at.toString());
            }
            else
                expect(false, juce::String(name) + " shown");
        if (auto* f1 = map.find("chain.master.F1"); f1 != nullptr && map.find("chain.A.I6") != nullptr)
            expect(board.getLocalArea(f1, f1->getLocalBounds()).getX() > board.getLocalArea(map.find("chain.A.I6"), map.find("chain.A.I6")->getLocalBounds()).getRight(),
                   "the master after the rows");
        {
            const auto shortWave = coolsynth::panel::PlayStrip::designerShort("Wavetable"); // "Wave"
            const auto line = lineOf(map, "chain.A.G1");
            // with its number where it fits ("Wave 1"), else bare, else three letters
            expect(line.contains("lettered " + shortWave + ",") || line.contains("lettered " + shortWave + " 1,") || line.contains("lettered " + shortWave.substring(0, 3) + ","),
                   "Wavetable's short name: " + line);
        }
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
        // 0.32.0 (D647, Layer B on demand): no dashed box and no row for an empty B; the one layer's row alone
        expect(board.playStrip().chainShown().single && board.playStrip().chainShown().rows[1].isEmpty(), "one layer: one row, none for B");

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
        // 0.25.0 (D604): the faders plate (1002 to 1254, his card 20 to 1260): four columns of 48 from 1014, 60 apart; each fader's box 5 in (its
        // groove's middle 16 in), its value under the box at 74 + 91 + 3; no names under them (lettered caps). The six
        // sliders on the row under the plates, 22 high on its middle (197 to 225): their middle at 211
        beginTest("Four faders by name, the old names kept; the six sliders on one line, the faders' values on another");
        auto o = openOnSupersaw();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();

        const float shift = 0.0f; // 0.33.0: the top card back at 58 (0.32.0's navigation row moved it 48 down)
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
            expectWithinAbsoluteError(c.x, 1030.0f + 60.0f * static_cast<float>(i), 0.51f, juce::String(faders[i]) + "'s groove, the designer's columns 60 apart");
            // 0.32.0 (D647): the top card 48 lower (topLayout::navShift), under the navigation row
            expectWithinAbsoluteError(c.y, 119.5f + shift, 0.51f, juce::String(faders[i]) + "'s groove's middle, its box 74 to 165 (122 to 213 since 0.32.0)");
            const auto valueBox = board.getLocalArea(fader, fader->numberArea());
            expectWithinAbsoluteError(valueBox.getY(), 168.0f + shift, 0.51f, juce::String(faders[i]) + "'s value line, 3 under its box");
            expect(fader->nameArea().isEmpty(), juce::String(faders[i]) + ": no name drawn (its cap lettered " + fader->lettered + ")");
        }
        for (const auto* name : { "tab.balance", "tab.detune", "tab.spread", "glide", "brightness", "space" })
            if (auto* k = dynamic_cast<Knob*>(map.find(name)))
                expectWithinAbsoluteError(board.getLocalPoint(k, k->centre()).y, 211.0f + shift, 0.51f, juce::String(name) + " on the sliders' line, the row's middle");
            else
                expect(false, juce::String(name) + " a slider");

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
                const auto words = meterA->getHelpText();
                expect(words.startsWith("Layer A meter: ") && words.endsWith(juce::String(juce::CharPointer_UTF8(" \xc2\xb7 drag: Layer A fader"))), "its hover words: " + words);
                expect(lineOf(map, "fader.layerA").contains("; meter left "), "the fader's line unchanged: " + lineOf(map, "fader.layerA"));
            }
        }

        // 0.25.0 (D604): the designer's meter window (11 by 91) 5 after the fader's box (22 wide, the groove's middle 16
        // in), the bars 2 inside it: from the groove's middle + 18, from 76, 87 high
        beginTest("The OUT meter on Volume's fader: its bars in the window after the fader's box, a clip held 1.5 s, Clip in Volume's value line");
        auto* meter = map.find("meter.out");
        expect(meter != nullptr, "meter.out");
        if (meter == nullptr)
            return;
        const auto vc = board.getLocalPoint(volume, volume->centre());
        const auto meterAt = board.getLocalArea(meter, meter->getLocalBounds());
        expectWithinAbsoluteError(static_cast<float>(meterAt.getX()), vc.x + 18.0f, 1.0f, "the meter's first column 18 after Volume's groove");
        expectEquals(meterAt.getY(), 76, "2 inside the window's top at 74 (0.33.0: the card back at 58)");
        expectEquals(meterAt.getHeight(), 87, "the window's 91 less 2 each end");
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
        // 0.25.0 (D604): no lid; the bar's view switch (Controls, Play, Editor, Keys) in its right plate (992 to 1260),
        // 28 high from 247: the eye 5 + 5 in, 18, then 8; Controls 70, Play 47, Editor 56, Keys 51, 1 apart. 0.25.1: from
        // 246 (the bar 10 under the card), the eye 5 + 6 in, 18, then 10; Controls 69, Play 47, Editor 55, Keys 50 on the
        // designer's places (1031, 1101, 1149, 1205). "lid" is
        // view.editor's second name, "pinned" and "macros" view.controls'
        beginTest("Editor hidden (was the lid closed): the view switch in the bar, the pinned row under it; the height 685 (0.32.0, the Play view; 471 before)");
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

        // 0.32.0 (D647): the navigation row under the top bar, its buttons 28 high from 63 (topLayout::buttonTop), each
        // its own width from its words: Layer A and B, Matrix, the Play and Editor pair (joined, 1 apart), Controls and
        // Keys (8 apart), each group on its plate (5 of padding), the plates 12 apart; the sound's plate at the row's
        // right end. The eye went. Play and Editor are one pair, exactly one on: the Editor hidden is the Play view, 685
        // high with Controls and Keys (the strip 279 with the row inside it, the pinned row 86, the Play lanes 214, the
        // hint line and the keys); a button's line reads "its light lit (on)" or "its light dark (off)"
        namespace tl = coolsynth::panel::topLayout;
        logMessage("Editor hidden: " + juce::String(panel.designHeight()) + " high");
        expectEquals(panel.designHeight(), 685, "the Play view with Controls and Keys (0.32.0; 471 before, with the Editor and Play both hidden)");
        const auto editorView = areaOf("view.editor");
        const auto playView = areaOf("view.play");
        expectEquals(editorView.getY(), static_cast<int>(tl::buttonTop), "the row's buttons from 63");
        expectEquals(editorView.getHeight(), 28, "28 high");
        expectEquals(playView.getY(), editorView.getY(), "Play on Editor's line");
        expectEquals(editorView.getX(), playView.getRight() + 1, "Editor joined to Play, 1 after it");
        const int groupStep = static_cast<int>(2.0f * tl::barPad + tl::navGroupGap); // a plate's padding, the gap, the next plate's padding
        expectEquals(areaOf("view.controls").getX(), editorView.getRight() + groupStep, "Controls on its own plate after the pair's");
        expectEquals(areaOf("view.keys").getX(), areaOf("view.controls").getRight() + 8, "Keys 8 after Controls");
        expect(areaOf("view.keys").getRight() + static_cast<int>(tl::barPad) <= juce::roundToInt(tl::soundBlock().getX()),
               "Keys' plate ends before the sound's plate: " + areaOf("view.keys").toString());
        expect(map.find("view.eye") == nullptr, "the eye went (0.32.0)");
        expect(areaOf("lid") == editorView, "lid names view.editor");
        expect(areaOf("macros") == areaOf("view.controls") && areaOf("pinned") == areaOf("view.controls"), "macros and pinned name view.controls");
        // 0.33.0: in the title bar, the pair's chosen one filled light
        expect(lineOf(map, "view.editor").contains("not chosen") && lineOf(map, "view.editor").contains("exactly one is on"), lineOf(map, "view.editor"));
        expect(lineOf(map, "view.play").contains("chosen: filled light"), lineOf(map, "view.play"));
        expect(panel.clickForMcp("view.play").startsWith("Clicked"), "a click on the lit Play");
        panel.frameNow();
        expect(synth.getViewState().playOpen && ! synth.getViewState().lidOpen, "keeps it: one of the pair is always on");
        expect(map.find("macro.1") != nullptr && shownOn(map.find("macro.1"), &board), "the pinned row shows with Editor hidden");
        if (auto* m1 = dynamic_cast<Knob*>(map.find("macro.1")))
        {
            // the pinned row's section from 279 (the bar's foot), its places 148 by 64 at 16 from 26 (his card 10 down,
            // 6 of padding); the knob 36 in, on the place's middle
            const auto c = board.getLocalPoint(m1, m1->centre());
            expectWithinAbsoluteError(c.x, 26.0f + 36.0f, 0.51f, "macro 1's knob 36 into its place at 26");
            expectWithinAbsoluteError(c.y, 265.0f + 16.0f + 32.0f, 0.51f, "the place 16 down the row at 265 (0.33.0), the knob on its middle 32 down");
        }

        beginTest("Editor shown: 994; the layer tabs in the bar's left plate, clear of the middle plate; the pinned row shown");
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();
        logMessage("Editor shown: " + juce::String(panel.designHeight()) + " high");
        expectEquals(panel.designHeight(), 994, "Controls, Editor and Keys, nothing folded: 994 (0.25.1)");
        // 0.32.0 (D647): the layer buttons first in the navigation row; Copy to B went (into the layer button's menu)
        expectEquals(areaOf("tab.layerA").getY(), static_cast<int>(tl::buttonTop), "the layer buttons in the row, from 63");
        expectEquals(areaOf("tab.layerA").getX(), static_cast<int>(tl::navLeft + tl::barPad), "5 inside the first group at 201 (0.33.0: in the title bar)");
        expectEquals(areaOf("tab.layerB").getX(), areaOf("tab.layerA").getRight() + 1, "Layer B joined to Layer A");
        expect(areaOf("view.editor") == editorView, "the view buttons where they were");
        expect(lineOf(map, "view.editor").contains("chosen: filled light"), lineOf(map, "view.editor"));
        expect(lineOf(map, "view.play").contains("not chosen"), lineOf(map, "view.play"));
        expect(map.find("tab.copy") == nullptr, "Copy to B went from the row (0.32.0)");
        expect(areaOf("view.keys").getRight() < areaOf("sound.previous").getX(), "the view buttons end before the sound's plate's first button");
        expect(shownOn(map.find("macro.1"), &board), "the pinned row shown (by default)");
        const int rowTop = board.rack().row(0).getY();
        logMessage("the sources row's component at " + juce::String(rowTop));

        beginTest("Controls off hides the pinned row, the lanes 86 up; again shows it (0.25.0; was Hide pinned)");
        expect(lineOf(map, "view.controls").contains("its lamp lit (on)"), lineOf(map, "view.controls")); // 0.32.0: a button with its light
        expect(panel.clickForMcp("macros").startsWith("Clicked")); // its old name
        panel.frameNow();
        expect(! shownOn(map.find("macro.1"), &board), "macro.1 hidden");
        expectEquals(panel.designHeight(), 994 - 86, "86 lower");
        expectEquals(board.rack().row(0).getY(), rowTop - 86, "the lanes 86 up");
        expect(lineOf(map, "view.controls").contains("its lamp dark (off)"), lineOf(map, "view.controls"));
        expect(panel.clickForMcp("view.controls").startsWith("Clicked"));
        panel.frameNow();
        expect(panel.designHeight() == 994 && shownOn(map.find("macro.1"), &board), "shown again");

        beginTest("Every new name read, clicked and pictured; the old ones still there");
        const auto screen = panel.describeForMcp();
        for (const auto* name : { "scope", "fader.layerA", "fader.layerB", "fader.effects", "fader.volume", "view.controls", "view.play", "view.editor",
                                  "view.keys", "meter.out", "macro.1", "macro.8", "macro.1.name", "tab.balance", "tab.detune", "tab.spread", "glide",
                                  "brightness", "space", "chain.A.G1", "chain.A.amp" })
        {
            expect(screen.contains("  " + juce::String(name) + ": "), juce::String(name) + " in read_screen");
            juce::String error;
            const auto image = panel.pictureForMcp(name, 2.0f, error);
            expect(image.isValid(), juce::String(name) + " pictured: " + error);
        }
        for (const auto* name : { "lid", "pinned", "macros" })
        {
            juce::String error;
            expect(panel.pictureForMcp(name, 2.0f, error).isValid(), juce::String(name) + ", an old name, pictured: " + error);
        }
        expect(panel.clickForMcp("fader.volume", 0.5).startsWith("Clicked"), "a fader takes a value");
        expect(panel.clickForMcp("volume", 0.6).startsWith("Clicked"), "by its old name too");
        // 0.25.0 (D604): "→ Out" went; a click on the scope puts the main output on it
        expect(panel.clickForMcp("scope").startsWith("Clicked"), "the scope takes a click");
        panel.frameNow();
        expect(board.playStrip().chosenStage() == coolsynth::panel::PlayStrip::outputCard, "the main output on the scope: " + board.playStrip().chosenStage());
        expect(lineOf(map, "scope").contains(juce::String(juce::CharPointer_UTF8("Scope \xc2\xb7 Output"))), lineOf(map, "scope"));
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();

        while (synth.undo())
            ;
        o.editor.reset();
    }
};

static TopStripPlacesTests topStripPlacesTests;
