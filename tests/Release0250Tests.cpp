// 0.25.0 (D604, D605, D606): the designer's newest page on the app. The view switch's four buttons (Controls, Play,
// Editor, Keys), each its own section, the window's height their stack's sum, kept per computer with the old keys
// read once; the Play view's lanes holding everything the closed lid held; the top card's six sliders on their old
// settings (fine drag, reset, the MCP, their values in their boxes, three filling from the centre, no setting added);
// the MCP's new parts and the parts that went; the main screen's boxes written for a comparison with the designer's
// screenshot (panel-0250-measures.txt); and the pictures "PanelSnapshot (0.25.0): ..." (panel-0250-*.png beside the
// test program, Ice first, then -fresh). Processors and editors on the heap, each check in a member function of its
// own (MSVC Debug frames).
// 0.32.0 (D647): Play and Editor are one pair, exactly one on, so the view switch's combinations are 8 (Controls, the
// pair, Keys), not 16; the Voices card's A | B and Copy to B went; an empty layer B is "+ Layer B" in the navigation row.

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

#if JUCE_MSVC
 #define R250_TEST_APART __declspec(noinline)
#else
 #define R250_TEST_APART
#endif

namespace
{
namespace r250
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    using coolsynth::panel::PlayStrip;
    namespace kit = coolsynth::kit;
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;
    namespace top = coolsynth::panel::topLayout;

    // the top card's sliders by their map names, and their settings (PlayStrip::bindKnobs); 0.25.0 had six, 0.34.0 (D667)
    // keeps Brightness and Space in the low row (Balance, Detune, Spread and Glide went to the Layer lane)
    const std::array<const char*, 2> sliderIds { "brightness", "space" };
    constexpr int sliderCount = static_cast<int>(sliderIds.size());

    juce::String settingOfSlider(int j)
    {
        return j == 0 ? juce::String(ids::brightness) : juce::String(ids::space);
    }

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    void setNormalised(SynthAudioProcessor& synth, const juce::String& id, float normalised)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(normalised);
    }

    void choose(SynthAudioProcessor& synth, const juce::String& id, const juce::String& word)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id)))
            choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(juce::jmax(0, choice->choices.indexOf(word)))));
    }

    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    void layerOf(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        for (int i = 0; i < 3; ++i)
        {
            put(synth, layer, 0, i, sources[i]);
            put(synth, layer, 1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(synth, layer, 3, i, inserts[i]);
    }

    void masterOf(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, 6 + i, effects[i]);
    }

    /** The main screen as the designer drew it: layer A two VAs, the second on FM from the first, into a Ladder and
        LoFi; layer B a VA; the master's Reverb; three settings pinned (the Ladder's Cutoff and Resonance, LoFi's first). */
    void mainSound(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        layerOf(synth, 1, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        masterOf(synth, { "Reverb", "", "", "", "", "" });
        choose(synth, "pA.g2.combine", "FM");
        setNormalised(synth, "pA.g2.amount", 0.5f);
        int knob = 0;
        for (const auto* id : { "pA.p1.p1", "pA.p1.p2", "pA.i1.p1" })
            if (synth.canPin(id))
                synth.pinToKnob(id, knob++);
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The views as asked, each by its button where it differs (view.controls, view.play, view.editor, view.keys).
        0.32.0 (D647): Play and Editor are one pair, exactly one on: `play` picks Play, else the Editor (`editor` is
        then on; a caller asks for one of the two). */
    void setViews(Opened& o, bool controls, bool play, bool editor, bool keys)
    {
        juce::ignoreUnused(editor);
        auto& view = o.synth->getViewState();
        if (view.macrosOpen != controls)
            (void) o.panel->clickForMcp("view.controls");
        if (play && ! view.playOpen)
            (void) o.panel->clickForMcp("view.play");
        else if (! play && ! view.lidOpen)
            (void) o.panel->clickForMcp("view.editor");
        if (view.keysFolded == keys)
            (void) o.panel->clickForMcp("view.keys");
        o.panel->frameNow();
    }

    /** A few blocks of audio, so the top bar reads the voices the sound allows, as in the running app (0.22.0). */
    void running(SynthAudioProcessor& synth)
    {
        constexpr double rate = 48000.0;
        constexpr int block = 128;
        synth.setPlayConfigDetails(0, 2, rate, block);
        synth.prepareToPlay(rate, block);
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        for (int b = 0; b < 8; ++b)
        {
            buffer.clear();
            synth.processBlock(buffer, midi);
        }
    }

    /** A panel of the look (1 Ice, 0 Fresh) on `sound`, the main sound set when `main`, the views as asked, layer A's
        tab, nothing pointed at. Null panel when the editor is not the panel. */
    std::unique_ptr<Opened> open(int look, bool controls, bool play, bool editor, bool keys, bool main = true, const juce::String& sound = "Basic Saw")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = controls;
        view.playOpen = play; // 0.32.0 (D647): the pair, exactly one on
        view.lidOpen = ! play;
        juce::ignoreUnused(editor);
        view.keysFolded = ! keys;
        view.showTab(0);
        if (main)
            mainSound(*o->synth);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
            running(*o->synth);
            setViews(*o, controls, play, editor, keys);
            if (! play) // a layer's button shows the Editor, so only in the Editor view
                (void) o->panel->clickForMcp("tab.layerA");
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

    juce::MouseEvent mouseOn(Knob& k, juce::Point<float> p, juce::Point<float> down, bool dragged, juce::ModifierKeys mods = {}, int clicks = 1)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, mods.withFlags(dragged ? juce::ModifierKeys::leftButtonModifier : 0), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &k, &k, now, down,
                                now, clicks, dragged);
    }

    // the Play view's parts: everything the closed lid held (D604); 0.29.0: the designer's note of 20 December's Arp,
    // Chord and Voices (no pattern screen, no chord keys, no Own arp); 0.32.0 (D647): the Voices card's A | B went (it
    // shows the layer picked in the navigation row)
    const char* const playParts[] { "lane.arp", "arp.on", "arp.latch", "arp.rate", "arp.pattern", "arp.octaves", "arp.gate", "arp.swing", "arp.chance",
                                    "lane.chord", "chord.on", "chord.learn", "chord.type", "chord.strum",
                                    "arp.layers.a", "arp.layers.b", "arp.layers.ab" };
    // 0.34.0 (D665): the Voices lane went to the Layer lane, under the Play lanes (and the Editor's first): its strip and
    // the Voices card's four, by their old second names; Accent, Threshold and Slide show when the card is widened
    const char* const layerParts[] { "closed.voices.mode", "closed.voices.voices", "closed.voices.glide", "closed.voices.bend" };
} // namespace r250

    namespace kit = coolsynth::kit;
    namespace top = coolsynth::panel::topLayout;
} // namespace

// ---- The view switch -----------------------------------------------------------------------------------------------

class ViewSwitch0250Tests final : public juce::UnitTest
{
public:
    ViewSwitch0250Tests() : juce::UnitTest("View switch (0.25.0)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        eachItsOwn();
        everyCombination();
        keptPerComputer();
        oldKeys();
    }

private:
    R250_TEST_APART void eachItsOwn()
    {
        auto o = r250::open(1, true, false, true, true, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& view = o->synth->getViewState();
        const auto state = [&view] { return std::array<bool, 4> { view.macrosOpen, view.playOpen, view.lidOpen, ! view.keysFolded }; };
        const std::array<const char*, 4> names { "view.controls", "view.play", "view.editor", "view.keys" };
        // Controls and Keys: each an on/off button of its own
        for (const std::size_t i : { std::size_t { 0 }, std::size_t { 3 } })
        {
            beginTest(juce::String(names[i]) + " toggles its own section only, and back");
            const auto before = state();
            const auto said = o->panel->clickForMcp(names[i]);
            expect(said.startsWith("Clicked"), said.substring(0, 120));
            o->panel->frameNow();
            const auto after = state();
            for (std::size_t k = 0; k < after.size(); ++k)
                expect(after[k] == (k == i ? ! before[k] : before[k]), juce::String(names[i]) + " moved " + names[k] + (k == i ? " (its own)" : " (not its own)"));
            (void) o->panel->clickForMcp(names[i]);
            o->panel->frameNow();
            expect(state() == before, juce::String(names[i]) + " back");
        }
        // 0.32.0 (D647): Play and Editor are one pair, exactly one on: a click on view.play turns the Editor off, a click
        // on view.editor turns it back; a click on the lit one keeps it; Controls and Keys untouched
        beginTest("view.play turns the Editor off, view.editor back; a click on the lit one keeps it");
        const auto before = state();
        expect(before[2] && ! before[1], "the Editor view at first");
        expect(o->panel->clickForMcp("view.editor").startsWith("Clicked"), "view.editor (lit) clicked");
        o->panel->frameNow();
        expect(state() == before, "a click on the lit Editor keeps it");
        expect(o->panel->clickForMcp("view.play").startsWith("Clicked"), "view.play clicked");
        o->panel->frameNow();
        const auto play = state();
        expect(play[1] && ! play[2], "Play on, the Editor off");
        expect(play[0] == before[0] && play[3] == before[3], "Controls and Keys untouched by the pair");
        expect(o->panel->clickForMcp("view.play").startsWith("Clicked"), "view.play (lit) clicked");
        o->panel->frameNow();
        expect(state() == play, "a click on the lit Play keeps it");
        expect(o->panel->clickForMcp("view.editor").startsWith("Clicked"), "view.editor clicked");
        o->panel->frameNow();
        expect(state() == before, "view.editor back: the Editor on, Play off");
    }

    R250_TEST_APART void everyCombination()
    {
        auto o = r250::open(1, true, false, true, true, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        auto& view = o->synth->getViewState();
        logMessage("the modulation lane's lines: " + juce::String(view.modulatorLines) + (view.modulatorRowFolded ? ", the settings card folded" : ""));
        // 0.32.0 (D647): Play and Editor a pair, exactly one on: the 8 combinations of Controls, the pair and Keys
        for (int mask = 0; mask < 8; ++mask)
        {
            const bool c = (mask & 1) != 0, p = (mask & 2) != 0, e = ! p, k = (mask & 4) != 0;
            const auto words = juce::String("Controls ") + (c ? "on" : "off") + ", Play " + (p ? "on" : "off") + ", Editor " + (e ? "on" : "off") + ", Keys " + (k ? "on" : "off");
            beginTest(words + ": the sections shown as asked");
            r250::setViews(*o, c, p, e, k);
            if (e && view.tab != 0)
                (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
            expect(view.macrosOpen == c && view.playOpen == p && view.lidOpen == e && view.keysFolded == ! k, "the view state: " + words);
            expect(board.playStrip().macroStrip().isVisible() == c, words + ": the pinned row");
            expect(board.arpBox().isVisible() == p, words + ": the Play lanes");
            expect(board.rack().row(0).isVisible() == e && board.rack().row(2).isVisible() == e, words + ": the editor's lanes");
            expect(board.keysRow().isVisible() == k, words + ": the keys");
            expect(board.playStrip().lidRow().isVisible(), words + ": the bar always");
        }
    }

    R250_TEST_APART void keptPerComputer()
    {
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-0250-views.settings");
        // 0.32.0 (D647): Play and Editor a pair, exactly one on: the 8 states there are; a state with both or neither
        // reads back as the Editor (below)
        for (int mask = 0; mask < 8; ++mask)
        {
            const bool c = (mask & 1) != 0, p = (mask & 2) != 0, e = ! p, k = (mask & 4) != 0;
            beginTest("Kept per computer and read back: Controls " + juce::String(c ? "on" : "off") + ", Play " + (p ? "on" : "off") + ", Editor "
                      + (e ? "on" : "off") + ", Keys " + (k ? "on" : "off"));
            file.deleteFile();
            {
                juce::PropertiesFile options(file, juce::PropertiesFile::Options());
                // an older version's keys there before: written over, taken out
                options.setValue("view.pinnedOpen", ! c);
                options.setValue("view.closedMacrosShown", ! c);
                coolsynth::ui::ViewState view;
                view.macrosOpen = c;
                view.playOpen = p;
                view.lidOpen = e;
                view.keysFolded = ! k;
                coolsynth::ui::storeViewState(view, options);
                expect(! options.containsKey("view.pinnedOpen") && ! options.containsKey("view.closedMacrosShown"), "the old keys taken out");
                expect(options.containsKey("view.controlsShown") && options.containsKey("view.playShown") && options.containsKey("view.editorShown"),
                       "the four views' keys");
                coolsynth::ui::ViewState back;
                back.macrosOpen = ! c;
                back.playOpen = ! p;
                back.lidOpen = ! e;
                back.keysFolded = k;
                coolsynth::ui::restoreViewState(back, options);
                expect(back.macrosOpen == c && back.playOpen == p && back.lidOpen == e && back.keysFolded == ! k, "read back as kept");
            }
            file.deleteFile();
        }
        beginTest("Kept with Play and Editor both on or both off (before 0.32.0): read back as the Editor");
        for (const bool both : { true, false })
        {
            file.deleteFile();
            {
                juce::PropertiesFile options(file, juce::PropertiesFile::Options());
                options.setValue("view.playShown", both);
                options.setValue("view.editorShown", both);
                coolsynth::ui::ViewState back;
                back.playOpen = true;
                back.lidOpen = false;
                coolsynth::ui::restoreViewState(back, options);
                expect(back.lidOpen && ! back.playOpen, juce::String(both ? "both" : "neither") + " kept: the Editor");
            }
            file.deleteFile();
        }
    }

    R250_TEST_APART void oldKeys()
    {
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-0250-oldkeys.settings");
        struct Case
        {
            int pinnedOpen, closedMacrosShown; // -1: not kept
            bool controls;
        };
        for (const auto& c : { Case { 0, 1, false }, Case { 1, 0, false }, Case { 0, 0, false }, Case { 1, 1, true }, Case { -1, -1, true }, Case { -1, 0, false }, Case { 0, -1, false } })
        {
            const auto words = "view.pinnedOpen " + juce::String(c.pinnedOpen < 0 ? "not kept" : c.pinnedOpen == 1 ? "true" : "false") + ", view.closedMacrosShown "
                               + (c.closedMacrosShown < 0 ? "not kept" : c.closedMacrosShown == 1 ? "true" : "false");
            beginTest("An older version's keys (" + words + "): Controls " + (c.controls ? "on" : "off") + ", Play off, Editor on");
            file.deleteFile();
            {
                juce::PropertiesFile options(file, juce::PropertiesFile::Options());
                if (c.pinnedOpen >= 0)
                    options.setValue("view.pinnedOpen", c.pinnedOpen == 1);
                if (c.closedMacrosShown >= 0)
                    options.setValue("view.closedMacrosShown", c.closedMacrosShown == 1);
                options.setValue("view.keysFolded", true);
                coolsynth::ui::ViewState view;
                view.macrosOpen = ! c.controls;
                view.playOpen = true;
                view.lidOpen = false;
                coolsynth::ui::restoreViewState(view, options);
                expect(view.macrosOpen == c.controls, words + ": Controls");
                expect(! view.playOpen, words + ": Play hidden at first");
                expect(view.lidOpen, words + ": the lid was never kept, so Editor shown");
                expect(view.keysFolded, words + ": the keys' fold is Keys");
                // once kept by this version, its own key wins over the old ones
                options.setValue("view.controlsShown", ! c.controls);
                coolsynth::ui::restoreViewState(view, options);
                expect(view.macrosOpen == ! c.controls, words + ": view.controlsShown read before the old keys");
            }
            file.deleteFile();
        }
    }
};

static ViewSwitch0250Tests viewSwitch0250Tests;

// ---- The sliders ---------------------------------------------------------------------------------------------------

class Sliders0250Tests final : public juce::UnitTest
{
public:
    Sliders0250Tests() : juce::UnitTest("Sliders (0.25.0)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = r250::open(1, true, false, true, true, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        // 0.34.0: the sliders are two layers' form (one layer's low row has small knobs): layer A copied into B
        o->synth->copyLayer(0, 1);
        o->panel->frameNow();
        bound(*o);
        dragged(*o);
        fromTheMcp(*o);
        nothingAdded(*o);
    }

private:
    using Knob = coolsynth::controls::Knob;

    Knob* sliderOf(r250::Opened& o, int j)
    {
        return dynamic_cast<Knob*>(o.panel->board().map().find(r250::sliderIds[static_cast<std::size_t>(j)]));
    }

    R250_TEST_APART void bound(r250::Opened& o)
    {
        beginTest("The sliders by name (0.34.0: Brightness and Space), on their settings; both fill from the centre");
        auto& board = o.panel->board();
        const auto knobs = board.playStrip().knobs();
        expectEquals(static_cast<int>(knobs.size()), 14, "8 macros, 2 sliders, 4 faders (0.34.0)");
        for (int j = 0; j < r250::sliderCount; ++j)
        {
            const juce::String name = r250::sliderIds[static_cast<std::size_t>(j)];
            auto* k = sliderOf(o, j);
            expect(k != nullptr, name + " a knob in the map");
            if (k == nullptr)
                continue;
            expect(static_cast<int>(knobs.size()) > 8 + j && knobs[static_cast<std::size_t>(8 + j)] == k, name + " is knobs()[" + juce::String(8 + j) + "]");
            expect(k->parameter() != nullptr && k->parameter()->getParameterID() == r250::settingOfSlider(j),
                   name + " on " + r250::settingOfSlider(j) + ": " + (k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String("none")));
            expect(r250::shownOn(k, &board), name + " shown");
            expect(k->fader && k->placement.has_value() && k->placement->track.getWidth() > k->placement->track.getHeight(), name + " a lying slider");
            expectWithinAbsoluteError(k->bandFrom, 0.5f, 1.0e-6f, name + " fills from the centre");
        }
    }

    R250_TEST_APART void dragged(r250::Opened& o)
    {
        for (int j = 0; j < r250::sliderCount; ++j)
        {
            const juce::String name = r250::sliderIds[static_cast<std::size_t>(j)];
            beginTest(name + ": a drag 40 to the right moves it 40 / 180 of its travel, with Shift 40 / 800; a double-click resets it");
            auto* k = sliderOf(o, j);
            expect(k != nullptr && k->parameter() != nullptr && k->placement.has_value(), name);
            if (k == nullptr || k->parameter() == nullptr || ! k->placement.has_value())
                continue;
            auto* p = k->parameter();
            const auto from = k->placement->track.getCentre().withX(k->placement->track.getX() + 4.0f);
            const auto drag = [&](juce::ModifierKeys mods)
            {
                p->setValueNotifyingHost(0.2f);
                o.panel->frameNow();
                const float before = p->getValue();
                k->mouseDown(r250::mouseOn(*k, from, from, false, mods));
                k->mouseDrag(r250::mouseOn(*k, from.translated(20.0f, 0.0f), from, true, mods));
                k->mouseDrag(r250::mouseOn(*k, from.translated(40.0f, 0.0f), from, true, mods));
                k->mouseUp(r250::mouseOn(*k, from.translated(40.0f, 0.0f), from, true, mods));
                o.panel->frameNow();
                return p->getValue() - before;
            };
            const float plain = drag({});
            const float fine = drag(juce::ModifierKeys::shiftModifier);
            logMessage(name + ": plain " + juce::String(plain, 4) + ", fine " + juce::String(fine, 4));
            expect(plain > 0.0f && fine > 0.0f, name + ": right is up");
            expect(fine < plain, name + ": the fine drag moves less: " + juce::String(fine, 4) + " against " + juce::String(plain, 4));
            // 0.25.0: check on the first run (a setting with steps lands on its stops)
            expectWithinAbsoluteError(plain, 40.0f / Knob::dragPixels, 0.02f, name + ": plain 40 / 180");
            expectWithinAbsoluteError(fine, 40.0f / Knob::fineDragPixels, 0.01f, name + ": fine 40 / 800");
            p->setValueNotifyingHost(0.9f);
            o.panel->frameNow();
            k->mouseDoubleClick(r250::mouseOn(*k, from, from, false, {}, 2));
            o.panel->frameNow();
            // 0.25.0: check on the first run (the model's reset: the setting's default)
            expectWithinAbsoluteError(p->getValue(), p->getDefaultValue(), 1.0e-3f, name + ": a double-click resets it to its default, " + p->getCurrentValueAsText());
        }
    }

    R250_TEST_APART void fromTheMcp(r250::Opened& o)
    {
        beginTest("set_values through the MCP sets them by their settings' ids, the sliders follow; a click with a value by their map names");
        auto& synth = *o.synth;
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(synth, [shown = o.editor.get()] { return static_cast<juce::Component*>(shown); }, nullptr), nullptr);
        for (int j = 0; j < r250::sliderCount; ++j)
        {
            const juce::String name = r250::sliderIds[static_cast<std::size_t>(j)];
            auto* k = sliderOf(o, j);
            if (k == nullptr || k->parameter() == nullptr)
            {
                expect(false, name);
                continue;
            }
            auto* p = k->parameter();
            p->setValueNotifyingHost(0.5f);
            const auto text = p->getText(0.25f, 64);
            auto* values = new juce::DynamicObject();
            values->setProperty(p->getParameterID(), text);
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("values", juce::var(values));
            auto* params = new juce::DynamicObject();
            params->setProperty("name", "set_values");
            params->setProperty("arguments", juce::var(arguments));
            auto* message = new juce::DynamicObject();
            message->setProperty("jsonrpc", "2.0");
            message->setProperty("id", 40 + j);
            message->setProperty("method", "tools/call");
            message->setProperty("params", juce::var(params));
            const auto reply = server.handleMessage(juce::var(message));
            const auto said = reply["result"]["content"][0]["text"].toString();
            logMessage(name + ": set_values " + p->getParameterID() + " = " + text + ": " + said.substring(0, 120));
            expect(! static_cast<bool>(reply["result"]["isError"]), name + ": " + said.substring(0, 120));
            o.panel->frameNow();
            // 0.25.0: check on the first run (the text read back lands on the value it was written from)
            expectWithinAbsoluteError(p->getValue(), 0.25f, 0.02f, name + ": its setting at " + p->getCurrentValueAsText());
            expectWithinAbsoluteError(k->value(), p->getValue(), 1.0e-3f, name + ": the slider shows it");

            const auto clicked = o.panel->clickForMcp(name, 0.75);
            expect(clicked.startsWith("Clicked " + name), clicked.substring(0, 120));
            o.panel->frameNow();
            expectWithinAbsoluteError(p->getValue(), 0.75f, 1.0e-3f, name + ": clicked to 0.75");
            p->setValueNotifyingHost(p->getDefaultValue());
        }
        o.panel->frameNow();
    }

    R250_TEST_APART void nothingAdded(r250::Opened& o)
    {
        beginTest("Nothing added to the host's list: as many parameters as the list of 0.9.5 holds");
        juce::StringArray kept;
        kept.addLines(juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/host-parameters-0.9.5.txt").loadFileAsString());
        kept.removeEmptyStrings();
        int settings = 0;
        for (const auto& line : kept)
            if (! line.startsWith("program"))
                ++settings;
        expect(settings > 1000, "the 0.9.5 list read");
        expectEquals(o.synth->getParameters().size(), settings, "the host's parameters");
        auto other = std::make_unique<SynthAudioProcessor>();
        expectEquals(o.synth->getParameters().size(), other->getParameters().size(), "an editor open adds none");
    }
};

static Sliders0250Tests sliders0250Tests;

// ---- The MCP's parts -----------------------------------------------------------------------------------------------

class McpParts0250Tests final : public juce::UnitTest
{
public:
    McpParts0250Tests() : juce::UnitTest("MCP parts (0.25.0)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        // the sound as it loads: nothing edited; the Play view (0.32.0, D647: Play and Editor a pair), so the Play lanes'
        // parts show
        auto o = r250::open(1, true, true, false, true, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        named(*o);
        pictured(*o);
        clicked(*o);
    }

private:
    // the bar's and the top bar's new parts, the sliders, the Play lanes' parts
    juce::StringArray newParts() const
    {
        juce::StringArray out { "view.controls", "view.play", "view.editor", "view.keys", "sound.previous", "sound.name", "sound.next", "sound.save",
                                "sound.revert", "scope.lock", "top.arp", "prefs", "sound.list", "list.browse" };
        for (const auto* s : r250::sliderIds)
            out.add(s);
        for (const auto* s : r250::playParts)
            out.add(s);
        for (const auto* s : r250::layerParts)
            out.add(s);
        return out;
    }

    /** The name in the map, or the name its alias leads to. */
    juce::String entryOf(coolsynth::panel::UiMap& map, const juce::String& name) const
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return name;
        for (const auto& a : map.allAliases())
            if (a.alias == name)
                return a.name;
        return {};
    }

    R250_TEST_APART void named(r250::Opened& o)
    {
        beginTest("read_screen names every new part (an alias by the part it leads to)");
        auto& map = o.panel->board().map();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*o.synth, [shown = o.editor.get()] { return static_cast<juce::Component*>(shown); }, nullptr), nullptr);
        auto* params = new juce::DynamicObject();
        params->setProperty("name", "read_screen");
        params->setProperty("arguments", juce::var(new juce::DynamicObject()));
        auto* message = new juce::DynamicObject();
        message->setProperty("jsonrpc", "2.0");
        message->setProperty("id", 60);
        message->setProperty("method", "tools/call");
        message->setProperty("params", juce::var(params));
        const auto screen = server.handleMessage(juce::var(message))["result"]["content"][0]["text"].toString();
        expect(screen.isNotEmpty(), "read_screen answered");
        for (const auto& name : newParts())
        {
            const auto entry = entryOf(map, name);
            expect(entry.isNotEmpty() && map.find(name) != nullptr, name + " in the map");
            expect(entry.isNotEmpty() && screen.contains("  " + entry + ": "), "read_screen names " + name + (entry != name ? " (as " + entry + ")" : juce::String()));
        }
        const std::array<std::pair<const char*, const char*>, 6> aliases { { { "sound.save", "play.save" }, { "sound.revert", "play.revert" }, { "top.arp", "play.arp" },
                                                                             { "lid", "view.editor" }, { "pinned", "view.controls" }, { "macros", "view.controls" } } };
        for (const auto& [alias, target] : aliases)
            expect(map.find(alias) != nullptr && map.find(alias) == map.find(target), juce::String(alias) + " leads to " + target);
    }

    R250_TEST_APART void pictured(r250::Opened& o)
    {
        beginTest("screenshot of each new part by its name");
        juce::String error;
        (void) o.panel->clickForMcp("sound.name"); // the sound list's popup open: sound.list and list.browse show
        o.panel->frameNow();
        expect(o.panel->board().soundListOpen(), "the sound list's popup open");
        for (const auto& name : newParts())
        {
            error.clear();
            const auto picture = o.panel->pictureForMcp(name, 1.0f, error);
            expect(picture.isValid(), name + " pictured: " + error);
        }
        (void) o.panel->board().closeSoundList();
        o.panel->frameNow();
        // and through the server's screenshot tool, as a client calls it
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*o.synth, [shown = o.editor.get()] { return static_cast<juce::Component*>(shown); }, nullptr), nullptr);
        for (const auto* name : { "view.play", "scope.lock" }) // 0.34.0: no tab.balance with one layer
        {
            auto* arguments = new juce::DynamicObject();
            arguments->setProperty("area", name);
            arguments->setProperty("zoom", 1);
            auto* params = new juce::DynamicObject();
            params->setProperty("name", "screenshot");
            params->setProperty("arguments", juce::var(arguments));
            auto* message = new juce::DynamicObject();
            message->setProperty("jsonrpc", "2.0");
            message->setProperty("id", 61);
            message->setProperty("method", "tools/call");
            message->setProperty("params", juce::var(params));
            const auto reply = server.handleMessage(juce::var(message));
            expect(! static_cast<bool>(reply["result"]["isError"]) && reply["result"]["content"][0]["data"].toString().isNotEmpty(),
                   juce::String("the screenshot tool on ") + name + ": " + reply["result"]["content"][0]["text"].toString());
        }
    }

    R250_TEST_APART void clicked(r250::Opened& o)
    {
        beginTest("click reaches each new part by its name");
        auto& panel = *o.panel;
        auto& board = panel.board();
        const auto reach = [&](const juce::String& name, std::optional<double> value = {})
        {
            const auto said = panel.clickForMcp(name, value);
            logMessage(name + ": " + said.substring(0, 140));
            expect(! said.startsWith("Nothing called"), name + " reached: " + said.substring(0, 140));
            panel.frameNow();
            return said;
        };
        // the views: Controls and Keys each twice, back as it was
        for (const auto* name : { "view.controls", "view.keys" })
        {
            const int before = board.getHeight();
            expect(reach(name).startsWith("Clicked"), name);
            expect(board.getHeight() != before, juce::String(name) + ": the height moved");
            (void) reach(name);
            expectEquals(board.getHeight(), before, juce::String(name) + ": back");
        }
        // 0.32.0 (D647): Play and Editor a pair: the lit one keeps it, the other swaps them, the lit one back
        {
            const bool playLit = o.synth->getViewState().playOpen;
            const juce::String lit = playLit ? "view.play" : "view.editor", other = playLit ? "view.editor" : "view.play";
            const int before = board.getHeight();
            expect(reach(lit).startsWith("Clicked"), lit);
            expectEquals(board.getHeight(), before, lit + ": lit, kept");
            expect(reach(other).startsWith("Clicked"), other);
            expect(board.getHeight() != before, other + ": the height moved");
            (void) reach(lit);
            expectEquals(board.getHeight(), before, lit + ": back");
        }
        // Save and Revert, grey and idle while nothing is edited (before anything below edits the sound)
        (void) reach("sound.save");
        (void) reach("sound.revert");
        expect(! board.saveSound().showing(), "Save sound not opened while nothing is edited");
        // the scope's padlock: locked and back
        const bool locked = board.playStrip().scopeLocked();
        (void) reach("scope.lock");
        expect(board.playStrip().scopeLocked() != locked, "scope.lock locks the scope");
        (void) reach("scope.lock");
        expect(board.playStrip().scopeLocked() == locked, "and unlocks it");
        // the Arp button by its new name
        (void) reach("top.arp");
        (void) reach("top.arp");
        // the sound list: the name opens it, list.browse opens the browser, Escape closes it
        (void) reach("sound.name");
        expect(board.soundListOpen(), "sound.name opens the sound list's popup");
        (void) reach("sound.list");
        (void) reach("list.browse");
        expect(board.browser().showing(), "list.browse opens the browser");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        if (board.soundListOpen())
            (void) board.closeSoundList();
        // the gear
        (void) reach("prefs");
        expect(board.prefs().showing(), "the gear opens Preferences");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        // the sliders and the Play lanes' knobs take a value, their switches a click
        for (const auto* name : r250::sliderIds)
            expect(reach(name, 0.5).startsWith("Clicked"), name);
        if (! o.synth->getViewState().playOpen)
            (void) panel.clickForMcp("view.play");
        panel.frameNow();
        for (const auto* name : r250::playParts)
        {
            auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(name));
            (void) reach(name, k != nullptr && ! k->pill ? std::optional<double>(0.5) : std::optional<double>());
        }
        for (const auto* name : r250::layerParts) // 0.34.0 (D665): the Layer lane's
        {
            auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(name));
            (void) reach(name, k != nullptr && ! k->pill ? std::optional<double>(0.5) : std::optional<double>());
        }

        if (board.arpBox().isVisible() && board.map().find("chord.learn") != nullptr)
            (void) panel.clickForMcp("escape"); // a Learn left listening
        // the sounds before and after, last: each loads a sound
        (void) reach("sound.next");
        (void) reach("sound.previous");
    }
};

static McpParts0250Tests mcpParts0250Tests;
