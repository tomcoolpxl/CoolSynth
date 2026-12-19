// The Arp and Chord lanes (0.10.1, WP30; before, WP10 chunk 7's box: D390, D392, D395, D404, D415, D429): their knobs bound to
// the sound's arp and, with a layer's Own arp on, to that layer's; the top bar's Arp cap and the lane's switch switching the
// same arp, one undo step each; "On" and "Off"; Latch, New Patterns; Learn's states; the pale knobs; the knobs' MIDI learn;
// WP11's words; the lid closed's frame: its heights, the buttons' places, the Macros strip's own memory, the regions.
// 0.25.0 (D604): the lanes are the Play view's, across the panel; the frame is the four views' heights, the view switch's
// places, the views kept per computer and the regions with Play shown.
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
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/TopLayout.h"
#include "synth/v3/LiveTap.h"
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
        beginTest("The Play view's lanes (D604): across the panel from the left line to the right one, 10 under the pinned row; gone with Play hidden");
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
        view.macrosOpen = true;
        view.playOpen = true; // D604: hidden at first; the lanes show with the view switch's Play
        panel->board().viewChanged();
        panel->frameNow();
        placed(*panel, *synth);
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

    ARP_TEST_APART void placed(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = coolsynth::parameters::ids;
        // WP30 "The measures": the lanes at 172, 192 high; the Chord lane under the Macros button and the lid's, from the
        // Macros button's left to the right line 1264, from 206; the cards 24 in, 4 from the other edges.
        // 0.12.0 (WP38): the Voices lane 244 wide 8 before the Chord lane, the Arp lane 8 before it: 120 wide with the arp
        // off (its card only the Off switch), 400 with it on (the narrow screen, six knobs, the side column); the side
        // column's bigger arrow (WP39) opens the whole Arp, 638 wide, its right on the card's, its smaller arrow closes it
        // (was: one Arp lane 652 wide with all fourteen)
        // 0.18.0 (WP42, the designer's closed lid): the lanes 10 under the Pinned bar (292), 10 apart: the Arp, the Chord
        // 190, the Voices lane 244, then his buttons' column 130 to the right line; the cards 24 in, 6 from the other edges
        // 0.25.0 (D604, ClosedLid.h): the Play view's lanes 10 under the pinned row (376: the row 76 high), 10 apart across
        // the panel: the Arp from the left line (20 to 806, 786 wide, the arp on or off), the Chord 190 (816), the Voices
        // lane 244 (1016 to the right line 1260); the box from 20 to 1260; the cards 24 in, 6 from the other edges; nothing folds
        auto& board = panel.board();
        auto& box = board.arpBox();
        const float top = 375.0f, left = 20.0f; // 0.25.1: the bar 47 (the designer's 10 under the card), the lanes at 375
        const float arpW = 786.0f, chordW = 190.0f, chordLeft = 816.0f, voicesX = 1016.0f;
        const juce::String soundOn(ids::arpOfLayer(ids::soundArp, ids::arpEnabled));
        const float onWas = valueOf(synth, soundOn);
        expect(box.isVisible(), "shown with the Play view");
        // the box's lanes and cards; its left on the board (the Arp's lane keeps its width, the arp on or off)
        const auto lanes = [&](const juce::String& state)
        {
            const float arpX = left, chordX = chordLeft - arpX, voicesIn = voicesX - arpX;
            expectEquals(box.getBounds().toString(), juce::Rectangle<float>(arpX, top, voicesX + 244.0f - arpX, 192.0f).toNearestInt().toString(), state + ": from the Arp lane's left to the Voices lane's right, the lanes' top to their foot");
            expectEquals(box.arpLane().toString(), juce::Rectangle<float>(0.0f, 0.0f, arpW, 192.0f).toString(), state + ": the Arp lane");
            expectEquals(box.chordLane().toString(), juce::Rectangle<float>(chordX, 0.0f, chordW, 192.0f).toString(), state + ": the Chord lane 190 wide, 10 after the Arp's, the lanes' height");
            expectEquals(box.voicesLane().toString(), juce::Rectangle<float>(voicesIn, 0.0f, 244.0f, 192.0f).toString(), state + ": the Voices lane 244 wide, 10 after the Chord's");
            expectEquals(box.arpCard().toString(), juce::Rectangle<float>(24.0f, 6.0f, arpW - 30.0f, 180.0f).toString(), state + ": the Arp card " + juce::String(arpW - 30.0f) + " by 180");
            expectEquals(box.chordCard().toString(), juce::Rectangle<float>(chordX + 24.0f, 6.0f, chordW - 30.0f, 180.0f).toString(), state + ": the Chord card 180 high, 24 in");
            expectEquals(box.keysArea().toString(), juce::Rectangle<float>(chordX + 33.0f, 38.0f, chordW - 48.0f, 38.0f).toString(), state + ": the Chord's keys 38 high at the card's (9, 32), 9 from its right");
            // only the lanes take the mouse: not the gaps between them
            const int inArp = juce::roundToInt(arpW * 0.5f), inChord = juce::roundToInt(chordX + 40.0f);
            expect(box.hitTest(inArp, 60) && box.hitTest(juce::roundToInt(voicesIn + 100.0f), 60) && box.hitTest(inChord, 100) && box.hitTest(inChord, 10)
                       && ! box.hitTest(juce::roundToInt(arpW + 4.0f), 60) && ! box.hitTest(juce::roundToInt(chordX + chordW + 4.0f), 60),
                   state + ": the lanes, not the gaps");
            return arpX;
        };
        for (const char* lane : { "lane.arp", "lane.voices", "lane.chord" })
            expect(board.map().find(lane) != nullptr, juce::String(lane) + " in the map");
        expect(board.map().find("lane.sounds") == nullptr, "lane.sounds gone: the sound list is the name's popup (D604)");
        expect(board.map().find("arp.more") == nullptr, "arp.more gone: nothing folds (WP30)");
        for (const char* gone : { "closed.arp.grow", "closed.arp.shrink", "closed.arp.more" })
            expect(board.map().find(gone) == nullptr, juce::String(gone) + " gone: the Arp lane holds all fourteen (D604)");
        const std::array<const char*, 14> order { "arp.rate", "arp.pattern", "arp.octaves", "arp.gate", "arp.swing", "arp.ratchet", "arp.ratchetChance",
                                                  "arp.chance", "arp.accentEvery", "arp.accent", "arp.rhythm", "arp.pulses", "arp.steps", "arp.rotation" };
        const auto knobOf = [&board](const char* what) { return dynamic_cast<Knob*>(board.map().find(what)); };
        const auto shown = [&board](juce::Component* c)
        {
            for (; c != nullptr && c != &board; c = c->getParentComponent())
                if (! c->isVisible())
                    return false;
            return c == &board;
        };

        // 0.25.0 (D604): the arp off, the whole Arp lane in view, pale: every arp knob, Latch, New patterns, Own arp and the
        // screen shown (the knobs idle, PanelArpBoxTests' pale())
        set(synth, soundOn, 0.0f);
        panel.frameNow();
        expect(! box.arpOnShown(), "the arp off");
        lanes("the arp off");
        for (const char* what : order)
            if (auto* k = knobOf(what))
                expect(shown(k) && k->idle(), juce::String(what) + " shown and pale with the arp off");
        for (const char* what : { "arp.on", "arp.latch", "arp.newPatterns", "tab.ownArp", "arp.screen" })
            expect(shown(board.map().find(what)), juce::String(what) + " shown with the arp off");

        // the arp on: the pattern screen 244 by 141 at the card's (9, 35); the fourteen in two rows of seven, 54 apart
        // (WP36, the cards' pitch) from the card's 279, their lines at the card's 58 and 130 (as the whole Arp of WP38)
        set(synth, soundOn, 1.0f);
        panel.frameNow();
        expect(box.arpOnShown(), "the arp on");
        const float onX = lanes("the arp on");
        expectEquals(box.screenArea().toString(), juce::Rectangle<float>(33.0f, 41.0f, 244.0f, 141.0f).toString(), "the pattern screen 244 by 141 at the card's (9, 35)");
        expectEquals((box.screenArea() + box.getPosition().toFloat()).toString(), juce::Rectangle<float>(onX + 33.0f, top + 41.0f, 244.0f, 141.0f).toString(), "on the board");
        for (std::size_t i = 0; i < order.size(); ++i)
            if (auto* k = knobOf(order[i]))
            {
                const auto centre = board.getLocalPoint(k, k->centre());
                const juce::Point<float> want { onX + 24.0f + 279.0f + 54.0f * static_cast<float>(i % 7), top + 6.0f + (i < 7 ? 58.0f : 130.0f) };
                expect(centre.getDistanceFrom(want) < 0.01f, juce::String(order[i]) + " at " + centre.toString() + ", wanted " + want.toString());
                expect(shown(k), juce::String(order[i]) + " shown");
            }
        set(synth, soundOn, onWas);
        panel.frameNow();
        // Chord and Strum 27 each side of the card's middle (WP36: 54 apart; whole pixels); 0.18.0 (WP42): their line at the
        // card's 130, the Arp's second row, as when the card stood 34 lower at its 96
        const float mid = chordLeft + 24.0f + std::floor((chordW - 30.0f) / 2.0f);
        for (const auto& [what, x] : { std::pair<const char*, float> { "chord.type", mid - 27.0f }, std::pair<const char*, float> { "chord.strum", mid + 27.0f } })
            if (auto* k = dynamic_cast<Knob*>(board.map().find(what)))
            {
                const auto centre = board.getLocalPoint(k, k->centre());
                expect(centre.getDistanceFrom({ x, top + 6.0f + 130.0f }) < 0.01f, juce::String(what) + " at " + centre.toString() + ", wanted " + juce::String(x));
            }
        // D604: the view switch's Play hides and shows the lanes
        expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        panel.frameNow();
        expect(! box.isVisible(), "Play hidden: the lanes go");
        expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        panel.frameNow();
        expect(box.isVisible(), "and come back with it");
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
        // the card's ground in its head. 0.12.0 (WP38): 18 before the card's right, before the side column, so on the narrow
        // card of the arp off (92 wide) and the one of the arp on (372) alike (was: x 400 on the 624 card); 0.25.0 (D604):
        // the card 764 wide, the arp on or off
        const auto plateWords = [&box]
        {
            const auto card = box.arpCard();
            auto* spot = box.getComponentAt(juce::Point<int>(juce::roundToInt(card.getRight() - 18.0f), juce::roundToInt(card.getY() + 10.0f)));
            return spot != nullptr ? spot->getHelpText() : juce::String();
        };
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        expectEquals(plateWords(), "Arp" + dot + "sets both layers", "the plate's line (WP11)");
        // 0.12.0 (WP38): the Arp's size after whose arp it is; Supersaw's arp off: narrow, only Off (was "...layers): ");
        // 0.25.0 (D604): all fourteen in view, pale, its switches and knobs listed, then the screen and the Chord
        expect(box.says().startsWith("Arp (the sound's arp, sets both layers), all 14 settings in view, pale (the arp off): Off, Latch ")
                   && box.says().contains(", Own arp off, Rate ") && box.says().contains("; Chord: "), box.says());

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
        // 0.25.0 (D604): the closed lid became the Play view with the Editor hidden; one Controls view (the closed lid's own
        // Macros memory went with the lid); the lid's and the Pinned buttons became the bar's view switch
        beginTest("Play shown, the Editor hidden (D604): 673 high, 587 with Controls hidden, 611 with the keys hidden, 525 with both; the view switch in the bar's right plate");
        auto& board = panel.board();
        auto& view = synth.getViewState();
        auto& map = board.map();
        auto& box = board.arpBox();
        view.keysFolded = false;
        view.macrosOpen = true;
        view.playOpen = true;
        view.lidOpen = false;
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
        // the view switch (D604, topLayout): Controls, Play, Editor, Keys in the bar's right plate (992 to 1260, 241 to
        // 279; 0.25.1), 28 high at 246, in every view; "lid" and "macros" lead to Editor and Controls
        const auto buttons = [&](const juce::String& state)
        {
            const auto plate = coolsynth::panel::topLayout::rightPlate().toNearestInt();
            for (const char* what : { "view.controls", "view.play", "view.editor", "view.keys" })
            {
                const auto at = onBoard(map.find(what));
                expect(shownOnBoard(map.find(what)) && plate.contains(at) && at.getY() == 246 && at.getHeight() == 28,
                       state + ": " + what + " in the right plate: " + at.toString());
            }
            expect(map.find("lid") == map.find("view.editor") && map.find("macros") == map.find("view.controls"), state + ": lid and macros lead to Editor and Controls");
        };
        // 279 (the strip and the bar), the pinned row 86 (0.25.0: 76 high and 10), the lanes 202, the hint line 12 and 26,
        // the keys 68
        expectEquals(board.getHeight(), 673, "Controls, Play and Keys shown, the Editor hidden");
        buttons("Play shown");
        auto& strip = board.playStrip().macroStrip();
        // the pinned row under the bar (279, its section 86 high); the lanes 10 under it (375) to 567, the hint line 12 under
        // them (his ground)
        expect(strip.isVisible() && strip.getY() == 279 && strip.getHeight() == 86, "the pinned row under the bar: " + strip.getBounds().toString());
        expectEquals(box.getY(), 375, "the lanes 10 under the pinned row");
        expectEquals(board.hintLine().getY(), 579, "the hint line 12 under the lanes");
        insideSections(panel, "Play shown");

        // Controls (the view switch's, "macros" its old name) hides the pinned row; the lanes move up under the bar
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(! view.macrosOpen && view.playOpen && ! view.lidOpen, "Controls hidden, the rest as it was");
        expectEquals(board.getHeight(), 587, "Controls hidden");
        expect(! strip.isVisible(), "the pinned row gone");
        expectEquals(box.getY(), 289, "the lanes 10 under the bar");
        expectEquals(board.hintLine().getY(), 493, "the hint line 12 under the lanes, from 289 to 481");
        buttons("Controls hidden");
        board.toggleKeys();
        panel.frameNow();
        expectEquals(board.getHeight(), 525, "and the keys hidden: Play alone");
        board.toggleKeys();
        panel.frameNow();
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(view.macrosOpen, "shown again");
        board.toggleKeys();
        panel.frameNow();
        expectEquals(board.getHeight(), 611, "the keys hidden, Controls shown");
        board.toggleKeys();
        panel.frameNow();

        // the Editor under the lanes: 1196 with all four views, 1110 with Controls hidden
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(view.lidOpen && view.playOpen && view.macrosOpen, "the Editor shown, Play and Controls kept");
        expectEquals(board.getHeight(), 1196, "all four views");
        expect(box.isVisible() && box.getY() == 375, "the lanes stay under the pinned row: " + box.getBounds().toString());
        buttons("all four");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.getHeight(), 1110, "Controls hidden, the Editor shown");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.getHeight(), 673, "the Editor hidden again at 673");

        // the four views kept per computer, each its own
        {
            juce::PropertiesFile::Options o;
            o.applicationName = "CoolSynthTestViewState";
            o.filenameSuffix = ".settings";
            o.folderName = juce::File::getSpecialLocation(juce::File::tempDirectory).getFullPathName();
            juce::PropertiesFile options(o);
            coolsynth::ui::ViewState written;
            written.macrosOpen = false;
            written.playOpen = true;
            written.lidOpen = false;
            written.keysFolded = true;
            coolsynth::ui::storeViewState(written, options);
            coolsynth::ui::ViewState read;
            coolsynth::ui::restoreViewState(read, options);
            expect(! read.macrosOpen && read.playOpen && ! read.lidOpen && read.keysFolded, "all four kept, each its own");
            options.getFile().deleteFile();
        }

        // 0.25.0 (D604): the sound list a popup (its region only while open); the bar's left plate "Tabs"; the Voices
        // lane's controls in the Arp's region
        beginTest("The regions with Play shown and the Editor hidden: the top bar, the strip, Global, the tabs, Pinned, Arp, Chord, the keys");
        juce::StringArray names;
        for (const auto& r : board.regions())
            names.add(r.name);
        // 0.25.0: check on the first run
        expectEquals(names.joinIntoString(", "), juce::String("Top bar, Picture, Global, Tabs, Pinned, Arp, Chord, Keys"));
    }

    /** Every name of the box and the cap inside its section's bounds and in view (as PanelLidTests). */
    void insideSections(PanelEditor& panel, const juce::String& state)
    {
        auto& board = panel.board();
        for (const char* what : { "play.arp", "arp.on", "arp.latch", "arp.newPatterns", "tab.ownArp", "lane.arp", "lane.chord", "lane.voices", "arp.rate", "arp.pattern", "arp.octaves",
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

/* The Arp's pattern screen on the panel (0.10.1, WP30 bundle 3, D504): in the screen's well, the pattern as set from
   the arp in view's settings; "Arp off"; pages of 16 turned by a click or the MCP's arp.screen, the page mark "2/9";
   0.10.2's feed (the notes, the step playing) turning the page to the step; the knobs' short values; no Arp name or
   value wider than its place at the 54 pitch (WP36; 52 before). */
class PanelArpScreenTests final : public juce::UnitTest
{
public:
    PanelArpScreenTests() : juce::UnitTest("Panel (0.10.1): the Arp's pattern screen, its pages and the short values", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The screen in its well, the pattern as set; Arp off");
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        if (! synth->getViewState().playOpen) // 0.25.0 (D604): the lanes are the Play view's (the lid closed's before)
            (void) panel->clickForMcp("view.play");
        panel->frameNow();
        screen(*panel, *synth);
        pagesAndFeed(*panel, *synth);
        shortValues(*panel, *synth);
    }

private:
    static int presetIndex(const juce::String& nameText)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                return i;
        return -1;
    }

    void setPlain(SynthAudioProcessor& synth, const char* layerAId, float plain)
    {
        namespace ids = coolsynth::parameters::ids;
        auto* p = synth.getValueTreeState().getParameter(ids::arpOfLayer(ids::soundArp, layerAId));
        expect(p != nullptr, layerAId);
        if (p == nullptr)
            return;
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        p->endChangeGesture();
    }

    static juce::String valueOfName(coolsynth::panel::Board& board, const juce::String& name)
    {
        for (const auto& e : board.map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String("(no words)");
        return "(not in the map)";
    }

    ARP_TEST_APART void screen(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = coolsynth::parameters::ids;
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto& shown = box.patternScreen();
        expect(board.map().find("arp.screen") == &shown, "arp.screen in the map");
        expectEquals(shown.getBounds().toString(), box.screenArea().getSmallestIntegerContainer().toString(), "in the screen's well, 244 by 141 at the card's (9, 35)");
        setPlain(synth, ids::arpEnabled, 0.0f);
        panel.frameNow();
        expect(! shown.arpOn() && shown.says().contains("Arp off"), shown.says());
        setPlain(synth, ids::arpEnabled, 1.0f);
        setPlain(synth, ids::arpPattern, 0.0f); // Up
        setPlain(synth, ids::arpOctaveRange, 1.0f);
        setPlain(synth, ids::arpRhythm, 0.0f);
        panel.frameNow();
        logMessage(shown.says());
        expect(shown.arpOn(), "on");
        expectEquals(static_cast<int>(shown.pattern().steps.size()), 16, "Up over C E G: 16 steps, one page");
        expectEquals(shown.pages(), 1);
        expect(shown.pattern().example && shown.says().contains("shown on C E G"), "no notes known: C E G, said");
        expect(shown.says().contains("no notes held") && shown.position() < 0, "nothing held: no step playing (0.10.2)");
        expect(valueOfName(board, "arp.screen").contains("Up, 1 octave: 16 steps"), valueOfName(board, "arp.screen"));
        // Random: every step a range
        setPlain(synth, ids::arpPattern, 8.0f);
        panel.frameNow();
        bool ranges = true;
        for (const auto& step : shown.pattern().steps)
            ranges = ranges && step.range;
        expect(ranges, "Random: each step the range it can play");
        setPlain(synth, ids::arpPattern, 0.0f);
        panel.frameNow();
        expect(! shown.pattern().steps.front().range, "Up again: notes");
    }

    ARP_TEST_APART void pagesAndFeed(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("Pages: Up over 3 octaves under a 5 of 16 Euclid is 144 steps, 9 pages, turned by a click; 0.10.2's feed turns them to the step");
        auto& board = panel.board();
        auto& shown = board.arpBox().patternScreen();
        setPlain(synth, ids::arpOctaveRange, 3.0f);
        setPlain(synth, ids::arpRhythm, 1.0f);
        setPlain(synth, ids::arpEuclideanPulses, 5.0f);
        setPlain(synth, ids::arpEuclideanSteps, 16.0f);
        panel.frameNow();
        logMessage(shown.says());
        expectEquals(static_cast<int>(shown.pattern().steps.size()), 144);
        expectEquals(shown.pages(), 9);
        expectEquals(shown.page(), 0);
        expectEquals(shown.pageMark(), juce::String("1/9"));
        expect(panel.clickForMcp("arp.screen").startsWith("Clicked"), "the MCP's click");
        expectEquals(shown.pageMark(), juce::String("2/9"), "the next page");
        expect(valueOfName(board, "arp.screen").contains("page 2/9"), valueOfName(board, "arp.screen"));
        shown.turnPage(-2);
        expectEquals(shown.pageMark(), juce::String("9/9"), "round from the first back to the last");
        shown.turnPage(1);
        // 0.10.2's feed: sixteen notes held, Up/Down over 3 octaves straight is 94 steps; the step playing turns the page
        setPlain(synth, ids::arpRhythm, 0.0f);
        setPlain(synth, ids::arpPattern, 2.0f); // Up/Down
        panel.frameNow();
        shown.setNotes({ 48, 50, 51, 53, 55, 56, 58, 60, 62, 63, 65, 67, 68, 70, 72, 74 });
        expectEquals(static_cast<int>(shown.pattern().steps.size()), 94);
        expectEquals(shown.pages(), 6);
        shown.setPosition(20);
        expectEquals(shown.pageMark(), juce::String("2/6"), "the page of step 21");
        expect(shown.says().contains("step 21 playing"), shown.says());
        shown.setPosition(-1);
        shown.setNotes({});
        expect(shown.pattern().example, "the example again");
        setPlain(synth, ids::arpPattern, 0.0f);
        setPlain(synth, ids::arpOctaveRange, 1.0f);
        panel.frameNow();
        expectEquals(shown.pages(), 1, "back to one page");
        expectEquals(shown.page(), 0);
    }

    ARP_TEST_APART void shortValues(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = coolsynth::parameters::ids;
        beginTest("Values over 8 letters printed short (Played, Rnd walk, Euclid, Dom 7), whole on the hint line; no name or value wider than its place");
        auto& board = panel.board();
        auto& map = board.map();
        const auto knob = [&map](const char* name) { return dynamic_cast<coolsynth::controls::Knob*>(map.find(name)); };
        const auto check = [&](const char* name, const juce::String& whole, const juce::String& shortWord)
        {
            panel.frameNow();
            if (auto* k = knob(name))
            {
                expectEquals(k->valueText(), whole, juce::String(name) + ": the whole word kept");
                expectEquals(k->shownValue(), shortWord, juce::String(name) + ": printed short");
                expect(k->getHelpText().contains(whole), juce::String(name) + "'s hint line: " + k->getHelpText());
            }
        };
        setPlain(synth, ids::arpPattern, 3.0f);
        check("arp.pattern", "As Played", "Played");
        setPlain(synth, ids::arpPattern, 9.0f);
        check("arp.pattern", "Random Walk", "Rnd walk");
        setPlain(synth, ids::arpRhythm, 1.0f);
        check("arp.rhythm", "Euclidean", "Euclid");
        if (auto* type = synth.getValueTreeState().getParameter(coolsynth::parameters::v3::soundChordParameterId("type")))
        {
            type->beginChangeGesture();
            type->setValueNotifyingHost(type->convertTo0to1(9.0f)); // Dominant 7
            type->endChangeGesture();
            check("chord.type", "Dominant 7", "Dom 7");
        }
        // every name and value inside its place: the names within the 54 pitch (WP36), the values within the value line
        juce::StringArray tooWide;
        for (auto* k : board.arpBox().knobs())
        {
            const auto shownName = k->lettered.isNotEmpty() ? k->lettered : k->name;
            // 0.25.0 (D604): in the font it is drawn in, Inter 10, or the lettering before where Inter 10 is past the pitch
            // ("Ratch Prob"; Rack::knobNameFont, as ArpBox::paintKnob letters it)
            if (coolsynth::panel::widthOf(coolsynth::panel::Rack::knobNameFont(shownName), shownName) > 54.0f - 2.0f)
                tooWide.add(shownName);
            if (coolsynth::kit::shapedWidth(coolsynth::controls::Knob::numberFont(), k->shownValue()) > k->numberArea().getWidth() + 0.01f)
                tooWide.add(k->name + " = " + k->shownValue());
        }
        expect(tooWide.isEmpty(), "too wide: " + tooWide.joinIntoString(" | "));
        setPlain(synth, ids::arpPattern, 0.0f);
        setPlain(synth, ids::arpRhythm, 0.0f);
        panel.frameNow();
    }
};

static PanelArpScreenTests panelArpScreenTests;

/* The Chord lane's keys and the zone lines (0.10.1, WP30 bundle 4): the chord as set on C in the keys' well, 11 to 22
   white keys, Off lighting none; Strum in whole ms from 100; while Split is on the lines A and B in the 7 under the
   keys, the split at its note's left. */
class PanelChordLaneTests final : public juce::UnitTest
{
public:
    PanelChordLaneTests() : juce::UnitTest("Panel (0.10.1): the Chord's keys, Strum's value and the zone lines", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The Chord's keys: the chord as set on C, 11 to 22 white keys, Off none lit");
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        if (! synth->getViewState().playOpen) // 0.25.0 (D604): the lanes are the Play view's (the lid closed's before)
            (void) panel->clickForMcp("view.play");
        synth->getViewState().keysFolded = false;
        panel->board().viewChanged();
        panel->frameNow();
        chordSwitch(*panel, *synth); // first: nothing seen on the sound's chord yet in this editor
        keys(*panel, *synth);
        strum(*panel, *synth);
        zones(*panel, *synth);
    }

private:
    static int presetIndex(const juce::String& nameText)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                return i;
        return -1;
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        expect(p != nullptr, id);
        if (p == nullptr)
            return;
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        p->endChangeGesture();
    }

    static juce::String valueOfName(coolsynth::panel::Board& board, const juce::String& name)
    {
        for (const auto& e : board.map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String("(no words)");
        return "(not in the map)";
    }

    static juce::String litOf(const std::vector<int>& lit)
    {
        juce::StringArray s;
        for (const int n : lit)
            s.add(juce::String(n));
        return s.joinIntoString(" ");
    }

    /** 0.13.2 (D566): the Chord's On switch, panel behaviour over the chord's type. */
    ARP_TEST_APART void chordSwitch(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = coolsynth::parameters::v3;
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto* on = dynamic_cast<coolsynth::panel::CapButton*>(board.map().find("chord.on"));
        auto* learn = board.map().find("chord.learn");
        expect(on != nullptr && learn != nullptr, "chord.on is a switch cap in the map, chord.learn beside it");
        if (on == nullptr || learn == nullptr)
            return;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        const auto type = pv::soundChordParameterId("type");
        auto* p = synth.getValueTreeState().getParameter(type);
        const auto typeNow = [p] { return juce::roundToInt(p->convertFrom0to1(p->getValue())); };
        const auto click = [&]
        {
            expect(panel.clickForMcp("chord.on").startsWith("Clicked"), "chord.on clicked");
            panel.frameNow();
        };

        beginTest("The Chord's On switch (0.13.2): drawn and placed as the Arp's, Learn kept at the head's right");
        const auto card = box.chordCard().getSmallestIntegerContainer() + box.getPosition();
        const auto onArea = on->getBounds() + box.getPosition(), learnArea = learn->getBounds() + box.getPosition();
        auto* arpOn = board.map().find("arp.on");
        expect(arpOn != nullptr);
        if (arpOn != nullptr)
            expectEquals(onArea.getWidth(), arpOn->getWidth(), "as wide as the Arp's (its \"Off\")");
        expectEquals(onArea.getX(), card.getX() + 8, "8 in from the card's left, as the Arp's (WP42: the designer's 8, was 9)");
        expectEquals(onArea.getY(), learnArea.getY(), "on Learn's line");
        expectEquals(learnArea.getRight(), card.getRight() - 8, "Learn ends 8 in from the card's right (WP42)");
        expect(onArea.getRight() + 6 <= learnArea.getX(), "the two side by side, apart: " + onArea.toString() + " " + learnArea.toString());
        expect(on->getWantsKeyboardFocus(), "the keys reach it");
        expectEquals(on->getTitle(), juce::String("Chord"), "a screen reader names it Chord, as the Arp's is Arp");

        beginTest("The Chord's On switch: Off sets Chord to Off, On brings back the chord it had, the knob and the switch agree");
        setPlain(synth, type, 0.0f);
        panel.frameNow();
        expect(! on->isLit() && on->text() == "Off", "Chord Off: the switch off");
        expectEquals(on->getHelpText(), "Chord: off" + dot + "click: on");
        click();
        expectEquals(typeNow(), 1, "nothing seen before: On gives the first type after Off, Octave");
        expect(on->isLit() && on->text() == "On", "lit");
        expectEquals(on->getHelpText(), "Chord: on" + dot + "click: off");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(typeNow(), 0, "undone: Off again");
        expect(! on->isLit(), "and the switch off");
        setPlain(synth, type, 8.0f); // Minor 7, on the knob
        panel.frameNow();
        expect(on->isLit(), "the knob away from Off turns the switch on");
        click();
        expectEquals(typeNow(), 0, "a click sets Chord to Off");
        expect(! on->isLit(), "off");
        expect(board.map().find("chord.on") == on);
        click();
        expectEquals(typeNow(), 8, "On brings back Minor 7");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(typeNow(), 0, "undone: Off");
        setPlain(synth, type, 3.0f); // Major
        panel.frameNow();
        setPlain(synth, type, 0.0f); // the knob to Off
        panel.frameNow();
        expect(! on->isLit(), "the knob to Off turns the switch off");
        click();
        expectEquals(typeNow(), 3, "On brings back Major, the type before the knob went to Off");
        setPlain(synth, type, 0.0f);
        panel.frameNow();
    }

    ARP_TEST_APART void keys(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = coolsynth::parameters::v3;
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto& shown = box.chordKeyboard();
        expect(board.map().find("chord.keys") == &shown, "chord.keys in the map");
        expectEquals(shown.getBounds().toString(), box.keysArea().getSmallestIntegerContainer().toString(), "in the keys' well at the card's (9, 32)");
        const auto type = pv::soundChordParameterId("type");
        const auto check = [&](float plain, const juce::String& lit, int whiteKeys, const juce::String& words)
        {
            setPlain(synth, type, plain);
            panel.frameNow();
            expectEquals(litOf(shown.lit()), lit, "type " + juce::String(plain));
            expectEquals(shown.whiteKeys(), whiteKeys, "type " + juce::String(plain) + "'s white keys");
            expect(valueOfName(board, "chord.keys").contains(words), valueOfName(board, "chord.keys"));
        };
        check(0.0f, "", 11, "none lit (Chord Off)");
        check(3.0f, "0 4 7", 11, "C4 E4 G4 lit, root C4, 11 white keys");
        check(1.0f, "0 12", 14, "C4 C5 lit");
        check(11.0f, "0 3 7 10 14", 14, "C4 D#4 G4 A#4 D5 lit");
        check(12.0f, "0 3 7 10 14 17", 14, "14 white keys");
        // learned: as the engine plays it, sorted, the same note once
        const std::array<float, 5> learned { 36.0f, 16.0f, 7.0f, 16.0f, 26.0f };
        for (int i = 0; i < 5; ++i)
            setPlain(synth, pv::soundChordParameterId("n" + juce::String(i + 1)), learned[static_cast<std::size_t>(i)]);
        check(13.0f, "0 7 16 26 36", 22, "C4 G4 E5 D6 C7 lit, root C4, 22 white keys");
        for (int i = 0; i < 5; ++i)
            setPlain(synth, pv::soundChordParameterId("n" + juce::String(i + 1)), 0.0f);
        check(13.0f, "0", 11, "C4 lit");
        setPlain(synth, type, 0.0f);
        panel.frameNow();
    }

    ARP_TEST_APART void strum(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = coolsynth::parameters::v3;
        beginTest("Strum's value: one decimal under 100 ms, whole ms from 100, so it keeps to 8 characters");
        auto* knob = dynamic_cast<coolsynth::controls::Knob*>(panel.board().map().find("chord.strum"));
        expect(knob != nullptr, "chord.strum");
        if (knob == nullptr)
            return;
        for (const auto& [plain, whole, printed] : { std::tuple { -200.0f, "-200.0 ms", "-200 ms" }, std::tuple { 150.0f, "150.0 ms", "150 ms" },
                                                     std::tuple { 99.5f, "99.5 ms", "99.5 ms" }, std::tuple { -35.5f, "-35.5 ms", "-35.5 ms" } })
        {
            setPlain(synth, pv::soundChordParameterId("strum"), plain);
            panel.frameNow();
            expectEquals(knob->valueText(), juce::String(whole), "the whole value kept");
            expectEquals(knob->shownValue(), juce::String(printed));
            expect(knob->shownValue().length() <= 8, knob->shownValue());
        }
        setPlain(synth, pv::soundChordParameterId("strum"), 0.0f);
        panel.frameNow();
    }

    ARP_TEST_APART void zones(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = coolsynth::parameters::v3;
        beginTest("The zone lines: none in Stack; in Split A to the split and B from it, 2 short of the split note's left, in the 7 under the keys");
        auto& board = panel.board();
        auto* row = dynamic_cast<coolsynth::panel::KeysRow*>(board.map().find("keysRow"));
        auto* zoneLines = board.map().find("keys.zones");
        expect(row != nullptr && zoneLines != nullptr, "keysRow and keys.zones in the map");
        if (row == nullptr || zoneLines == nullptr)
            return;
        setPlain(synth, pv::partModeParameterId, 0.0f);
        panel.frameNow();
        expect(row->zoneLines().empty() && ! zoneLines->isVisible(), "Stack: none");
        expect(valueOfName(board, "keys.zones").contains("Split off"), valueOfName(board, "keys.zones"));
        setPlain(synth, pv::partModeParameterId, 1.0f);
        panel.frameNow();
        const auto lines = row->zoneLines();
        expect(zoneLines->isVisible(), "Split: shown");
        expectEquals(static_cast<int>(lines.size()), 2);
        expectEquals(row->splitNote(), 60, "the split note: layer B's lowest key, C4");
        expect(valueOfName(board, "keys.zones").contains("A C-1 to B3, B C4 to G9; split at C4"), valueOfName(board, "keys.zones"));
        const float split = row->keyLeft(60);
        logMessage("the split at x " + juce::String(split, 2) + " in the row (the drawing's 613.75)");
        expect(std::abs(split - 613.75f) < 1.0f, "C4's left within 1 of the drawing's 613.75: " + juce::String(split, 2));
        if (lines.size() == 2)
        {
            expectEquals(lines[0].letter, juce::String("A"));
            expectEquals(lines[0].letterX, 108.0f, "A's letter at the keys' ground's left");
            expect(std::abs(lines[0].right - (split - 2.0f)) < 0.01f, "A's line ends 2 before the split");
            expectEquals(lines[1].letter, juce::String("B"));
            expect(std::abs(lines[1].letterX - (split + 2.0f)) < 0.01f, "B's letter 2 after the split");
            expectEquals(lines[1].right, 1264.0f, "B's line to the ground's right");
        }
        const auto foot = zoneLines->getBounds();
        expectEquals(foot.toString(), juce::Rectangle<int>(108, 56, 1156, 7).toString(), "the 7 under the keys");
        // a layer's own range: B from C5 moves the split
        setPlain(synth, pv::mixParameterId(pv::Part::b, "keyLow"), 72.0f);
        panel.frameNow();
        expectEquals(row->splitNote(), 72);
        expect(valueOfName(board, "keys.zones").contains("split at C5"), valueOfName(board, "keys.zones"));
        setPlain(synth, pv::mixParameterId(pv::Part::b, "keyLow"), 60.0f);
        setPlain(synth, pv::partModeParameterId, 0.0f);
        panel.frameNow();
    }
};

static PanelChordLaneTests panelChordLaneTests;

/* 0.10.2 (D504): the pattern screen follows the arp through the processor. A chord held on Supersaw with the sound's
   arp on (Up over 2 octaves): after every frame the screen draws the notes the engine's record holds, in press order,
   and lights the step whose notes hold the newest voice's key (the scope's note in the same record); the keys let go,
   C E G again with no step. The processor and editor on the heap (MSVC Debug frames). */
class PanelArpFollowTests final : public juce::UnitTest
{
public:
    PanelArpFollowTests() : juce::UnitTest("Panel (0.10.2): the pattern screen follows the arp", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A chord held, the sound's arp on: the screen's notes the record's, the step lit holds the note the engine just started");
        namespace ids = coolsynth::parameters::ids;
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                synth->setCurrentProgram(i);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        if (! synth->getViewState().playOpen) // 0.25.0 (D604): the lanes are the Play view's (the lid closed's before)
            (void) panel->clickForMcp("view.play");
        auto& state = synth->getValueTreeState();
        const auto setPlain = [&state](const char* layerAId, float plain)
        {
            if (auto* p = state.getParameter(ids::arpOfLayer(ids::soundArp, layerAId)))
                p->setValueNotifyingHost(p->convertTo0to1(plain));
        };
        setPlain(ids::arpEnabled, 1.0f);
        setPlain(ids::arpPattern, 0.0f); // Up
        setPlain(ids::arpOctaveRange, 2.0f);
        setPlain(ids::arpRhythm, 0.0f);
        setPlain(ids::arpRateDivision, 3.0f); // 1/16
        panel->frameNow();
        auto& board = panel->board();
        auto& box = board.arpBox();
        auto& screen = box.patternScreen();
        synth->prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buffer(2, 256);
        board.setShowingForTesting(true);
        double now = 300.0;
        const auto frame = [&](const std::vector<int>& on, const std::vector<int>& off)
        {
            for (int b = 0; b < 3; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                {
                    for (const int note : on)
                        midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                    for (const int note : off)
                        midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
                }
                buffer.clear();
                synth->processBlock(buffer, midi);
            }
            board.frame(now += 1.0 / 60.0);
        };
        for (int i = 0; i < 5; ++i)
            frame({}, {});
        expect(screen.pattern().example && screen.position() < 0, "nothing held: C E G, no step: " + screen.says());
        const std::vector<int> chord { 64, 60, 67 }; // pressed E, C, G
        frame(chord, {});
        // The scope's note is the newest voice's once two cycles of it are written (SoundUnit::finishLive), a frame or so
        // after the step starts: each step is judged on its last frame, the lit step's notes against the newest voice's
        // key then.
        int checked = 0, lit = 0, notesSame = 0, frames = 0, lastSteps = -1, scopeNote = -1;
        std::vector<int> litNotes;
        juce::String firstWrong, litWords;
        const auto judge = [&]
        {
            if (lastSteps <= 0 || scopeNote < 0)
                return;
            ++checked;
            const bool holds = std::find(litNotes.begin(), litNotes.end(), scopeNote) != litNotes.end();
            lit += holds ? 1 : 0;
            if (! holds && firstWrong.isEmpty())
                firstWrong = "steps " + juce::String(lastSteps) + ", the newest voice's key " + juce::String(scopeNote) + ": " + litWords;
        };
        for (int i = 0; i < 200; ++i)
        {
            frame({}, {});
            const auto& record = board.liveForTesting();
            const auto& arp = record.arps[static_cast<std::size_t>(box.followedLayer())];
            if (arp.on == 0 || arp.noteCount == 0)
                continue;
            ++frames;
            std::vector<int> held;
            for (int k = 0; k < arp.noteCount; ++k)
                held.push_back(arp.notes[static_cast<std::size_t>(k)]);
            notesSame += screen.notesHeld() == held ? 1 : 0;
            if (arp.steps != lastSteps)
            {
                judge(); // the step before, on its last frame
                const int slot = screen.position();
                litNotes = slot >= 0 && slot < static_cast<int>(screen.pattern().steps.size()) ? screen.pattern().steps[static_cast<std::size_t>(slot)].notes : std::vector<int> {};
                litWords = screen.says();
                lastSteps = arp.steps;
            }
            scopeNote = record.scope.who != 0 ? static_cast<int>(record.scope.note) : -1;
        }
        logMessage("over " + juce::String(frames) + " frames with the record's notes: the screen's notes the record's in " + juce::String(notesSame) + "; " + juce::String(checked)
                   + " steps started, the step lit holding the newest voice's key in " + juce::String(lit) + "; now: " + screen.says());
        expect(frames > 150, "the arp's record arrives");
        expectEquals(notesSame, frames, "the screen's notes the record's");
        expect(screen.notesHeld() == chord, "in press order: E C G");
        expectEquals(box.followedLayer(), 0, "the sound's arp: layer A's record, the layer in view");
        expect(checked >= 12, "a dozen steps or more checked: " + juce::String(checked));
        expectEquals(lit, checked, "the step lit holds the note the engine played: " + firstWrong);
        expect(screen.says().contains("notes held") && screen.says().contains("playing"), screen.says());
        const auto read = panel->describeForMcp();
        expect(read.contains("notes held") && read.contains("playing"), "read_screen: the notes held and the step playing");

        beginTest("The keys let go: C E G again, no step");
        frame({}, chord);
        for (int i = 0; i < 5; ++i)
            frame({}, {});
        expect(screen.pattern().example && screen.position() < 0, "after the keys: " + screen.says());
        board.setShowingForTesting(false);
        synth->releaseResources();
        while (synth->undo())
            ;
        editor.reset();
    }
};

static PanelArpFollowTests panelArpFollowTests;
