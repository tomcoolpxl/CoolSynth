// 0.11.0's repair build (D524, "Faults found there"): three faults seen in the running app through its MCP server.
//  - The Volume fader reads "+12.0 dB" while Pinned knob 8 (Volume, its default) reads "0.0 dB". The MiniLab's fader 4 at
//    its top runs the Master to 0 dB and the Boost to +12 dB (D228); the state keeps both (the 0.10.4 session of
//    2026-12-12 19:24 pushed it there). The fader reads its whole travel, knob 8 only the Master Volume.
//  - The Modulation lane starts on Env 3, not used, with a chip: this computer's options keep "view.selectedModulator"
//    as "env3", and the lane gives the chosen source a chip whether it is used or not.
//  - Juno Pad's cards in the last look's colours (Fresh's orange sources and yellow Ladder in Ice): the look switched
//    while Juno Pad showed, and a card binds its knobs' bands and its screen's colour only when its slot changes.
// Each fault is driven through the app's own path: the MiniLab driver's own messages (no port), the app's options
// restored by restoreViewState, the look chosen on Preferences by its MCP names. Groups "Repair (0.11.0): ..." and the
// pictures "PanelSnapshot (0.11.0 repair): ...". The processors and editors live on the heap (MSVC Debug frames).

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/MiniLab3Driver.h"
#include "interface/ViewState.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/ParameterIDs.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Skin.h"

namespace
{
namespace repairFaults
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    namespace ids = coolsynth::parameters::ids;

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

    /** The editor on a factory sound, the lid as the view state has it (closed in a test); `before` runs on the processor
        before the editor is made, as the app's start restores its state and options first. No panel: null. */
    Opened openOn(const juce::String& sound, const std::function<void(SynthAudioProcessor&)>& before = nullptr)
    {
        Opened o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        if (before)
            before(*o.synth);
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
            o.panel->frameNow();
        return o;
    }

    /** The lid open on layer A's tab. */
    void openLidOnA(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        if (! synth.getViewState().lidOpen)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        panel.frameNow();
    }

    juce::String mapLine(const coolsynth::panel::UiMap& map, const juce::String& part)
    {
        for (const auto& e : map.all())
            if (e.name == part)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> areaOf(Board& board, const juce::String& part)
    {
        auto* c = board.map().find(part);
        return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
    }

    Knob* knobNamed(Board& board, const juce::String& part) { return dynamic_cast<Knob*>(board.map().find(part)); }

    int distance(juce::Colour a, juce::Colour b)
    {
        return juce::jmax(std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()), std::abs(a.getBlue() - b.getBlue()));
    }

    // ---- The MiniLab and the MCP ----------------------------------------------------------------------------------

    /** The MiniLab's fader `fader` (0 to 3) sends `value` (0 to 127), as its port brings it: through a driver that opens no
        port (MiniLab3Driver::ForTesting), the message the real one hands its apply(). */
    void miniLabFader(SynthAudioProcessor& synth, int fader, int value)
    {
        namespace ml = coolsynth::midi::minilab3;
        auto driver = std::make_unique<coolsynth::ui::MiniLab3Driver>(synth.getInterfaceModel(), synth, coolsynth::ui::MiniLab3Driver::ForTesting {});
        driver->feedForTesting(juce::MidiMessage::controllerEvent(1, ml::faderControllers[static_cast<std::size_t>(juce::jlimit(0, 3, fader))], value));
    }

    juce::var request(int id, const juce::String& method, const juce::var& params = {})
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("jsonrpc", "2.0");
        o->setProperty("id", id);
        o->setProperty("method", method);
        if (! params.isVoid())
            o->setProperty("params", params);
        return juce::var(o);
    }

    /** get_sound's value of knob `knob` (1 to 8), as the MCP server answers it. */
    juce::String knobValueByMcp(SynthAudioProcessor& synth, int knob)
    {
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(synth, nullptr, nullptr), nullptr);
        (void) server.handleMessage(request(1, "initialize", juce::JSON::parse(R"({"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"t","version":"1"}})")));
        const auto reply = server.handleMessage(request(2, "tools/call", juce::JSON::parse(R"({"name":"get_sound","arguments":{}})")));
        const auto sound = juce::JSON::parse(reply["result"]["content"][0]["text"].toString());
        const auto* macros = sound["macros"].getArray();
        if (macros == nullptr || macros->size() < knob)
            return {};
        return (*macros)[knob - 1]["value"].toString();
    }

    /** What the panel, the map and the MCP say of the Volume fader and knob 8. */
    struct VolumeReading
    {
        juce::String fader, faderLine, knob8, knob8Hint, knob8Line, knob8ByMcp, master, boost, marks;
        bool knob8IsVolume = false;
    };

    VolumeReading readVolume(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        panel.frameNow();
        panel.frameNow();
        auto& board = panel.board();
        VolumeReading r;
        if (auto* fader = knobNamed(board, "fader.volume"))
            r.fader = fader->valueText();
        if (auto* eight = knobNamed(board, "macro.8"))
        {
            r.knob8 = eight->valueText();
            r.knob8Hint = eight->hint();
        }
        r.faderLine = mapLine(board.map(), "fader.volume");
        r.knob8Line = mapLine(board.map(), "macro.8");
        r.knob8ByMcp = knobValueByMcp(synth, 8);
        auto& model = synth.getInterfaceModel();
        auto* target = model.knobTarget(8);
        r.knob8IsVolume = target != nullptr && target->getParameterID() == juce::String(ids::volumeMaster);
        if (auto* p = synth.getValueTreeState().getParameter(ids::volumeMaster))
            r.master = p->getCurrentValueAsText();
        if (auto* p = synth.getValueTreeState().getParameter(ids::masterBoost))
            r.boost = p->getCurrentValueAsText();
        r.marks = board.playStrip().controllerMarksSay();
        return r;
    }

    // ---- The Modulation lane ------------------------------------------------------------------------------------------

    /** The app's start: this computer's options (plugin.options) read back into the view state by the app's own
        restoreViewState, with "view.selectedModulator" as a session stored it. The file is a scratch one, removed. */
    void restoreChosenSource(SynthAudioProcessor& synth, const juce::String& key)
    {
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("coolsynth-repair-view", ".options", false);
        juce::PropertiesFile::Options options;
        options.millisecondsBeforeSaving = -1; // written only when it goes
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        {
            juce::PropertiesFile stored(file, options);
            coolsynth::ui::storeViewState(synth.getViewState(), stored); // every key a session writes
            stored.setValue("view.selectedModulator", key);
            coolsynth::ui::restoreViewState(synth.getViewState(), stored);
        }
        file.deleteFile();
    }

    bool onCards(const juce::String& key) { return key == "env1" || key == "env2"; }

    /** The lane's first source in use in the layer in view, in the chips' order, Env 1 and Env 2 left out (WP34 q6 A:
        they are on the Amp EG and EG cards); empty when none is used. */
    juce::String firstInUse(coolsynth::panel::SourceStrip& strip)
    {
        const auto& all = coolsynth::panel::sources::all();
        for (int i = 0; i < strip.chipCount() && i < static_cast<int>(all.size()); ++i)
            if (! onCards(all[static_cast<std::size_t>(i)].key) && strip.used(i))
                return all[static_cast<std::size_t>(i)].key;
        return {};
    }

    bool usedKey(coolsynth::panel::SourceStrip& strip, const juce::String& key)
    {
        const auto& all = coolsynth::panel::sources::all();
        for (int i = 0; i < strip.chipCount() && i < static_cast<int>(all.size()); ++i)
            if (all[static_cast<std::size_t>(i)].key == key)
                return strip.used(i);
        return false;
    }

    // ---- The cards' colours ---------------------------------------------------------------------------------------------

    /** A card's knobs shown on the board (its knob.1 to knob.16 that are knobs, not choosers). */
    std::vector<Knob*> cardKnobs(Board& board, const juce::String& card)
    {
        std::vector<Knob*> out;
        for (int k = 1; k <= 16; ++k)
            if (auto* knob = knobNamed(board, card + ".knob." + juce::String(k)); knob != nullptr && shownOn(knob, &board))
                out.push_back(knob);
        return out;
    }

    /** The pixels of `image` within `tolerance` of `colour` in each channel, opaque ones only. */
    int pixelsNear(const juce::Image& image, juce::Colour colour, int tolerance)
    {
        if (! image.isValid())
            return 0;
        const juce::Image::BitmapData data(image, juce::Image::BitmapData::readOnly);
        int n = 0;
        for (int y = 0; y < data.height; ++y)
            for (int x = 0; x < data.width; ++x)
                if (const auto c = data.getPixelColour(x, y); c.getAlpha() > 200 && distance(c, colour) <= tolerance)
                    ++n;
        return n;
    }

    /** Juno Pad's cards on layer A's tab and the master's first effect, each with its section's colour in a palette. */
    struct CardHue
    {
        const char* card;
        juce::Colour coolsynth::kit::Palette::* hue;
    };
    const CardHue junoCards[] { { "card.A.G1", &coolsynth::kit::Palette::source }, { "card.A.G2", &coolsynth::kit::Palette::source },
                                { "card.A.P1", &coolsynth::kit::Palette::filter }, { "card.M.F1", &coolsynth::kit::Palette::effect } };

    /** Juno Pad edited as the app had it (Brightness +39 %, Space +100 %), typed on the knobs through their MCP names. */
    void editAsSeen(PanelEditor& panel)
    {
        (void) panel.clickForMcp("brightness", std::nullopt, "39");
        (void) panel.clickForMcp("space", std::nullopt, "100");
        panel.frameNow();
    }

    /** The look chosen on Preferences by its MCP names, as the coordinator did in the app ("prefs.theme.silver" is Ice). */
    void chooseLook(PanelEditor& panel, int theme)
    {
        panel.showPreferences();
        panel.frameNow();
        (void) panel.clickForMcp(theme == 1 ? "prefs.theme.silver" : "prefs.theme.graphite");
        (void) panel.clickForMcp("prefs.close");
        panel.frameNow();
        panel.frameNow();
    }

    // ---- Pictures ---------------------------------------------------------------------------------------------------------

    bool shoot(PanelEditor& panel, const juce::String& name, int theme)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-layout-" + name + (theme == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        if (! out.openedOk())
            return false;
        juce::PNGImageFormat().writeImageToStream(image, out);
        return image.isValid();
    }
}
}

// ---- Fault 1: the Volume fader and knob 8 ------------------------------------------------------------------------------

class RepairVolumeReadsTests final : public juce::UnitTest
{
public:
    RepairVolumeReadsTests() : juce::UnitTest("Repair (0.11.0): the Volume fader, knob 8 and get_sound read one Volume", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        coolsynth::midi::ControllerSetup::instance().useForTesting({}); // no learned control takes the MiniLab's faders
        miniLabAtTheTop();
        belowTheTop();
        restoredState();
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
    }

private:
    void expectOneVolume(const repairFaults::VolumeReading& r, const juce::String& when)
    {
        logMessage(when + ": fader " + r.fader + ", knob 8 " + r.knob8 + ", get_sound knob 8 " + r.knob8ByMcp + ", Master Volume " + r.master
                   + ", Boost " + r.boost + "; marks " + r.marks);
        expect(r.knob8IsVolume, when + ": knob 8 is Volume (pinned there: WP40 has no defaults)");
        expect(r.fader.isNotEmpty() && r.knob8.isNotEmpty(), when + ": both read");
        expectEquals(r.knob8, r.fader, when + ": knob 8 reads as the Volume fader");
        expect(r.knob8Hint.contains(r.fader), when + ": knob 8's hint line says the fader's value " + r.fader + ": " + r.knob8Hint);
        expect(r.knob8Line.contains("= " + r.fader), when + ": read_screen's macro.8 says " + r.fader + ": " + r.knob8Line);
        expect(r.faderLine.contains("= " + r.fader), when + ": read_screen's fader.volume: " + r.faderLine);
        expectEquals(r.knob8ByMcp, r.fader, when + ": get_sound's knob 8 reads as the fader");
    }

    void miniLabAtTheTop()
    {
        using namespace repairFaults;
        beginTest("Juno Pad, the MiniLab connected, its fader 4 at the top (127): the fader, knob 8 and get_sound say +12.0 dB");
        auto o = openOn("Juno Pad");
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& model = synth.getInterfaceModel();
        model.setHardwareConnected(true); // the MiniLab on its driver: its marks F1 to F4 on the faders
        miniLabFader(synth, 3, 127);
        // the condition as seen: the Master at 0 dB and +12 dB of Boost over it (D228), what plays
        expectWithinAbsoluteError(model.masterBoostDb(), 12.0f, 0.01f, "the MiniLab's top: +12 dB of Boost");
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // 0.14.0 (WP40, D566): knob 8 has no default; pinned
        const auto r = readVolume(*o.panel, synth);
        expect(r.marks.contains("F4"), "the MiniLab's F4 on Volume: " + r.marks);
        expectEquals(r.master, juce::String("0.0 dB"), "the Master Volume at its top");
        expectEquals(r.fader, juce::String("+12.0 dB"), "the fader reads what plays, the Boost over 0 dB");
        expectOneVolume(r, "at the top");
        model.setHardwareConnected(false);
    }

    void belowTheTop()
    {
        using namespace repairFaults;
        beginTest("Supersaw, the MiniLab's fader 4 at half (64): no Boost; the fader, knob 8 and get_sound say the Master's value");
        auto o = openOn("Supersaw");
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& model = synth.getInterfaceModel();
        model.setHardwareConnected(true);
        miniLabFader(synth, 3, 64);
        expectEquals(model.masterBoostDb(), 0.0f, "no Boost below the top");
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // WP40: pinned, no default
        const auto r = readVolume(*o.panel, synth);
        expectEquals(r.fader, r.master, "the fader reads the Master Volume");
        expectOneVolume(r, "at half");
        model.setHardwareConnected(false);
    }

    void restoredState()
    {
        using namespace repairFaults;
        beginTest("The app's restored state (the Boost kept from a session that left the MiniLab's fader 4 at the top), Juno Pad: one Volume");
        juce::MemoryBlock state;
        {
            auto before = std::make_unique<SynthAudioProcessor>();
            before->setCurrentProgram(juce::jmax(0, soundNamed("Juno Pad")));
            before->getInterfaceModel().setHardwareConnected(true);
            miniLabFader(*before, 3, 127);
            before->getStateInformation(state);
        }
        auto o = openOn("Supersaw", [&state](SynthAudioProcessor& s)
        {
            s.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            s.getInterfaceModel().setHardwareConnected(true); // connected at the start, nothing moved yet
        });
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        expectWithinAbsoluteError(synth.getInterfaceModel().masterBoostDb(), 12.0f, 0.01f, "the Boost restored with the state");
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // WP40: pinned, no default
        const auto r = readVolume(*o.panel, synth);
        expectEquals(r.fader, juce::String("+12.0 dB"), "the restored fader reads what plays");
        expectOneVolume(r, "restored");
        // and after a sound is loaded (the faders and the Boost stay, D184, D225)
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        synth.pinToKnob(coolsynth::parameters::ids::volumeMaster, 7); // WP40: a sound's pins are its own: pinned again
        expectOneVolume(readVolume(*o.panel, synth), "restored, then Supersaw loaded");
        synth.getInterfaceModel().setHardwareConnected(false);
    }
};

static RepairVolumeReadsTests repairVolumeReadsTests;

// ---- Fault 2: where the Modulation lane starts -------------------------------------------------------------------------

class RepairModLaneStartTests final : public juce::UnitTest
{
public:
    RepairModLaneStartTests() : juce::UnitTest("Repair (0.11.0): the Modulation lane starts on the first source in use", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        startsOnFirstInUse("Juno Pad", {});
        startsOnFirstInUse("Supersaw", {});
        startsOnFirstInUse("Juno Pad", "env1");
        startsOnFirstInUse("Juno Pad", "env2");
        startsOnFirstInUse("Juno Pad", "env3");
        startsOnFirstInUse("Supersaw", "env3");
        startsOnFirstInUse("Juno Pad", "genv");
        afterALoadAndAnAdd();
    }

private:
    /** The lane on layer A's tab against its first source in use; returns that source's key. */
    juce::String checkLane(PanelEditor& panel, SynthAudioProcessor& synth, const juce::String& when)
    {
        using namespace repairFaults;
        auto& board = panel.board();
        auto& strip = board.rack().strip();
        const auto first = firstInUse(strip);
        const auto& chosen = synth.getViewState().selectedModulator;
        const auto* shown = board.rack().modulatorRow().source();
        logMessage(when + ": chosen " + chosen + ", the row on " + (shown != nullptr ? shown->name : juce::String("none")) + ", first in use "
                   + first + "; chips " + strip.shownKeys().joinIntoString(" "));
        expect(first.isNotEmpty(), when + ": the sound uses a source of the lane in layer A");
        expectEquals(chosen, first, when + ": the lane starts on the first source in use");
        expect(shown != nullptr && shown->key == first, when + ": the modulator row on it");
        const auto rowSays = board.rack().modulatorRow().says();
        expect(! rowSays.contains("Not used"), when + ": the row does not say \"Not used\": " + rowSays);
        for (const auto* key : { "env3", "genv" })
            if (! usedKey(strip, key))
                expect(! strip.shownKeys().contains(key), when + ": " + juce::String(key) + ", not used, has no chip: " + strip.shownKeys().joinIntoString(" "));
        for (const auto* key : { "env1", "env2" })
            expect(! strip.shownKeys().contains(key), when + ": " + juce::String(key) + " on its card, no chip");
        return first;
    }

    void startsOnFirstInUse(const juce::String& sound, const juce::String& stored)
    {
        using namespace repairFaults;
        const auto when = sound + (stored.isEmpty() ? juce::String(", a fresh view state") : ", \"" + stored + "\" restored from the options");
        beginTest(when + ": the lane starts on the first source in use; an unused Env 3 or Global Env has no chip");
        auto o = openOn(sound, [stored](SynthAudioProcessor& s)
        {
            if (stored.isNotEmpty())
                restoreChosenSource(s, stored);
        });
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        openLidOnA(*o.panel, *o.synth);
        (void) checkLane(*o.panel, *o.synth, when);
    }

    void afterALoadAndAnAdd()
    {
        using namespace repairFaults;
        beginTest("\"env3\" restored on Juno Pad, then Supersaw loaded: its first source in use; \"+ Add modulator\" Env 3 shows its chip, chosen");
        auto o = openOn("Juno Pad", [](SynthAudioProcessor& s) { restoreChosenSource(s, "env3"); });
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        openLidOnA(panel, synth);
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        panel.frameNow();
        panel.frameNow();
        (void) checkLane(panel, synth, "Supersaw loaded after \"env3\" restored");
        // the player adds Env 3: its chip, chosen, the row on it, "Not used" there as it moves nothing yet
        const auto said = panel.clickForMcp("source.add", std::nullopt, "Env 3");
        expect(said.startsWith("Clicked"), said);
        panel.frameNow();
        auto& strip = panel.board().rack().strip();
        expect(strip.shownKeys().contains("env3"), "Env 3 added: its chip: " + strip.shownKeys().joinIntoString(" "));
        expectEquals(synth.getViewState().selectedModulator, juce::String("env3"), "and chosen");
        const auto* shown = panel.board().rack().modulatorRow().source();
        expect(shown != nullptr && shown->key == "env3", "the modulator row on Env 3");
    }
};

static RepairModLaneStartTests repairModLaneStartTests;

// ---- Fault 3: the cards' colours after the look changes ----------------------------------------------------------------

class RepairCardLookTests final : public juce::UnitTest
{
public:
    RepairCardLookTests() : juce::UnitTest("Repair (0.11.0): the cards take the look chosen while a sound shows", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        openedIn(1);
        switched(0, 1);
        switched(1, 0);
    }

private:
    /** Each card's knobs' bands are the palette's section colour; with `old`, no pixel of the old look's colour is left
        on the card (its knobs' bands and its screen's line). */
    void expectCardsIn(PanelEditor& panel, int theme, std::optional<int> old, const juce::String& when)
    {
        using namespace repairFaults;
        auto& board = panel.board();
        const auto palette = coolsynth::kit::paletteFor(theme);
        for (const auto& c : junoCards)
        {
            const juce::String card(c.card);
            const auto knobs = cardKnobs(board, card);
            expect(! knobs.empty(), when + ": " + card + " shows knobs");
            const auto want = palette.*(c.hue);
            int wrong = 0;
            juce::String seen;
            for (auto* k : knobs)
                if (k->band != want)
                {
                    ++wrong;
                    seen = k->band.toDisplayString(false);
                }
            expectEquals(wrong, 0, when + ": " + card + "'s knob bands in " + want.toDisplayString(false) + (wrong > 0 ? ", one is " + seen : juce::String()));
            if (! old.has_value())
                continue;
            const auto area = areaOf(board, card);
            expect(! area.isEmpty(), when + ": " + card + " on the board");
            if (area.isEmpty())
                continue;
            const auto oldHue = coolsynth::kit::paletteFor(*old).*(c.hue);
            if (oldHue == want) // 0.13.0 (D560): the two looks share the designer's section colours; nothing to tell apart
                continue;
            const auto picture = board.createComponentSnapshot(area, true, 1.0f);
            const int left = pixelsNear(picture, oldHue, 6);
            expectEquals(left, 0, when + ": " + card + " keeps no pixel of the last look's " + oldHue.toDisplayString(false));
        }
    }

    /** 0.32.0 (D647): the load lays the rows out once and may fold the master's first effect; its Open opens it at
        four knobs, so its knobs show for the colours. */
    static void openMasterEffect(PanelEditor& panel)
    {
        if (repairFaults::cardKnobs(panel.board(), "card.M.F1").empty())
            (void) panel.clickForMcp("card.M.F1.open");
        panel.frameNow();
    }

    /** The baseline: Juno Pad edited as seen, the editor opened in the look: the cards in its colours. */
    void openedIn(int theme)
    {
        using namespace repairFaults;
        beginTest("Juno Pad, Brightness +39 % and Space +100 %, the editor opened in Ice: the cards in Ice's colours (no rule of Brightness)");
        auto o = openOn("Juno Pad", [theme](SynthAudioProcessor& s) { s.choosePanelTheme(theme); });
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        editAsSeen(*o.panel);
        expect(o.synth->getValueTreeState().getParameter(ids::brightness)->getCurrentValueAsText().contains("39"),
               "Brightness +39 %: " + o.synth->getValueTreeState().getParameter(ids::brightness)->getCurrentValueAsText());
        openLidOnA(*o.panel, *o.synth);
        openMasterEffect(*o.panel);
        expectCardsIn(*o.panel, theme, std::nullopt, "opened in Ice");
    }

    /** The app's case: Juno Pad shows in one look, the look is switched on Preferences: every card in the new colours. */
    void switched(int from, int to)
    {
        using namespace repairFaults;
        const juce::String names[] { "Fresh", "Ice" };
        const auto when = "switched " + names[from] + " to " + names[to];
        beginTest("Juno Pad, Brightness +39 %, the lid open on layer A in " + names[from] + ", then " + names[to] + " chosen on Preferences: the cards follow");
        auto o = openOn("Juno Pad", [from](SynthAudioProcessor& s) { s.choosePanelTheme(from); });
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        editAsSeen(panel);
        openLidOnA(panel, *o.synth);
        openMasterEffect(panel);
        expectCardsIn(panel, from, std::nullopt, names[from] + " before the switch");
        // the measure finds the old colour before the switch, so its zero after means something
        if (const auto area = areaOf(panel.board(), "card.A.G1"); ! area.isEmpty())
        {
            const auto picture = panel.board().createComponentSnapshot(area, true, 1.0f);
            const int before = pixelsNear(picture, coolsynth::kit::paletteFor(from).source, 6);
            logMessage(names[from] + "'s source colour on card.A.G1 before the switch: " + juce::String(before) + " pixels");
            expect(before > 0, "the measure sees " + names[from] + "'s source colour on the card before the switch");
        }
        chooseLook(panel, to);
        expectEquals(o.synth->panelTheme(), to, "the look chosen");
        expectCardsIn(panel, to, from, when);
        panel.board().setSkin(o.synth->panelTheme(), o.synth->panelValueMarks());
    }
};

static RepairCardLookTests repairCardLookTests;

// ---- The pictures -------------------------------------------------------------------------------------------------------

class RepairFaultsSnapshotTests final : public juce::UnitTest
{
public:
    RepairFaultsSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 repair): the three faults", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The repair's pictures, Ice and Fresh, beside the test program");
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        for (int t = 1; t >= 0; --t) // Ice first, the plain name (D521)
        {
            faderVolume(t);
            modLaneStart(t);
            junoColours(t);
        }
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
    }

private:
    /** The top strip in the fault's condition: Juno Pad, the MiniLab connected, its fader 4 at the top. */
    void faderVolume(int t)
    {
        using namespace repairFaults;
        auto o = openOn("Juno Pad");
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& synth = *o.synth;
        board.setSkin(t, true);
        synth.getInterfaceModel().setHardwareConnected(true);
        miniLabFader(synth, 3, 127);
        expect(shoot(*o.panel, "fader-volume", t), "fader-volume");
        synth.getInterfaceModel().setHardwareConnected(false);
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }

    /** The lid open on Juno Pad with "env3" restored from the options, as the app starts: where the lane starts. */
    void modLaneStart(int t)
    {
        using namespace repairFaults;
        auto o = openOn("Juno Pad", [](SynthAudioProcessor& s) { restoreChosenSource(s, "env3"); });
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& synth = *o.synth;
        board.setSkin(t, true);
        openLidOnA(*o.panel, synth);
        expect(shoot(*o.panel, "modlane-start", t), "modlane-start");
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }

    /** Juno Pad, Brightness +39 %, the lid open, the look switched to `t` on Preferences from the other one. */
    void junoColours(int t)
    {
        using namespace repairFaults;
        auto o = openOn("Juno Pad", [t](SynthAudioProcessor& s) { s.choosePanelTheme(1 - t); });
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        editAsSeen(*o.panel);
        openLidOnA(*o.panel, synth);
        chooseLook(*o.panel, t);
        expect(shoot(*o.panel, "juno-colours", t), "juno-colours");
        o.panel->board().setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static RepairFaultsSnapshotTests repairFaultsSnapshotTests;
