// The Arp and Chord lanes (0.10.1, WP30; before, WP10 chunk 7's box: D390, D392, D395, D404, D415, D429): their knobs bound to
// the sound's arp and, with a layer's Own arp on, to that layer's; the top bar's Arp cap and the lane's switch switching the
// same arp, one undo step each; "On" and "Off"; Latch, New Patterns; Learn's states; the pale knobs; the knobs' MIDI learn;
// WP11's words; the lid closed's frame: its heights, the buttons' places, the Macros strip's own memory, the regions.
// Group "Interface".
// The processor and the editor live on the heap (MSVC Debug frames).

#include <array>
#include <cmath>
#include <memory>
#include <utility>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define ARP_TEST_APART __declspec(noinline)
#else
 #define ARP_TEST_APART
#endif

class PanelArpBoxTests final : public juce::UnitTest
{
public:
    PanelArpBoxTests() : juce::UnitTest("Panel: the Arp and Chord box", "Interface") {}

    using Knob = coolsynth::controls::Knob;
    using CapButton = coolsynth::panel::CapButton;
    using ArpBox = coolsynth::panel::ArpBox;
    using PlayStrip = coolsynth::panel::PlayStrip;

    static int presetIndex(const juce::String& nameText)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                return i;
        return -1;
    }

    /** The box's knobs by their MCP names, with layer A's IDs of their settings. */
    static const std::array<std::pair<const char*, const char*>, 14>& arpNames()
    {
        namespace ids = coolsynth::parameters::ids;
        static const std::array<std::pair<const char*, const char*>, 14> names {{
            { "arp.rate", ids::arpRateDivision }, { "arp.pattern", ids::arpPattern }, { "arp.octaves", ids::arpOctaveRange },
            { "arp.gate", ids::arpGate }, { "arp.swing", ids::arpSwing }, { "arp.chance", ids::arpChance },
            { "arp.ratchet", ids::arpRatchetCount }, { "arp.ratchetChance", ids::arpRatchetChance },
            { "arp.accentEvery", ids::arpAccentEvery }, { "arp.accent", ids::arpAccentAmount }, { "arp.rhythm", ids::arpRhythm },
            { "arp.pulses", ids::arpEuclideanPulses }, { "arp.steps", ids::arpEuclideanSteps }, { "arp.rotation", ids::arpEuclideanRotation },
        }};
        return names;
    }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The box with the lid closed: beside the list, 8 after it, ending on the panel's right line; gone with the lid open");
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& view = synth->getViewState();
        view.keysFolded = false;
        panel->board().viewChanged();
        panel->frameNow();
        placed(*panel);
        bound(*panel, *synth);
        switches(*panel, *synth);
        learn(*panel, *synth);
        pale(*panel, *synth);
        midiLearn(*panel);
        frame(*panel, *synth);
    }

    void set(SynthAudioProcessor& synth, const juce::String& id, float normalised)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        expect(p != nullptr, "the setting " + id);
        if (p == nullptr)
            return;
        p->beginChangeGesture();
        p->setValueNotifyingHost(normalised);
        p->endChangeGesture();
    }

    float valueOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->getValue() : -1.0f;
    }

    ARP_TEST_APART void placed(PanelEditor& panel)
    {
        // WP30 "The measures": the Arp lane 652 wide, the lanes at 172, 192 high; the Chord lane under the Macros button
        // and the lid's, from the Macros button's left to the right line 1264, from 206; the cards 24 in, 4 from the
        // other edges. The drawing's Macros button stands at 1087; JUCE's text puts the open lid's at m = 1095, and
        // the lanes follow it (the Chord lane 169 wide, the Arp lane from 435, the Sounds lane 411).
        auto& board = panel.board();
        auto& box = board.arpBox();
        const float m = PlayStrip::macrosButtonArea().getX();
        const float arpX = m - 8.0f - 652.0f;
        const float chordW = 1264.0f - m;
        expect(box.isVisible(), "shown with the lid closed");
        expectEquals(box.getBounds().toString(), juce::Rectangle<float>(arpX, 172.0f, 1264.0f - arpX, 192.0f).toNearestInt().toString(), "from the Arp lane's left to the right line, the lanes' top to their foot");
        expectEquals(box.arpLane().toString(), juce::Rectangle<float>(0.0f, 0.0f, 652.0f, 192.0f).toString(), "the Arp lane");
        expectEquals(box.chordLane().toString(), juce::Rectangle<float>(660.0f, 34.0f, chordW, 158.0f).toString(), "the Chord lane, 8 after the Arp's, from 206");
        expectEquals(box.arpCard().toString(), juce::Rectangle<float>(24.0f, 4.0f, 624.0f, 184.0f).toString(), "the Arp card 624 by 184");
        expectEquals(box.chordCard().toString(), juce::Rectangle<float>(684.0f, 38.0f, chordW - 28.0f, 150.0f).toString(), "the Chord card 150 high, 24 in");
        expectEquals(box.screenArea().toString(), juce::Rectangle<float>(33.0f, 39.0f, 244.0f, 141.0f).toString(), "the pattern screen 244 by 141 at the card's (9, 35)");
        expectEquals(box.keysArea().toString(), juce::Rectangle<float>(693.0f, 70.0f, chordW - 46.0f, 38.0f).toString(), "the Chord's keys 38 high at the card's (9, 32), 9 from its right");
        // only the lanes take the mouse: not the gap between them, nor the buttons' place over the Chord lane
        expect(box.hitTest(300, 60) && box.hitTest(700, 100) && ! box.hitTest(655, 60) && ! box.hitTest(700, 10), "the lanes, not the gap or the buttons' place");
        for (const char* lane : { "lane.sounds", "lane.arp", "lane.chord" })
            expect(board.map().find(lane) != nullptr, juce::String(lane) + " in the map");
        expect(board.map().find("arp.more") == nullptr, "arp.more gone: nothing folds (WP30)");
        // the fourteen in two rows of seven, 52 apart, their lines at the card's 58 and 130
        const std::array<const char*, 14> order { "arp.rate", "arp.pattern", "arp.octaves", "arp.gate", "arp.swing", "arp.ratchet", "arp.ratchetChance",
                                                  "arp.chance", "arp.accentEvery", "arp.accent", "arp.rhythm", "arp.pulses", "arp.steps", "arp.rotation" };
        for (std::size_t i = 0; i < order.size(); ++i)
            if (auto* k = dynamic_cast<Knob*>(board.map().find(order[i])))
            {
                const auto centre = board.getLocalPoint(k, k->centre());
                const juce::Point<float> want { arpX + 24.0f + 281.0f + 52.0f * static_cast<float>(i % 7), 172.0f + 4.0f + (i < 7 ? 58.0f : 130.0f) };
                expect(centre.getDistanceFrom(want) < 0.01f, juce::String(order[i]) + " at " + centre.toString() + ", wanted " + want.toString());
                expect(k->isVisible(), juce::String(order[i]) + " shown");
            }
        // Chord and Strum 26 each side of the card's middle (whole pixels), their line at the card's 96
        const float mid = m + 24.0f + std::floor((chordW - 28.0f) / 2.0f);
        for (const auto& [what, x] : { std::pair<const char*, float> { "chord.type", mid - 26.0f }, std::pair<const char*, float> { "chord.strum", mid + 26.0f } })
            if (auto* k = dynamic_cast<Knob*>(board.map().find(what)))
            {
                const auto centre = board.getLocalPoint(k, k->centre());
                expect(centre.getDistanceFrom({ x, 210.0f + 96.0f }) < 0.01f, juce::String(what) + " at " + centre.toString() + ", wanted " + juce::String(x));
            }
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(! box.isVisible(), "the lid open: the box goes with the list");
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(box.isVisible(), "and comes back with it");
    }

    ARP_TEST_APART void bound(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("The knobs bound to the sound's arp and chord; with the Own arp of the layer tab last in view on, to that layer's");
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        const auto boundTo = [&](int arp, const juce::String& state)
        {
            panel.frameNow();
            expectEquals(box.arpShown(), arp, state);
            for (const auto& [nameText, id] : arpNames())
            {
                auto* k = dynamic_cast<Knob*>(map.find(nameText));
                expect(k != nullptr && k->parameter() != nullptr, juce::String(nameText) + " is a knob with a setting");
                if (k != nullptr && k->parameter() != nullptr)
                    expectEquals(k->parameter()->getParameterID(), juce::String(ids::arpOfLayer(arp, id)), state + ": " + nameText);
            }
            const auto chordId = [arp](const char* field)
            {
                namespace pv = coolsynth::parameters::v3;
                return arp == ids::soundArp ? pv::soundChordParameterId(field) : pv::chordParameterId(arp == 1 ? pv::Part::b : pv::Part::a, field);
            };
            const std::array<std::pair<const char*, const char*>, 2> chordKnobs {{ { "chord.type", "type" }, { "chord.strum", "strum" } }};
            for (const auto& [nameText, field] : chordKnobs)
            {
                auto* k = dynamic_cast<Knob*>(map.find(nameText));
                expect(k != nullptr && k->parameter() != nullptr, juce::String(nameText) + " is a knob with a setting");
                if (k != nullptr && k->parameter() != nullptr)
                    expectEquals(k->parameter()->getParameterID(), chordId(field), state + ": " + nameText);
            }
        };
        model.setLoadLayer(0);
        set(synth, ids::ownArpA, 0.0f);
        set(synth, ids::ownArpB, 0.0f);
        boundTo(ids::soundArp, "the sound's arp");
        // the card's ground in its head, between New patterns and whose arp it is
        const auto plateWords = [&box] { auto* spot = box.getComponentAt(juce::Point<int>(400, 14)); return spot != nullptr ? spot->getHelpText() : juce::String(); };
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        expectEquals(plateWords(), "Arp" + dot + "sets both layers", "the plate's line (WP11)");
        expect(box.says().startsWith("Arp (the sound's arp, sets both layers): "), box.says());

        set(synth, ids::ownArpA, 1.0f);
        boundTo(0, "layer A's Own arp on, layer A's tab last in view");
        expectEquals(plateWords(), "Arp" + dot + "layer A", "the plate's line on layer A's own arp");
        expect(map.find("chord.learn") != nullptr && map.find("chord.learn")->getHelpText().startsWith("Chord" + dot + "layer A" + dot + "Learn: "),
               "the Chord plate headed \"Chord · layer A\" (D429)");
        if (auto* rate = dynamic_cast<Knob*>(map.find("arp.rate")))
            expect(rate->hint().startsWith("Arp" + dot + "layer A" + dot + "Rate: "), rate->hint());
        if (auto* chord = dynamic_cast<Knob*>(map.find("chord.type")))
            expect(chord->hint().startsWith("Chord" + dot + "layer A: "), chord->hint());

        model.setLoadLayer(1);
        boundTo(ids::soundArp, "layer B's tab last in view, its Own arp off: the sound's arp");
        set(synth, ids::ownArpB, 1.0f);
        boundTo(1, "layer B's Own arp on");
        expectEquals(plateWords(), "Arp" + dot + "layer B");
        set(synth, ids::ownArpB, 0.0f);
        set(synth, ids::ownArpA, 0.0f);
        model.setLoadLayer(0);
        boundTo(ids::soundArp, "both off again");
    }

    ARP_TEST_APART void switches(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("The top bar's Arp cap and the box's switch switch the same arp, one undo step each; \"On\" lit and \"Off\" unlit; Latch and New Patterns");
        auto& board = panel.board();
        auto& map = board.map();
        auto* cap = dynamic_cast<CapButton*>(map.find("play.arp"));
        auto* on = dynamic_cast<CapButton*>(map.find("arp.on"));
        auto* latch = dynamic_cast<CapButton*>(map.find("arp.latch"));
        expect(cap != nullptr && on != nullptr && latch != nullptr, "play.arp, arp.on and arp.latch are caps");
        if (cap == nullptr || on == nullptr || latch == nullptr)
            return;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String sound(ids::arpOfLayer(ids::soundArp, ids::arpEnabled));
        set(synth, sound, 0.0f);
        panel.frameNow();
        expect(on->text() == "Off" && ! on->isLit() && ! cap->isLit(), "off: \"Off\", both lenses unlit");
        expectEquals(cap->getHelpText(), "Arp: off" + dot + "click: on");
        expectEquals(on->getHelpText(), "Arp: off" + dot + "click: on");
        const int latchWhenOff = latch->getX();
        same(static_cast<float>(latch->getX() - on->getRight()), 6.0f, "Latch 6 after \"Off\" (WP30)");
        expectEquals(on->getHeight(), 20, "the head's switches 20 high");

        for (const char* what : { "play.arp", "arp.on" })
        {
            expect(panel.clickForMcp(what).startsWith("Clicked"), what);
            panel.frameNow();
            expect(valueOf(synth, sound) > 0.5f, juce::String(what) + " switched the sound's arp on");
            expect(on->text() == "On" && on->isLit() && cap->isLit(), juce::String(what) + ": \"On\", both lenses lit");
            expectEquals(cap->getHelpText(), "Arp: on" + dot + "click: off");
            expectEquals(latch->getX(), latchWhenOff, "Latch stays: the switch as wide as \"Off\" (WP30's capW('Off'))");
            expect(synth.undo(), "one undo");
            panel.frameNow();
            expect(valueOf(synth, sound) < 0.5f && on->text() == "Off", juce::String(what) + ": undone");
        }

        // a layer's own arp: the cap switches that layer's, the sound's stays
        synth.getInterfaceModel().setLoadLayer(0);
        set(synth, ids::ownArpA, 1.0f);
        set(synth, ids::arpEnabled, 0.0f);
        panel.frameNow();
        expect(panel.clickForMcp("play.arp").startsWith("Clicked"));
        panel.frameNow();
        expect(valueOf(synth, ids::arpEnabled) > 0.5f && valueOf(synth, sound) < 0.5f, "layer A's own arp on, the sound's not");
        expect(on->isLit() && on->text() == "On", "the box's switch follows it");
        expectEquals(cap->getHelpText(), "Arp" + dot + "layer A: on" + dot + "click: off");
        expect(synth.undo());
        set(synth, ids::ownArpA, 0.0f);
        panel.frameNow();

        // Latch and New Patterns: their words, a click each one undo step
        expectEquals(latch->getHelpText(), "Arp" + dot + "Latch: " + (latch->isLit() ? "on" + dot + "click: off" : "off" + dot + "click: on"));
        const juce::String latchId(ids::arpOfLayer(ids::soundArp, ids::arpLatch));
        const float latchWas = valueOf(synth, latchId);
        expect(panel.clickForMcp("arp.latch").startsWith("Clicked"));
        expect(std::abs(valueOf(synth, latchId) - latchWas) > 0.5f, "Latch switched");
        expect(synth.undo());
        expectWithinAbsoluteError(valueOf(synth, latchId), latchWas, 1.0e-4f, "and back");
        const juce::String newId(ids::arpOfLayer(ids::soundArp, ids::arpNewPatterns));
        const float newWas = valueOf(synth, newId);
        expect(panel.clickForMcp("arp.newPatterns").startsWith("Clicked"));
        expect(std::abs(valueOf(synth, newId) - newWas) > 0.5f, "New Patterns switched");
        expect(synth.undo());
        panel.frameNow();
        if (auto* np = map.find("arp.newPatterns"))
            expectEquals(np->getHelpText(), "Arp" + dot + "New Patterns: " + (newWas > 0.5f ? "on" + dot + "click: off" : "off" + dot + "click: on"));
    }

    ARP_TEST_APART void learn(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = coolsynth::parameters::v3;
        beginTest("Learn: lit only while it listens; a chord played sets Chord to \"Learned\" and Learn goes dark");
        auto& map = panel.board().map();
        auto* learnCap = dynamic_cast<CapButton*>(map.find("chord.learn"));
        auto* chord = dynamic_cast<Knob*>(map.find("chord.type"));
        expect(learnCap != nullptr && chord != nullptr);
        if (learnCap == nullptr || chord == nullptr)
            return;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const auto typeId = pv::soundChordParameterId("type"), learnId = pv::soundChordParameterId("learn");
        const float typeWas = valueOf(synth, typeId);
        set(synth, learnId, 0.0f);
        panel.frameNow();
        expect(! learnCap->isLit(), "dark at first");
        expectEquals(learnCap->getHelpText(), "Chord" + dot + "Learn: off" + dot + "click: on");
        expect(panel.clickForMcp("chord.learn").startsWith("Clicked"));
        panel.frameNow();
        expect(learnCap->isLit() && valueOf(synth, learnId) > 0.5f, "lit while it listens");
        expectEquals(learnCap->getHelpText(), "Chord" + dot + "Learn: play a chord" + dot + "click: cancel");
        // the chord played, as SynthAudioProcessor::applyPendingLearnedChord writes it: its notes, Learned, Learn off
        set(synth, pv::soundChordParameterId("n1"), 0.25f);
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            set(synth, typeId, type->convertTo0to1(static_cast<float>(type->choices.indexOf("Learned"))));
        set(synth, learnId, 0.0f);
        panel.frameNow();
        expect(! learnCap->isLit(), "dark again");
        expectEquals(chord->valueText(), juce::String("Learned"), "Chord reads \"Learned\"");
        set(synth, typeId, typeWas);
        set(synth, pv::soundChordParameterId("n1"), 0.0f);
        panel.frameNow();
    }

    ARP_TEST_APART void pale(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("Pale while they do nothing (D404): every arp knob while the arp is off; Pulses, Steps and Rotation while Rhythm is Straight");
        auto& map = panel.board().map();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const juce::String onId(ids::arpOfLayer(ids::soundArp, ids::arpEnabled)), rhythmId(ids::arpOfLayer(ids::soundArp, ids::arpRhythm));
        const float onWas = valueOf(synth, onId), rhythmWas = valueOf(synth, rhythmId);
        const auto knob = [&map](const char* what) { return dynamic_cast<Knob*>(map.find(what)); };
        const auto euclidean = [](const juce::String& what) { return what == "arp.pulses" || what == "arp.steps" || what == "arp.rotation"; };

        set(synth, onId, 0.0f);
        panel.frameNow();
        for (const auto& [what, id] : arpNames())
            if (auto* k = knob(what))
                expect(k->idle() && k->idleReason() == "arp off" && k->hint().contains("idle: arp off, turn on Arp" + dot + "drag"), juce::String(what) + ": " + k->hint());
        if (auto* k = knob("chord.type"))
            expect(! k->idle(), "chord.type is the chord's, not the arp's");
        if (auto* k = knob("chord.strum")) // idle for its own reason since 0.9.8 (WP26 E20): nothing to strum at Chord Off
            expect(k->idleReason() == "Chord Off", "chord.strum is the chord's, not the arp's: " + k->hint());
        // idle for their own switches since 0.9.8 (WP26 E19), not for the arp's
        const auto ownReason = [](const juce::String& what)
        {
            return what == "arp.ratchetChance" ? juce::String("Ratchet Off") : what == "arp.accent" ? juce::String("Accent Every Off") : juce::String();
        };

        set(synth, onId, 1.0f);
        set(synth, rhythmId, 0.0f); // Straight
        panel.frameNow();
        for (const auto& [what, id] : arpNames())
            if (auto* k = knob(what))
            {
                if (euclidean(what))
                    expect(k->idle() && k->hint().contains(dot + "idle: rhythm straight, set Rhythm to Euclidean" + dot), juce::String(what) + ": " + k->hint());
                else if (ownReason(what).isNotEmpty())
                    expect(k->idleReason() == ownReason(what), juce::String(what) + ": " + k->hint());
                else
                    expect(! k->idle(), juce::String(what) + " plays");
            }
        if (auto* pulses = knob("arp.pulses"))
            expect(pulses->hint().startsWith("Arp" + dot + "Pulses: "), pulses->hint());
        if (auto* chance = knob("arp.ratchetChance"))
            expect(chance->hint().startsWith("Arp" + dot + "Ratchet Chance: ") && chance->lettered == "Ratch Prob", "the whole name on the hint line, the short one printed");
        if (auto* rate = knob("arp.rate"))
            expect(rate->hint().contains(dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset" + dot + "right-click: menu"), rate->hint());

        set(synth, rhythmId, 1.0f); // Euclidean
        panel.frameNow();
        for (const char* what : { "arp.pulses", "arp.steps", "arp.rotation" })
            if (auto* k = knob(what))
                expect(! k->idle(), juce::String(what) + " plays with Rhythm Euclidean");
        set(synth, rhythmId, rhythmWas);
        set(synth, onId, onWas);
        panel.frameNow();
    }

    ARP_TEST_APART void midiLearn(PanelEditor& panel)
    {
        beginTest("The box's knobs take the one knob menu (D429, WP11), its head the knob's place and whole name");
        auto& board = panel.board();
        auto& menu = board.menu();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const std::array<std::pair<const char*, juce::String>, 4> learned {{ { "arp.rate", "Arp" + dot + "Rate" },
                                                                             { "arp.ratchetChance", "Arp" + dot + "Ratchet Chance" },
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
            expectEquals(menu.heads().joinIntoString(" | "), head, "the knob's place, the mapping at MIDI learn's right (D448)");
            expect(texts.contains("Reset") && texts.contains("Remove MIDI mapping"), "the one knob menu (WP11)");
            expect(menu.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! menu.showing(), "Escape closes it");
        }
    }

    ARP_TEST_APART void frame(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The lid closed (WP30): 539 high, 467 with the Macros strip hidden, 471 with the keys hidden, 399 with both; the buttons at their open-lid places");
        auto& board = panel.board();
        auto& view = synth.getViewState();
        auto& map = board.map();
        view.keysFolded = false;
        view.closedMacrosShown = true;
        view.macrosOpen = false;
        board.viewChanged();
        panel.frameNow();
        const auto onBoard = [&board](juce::Component* c) { return c != nullptr ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>(); };
        const auto shownOnBoard = [&board](juce::Component* c)
        {
            for (; c != nullptr && c != &board; c = c->getParentComponent())
                if (! c->isVisible())
                    return false;
            return c == &board;
        };
        // the open lid's places, the same in both faces: the lid's button ending on the right line, the Macros button 8
        // before it (WP30 draws them at 1169, 95 wide, and 1087, 74 wide; JUCE's text makes them 91 and 70)
        const auto lidPlace = PlayStrip::lidButtonArea(true).toNearestInt();
        const auto macrosPlace = PlayStrip::macrosButtonArea().toNearestInt();
        expect(lidPlace.getRight() == 1264 && lidPlace.getY() == 172 && lidPlace.getHeight() == 26, "the lid's button on the right line: " + lidPlace.toString());
        expectEquals(lidPlace.getX() - macrosPlace.getRight(), 8, "the Macros button 8 before it");
        const auto buttons = [&](const juce::String& state)
        {
            expectEquals(onBoard(map.find("lid")).toString(), lidPlace.toString(), state + ": the lid's button at its open-lid place");
            expectEquals(onBoard(map.find("macros")).toString(), macrosPlace.toString(), state + ": the Macros button at its open-lid place");
            expect(shownOnBoard(map.find("macros")), state + ": the Macros button shown");
        };
        expectEquals(board.getHeight(), 539, "the lid closed, the keys and the Macros strip shown");
        buttons("closed");
        auto& strip = board.playStrip().macroStrip();
        expect(strip.isVisible() && strip.getY() == 364 && strip.getHeight() == 72, "the Macros strip under the lanes: " + strip.getBounds().toString());
        expectEquals(board.hintLine().getY(), 444, "the hint line 8 under the strip's plate");
        insideSections(panel, "closed");

        // the Macros button hides the strip with the lid closed, kept apart from the open lid's (shown by default)
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(! view.closedMacrosShown && ! view.macrosOpen, "the closed lid's own: hidden; the open lid's untouched");
        expectEquals(board.getHeight(), 467, "the Macros strip hidden");
        expect(! strip.isVisible(), "the strip gone");
        expectEquals(board.hintLine().getY(), 372, "the hint line 8 under the lanes");
        buttons("closed, Macros hidden");
        board.toggleKeys();
        panel.frameNow();
        expectEquals(board.getHeight(), 399, "and the keys hidden");
        board.toggleKeys();
        panel.frameNow();
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(view.closedMacrosShown, "shown again");
        board.toggleKeys();
        panel.frameNow();
        expectEquals(board.getHeight(), 471, "the keys hidden, the Macros strip shown");
        board.toggleKeys();
        panel.frameNow();

        // the open lid keeps its own: closed by default there; its heights do not move (869, 941)
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(view.lidOpen && ! view.macrosOpen, "the lid open, its Macros strip closed");
        expectEquals(board.getHeight(), 869, "the open lid's 869");
        buttons("open");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.getHeight(), 941, "the open lid's 941 with the Macros strip");
        expect(view.closedMacrosShown, "the closed lid's own untouched");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.getHeight(), 539, "closed again at 539");

        // kept per computer, apart
        {
            juce::PropertiesFile::Options o;
            o.applicationName = "CoolSynthTestViewState";
            o.filenameSuffix = ".settings";
            o.folderName = juce::File::getSpecialLocation(juce::File::tempDirectory).getFullPathName();
            juce::PropertiesFile options(o);
            coolsynth::ui::ViewState written;
            written.closedMacrosShown = false;
            written.macrosOpen = true;
            coolsynth::ui::storeViewState(written, options);
            coolsynth::ui::ViewState read;
            coolsynth::ui::restoreViewState(read, options);
            expect(! read.closedMacrosShown && read.macrosOpen, "both kept, each its own");
            options.getFile().deleteFile();
        }

        beginTest("The regions with the lid closed (WP30): the top bar, the strip, Sounds, Arp, Chord, Macros, the keys");
        juce::StringArray names;
        for (const auto& r : board.regions())
            names.add(r.name);
        expectEquals(names.joinIntoString(", "), juce::String("Top bar, Picture, Global, Sound list, Arp, Chord, Macros, Keys"));
    }

    /** Every name of the box and the cap inside its section's bounds and in view (as PanelLidTests). */
    void insideSections(PanelEditor& panel, const juce::String& state)
    {
        auto& board = panel.board();
        for (const char* what : { "play.arp", "arp.on", "arp.latch", "arp.newPatterns", "lane.arp", "lane.chord", "lane.sounds", "arp.rate", "arp.pattern", "arp.octaves",
                                  "arp.gate", "arp.swing", "arp.chance", "arp.ratchet", "arp.ratchetChance", "arp.accentEvery", "arp.accent",
                                  "arp.rhythm", "arp.pulses", "arp.steps", "arp.rotation", "chord.type", "chord.strum", "chord.learn" })
        {
            auto* c = board.map().find(what);
            expect(c != nullptr, juce::String(what) + " in the map");
            if (c == nullptr)
                continue;
            bool shown = true;
            for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
                shown = shown && at->isVisible();
            if (! shown)
                continue;
            const coolsynth::panel::Section* section = nullptr;
            for (auto* at = c->getParentComponent(); at != nullptr && section == nullptr; at = at->getParentComponent())
                section = dynamic_cast<const coolsynth::panel::Section*>(at);
            expect(section != nullptr, juce::String(what) + " in a section");
            if (section == nullptr)
                continue;
            const auto area = board.getLocalArea(c, c->getLocalBounds());
            expect(! area.isEmpty() && section->getBounds().contains(area), state + ": " + what + " " + area.toString() + " inside " + section->getBounds().toString());
        }
    }

    void same(float a, float b, const juce::String& what)
    {
        expect(std::abs(a - b) < 1.0f, what + ": " + juce::String(a, 2) + " and " + juce::String(b, 2));
    }
};

static PanelArpBoxTests panelArpBoxTests;
