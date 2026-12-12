// The Arp and Chord box (WP10 chunk 7; D390, D392, D395, D404, D415, D429): its knobs bound to the sound's arp and, with
// a layer's Own arp on, to that layer's; the top bar's Arp cap and the box's switch switching the same arp, one undo
// step each; "On" and "Off"; Latch, New Patterns, "10 more" and "Less"; Learn's states; the pale knobs; the knobs' MIDI
// learn; WP11's words; every new name inside its section, folded and open, and never over the keys. Group "Interface".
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
        unfolded(*panel, *synth);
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
        auto& board = panel.board();
        auto& box = board.arpBox();
        expect(box.isVisible() && ! box.isOpen(), "shown, folded, with the lid closed");
        expectEquals(box.getBounds().toString(), juce::Rectangle<int>(495, 280, 768, 124).toString(), "its place and its plate's shadow (0.10.0: 10 under the list's top at 270)");
        expectEquals(juce::roundToInt(box.arpPlate().getWidth()), 550);
        expectEquals(juce::roundToInt(box.chordPlate().getX() - box.arpPlate().getRight()), 8, "the Chord plate 8 after the Arp's");
        expectEquals(box.getX() + juce::roundToInt(box.chordPlate().getRight()), 1263, "the Chord plate on the panel's right line");
        expectEquals(juce::roundToInt(box.arpPlate().getHeight()), 120);
        expectEquals(juce::roundToInt(box.chordPlate().getHeight()), 120);
        // only the plates take the mouse
        expect(box.hitTest(300, 60) && box.hitTest(600, 60) && ! box.hitTest(554, 60) && ! box.hitTest(300, 122), "the plates, not the gap or the shadow");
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
        const auto plateWords = [&box] { auto* spot = box.getComponentAt(juce::Point<int>(300, 100)); return spot != nullptr ? spot->getHelpText() : juce::String(); };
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
        const int latchWhenOff = latch->getX(), switchWhenOff = on->getWidth();
        same(static_cast<float>(latch->getX() - on->getRight()), 8.0f, "Latch 8 after \"Off\"");

        for (const char* what : { "play.arp", "arp.on" })
        {
            expect(panel.clickForMcp(what).startsWith("Clicked"), what);
            panel.frameNow();
            expect(valueOf(synth, sound) > 0.5f, juce::String(what) + " switched the sound's arp on");
            expect(on->text() == "On" && on->isLit() && cap->isLit(), juce::String(what) + ": \"On\", both lenses lit");
            expectEquals(cap->getHelpText(), "Arp: on" + dot + "click: off");
            same(static_cast<float>(latch->getX() - on->getRight()), 8.0f, "Latch 8 after \"On\"");
            expect((latch->getX() != latchWhenOff) == (on->getWidth() != switchWhenOff), "Latch moves with the switch's width");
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

    ARP_TEST_APART void unfolded(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("\"10 more\" unfolds the box one line downward, 198 open, its nine knobs and New Patterns; \"Less\" folds it; never over the keys");
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto& map = board.map();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        auto* more = map.find("arp.more");
        expect(more != nullptr);
        if (more == nullptr)
            return;
        expectEquals(more->getHelpText(), "Arp" + dot + "click: show all 10 more");
        const auto further = [&map]
        {
            int shown = 0;
            for (const char* nameText : { "arp.chance", "arp.ratchet", "arp.ratchetChance", "arp.accentEvery", "arp.accent", "arp.rhythm",
                                      "arp.pulses", "arp.steps", "arp.rotation", "arp.newPatterns" })
                if (auto* c = map.find(nameText); c != nullptr && c->isVisible())
                    ++shown;
            return shown;
        };
        expectEquals(further(), 0, "folded: the nine and New Patterns hidden");
        insideSections(panel, "folded");

        expect(panel.clickForMcp("arp.more").startsWith("Clicked"));
        panel.frameNow();
        expect(box.isOpen(), "open");
        expectEquals(juce::roundToInt(box.arpPlate().getHeight()), 198);
        expectEquals(box.getHeight(), 209, "with the unfolded card's shadow");
        expectEquals(further(), 10, "the nine and New Patterns shown");
        expectEquals(more->getHelpText(), "Arp" + dot + "click: show less");
        expect(box.getBottom() <= board.keysRow().getY(), "clear of the keys: " + juce::String(box.getBottom()) + " and " + juce::String(board.keysRow().getY()));
        // the nine in one line, 60 apart, under the first five
        if (auto* chance = map.find("arp.chance"); chance != nullptr)
            if (auto* rotation = map.find("arp.rotation"); rotation != nullptr)
            {
                expectEquals(rotation->getX() - chance->getX(), 8 * 60, "the nine 60 apart");
                expectEquals(rotation->getY(), chance->getY(), "on one line");
                expectEquals(rotation->getRight(), juce::roundToInt(box.arpPlate().getRight()) - 11, "the last on the plate's inside right");
            }
        expect(box.says().contains("Ratchet Chance") && box.says().contains("New Patterns"), box.says());
        insideSections(panel, "open");
        synth.getViewState().keysFolded = true;
        board.viewChanged();
        panel.frameNow();
        expect(box.getBottom() <= board.getHeight(), "inside the window with the keys hidden");
        synth.getViewState().keysFolded = false;
        board.viewChanged();
        panel.frameNow();

        expect(panel.clickForMcp("arp.more").startsWith("Clicked"));
        panel.frameNow();
        expect(! box.isOpen() && box.getHeight() == 124 && further() == 0, "\"Less\" folds it");
    }

    /** Every name of the box and the cap inside its section's bounds and in view (as PanelLidTests). */
    void insideSections(PanelEditor& panel, const juce::String& state)
    {
        auto& board = panel.board();
        for (const char* what : { "play.arp", "arp.on", "arp.latch", "arp.newPatterns", "arp.more", "arp.rate", "arp.pattern", "arp.octaves",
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
