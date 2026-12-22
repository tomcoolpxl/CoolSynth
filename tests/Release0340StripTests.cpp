// 0.34.0 (D662, D666, D667): the strip's low row, the About box under the logo and Preferences' version line. The
// checks, each a UnitTest class of its own. 2026-12-22: the low row's places, Save's lamp drawn, the pointer's segment,
// the tall tiles' pictures, Unison's pale knob and the pictures "PanelSnapshot (0.34.0 strip)" went (the panel pictures
// show them). Processors and editors on the heap (MSVC Debug frames).

#include <array>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "BuildInfo.h"
#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/AboutBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

namespace
{
namespace r340s
{
    using coolsynth::panel::Board;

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

    /** A panel of the look (1 Ice, 0 Fresh): Controls, the Editor and Keys shown, layer A picked. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Saw")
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
        view.playOpen = false;
        view.lidOpen = true;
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

    /** Layer A copied into layer B: two layers, the low row one line. */
    void twoLayersOf(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        synth.copyLayer(0, 1);
        panel.frameNow();
    }

    /** Layer B taken out: one layer, the low row two lines. */
    void oneLayer(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        synth.emptyLayer(1);
        panel.frameNow();
    }

    juce::MouseEvent mouseOn(juce::Component& c, juce::Point<float> p)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p, now, 1, false);
    }
}
}

namespace tl340 = coolsynth::panel::topLayout;

// ---- Save and Revert dim with nothing edited --------------------------------------------------------------------------

class Release0340SaveLampTests final : public juce::UnitTest
{
public:
    Release0340SaveLampTests() : juce::UnitTest("0.34.0: Save and Revert dim with nothing to save, Save's lamp while edited, the pointer's segment lighter (D667)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = r340s::open(1);
        expect(o->panel != nullptr, "the panel");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& strip = board.playStrip();

        beginTest("As loaded: Save and Revert dim, Save's lamp dark, a click does nothing");
        expect(! strip.editedDrawn(), "not edited");
        expect(r340s::readOf(panel, "play.save").contains("lamp dark") && r340s::readOf(panel, "play.save").contains("does nothing"), r340s::readOf(panel, "play.save"));
        expect(r340s::readOf(panel, "play.revert").contains("dim"), r340s::readOf(panel, "play.revert"));
        const auto nameBefore = o->synth->getPatchName();
        (void) r340s::clicked(panel, "sound.revert");
        expectEquals(o->synth->getPatchName(), nameBefore, "Revert did nothing");
        expect(! board.saveSound().showing(), "Save opened nothing");
    }
};

static Release0340SaveLampTests release0340SaveLampTests;

// ---- The About box under the logo; Preferences' version line --------------------------------------------------------

class Release0340AboutTests final : public juce::UnitTest
{
public:
    Release0340AboutTests() : juce::UnitTest("0.34.0: the logo opens the About box with the build's version; Preferences says it at its foot (D662)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = r340s::open(1);
        expect(o->panel != nullptr, "the panel");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& about = board.playStrip().aboutBox();
        const auto version = "Version " + coolsynth::build::getVersion();

        beginTest("The logo a button with its hint; a click opens the About box with BuildInfo's version");
        auto& logo = board.playStrip().logo();
        expect(logo.getMouseCursor() == juce::MouseCursor(juce::MouseCursor::PointingHandCursor), "a pointing hand over it");
        expect(! about.showing(), "closed at first");
        expect(r340s::clicked(panel, "logo") && about.showing(), "the logo's click opens it");
        expectEquals(coolsynth::panel::AboutBox::versionWords(), version);
        expect(r340s::readOf(panel, "about.version").contains(version), "about.version: " + r340s::readOf(panel, "about.version"));
        expect(r340s::readOf(panel, "about.box").contains("CoolSynth"), "about.box: " + r340s::readOf(panel, "about.box"));
        expect(! r340s::areaOf(board, "about.close").isEmpty(), "Close shown");

        beginTest("Close, Escape and a press outside close it; the logo's click again too");
        expect(r340s::clicked(panel, "about.close") && ! about.showing(), "Close");
        expect(board.map().find("about.box") == nullptr, "its names gone while closed");
        (void) r340s::clicked(panel, "logo");
        expect(about.showing(), "open again");
        expect(about.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && ! about.showing(), "Escape");
        (void) r340s::clicked(panel, "logo");
        about.pressedAt(board.localPointToGlobal(juce::Point<int>(640, 700)), &board);
        expect(! about.showing(), "a press outside");
        (void) r340s::clicked(panel, "logo");
        (void) r340s::clicked(panel, "logo");
        expect(! about.showing(), "the logo's second click closes it");

        beginTest("Preferences' foot holds the same version line (prefs.version)");
        auto& prefs = board.prefs();
        prefs.show();
        panel.frameNow();
        expect(prefs.showing(), "Preferences open");
        expectEquals(prefs.versionShown(), version, "the version line");
        expect(r340s::readOf(panel, "prefs.version").contains(version), "prefs.version: " + r340s::readOf(panel, "prefs.version"));
        prefs.hide();
        panel.frameNow();
        expect(board.map().find("prefs.version") == nullptr, "out of the map while closed");
    }
};

static Release0340AboutTests release0340AboutTests;

// ---- One layer: the low row's two lines of eight small knobs (one-layer-row-2, variant K) -----------------------------

class Release0340OneLayerRowTests final : public juce::UnitTest
{
public:
    Release0340OneLayerRowTests() : juce::UnitTest("0.34.0: with one layer the low row's grid of small knobs; a layer added or taken out switches it, no value moves", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = r340s::open(1);
        expect(o->panel != nullptr, "the panel");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& strip = board.playStrip();
        r340s::oneLayer(panel, *o->synth);
        expect(! strip.twoLayerForm(), "one layer: the low row two lines");
        const auto& names = coolsynth::panel::PlayStrip::rowNames();

        beginTest("A row knob moves its setting (the wheel on Pan); Mode, Glide mode and Priority show their choice's name");
        auto* pan = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("row.pan"));
        expect(pan != nullptr && pan->parameter() != nullptr, "row.pan a knob with its setting");
        if (pan != nullptr && pan->parameter() != nullptr)
        {
            expectEquals(pan->parameter()->getParameterID(), juce::String("pA.mix.pan"));
            const float before = pan->parameter()->getValue();
            static_cast<juce::Component&>(*pan).mouseWheelMove(r340s::mouseOn(*pan, pan->getLocalBounds().getCentre().toFloat()), { 0.0f, 0.234375f, false, false, false });
            panel.frameNow();
            expect(pan->parameter()->getValue() > before, "the wheel turned Pan up");
            pan->parameter()->setValueNotifyingHost(before);
            panel.frameNow();
        }
        for (const auto* n : { "row.mode", "row.glideMode", "row.priority" })
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(n)); k != nullptr && k->parameter() != nullptr)
                expectEquals(k->shownValue(), k->parameter()->getCurrentValueAsText(), juce::String(n) + ": its choice's name");
        expect(board.map().find("glide") == board.map().find("row.glide"), "glide leads to row.glide");
        expect(board.map().find("closed.voices.mode") == board.map().find("row.mode"), "closed.voices.mode leads to row.mode");

        beginTest("One layer, two, one again: the forms switch, no value changes");
        auto& state = o->synth->getValueTreeState();
        std::vector<std::pair<juce::String, float>> before;
        for (int i = 0; i < names.size(); ++i)
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(names[i])); k != nullptr && k->parameter() != nullptr)
                before.emplace_back(k->parameter()->getParameterID(), k->parameter()->getValue());
        expectEquals(static_cast<int>(before.size()), 15, "fifteen settings");
        r340s::twoLayersOf(panel, *o->synth);
        expect(strip.twoLayerForm(), "two layers");
        expect(board.map().find("row.pan") == nullptr, "the row's names gone with two layers");
        r340s::oneLayer(panel, *o->synth);
        expect(! strip.twoLayerForm(), "one layer again");
        for (const auto& [id, value] : before)
            if (auto* p = state.getParameter(id))
                expectWithinAbsoluteError(p->getValue(), value, 1.0e-6f, id + " unchanged");
    }
};

static Release0340OneLayerRowTests release0340OneLayerRowTests;
