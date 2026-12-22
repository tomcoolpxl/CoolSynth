// 0.34.0 (D664 to D666 and the owner's corrections): the panel. The Layer lane (Output, Range, Voices, Layers) only with
// two layers, in the Editor and in Play; one layer's settings in the strip's low row and its More big screen. Behaviour
// and real faults only (the owner: no checks that pin a pixel): a control moving its setting, Split's undo, Volume on
// the fader, no big screen over the hint line. 2026-12-22: the lane's switch, Unison's three, the envelopes' cards, the
// heights and the pictures went (the panel pictures show them). Processors and editors on the heap, each check in a
// class of its own (MSVC Debug frames).

#include <cmath>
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

    float valueOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->getValue() : -1.0f;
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

// ---- Big screens above the hint line --------------------------------------------------------------------------------------

class Release0340FitTests final : public juce::UnitTest
{
public:
    Release0340FitTests() : juce::UnitTest("0.34.0: the Layer lane's cards fit; a big screen never over the hint line or the keys", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        for (const bool editor : { true, false })
            for (const bool two : { true, false })
                bigScreens(editor, two);
    }

private:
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
