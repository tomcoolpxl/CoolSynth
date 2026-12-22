// 0.35.0 (D669, D671): the MIDI learn list on the MIDI controller card. A learned control's range: its controller's
// bottom gives the range's low end and its top the high end, turned round when low is over high; saved with the mapping
// on this computer, a file from before loading as the whole range. The list's rows follow the mapping; × removes one and
// Remove all… the learned ones, each one undo step as a learn is (0.9.3). Behaviour and real faults only; the pictures
// are written for the eyes. Processors and editors on the heap, each group a class of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/UiMap.h"

namespace
{
namespace r350midi
{
    namespace cm = coolsynth::midi;

    cm::ControlId cc(int number, int channel = 1) { return { cm::ControlId::Kind::cc, channel, number }; }

    /** The processor's MIDI input as a host feeds it, the controller's events handled at once. */
    void play(SynthAudioProcessor& synth, const juce::MidiMessage& message)
    {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        midi.addEvent(message, 0);
        buffer.clear();
        synth.processBlock(buffer, midi);
        synth.flushMappedControllerEventsSync();
    }

    float valueOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            return p->getValue();
        return -1.0f;
    }

    juce::File tempFile()
    {
        return juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("coolsynth-0350-midi", ".json");
    }

    /** Several learned settings, as a player would have them. */
    cm::ControllerMap someLearned(int count)
    {
        static const char* const ids[] { "brightness", "space", "pA.p1.p1", "pA.p1.p2", "pA.env1.attack", "pA.env1.release",
                                         "pA.g1.p3", "pA.lfo1.rate", "pA.voice.glide", "pA.mix.pan", "pA.env2.decay", "pA.g1.fine" };
        cm::ControllerMap map;
        map.name = "Your controller";
        for (int i = 0; i < count; ++i)
        {
            // past the twelve: the second source's and the second filter's settings
            const auto id = i < 12 ? juce::String(ids[i])
                                   : (i < 20 ? "pA.g2.p" + juce::String(1 + (i - 12)) : "pA.p2.p" + juce::String(1 + (i - 20) % 8));
            map.link(id, cc(i < 18 ? 102 + i : 40 + (i - 18)), cm::Encoding::absolute); // none of the reserved numbers
        }
        (void) map.setRange("pA.p1.p2", 0.0f, 0.8f);
        (void) map.setRange("pA.env1.release", 0.05f, 0.7f);
        (void) map.setRange("space", 0.6f, 0.0f); // turned round
        return map;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    std::unique_ptr<Opened> open()
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->prepareToPlay(48000.0, 128);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
            o->panel->frameNow();
        return o;
    }

    /** The board as panel-0350-midi-<name>.png beside the test program, in the look (1 Ice, 0 Fresh). */
    void shoot(PanelEditor& panel, const juce::String& name, int look)
    {
        auto& board = panel.board();
        board.setSkin(look, true);
        panel.frameNow();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory().getChildFile("panel-0350-midi-" + name + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
    }
}
}

using namespace r350midi;

/* A range applied: CC 0 gives its low end, 127 its high end; turned round, the other way. */
class Release0350MidiRangeTests final : public juce::UnitTest
{
public:
    Release0350MidiRangeTests() : juce::UnitTest("0.35.0 MIDI learn list: a range applied", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->prepareToPlay(48000.0, 128);
        const juce::String id = coolsynth::parameters::ids::brightness;
        expect(synth->getValueTreeState().getParameter(id) != nullptr);

        beginTest("a controller's 0 gives the range's lowest, 127 its highest");
        {
            cm::ControllerMap map;
            map.link(id, cc(74), cm::Encoding::absolute);
            expect(map.setRange(id, 0.2f, 0.7f));
            setup.useForTesting(map);
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 64)); // the first value only tells where the knob is
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.7f, 0.002f, "127: the highest");
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 0));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.2f, 0.002f, "0: the lowest");
            play(*synth, juce::MidiMessage::controllerEvent(1, 74, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.7f, 0.002f, "127 again");
        }

        beginTest("lowest over highest turns it round");
        {
            cm::ControllerMap map;
            map.link(id, cc(75), cm::Encoding::absolute);
            expect(map.setRange(id, 0.9f, 0.1f));
            setup.useForTesting(map);
            play(*synth, juce::MidiMessage::controllerEvent(1, 75, 64));
            play(*synth, juce::MidiMessage::controllerEvent(1, 75, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.1f, 0.002f, "127 gives the low end, 10 %");
            play(*synth, juce::MidiMessage::controllerEvent(1, 75, 0));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.9f, 0.002f, "0 gives 90 %");
        }

        beginTest("the whole range, as before 0.35.0");
        {
            cm::ControllerMap map;
            map.link(id, cc(76), cm::Encoding::absolute);
            setup.useForTesting(map);
            play(*synth, juce::MidiMessage::controllerEvent(1, 76, 64));
            play(*synth, juce::MidiMessage::controllerEvent(1, 76, 127));
            expectWithinAbsoluteError(valueOf(*synth, id), 1.0f, 0.002f);
            play(*synth, juce::MidiMessage::controllerEvent(1, 76, 0));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.0f, 0.002f);
        }

        beginTest("an endless knob stays inside the range");
        {
            cm::ControllerMap map;
            map.link(id, cc(77), cm::Encoding::binaryOffset);
            expect(map.setRange(id, 0.3f, 0.4f));
            setup.useForTesting(map);
            for (int i = 0; i < 40; ++i)
                play(*synth, juce::MidiMessage::controllerEvent(1, 77, 64 + 5));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.4f, 0.002f, "turned far right: the highest");
            for (int i = 0; i < 40; ++i)
                play(*synth, juce::MidiMessage::controllerEvent(1, 77, 64 - 5));
            expectWithinAbsoluteError(valueOf(*synth, id), 0.3f, 0.002f, "far left: the lowest");
        }
        setup.useForTesting({});
    }
};

static Release0350MidiRangeTests release0350MidiRangeTests;

/* The range saved with the mapping and loaded again; a file from before without ranges is the whole range. */
class Release0350MidiSavedTests final : public juce::UnitTest
{
public:
    Release0350MidiSavedTests() : juce::UnitTest("0.35.0 MIDI learn list: ranges saved and loaded", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup");
        auto& setup = cm::ControllerSetup::instance();
        const auto file = tempFile();

        beginTest("a range is saved on this computer and read back");
        {
            setup.useFileForTesting(file);
            cm::ControllerMap map;
            map.link("brightness", cc(74), cm::Encoding::absolute);
            map.link("space", cc(75), cm::Encoding::absolute);
            (void) map.setRange("brightness", 0.25f, 0.75f);
            (void) map.setRange("space", 1.0f, 0.0f);
            setup.setMap(map);
            setup.useForTesting({});
            setup.useFileForTesting(file); // as another CoolSynth starting
            const auto* b = setup.map().linkOf(juce::String("brightness"));
            const auto* s = setup.map().linkOf(juce::String("space"));
            expect(b != nullptr && s != nullptr);
            if (b != nullptr && s != nullptr)
            {
                expectWithinAbsoluteError(b->low, 0.25f, 1.0e-5f);
                expectWithinAbsoluteError(b->high, 0.75f, 1.0e-5f);
                expectWithinAbsoluteError(s->low, 1.0f, 1.0e-5f, "turned round kept");
                expectWithinAbsoluteError(s->high, 0.0f, 1.0e-5f);
            }
            setup.useForTesting({});
            file.deleteFile();
        }

        beginTest("an older file without ranges loads as the whole range");
        {
            const juce::String old = R"({"version": 1, "name": "Your controller", "profile": "", "places": [],
                "settings": [{"parameter": "brightness", "control": {"kind": "cc", "channel": 1, "number": 74}, "encoding": "absolute"}],
                "miniLabDriver": true})";
            expect(file.replaceWithText(old));
            setup.useFileForTesting(file);
            const auto* b = setup.map().linkOf(juce::String("brightness"));
            expect(b != nullptr, "the old mapping read");
            if (b != nullptr)
            {
                expect(b->fullRange(), "the whole range");
                expectWithinAbsoluteError(b->low, 0.0f, 1.0e-6f);
                expectWithinAbsoluteError(b->high, 1.0f, 1.0e-6f);
            }
            setup.useForTesting({});
            file.deleteFile();
        }

        beginTest("a whole range writes nothing more than before; a setting learned again keeps its range and its row");
        {
            cm::ControllerMap map;
            map.link("brightness", cc(74), cm::Encoding::absolute);
            map.link("space", cc(75), cm::Encoding::absolute);
            const auto text = juce::JSON::toString(map.toVar());
            expect(! text.contains("\"low\"") && ! text.contains("\"high\""), "no range written for a whole one");
            (void) map.setRange("brightness", 0.1f, 0.2f);
            map.link("brightness", cc(80), cm::Encoding::absolute);
            expect(map.settings.size() == 2 && map.settings[0].parameterId == "brightness", "its row kept");
            expect(map.settings[0].control == cc(80));
            expectWithinAbsoluteError(map.settings[0].low, 0.1f, 1.0e-6f, "its range kept");
        }
    }
};

static Release0350MidiSavedTests release0350MidiSavedTests;

/* The list on the card: its rows are the mapping's; × removes one, Remove all… the learned ones, each one undo step. */
class Release0350MidiListTests final : public juce::UnitTest
{
public:
    Release0350MidiListTests() : juce::UnitTest("0.35.0 MIDI learn list: the rows, remove one, remove all", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();
        auto map = someLearned(5);
        map.link(cm::Place::knob1, cc(90), cm::Encoding::absolute); // a guided setup's knob, which Remove all keeps
        setup.useForTesting(map);
        auto o = open();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& card = panel.board().controllerCard();
        panel.showControllerSetup();
        panel.frameNow();

        beginTest("the list's rows match the mapping");
        {
            const auto rows = card.learnedRows();
            expectEquals(static_cast<int>(rows.size()), static_cast<int>(setup.map().settings.size()));
            for (std::size_t i = 0; i < rows.size() && i < setup.map().settings.size(); ++i)
            {
                const auto& s = setup.map().settings[i];
                expectEquals(rows[i].control, s.control.describe().replace(", channel ", " ch "));
                auto* p = dynamic_cast<juce::RangedAudioParameter*>(o->synth->getValueTreeState().getParameter(s.parameterId));
                expect(p != nullptr);
                if (p != nullptr)
                {
                    expectEquals(rows[i].low, p->getText(s.low, 32).trim(), "row " + juce::String(i + 1) + "'s lowest");
                    expectEquals(rows[i].high, p->getText(s.high, 32).trim(), "row " + juce::String(i + 1) + "'s highest");
                }
                expect(rows[i].moves.isNotEmpty());
            }
            expect(panel.board().map().find("controller.learned.5.remove") != nullptr, "the rows by name");
            expect(panel.board().map().find("controller.learned.6") == nullptr);
        }

        beginTest("a field set by name sets the range, one undo step");
        {
            const auto id = setup.map().settings[0].parameterId;
            expect(panel.clickForMcp("controller.learned.1.high", 0.5).startsWith("Clicked"));
            const auto* l = setup.map().linkOf(id);
            expect(l != nullptr && std::abs(l->high - 0.5f) < 1.0e-4f, "highest 50 %");
            expect(o->synth->undo());
            l = setup.map().linkOf(id);
            expect(l != nullptr && l->fullRange(), "undone: the whole range");
        }

        beginTest("x removes its row and the mapping; undo brings it back");
        {
            const auto second = setup.map().settings[1].parameterId;
            expect(panel.clickForMcp("controller.learned.2.remove").startsWith("Clicked"));
            expect(setup.map().linkOf(second) == nullptr, "removed");
            expectEquals(static_cast<int>(card.learnedRows().size()), 4);
            expectEquals(static_cast<int>(setup.map().settings.size()), 4);
            expect(o->synth->undo());
            panel.frameNow();
            card.show(); // the card reads the mapping again on its frame; at once here
            expect(setup.map().linkOf(second) != nullptr, "back");
            expectEquals(static_cast<int>(card.learnedRows().size()), 5);
        }

        beginTest("Remove all asks, then removes the learned ones and keeps the guided setup's");
        {
            expect(panel.clickForMcp("controller.learned.removeAll").startsWith("Clicked"));
            expectEquals(static_cast<int>(setup.map().settings.size()), 5, "only asked");
            expect(panel.clickForMcp("controller.learned.removeAll.remove").startsWith("Clicked"));
            expect(setup.map().settings.empty(), "the learned ones gone");
            expect(setup.map().linkOf(cm::Place::knob1) != nullptr, "the guided setup's knob kept");
            expect(card.learnedRows().empty());
            shoot(panel, "empty-ice", 1);
            expect(o->synth->undo());
            expectEquals(static_cast<int>(setup.map().settings.size()), 5, "undone: all five back");
            card.show(); // as the card's next look at the mapping
            expectEquals(static_cast<int>(card.learnedRows().size()), 5);
        }

        beginTest("Learn listens on its row; a control moved takes the row, its range kept");
        {
            const auto id = setup.map().settings[0].parameterId;
            expect(panel.clickForMcp("controller.learned.1.low", 0.25).startsWith("Clicked"));
            (void) panel.clickForMcp("controller.learned.1.learn");
            panel.frameNow();
            auto rows = card.learnedRows();
            expect(! rows.empty() && rows[0].listening, "listening");
            expect(setup.isLearning());
            (void) panel.clickForMcp("controller.learned.1.learn"); // Cancel
            expect(! setup.isLearning(), "cancelled");

            (void) panel.clickForMcp("controller.learned.1.learn");
            for (int v : { 10, 20, 30, 40, 30, 20 })
                play(*o->synth, juce::MidiMessage::controllerEvent(1, 85, v));
            setup.finishLearningNow();
            const auto* l = setup.map().linkOf(id);
            expect(l != nullptr && l->control == cc(85), "CC 85 took the row");
            expect(! setup.map().settings.empty() && setup.map().settings[0].parameterId == id, "in its place");
            expect(l != nullptr && std::abs(l->low - 0.25f) < 1.0e-4f, "its range kept");
            rows = card.learnedRows();
            expect(! rows.empty() && rows[0].control == "CC 85 ch 1" && ! rows[0].listening);
        }

        o->editor.reset();
        setup.useForTesting({});
    }
};

static Release0350MidiListTests release0350MidiListTests;

/* Pictures: the card with several rows (Ice and Fresh), the empty list, many rows scrolled to the end with one listening. */
class Release0350MidiSnapshotTests final : public juce::UnitTest
{
public:
    Release0350MidiSnapshotTests() : juce::UnitTest("PanelSnapshot (0.35.0 midi)", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto& setup = cm::ControllerSetup::instance();

        beginTest("several rows, Ice and Fresh");
        {
            setup.useForTesting(someLearned(8));
            auto o = open();
            if (o->panel != nullptr)
            {
                o->panel->showControllerSetup();
                o->panel->frameNow();
                shoot(*o->panel, "rows-ice", 1);
                shoot(*o->panel, "rows-fresh", 0);
                expectEquals(o->panel->board().controllerCard().learnedRowsShown(), 8);
            }
            o->editor.reset();
        }

        beginTest("the empty list");
        {
            setup.useForTesting({});
            auto o = open();
            if (o->panel != nullptr)
            {
                o->panel->showControllerSetup();
                o->panel->frameNow();
                shoot(*o->panel, "empty-fresh", 0);
            }
            o->editor.reset();
        }

        beginTest("many rows, scrolled to the end, one listening");
        {
            setup.useForTesting(someLearned(28));
            auto o = open();
            if (o->panel != nullptr)
            {
                o->panel->showControllerSetup();
                o->panel->frameNow();
                auto& card = o->panel->board().controllerCard();
                card.scrollLearnedTo(-1);
                const int last = static_cast<int>(card.learnedRows().size());
                (void) o->panel->clickForMcp("controller.learned." + juce::String(last - 2) + ".learn");
                o->panel->frameNow();
                shoot(*o->panel, "many-ice", 1);
                logMessage("rows shown " + juce::String(card.learnedRowsShown()) + ", first in view " + juce::String(card.learnedFirstInView() + 1) + " of " + juce::String(last));
                expect(card.learnedFirstInView() + card.learnedRowsShown() == last, "the end in view");
                (void) o->panel->clickForMcp("controller.learned." + juce::String(last - 2) + ".learn");
            }
            o->editor.reset();
        }
        setup.useForTesting({});
    }
};

static Release0350MidiSnapshotTests release0350MidiSnapshotTests;
