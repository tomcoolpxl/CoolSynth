// 0.12.2: the five fixes the owner chose (D554). The standalone app saves when the Boost moves as when a fader does; the
// Matrix lists a layer's insert effect routes under that layer's effects ("Layer A effects", the rack's words for the
// row) and only the routes to a master effect under "Master effects"; a click on the Amp EG or EG card makes it the card
// in hand; any setting moved by the host's automation or a controller ends the notice's Undo button; a layer copy
// (Copy layer, Double, an octave copy) leaves the routes to master effects as they were. One UnitTest class each,
// processors and editors on the heap (MSVC Debug frames).

#include <cmath>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/EffectRoutes.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"

namespace
{
namespace fixes0122
{
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::ui::RoutingRow;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    int macro(int oneBased) { return static_cast<int>(sv3::ModSource::macro1) + oneBased - 1; }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The editor on `sound`, prepared to play, the lid open on layer A's tab, the Macros strip closed. */
    std::unique_ptr<Opened> open(const juce::String& sound)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->prepareToPlay(48000.0, 128);
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = false;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            if (! o->synth->getViewState().lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
        }
        return o;
    }

    /** One audio block with `message` in it (or none), and the controller's moves handed to the message thread. */
    void block(SynthAudioProcessor& synth, const juce::MidiMessage* message = nullptr)
    {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        if (message != nullptr)
            midi.addEvent(*message, 0);
        buffer.clear();
        synth.processBlock(buffer, midi);
        synth.flushMappedControllerEventsSync();
    }

    /** The ink frames (kit::noteDrawn's "outline") the whole board draws, in the board's pixels; a section paints its
        cards' still parts (Section::paintStill), as KnobStatesTests' drawnOn does. */
    std::vector<juce::Rectangle<float>> outlinesOn(coolsynth::panel::Board& board)
    {
        std::vector<juce::Rectangle<float>> out;
        std::vector<coolsynth::kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            const auto at = board.getLocalPoint(&c, juce::Point<int>()).toFloat();
            list.clear();
            coolsynth::kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                    s->paintStill(g);
                else
                    c.paint(g);
            }
            coolsynth::kit::listDrawnParts(nullptr);
            for (const auto& p : list)
                if (p.kind == "outline")
                    out.push_back(p.area + at);
            for (auto* child : c.getChildren())
                visit(*child);
        };
        for (auto* child : board.getChildren())
            visit(*child);
        return out;
    }

    /** A layer's effect routes to a master effect, each as "source > setting = amount". */
    juce::StringArray masterRoutes(SynthAudioProcessor& synth, int layer)
    {
        juce::StringArray out;
        for (const auto& r : synth.getModRoutings().rows())
            if (r.layer == layer && r.kind == RoutingRow::Kind::effectRoute && r.targetTag.startsWith("F"))
                out.add(juce::String(r.source) + " > " + r.targetId + " = " + juce::String(r.amount, 4));
        return out;
    }

    /** The routes to a master effect (source and setting) held in both layers. */
    juce::StringArray inBothLayers(SynthAudioProcessor& synth)
    {
        juce::StringArray a, b, out;
        for (const auto& r : synth.getModRoutings().rows())
            if (r.kind == RoutingRow::Kind::effectRoute && r.targetTag.startsWith("F"))
                (r.layer == 0 ? a : b).add(juce::String(r.source) + " > " + r.targetId);
        for (const auto& route : a)
            if (b.contains(route))
                out.add(route);
        return out;
    }

    /** Layer `layer`'s insert slot 1 given a type when it has none; its first setting's id, "pA.i1.p1". */
    juce::String insertSetting(SynthAudioProcessor& synth, int layer)
    {
        const juce::String prefix = layer == 1 ? "pB.i1." : "pA.i1.";
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + "type")))
            if (type->getIndex() == 0)
                *type = 1;
        return prefix + "p1";
    }
}
}

/* Fix 1: the standalone app watches the four faders and the Boost, and saves when any of them moved. */
class StandaloneSavesBoostTests final : public juce::UnitTest
{
public:
    StandaloneSavesBoostTests() : juce::UnitTest("Fixes (0.12.2): the standalone app saves when the Boost moves", "CoolSynth") {}

    void runTest() override
    {
        beginTest("The settings saved on a move: the FX and Master faders and the Boost, each a setting; the app watches that list");
        namespace ids = coolsynth::parameters::ids;
        juce::StringArray watched;
        for (const char* id : ids::savedOnMove)
            watched.add(id);
        // 0.34.0 (D664): the layer faders move each layer's Layer Volume, the sound's own, which a sound brings
        expectEquals(watched.joinIntoString(", "), juce::String("volumeFx, volumeMaster, masterBoost"));
        auto synth = std::make_unique<SynthAudioProcessor>();
        for (const auto& id : watched)
            expect(synth->getValueTreeState().getParameter(id) != nullptr, id + " is a setting");
        const auto app = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("src/standalone/CoolSynthStandaloneApp.cpp").loadFileAsString();
        expect(app.contains("for (const char* id : coolsynth::parameters::ids::savedOnMove)"), "the app's timer reads the list");
        expect(! app.contains("ids::volumeMaster })"), "no list of its own that leaves the Boost out");
    }
};

/* Fix 2: a layer's insert effect routes under its own heading in the Matrix, the master effects' routes under theirs. */
class MatrixInsertRoutesHeadingTests final : public juce::UnitTest
{
public:
    MatrixInsertRoutesHeadingTests() : juce::UnitTest("Fixes (0.12.2): the Matrix lists a layer's insert routes under its effects", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        using coolsynth::panel::Matrix;
        beginTest("The headings: Layer A, Layer B, Layer A effects, Layer B effects, Master effects");
        juce::StringArray names;
        for (int g = 0; g < Matrix::groupTotal; ++g)
            names.add(Matrix::groupName(g));
        expectEquals(names.joinIntoString(", "), juce::String("Layer A, Layer B, Layer A effects, Layer B effects, Master effects"));

        beginTest("Juno Pad with an insert route in layer A: it under Layer A effects, the three master routes under Master effects");
        auto o = fixes0122::open("Juno Pad");
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        const auto insert = fixes0122::insertSetting(synth, 0);
        panel.frameNow();
        expect(synth.getModRoutings().add(0, fixes0122::macro(2), insert, 0.25f) >= 0, "an insert route added: " + insert);
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"));
        expect(panel.clickForMcp("matrix.list").startsWith("Clicked"));
        panel.frameNow();
        auto& matrix = panel.board().matrix();
        int inserts = 0, masters = 0;
        for (const auto& l : matrix.lines())
        {
            if (l.row.kind != coolsynth::ui::RoutingRow::Kind::effectRoute)
                continue;
            const bool master = l.row.targetTag.startsWith("F");
            logMessage("  " + l.source + " > " + l.row.targetName + ": group " + juce::String(l.group + 1) + " " + Matrix::groupName(l.group));
            expectEquals(l.group, master ? 4 : (l.row.layer == 1 ? 3 : 2), l.row.targetName);
            (master ? masters : inserts) += 1;
        }
        expectEquals(inserts, 1, "the insert route");
        expectEquals(masters, 3, "Juno Pad's three master routes");
        expectEquals(matrix.groupCount(2), 1, "Layer A effects' count");
        expectEquals(matrix.groupCount(4), 3, "Master effects' count");
        const auto screen = panel.describeForMcp(true);
        expect(screen.contains("03 Layer A effects, 1:") && ! screen.contains("Layer B effects, 0:") && screen.contains("Master effects, 3:") /* 0.22.0: no heading without routes */,
               screen.fromFirstOccurrenceOf("MATRIX: ", true, false).substring(0, 600));
    }
};

/* Fix 3: a click on Amp EG or EG makes it the card in hand: the controller's knobs on it, its outline. Delete leaves it. */
class EnvelopeCardInHandTests final : public juce::UnitTest
{
public:
    EnvelopeCardInHandTests() : juce::UnitTest("Fixes (0.12.2): a click on the Amp EG or EG card makes it the card in hand", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = fixes0122::open("Supersaw");
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        model.setHardwareConnected(true);
        for (const char* card : { "card.A.AMPEG", "card.A.EG" })
        {
            const bool amp = juce::String(card) == "card.A.AMPEG";
            beginTest(juce::String(amp ? "Amp EG" : "EG") + ": clicked from P1 in hand, it is the card in hand; Delete leaves it");
            expect(panel.clickForMcp("card.A.P1").startsWith("Clicked"), "P1 in hand first");
            panel.frameNow();
            expect(panel.clickForMcp(card).startsWith("Clicked"), card);
            panel.frameNow();
            const auto inHand = model.knobsCard();
            expectEquals(inHand.layer, 0, "layer A");
            expect(amp ? inHand.amp : inHand.notes, juce::String(card) + ": the model's card in hand (amp " + juce::String(inHand.amp ? 1 : 0)
                                                        + ", EG " + juce::String(inHand.notes ? 1 : 0) + ", section " + juce::String(inHand.section) + ")");
            auto* knob = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(juce::String(card) + ".knob.1"));
            expect(knob != nullptr, "its first knob");
            if (knob != nullptr)
                expect(knob->controllerMarksShown().contains("1"), "the controller's knob 1 on it: " + knob->controllerMarksShown().joinIntoString(" "));
            if (auto* p1 = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("card.A.P1.knob.1")))
                expect(! p1->controllerMarksShown().contains("1"), "no longer on P1: " + p1->controllerMarksShown().joinIntoString(" "));
            if (auto* c = board.map().find(card))
            {
                const auto cardArea = board.getLocalArea(c, c->getLocalBounds()).toFloat();
                const auto outlines = fixes0122::outlinesOn(board);
                expectEquals(static_cast<int>(outlines.size()), 1, "one ink frame on the panel");
                for (const auto& frame : outlines)
                    expect(frame.contains(cardArea.getCentre()), "the frame on " + juce::String(card) + ": " + frame.toString() + ", the card " + cardArea.toString());
            }
            const auto revision = synth.undoRevision();
            (void) panel.keyPressed(juce::KeyPress(juce::KeyPress::deleteKey));
            (void) panel.keyPressed(juce::KeyPress(juce::KeyPress::backspaceKey));
            panel.frameNow();
            // expect, not expectEquals: the revision is unsigned, and the Mac's compiler cannot choose how to print it
            expect(synth.undoRevision() == revision, "Delete and Backspace leave the envelope card alone");
            expect(board.map().find(card) != nullptr, "the card still there");
        }
    }
};

/* Fix 4: the notice's Undo button ends on any setting moved by the host's automation or a controller (no undo step). */
class UndoButtonEndsOnAnyMoveTests final : public juce::UnitTest
{
public:
    UndoButtonEndsOnAnyMoveTests() : juce::UnitTest("Fixes (0.12.2): the Undo button ends on the host's automation and a controller", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        namespace cm = coolsynth::midi;
        namespace ids = coolsynth::parameters::ids;
        auto& setup = cm::ControllerSetup::instance();
        // a learned plain setting on CC 30 (layer A's level: not on the card the test clears, whose settings go unused),
        // knob 8 (its free default Volume) on CC 31
        const juce::String plain = "pA.mix.level";
        cm::ControllerMap map;
        map.link(plain, { cm::ControlId::Kind::cc, 1, 30 }, cm::Encoding::absolute);
        map.link("macro8", { cm::ControlId::Kind::cc, 1, 31 }, cm::Encoding::absolute);
        setup.useForTesting(map);
        auto o = fixes0122::open("Supersaw");
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
        {
            setup.useForTesting({});
            return;
        }
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& hint = board.hintLine();
        juce::uint32 fake = 1000000;
        hint.clock = [&fake] { return fake; };
        auto& state = synth.getValueTreeState();
        auto* setting = state.getParameter(plain);
        auto* volume = state.getParameter(ids::volumeMaster);
        auto* boost = state.getParameter(ids::masterBoost);
        expect(setting != nullptr && volume != nullptr && boost != nullptr);
        expect(synth.knobIsFree(7), "knob 8 free, on its default Volume");
        if (setting == nullptr || volume == nullptr || boost == nullptr)
        {
            setup.useForTesting({});
            return;
        }
        const auto clearCard = [&]
        {
            board.setNotice({}, 1);
            panel.frameNow();
            expect(panel.clickForMcp("card.A.P1.clear").startsWith("Clicked"));
            panel.frameNow();
            fake += 500;
            panel.frameNow();
            expect(hint.undoShown(), "the Undo button after the clear: " + hint.says());
        };
        // each case: what moved, whether it made an undo step (logged: without 0.12.2 the button stayed then)
        const auto after = [&](const juce::String& what, std::uint32_t revisionBefore, std::uint32_t movesBefore)
        {
            panel.frameNow();
            logMessage(what + ": undo step " + juce::String(synth.undoRevision() != revisionBefore ? "yes" : "no") + ", setting moves "
                       + juce::String(static_cast<int>(synth.settingMoves() - movesBefore)));
            expect(! hint.undoShown(), what + " ends the Undo button");
            if (synth.undoRevision() != revisionBefore)
                expect(synth.undo(), "the move's own step undone");
            expect(synth.undo(), "the clear undone");
            panel.frameNow();
        };

        beginTest("The host's automation moves a card's setting, a fader, the Boost: each ends the button");
        for (auto* p : { setting, volume, boost })
        {
            clearCard();
            const auto revision = synth.undoRevision();
            const auto moves = synth.settingMoves();
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.2f : 0.8f); // as a host's lane: no gesture
            after("automation of " + p->getParameterID(), revision, moves);
        }

        beginTest("A controller: a CC on a learned plain setting, and one on knob 8 (Volume, handed on a block later)");
        {
            clearCard();
            const auto revision = synth.undoRevision();
            const auto moves = synth.settingMoves();
            // an absolute control moves a setting by how far it travels from its last value: two values, as a turn
            const auto before = setting->getValue();
            const auto from = juce::MidiMessage::controllerEvent(1, 30, before > 0.5f ? 120 : 10);
            const auto to = juce::MidiMessage::controllerEvent(1, 30, before > 0.5f ? 20 : 110);
            fixes0122::block(synth, &from);
            fixes0122::block(synth, &to);
            expect(std::abs(setting->getValue() - before) > 0.05f, "the CC moved " + plain + ": " + juce::String(before) + " to " + juce::String(setting->getValue()));
            after("CC 30 on " + plain, revision, moves);
        }
        {
            // 0.14.0 (WP40, D566): no default on knob 8; Volume pinned there first, its own step before the clear
            synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7);
            fixes0122::block(synth);
            clearCard();
            fixes0122::block(synth);
            const auto revision = synth.undoRevision();
            const auto moves = synth.settingMoves();
            const auto before = volume->getValue();
            const auto from = juce::MidiMessage::controllerEvent(1, 31, before > 0.5f ? 120 : 10);
            const auto to = juce::MidiMessage::controllerEvent(1, 31, before > 0.5f ? 20 : 110);
            fixes0122::block(synth, &from);
            fixes0122::block(synth, &to);
            fixes0122::block(synth); // the next block hands knob 8's value to Volume
            expect(std::abs(volume->getValue() - before) > 0.05f, "knob 8 moved Volume: " + juce::String(before) + " to " + juce::String(volume->getValue()));
            after("CC 31 on knob 8", revision, moves);
        }

        beginTest("Nothing moved: the button stays; a load ends it, as its own undo step");
        {
            clearCard();
            fixes0122::block(synth);
            fixes0122::block(synth);
            synth.tellPinMovesForTesting();
            panel.frameNow();
            expect(hint.undoShown(), "blocks with nothing moved leave it: " + hint.says());
            // a load writes some values outside the patch path (counted as moves); it is a new undo step either way
            const auto revision = synth.undoRevision();
            const auto moves = synth.settingMoves();
            synth.setCurrentProgram(juce::jmax(0, fixes0122::soundNamed("Juno Pad")));
            panel.frameNow();
            logMessage("a load: undo step " + juce::String(synth.undoRevision() != revision ? "yes" : "no") + ", setting moves "
                       + juce::String(static_cast<int>(synth.settingMoves() - moves)));
            expect(! hint.undoShown(), "a load ends the button");
        }
        hint.clock = nullptr;
        setup.useForTesting({});
    }
};

/* Fix 5: a layer copy leaves the routes to master effects as they were: none copied, the target's own kept. */
class LayerCopyMasterRoutesTests final : public juce::UnitTest
{
public:
    LayerCopyMasterRoutesTests() : juce::UnitTest("Fixes (0.12.2): a layer copy leaves the master effects' routes as they were", "Presets") {}

    void runTest() override
    {
        using fixes0122::masterRoutes;
        for (int how = 0; how < 3; ++how)
        {
            const juce::String name = how == 0 ? "Copy layer" : how == 1 ? "Double" : "Octave copy";
            beginTest(name + " of Juno Pad's layer A: its master routes in layer A alone, listed once, layer A's untouched");
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(juce::jmax(0, fixes0122::soundNamed("Juno Pad")));
            const auto inA = masterRoutes(*synth, 0), inB = masterRoutes(*synth, 1);
            expectEquals(inA.size(), 3, "Juno Pad's layer A holds three: " + inA.joinIntoString("; "));
            copy(*synth, how);
            expectEquals(masterRoutes(*synth, 0).joinIntoString("; "), inA.joinIntoString("; "), "layer A's master routes untouched");
            expectEquals(masterRoutes(*synth, 1).joinIntoString("; "), inB.joinIntoString("; "), "layer B's as they were");
            expect(fixes0122::inBothLayers(*synth).isEmpty(), "in both layers: " + fixes0122::inBothLayers(*synth).joinIntoString("; "));
            expect(synth->undo(), "one undo step");
        }

        beginTest("Layer B's own master routes stay where they are; layer A's insert route is copied, to a free row");
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setCurrentProgram(juce::jmax(0, fixes0122::soundNamed("Juno Pad")));
            auto& routings = synth->getModRoutings();
            juce::StringArray targets;
            for (const auto& r : routings.rows())
                if (r.layer == 0 && r.kind == coolsynth::ui::RoutingRow::Kind::effectRoute && r.targetTag.startsWith("F"))
                    targets.addIfNotAlreadyThere(r.targetId);
            expectEquals(targets.size(), 3, "three master settings: " + targets.joinIntoString(", "));
            if (targets.size() < 3)
                return;
            // layer B's rows 1 to 4 to master effects, from macros 1 and 2 (layer A's are 3 and 4)
            for (const auto& [m, t] : { std::pair { 1, 0 }, std::pair { 1, 1 }, std::pair { 1, 2 }, std::pair { 2, 0 } })
                expect(routings.add(1, fixes0122::macro(m), targets[t], 0.1f * static_cast<float>(m + t)) >= 0, "B: macro " + juce::String(m) + " to " + targets[t]);
            // layer A's insert route in its row 4, where layer B holds a master route
            const auto insert = fixes0122::insertSetting(*synth, 0);
            const int row = routings.add(0, fixes0122::macro(2), insert, -0.35f);
            expect(row >= 0, "A: an insert route on " + insert);
            int insertRow = -1;
            for (const auto& r : routings.rows())
                if (r.layer == 0 && r.kind == coolsynth::ui::RoutingRow::Kind::effectRoute && r.targetId == insert)
                    insertRow = r.index;
            logMessage("  layer A's insert route in row " + juce::String(insertRow + 1));
            const auto inA = masterRoutes(*synth, 0), inB = masterRoutes(*synth, 1);
            expectEquals(inB.size(), 4, inB.joinIntoString("; "));
            synth->copyLayer(0, 1);
            expectEquals(masterRoutes(*synth, 1).joinIntoString("; "), inB.joinIntoString("; "), "layer B's own master routes kept");
            expectEquals(masterRoutes(*synth, 0).joinIntoString("; "), inA.joinIntoString("; "), "layer A's untouched");
            expect(fixes0122::inBothLayers(*synth).isEmpty(), "in both layers: " + fixes0122::inBothLayers(*synth).joinIntoString("; "));
            int copied = 0;
            for (const auto& r : routings.rows())
                if (r.layer == 1 && r.kind == coolsynth::ui::RoutingRow::Kind::effectRoute && r.targetId == "pB.i1.p1")
                {
                    ++copied;
                    expectEquals(r.source, fixes0122::macro(2), "its source");
                    expectWithinAbsoluteError(r.amount, -0.35f, 1.0e-4f, "its amount");
                    logMessage("  copied to layer B's row " + juce::String(r.index + 1));
                }
            expectEquals(copied, 1, "the insert route copied to layer B once");
        }
    }

private:
    static void copy(SynthAudioProcessor& synth, int how)
    {
        if (how == 0)
            synth.copyLayer(0, 1);
        else if (how == 1)
            synth.doubleLayer(0);
        else
            synth.octaveLayer(0, 12);
    }
};

static StandaloneSavesBoostTests standaloneSavesBoostTests;
static MatrixInsertRoutesHeadingTests matrixInsertRoutesHeadingTests;
static EnvelopeCardInHandTests envelopeCardInHandTests;
static UndoButtonEndsOnAnyMoveTests undoButtonEndsOnAnyMoveTests;
static LayerCopyMasterRoutesTests layerCopyMasterRoutesTests;
