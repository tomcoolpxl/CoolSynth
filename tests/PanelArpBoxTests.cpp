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

    /** The Arp knobs pale unless Arp and Euclid are both on: Offset and the two loops. */
    bool loopPart(const juce::String& name)
    {
        return name == "arp.rotation" || name == "arp.steps" || name == "arp.pulses" || name == "arp.noteSteps" || name == "arp.notePulses";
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

    bool shownOn(const juce::Component* c, const juce::Component* topmost)
    {
        for (; c != nullptr && c != topmost; c = c->getParentComponent())
            if (! c->isVisible())
                return false;
        return c == topmost;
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
        beginTest("The lanes (0.32.0): two rows, the Arp 1000 alone, the Voices 432 and the Chord 293 under it, 10 apart");
        auto o = arpbox::open();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        placed(*o->panel, *o->synth);
        names(*o->panel);
        bound(*o->panel, *o->synth);
        switches(*o->panel, *o->synth);
        learn(*o->panel, *o->synth);
        pale(*o->panel, *o->synth);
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

    void near(juce::Point<float> got, juce::Point<float> want, const juce::String& what)
    {
        expect(got.getDistanceFrom(want) < 0.01f, what + " at " + got.toString() + ", wanted " + want.toString());
    }

    ARP_TEST_APART void placed(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        auto& board = panel.board();
        auto& box = board.arpBox();
        expect(box.isVisible(), "shown with the Play view");
        // the lanes 10 under the pinned row (361 since 0.33.0's title bar took the navigation), from the left line 20 to
        // the right one 1260, both rows 218 high (0.33.0: rows of 104, the cards 9 down)
        const float top = 361.0f, left = 20.0f;
        expectEquals(box.getBounds().toString(), juce::Rectangle<int>(20, 361, 1240, 218).toString(), "the box: the lanes' left to the right line, both rows");
        // 0.32.0 (D647): the Arp alone on the first row, 1000 wide (its Plays switch and its side column); the second row the
        // Voices 432 (no A | B) and 10 after it the Chord 293 (its side column)
        namespace cl = coolsynth::panel::closedLid;
        expectEquals(box.arpLane().toString(), juce::Rectangle<float>(0.0f, 0.0f, cl::arpWidth, 104.0f).toString(), "the Arp lane 1000 by 104");
        expectEquals(box.voicesLane().toString(), juce::Rectangle<float>(0.0f, 114.0f, cl::voicesWidth, 104.0f).toString(), "the Voices lane 432 wide, 10 under the first row");
        expectEquals(box.chordLane().toString(), juce::Rectangle<float>(cl::voicesWidth + 10.0f, 114.0f, cl::chordWidth, 104.0f).toString(),
                     "the Chord lane 293 wide, 10 after the Voices'");
        expectEquals(box.arpCard().toString(), juce::Rectangle<float>(28.0f, 9.0f, cl::arpWidth - 34.0f, 85.0f).toString(), "the Arp card 966 by 85, 28 in");
        expectEquals(box.voicesCard().toString(), juce::Rectangle<float>(28.0f, 123.0f, cl::voicesWidth - 34.0f, 85.0f).toString(), "the Voices card 398 by 85");
        expectEquals(box.chordCard().toString(), juce::Rectangle<float>(cl::voicesWidth + 38.0f, 123.0f, cl::chordWidth - 34.0f, 85.0f).toString(), "the Chord card 259 by 85");
        // only the lanes take the mouse
        expect(box.hitTest(400, 50) && box.hitTest(990, 50) && box.hitTest(300, 150) && box.hitTest(600, 150) && ! box.hitTest(1100, 50)
                   && ! box.hitTest(437, 150) && ! box.hitTest(800, 150) && ! box.hitTest(1230, 150),
               "the lanes, not the gaps nor the ground right of them");

        // the Arp's knobs on his x, 74 right for the Plays switch (0.32.0; 36 for 0.31.0's Layers), their middles 27 under
        // the card's top
        const std::array<float, 11> arpX { 221.0f, 275.0f, 329.0f, 383.0f, 437.0f, 491.0f, 545.0f, 704.0f, 758.0f, 848.0f, 902.0f };
        const juce::Point<float> chordAt { box.chordCard().getX(), box.chordCard().getY() };
        const auto knobOf = [&board](const char* what) { return dynamic_cast<Knob*>(board.map().find(what)); };
        setPlain(synth, ids::arpEnabled, 1.0f);
        panel.frameNow();
        for (std::size_t i = 0; i < arpbox::arpNames().size(); ++i)
            if (auto* k = knobOf(arpbox::arpNames()[i].first))
            {
                near(board.getLocalPoint(k, k->centre()), { left + 28.0f + arpX[i], top + 9.0f + 27.0f }, arpbox::arpNames()[i].first);
                expect(arpbox::shownOn(k, &board), juce::String(arpbox::arpNames()[i].first) + " shown");
            }
            else
                expect(false, juce::String(arpbox::arpNames()[i].first) + " is a knob");
        // Chord and Strum at the card's 141 and 195 (0.32.0: the card in the second row)
        for (const auto& [what, x] : { std::pair<const char*, float> { "chord.type", 141.0f }, std::pair<const char*, float> { "chord.strum", 195.0f } })
            if (auto* k = knobOf(what))
                near(board.getLocalPoint(k, k->centre()), { left + chordAt.x + x, top + chordAt.y + 27.0f }, what);
        // the Voices' seven from the card's 34, 54 apart (0.32.0: its A | B went; 120 before)
        const std::array<const char*, 7> voicesNames { "closed.voices.mode", "closed.voices.voices", "closed.voices.glide", "closed.voices.bend",
                                                       "closed.voices.accent", "closed.voices.threshold", "closed.voices.slide" };
        for (std::size_t i = 0; i < voicesNames.size(); ++i)
            if (auto* k = knobOf(voicesNames[i]))
                near(board.getLocalPoint(k, k->centre()), { left + 28.0f + 34.0f + 54.0f * static_cast<float>(i), top + 123.0f + 27.0f }, voicesNames[i]);
            else
                expect(false, juce::String(voicesNames[i]) + " is a knob");

        // the upright switches: a room 44 wide on his x, the pill 14 by 38, its middle 8 under the knobs' middle (0.31.0,
        // the designer's point 1: the knobs' middle before)
        const auto pillAt = [&](const char* what, float cardX, float cardY, float x, int roomW = 44)
        {
            auto* b = dynamic_cast<CapButton*>(board.map().find(what));
            expect(b != nullptr, juce::String(what) + " is a switch");
            if (b == nullptr)
                return;
            expectEquals(b->getBounds().toString(), juce::Rectangle<int>(juce::roundToInt(cardX + x - static_cast<float>(roomW) * 0.5f), juce::roundToInt(cardY + 5.0f), roomW, 70).toString(), juce::String(what) + "'s room");
            const auto pill = box.pillTrack(*b);
            expect(std::abs(pill.getWidth() - 14.0f) < 0.01f && std::abs(pill.getHeight() - 38.0f) < 0.01f, juce::String(what) + "'s pill 14 by 38: " + pill.toString());
            expect(std::abs(pill.getCentreY() - (cardY + 35.0f)) < 0.01f, juce::String(what) + "'s pill 8 under the knobs' middle: " + pill.toString());
            expect(b->getBounds().toFloat().contains(pill), juce::String(what) + "'s pill in its room");
        };
        pillAt("arp.on", 28.0f, 9.0f, 27.0f);
        pillAt("arp.latch", 28.0f, 9.0f, 149.0f); // 0.32.0: Hold's room its whole 44 again, 74 on for the Plays switch
        pillAt("arp.rhythm", 28.0f, 9.0f, 617.0f);
        pillAt("chord.on", chordAt.x, chordAt.y, 27.0f);
        expect(board.map().find("closed.voices.arp") == nullptr, "the Voices' Arp switch gone (0.31.0)");
        // 0.32.0 (the owner's pick A of 22 December): the layers the arp plays a three-stop Plays switch, the EG card's
        // Target, its pill 14 by 38 on the line of the Arp's and Hold's pills; A, B and A+B its stops, top to bottom, each
        // a band across the pill and its word
        const auto plays = box.playsTrack();
        expect(std::abs(plays.getWidth() - 14.0f) < 0.01f && std::abs(plays.getHeight() - 38.0f) < 0.01f, "the Plays pill 14 by 38: " + plays.toString());
        expect(std::abs(plays.getCentreY() - (9.0f + 35.0f)) < 0.01f, "the Plays pill on the Arp's pills' line: " + plays.toString());
        if (auto* on = dynamic_cast<CapButton*>(board.map().find("arp.on")); on != nullptr)
            expect(plays.getX() > static_cast<float>(on->getRight()) - 0.5f, "the Plays switch after the Arp switch's room");
        if (auto* hold = board.map().find("arp.latch"); hold != nullptr)
            expect(box.playsWordsRight() < static_cast<float>(hold->getX()) + 0.5f, "its words before Hold's room");
        const char* const layerNames[] { "arp.layers.a", "arp.layers.b", "arp.layers.ab" };
        int lastBottom = -1;
        for (int i = 0; i < 3; ++i)
            if (auto* b = board.map().find(layerNames[i]))
            {
                const auto stop = b->getBounds();
                expect(stop.toFloat().getX() <= plays.getX() && stop.toFloat().getRight() >= box.playsWordsRight(), juce::String(layerNames[i]) + " across the pill and its word: " + stop.toString());
                expect(stop.getY() >= lastBottom - 1, juce::String(layerNames[i]) + " under the stop before: " + stop.toString());
                expect(stop.toFloat().getCentreY() > plays.getY() - 4.0f && stop.toFloat().getCentreY() < plays.getBottom() + 4.0f, juce::String(layerNames[i]) + " on the pill's height");
                lastBottom = stop.getBottom();
            }
            else
                expect(false, juce::String(layerNames[i]) + " in the map");

        // the separators' hair lines: the Arp's four and the Chord's (0.32.0: the Voices' went with its A | B); 0.31.0 (the
        // designer's point 2): each 68 long, from the card's 9 to the foot of the values at 77 (56 before)
        const auto lines = box.separators();
        expectEquals(static_cast<int>(lines.size()), 5, "five hair lines");
        if (lines.size() == 5)
        {
            const std::array<float, 4> arpLines { 183.5f, 582.5f, 651.5f, 795.5f };
            for (std::size_t i = 0; i < 4; ++i)
                expectEquals(lines[i].toString(), juce::Rectangle<float>(28.0f + arpLines[i] - 0.5f, 18.0f, 1.0f, 68.0f).toString(), "the Arp's line " + juce::String(static_cast<int>(i) + 1));
            expectEquals(lines[4].toString(), juce::Rectangle<float>(chordAt.x + 61.0f, chordAt.y + 9.0f, 1.0f, 68.0f).toString(), "the Chord's line, Learn in its room");
        }
        // the upright captions in the loops' separators: 11 by 69 from the card's y 8
        expectEquals(box.captionArea(0).toString(), juce::Rectangle<float>(28.0f + 667.0f, 17.0f, 11.0f, 69.0f).toString(), "\"Trigger loop\" at 667");
        expectEquals(box.captionArea(1).toString(), juce::Rectangle<float>(28.0f + 811.0f, 17.0f, 11.0f, 69.0f).toString(), "\"Note loop\" at 811");
        // Learn: its lamp 22 round in a column 34 wide at the card's (77, 16); the line from it to the Chord knob
        expectEquals(box.learnLamp().toString(), juce::Rectangle<float>(chordAt.x + 83.0f, chordAt.y + 16.0f, 22.0f, 22.0f).toString(), "Learn's lamp");
        expectEquals(box.learnLine().toString(), juce::Rectangle<float>(chordAt.x + 105.0f, chordAt.y + 27.0f, 19.0f, 1.0f).toString(), "the line from 105 to 124 at the knobs' middle");
        if (auto* chord = knobOf("chord.type"))
        {
            const float knobMiddle = board.getLocalPoint(chord, chord->centre()).x - left;
            expect(box.learnLine().getRight() < knobMiddle && box.learnLine().getRight() > knobMiddle - 22.0f, "the line ends at the Chord knob's ring");
        }
        // 0.32.0: the Voices card's A | B went (it shows the layer picked in the navigation row)
        expect(board.map().find("closed.voices.layerA") == nullptr && board.map().find("closed.voices.layerB") == nullptr, "the Voices' A | B gone");
        // 0.32.0: the Arp's and the Chord's side columns, 21 wide at their cards' right
        for (const auto& [what, card] : { std::pair { "arp.more", box.arpCard() }, std::pair { "chord.more", box.chordCard() } })
            if (auto* c = board.map().find(what))
            {
                const auto area = c->getBounds();
                expect(std::abs(static_cast<float>(area.getRight()) - card.getRight()) <= 1.0f && area.getWidth() <= 22 && area.getWidth() >= 21,
                       juce::String(what) + ": its card's last 21: " + area.toString() + " in " + card.toString());
            }
            else
                expect(false, juce::String(what) + " in the map");

        // D604; 0.32.0 (D647): Play and Editor a pair, exactly one on: the Editor hides the lanes, Play shows them again
        expect(panel.clickForMcp("view.editor").startsWith("Clicked"));
        panel.frameNow();
        expect(! box.isVisible(), "the Editor shown: the lanes go");
        expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        panel.frameNow();
        expect(box.isVisible(), "and come back with Play");
    }

    ARP_TEST_APART void names(PanelEditor& panel)
    {
        beginTest("The MCP's names (0.29.0): the kept, the new, the gone");
        auto& map = panel.board().map();
        for (const char* kept : { "arp.on", "arp.latch", "arp.rate", "arp.pattern", "arp.octaves", "arp.gate", "arp.swing", "arp.chance", "arp.rotation",
                                  "arp.rhythm", "arp.steps", "arp.pulses", "arp.noteSteps", "arp.notePulses", "chord.type", "chord.strum", "chord.learn",
                                  "chord.on", "arp.layers.a", "arp.layers.b", "arp.layers.ab", "closed.voices.mode", "closed.voices.slide",
                                  "lane.arp", "lane.chord", "lane.voices", "play.arp",
                                  // 0.32.0 (D647): new parts under names that were gone before: the side columns' arrows, the wide Chord's keys
                                  "arp.more", "chord.more", "chord.less", "chord.keys" })
            expect(map.find(kept) != nullptr, juce::String(kept) + " in the map");
        // 0.32.0: the Voices' A | B gone (the layer picked in the navigation row)
        for (const char* gone : { "arp.ratchet", "arp.ratchetChance", "arp.accentEvery", "arp.accent", "arp.newPatterns", "tab.ownArp", "arp.screen",
                                  "lane.sounds", "closed.arp.grow", "closed.arp.shrink", "closed.arp.more", "closed.voices.arp", "closed.voices.layerA",
                                  "closed.voices.layerB" })
            expect(map.find(gone) == nullptr, juce::String(gone) + " gone");
        expect(dynamic_cast<CapButton*>(map.find("arp.rhythm")) != nullptr, "Euclid a switch, no more a knob");
        expect(dynamic_cast<CapButton*>(map.find("chord.learn")) != nullptr, "Learn a switch");
    }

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
        // WP11's words, the place then the setting's whole name
        if (auto* rate = dynamic_cast<Knob*>(map.find("arp.rate")))
            expect(rate->hint().startsWith("Arp" + arpbox::dot + "Div: "), rate->hint());
        if (auto* steps = dynamic_cast<Knob*>(map.find("arp.steps")))
            expect(steps->hint().startsWith("Arp" + arpbox::dot + "Trigger loop Length: "), steps->hint());
        if (auto* chord = dynamic_cast<Knob*>(map.find("chord.type")))
            expect(chord->hint().startsWith("Chord: "), chord->hint());
        // the loops' read_screen words name the loop, the printed name after
        expect(arpbox::wordsOf(panel.board(), "arp.noteSteps").startsWith("knob, Note loop Length (printed Length) = "), arpbox::wordsOf(panel.board(), "arp.noteSteps"));
        expect(arpbox::wordsOf(panel.board(), "arp.pulses").startsWith("knob, Trigger loop Triggers (printed Triggers) = "), arpbox::wordsOf(panel.board(), "arp.pulses"));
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
        const auto& dot = arpbox::dot;
        setPlain(synth, ids::arpEnabled, 0.0f);
        panel.frameNow();
        expect(! on->isLit() && ! cap->isLit() && ! coolsynth::panel::arpIsOn(synth), "off: both unlit");
        expectEquals(cap->getHelpText(), "Arp: off" + dot + "click: on");
        expectEquals(on->getHelpText(), "Arp: off" + dot + "click: on");
        expectEquals(coolsynth::panel::arpSwitchWords(synth), "Arp: off" + dot + "click: on");
        for (const char* what : { "play.arp", "arp.on" })
        {
            expect(panel.clickForMcp(what).startsWith("Clicked"), what);
            panel.frameNow();
            expect(arpbox::onOf(synth, ids::arpEnabled), juce::String(what) + " switched the arp on");
            expect(on->isLit() && cap->isLit(), juce::String(what) + ": both lit");
            expectEquals(cap->getHelpText(), "Arp: on" + dot + "click: off");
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
            expectEquals(b->getHelpText(), "Arp" + dot + name + ": " + (was ? "on" + dot + "click: off" : "off" + dot + "click: on"));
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
        const auto& dot = arpbox::dot;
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
        expectEquals(learnCap->getHelpText(), juce::String("Learn works on Custom 1, 2 and 3 only, with Chord on"));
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
        expectEquals(learnCap->getHelpText(), "Chord" + dot + "Learn: off" + dot + "click: listen for a chord into Custom 1");
        expect(! box.lampLit(), "ready: the lamp dark");
        // a click: listening, one undo step
        expect(panel.clickForMcp("chord.learn").startsWith("Clicked"));
        panel.frameNow();
        expect(arpbox::onOf(synth, learnId) && box.learnState() == ArpBox::Learn::listening, "listening");
        expect(readLine().contains("Learn: listening"), readLine());
        expectEquals(learnCap->getHelpText(), "Chord" + dot + "Learn: play a chord, it goes into Custom 1" + dot + "click: cancel");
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

    ARP_TEST_APART void pale(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        beginTest("Pale while they do nothing: every Arp part but its switch while the arp is off; Offset, the loops and their captions unless Euclid is on too");
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto& map = board.map();
        const auto knob = [&map](const char* what) { return dynamic_cast<Knob*>(map.find(what)); };
        const bool onWas = arpbox::onOf(synth, ids::arpEnabled), euclidWas = arpbox::onOf(synth, ids::arpRhythm);

        setPlain(synth, ids::arpEnabled, 0.0f);
        setPlain(synth, ids::arpRhythm, 1.0f);
        panel.frameNow();
        expect(! box.arpOnShown() && ! box.loopsShown(), "the arp off: no loops");
        for (const auto& [what, id] : arpbox::arpNames())
            if (auto* k = knob(what))
                expect(k->idle(), juce::String(what) + " pale with the arp off: " + k->hint());
        for (const char* what : { "arp.latch", "arp.rhythm" })
        {
            expect(arpbox::wordsOf(board, what).endsWith("(idle: arp off, turn on Arp)"), arpbox::wordsOf(board, what));
            if (auto* b = map.find(what))
                expect(b->getHelpText().endsWith(arpbox::dot + "idle: arp off, turn on Arp"), b->getHelpText());
        }
        expect(! arpbox::wordsOf(board, "arp.on").contains("idle"), "the Arp switch never pale");
        if (auto* k = knob("chord.type"))
            expect(! k->idleWords().contains("arp"), "chord.type is the chord's, not the arp's: " + k->idleWords());
        expect(arpbox::wordsOf(board, "lane.arp").endsWith("pale: the arp is off"), arpbox::wordsOf(board, "lane.arp"));

        setPlain(synth, ids::arpEnabled, 1.0f);
        setPlain(synth, ids::arpRhythm, 0.0f);
        panel.frameNow();
        expect(box.arpOnShown() && ! box.loopsShown(), "Euclid off: the loops pale");
        for (const auto& [what, id] : arpbox::arpNames())
            if (auto* k = knob(what))
                expect(k->idle() == arpbox::loopPart(what), juce::String(what) + (arpbox::loopPart(what) ? " pale" : " plays") + " with Euclid off: " + k->hint());
        expect(! arpbox::wordsOf(board, "arp.latch").contains("idle") && ! arpbox::wordsOf(board, "arp.rhythm").contains("idle"), "Hold and Euclid play with the arp on");

        setPlain(synth, ids::arpRhythm, 1.0f);
        panel.frameNow();
        expect(box.loopsShown(), "Arp and Euclid on: the loops play");
        for (const auto& [what, id] : arpbox::arpNames())
            if (auto* k = knob(what))
                expect(! k->idle(), juce::String(what) + " plays with Euclid on: " + k->hint());
        setPlain(synth, ids::arpRhythm, euclidWas ? 1.0f : 0.0f);
        setPlain(synth, ids::arpEnabled, onWas ? 1.0f : 0.0f);
        panel.frameNow();
    }

    ARP_TEST_APART void voices(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        namespace pv = arpbox::pv;
        beginTest("The Voices lane: its seven knobs of the layer picked in the navigation row (0.32.0: no A | B of its own; 0.31.0: no Arp switch)");
        auto& board = panel.board();
        auto& box = board.arpBox();
        auto& map = board.map();
        synth.getInterfaceModel().setLoadLayer(0);
        panel.frameNow();
        expectEquals(box.voicesLayer(), 0, "layer A, the layer picked");
        expect(! box.voicesSays().contains("Arp"), box.voicesSays());
        expect(map.find("closed.voices.layerA") == nullptr && map.find("closed.voices.layerB") == nullptr, "no A | B of its own (0.32.0)");

        // B picked: the lane's knobs follow it
        synth.getInterfaceModel().setLoadLayer(1);
        panel.frameNow();
        expectEquals(box.voicesLayer(), 1, "B shown");
        if (auto* mode = dynamic_cast<Knob*>(map.find("closed.voices.mode")); mode != nullptr && mode->parameter() != nullptr)
            expectEquals(mode->parameter()->getParameterID(), pv::playParameterId(pv::Part::b, "mode"), "Mode of layer B");
        expect(arpbox::wordsOf(board, "lane.voices").startsWith("lane, Voices" + arpbox::dot + "Layer B"), arpbox::wordsOf(board, "lane.voices"));
        synth.getInterfaceModel().setLoadLayer(0);
        panel.frameNow();
        expectEquals(box.voicesLayer(), 0);
        expectEquals(static_cast<int>(box.voicesKnobs().size()), ArpBox::voicesKnobCount);
        expect(arpbox::wordsOf(board, "lane.voices").startsWith("lane, Voices" + arpbox::dot + "Layer A"), arpbox::wordsOf(board, "lane.voices"));
        (void) ids::arpLayers;
    }

    ARP_TEST_APART void layers(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        beginTest("The arp's Layers (0.31.0, D640): A, B and A+B beside the Arp switch, one lit, a click one undo step; pale with the arp off");
        auto& board = panel.board();
        auto& map = board.map();
        const auto& dot = arpbox::dot;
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
        expectEquals(buttons[0]->getHelpText(), "Arp" + dot + "Layers A: click: the arp plays A");
        expectEquals(buttons[2]->getHelpText(), "Arp" + dot + "Layers A+B: chosen");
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
        beginTest("Play shown, the Editor hidden (0.29.0): 685 high, 599 with Controls hidden, 623 with the keys hidden, 537 with both; the Editor 994 (0.32.0)");
        auto& board = panel.board();
        auto& view = synth.getViewState();
        auto& box = board.arpBox();
        view.keysFolded = false;
        view.macrosOpen = true;
        view.playOpen = true;
        view.lidOpen = false;
        board.viewChanged();
        panel.frameNow();
        // 279 (the strip and the bar), the pinned row 86, the lanes 214 (10 and two rows of 97 with 10 between), the hint
        // line 12 and 26, the keys 68
        expectEquals(board.getHeight(), 685, "Controls, Play and Keys shown, the Editor hidden");
        expectEquals(box.getY(), 361, "the lanes 10 under the pinned row");
        expectEquals(box.getHeight(), 218, "two rows of 104, 10 apart (0.33.0)");
        expectEquals(board.hintLine().getY(), 591, "the hint line 12 under the lanes");
        insideSections(panel, "Play shown");

        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.getHeight(), 599, "Controls hidden");
        expectEquals(box.getY(), 275, "the lanes 10 under the bar");
        expectEquals(board.hintLine().getY(), 505, "the hint line 12 under the lanes, from 289 to 493");
        board.toggleKeys();
        panel.frameNow();
        expectEquals(board.getHeight(), 537, "and the keys hidden: Play alone");
        board.toggleKeys();
        panel.frameNow();
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        board.toggleKeys();
        panel.frameNow();
        expectEquals(board.getHeight(), 623, "the keys hidden, Controls shown");
        board.toggleKeys();
        panel.frameNow();

        // 0.32.0 (D647): Play and Editor one pair, exactly one on; "all four" (1208) and Controls hidden with both (1122) went
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
        expect(view.lidOpen && ! view.playOpen && view.macrosOpen, "the Editor shown, Play off, Controls kept");
        expectEquals(board.getHeight(), 994, "the Editor with Controls and Keys");
        expect(! box.isVisible(), "the lanes go with Play");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(board.getHeight(), 908, "Controls hidden, the Editor shown");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        expect(panel.clickForMcp("view.play").startsWith("Clicked"));
        panel.frameNow();
        expect(view.playOpen && ! view.lidOpen, "Play again, the Editor off");
        expectEquals(board.getHeight(), 685, "the Play view again");
        expect(box.isVisible() && box.getY() == 361, "the lanes under the pinned row again: " + box.getBounds().toString());

        beginTest("The regions with Play shown and the Editor hidden: the Voices lane's controls in the Arp's region");
        juce::StringArray regionNames;
        for (const auto& r : board.regions())
            regionNames.add(r.name);
        expectEquals(regionNames.joinIntoString(", "), juce::String("Top bar, Picture, Global, Pinned, Arp, Chord, Keys"));
    }

    /** Every name of the lanes and the cap inside its section's bounds and in view. */
    void insideSections(PanelEditor& panel, const juce::String& state)
    {
        auto& board = panel.board();
        for (const char* what : { "play.arp", "arp.on", "arp.latch", "arp.rhythm", "lane.arp", "lane.chord", "lane.voices", "arp.rate", "arp.pattern",
                                  "arp.octaves", "arp.gate", "arp.swing", "arp.chance", "arp.rotation", "arp.steps", "arp.pulses", "arp.noteSteps",
                                  "arp.notePulses", "chord.type", "chord.strum", "chord.learn", "chord.on", "arp.layers.a", "arp.layers.b", "arp.layers.ab",
                                  "arp.more", "chord.more", "closed.voices.mode", "closed.voices.slide" })
        {
            auto* c = board.map().find(what);
            expect(c != nullptr, juce::String(what) + " in the map");
            if (c == nullptr)
                continue;
            if (! arpbox::shownOn(c, &board))
            {
                expect(false, state + ": " + what + " not shown");
                continue;
            }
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
        strum(*o->panel, *o->synth);
        shortValues(*o->panel, *o->synth);
        zones(*o->panel, *o->synth);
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
        const auto& dot = arpbox::dot;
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
        expectEquals(on->getHelpText(), "Chord: off" + dot + "click: on");
        expect(arpbox::wordsOf(board, "lane.chord").endsWith("its tag grey: Chord is off"), arpbox::wordsOf(board, "lane.chord"));
        if (auto* chordKnob = dynamic_cast<arpbox::Knob*>(board.map().find("chord.type")))
        {
            expectEquals(chordKnob->valueText(), juce::String("Minor 7"), "the knob keeps its choice with the switch off");
            expect(chordKnob->idle(), "and rests, pale");
        }
        click();
        expect(onNow() && on->isLit(), "a click: on");
        expectEquals(typeNow(), 7, "the choice untouched: Minor 7");
        expectEquals(on->getHelpText(), "Chord: on" + dot + "click: off");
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

    ARP_TEST_APART void strum(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = arpbox::pv;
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

    ARP_TEST_APART void shortValues(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace ids = arpbox::ids;
        beginTest("Values over 8 letters printed short (Played, Rnd walk, Dom 7), whole on the hint line; no name or value wider than its place");
        auto& board = panel.board();
        auto& map = board.map();
        const auto check = [&](const char* name, const juce::String& whole, const juce::String& shortWord)
        {
            panel.frameNow();
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(map.find(name)))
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
        setPlain(synth, arpbox::pv::soundChordParameterId("type"), 8.0f); // Dominant 7 (0.31.0: the choices without Off)
        check("chord.type", "Dominant 7", "Dom 7");
        juce::StringArray tooWide;
        for (auto* k : board.arpBox().knobs())
        {
            const auto shownName = k->lettered.isNotEmpty() ? k->lettered : k->name;
            if (coolsynth::panel::widthOf(coolsynth::panel::Rack::knobNameFont(shownName), shownName) > 54.0f - 2.0f)
                tooWide.add(shownName);
            if (coolsynth::kit::shapedWidth(coolsynth::controls::Knob::numberFont(), k->shownValue()) > k->numberArea().getWidth() + 0.01f)
                tooWide.add(k->name + " = " + k->shownValue());
        }
        expect(tooWide.isEmpty(), "too wide: " + tooWide.joinIntoString(" | "));
        setPlain(synth, ids::arpPattern, 0.0f);
        setPlain(synth, arpbox::pv::soundChordParameterId("type"), 0.0f);
        panel.frameNow();
    }

    ARP_TEST_APART void zones(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace pv = arpbox::pv;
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
        expect(arpbox::wordsOf(board, "keys.zones").contains("Split off"), arpbox::wordsOf(board, "keys.zones"));
        setPlain(synth, pv::partModeParameterId, 1.0f);
        panel.frameNow();
        const auto lines = row->zoneLines();
        expect(zoneLines->isVisible(), "Split: shown");
        expectEquals(static_cast<int>(lines.size()), 2);
        expectEquals(row->splitNote(), 60, "the split note: layer B's lowest key, C4");
        expect(arpbox::wordsOf(board, "keys.zones").contains("A C-1 to B3, B C4 to G9; split at C4"), arpbox::wordsOf(board, "keys.zones"));
        const float split = row->keyLeft(60);
        // 0.31.0 (the designer's point 10): the keys from C0, so C4 is seven white keys further right than the drawing's
        // 613.75 from C1 (24.08 a white key)
        expect(std::abs(split - 782.33f) < 1.0f, "C4's left within 1 of 782.33: " + juce::String(split, 2));
        if (lines.size() == 2)
        {
            expectEquals(lines[0].letter, juce::String("A"));
            expectEquals(lines[0].letterX, 108.0f, "A's letter at the keys' ground's left");
            expect(std::abs(lines[0].right - (split - 2.0f)) < 0.01f, "A's line ends 2 before the split");
            expectEquals(lines[1].letter, juce::String("B"));
            expect(std::abs(lines[1].letterX - (split + 2.0f)) < 0.01f, "B's letter 2 after the split");
            expectEquals(lines[1].right, 1264.0f, "B's line to the ground's right");
        }
        expectEquals(zoneLines->getBounds().toString(), juce::Rectangle<int>(108, 56, 1156, 7).toString(), "the 7 under the keys");
        setPlain(synth, pv::mixParameterId(pv::Part::b, "keyLow"), 72.0f);
        panel.frameNow();
        expectEquals(row->splitNote(), 72);
        setPlain(synth, pv::mixParameterId(pv::Part::b, "keyLow"), 60.0f);
        setPlain(synth, pv::partModeParameterId, 0.0f);
        panel.frameNow();
    }

    static void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain) { arpbox::setPlain(synth, id, plain); }
};

static PanelChordLaneTests panelChordLaneTests;

/* The pattern screen and the chord's keys left the panel with 0.29.0; their code stays. Each made alone and drawn once,
   so it keeps compiling and drawing. */
class PanelArpScreenAloneTests final : public juce::UnitTest
{
public:
    PanelArpScreenAloneTests() : juce::UnitTest("Panel: the Arp's pattern screen and the chord's keys, alone (off the panel since 0.29.0)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        coolsynth::kit::Skin skin;
        skin.colours = coolsynth::kit::ice();
        screen(skin);
        keys(skin);
    }

private:
    ARP_TEST_APART void screen(const coolsynth::kit::Skin& skin)
    {
        beginTest("The pattern screen alone: Up over C E G, 16 steps, drawn once");
        auto shown = std::make_unique<coolsynth::panel::ArpScreen>(skin);
        shown->setBounds(0, 0, 244, 141);
        coolsynth::panel::arppattern::Settings settings;
        shown->showSettings(settings, true);
        expect(shown->arpOn(), "on");
        expectEquals(static_cast<int>(shown->pattern().steps.size()), 16, "Up over C E G, one octave: 16 steps");
        const auto image = shown->createComponentSnapshot(shown->getLocalBounds(), true, 1.0f);
        expect(image.isValid(), "drawn");
    }

    ARP_TEST_APART void keys(const coolsynth::kit::Skin& skin)
    {
        beginTest("The chord's keys alone: Major on C lights 0 4 7, drawn once");
        auto shown = std::make_unique<coolsynth::panel::ChordKeys>(skin);
        shown->setBounds(0, 0, 220, 38);
        shown->showChord(2, {}); // Major (0.31.0: the choices without Off)
        expect(shown->lit() == std::vector<int> { 0, 4, 7 }, "C E G lit");
        expectEquals(shown->whiteKeys(), 11);
        const auto image = shown->createComponentSnapshot(shown->getLocalBounds(), true, 1.0f);
        expect(image.isValid(), "drawn");
    }
};

static PanelArpScreenAloneTests panelArpScreenAloneTests;

/* The pictures of the Play view's lanes (0.29.0), beside the test program, Ice first, then -fresh: panel-0290-play-arp
   (Arp and Euclid on), -play-euclid-off (Offset and the loops pale), -play-learning (Custom 1, Learn listening, its lamp
   lit), -play-builtin (a built-in chord, Learn dimmed), -play-voices (0.31.0: no Arp switch), -play-editor (Play and the Editor
   together, the whole board). */
class PanelArpBoxSnapshotTests final : public juce::UnitTest
{
public:
    PanelArpBoxSnapshotTests() : juce::UnitTest("PanelSnapshot (0.29.0): the Play view's lanes", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            lanes(look);
            together(look);
        }
    }

private:
    void save(const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0290-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        expect(image.isValid(), name);
    }

    juce::Image shot(PanelEditor& panel, juce::Rectangle<int> area, float scale)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, scale);
    }

    ARP_TEST_APART void lanes(int look)
    {
        namespace ids = arpbox::ids;
        namespace pv = arpbox::pv;
        beginTest(juce::String("panel-0290-play-*: the lanes") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto o = arpbox::open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& box = board.arpBox();
        board.setSkin(look, true);
        board.pointAtForTesting(nullptr);
        const auto lanesArea = box.getBounds().expanded(6);
        const auto chordArea = (box.chordLane().getSmallestIntegerContainer() + box.getPosition()).expanded(6);
        const auto voicesArea = (box.voicesLane().getSmallestIntegerContainer() + box.getPosition()).expanded(6);

        arpbox::setPlain(synth, ids::arpEnabled, 1.0f);
        arpbox::setPlain(synth, ids::arpRhythm, 1.0f);
        arpbox::setPlain(synth, ids::arpOffset, -3.0f);
        arpbox::setPlain(synth, pv::soundChordParameterId("on"), 1.0f);
        arpbox::setPlain(synth, pv::soundChordParameterId("type"), 2.0f); // Major: Learn dimmed (0.31.0: no Off before it)
        save(shot(panel, lanesArea, 2.0f), "play-arp", look);
        arpbox::setPlain(synth, ids::arpRhythm, 0.0f);
        save(shot(panel, lanesArea, 2.0f), "play-euclid-off", look);
        save(shot(panel, chordArea, 3.0f), "play-builtin", look);
        arpbox::setPlain(synth, pv::soundChordParameterId("type"), 12.0f); // Custom 1
        arpbox::setPlain(synth, pv::soundChordParameterId("learn"), 1.0f);
        panel.frameNow();
        box.holdLamp(true);
        save(shot(panel, chordArea, 3.0f), "play-learning", look);
        box.holdLamp(std::nullopt);
        arpbox::setPlain(synth, pv::soundChordParameterId("learn"), 0.0f);
        save(shot(panel, voicesArea, 2.0f), "play-voices", look); // 0.31.0: no Arp switch in it
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }

    ARP_TEST_APART void together(int look)
    {
        namespace ids = arpbox::ids;
        beginTest(juce::String("panel-0290-play-editor: Play and the Editor together") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto o = arpbox::open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& view = o->synth->getViewState();
        view.lidOpen = true;
        view.showTab(0);
        board.viewChanged();
        board.setSkin(look, true);
        board.pointAtForTesting(nullptr);
        arpbox::setPlain(*o->synth, ids::arpEnabled, 1.0f);
        arpbox::setPlain(*o->synth, ids::arpRhythm, 1.0f);
        panel.frameNow();
        expectEquals(board.getHeight(), 1222, "all four views (0.33.0: the rows 7 taller each, the navigation row gone)");
        save(shot(panel, board.getLocalBounds(), 1.0f), "play-editor", look);
        board.setSkin(o->synth->panelTheme(), o->synth->panelValueMarks());
    }
};

static PanelArpBoxSnapshotTests panelArpBoxSnapshotTests;
