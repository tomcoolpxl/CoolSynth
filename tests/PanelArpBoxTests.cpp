// The Play view's Arp, Chord and Voices lanes (0.29.0, the designer's note of 20 December items 1, 8, 12 and 13; before,
// 0.25.0's lanes, D604, and the lid closed's box: 0.10.1, WP30, WP38, WP42). Two rows (0.32.0, D647): the Arp lane 1000
// wide alone on the first, the Voices lane 432 and the Chord lane 293 after it on the second, 10 apart; the knobs' middles
// 27 under the cards' tops. The Arp: its Arp switch, the three-stop Plays switch A, B and A+B (0.32.0; 0.31.0's Layers,
// D640), Hold, seven knobs, Euclid, the trigger loop's and the note loop's Length and Triggers with their upright
// captions, its side column's ›; pale while the arp is off, Offset and the loops pale unless Arp and Euclid are both on.
// The Chord: its switch, the round Learn (dimmed, ready, listening), Chord and Strum, its side column. The Voices: seven
// knobs of the layer picked in the navigation row (0.32.0: its A | B went; 0.31.0: the layer's Arp switch left it). The
// top bar's Arp cap and the lane's switch switching the one arp; WP11's words; the frame's heights.
// Then the Chord switch, Strum's value and the zone lines; the pattern screen and the chord's keys alone (they left the
// panel with 0.29.0, their code kept); the pictures "PanelSnapshot (0.29.0): the Play view's lanes" (panel-0290-play-*).
// Group "Interface".
// The processor and the editor live on the heap (MSVC Debug frames).

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/ArpPattern.h"
#include "plugin/panel/ArpScreen.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/ChordKeys.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/TopLayout.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Skin.h"

#if JUCE_MSVC
 #define ARP_TEST_APART __declspec(noinline)
#else
 #define ARP_TEST_APART
#endif

namespace
{
namespace arpbox
{
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;
    using Knob = coolsynth::controls::Knob;
    using CapButton = coolsynth::panel::CapButton;
    using ArpBox = coolsynth::panel::ArpBox;

    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

    int presetIndex(const juce::String& nameText)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                return i;
        return -1;
    }

    /** The Arp's eleven knobs by their MCP names, left to right, with their settings. */
    const std::array<std::pair<const char*, const char*>, ArpBox::arpKnobCount>& arpNames()
    {
        static const std::array<std::pair<const char*, const char*>, ArpBox::arpKnobCount> names {{
            { "arp.rate", ids::arpRateDivision }, { "arp.pattern", ids::arpPattern }, { "arp.octaves", ids::arpOctaveRange },
            { "arp.gate", ids::arpGate }, { "arp.swing", ids::arpSwing }, { "arp.chance", ids::arpChance },
            { "arp.rotation", ids::arpOffset }, { "arp.steps", ids::arpEuclideanSteps }, { "arp.pulses", ids::arpEuclideanPulses },
            { "arp.noteSteps", ids::arpNoteSteps }, { "arp.notePulses", ids::arpNotePulses },
        }};
        return names;
    }

    /** A setting set by its plain value (a choice's index, a whole number, a switch's 0 or 1), one gesture. */
    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(plain));
            p->endChangeGesture();
        }
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1.0f;
    }

    bool onOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr && p->getValue() >= 0.5f;
    }

    /** A name's words as read_screen gives them. */
    juce::String wordsOf(coolsynth::panel::Board& board, const juce::String& name)
    {
        for (const auto& e : board.map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String("(no words)");
        return "(not in the map)";
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** Supersaw with Controls, Play and the keys shown, the Editor hidden. */
    std::unique_ptr<Opened> open()
    {
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, presetIndex("Supersaw")));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            auto& view = o->synth->getViewState();
            view.keysFolded = false;
            view.macrosOpen = true;
            view.playOpen = true;
            view.lidOpen = false;
            o->panel->board().viewChanged();
            o->panel->frameNow();
        }
        return o;
    }
}
}

class PanelArpBoxTests final : public juce::UnitTest
{
public:
    PanelArpBoxTests() : juce::UnitTest("Panel: the Play view's Arp, Chord and Voices lanes", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        auto o = arpbox::open();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        if (o->synth->getInterfaceModel().layerEmpty(1)) // 0.34.0: the Layer lane (the Voices' heir) only with two layers
        {
            auto& board = o->panel->board();
            board.addLayerB();
            board.showTab(0);
            board.showPair(false);
            o->panel->frameNow();
        }
        bound(*o->panel, *o->synth);
        switches(*o->panel, *o->synth);
        learn(*o->panel, *o->synth);
        voices(*o->panel, *o->synth);
        layers(*o->panel, *o->synth);
        midiLearn(*o->panel);
        frame(*o->panel, *o->synth);
        while (o->synth->undo())
            ;
    }

private:
    using Knob = arpbox::Knob;
    using CapButton = arpbox::CapButton;
    using ArpBox = arpbox::ArpBox;

    static void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain) { arpbox::setPlain(synth, id, plain); }

    ARP_TEST_APART void bound(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        namespace pv = arpbox::pv;
        beginTest("The knobs bound to the sound's one arp and chord, whichever layer is in view");
        auto& map = panel.board().map();
        auto& model = synth.getInterfaceModel();
        for (int layer = 0; layer < 2; ++layer)
        {
            model.setLoadLayer(layer);
            panel.frameNow();
            for (const auto& [nameText, id] : arpbox::arpNames())
            {
                auto* k = dynamic_cast<Knob*>(map.find(nameText));
                expect(k != nullptr && k->parameter() != nullptr, juce::String(nameText) + " is a knob with a setting");
                if (k != nullptr && k->parameter() != nullptr)
                    expectEquals(k->parameter()->getParameterID(), juce::String(id), "layer " + juce::String(layer) + ": " + nameText);
            }
            for (const auto& [nameText, field] : { std::pair<const char*, const char*> { "chord.type", "type" }, std::pair<const char*, const char*> { "chord.strum", "strum" } })
            {
                auto* k = dynamic_cast<Knob*>(map.find(nameText));
                expect(k != nullptr && k->parameter() != nullptr, juce::String(nameText) + " is a knob with a setting");
                if (k != nullptr && k->parameter() != nullptr)
                    expectEquals(k->parameter()->getParameterID(), pv::soundChordParameterId(field), juce::String(nameText));
            }
        }
        model.setLoadLayer(0);
        panel.frameNow();
        // Offset "−3", "0", "+2", its band from the middle
        for (const auto& [plain, words] : { std::pair<float, juce::String> { -3.0f, juce::String(juce::CharPointer_UTF8("\xe2\x88\x92" "3")) },
                                            std::pair<float, juce::String> { 0.0f, juce::String("0") }, std::pair<float, juce::String> { 2.0f, juce::String("+2") } })
        {
            setPlain(synth, ids::arpOffset, plain);
            panel.frameNow();
            if (auto* k = dynamic_cast<Knob*>(map.find("arp.rotation")))
                expectEquals(k->valueText(), words, "Offset " + juce::String(plain, 0));
        }
        if (auto* k = dynamic_cast<Knob*>(map.find("arp.rotation")))
            expect(std::abs(k->bandFrom - 0.5f) < 1.0e-4f, "Offset's band from its middle");
        // read_screen's lanes
        const auto said = panel.board().arpBox().says();
        expect(said.startsWith("Arp (the sound's arp), ") && said.contains("Layers A+B") && said.contains("Hold ") && said.contains("Euclid ") && said.contains("Trigger loop Length ")
                   && said.contains("Note loop Triggers ") && said.contains("; Chord: Chord switch ") && said.contains("Learn "),
               said);
    }

    ARP_TEST_APART void switches(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        beginTest("The top bar's Arp cap and the lane's Arp switch the one arp, one undo step each; Hold and Euclid one each");
        auto& map = panel.board().map();
        auto* cap = dynamic_cast<CapButton*>(map.find("play.arp"));
        auto* on = dynamic_cast<CapButton*>(map.find("arp.on"));
        expect(cap != nullptr && on != nullptr, "play.arp and arp.on are caps");
        if (cap == nullptr || on == nullptr)
            return;
        setPlain(synth, ids::arpEnabled, 0.0f);
        panel.frameNow();
        expect(! on->isLit() && ! cap->isLit() && ! coolsynth::panel::arpIsOn(synth), "off: both unlit");
        for (const char* what : { "play.arp", "arp.on" })
        {
            expect(panel.clickForMcp(what).startsWith("Clicked"), what);
            panel.frameNow();
            expect(arpbox::onOf(synth, ids::arpEnabled), juce::String(what) + " switched the arp on");
            expect(on->isLit() && cap->isLit(), juce::String(what) + ": both lit");
            expect(panel.board().arpBox().arpOnShown(), "the box sees it");
            expect(synth.undo(), "one undo");
            panel.frameNow();
            expect(! arpbox::onOf(synth, ids::arpEnabled) && ! on->isLit(), juce::String(what) + ": undone");
        }
        // toggleArp, the helper both use
        coolsynth::panel::toggleArp(synth);
        expect(coolsynth::panel::arpIsOn(synth), "toggleArp: on");
        expect(synth.undo());
        expect(! coolsynth::panel::arpIsOn(synth), "and undone");

        // Hold and Euclid: their words, a click one undo step each
        setPlain(synth, ids::arpEnabled, 1.0f);
        panel.frameNow();
        for (const auto& [what, id, name] : { std::tuple<const char*, const char*, const char*> { "arp.latch", ids::arpLatch, "Hold" },
                                              std::tuple<const char*, const char*, const char*> { "arp.rhythm", ids::arpRhythm, "Euclid" } })
        {
            auto* b = map.find(what);
            expect(b != nullptr, what);
            if (b == nullptr)
                continue;
            const bool was = arpbox::onOf(synth, id);
            expect(panel.clickForMcp(what).startsWith("Clicked"));
            expect(arpbox::onOf(synth, id) != was, juce::String(name) + " switched");
            panel.frameNow();
            expect(arpbox::wordsOf(panel.board(), what).startsWith("switch, " + juce::String(name) + (was ? " off" : " on")), arpbox::wordsOf(panel.board(), what));
            expect(synth.undo());
            expect(arpbox::onOf(synth, id) == was, juce::String(name) + ": back");
        }
        setPlain(synth, ids::arpEnabled, 0.0f);
        panel.frameNow();
    }

    ARP_TEST_APART void learn(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = arpbox::pv;
        beginTest("Learn (item 8): dimmed on a built-in chord or Chord off, ready on Custom 1 to 3, listening while chord.learn is on");
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto& map = board.map();
        auto* learnCap = dynamic_cast<CapButton*>(map.find("chord.learn"));
        auto* chord = dynamic_cast<Knob*>(map.find("chord.type"));
        expect(learnCap != nullptr && chord != nullptr);
        if (learnCap == nullptr || chord == nullptr)
            return;
        const auto typeId = pv::soundChordParameterId("type"), learnId = pv::soundChordParameterId("learn"), onId = pv::soundChordParameterId("on");
        const float typeWas = arpbox::plainOf(synth, typeId), onWas = arpbox::plainOf(synth, onId);
        const auto readLine = [&panel]
        {
            for (auto line : juce::StringArray::fromLines(panel.describeForMcp(true)))
                if ((line = line.trimStart()).startsWith("chord.learn: "))
                    return line;
            return juce::String();
        };

        // Chord off (0.31.0: its own switch), even on Custom 1: dimmed, a click does nothing
        setPlain(synth, onId, 0.0f);
        setPlain(synth, typeId, 12.0f);
        setPlain(synth, learnId, 0.0f);
        panel.frameNow();
        expect(box.learnState() == ArpBox::Learn::dimmed, "Chord off: dimmed");
        expect(readLine().contains("Learn: dimmed"), readLine());
        expect(panel.clickForMcp("chord.learn").startsWith("Clicked"));
        panel.frameNow();
        expect(! arpbox::onOf(synth, learnId) && box.learnState() == ArpBox::Learn::dimmed, "a click on dimmed Learn does nothing");
        // a built-in chord: dimmed
        setPlain(synth, onId, 1.0f);
        setPlain(synth, typeId, 2.0f); // Major (0.31.0: the choices without Off)
        panel.frameNow();
        expect(box.learnState() == ArpBox::Learn::dimmed, "Major: dimmed");
        // Custom 1: ready, its name the Chord knob's value
        setPlain(synth, typeId, 12.0f);
        panel.frameNow();
        expectEquals(chord->valueText(), juce::String("Custom 1"), "a custom chord shows as the Chord knob's value");
        expect(box.learnState() == ArpBox::Learn::ready, "Custom 1: ready");
        expect(readLine().contains("Learn: ready"), readLine());
        expect(! box.lampLit(), "ready: the lamp dark");
        // a click: listening, one undo step
        expect(panel.clickForMcp("chord.learn").startsWith("Clicked"));
        panel.frameNow();
        expect(arpbox::onOf(synth, learnId) && box.learnState() == ArpBox::Learn::listening, "listening");
        expect(readLine().contains("Learn: listening"), readLine());
        box.holdLamp(true);
        expect(box.lampLit(), "held lit: the blue dot");
        box.holdLamp(false);
        expect(! box.lampLit(), "held dark: the blink's other half");
        box.holdLamp(std::nullopt);
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expect(! arpbox::onOf(synth, learnId) && box.learnState() == ArpBox::Learn::ready, "undone: ready");
        // listening, then a click cancels
        (void) panel.clickForMcp("chord.learn");
        panel.frameNow();
        (void) panel.clickForMcp("chord.learn");
        panel.frameNow();
        expect(! arpbox::onOf(synth, learnId), "a click while listening cancels");
        // Custom 3 ready too; listening on Custom 2 and the Chord switched off: dimmed
        setPlain(synth, typeId, 14.0f);
        panel.frameNow();
        expect(box.learnState() == ArpBox::Learn::ready, "Custom 3: ready");
        expectEquals(ArpBox::learnWords(ArpBox::Learn::listening), juce::String("listening"));
        setPlain(synth, typeId, typeWas);
        setPlain(synth, onId, onWas);
        panel.frameNow();
    }

    ARP_TEST_APART void voices(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        namespace pv = arpbox::pv;
        // 0.34.0 (D665): the Voices lane went to the Layer lane under the Play lanes (lane.layer); its Voices card's knobs
        // follow the layer picked as the lane's did, its old names closed.voices.* leading to them
        beginTest("The Voices lane's heir: the Layer lane's Voices card, of the layer picked in the navigation row (0.34.0)");
        auto& board = panel.board();
        auto& map = board.map();
        synth.getInterfaceModel().setLoadLayer(0);
        panel.frameNow();
        expect(map.find("lane.voices") == nullptr, "no Voices lane of its own");
        expect(arpbox::wordsOf(board, "lane.layer").startsWith("lane, Layer A"), arpbox::wordsOf(board, "lane.layer"));
        expect(map.find("closed.voices.layerA") == nullptr && map.find("closed.voices.layerB") == nullptr, "no A | B of its own (0.32.0)");
        if (auto* mode = dynamic_cast<Knob*>(map.find("closed.voices.mode")); mode != nullptr && mode->parameter() != nullptr)
            expectEquals(mode->parameter()->getParameterID(), pv::playParameterId(pv::Part::a, "mode"), "Mode of layer A");
        else
            expect(false, "closed.voices.mode leads to the Voices card's Mode");

        // B picked: the lane's knobs follow it
        synth.getInterfaceModel().setLoadLayer(1);
        panel.frameNow();
        if (auto* mode = dynamic_cast<Knob*>(map.find("closed.voices.mode")); mode != nullptr && mode->parameter() != nullptr)
            expectEquals(mode->parameter()->getParameterID(), pv::playParameterId(pv::Part::b, "mode"), "Mode of layer B");
        expect(arpbox::wordsOf(board, "lane.layer").startsWith("lane, Layer B"), arpbox::wordsOf(board, "lane.layer"));
        synth.getInterfaceModel().setLoadLayer(0);
        panel.frameNow();
        expect(arpbox::wordsOf(board, "lane.layer").startsWith("lane, Layer A"), arpbox::wordsOf(board, "lane.layer"));
        (void) ids::arpLayers;
    }

    ARP_TEST_APART void layers(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        beginTest("The arp's Layers (0.31.0, D640): A, B and A+B beside the Arp switch, one lit, a click one undo step; pale with the arp off");
        auto& board = panel.board();
        auto& map = board.map();
        const char* const names[] { "arp.layers.a", "arp.layers.b", "arp.layers.ab" };
        const char* const words[] { "A", "B", "A+B" };
        std::array<CapButton*, 3> buttons {};
        for (int i = 0; i < 3; ++i)
        {
            buttons[static_cast<std::size_t>(i)] = dynamic_cast<CapButton*>(map.find(names[i]));
            expect(buttons[static_cast<std::size_t>(i)] != nullptr, juce::String(names[i]) + " a button");
        }
        if (std::find(buttons.begin(), buttons.end(), nullptr) != buttons.end())
            return;
        const float was = arpbox::plainOf(synth, ids::arpLayers);
        setPlain(synth, ids::arpEnabled, 1.0f);
        setPlain(synth, ids::arpLayers, 2.0f);
        panel.frameNow();
        expect(! buttons[0]->isLit() && ! buttons[1]->isLit() && buttons[2]->isLit(), "A+B lit, the default");
        expect(arpbox::wordsOf(board, "arp.layers.ab").startsWith("button, Arp layers A+B: lit, the arp plays layers A and B"), arpbox::wordsOf(board, "arp.layers.ab"));
        for (int i = 0; i < 3; ++i)
        {
            const int from = i == 2 ? 0 : 2;
            setPlain(synth, ids::arpLayers, static_cast<float>(from));
            panel.frameNow();
            expect(panel.clickForMcp(names[i]).startsWith("Clicked"), names[i]);
            panel.frameNow();
            expectEquals(juce::roundToInt(arpbox::plainOf(synth, ids::arpLayers)), i, juce::String("a click on ") + words[i]);
            for (int k = 0; k < 3; ++k)
                expect(buttons[static_cast<std::size_t>(k)]->isLit() == (k == i), juce::String(words[i]) + ": " + words[k] + (k == i ? " lit" : " unlit"));
            expect(synth.undo(), "one undo step");
            panel.frameNow();
            expectEquals(juce::roundToInt(arpbox::plainOf(synth, ids::arpLayers)), from, "undone");
        }
        // a click on the one lit changes nothing
        setPlain(synth, ids::arpLayers, 0.0f);
        panel.frameNow();
        (void) panel.clickForMcp("arp.layers.a");
        expectEquals(juce::roundToInt(arpbox::plainOf(synth, ids::arpLayers)), 0, "A again: still A");
        // the arp off: pale, still a choice
        setPlain(synth, ids::arpEnabled, 0.0f);
        panel.frameNow();
        expect(arpbox::wordsOf(board, "lane.arp").endsWith("pale: the arp is off"), arpbox::wordsOf(board, "lane.arp"));
        expect(panel.clickForMcp("arp.layers.b").startsWith("Clicked") && juce::roundToInt(arpbox::plainOf(synth, ids::arpLayers)) == 1, "chosen with the arp off too");
        expect(synth.undo());
        setPlain(synth, ids::arpLayers, was);
        panel.frameNow();
    }

    ARP_TEST_APART void midiLearn(PanelEditor& panel)
    {
        beginTest("The knobs take the one knob menu (D429, WP11), its head the knob's place and whole name");
        auto& board = panel.board();
        auto& menu = board.menu();
        const auto& dot = arpbox::dot;
        const std::array<std::pair<const char*, juce::String>, 5> learned {{ { "arp.rate", "Arp" + dot + "Div" },
                                                                             { "arp.steps", "Arp" + dot + "Trigger loop Length" },
                                                                             { "arp.notePulses", "Arp" + dot + "Note loop Triggers" },
                                                                             { "chord.type", "Chord" },
                                                                             { "chord.strum", "Chord" + dot + "Strum" } }};
        for (const auto& [what, head] : learned)
        {
            auto* k = dynamic_cast<Knob*>(board.map().find(what));
            expect(k != nullptr && k->onMenu != nullptr, juce::String(what) + " has a right-click menu");
            if (k == nullptr || k->onMenu == nullptr)
                continue;
            k->onMenu();
            expect(menu.showing(), "a right click opens it");
            juce::StringArray texts;
            for (const auto& r : menu.rows())
                texts.add(r.text);
            expect(texts.contains("MIDI learn"), texts.joinIntoString(" | "));
            expectEquals(menu.heads().joinIntoString(" | "), head, "the knob's place (D448)");
            expect(menu.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! menu.showing(), "Escape closes it");
        }
    }

    ARP_TEST_APART void frame(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The regions with Play shown and the Editor hidden: the Layer lane (two layers) its own region after the Chord (0.34.0)");
        auto& board = panel.board();
        auto& view = synth.getViewState();
        view.keysFolded = false;
        view.macrosOpen = true;
        view.playOpen = true;
        view.lidOpen = false;
        board.viewChanged();
        panel.frameNow();
        juce::StringArray regionNames;
        for (const auto& r : board.regions())
            regionNames.add(r.name);
        expectEquals(regionNames.joinIntoString(", "), juce::String("Top bar, Picture, Global, Pinned, Arp, Chord, Layer, Keys"));
    }
};

static PanelArpBoxTests panelArpBoxTests;

/* The Chord switch (0.13.2, D566) in its 0.29.0 place, Strum's value, the short values and the zone lines. */
class PanelChordLaneTests final : public juce::UnitTest
{
public:
    PanelChordLaneTests() : juce::UnitTest("Panel: the Chord switch, Strum's value, the short values and the zone lines", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The Chord switch (0.31.0, the designer's point 7): its own setting, on and off alone; the Chord knob keeps its choice");
        auto o = arpbox::open();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        chordSwitch(*o->panel, *o->synth); // first: nothing seen on the sound's chord yet in this editor
    }

private:
    ARP_TEST_APART void chordSwitch(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = arpbox::pv;
        auto& board = panel.board();
        auto* on = dynamic_cast<coolsynth::panel::CapButton*>(board.map().find("chord.on"));
        expect(on != nullptr, "chord.on is a switch in the map");
        if (on == nullptr)
            return;
        const auto type = pv::soundChordParameterId("type"), onId = pv::soundChordParameterId("on");
        const auto typeNow = [&] { return juce::roundToInt(arpbox::plainOf(synth, type)); };
        const auto onNow = [&] { return arpbox::onOf(synth, onId); };
        const auto click = [&]
        {
            expect(panel.clickForMcp("chord.on").startsWith("Clicked"), "chord.on clicked");
            panel.frameNow();
        };
        expect(on->getWantsKeyboardFocus(), "the keys reach it");

        setPlain(synth, onId, 0.0f);
        setPlain(synth, type, 7.0f); // Minor 7 (0.31.0: the choices without Off)
        panel.frameNow();
        expect(! on->isLit(), "Chord off: the switch off");
        expect(arpbox::wordsOf(board, "lane.chord").endsWith("its tag grey: Chord is off"), arpbox::wordsOf(board, "lane.chord"));
        if (auto* chordKnob = dynamic_cast<arpbox::Knob*>(board.map().find("chord.type")))
        {
            expectEquals(chordKnob->valueText(), juce::String("Minor 7"), "the knob keeps its choice with the switch off");
            expect(chordKnob->idle(), "and rests, pale");
        }
        click();
        expect(onNow() && on->isLit(), "a click: on");
        expectEquals(typeNow(), 7, "the choice untouched: Minor 7");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expect(! onNow() && ! on->isLit(), "undone: off again");
        click();
        setPlain(synth, type, 13.0f); // Custom 2, on the knob
        panel.frameNow();
        expect(onNow() && on->isLit(), "the knob moves nothing of the switch");
        click();
        expect(! onNow() && typeNow() == 13, "off, Custom 2 kept");
        expect(pv::chordTypeNames().size() == 15 && ! pv::chordTypeNames().contains("Off"), "15 choices, no Off: " + pv::chordTypeNames().joinIntoString(", "));
    }

    static void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain) { arpbox::setPlain(synth, id, plain); }
};

static PanelChordLaneTests panelChordLaneTests;
