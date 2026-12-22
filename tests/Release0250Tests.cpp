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

    // the top card's six sliders by their map names, and the settings they were before 0.25.0 (the lid's three boxes and
    // the Always plate's three knobs; PlayStrip::bindKnobs)
    const std::array<const char*, 6> sliderIds { "tab.balance", "tab.detune", "tab.spread", "glide", "brightness", "space" };

    juce::String settingOfSlider(int j)
    {
        switch (j)
        {
            case 0: return pv::layerBalanceParameterId;
            case 1: return pv::layerDetuneParameterId;
            case 2: return pv::layerSpreadParameterId;
            case 3: return pv::voiceParameterId(pv::Part::a, "glide"); // layer A's tab in view
            case 4: return ids::brightness;
            default: return ids::space;
        }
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

    /** The type of a slot (layer A's) with the widest name in the chip's lettering (Inter SemiBold 10), Off left out. */
    juce::String widestType(SynthAudioProcessor& synth, int section, int slot)
    {
        const auto slots = synth.getInterfaceModel().slotsOf(section, 0);
        juce::String best;
        float most = -1.0f;
        if (slot < static_cast<int>(slots.size()))
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
                for (const auto& t : choice->choices)
                    if (t != "Off")
                        if (const float w = kit::shapedWidth(kit::cssFont(kit::Face::labelBold, 10.0f), t); w > most)
                        {
                            most = w;
                            best = t;
                        }
        return best;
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

    /** The engine's limit: each row three VAs, three filters, the Amp and six inserts (13 chips), the four links flags
        (FM, Sync, Ring, FM), the master's six effects in three columns; the widest names. */
    void fullestSound(SynthAudioProcessor& synth)
    {
        const auto filter = widestType(synth, 1, 0), effect = widestType(synth, 3, 0), master = widestType(synth, 3, 6);
        for (int layer = 0; layer < 2; ++layer)
            layerOf(synth, layer, { "VA", "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
        masterOf(synth, { master, master, master, master, master, master });
        const std::array<std::pair<const char*, const char*>, 4> links { { { "pA.g2", "FM" }, { "pA.g3", "Sync" }, { "pB.g2", "Ring" }, { "pB.g3", "FM" } } };
        for (const auto& [slot, mode] : links)
        {
            choose(synth, juce::String(slot) + ".combine", mode);
            setNormalised(synth, juce::String(slot) + ".amount", 0.5f);
        }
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

    /** A named part's box on the board, when it shows. */
    std::optional<juce::Rectangle<float>> areaOf(Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds()).toFloat();
        return std::nullopt;
    }

    /** What the whole board draws (each visible component, its still pictures included), in the board's pixels. */
    std::vector<kit::DrawnPart> drawnOnBoard(Board& board)
    {
        std::vector<kit::DrawnPart> out, list;
        juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            const auto at = board.getLocalPoint(&c, juce::Point<int>()).toFloat();
            list.clear();
            kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                    s->paintStill(g);
                else
                    c.paint(g);
            }
            kit::listDrawnParts(nullptr);
            for (auto p : list)
            {
                p.area = p.area + at;
                out.push_back(p);
            }
            for (auto* child : c.getChildren())
                visit(*child);
        };
        for (auto* child : board.getChildren())
            visit(*child);
        return out;
    }

    /** panel-0250-NAME.png (Ice) or panel-0250-NAME-fresh.png beside the test program. */
    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0250-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    /** The whole board after a frame, `scale` times its size. */
    juce::Image whole(PanelEditor& panel, float scale = 1.0f)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, scale);
    }

    /** The board's height for these views: the stack's sum from TopLayout and ViewState's designHeights (the top bar and
        card 232, the bar 47, Controls 10 + 76, Play 10 + 204 (192 before 0.29.0), Editor 523 with its second line of tiles and its folded
        settings card as the view has them, the hint line 12 + 26, the keys 68 or the band's 6; 0.25.1). */
    int stackHeight(bool controls, bool play, bool editor, bool keys, const coolsynth::ui::ViewState& view)
    {
        namespace h = coolsynth::ui::designHeights;
        double sum = top::stripHeight + top::barHeight;
        if (controls)
            sum += top::sectionGap + top::pinnedLaneHeight;
        if (play)
            sum += top::sectionGap + top::playLanesHeight;
        if (editor)
            sum += h::editorLanes + (view.modulatorLines >= 2 ? h::modulatorLine : 0.0) - (view.modulatorRowFolded ? h::modulatorRowFolded : 0.0);
        sum += h::effectsToHint + h::hintLine;
        sum += keys ? h::keys : h::keysHidden;
        return juce::roundToInt(sum);
    }

    juce::MouseEvent mouseOn(Knob& k, juce::Point<float> p, juce::Point<float> down, bool dragged, juce::ModifierKeys mods = {}, int clicks = 1)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, mods.withFlags(dragged ? juce::ModifierKeys::leftButtonModifier : 0), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &k, &k, now, down,
                                now, clicks, dragged);
    }

    juce::String box(juce::Rectangle<float> r)
    {
        return juce::String(r.getX(), 2) + " " + juce::String(r.getY(), 2) + " " + juce::String(r.getWidth(), 2) + " " + juce::String(r.getHeight(), 2);
    }

    // the Play view's parts: everything the closed lid held (D604); 0.29.0: the designer's note of 20 December's Arp,
    // Chord and Voices (no pattern screen, no chord keys, no Own arp); 0.32.0 (D647): the Voices card's A | B went (it
    // shows the layer picked in the navigation row)
    const char* const playParts[] { "lane.arp", "arp.on", "arp.latch", "arp.rate", "arp.pattern", "arp.octaves", "arp.gate", "arp.swing", "arp.chance",
                                    "lane.chord", "chord.on", "chord.learn", "chord.type", "chord.strum",
                                    "arp.layers.a", "arp.layers.b", "arp.layers.ab", "lane.voices", "closed.voices.mode", "closed.voices.voices", "closed.voices.glide", "closed.voices.bend",
                                    "closed.voices.accent", "closed.voices.threshold", "closed.voices.slide" };

    /** A name's words in the map (its valueText), or empty. */
    juce::String wordsIn(coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }
    // Euclid, Offset and the two loops: in the map and in view, pale unless Euclid is on
    const char* const playMore[] { "arp.rhythm", "arp.rotation", "arp.steps", "arp.pulses", "arp.noteSteps", "arp.notePulses" };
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
        defaults();
        eachItsOwn();
        everyCombination();
        keptPerComputer();
        oldKeys();
        playHoldsTheLid();
    }

private:
    R250_TEST_APART void defaults()
    {
        beginTest("Defaults: Controls, Editor and Keys shown, Play hidden; 994 high");
        coolsynth::ui::ViewState fresh;
        expect(fresh.macrosOpen && fresh.lidOpen && ! fresh.keysFolded && ! fresh.playOpen, "a new view state");
        expectEquals(fresh.designHeight(), 994, "the start's height (the pinned row 76, his card with no plate round it; 0.25.1 his page's 994)");
        expectEquals(fresh.designHeight(), r250::stackHeight(true, false, true, true, fresh), "the stack's sum");
        // a computer with nothing kept
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-0250-views-empty.settings");
        file.deleteFile();
        {
            juce::PropertiesFile options(file, juce::PropertiesFile::Options());
            coolsynth::ui::ViewState view;
            view.macrosOpen = false;
            view.playOpen = true;
            view.lidOpen = false;
            coolsynth::ui::restoreViewState(view, options);
            expect(view.macrosOpen && view.lidOpen && ! view.playOpen && ! view.keysFolded, "nothing kept: the defaults");
        }
        file.deleteFile();
        // the four buttons' words as they start
        auto o = r250::open(1, true, false, true, true, false);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& map = o->panel->board().map();
        for (const auto* name : { "view.controls", "view.play", "view.editor", "view.keys" })
        {
            const auto line = [&]
            {
                for (const auto& e : map.all())
                    if (e.name == name)
                        return e.valueText ? e.valueText() : juce::String();
                return juce::String("(not in the map)");
            }();
            logMessage(juce::String(name) + ": " + line);
            const bool on = juce::String(name) != "view.play";
            // 0.32.0 (D647): each button has its light; 0.33.0: in the title bar, Controls and Keys with a lamp, Play and
            // Editor a pair, the chosen one filled light
            const bool pair = juce::String(name) == "view.play" || juce::String(name) == "view.editor";
            const auto words = pair ? (on ? "chosen: filled light" : "not chosen") : (on ? "its lamp lit (on)" : "its lamp dark (off)");
            expect(line.contains(words), juce::String(name) + (on ? " on" : " off") + ": " + line);
        }
    }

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
            expectEquals(o->panel->board().getHeight(), view.designHeight(), "the board follows the height");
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
        expectEquals(o->panel->board().getHeight(), view.designHeight(), "the board follows the height");
        expect(o->panel->clickForMcp("view.play").startsWith("Clicked"), "view.play (lit) clicked");
        o->panel->frameNow();
        expect(state() == play, "a click on the lit Play keeps it");
        expect(o->panel->clickForMcp("view.editor").startsWith("Clicked"), "view.editor clicked");
        o->panel->frameNow();
        expect(state() == before, "view.editor back: the Editor on, Play off");
        expectEquals(o->panel->board().getHeight(), view.designHeight(), "the board follows the height");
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
            beginTest(words + ": the height the stack's sum, the sections shown as asked");
            r250::setViews(*o, c, p, e, k);
            if (e && view.tab != 0)
                (void) o->panel->clickForMcp("tab.layerA");
            o->panel->frameNow();
            expect(view.macrosOpen == c && view.playOpen == p && view.lidOpen == e && view.keysFolded == ! k, "the view state: " + words);
            const int sum = r250::stackHeight(c, p, e, k, view);
            expectEquals(view.designHeight(), sum, words + ": designHeight");
            expectEquals(board.designHeight(), sum, words + ": the board's");
            expectEquals(board.getHeight(), sum, words + ": laid out");
            expect(board.playStrip().macroStrip().isVisible() == c, words + ": the pinned row");
            expect(board.arpBox().isVisible() == p, words + ": the Play lanes");
            expect(board.rack().row(0).isVisible() == e && board.rack().row(2).isVisible() == e, words + ": the editor's lanes");
            expect(board.keysRow().isVisible() == k, words + ": the keys");
            expect(board.playStrip().lidRow().isVisible(), words + ": the bar always");
            // each shown section under the one before, none over another
            juce::Array<juce::Rectangle<int>> stack;
            if (c)
                stack.add(board.getLocalArea(&board.playStrip().macroStrip(), board.playStrip().macroStrip().getLocalBounds()));
            if (p)
                stack.add(board.getLocalArea(&board.arpBox(), board.arpBox().getLocalBounds()));
            if (e)
                stack.add(board.getLocalArea(&board.rack().row(0), board.rack().row(0).getLocalBounds()));
            int lastBottom = top::stripHeight + top::barHeight;
            for (const auto& r : stack)
            {
                expect(r.getY() >= lastBottom, words + ": a section under the one before: " + r.toString() + " from " + juce::String(lastBottom));
                lastBottom = r.getBottom();
            }
        }
        // 0.32.0 (D647): with Play and Editor a pair, 1208 (all four) and the heights with neither (471, 385, 409, 323) went
        beginTest("The heights: the Editor view with Controls and Keys 994, the Play view with them 685, Play alone 537; Controls 86, Keys 62");
        const int editorMore = (view.modulatorLines >= 2 ? 50 : 0) - (view.modulatorRowFolded ? 102 : 0); // 0.29.0: the eye hides 102
        expectEquals(r250::stackHeight(true, false, true, true, view), 994 + editorMore);
        expectEquals(r250::stackHeight(true, true, false, true, view), 685);
        expectEquals(r250::stackHeight(false, true, false, false, view), 537);
        expectEquals(r250::stackHeight(false, false, true, false, view), 846 + editorMore);
        expectEquals(r250::stackHeight(true, true, false, true, view) - r250::stackHeight(false, true, false, true, view), 86, "Controls off: 86 less");
        expectEquals(r250::stackHeight(true, true, false, true, view) - r250::stackHeight(true, true, false, false, view), 62, "Keys off: 62 less");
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

    R250_TEST_APART void playHoldsTheLid()
    {
        beginTest("Play shows Arp, Chord and Voices with every part the closed lid had, each by its name, present and visible");
        auto o = r250::open(1, true, true, false, true, false, "Basic Arp");
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        auto& map = board.map();
        expect(board.arpBox().isVisible(), "the Play lanes shown");
        for (const auto* name : r250::playParts)
        {
            auto* c = map.find(name);
            expect(c != nullptr, juce::String(name) + " in the map");
            expect(r250::shownOn(c, &board), juce::String(name) + " shown");
            if (auto area = r250::areaOf(board, name))
                expect(board.getLocalArea(&board.arpBox(), board.arpBox().getLocalBounds()).toFloat().expanded(1.0f).contains(area->getCentre()),
                       juce::String(name) + " inside the Play lanes: " + area->toString());
        }
        for (const auto* name : r250::playMore)
        {
            auto* c = map.find(name);
            expect(c != nullptr, juce::String(name) + " in the map");
            logMessage(juce::String(name) + (r250::shownOn(c, &board) ? ": shown" : ": hidden"));
        }
        beginTest("Play hidden: its parts hidden with it, still in the map");
        (void) o->panel->clickForMcp("view.editor"); // 0.32.0 (D647): the pair's other one hides Play
        o->panel->frameNow();
        expect(! o->synth->getViewState().playOpen, "Play hidden by view.editor");
        for (const auto* name : r250::playParts)
        {
            auto* c = map.find(name);
            expect(c != nullptr && ! r250::shownOn(c, &board), juce::String(name) + " hidden with Play");
        }
        beginTest("The parts that went with the lid and the old bar are not in the map");
        for (const auto* name : { "keys.fold", "tab.other", "chain.out", "lane.sounds", "closed.arp.grow", "closed.arp.more", "closed.arp.shrink", "sound.room",
                                  "tab.ownArp", // Own arp: 0.29.0
                                  "closed.voices.layerA", "closed.voices.layerB", "tab.copy" }) // 0.32.0 (D647)
        {
            expect(map.find(name) == nullptr, juce::String(name) + " gone");
            expect(o->panel->clickForMcp(name).startsWith("Nothing called"), juce::String(name) + ": nothing to click");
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
        bound(*o);
        dragged(*o);
        fromTheMcp(*o);
        valuesFit(*o);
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
        beginTest("The six sliders by name, on the settings the lid's boxes and the Always knobs had; Balance, Brightness and Space fill from the centre");
        auto& board = o.panel->board();
        const auto knobs = board.playStrip().knobs();
        expectEquals(static_cast<int>(knobs.size()), 18, "8 macros, 6 sliders, 4 faders");
        for (int j = 0; j < 6; ++j)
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
            const bool centred = j == 0 || j == 4 || j == 5;
            expectWithinAbsoluteError(k->bandFrom, centred ? 0.5f : 0.0f, 1.0e-6f, name + (centred ? " fills from the centre" : " fills from its left end"));
            if (auto area = r250::areaOf(board, name))
                expect(top::slidersRow().expanded(0.5f, 0.5f).contains(area->withHeight(k->placement.has_value() ? k->placement->hit.getHeight() : area->getHeight())),
                       name + " in the sliders' row: " + area->toString());
        }
        for (int j = 0; j + 1 < 6; ++j)
            if (auto a = r250::areaOf(board, r250::sliderIds[static_cast<std::size_t>(j)]), b = r250::areaOf(board, r250::sliderIds[static_cast<std::size_t>(j + 1)]); a && b)
                expect(a->getRight() <= b->getX() + 0.01f, juce::String(r250::sliderIds[static_cast<std::size_t>(j)]) + " before " + r250::sliderIds[static_cast<std::size_t>(j + 1)]);
    }

    R250_TEST_APART void dragged(r250::Opened& o)
    {
        for (int j = 0; j < 6; ++j)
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
        for (int j = 0; j < 6; ++j)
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

    R250_TEST_APART void valuesFit(r250::Opened& o)
    {
        const auto font = Knob::numberFont();
        for (int j = 0; j < 6; ++j)
        {
            const juce::String name = r250::sliderIds[static_cast<std::size_t>(j)];
            beginTest(name + ": every value it can show fits its box, measured in its font");
            auto* k = sliderOf(o, j);
            if (k == nullptr || k->parameter() == nullptr || ! k->placement.has_value())
            {
                expect(false, name);
                continue;
            }
            auto* p = k->parameter();
            const float room = k->placement->number.getWidth();
            juce::String widest;
            float most = 0.0f;
            for (int step = 0; step <= 200; ++step)
            {
                auto text = p->getText(static_cast<float>(step) / 200.0f, 64);
                if (k->printShort)
                    if (const auto printed = k->printShort(text); printed.isNotEmpty())
                        text = printed;
                if (const float w = kit::shapedWidth(font, text); w > most)
                {
                    most = w;
                    widest = text;
                }
            }
            logMessage(name + ": at 0 " + p->getText(0.0f, 64) + ", at the centre " + p->getText(0.5f, 64) + ", at 1 " + p->getText(1.0f, 64) + "; the widest \""
                       + widest + "\" " + juce::String(most, 2) + " in " + juce::String(room, 2));
            expect(most <= room + 0.01f, name + ": \"" + widest + "\" " + juce::String(most, 2) + " wide in its box of " + juce::String(room, 2));
            // the designer's longest words for it
            juce::StringArray his;
            if (j == 0)
                his.add("A = B");
            else if (j == 1)
                his.add("12.8 ct");
            else if (j == 4 || j == 5)
                his.add("+100 %");
            for (const auto& words : his)
                expect(kit::shapedWidth(font, words) <= room + 0.01f, name + ": \"" + words + "\" " + juce::String(kit::shapedWidth(font, words), 2) + " in " + juce::String(room, 2));
            // as it shows now, at both ends and the centre
            for (const float at : { 0.0f, 0.5f, 1.0f })
            {
                p->setValueNotifyingHost(at);
                o.panel->frameNow();
                const auto shown = k->shownValue();
                expect(kit::shapedWidth(font, shown) <= room + 0.01f, name + " at " + juce::String(at, 1) + ": \"" + shown + "\" in " + juce::String(room, 2));
            }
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
        gone(*o);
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
        for (const auto* name : { "tab.balance", "view.play", "scope.lock" })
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
        if (board.arpBox().isVisible() && board.map().find("chord.learn") != nullptr)
            (void) panel.clickForMcp("escape"); // a Learn left listening
        // the sounds before and after, last: each loads a sound
        (void) reach("sound.next");
        (void) reach("sound.previous");
    }

    R250_TEST_APART void gone(r250::Opened& o)
    {
        beginTest("The parts that went are absent: keys.fold, tab.other, chain.out, lane.sounds, closed.arp.grow; 0.32.0: the Voices' A | B, Copy to B");
        auto& map = o.panel->board().map();
        const auto screen = o.panel->describeForMcp();
        for (const auto* name : { "keys.fold", "tab.other", "chain.out", "lane.sounds", "closed.arp.grow", "closed.voices.layerA", "closed.voices.layerB", "tab.copy" })
        {
            expect(map.find(name) == nullptr, juce::String(name) + " not in the map");
            expect(! screen.contains("  " + juce::String(name) + ": "), juce::String(name) + " not in read_screen");
            expect(o.panel->clickForMcp(name).startsWith("Nothing called"), juce::String(name) + " not clicked");
            juce::String error;
            expect(! o.panel->pictureForMcp(name, 1.0f, error).isValid(), juce::String(name) + " not pictured");
        }
    }
};

static McpParts0250Tests mcpParts0250Tests;

// ---- The main screen's boxes, for the designer's screenshot ---------------------------------------------------------

class Measures0250Tests final : public juce::UnitTest
{
public:
    Measures0250Tests() : juce::UnitTest("PanelSnapshot (0.25.0): the main screen's boxes, panel-0250-measures.txt", "CoolSynth") {}

    void runTest() override
    {
        beginTest("The main screen in Ice at 1x: each part's box on the board, written beside the pictures");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = r250::open(1, true, false, true, true);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        o->panel->frameNow();
        const auto parts = r250::drawnOnBoard(board);
        juce::StringArray lines;
        lines.add("# CoolSynth 0.25.0, the main screen in Ice at 1x: part x y w h, in the board's design pixels (1280 wide)");
        const auto named = [&](const juce::String& part, const juce::String& name)
        {
            if (auto area = r250::areaOf(board, name))
                lines.add(part + " " + r250::box(*area));
            else
                lines.add(part + " (not shown)");
        };
        const auto drawn = [&](const juce::String& part, const juce::String& kind, const juce::String& text, int nth = 0)
        {
            int seen = 0;
            for (const auto& p : parts)
                if (p.kind == kind && p.text == text && seen++ == nth)
                {
                    lines.add(part + " " + r250::box(p.area));
                    return true;
                }
            lines.add(part + " (not drawn)");
            return false;
        };

        // the top bar
        expect(drawn("title", "text", "COOLSYNTH"), "the title drawn");
        named("tempo", "tempo");
        named("tap", "play.tap");
        named("undo", "undo");
        named("redo", "redo");
        named("arp", "play.arp");
        named("voices", "voices");
        named("cpu", "load");
        named("panic", "play.panic");
        named("gear", "prefs");
        drawn("gear.icon", "mark", "gear");
        drawn("arp.lamp.off", "lamp", "off");
        drawn("arp.lamp.on", "lamp", "on");

        // the top card
        lines.add("card " + r250::box(top::card()));
        lines.add("card.chainPlate " + r250::box(top::chainPlate()));
        lines.add("card.fadersPlate " + r250::box(top::fadersPlate()));
        lines.add("card.sliderRow " + r250::box(top::slidersRow()));
        drawn("card.drawn", "card", {});
        for (int i = 0; i < 4; ++i)
            drawn("card.plate.drawn." + juce::String(i + 1), "strip", {}, i);
        named("scope", "scope");
        named("scope.lock", "scope.lock");
        for (const auto* f : { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" })
            named(f, f);
        for (const auto* s : r250::sliderIds)
        {
            named(juce::String("slider.") + s, s);
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(s)); k != nullptr && k->placement.has_value())
            {
                lines.add(juce::String("slider.") + s + ".name " + r250::box(board.getLocalArea(k, k->placement->name.getSmallestIntegerContainer()).toFloat()));
                lines.add(juce::String("slider.") + s + ".groove " + r250::box(board.getLocalArea(k, k->placement->track.getSmallestIntegerContainer()).toFloat()));
                lines.add(juce::String("slider.") + s + ".value " + r250::box(board.getLocalArea(k, k->placement->number.getSmallestIntegerContainer()).toFloat()));
            }
        }

        // the bar's three plates and their buttons
        lines.add("bar.middlePlate " + r250::box(top::middlePlate()));
        for (int i = 0; i < 3; ++i)
            drawn("bar.plate.drawn." + juce::String(i + 1), "plate", "sunken", i);
        for (const auto* b : { "tab.layerA", "tab.layerB", "tab.matrix" })
            named(juce::String("bar.") + b, b);
        for (const auto* b : { "sound.previous", "sound.name", "sound.next", "play.save", "play.revert" })
            named(juce::String("bar.") + b, b);
        for (const auto* b : { "view.controls", "view.play", "view.editor", "view.keys" })
            named(juce::String("bar.") + b, b);

        // the pinned row's places
        drawn("pinned.lane", "pinned box", {});
        auto& strip = board.playStrip();
        for (int k = 1; k <= 8; ++k)
        {
            lines.add("pinned.place." + juce::String(k) + " "
                      + r250::box(board.getLocalArea(&strip.macroStrip(), strip.placeArea(k).getSmallestIntegerContainer()).toFloat()));
            named("pinned.knob." + juce::String(k), "macro." + juce::String(k));
            if (strip.unpinCrossDrawn(k))
                named("pinned.unpin." + juce::String(k), "macro." + juce::String(k) + ".unpin");
        }

        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0250-measures.txt");
        expect(file.replaceWithText(lines.joinIntoString("\n") + "\n"), "written: " + file.getFullPathName());
        logMessage(juce::String(lines.size() - 1) + " boxes written to " + file.getFullPathName());

        beginTest("The bar's buttons inside their plates; the plates apart");
        // 0.32.0 (D647): the navigation row's plates left of the sound's plate
        const auto inside = [&](const juce::String& name, juce::Rectangle<float> plate)
        {
            if (auto area = r250::areaOf(board, name))
                expect(plate.contains(area->getCentre()), name + " on its plate: " + area->toString() + " in " + plate.toString());
            else
                expect(false, name + " shown");
        };
        // 0.33.0 (D651): the navigation in the title bar from 201; the sound's buttons in the strip's sound block
        const juce::Rectangle<float> navigation { top::navLeft, top::barTop, 1270.0f - top::navLeft, top::barPlateHeight };
        for (const auto* b : { "tab.layerA", "tab.layerB", "tab.matrix", "view.controls", "view.play", "view.editor", "view.keys" })
            inside(b, navigation);
        for (const auto* b : { "sound.previous", "sound.name", "sound.next", "play.save", "play.revert" })
            inside(b, top::soundBlock());
    }
};

static Measures0250Tests measures0250Tests;

// ---- The pictures ---------------------------------------------------------------------------------------------------

class Snapshots0250Tests final : public juce::UnitTest
{
public:
    Snapshots0250Tests() : juce::UnitTest("Panel snapshots (0.25.0)", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            views(look);
            tabs(look);
            soundListSmall(look);
            chains(look);
            sliders(look);
            smallest(look);
            twice(look);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    R250_TEST_APART void shootViews(int look, const juce::String& name, bool c, bool p, bool e, bool k)
    {
        auto o = r250::open(look, c, p, e, k);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        expectEquals(o->panel->board().getHeight(), o->synth->getViewState().designHeight(), name + ": the board as high as its views");
        r250::savePicture(*this, r250::whole(*o->panel), name, look);
    }

    void views(int look)
    {
        // 0.32.0 (D647): Play and Editor a pair, exactly one on: -play-on is the Play view; -editor-off and -all-off (the
        // Editor and Play both hidden) went, the least of each view shot instead
        beginTest("panel-0250-main, -play-on, -editor-alone, -play-alone" + lookWords(look));
        shootViews(look, "main", true, false, true, true);
        shootViews(look, "play-on", true, true, false, true);
        shootViews(look, "editor-alone", false, false, true, false);
        shootViews(look, "play-alone", false, true, false, false);
    }

    R250_TEST_APART void tabs(int look)
    {
        beginTest("panel-0250-matrix, -empty-b, -sound-list" + lookWords(look));
        {
            auto o = r250::open(look, true, false, true, true);
            if (o->panel == nullptr)
                return expect(false, "the panel");
            expect(o->panel->clickForMcp("tab.matrix").startsWith("Clicked"), "tab.matrix");
            r250::savePicture(*this, r250::whole(*o->panel), "matrix", look);
        }
        {
            auto o = r250::open(look, true, false, true, true);
            if (o->panel == nullptr)
                return expect(false, "the panel");
            r250::layerOf(*o->synth, 1, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
            o->panel->frameNow();
            auto& board = o->panel->board();
            expect(board.playStrip().chainShown().empty[1], "layer B empty on the chain");
            // 0.32.0 (D647): Layer B on demand: the strip draws no row and no offer for an empty B; the navigation row's
            // second button reads "+ Layer B", no light
            bool offered = false;
            for (const auto& part : r250::drawnOnBoard(board))
                offered = offered || part.text == "+ Add a source to start Layer B";
            expect(! offered, "no \"+ Add a source to start Layer B\" on the strip");
            expect(! r250::areaOf(board, "picture.B").has_value(), "no row B on the strip");
            const auto words = r250::wordsIn(board.map(), "tab.layerB");
            expect(words.contains("+ Layer B"), "tab.layerB: " + words);
            r250::savePicture(*this, r250::whole(*o->panel), "empty-b", look);
        }
        {
            auto o = r250::open(look, true, false, true, true);
            if (o->panel == nullptr)
                return expect(false, "the panel");
            expect(o->panel->clickForMcp("sound.name").startsWith("Clicked"), "sound.name");
            o->panel->frameNow();
            expect(o->panel->board().soundListOpen(), "the sound list's popup open");
            r250::savePicture(*this, r250::whole(*o->panel), "sound-list", look);
        }
    }

    R250_TEST_APART void soundListSmall(int look)
    {
        // D604: with the Editor hidden (Controls and Keys, 471 high since 0.25.1) the sound list's popup and the browser opened by its
        // Browse… lie inside the board; their long lists (the popup's rows, the browser's rooms, kinds and rows) scroll
        // inside them, and the window never grows for them. Each row in view pictured by its name, a row scrolled out
        // brought into view by its click
        // 0.32.0 (D647): the 471 high board (Play and Editor both hidden) went with the pair; the least board now is the
        // Play view alone, 537 high, and the sound's name is in the navigation row (58 to 96)
        beginTest("panel-0250-sound-list-small: the popup and the browser inside the 537 high board" + lookWords(look));
        using coolsynth::panel::SoundList;
        auto o = r250::open(look, false, true, false, false);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        auto& board = o->panel->board();
        const int boardHeight = board.getHeight();
        expectEquals(boardHeight, 537, "the Play view alone: 537 high");
        expectEquals(boardHeight, o->synth->getViewState().designHeight(), "the board as high as its views");
        expect(o->panel->clickForMcp("sound.name").startsWith("Clicked"), "sound.name");
        o->panel->frameNow();
        expect(board.soundListOpen(), "the sound list's popup open");
        expectEquals(board.getHeight(), boardHeight, "the window not grown for the popup");
        auto& list = board.soundList();
        const auto bounds = list.getBounds();
        const auto plate = list.plateArea() + list.getPosition().toFloat();
        const auto well = list.listArea() + list.getPosition().toFloat();
        const int listed = o->synth->getInterfaceModel().browserList().rows.size();
        const int shown = list.rowsShown();
        const float visibleHeight = 28.0f * static_cast<float>(juce::jmin(shown, listed)), fullHeight = 28.0f * static_cast<float>(listed);
        expect(bounds.getBottom() <= boardHeight, "the popup's bounds " + bounds.toString() + " end on or over the board's foot " + juce::String(boardHeight));
        expect(plate.getBottom() <= static_cast<float>(boardHeight) - 4.0f, "its plate " + r250::box(plate) + " ends 4 or more over the board's foot");
        expect(plate.getY() >= top::middlePlate().getBottom(), "its plate under the bar's middle plate: the sound's name not covered, " + r250::box(plate));
        expect(well.getBottom() <= plate.getBottom() - SoundList::footHeight, "the rows' well over the foot, " + r250::box(well));
        expectEquals(shown, SoundList::rowsOn(boardHeight), "the rows the board has room for");
        // 0.32.0: the name at the top, so the popup has the board's height under it (two rows on 0.25.1's 471 high board,
        // the name then under the card)
        expect(shown >= SoundList::fewestRowsUnder && shown <= SoundList::visibleRows, "two to five rows under the name: " + juce::String(shown));
        // every row in view pictured by its name and inside the board; the rest read as scrolled
        int pictured = 0;
        for (const auto& e : board.map().all())
            if (e.name.startsWith("list.row.") && ! e.name.endsWith(".menu"))
                if (const auto at = r250::areaOf(board, e.name); at.has_value())
                {
                    expect(board.getLocalBounds().toFloat().contains(*at), e.name + " inside the board, " + r250::box(*at));
                    juce::String error;
                    expect(o->panel->pictureForMcp(e.name, 1.0f, error).isValid(), e.name + " pictured: " + error);
                    ++pictured;
                }
        expectEquals(pictured, juce::jmin(shown, listed), "the rows in view pictured");
        logMessage("the sound list's popup" + lookWords(look) + ": bounds " + bounds.toString() + ", plate " + r250::box(plate) + ", the board "
                   + juce::String(boardHeight) + " high, the plate's bottom " + juce::String(plate.getBottom(), 1) + " <= the board's foot less 4 "
                   + juce::String(boardHeight - 4) + "; the rows' well " + r250::box(well) + ", " + juce::String(shown) + " rows in view, "
                   + juce::String(visibleHeight, 0) + " of the rows' full " + juce::String(fullHeight, 0) + " (" + juce::String(listed) + " rows)");
        r250::savePicture(*this, r250::whole(*o->panel), "sound-list-small", look);

        // the browser by Browse…: the whole plate inside the board, every part in view inside it
        expect(o->panel->clickForMcp("list.browse").startsWith("Clicked"), "list.browse");
        o->panel->frameNow();
        auto& browser = board.browser();
        expect(browser.showing(), "the browser open");
        expectEquals(board.getHeight(), boardHeight, "the window not grown for the browser");
        const auto browserPlate = browser.plateArea();
        expect(browserPlate.getBottom() <= static_cast<float>(boardHeight), "the browser's plate " + r250::box(browserPlate) + " inside the board");
        juce::StringArray outside, rooms;
        int roomsShown = 0;
        float roomTop = 1.0e6f, roomBottom = 0.0f;
        for (const auto& e : board.map().all())
            if (e.name == "browser" || e.name.startsWith("browser."))
            {
                if (e.name.startsWith("browser.room."))
                    rooms.add(e.name);
                if (const auto at = r250::areaOf(board, e.name); at.has_value())
                {
                    if (! board.getLocalBounds().toFloat().contains(*at))
                        outside.add(e.name + " " + r250::box(*at));
                    if (e.name.startsWith("browser.room."))
                    {
                        ++roomsShown;
                        roomTop = juce::jmin(roomTop, at->getY());
                        roomBottom = juce::jmax(roomBottom, at->getBottom());
                    }
                }
            }
        expect(outside.isEmpty(), "browser parts past the board's foot: " + outside.joinIntoString(", "));
        // 0.32.0: on the 537 high board the Room column may hold every room; where it does not, it scrolls (below)
        expect(roomsShown > 0 && roomsShown <= rooms.size(), "the Room column: " + juce::String(roomsShown) + " of " + juce::String(rooms.size()) + " rows in view");
        logMessage("the browser" + lookWords(look) + ": plate " + r250::box(browserPlate) + " in the board " + juce::String(boardHeight) + " high; Room "
                   + juce::String(roomsShown) + " of " + juce::String(rooms.size()) + " rows in view, from " + juce::String(roomTop, 0) + " to "
                   + juce::String(roomBottom, 0) + " of its full " + juce::String(28 * rooms.size()) + "; " + juce::String(browser.rowsInView())
                   + " table rows in view of " + juce::String(browser.listSize()));
        // the last room, scrolled out, clicked by its name: chosen, brought into its column's view, pictured
        if (! rooms.isEmpty() && roomsShown < rooms.size())
        {
            const auto last = rooms[rooms.size() - 1];
            expect(! r250::areaOf(board, last).has_value(), last + " scrolled out of view at the opening");
            expect(o->panel->clickForMcp(last).startsWith("Clicked"), last);
            o->panel->frameNow();
            const auto at = r250::areaOf(board, last);
            expect(at.has_value() && board.getLocalBounds().toFloat().contains(*at), last + ": in view inside the board after its click");
            juce::String error;
            expect(o->panel->pictureForMcp(last, 1.0f, error).isValid(), last + " pictured: " + error);
            (void) o->panel->clickForMcp("browser.room.All rooms");
        }
        (void) o->panel->clickForMcp("browser.close");
        o->panel->frameNow();
        expect(! browser.showing(), "the browser closed");
    }

    R250_TEST_APART void chains(int look)
    {
        beginTest("panel-0250-fullest-chain" + lookWords(look));
        auto o = r250::open(look, true, false, true, true);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        r250::fullestSound(*o->synth);
        o->panel->frameNow();
        const auto& chain = o->panel->board().playStrip().chainShown();
        int rows[3] {};
        for (const auto& c : chain.chips)
            ++rows[juce::jlimit(0, 2, c.row)];
        expectEquals(rows[0], 13, "row A at the limit");
        expectEquals(rows[1], 13, "row B at the limit");
        expectEquals(rows[2], 6, "six master effects");
        int flags = 0;
        for (const auto& j : chain.joins)
            if (j.kind == 0 && j.card.isNotEmpty())
                ++flags;
        expectEquals(flags, 4, "both links of each row a flag");
        logMessage(o->panel->board().playStrip().pictureSays());
        r250::savePicture(*this, r250::whole(*o->panel), "fullest-chain", look);
    }

    R250_TEST_APART void sliders(int look)
    {
        beginTest("panel-0250-sliders-low, -centre, -high" + lookWords(look));
        auto o = r250::open(look, true, false, true, true);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        auto& map = o->panel->board().map();
        const std::array<std::pair<const char*, float>, 3> stops { { { "sliders-low", 0.0f }, { "sliders-centre", 0.5f }, { "sliders-high", 1.0f } } };
        for (const auto& [name, at] : stops)
        {
            for (const auto* s : r250::sliderIds)
                if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(map.find(s)); k != nullptr && k->parameter() != nullptr)
                    k->parameter()->setValueNotifyingHost(at);
            r250::savePicture(*this, r250::whole(*o->panel), name, look);
        }
    }

    R250_TEST_APART void smallest(int look)
    {
        // the resize corner's least: half the design (PanelEditor::fitToDesign's size limits, 640 wide); Preferences'
        // smallest Window size is 75 %. Shot from a panel that has drawn nothing yet, as the 2x pictures are
        beginTest("panel-0250-smallest: the window at its least, half the design" + lookWords(look));
        auto o = r250::open(look, true, false, true, true);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        r250::savePicture(*this, r250::whole(*o->panel, 0.5f), "smallest", look);
    }

    R250_TEST_APART void twice(int look)
    {
        beginTest("panel-0250-main-2x: 2560 wide, from a panel that has drawn nothing yet" + lookWords(look));
        auto o = r250::open(look, true, false, true, true);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        const auto image = r250::whole(*o->panel, 2.0f);
        expectEquals(image.getWidth(), 2560, "2560 wide");
        r250::savePicture(*this, image, "main-2x", look);
    }
};

static Snapshots0250Tests snapshots0250Tests;

// ---- 0.25.1: the chain's chips measured in pictures ----------------------------------------------------------------

/** 0.25.1 (D617, D619): the chip widths at 6, 8 and 10 chips in the longer row, and five chips with one master effect
    showing "Ladder · LP24", read from the pictures (panel-0251-*.png beside the test program, Ice, then -fresh): each
    chip's width is the run of its own fill across the picture's row 4 under the chip's top (the first run against the
    plate took the FM flag joined to VA 1 as part of it). Logged with the chain's own measure; the pictures are the
    evidence. */
class Snapshots0251Tests final : public juce::UnitTest
{
public:
    Snapshots0251Tests() : juce::UnitTest("Panel snapshots (0.25.1): the chain's chips", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            shoot(look, "chain-6", 6, false);
            shoot(look, "chain-8", 8, false);
            shoot(look, "chain-10", 10, false);
            shoot(look, "chain-5-ladder", 5, true);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    R250_TEST_APART void shoot(int look, const juce::String& name, int chips, bool ladderAlone)
    {
        beginTest("panel-0251-" + name + lookWords(look));
        auto o = r250::open(look, true, false, true, true);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        auto& synth = *o->synth;
        // layer A the longer row: sources, filters, the Amp and inserts adding up to `chips`; layer B a VA and the Amp;
        // the master's one Reverb
        const std::map<int, std::array<int, 3>> split { { 5, { 2, 1, 1 } }, { 6, { 2, 1, 2 } }, { 8, { 3, 2, 2 } }, { 10, { 3, 3, 3 } } };
        const auto counts = split.at(chips);
        juce::StringArray sources { "", "", "" }, shapers { "", "", "" }, inserts { "", "", "", "", "", "" };
        for (int i = 0; i < counts[0]; ++i)
            sources.set(i, "VA");
        for (int i = 0; i < counts[1]; ++i)
            shapers.set(i, "Ladder");
        for (int i = 0; i < counts[2]; ++i)
            inserts.set(i, "LoFi");
        r250::layerOf(synth, 0, sources, shapers, inserts);
        r250::layerOf(synth, 1, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        r250::masterOf(synth, { "Reverb", "", "", "", "", "" });
        o->panel->frameNow();
        auto& board = o->panel->board();
        auto& strip = board.playStrip();
        const auto& chain = strip.chainShown();
        int inRow[3] {};
        for (const auto& c : chain.chips)
            ++inRow[juce::jlimit(0, 2, c.row)];
        expectEquals(inRow[0], chips, "row A's chips");
        expectEquals(inRow[2], 1, "one master effect");
        const auto image = r250::whole(*o->panel);
        const auto origin = board.getLocalPoint(&strip, juce::Point<int>());
        const auto pixel = [&](float x, float y) { return image.getPixelAt(juce::roundToInt(x) + origin.x, juce::roundToInt(y) + origin.y); };
        const auto differs = [](juce::Colour a, juce::Colour b)
        { return std::abs(a.getRed() - b.getRed()) + std::abs(a.getGreen() - b.getGreen()) + std::abs(a.getBlue() - b.getBlue()) > 12; };
        juce::StringArray read;
        float least = 1.0e6f, most = 0.0f;
        for (const auto& c : chain.chips)
        {
            if (c.row != 0)
                continue;
            // the chip's own fill in its row 4 under its top, over its words: the run of that fill (a link's flag joined to
            // a chip, the pink FM between two sources, is not the chip's colour)
            const float y = c.area.getY() + 4.0f;
            const auto fill = pixel(c.area.getCentreX(), y);
            int left = juce::roundToInt(c.area.getCentreX()), right = left;
            while (left > 0 && ! differs(pixel(static_cast<float>(left - 1), y), fill))
                --left;
            while (right < 1279 && ! differs(pixel(static_cast<float>(right + 1), y), fill))
                ++right;
            const float measured = static_cast<float>(right - left + 1);
            least = juce::jmin(least, measured);
            most = juce::jmax(most, measured);
            read.add(c.card + " \"" + c.shown + "\" " + juce::String(measured, 0) + " (the chain's " + juce::String(c.area.getWidth(), 2) + ")");
            expect(std::abs(measured - c.area.getWidth()) <= 2.0f, c.card + ": the picture's width " + juce::String(measured, 0) + " near the chain's " + juce::String(c.area.getWidth(), 2));
            if (ladderAlone && c.card == "A.P1")
            {
                const juce::String whole(juce::CharPointer_UTF8("Ladder \xc2\xb7 LP24"));
                logMessage("the Ladder's chip" + lookWords(look) + ": " + juce::String(measured, 0) + " wide in the picture, it reads \"" + c.shown
                           + "\"" + (c.shown == whole ? ", the whole name" : ", not the whole name"));
            }
        }
        logMessage(juce::String(chips) + " chips in row A" + lookWords(look) + ", widths in the picture " + juce::String(least, 0) + " to "
                   + juce::String(most, 0) + ": " + read.joinIntoString("; "));
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0251-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        expect(image.isValid(), name);
    }
};

static Snapshots0251Tests snapshots0251Tests;
