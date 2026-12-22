// 0.22.0 (D591, D597): the amount bar's repairs (Pitch bend's card
// with its Range knob and no bar, Velocity's and Mod wheel's fixed amounts as knobs, no bar without a Matrix connection
// or an effect route, the count on the bar), the fixed Env 2 row's target chosen in the Matrix, the wheel's Layer LFO
// row listed at 0, empty effect groups without a head, Voice LFO 1 and 2, a saved sound's kind outside the Save box and
// a program change at the app's own input; the faders' block handle. Pictures panel-0220-*.png beside the test program, Ice and Fresh. Processors
// and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

namespace
{
namespace r220
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Arp")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = true;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> areaOf(coolsynth::panel::Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    juce::StringArray knobNames(coolsynth::panel::ModulatorRow& row)
    {
        juce::StringArray names;
        for (auto* k : row.knobs())
            names.add(k->name);
        return names;
    }

    void savePicture(juce::UnitTest& t, PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0220-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    /** The Matrix's line of layer `layer`'s fixed Env 2 row, its fold opened; -1 without. */
    int env2Line(PanelEditor& panel, int layer)
    {
        auto& matrix = panel.board().matrix();
        const auto& lines = matrix.lines();
        for (int i = 0; i < static_cast<int>(lines.size()); ++i)
            if (const auto& l = lines[static_cast<std::size_t>(i)]; l.fixed && l.row.layer == layer
                                                                  && l.row.source == static_cast<int>(coolsynth::synth::v3::ModSource::env2))
                return i;
        return -1;
    }
}
}

class Release0220Tests final : public juce::UnitTest
{
public:
    Release0220Tests() : juce::UnitTest("0.22.0: the Matrix tab's modulation section, the amount bar's repairs and the small repairs", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        matrixTab();
        cards();
        count();
        env2Target();
        wheelRow();
        effectHeads();
        names();
        kindAndProgram();
        for (const int percent : { 100, 125, 150 })
            footOn1080(percent);
    }

private:
    /** Part C: a 1080 screen at 100 % (its work area 1032 under a 48 taskbar, the app's title bar and frame 32 of it), the
        window size 100, 125 or 150 %: the lid open and closed, the editor inside the room and the board's foot (the
        keys) inside the editor. */
    void footOn1080(int percent)
    {
        beginTest("a 1080 screen, window size " + juce::String(percent) + " %: the window's foot in the screen, lid open and closed");
        const auto screenWas = PanelEditor::screenForEveryEditorForTesting;
        PanelEditor::screenForEveryEditorForTesting = 1032 - 32;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, r220::soundNamed("Supersaw")));
        synth->getViewState().macrosOpen = true;
        synth->getViewState().lidOpen = true;
        synth->chooseWindowSize(percent);
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        if (panel != nullptr)
        {
            for (int round = 0; round < 2; ++round)
            {
                panel->frameNow();
                auto& board = panel->board();
                const float scale = board.getTransform().mat00;
                const float foot = scale * static_cast<float>(board.designHeight());
                const auto state = juce::String(synth->getViewState().lidOpen ? "open" : "closed");
                logMessage("window size " + juce::String(percent) + " %, lid " + state + ": the editor " + juce::String(panel->getWidth()) + " x "
                           + juce::String(panel->getHeight()) + " in a room of " + juce::String(panel->screenHeight()) + "; the board at "
                           + juce::String(scale, 4) + ", its foot at " + juce::String(foot, 1));
                expect(panel->getHeight() <= panel->screenHeight(), "the editor inside the room, lid " + state);
                expect(foot <= static_cast<float>(panel->getHeight()) + 0.5f, "the keys inside the editor, lid " + state);
                (void) panel->clickForMcp("lid");
            }
        }
        else
            expect(false, "the panel");
        editor.reset();
        PanelEditor::screenForEveryEditorForTesting = screenWas;
    }

    void matrixTab()
    {
        beginTest("the Matrix tab: the list above, the modulation section of the layer last opened under it; Delete removes the selected line");
        auto o = r220::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        (void) panel.clickForMcp("tab.layerB");
        (void) panel.clickForMcp("tab.matrix");
        panel.frameNow();
        auto& rack = board.rack();
        expect(rack.modulationOnly(), "the rack shows its modulation section alone");
        expect(r220::shownOn(&rack.strip(), &board) && r220::shownOn(&rack.modulatorRow(), &board), "the tiles and the settings card show");
        expect(rack.layer() == 1, "of layer B, the layer last opened");
        const auto list = board.getLocalArea(board.matrix().getParentComponent(), board.matrix().getBounds());
        const auto strip = board.getLocalArea(rack.strip().getParentComponent(), rack.strip().getBounds());
        expect(list.getBottom() <= strip.getY(), "the list ends above the tiles: " + list.toString() + ", " + strip.toString());
        expect(panel.describeForMcp().contains("MODULATION: "), "read_screen says the section");
        // a line selected and Delete
        auto& matrix = board.matrix();
        int line = -1;
        for (int i = 0; i < static_cast<int>(matrix.lines().size()) && line < 0; ++i)
            if (! matrix.lines()[static_cast<std::size_t>(i)].fixed)
                line = i;
        if (line < 0)
        {
            (void) o->synth->getModRoutings().add(1, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1), "pB.p1.p1", 0.3f);
            panel.frameNow();
            for (int i = 0; i < static_cast<int>(matrix.lines().size()) && line < 0; ++i)
                if (! matrix.lines()[static_cast<std::size_t>(i)].fixed)
                    line = i;
        }
        expect(line >= 0, "a line to remove");
        if (line < 0)
            return;
        const auto before = matrix.lines().size();
        matrix.select(line);
        expect(panel.keyPressed(juce::KeyPress(juce::KeyPress::deleteKey)), "Delete taken");
        panel.frameNow();
        expect(matrix.lines().size() + 1 == before, "one line fewer: " + juce::String(static_cast<int>(matrix.lines().size())));
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        expect(! rack.modulationOnly(), "a layer tab shows the whole rack again");
    }

    void cards()
    {
        beginTest("Pitch bend: no bar, its Range; Velocity: Loudness and Cutoff; Mod wheel: Voice LFO and Layer LFO");
        auto o = r220::open(1, "Supersaw");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        auto& row = rack.modulatorRow();
        rack.strip().addSource("bend");
        panel.frameNow();
        expect(r220::knobNames(row).contains("Range"), "bend: " + r220::knobNames(row).joinIntoString(", "));
        expect(row.says().contains("no bar"), row.says());
        expect(r220::areaOf(panel.board(), "modrow.amount").isEmpty(), "no bar on Pitch bend");
        rack.strip().addSource("velocity");
        panel.frameNow();
        expect(r220::knobNames(row).contains("Velocity") && r220::knobNames(row).contains("Cutoff"), "velocity (0.34.0: Loudness before): " + r220::knobNames(row).joinIntoString(", "));
        rack.strip().addSource("wheel");
        panel.frameNow();
        expect(r220::knobNames(row).contains("Voice LFO 1") && r220::knobNames(row).contains("Layer LFO"), "wheel (0.34.0: Voice LFO 1): " + r220::knobNames(row).joinIntoString(", "));
        expect(row.says().contains("no bar: \"No Matrix use."), row.says());
        rack.strip().addSource("chaos");
        panel.frameNow();
        expect(row.says().contains("no bar: \"Not used."), row.says());
    }

    void count()
    {
        beginTest("several connections: the count on the bar, \"1 of 3\"; a connection at 0 is counted; the menu chooses");
        auto o = r220::open(1, "Supersaw");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        auto& row = rack.modulatorRow();
        rack.strip().addSource("glfo2");
        const int source = static_cast<int>(coolsynth::synth::v3::ModSource::glfo2);
        (void) rack.routings().add(0, source, "pA.g1.p4", 0.25f);
        (void) rack.routings().add(0, source, "pA.p1.p1", -0.5f);
        (void) rack.routings().add(0, source, "pA.mix.level", 0.0f);
        panel.frameNow();
        expect(row.amountRows().size() == 3, "three, the one at 0 too: " + juce::String(static_cast<int>(row.amountRows().size())));
        expect(row.says().contains("1 of 3"), row.says());
        expect(panel.clickForMcp("modrow.amount.name").startsWith("Clicked") && panel.board().menu().showing(), "the name opens its menu");
        r220::savePicture(*this, panel, "bar-menu", 1);
        panel.board().menu().close();
    }

    void env2Target()
    {
        beginTest("the fixed Env 2 row's target: a menu in the Matrix, the EG card's Target; one undo step; the MCP's matrix.row.N.target");
        auto o = r220::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        (void) panel.clickForMcp("tab.matrix");
        (void) panel.clickForMcp("matrix.list");
        if (! o->synth->getViewState().fixedRowsOpen[0])
            (void) panel.clickForMcp("matrix.fixed.A");
        panel.frameNow();
        auto& matrix = panel.board().matrix();
        const int line = r220::env2Line(panel, 0);
        expect(line >= 0, "the fixed Env 2 row listed");
        if (line < 0)
            return;
        expect(matrix.targetChoosable(line), "its target a choice");
        auto* target = dynamic_cast<juce::AudioParameterChoice*>(o->synth->getValueTreeState().getParameter(r220::pv::voiceParameterId(r220::pv::Part::a, "env2Target")));
        expect(target != nullptr, "the EG card's Target");
        if (target == nullptr)
            return;
        const int was = target->getIndex();
        const auto wanted = target->choices[(was + 1) % target->choices.size()];
        juce::String name;
        for (int n = 0; n < 64 && name.isEmpty(); ++n)
            if (matrix.lineAt(n) == line)
                name = "matrix.row." + juce::String(n + 1) + ".target";
        expect(name.isNotEmpty() && panel.board().map().find(name) != nullptr, "named " + name);
        const auto answer = panel.clickForMcp(name, std::nullopt, wanted);
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expectEquals(target->getCurrentChoiceName(), wanted, "the Target set");
        expect(o->synth->undo(), "one undo step");
        expectEquals(target->getIndex(), was, "undone");
        r220::savePicture(*this, panel, "matrix-env2-target", 1);
    }

    void wheelRow()
    {
        beginTest("the wheel's Layer LFO row in the fixed rows at 0 too, so it can be found");
        auto o = r220::open(1, "Supersaw");
        if (o->panel == nullptr)
            return;
        const auto& rows = o->synth->getModRoutings().rows();
        int found = 0;
        for (const auto& r : rows)
            if (r.kind == coolsynth::ui::RoutingRow::Kind::builtIn && r.source == static_cast<int>(coolsynth::synth::v3::ModSource::wheel) && r.targetType == "Layer LFO 1")
                ++found;
        expectEquals(found, 2, "one per layer");
    }

    void effectHeads()
    {
        beginTest("an effects group without routes has no head in the list or the grid");
        auto o = r220::open(1, "Supersaw");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        (void) panel.clickForMcp("tab.matrix");
        panel.frameNow();
        auto& matrix = panel.board().matrix();
        for (int g = 2; g < coolsynth::panel::Matrix::groupTotal; ++g)
            if (matrix.groupCount(g) == 0)
                expect(! matrix.says().contains(coolsynth::panel::Matrix::groupName(g) + ","), coolsynth::panel::Matrix::groupName(g) + " not said: " + matrix.says());
        expect(matrix.says().contains("Layer A,") && matrix.says().contains("Layer B,"), "the layers' heads stay");
        r220::savePicture(*this, panel, "matrix-grid", 1);
        (void) panel.clickForMcp("matrix.list");
        r220::savePicture(*this, panel, "matrix-list", 1);
    }

    void names()
    {
        beginTest("each note's LFOs are Voice LFO 1 and 2 on the panel; the DAW's names stay; the engine's names still read");
        auto o = r220::open(1);
        if (o->panel == nullptr)
            return;
        auto& routings = o->synth->getModRoutings();
        expectEquals(routings.sourceName(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1)), juce::String("Voice LFO 1"));
        expectEquals(routings.sourceName(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo2)), juce::String("Voice LFO 2"));
        for (const auto& s : coolsynth::panel::sources::all())
            if (s.key == "lfo1" || s.key == "lfo2")
                expect(s.name.startsWith("Voice LFO "), s.name);
        // 0.31.0: the host's choices take the panel's words too; the code before it is kept apart
        expect(r220::pv::modSourceNames().contains("Voice LFO 1") && r220::pv::modSourceCodes().contains("LFO 1"), "the host's choice reads Voice LFO 1");
    }

    void kindAndProgram()
    {
        beginTest("a factory sound's kind is not set from the row menu; a program change at the app's input loads that sound");
        auto o = r220::open(1);
        if (o->panel == nullptr)
            return;
        auto& model = o->synth->getInterfaceModel();
        expect(! model.setSoundKind(0, "Bass"), "a factory sound has no file to hold a kind");
        const int supersaw = r220::soundNamed("Supersaw");
        o->synth->actAsAppForTesting(false);
        o->synth->hearProgramChange(supersaw);
        expect(! o->synth->followProgramChange(), "a plugin leaves program changes to its host");
        o->synth->actAsAppForTesting(true);
        o->synth->hearProgramChange(supersaw);
        expect(o->synth->followProgramChange(), "the app loads it");
        expectEquals(o->synth->getCurrentProgram(), supersaw, "Supersaw playing");
        // the bank holds more than MIDI's 128 programs, so every number names a place: the last, 128, too
        o->synth->hearProgramChange(127);
        expect(o->synth->followProgramChange(), "program 128 followed");
        expectEquals(o->synth->getCurrentProgram(), 127, "the 128th place");
        o->synth->actAsAppForTesting(false);
    }
};

static Release0220Tests release0220Tests;

class Release0220SnapshotTests final : public juce::UnitTest
{
public:
    Release0220SnapshotTests() : juce::UnitTest("PanelSnapshot (0.22.0): the Matrix tab, the cards, the faders and the checks", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            pictures(look);
            faders(look);
        }
    }

private:
    /** The faders' block handle (0.22.0, the designer's first version): the four faders at the top, middle and bottom of
        their travel, three times the size; and Basic Saw's, whose FX send is idle without a master effect. */
    void faders(int look)
    {
        beginTest("panel-0220-faders-top, -middle, -bottom, -idle");
        const auto shoot = [this, look](PanelEditor& panel, const juce::String& name) {
            panel.frameNow();
            auto& board = panel.board();
            juce::Rectangle<int> area;
            for (const auto* id : { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" })
                if (auto* c = board.map().find(id))
                    area = area.isEmpty() ? board.getLocalArea(c->getParentComponent(), c->getBounds())
                                          : area.getUnion(board.getLocalArea(c->getParentComponent(), c->getBounds()));
            expect(! area.isEmpty(), "the faders found");
            const auto image = board.createComponentSnapshot(area.expanded(6), true, 3.0f);
            const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory()
                                  .getChildFile("panel-0220-faders-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), name);
        };
        {
            auto o = r220::open(look, "Supersaw");
            if (o->panel == nullptr)
                return;
            using Stop = std::pair<const char*, double>;
            for (const auto& [name, value] : std::initializer_list<Stop> { { "top", 1.0 }, { "middle", 0.5 }, { "bottom", 0.0 } })
            {
                for (const auto* id : { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" })
                    logMessage(juce::String(id) + " to " + juce::String(value, 1) + ": " + o->panel->clickForMcp(id, value));
                shoot(*o->panel, name);
            }
        }
        auto o = r220::open(look, "Basic Saw");
        if (o->panel != nullptr)
            shoot(*o->panel, "idle");
    }

    void pictures(int look)
    {
        beginTest("panel-0220-matrix-tab, -bend, -velocity, -wheel, -unused, -bar-several");
        auto o = r220::open(look, "Supersaw");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        rack.strip().addSource("bend");
        r220::savePicture(*this, panel, "bend", look);
        rack.strip().addSource("velocity");
        r220::savePicture(*this, panel, "velocity", look);
        rack.strip().addSource("wheel");
        r220::savePicture(*this, panel, "wheel", look);
        rack.strip().addSource("chaos");
        r220::savePicture(*this, panel, "unused", look);
        rack.strip().addSource("glfo2");
        const int glfo2 = static_cast<int>(coolsynth::synth::v3::ModSource::glfo2);
        (void) rack.routings().add(0, glfo2, "pA.g1.p4", 0.25f);
        (void) rack.routings().add(0, glfo2, "pA.p1.p1", -1.0f);
        (void) rack.routings().add(0, glfo2, "pA.mix.level", 0.0f);
        r220::savePicture(*this, panel, "bar-several", look);
        (void) panel.clickForMcp("tab.matrix");
        r220::savePicture(*this, panel, "matrix-tab", look);
        (void) panel.clickForMcp("matrix.list");
        r220::savePicture(*this, panel, "matrix-tab-list", look);
        checks(look);
    }

    /** Part C's pictures: a card's × away from and under the pointer; Brightness at 0 on the Always plate; the top bar's
        room line with two sounds, one edited. Nothing changed by them. */
    void checks(int look)
    {
        beginTest("panel-0220-cross-away, -cross-under, -brightness-0, -room-two-edited");
        auto o = r220::open(look, "Supersaw");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        board.pointAtForTesting(nullptr);
        r220::savePicture(*this, panel, "cross-away", look);
        if (auto* card = board.map().find("card.A.G1"))
        {
            board.pointAtForTesting(card);
            r220::savePicture(*this, panel, "cross-under", look);
            logMessage("the card under the pointer: " + card->getName() + " " + r220::areaOf(board, "card.A.G1").toString());
        }
        board.pointAtForTesting(nullptr);
        if (auto* brightness = o->synth->getValueTreeState().getParameter("brightness"))
        {
            brightness->setValueNotifyingHost(brightness->convertTo0to1(0.0f));
            r220::savePicture(*this, panel, "brightness-0", look);
            logMessage("Brightness at 0: " + brightness->getCurrentValueAsText());
        }
        auto& model = o->synth->getInterfaceModel();
        model.loadSoundInto(juce::jmax(0, r220::soundNamed("Glass Throat")), 1);
        if (auto* p = o->synth->getValueTreeState().getParameter("pA.g1.level"))
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() * 0.9f));
        panel.frameNow();
        // 0.25.0 (D604): the room line is the sound list popup's head (sound.room went): the popup open for the picture
        if (! board.soundListOpen())
            board.openBrowser();
        r220::savePicture(*this, panel, "room-two-edited", look);
        logMessage("the room line, two sounds and an edit: \"" + board.roomLine() + "\"; the name " + o->synth->getPatchName()
                   + (o->synth->isPatchDirty() ? " (edited)" : ""));
        (void) board.closeSoundList();
    }
};

static Release0220SnapshotTests release0220SnapshotTests;
