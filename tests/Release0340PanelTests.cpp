// 0.34.0 (D664 to D666 and the owner's corrections): the panel. The Layer lane (Output, Range, Voices, Layers) only with
// two layers, in the Editor and in Play; one layer's settings in the strip's low row and its More big screen; Amp Env
// its stages alone, Env Amount on Filter Env. Behaviour and real faults only (the owner: no checks that pin a pixel):
// the lane's switch with layer B, a control moving its setting, Split's undo, Volume on the fader, Unison's three, the
// envelopes, nothing cut off or over the hint line, the stack's heights; then the pictures "PanelSnapshot (0.34.0)"
// (panel-0340-*.png beside the test program, Ice first, then -fresh). Processors and editors on the heap, each check in
// a class of its own (MSVC Debug frames).

#include <cmath>
#include <map>
#include <memory>
#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

namespace
{
namespace r340
{
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;

    const char* const cards[] { "output", "range", "voices", "layers" };

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id)))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id)))
            return p->convertFrom0to1(p->getValue());
        return -1000.0f;
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A panel of the look (1 Ice, 0 Fresh): Controls, the Editor (or Play) and Keys shown, layer A picked. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Saw", bool editor = true)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = true;
        view.playOpen = ! editor;
        view.lidOpen = editor;
        view.keysFolded = false;
        view.showTab(0);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    /** The same with layer B added and picked, so the lane shows all four cards. */
    std::unique_ptr<Opened> openTwo(int look, bool editor = true)
    {
        auto o = open(look, "Basic Saw", editor);
        if (o->panel != nullptr && o->synth->getInterfaceModel().layerEmpty(1))
        {
            o->panel->board().addLayerB();
            o->panel->board().showPair(editor);
            o->panel->frameNow();
        }
        return o;
    }

    bool shownOn(const juce::Component* c, const juce::Component* topmost)
    {
        for (auto* at = c; at != nullptr && at != topmost; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> areaOf(Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    Knob* knobAt(Board& board, const juce::String& name)
    {
        auto* k = dynamic_cast<Knob*>(board.map().find(name));
        return shownOn(k, &board) ? k : nullptr;
    }

    juce::String idOf(Board& board, const juce::String& name)
    {
        auto* k = knobAt(board, name);
        return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String();
    }

    juce::String readOf(PanelEditor& panel, const juce::String& name)
    {
        for (auto line : juce::StringArray::fromLines(panel.describeForMcp(true)))
            if ((line = line.trimStart()).startsWith(name + ": "))
                return line.fromFirstOccurrenceOf(": ", false, false);
        return {};
    }

    bool clicked(PanelEditor& panel, const juce::String& name)
    {
        const bool ok = panel.clickForMcp(name).startsWith("Clicked");
        panel.frameNow();
        return ok;
    }

    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0340-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    juce::Image shot(PanelEditor& panel, juce::Rectangle<int> area = {}, float scale = 1.0f)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(area.isEmpty() ? board.getLocalBounds() : area.getIntersection(board.getLocalBounds()), true, scale);
    }

    float valueOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->getValue() : -1.0f;
    }

    /** Every parameter's value by its id. */
    std::map<juce::String, float> valuesOf(SynthAudioProcessor& synth)
    {
        std::map<juce::String, float> out;
        for (auto* p : synth.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p))
                out[r->getParameterID()] = r->getValue();
        return out;
    }

    /** The ids whose values differ, those starting with `allowed` left out (empty: none left out). */
    juce::StringArray changed(const std::map<juce::String, float>& a, const std::map<juce::String, float>& b, const juce::String& allowed)
    {
        juce::StringArray out;
        for (const auto& [id, value] : a)
            if (allowed.isEmpty() || ! id.startsWith(allowed))
                if (const auto it = b.find(id); it == b.end() || std::abs(it->second - value) > 1.0e-5f)
                    out.add(id);
        return out;
    }

    /** The parameters of a big screen's knobs, in their order (base "layer.more", "card.A.AMPEG"). */
    juce::StringArray openedIds(Board& board, const juce::String& base)
    {
        juce::StringArray out;
        for (int k = 1; k <= 30; ++k)
            if (const auto id = idOf(board, base + ".opened.knob." + juce::String(k)); id.isNotEmpty())
                out.add(id);
        return out;
    }
}
}

// ---- The Layer lane comes and goes with layer B --------------------------------------------------------------------------

class Release0340LaneSwitchTests final : public juce::UnitTest
{
public:
    Release0340LaneSwitchTests() : juce::UnitTest("0.34.0: the Layer lane with two layers only, no value changed by the switch", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (const bool editor : { true, false })
            both(editor);
    }

private:
    void both(bool editor)
    {
        const juce::String view = editor ? "the Editor" : "Play";
        beginTest("One layer: no Layer lane in " + view + "; + Layer B: the lane; undo and Delete layer: gone again, every value kept");
        auto o = r340::open(1, "Basic Saw", editor);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& synth = *o->synth;
        synth.loadInit();
        panel.frameNow();
        expect(synth.getInterfaceModel().layerEmpty(1), "Init has one layer");
        expect(r340::areaOf(board, "lane.layer").isEmpty(), "one layer: no Layer lane in " + view);
        for (const auto* card : r340::cards)
            expect(r340::areaOf(board, "layer." + juce::String(card)).isEmpty(), "one layer: no layer." + juce::String(card));
        const auto before = r340::valuesOf(synth);
        board.addLayerB();
        board.showPair(editor);
        panel.frameNow();
        panel.frameNow();
        expect(! r340::areaOf(board, "lane.layer").isEmpty(), "two layers: the Layer lane in " + view);
        for (const auto* card : r340::cards)
            expect(! r340::areaOf(board, "layer." + juce::String(card)).isEmpty(), "two layers: layer." + juce::String(card));
        const auto added = r340::valuesOf(synth);
        // + Layer B fills layer B (its Init); nothing of layer A's or the master's moves with it
        auto moved = r340::changed(before, added, "pB.");
        // the arp's Layers follows the layers a sound has (SynthAudioProcessor's layer moves, as in 0.33.0): not the lane's
        moved.removeString(coolsynth::parameters::ids::arpLayers);
        expect(moved.isEmpty(), "+ Layer B moved only layer B's settings: " + moved.joinIntoString(", "));
        expect(synth.undo(), "+ Layer B is one undo step");
        panel.frameNow();
        panel.frameNow();
        expect(r340::areaOf(board, "lane.layer").isEmpty(), "undone: the lane gone in " + view);
        const auto back = r340::changed(before, r340::valuesOf(synth), {});
        expect(back.isEmpty(), "undone: every value as before: " + back.joinIntoString(", "));
        board.addLayerB();
        board.showPair(editor);
        panel.frameNow();
        const auto two = r340::valuesOf(synth);
        board.deleteLayer(1);
        panel.frameNow();
        panel.frameNow();
        expect(r340::areaOf(board, "lane.layer").isEmpty(), "Delete layer: the lane gone in " + view);
        const auto kept = r340::changed(two, r340::valuesOf(synth), "pB.");
        expect(kept.isEmpty(), "Delete layer: layer A and the master kept: " + kept.joinIntoString(", "));
    }
};

static Release0340LaneSwitchTests release0340LaneSwitchTests;

// ---- A control moves its setting ------------------------------------------------------------------------------------------

class Release0340ControlsTests final : public juce::UnitTest
{
public:
    Release0340ControlsTests() : juce::UnitTest("0.34.0: the Layer lane's knobs and the one-layer big screen move their settings", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        lane();
        more();
    }

private:
    void lane()
    {
        beginTest("Two layers: each lane card's first knob moves its own setting");
        auto o = r340::openTwo(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        for (const auto* card : r340::cards)
        {
            const auto name = "layer." + juce::String(card) + ".knob.1";
            const auto id = r340::idOf(panel.board(), name);
            expect(id.isNotEmpty(), name + " bound");
            const float before = r340::valueOf(*o->synth, id);
            expect(panel.clickForMcp(name, before > 0.5f ? 0.1 : 0.9).startsWith("Clicked"), name + " set");
            panel.frameNow();
            expect(std::abs(r340::valueOf(*o->synth, id) - before) > 0.05f, name + " moved " + id);
        }
    }

    void more()
    {
        beginTest("One layer: the strip's More opens layer.more.opened, its knobs on the layer's settings; Mode Unison adds Unison's three");
        auto o = r340::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& synth = *o->synth;
        synth.loadInit();
        panel.frameNow();
        namespace pv = coolsynth::parameters::v3;
        const auto part = pv::Part::a;
        r340::setPlain(synth, pv::playParameterId(part, "mode"), 0.0f); // Poly
        panel.frameNow();
        expect(r340::clicked(panel, "row.more"), "the low row's More");
        expect(board.rack().unfolded().isVisible(), "the layer's big screen open");
        const auto ids = r340::openedIds(board, "layer.more");
        logMessage("layer.more.opened: " + ids.joinIntoString(", ") + "; head: " + board.rack().unfolded().headWords().joinIntoString(", "));
        for (const auto& wanted : { pv::mixParameterId(part, "level"), pv::mixParameterId(part, "pan"), pv::mixParameterId(part, "transpose"),
                                    pv::mixParameterId(part, "fine"), pv::playParameterId(part, "voices"), pv::voiceParameterId(part, "glide"),
                                    pv::playParameterId(part, "bendRange"), pv::voiceParameterId(part, "accent"), pv::voiceParameterId(part, "glideDown"),
                                    pv::voiceParameterId(part, "drift"), pv::playParameterId(part, "voiceSpread") })
            expect(ids.contains(wanted), "on the big screen: " + wanted);
        expect(! ids.contains(pv::playParameterId(part, "unisonDetune")), "Poly: no Unison Detune");
        if (ids.isEmpty())
            return;
        expectEquals(ids[0], pv::mixParameterId(part, "level"), "Volume first");
        const float before = r340::valueOf(synth, ids[0]);
        expect(panel.clickForMcp("layer.more.opened.knob.1", before > 0.5f ? 0.2 : 0.8).startsWith("Clicked"), "Volume set");
        panel.frameNow();
        expect(std::abs(r340::valueOf(synth, ids[0]) - before) > 0.05f, "the big screen's Volume moved the layer's volume");
        r340::setPlain(synth, pv::playParameterId(part, "mode"), 3.0f); // Unison
        board.rack().closeAll();
        panel.frameNow();
        expect(r340::clicked(panel, "row.more"), "More again");
        const auto unison = r340::openedIds(board, "layer.more");
        expect(unison.contains(pv::playParameterId(part, "unison")) && unison.contains(pv::playParameterId(part, "unisonDetune"))
                   && unison.contains(pv::playParameterId(part, "unisonSpread")),
               "Unison: its Voices, Detune and Spread: " + unison.joinIntoString(", "));
        board.rack().closeAll();
        panel.frameNow();
        expect(board.map().find("layer.more.opened") == nullptr, "closed: its names gone");
    }
};

static Release0340ControlsTests release0340ControlsTests;

// ---- Unison's three ------------------------------------------------------------------------------------------------------

class Release0340UnisonTests final : public juce::UnitTest
{
public:
    Release0340UnisonTests() : juce::UnitTest("0.34.0: Unison's three appear with Mode Unison and leave with it", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        unison();
    }

private:
    void unison()
    {
        beginTest("The Voices card widened: Mode Unison brings Unison's Voices, Detune, Spread; back to Poly takes them away");
        auto o = r340::openTwo(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        namespace pv = coolsynth::parameters::v3;
        const auto part = pv::Part::b; // layer B picked
        const auto mode = pv::playParameterId(part, "mode");
        const auto knobIds = [&board]
        {
            juce::StringArray out;
            for (int k = 1; k <= 12; ++k)
                out.add(r340::idOf(board, "layer.voices.knob." + juce::String(k)));
            return out;
        };
        r340::setPlain(*o->synth, mode, 0.0f); // Poly
        panel.frameNow();
        expect(r340::clicked(panel, "layer.voices.grow"), "the Voices card's › widens it");
        expect(! knobIds().contains(pv::playParameterId(part, "unisonDetune")), "Poly: no Unison Detune");
        r340::setPlain(*o->synth, mode, 3.0f); // Unison
        panel.frameNow();
        panel.frameNow();
        const auto with = knobIds();
        for (const auto* field : { "unison", "unisonDetune", "unisonSpread" })
            expect(with.contains(pv::playParameterId(part, field)), juce::String("Unison: ") + field + " shown");
        r340::setPlain(*o->synth, mode, 0.0f);
        panel.frameNow();
        panel.frameNow();
        const auto without = knobIds();
        for (const auto* field : { "unison", "unisonDetune", "unisonSpread" })
            expect(! without.contains(pv::playParameterId(part, field)), juce::String("Poly again: ") + field + " gone");
    }
};

static Release0340UnisonTests release0340UnisonTests;

// ---- Split: one undo step -----------------------------------------------------------------------------------------------

class Release0340SplitTests final : public juce::UnitTest
{
public:
    Release0340SplitTests() : juce::UnitTest("0.34.0: the Layers card's Split moves both keys, one undo step", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        split();
    }

private:
    void split()
    {
        beginTest("Mode Split: Split sets B's Low key and A's High key one under it; one undo puts both back");
        auto o = r340::openTwo(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        namespace pv = coolsynth::parameters::v3;
        r340::setPlain(synth, pv::partModeParameterId, 1.0f); // Split
        panel.frameNow();
        panel.frameNow();
        const auto bLow = pv::mixParameterId(pv::Part::b, "keyLow"), aHigh = pv::mixParameterId(pv::Part::a, "keyHigh");
        expectEquals(r340::idOf(panel.board(), "layer.layers.knob.2"), bLow, "Split is B's Low key in Split mode");
        const float bBefore = r340::plainOf(synth, bLow), aBefore = r340::plainOf(synth, aHigh);
        expect(panel.clickForMcp("layer.layers.knob.2", 0.75).startsWith("Clicked"), "Split turned");
        panel.frameNow();
        const float bNow = r340::plainOf(synth, bLow), aNow = r340::plainOf(synth, aHigh);
        logMessage("Split: B's Low " + juce::String(bBefore) + " to " + juce::String(bNow) + ", A's High " + juce::String(aBefore) + " to " + juce::String(aNow));
        expect(std::abs(bNow - bBefore) > 0.5f, "B's Low key moved");
        expectWithinAbsoluteError(aNow, bNow - 1.0f, 0.01f, "A's High key one under it");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectWithinAbsoluteError(r340::plainOf(synth, bLow), bBefore, 0.01f, "B's Low key back");
        expectWithinAbsoluteError(r340::plainOf(synth, aHigh), aBefore, 0.01f, "A's High key back with it");
    }
};

static Release0340SplitTests release0340SplitTests;

// ---- Output's Volume is the strip's fader ---------------------------------------------------------------------------------

class Release0340VolumeTests final : public juce::UnitTest
{
public:
    Release0340VolumeTests() : juce::UnitTest("0.34.0: Output's Volume is the strip's layer fader", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        volume();
    }

private:
    void volume()
    {
        beginTest("layer.output.knob.1 and fader.layerB move one parameter, layer B's volume");
        auto o = r340::openTwo(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        namespace ids = coolsynth::parameters::ids;
        expectEquals(r340::idOf(panel.board(), "layer.output.knob.1"), juce::String(ids::layerVolumeB), "Volume is pB.mix.level");
        auto* level = o->synth->getValueTreeState().getParameter(ids::layerVolumeB);
        expect(level != nullptr, "the parameter");
        if (level == nullptr)
            return;
        const float before = level->getValue();
        expect(panel.clickForMcp("fader.layerB", before > 0.5f ? 0.2 : 0.8).startsWith("Clicked"), "the strip's fader set");
        panel.frameNow();
        expect(std::abs(level->getValue() - before) > 0.1f, "the fader moved the layer's volume");
        logMessage("fader.layerB: " + r340::readOf(panel, "fader.layerB") + "; layer.output.knob.1: " + r340::readOf(panel, "layer.output.knob.1"));
    }
};

static Release0340VolumeTests release0340VolumeTests;

// ---- The envelopes --------------------------------------------------------------------------------------------------------

class Release0340EnvelopeTests final : public juce::UnitTest
{
public:
    Release0340EnvelopeTests() : juce::UnitTest("0.34.0: Amp Env without Level, Pan or Pitch; Env Amount on Filter Env, not on P1", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        ampEnv();
        filterEnv();
    }

private:
    void ampEnv()
    {
        beginTest("Amp Env's big screen without the layer's Level, Pan or Pitch");
        auto o = r340::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        namespace pv = coolsynth::parameters::v3;
        expect(r340::readOf(panel, "card.A.AMPEG").contains("Amp Env"), r340::readOf(panel, "card.A.AMPEG"));
        expect(r340::clicked(panel, "card.A.AMPEG.grow"), "Amp Env's › opens its big screen");
        const auto ids = r340::openedIds(board, "card.A.AMPEG");
        expect(! ids.isEmpty(), "its knobs");
        for (const auto& gone : { pv::mixParameterId(pv::Part::a, "level"), pv::mixParameterId(pv::Part::a, "pan"), pv::mixParameterId(pv::Part::a, "transpose") })
            expect(! ids.contains(gone), "not on Amp Env: " + gone);
        board.rack().closeAll();
        panel.frameNow();
    }

    void filterEnv()
    {
        beginTest("Filter Env carries Env Amount; no first filter's card does");
        auto o = r340::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        namespace pv = coolsynth::parameters::v3;
        const auto env = pv::voiceParameterId(pv::Part::a, "env2ToP1");
        expect(r340::readOf(panel, "card.A.EG").contains("Filter Env"), r340::readOf(panel, "card.A.EG"));
        bool onFilterEnv = false;
        for (int k = 1; k <= 12; ++k)
        {
            if (r340::idOf(board, "card.A.EG.knob." + juce::String(k)) == env)
            {
                onFilterEnv = true;
                if (auto* knob = r340::knobAt(board, "card.A.EG.knob." + juce::String(k)))
                    expectEquals(knob->name, juce::String("Env Amount"), "named Env Amount");
            }
            expect(r340::idOf(board, "card.A.P1.knob." + juce::String(k)) != env, "no Env on P1: knob " + juce::String(k));
        }
        expect(onFilterEnv, "Env Amount on Filter Env");
    }
};

static Release0340EnvelopeTests release0340EnvelopeTests;

// ---- Nothing cut off or overlapping; big screens above the hint line ------------------------------------------------------

class Release0340FitTests final : public juce::UnitTest
{
public:
    Release0340FitTests() : juce::UnitTest("0.34.0: the Layer lane's cards fit; a big screen never over the hint line or the keys", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        for (const bool editor : { true, false })
            laneFits(editor);
        for (const bool editor : { true, false })
            for (const bool two : { true, false })
                bigScreens(editor, two);
    }

private:
    void laneFits(bool editor)
    {
        beginTest(juce::String("The Layer lane's cards inside the lane, none over another, every knob inside its card: ") + (editor ? "Editor" : "Play"));
        auto o = r340::openTwo(1, editor);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        const auto lane = r340::areaOf(board, "lane.layer");
        auto& row = board.rack().layerLane();
        const auto rowArea = board.getLocalArea(&row, row.getLocalBounds());
        expect(! lane.isEmpty(), "the lane shown");
        expect(rowArea.getBottom() <= board.hintLine().getY(), "the lane above the hint line");
        std::vector<juce::Rectangle<int>> areas;
        for (const auto* card : r340::cards)
        {
            const auto name = "layer." + juce::String(card);
            const auto a = r340::areaOf(board, name);
            expect(rowArea.contains(a), name + " inside the lane: " + a.toString() + " in " + rowArea.toString());
            for (const auto& other : areas)
                expect(! a.intersects(other), name + " over no other card");
            areas.push_back(a);
            for (int k = 1; k <= 12; ++k)
                if (const auto knob = r340::areaOf(board, name + ".knob." + juce::String(k)); ! knob.isEmpty())
                    expect(a.contains(knob), name + ".knob." + juce::String(k) + " inside its card");
        }
    }

    void bigScreens(bool editor, bool two)
    {
        const juce::String where = juce::String(editor ? "Editor" : "Play only") + (two ? ", two layers" : ", one layer");
        beginTest("Every layer big screen inside the panel, clear of the hint line and the keys: " + where);
        auto o = two ? r340::openTwo(1, editor) : r340::open(1, "Basic Saw", editor);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        if (! two)
        {
            o->synth->loadInit();
            board.showPair(editor);
            panel.frameNow();
        }
        juce::StringArray opens;
        if (two)
            for (const auto* card : r340::cards)
                opens.add("layer." + juce::String(card));
        else
            opens.add("row.more");
        if (editor) // Amp Env of the layer picked (openTwo picks layer B)
            opens.add(o->synth->getViewState().tab == 1 ? "card.B.AMPEG" : "card.A.AMPEG");
        for (const auto& name : opens)
        {
            board.rack().closeAll();
            panel.frameNow();
            auto& u = board.rack().unfolded();
            for (int i = 0; i < 4 && ! u.isVisible(); ++i)
                (void) r340::clicked(panel, name == "row.more" ? name : name + ".grow");
            expect(u.isVisible(), name + " opened its big screen (" + where + ")");
            if (! u.isVisible())
                continue;
            const auto at = board.getLocalArea(u.getParentComponent(), u.getBounds());
            const auto hint = board.getLocalArea(board.hintLine().getParentComponent(), board.hintLine().getBounds());
            const auto& keys = board.keysRow();
            const auto keysAt = board.getLocalArea(keys.getParentComponent(), keys.getBounds());
            logMessage(name + " big at " + at.toString() + "; the hint line " + hint.toString() + " (" + where + ")");
            expect(board.getLocalBounds().contains(at), name + ": inside the panel");
            expect(at.getBottom() <= hint.getY(), name + ": above the hint line");
            expect(! keys.isVisible() || ! at.intersects(keysAt), name + ": clear of the keys");
        }
        board.rack().closeAll();
        panel.frameNow();
    }
};

static Release0340FitTests release0340FitTests;

// ---- The stack's heights ------------------------------------------------------------------------------------------------

class Release0340HeightsTests final : public juce::UnitTest
{
public:
    Release0340HeightsTests() : juce::UnitTest("0.34.0: the stack adds up, one layer and two", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        heights();
    }

private:
    void heights()
    {
        beginTest("The fullest two-layer panel 987, the fullest one-layer 912; the panel's own height follows layer B");
        coolsynth::ui::ViewState v;
        v.macrosOpen = true;
        v.lidOpen = true;
        v.playOpen = false;
        v.keysFolded = false;
        v.twoLayers = true;
        expectEquals(v.designHeight(), 987, "two layers: Controls, Editor and Keys");
        logMessage("fullest two-layer: " + juce::String(v.designHeight()));
        v.twoLayers = false;
        expectEquals(v.designHeight(), 912, "one layer: the strip 32 taller, no Layer lane");
        logMessage("fullest one-layer: " + juce::String(v.designHeight()));
        auto o = r340::open(1);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        o->synth->loadInit();
        o->panel->frameNow();
        o->panel->frameNow();
        expectEquals(board.designHeight(), 912, "the panel, one layer");
        expectEquals(board.getHeight(), 912, "laid out at it");
        board.addLayerB();
        board.showPair(true);
        o->panel->frameNow();
        o->panel->frameNow();
        expectEquals(board.designHeight(), 987, "the panel, two layers");
        expectEquals(board.getHeight(), 987, "laid out at it");
    }
};

static Release0340HeightsTests release0340HeightsTests;

// ---- The pictures ---------------------------------------------------------------------------------------------------------

class Snapshots0340Tests final : public juce::UnitTest
{
public:
    Snapshots0340Tests() : juce::UnitTest("PanelSnapshot (0.34.0): one layer and two, the switch, the fullest, the big screens", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            panels(look);
        bigScreens();
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    void panels(int look)
    {
        beginTest("panel-0340-one-layer, -two-layers-b, -switch-added, -switch-removed, -fullest" + lookWords(look));
        auto o = r340::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        o->synth->loadInit();
        panel.frameNow();
        r340::savePicture(*this, r340::shot(panel), "one-layer", look);
        board.addLayerB();
        board.showPair(true);
        panel.frameNow();
        r340::savePicture(*this, r340::shot(panel), "two-layers-b", look);
        board.showTab(0);
        panel.frameNow();
        r340::savePicture(*this, r340::shot(panel), "switch-added", look); // layer A's view, the lane come with B
        board.deleteLayer(1);
        panel.frameNow();
        r340::savePicture(*this, r340::shot(panel), "switch-removed", look); // the lane gone with B
        if (look == 1)
        {
            auto t = r340::openTwo(look);
            if (t->panel == nullptr)
                return;
            // the fullest: two layers, every lane, the Mods lane's second line of tiles
            for (const char* added : { "Env 3", "Layer LFO 1", "Layer LFO 2", "Layer Env", "Chaos", "Pitch bend", "Aftertouch" })
                (void) t->panel->clickForMcp("source.add", std::nullopt, added);
            t->panel->frameNow();
            logMessage("fullest: " + juce::String(t->panel->board().designHeight()) + " high");
            r340::savePicture(*this, r340::shot(*t->panel), "fullest", look);
        }
    }

    void bigScreens()
    {
        beginTest("panel-0340-play-layer-big, -play-more-big, -layer-<card>-big (Ice)");
        {
            auto o = r340::openTwo(1, false);
            if (o->panel == nullptr)
                return;
            auto& u = o->panel->board().rack().unfolded();
            for (int i = 0; i < 4 && ! u.isVisible(); ++i)
                (void) r340::clicked(*o->panel, "layer.voices.grow");
            r340::savePicture(*this, r340::shot(*o->panel), "play-layer-big", 1);
        }
        {
            auto o = r340::open(1, "Basic Saw", false);
            if (o->panel == nullptr)
                return;
            o->synth->loadInit();
            o->panel->frameNow();
            (void) r340::clicked(*o->panel, "row.more");
            r340::savePicture(*this, r340::shot(*o->panel), "play-more-big", 1);
        }
        for (const auto* card : r340::cards)
        {
            auto o = r340::openTwo(1);
            if (o->panel == nullptr)
                return;
            auto& panel = *o->panel;
            auto& u = panel.board().rack().unfolded();
            const auto name = "layer." + juce::String(card);
            for (int i = 0; i < 4 && ! u.isVisible(); ++i)
                (void) r340::clicked(panel, name + ".grow");
            logMessage(name + " big: " + u.headWords().joinIntoString(", "));
            r340::savePicture(*this, r340::shot(panel), "layer-" + juce::String(card) + "-big", 1);
        }
    }
};

static Snapshots0340Tests snapshots0340Tests;
