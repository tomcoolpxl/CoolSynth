// 0.22.0 (D591, D597): the Matrix tab's modulation section, the fixed Env 2 row's target chosen in the Matrix, the
// wheel's Layer LFO row listed at 0, Voice LFO 1 and 2, a saved sound's kind outside the Save box and a program change at
// the app's own input. Processors and editors on the heap, each check in a member function of its own (MSVC Debug
// frames).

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
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"

namespace
{
namespace r220
{
    namespace pv = coolsynth::parameters::v3;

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
        env2Target();
        wheelRow();
        names();
        kindAndProgram();
    }

private:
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
