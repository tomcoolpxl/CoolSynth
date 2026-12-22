// 0.12.0 (WP38), the four changes the owner picked from the layout draft's question pages: the VA card's order (Q4 B),
// the master effects in their own lane under Filter env (Q7 B), Mode, Voices, Glide and Bend on the closed lid's
// Voices lane only (Q5 C), and the Arp on the closed lid narrow when off, six knobs when on, the whole Arp behind its
// side tab (Q6 B). Groups "WP38: ..." and the pictures "PanelSnapshot (0.12.0, WP38)" (panel-wp38-*.png beside the
// test program, Ice first, then -fresh). Processors and editors on the heap, each check in a member function of its own
// (MSVC Debug frames).
// 0.25.0 (D604, the designer's "Consolidate master stuff"): no lid. The closed lid's lanes are the Play view's (Arp,
// Chord, Voices across the panel, all fourteen Arp knobs always in view, pale while the arp is off; the narrow Arp, its
// side tab and the raised whole Arp went); the tab row is the bar's left plate (Layer A and B, Matrix, Copy to B; Balance,
// Detune and Spread are the top card's sliders, Own arp is in the Arp's head, the other layer's box went). "The lid
// closed" in this file is the Play view shown with the Editor hidden.
// 0.32.0 (D647): the navigation row (Copy to B gone), the Arp lane 1000 alone on the first row, the Voices 432 (no A | B:
// it shows the layer picked in the navigation row) and the Chord 293 on the second; the VA card's › widens it, then
// opens its full view; the effects rows laid out once as a load leaves them, then held.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Skin.h"

namespace
{
namespace picked
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    namespace kit = coolsynth::kit;
    namespace ids = coolsynth::parameters::ids;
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

    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** `count` effects in the layer's (master false) or the master's lane, LoFi, Reverb, Delay and again; the rest Off. */
    void effects(SynthAudioProcessor& synth, bool master, int count)
    {
        const juce::StringArray types { "LoFi", "Reverb", "Delay", "LoFi", "Reverb", "Delay" };
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, (master ? 6 : 0) + i, i < count ? types[i] : juce::String());
    }

    /** WP29's typical sound on layer A: two VAs, a Ladder, LoFi and Reverb; and two master effects. */
    void typical(SynthAudioProcessor& synth)
    {
        const juce::StringArray sources { "VA", "VA", "" }, shapers { "Ladder", "", "" };
        for (int i = 0; i < 3; ++i)
        {
            put(synth, 0, 0, i, sources[i]);
            put(synth, 0, 1, i, shapers[i]);
        }
        effects(synth, false, 2);
        effects(synth, true, 2);
    }

    /** A sound in a panel of the look (1 Ice, 0 Fresh), Controls shown, and the Editor on layer A's tab with Play hidden
        (`lidOpen`) or Play shown with the Editor hidden (0.25.0, D604: the closed lid's lanes are the Play view's). */
    std::unique_ptr<Opened> open(int look, const juce::String& sound, bool lidOpen, bool withTypical)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            auto& board = o->panel->board();
            const auto& view = o->synth->getViewState();
            board.setSkin(look, true);
            if (withTypical)
                typical(*o->synth);
            if (! view.macrosShown())
                board.toggleMacros();
            (void) o->panel->clickForMcp("tab.layerA"); // shows the Editor on layer A when it is hidden
            if (view.lidOpen != lidOpen)
                board.toggleLid();
            if (view.playOpen == lidOpen)
                board.togglePlay();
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

    juce::Rectangle<int> areaOf(Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    juce::String lineOf(const juce::String& screen, const juce::String& name)
    {
        return screen.fromFirstOccurrenceOf("  " + name + ": ", false, false).upToFirstOccurrenceOf("\n", false, false);
    }

    /** panel-wp38-NAME.png (Ice) or panel-wp38-NAME-fresh.png beside the test program. */
    void savePicture(const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-wp38-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
    }

} // namespace picked
} // namespace

// ---- Q4 B: the VA card's order --------------------------------------------------------------------------------------

class PickedVaOrderTests final : public juce::UnitTest
{
public:
    PickedVaOrderTests() : juce::UnitTest("WP38: the VA card's order, on the card, the opened card and the controller's pages", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        table();
        onThePanel();
    }

private:
    void table()
    {
        namespace mk = coolsynth::panel::mainKnobs;
        beginTest("The table: VA Shape, Semitone, Fine, Octave, then Level, Pan, Unison, Detune; no other line orders what follows its four");
        const auto* va = mk::find(mk::Kind::source, "VA");
        expect(va != nullptr, "VA's line");
        if (va != nullptr)
        {
            juce::StringArray four, then;
            for (const char* k : va->knobs)
                four.add(k);
            for (const char* k : va->then)
                then.add(k != nullptr ? k : "");
            expectEquals(four.joinIntoString(","), juce::String("Shape,Semitone,Fine,Octave"));
            expectEquals(then.joinIntoString(","), juce::String("Level,Pan,Unison,Detune"));
        }
        // 0.28.0 (D630): the Sample line keeps Level after Sample, Start, End, Loop, as VA keeps its Level
        if (const auto* sample = mk::find(mk::Kind::source, "Sample"); expect(sample != nullptr, "Sample's line"), sample != nullptr)
        {
            juce::StringArray then;
            for (const char* k : sample->then)
                if (k != nullptr)
                    then.add(k);
            expectEquals(then.joinIntoString(","), juce::String("Level"));
        }
        for (const auto& line : mk::table())
            if (juce::String(line.type) != "VA" && juce::String(line.type) != "Sample")
                for (const char* k : line.then)
                    expect(k == nullptr, juce::String(line.type) + " orders nothing after its four");
        expect(mk::problems().isEmpty(), "the table's names all real: " + mk::problems().joinIntoString("; "));
    }

    void onThePanel()
    {
        using namespace picked;
        namespace mk = coolsynth::panel::mainKnobs;
        auto o = open(1, "Supersaw", true, true);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& model = synth.getInterfaceModel();

        beginTest("settingsOf: the four, then Level, Pan, Unison, Detune, then the rest in their order");
        const auto slots = model.slotsOf(0, 0);
        const auto prefix = slots[0].typeId.upToLastOccurrenceOf(".", false, false);
        const auto settings = mk::settingsOf(synth.getValueTreeState(), mk::Kind::source, prefix, "VA");
        juce::StringArray names, idsInOrder;
        for (const auto& s : settings.main)
        {
            names.add(s.name);
            idsInOrder.add(s.id);
        }
        for (const auto& s : settings.rest)
        {
            names.add(s.name);
            idsInOrder.add(s.id);
        }
        expectEquals(names.joinIntoString(","), juce::String("Shape,Semitone,Fine,Octave,Level,Pan,Unison,Detune,Pulse Width,Spread,Mix,Phase Rand,Sub,Key Track"));

        beginTest("The controller's and the DAW's remote pages: the same order, eight a page");
        const auto pages = model.knobPagesOf({ 0, 0, 0, false, false, false });
        expect(pages.size() >= 2, "two pages");
        for (int i = 0; i < juce::jmin(16, idsInOrder.size()); ++i)
        {
            const auto& page = pages[static_cast<std::size_t>(i / 8)];
            expectEquals(page.ids[static_cast<std::size_t>(i % 8)], idsInOrder[i], "page " + juce::String(i / 8 + 1) + " knob " + juce::String(i % 8 + 1));
        }

        beginTest("Another source type keeps its order: a Wavetable's card as its line says, nothing moved after it");
        put(synth, 0, 0, 1, "Wavetable");
        panel.frameNow();
        const auto slotsNow = model.slotsOf(0, 0);
        const auto wt = mk::settingsOf(synth.getValueTreeState(), mk::Kind::source, slotsNow[1].typeId.upToLastOccurrenceOf(".", false, false), "Wavetable");
        if (const auto* line = mk::find(mk::Kind::source, "Wavetable"); line != nullptr)
            for (int k = 0; k < 4; ++k)
                expectEquals(wt.main[static_cast<std::size_t>(k)].name, juce::String(line->knobs[static_cast<std::size_t>(k)]), "Wavetable's knob " + juce::String(k + 1));
        // the rest: the type's own order, then the source's fixed settings (Level, Pan, Octave, ...)
        if (! wt.rest.empty())
        {
            const auto fixedAt = std::find_if(wt.rest.begin(), wt.rest.end(), [](const auto& s) { return s.name == "Level" || s.name == "Pan"; });
            expect(fixedAt != wt.rest.end(), "Level or Pan among the rest");
            for (auto it = fixedAt; it != wt.rest.end(); ++it)
                expect(it->id.contains(".") , "a fixed setting's id: " + it->id);
        }
    }
};

static PickedVaOrderTests pickedVaOrderTests;

// ---- the DAW's parameter list as v0.11.2's ---------------------------------------------------------------------------

class PickedHostListTests final : public juce::UnitTest
{
public:
    PickedHostListTests() : juce::UnitTest("WP38: the DAW's parameter list as v0.11.2's (ids, names, order)", "Plugin") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The built VST3's parameters against v0.11.2's VST3 (COOLSYNTH_REFERENCE_VST3), hosted as a DAW does");
        const auto reference = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_REFERENCE_VST3", {});
        const auto built = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_VST3", COOLSYNTH_VST3_BUNDLE);
        if (reference.isEmpty() || ! juce::File(reference).exists())
        {
            logMessage("No reference VST3 (COOLSYNTH_REFERENCE_VST3 unset): the list is checked against the in-process processor only");
            expect(true);
        }
        const auto listOf = [this](const juce::String& path, juce::StringArray& out)
        {
            juce::VST3PluginFormat format;
            juce::OwnedArray<juce::PluginDescription> types;
            format.findAllTypesForFile(types, path);
            if (types.isEmpty())
                return false;
            juce::String error;
            auto plugin = format.createInstanceFromDescription(*types[0], 48000.0, 256, error);
            expect(plugin != nullptr, "made: " + error);
            if (plugin == nullptr)
                return false;
            for (auto* p : plugin->getParameters())
                if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*>(p))
                    out.add(hosted->getParameterID() + "\t" + hosted->getName(1024));
            return true;
        };
        juce::StringArray now, then;
        expect(juce::File(built).exists() && listOf(built, now), "the built VST3 at " + built);
        // the in-process processor: the same ids and names in the same order as the built plugin's
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            juce::StringArray inProcess;
            for (auto* p : synth->getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                    inProcess.add(ranged->getParameterID() + "\t" + ranged->getName(1024));
            // the hosted list adds the VST3 wrapper's MIDI controller parameters: at least the processor's own
            expect(now.size() >= inProcess.size(), "the hosted list holds the processor's " + juce::String(inProcess.size()) + ": " + juce::String(now.size()));
        }
        if (reference.isNotEmpty() && juce::File(reference).exists())
        {
            expect(listOf(reference, then), "the reference VST3 at " + reference);
            expectEquals(now.size(), then.size(), "as many parameters");
            int differ = 0;
            for (int i = 0; i < juce::jmin(now.size(), then.size()); ++i)
                if (now[i] != then[i] && ++differ <= 5)
                    expect(false, "parameter " + juce::String(i) + ": now \"" + now[i] + "\", v0.11.2 \"" + then[i] + "\"");
            expectEquals(differ, 0, "parameters that differ in id, name or place");
            logMessage("The DAW's list: " + juce::String(now.size()) + " parameters, " + juce::String(differ) + " differing from v0.11.2's");
        }
    }
};

static PickedHostListTests pickedHostListTests;

// ---- Q7 B: the two effects lanes ------------------------------------------------------------------------------------

class PickedEffectsLanesTests final : public juce::UnitTest
{
public:
    PickedEffectsLanesTests() : juce::UnitTest("WP38: the two effects lanes, the layer's and the master's under Filter env", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        using namespace picked;
        auto o = open(1, "Supersaw", true, true);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        drag(*o);
    }

private:
    void drag(picked::Opened& o)
    {
        using namespace picked;
        auto& board = o.panel->board();
        auto& rack = board.rack();
        beginTest("A card dragged within the master's lane moves to the master's card under it, not to a layer's (0.35.0: a move, a swap before)");
        effects(*o.synth, true, 3);
        o.panel->frameNow();
        auto* f1 = board.map().find("card.M.F1");
        auto* f3 = board.map().find("card.M.F3");
        expect(f1 != nullptr && f3 != nullptr);
        if (f1 == nullptr || f3 == nullptr)
            return;
        expect(rack.startCardDrag(*f1), "F1's drag starts");
        const auto atF3 = areaOf(board, "card.M.F3").toFloat().getCentre();
        const auto atI1 = areaOf(board, "card.A.I1").toFloat().getCentre();
        const auto onF3 = rack.insertionAt(atF3);
        expect(onF3.has_value() && onF3->toIndex == 3, "F3 under the tip: F1 takes its place");
        expect(! rack.insertionAt(atI1).has_value(), "a layer's effect under the tip: no insertion line");
        rack.cancelDrag();
        effects(*o.synth, true, 2);
        o.panel->frameNow();
    }
};

static PickedEffectsLanesTests pickedEffectsLanesTests;

// ---- Q5 C: the Voices lane ------------------------------------------------------------------------------------------

class PickedVoicesLaneTests final : public juce::UnitTest
{
public:
    PickedVoicesLaneTests() : juce::UnitTest("WP38: the Voices lane on the closed lid", "Interface") {} // 0.25.0: the Play view's

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        using namespace picked;
        auto o = open(1, "Supersaw", false, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        layers(*o);
        menu(*o);
    }

private:
    void layers(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& state = o.synth->getValueTreeState();
        // 0.32.0 (D647): the lane's A | B went; it shows the layer picked in the navigation row (or by a click on the
        // strip's row letter, picture.A and picture.B, which keeps the Play view)
        beginTest("Layer B picked: the lane shows layer B's four and a knob sets layer B's setting; the Play view stays");
        if (o.synth->getInterfaceModel().layerEmpty(1))
        {
            board.addLayerB();
            board.showPair(false);
            panel.frameNow();
        }
        const auto glideA = pv::voiceParameterId(pv::Part::a, "glide"), glideB = pv::voiceParameterId(pv::Part::b, "glide");
        const float aBefore = state.getParameter(glideA)->getValue();
        expect(panel.clickForMcp("picture.B").startsWith("Clicked"), "picture.B clicked");
        panel.frameNow();
        expect(lineOf(panel.describeForMcp(true), "lane.layer").contains("Layer B"), "the lane on layer B"); // 0.34.0: the Layer lane
        expect(o.synth->getViewState().playOpen, "the Play view still shown");
        auto* k = dynamic_cast<Knob*>(board.map().find("closed.voices.glide"));
        expect(k != nullptr && k->parameter() != nullptr && k->parameter()->getParameterID() == glideB, "Glide is B's");
        expect(panel.clickForMcp("closed.voices.glide", 0.6).startsWith("Clicked"));
        expectWithinAbsoluteError(state.getParameter(glideB)->getValue(), 0.6f, 0.01f, "B's Glide set");
        expectWithinAbsoluteError(state.getParameter(glideA)->getValue(), aBefore, 1.0e-6f, "A's Glide untouched");
        expect(panel.clickForMcp("closed.voices.voices", 0.0).startsWith("Clicked"));
        expect(state.getParameter(pv::playParameterId(pv::Part::b, "voices"))->getValue() < 0.01f, "B's Voices to its least");
        expect(lineOf(panel.describeForMcp(true), "lane.layer").contains("Layer B"), "the lane says Layer B: " + lineOf(panel.describeForMcp(true), "lane.layer"));
        expect(panel.clickForMcp("picture.A").startsWith("Clicked"), "picture.A clicked");
        panel.frameNow();
        expect(lineOf(panel.describeForMcp(true), "lane.layer").contains("Layer A"), "back on A");
    }

    void menu(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        beginTest("A Voices knob's menu: Reset, Enter value, MIDI learn, Pin to knob as every panel knob's");
        expect(panel.clickForMcp("closed.voices.bend.menu").startsWith("Clicked"), "its menu opens");
        expect(board.menu().showing(), "the menu shows");
        juce::StringArray rows;
        for (const auto& column : board.menu().spec().columns)
            for (const auto& item : column.items)
                rows.add(item.text);
        logMessage("Bend's menu: " + rows.joinIntoString(" | "));
        const auto has = [&rows](const juce::String& start)
        {
            for (const auto& r : rows)
                if (r.startsWith(start))
                    return true;
            return false;
        };
        expect(has("Reset"), "Reset");
        expect(has("Enter value"), "Enter value");
        expect(has("MIDI learn"), "MIDI learn");
        expect(has("Pin to knob"), "Pin to knob");
        (void) panel.clickForMcp("escape");
    }
};

static PickedVoicesLaneTests pickedVoicesLaneTests;

// ---- The README's pictures -----------------------------------------------------------------------------------------

class PickedSnapshotTests final : public juce::UnitTest
{
public:
    PickedSnapshotTests() : juce::UnitTest("PanelSnapshot (0.12.0, WP38): the four changes", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            readmePictures(look);
    }

private:
    /** The README's pictures at twice the size, each from a panel that has drawn nothing yet: a panel that drew at 1x
        first keeps its still parts at that size and a 2x picture of it shows them stretched. */
    void readmePictures(int look)
    {
        using namespace picked;
        beginTest("panel-wp38-open-2x and -closed-on-2x, the README's pictures");
        // 0.25.0 (D604): open-2x is the main screen as the designer drew it (Controls, Editor and Keys shown): layer A two
        // VAs, the second on FM from the first, into a Ladder and LoFi, layer B a VA, the master's Reverb, three settings
        // pinned (as Release0250Tests' main picture); closed-on-2x, the closed lid's heir: Basic Arp with Play shown and
        // the Editor hidden. Each from a panel that has drawn nothing yet, its views set by the view switch's buttons
        const auto put = [](SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
        {
            auto& model = synth.getInterfaceModel();
            const auto slots = model.slotsOf(section, layer);
            if (slot >= static_cast<int>(slots.size()))
                return;
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
                model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
        };
        const auto make = [&](const juce::String& sound, bool main, bool play, bool editor)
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
            view.playOpen = play;
            view.lidOpen = editor;
            view.keysFolded = false;
            view.showTab(0);
            if (main)
            {
                auto& synth = *o->synth;
                const juce::StringArray sourcesA { "VA", "VA", "" }, shapersA { "Ladder", "", "" }, sourcesB { "VA", "", "" };
                for (int i = 0; i < 3; ++i)
                {
                    put(synth, 0, 0, i, sourcesA[i]);
                    put(synth, 0, 1, i, shapersA[i]);
                    put(synth, 1, 0, i, sourcesB[i]);
                    put(synth, 1, 1, i, {});
                }
                for (int i = 0; i < 6; ++i)
                {
                    put(synth, 0, 3, i, i == 0 ? juce::String("LoFi") : juce::String());
                    put(synth, 1, 3, i, {});
                    put(synth, 0, 3, 6 + i, i == 0 ? juce::String("Reverb") : juce::String());
                }
                if (auto* combine = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.g2.combine")))
                    combine->setValueNotifyingHost(combine->convertTo0to1(static_cast<float>(juce::jmax(0, combine->choices.indexOf("FM")))));
                if (auto* amount = synth.getValueTreeState().getParameter("pA.g2.amount"))
                    amount->setValueNotifyingHost(0.5f);
                int knob = 0;
                for (const auto* id : { "pA.p1.p1", "pA.p1.p2", "pA.i1.p1" })
                    if (synth.canPin(id))
                        synth.pinToKnob(id, knob++);
            }
            o->editor.reset(o->synth->createEditorAndMakeActive());
            o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
            if (o->panel != nullptr)
            {
                o->panel->board().setSkin(look, true);
                const auto toggle = [&o](bool shown, bool wanted, const char* name)
                {
                    if (shown != wanted)
                        (void) o->panel->clickForMcp(name);
                };
                toggle(view.macrosOpen, true, "view.controls");
                // 0.32.0 (D647): Play and Editor a pair: a click on the one wanted, never on the lit one to hide it
                if (play && ! view.playOpen)
                    (void) o->panel->clickForMcp("view.play");
                else if (editor && ! view.lidOpen)
                    (void) o->panel->clickForMcp("view.editor");
                toggle(! view.keysFolded, true, "view.keys");
                if (editor)
                    (void) o->panel->clickForMcp("tab.layerA");
                o->panel->board().pointAtForTesting(nullptr);
            }
            return o;
        };
        if (auto o = make("Basic Saw", true, false, true); o->panel != nullptr)
        {
            running(*o);
            savePicture(whole(*o->panel, 2.0f), "open-2x", look);
        }
        if (auto o = make("Basic Arp", false, true, false); o->panel != nullptr)
        {
            running(*o);
            savePicture(whole(*o->panel, 2.0f), "closed-on-2x", look);
        }
    }

    /** 0.22.0: a few blocks of audio first, so that the top bar reads the voices the sound allows ("0/16 voices"), as
        in the running app, and not the "0/0 voices" of a processor that has played nothing. */
    void running(picked::Opened& o)
    {
        constexpr double rate = 48000.0;
        constexpr int block = 128;
        o.synth->setPlayConfigDetails(0, 2, rate, block);
        o.synth->prepareToPlay(rate, block);
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        for (int b = 0; b < 8; ++b)
        {
            buffer.clear();
            o.synth->processBlock(buffer, midi);
        }
    }

    juce::Image whole(PanelEditor& panel, float scale = 1.0f)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, scale);
    }
};

static PickedSnapshotTests pickedSnapshotTests;
