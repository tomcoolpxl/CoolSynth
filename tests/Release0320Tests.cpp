// 0.32.0 (D647): the panel rebuilt along the owner's rules of 21 and 22 December (docs/design/panel-direction-2026-12-22.md):
// the navigation row with Play and Editor as one pair, Layer B on demand and its menu, the strip's tiles and the picked
// row, the card states (loaded once, stepped down by the player's clicks), the full view, the Matrix in two columns, Init
// in the sound list; the Chord's wide state with its keys, the Voices card following the picked layer, the Arp's Plays
// switch. The checks, then the pictures "PanelSnapshot (0.32.0): ..." (panel-0320-*.png beside the test program, Ice
// first, then -fresh). Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

#if JUCE_MSVC
 #define R320_TEST_APART __declspec(noinline)
#else
 #define R320_TEST_APART
#endif

namespace
{
namespace r320
{
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::panel::Board;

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

    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** The fullest sound: layer A with 3 sources, 3 filters, 6 effects and 6 master effects. */
    void fullest(SynthAudioProcessor& synth)
    {
        for (int i = 0; i < 3; ++i)
            put(synth, 0, 0, i, i == 2 ? "Noise" : "VA");
        put(synth, 0, 1, 0, "Ladder");
        put(synth, 0, 1, 1, "SVF");
        put(synth, 0, 1, 2, "Comb");
        const juce::StringArray inserts { "LoFi", "Delay", "Chorus", "Phaser", "Flanger", "Reverb" };
        const juce::StringArray masters { "Reverb", "Delay", "Chorus", "Phaser", "Flanger", "Compressor" };
        for (int i = 0; i < 6; ++i)
        {
            put(synth, 0, 3, i, inserts[i]);
            put(synth, 0, 3, 6 + i, masters[i]);
        }
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A panel of the look (1 Ice, 0 Fresh): Controls, the Editor and Keys shown, layer A picked, the sound named. */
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

    juce::String said(juce::Rectangle<int> r) { return juce::String(r.getX()) + ", " + juce::String(r.getY()) + ", " + juce::String(r.getWidth()) + " by " + juce::String(r.getHeight()); }

    /** A name's line of read_screen, without its name. */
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

    /** A tile's width from its read_screen words ("tile 82 by 94"), or -1. */
    int tileWidth(PanelEditor& panel, const juce::String& chip)
    {
        const auto words = readOf(panel, chip);
        if (! words.contains("tile "))
            return -1;
        return words.fromFirstOccurrenceOf("tile ", false, false).getIntValue();
    }

    int knobsOf(SynthAudioProcessor& synth, const juce::String& key)
    {
        const auto& sizes = synth.getViewState().cardSizes;
        const auto at = sizes.find(key);
        return at == sizes.end() ? -1 : at->second == 2 ? 0 : at->second - 100;
    }

    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0320-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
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

    void manyRoutes(SynthAudioProcessor& synth)
    {
        auto& routings = synth.getModRoutings();
        for (int n = 0; n < 13; ++n)
            (void) routings.add(0, 1 + n % 20, "pA.g1.p" + juce::String(1 + n % 6), 0.05f * static_cast<float>(n + 1));
        for (int n = 0; n < 9; ++n)
            (void) routings.add(1, 1 + (n * 3) % 20, "pB.g1.p" + juce::String(1 + n % 6), -0.05f * static_cast<float>(n + 1));
    }
}
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;
}

class Release0320Tests final : public juce::UnitTest
{
public:
    Release0320Tests() : juce::UnitTest("0.32.0: the navigation row, Layer B on demand, tiles, card states and the full view", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        pairOfViews();
        layerOnDemand();
        tiles();
        loadLayout();
        fullView();
        oldStates();
        chordWide();
        voicesFollow();
        plays();
        matrixColumns();
        initInList();
    }

private:
    R320_TEST_APART void pairOfViews()
    {
        beginTest("Play and Editor: one pair, exactly one on; a state kept with both on opens in the Editor");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& view = o->synth->getViewState();
        expect(view.lidOpen && ! view.playOpen, "the Editor on");
        expect(r320::clicked(panel, "view.play"), "Play clicked");
        expect(view.playOpen && ! view.lidOpen, "Play on, the Editor off");
        expect(r320::clicked(panel, "view.play"), "Play clicked again");
        expect(view.playOpen && ! view.lidOpen, "a click on the lit one keeps it, as a pair of radio buttons");
        expect(r320::clicked(panel, "view.editor"), "Editor clicked");
        expect(view.playOpen != view.lidOpen, "exactly one on");
        expect(r320::readOf(panel, "view.controls").isNotEmpty() && r320::readOf(panel, "view.keys").isNotEmpty(), "Controls and Keys apart: " + r320::readOf(panel, "view.controls"));
        // the painted eye went
        expect(panel.board().map().find("view.eye") == nullptr, "no eye");
        // a kept state with both on
        juce::PropertiesFile::Options options;
        options.applicationName = "CoolSynthTest0320";
        options.filenameSuffix = ".settings";
        options.folderName = juce::File::getSpecialLocation(juce::File::tempDirectory).getFullPathName();
        juce::PropertiesFile file(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-0320-view.settings"), options);
        file.setValue("view.playShown", true);
        file.setValue("view.editorShown", true);
        coolsynth::ui::ViewState restored;
        coolsynth::ui::restoreViewState(restored, file);
        expect(restored.lidOpen && ! restored.playOpen, "both kept on: the Editor");
        file.getFile().deleteFile();
    }

    R320_TEST_APART void layerOnDemand()
    {
        beginTest("Layer B on demand: \"+ Layer B\" adds it; Delete layer; deleting A makes B the new A");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& model = synth.getInterfaceModel();
        synth.loadInit();
        panel.frameNow();
        expect(model.layerEmpty(1), "Init: no layer B");
        expect(r320::readOf(panel, "tab.layerB").contains("+ Layer B"), "the button reads + Layer B: " + r320::readOf(panel, "tab.layerB"));
        expect(r320::areaOf(panel.board(), "picture.B").isEmpty(), "no B row on the strip");
        expect(r320::clicked(panel, "tab.layerB"), "+ Layer B clicked");
        expect(! model.layerEmpty(1), "layer B added");
        expectEquals(synth.getViewState().tab, 1, "and picked");
        expect(! r320::areaOf(panel.board(), "picture.B").isEmpty(), "its row on the strip");
        // the menu: Copy to Layer B, Delete layer
        panel.board().editor().showLayerMenu(0);
        panel.frameNow();
        expect(panel.board().map().find("tab.layerA.menu") != nullptr, "the layer menu open");
        expect(r320::readOf(panel, "tab.layerA.menu").isNotEmpty(), "read_screen reads it");
        r320::put(synth, 1, 0, 0, "Noise");
        panel.frameNow();
        const auto typeOf = [&synth, &model](int layer)
        {
            const auto slots = model.slotsOf(0, layer);
            auto* p = slots.empty() ? nullptr : synth.getValueTreeState().getParameter(slots.front().typeId);
            return p != nullptr ? p->getCurrentValueAsText() : juce::String("<none>");
        };
        const auto bSound = typeOf(1);
        panel.board().deleteLayer(0);
        panel.frameNow();
        expect(model.layerEmpty(1), "A deleted while B existed: one layer, A");
        const auto aSound = typeOf(0);
        expectEquals(aSound, bSound, "B's sound is the new A");
        expect(r320::readOf(panel, "tab.layerB").contains("+ Layer B"), "+ Layer B again");
    }

    R320_TEST_APART void tiles()
    {
        beginTest("The strip's tiles: never under 34, at most 140; the fullest chain at the floor, one layer larger");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        synth.loadInit();
        panel.frameNow();
        const int one = r320::tileWidth(panel, "chain.A.G1");
        logMessage("Init, one layer: " + r320::readOf(panel, "chain.A.G1"));
        expect(one >= 34 && one <= 140, "one layer: " + juce::String(one));
        r320::fullest(synth);
        panel.frameNow();
        int least = 1000, most = 0;
        for (const auto& name : { "chain.A.G1", "chain.A.G3", "chain.A.P1", "chain.A.P3", "chain.A.I6", "chain.master.F6" })
        {
            const int w = r320::tileWidth(panel, name);
            if (w < 0)
                continue;
            least = juce::jmin(least, w);
            most = juce::jmax(most, w);
        }
        logMessage("the fullest chain: tiles " + juce::String(least) + " to " + juce::String(most));
        expect(least >= 34, "never under 34: " + juce::String(least));
        expect(most <= 140, "at most 140: " + juce::String(most));
        expect(most < one || one < 0, "the fullest chain's tiles narrower than one layer's");
    }

    R320_TEST_APART void loadLayout()
    {
        beginTest("Card states: a load lays each row out once; a › widens; a full row steps the card touched longest ago down");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        r320::fullest(synth);
        synth.getViewState().cardSizes.clear(); // as a load leaves them: the rows laid out afresh, once
        synth.getViewState().touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
        juce::StringArray sizes;
        for (const auto& [key, size] : synth.getViewState().cardSizes)
            sizes.add(key + "=" + juce::String(size));
        logMessage("as laid out: " + sizes.joinIntoString(", "));
        expect(! synth.getViewState().cardSizes.empty(), "the row's sizes kept after the layout");
        // the direction's fullest Sources row: VA 2 and Noise fold, VA 1 takes the room left
        expectEquals(r320::knobsOf(synth, "A.G2"), 0, "VA 2 folded");
        expectEquals(r320::knobsOf(synth, "A.G3"), 0, "Noise folded");
        expect(r320::knobsOf(synth, "A.G1") > 4, "VA 1 more than four knobs: " + juce::String(r320::knobsOf(synth, "A.G1")));
        // a click on VA 2's Open: it opens; VA 1, touched longest ago (never), steps down first
        expect(r320::clicked(panel, "card.A.G2.open"), "VA 2 opened");
        expect(r320::knobsOf(synth, "A.G2") >= 4, "VA 2 open at four: " + juce::String(r320::knobsOf(synth, "A.G2")));
        expect(r320::knobsOf(synth, "A.G1") == 4 || r320::knobsOf(synth, "A.G1") == 0, "VA 1 stepped down: " + juce::String(r320::knobsOf(synth, "A.G1")));
        // a › on the first source: wider by its own knobs, or its full view where the row has no room
        const auto before = r320::areaOf(panel.board(), "card.A.G1");
        expect(r320::clicked(panel, "card.A.G1.grow"), "VA 1's › clicked");
        const auto after = r320::areaOf(panel.board(), "card.A.G1");
        const bool full = panel.board().rack().unfolded().source() != nullptr;
        logMessage("VA 1 " + r320::said(before) + " to " + r320::said(after) + (full ? " (full view)" : ""));
        expect(after.getWidth() > before.getWidth() || full, "wider in its row or in its full view");
        expect(synth.getViewState().touchedCards.contains("A.G1") || synth.getViewState().touchedCards.size() > 0, "the click is a touch");
        if (full)
            panel.board().rack().fold();
    }

    R320_TEST_APART void fullView()
    {
        beginTest("The full view: Amp EG's › opens it over the rows, which dim; ×, Escape and a click on the dimmed rows close it");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        const auto rowsBefore = r320::areaOf(panel.board(), "card.A.G1");
        expect(r320::clicked(panel, "card.A.AMPEG.grow"), "Amp EG's › clicked");
        expect(rack.unfolded().source() != nullptr, "its full view open");
        const auto words = r320::readOf(panel, "card.A.AMPEG.opened");
        logMessage(words);
        expect(words.contains("full view"), "read_screen: " + words);
        expect(r320::areaOf(panel.board(), "card.A.G1") == rowsBefore, "nothing in the rows moved");
        expect(! r320::areaOf(panel.board(), "card.A.AMPEG.opened.dim").isEmpty(), "the rows dimmed");
        expect(r320::clicked(panel, "card.A.AMPEG.opened.close"), "× clicked");
        expect(rack.unfolded().source() == nullptr, "× closes it");
        expect(r320::clicked(panel, "card.A.AMPEG.grow"), "opened again");
        expect(panel.keysForMcp({ "escape" }).isNotEmpty());
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "Escape closes it");
        expect(r320::clicked(panel, "card.A.AMPEG.grow"), "opened again");
        expect(r320::clicked(panel, "card.A.AMPEG.opened.dim"), "the dimmed rows clicked");
        expect(rack.unfolded().source() == nullptr, "a click on the dimmed rows closes it");
    }

    R320_TEST_APART void oldStates()
    {
        beginTest("Saved sounds and projects load as before (no format change)");
        auto maker = std::make_unique<SynthAudioProcessor>();
        maker->setCurrentProgram(juce::jmax(0, r320::soundNamed("Basic Saw")));
        juce::MemoryBlock block;
        maker->getStateInformation(block);
        auto other = std::make_unique<SynthAudioProcessor>();
        other->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        int differ = 0;
        for (auto* p : maker->getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                if (auto* there = other->getValueTreeState().getParameter(ranged->getParameterID()); there == nullptr || std::abs(there->getValue() - ranged->getValue()) > 1.0e-6f)
                    ++differ;
        expectEquals(differ, 0, "a project saved and loaded: every setting as it was");
    }

    R320_TEST_APART void chordWide()
    {
        beginTest("The Chord card's wide state: its keys beside its settings in the row; wide, its › opens the full view");
        auto o = r320::open(1, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& box = panel.board().arpBox();
        r320::setPlain(*o->synth, pv::soundChordParameterId("on"), 1.0f);
        r320::setPlain(*o->synth, pv::soundChordParameterId("type"), 2.0f);
        panel.frameNow();
        expect(! box.chordWideShown(), "normal at first");
        const auto normal = box.chordLane();
        expect(r320::clicked(panel, "chord.more"), "the Chord's › clicked");
        expect(box.chordWideShown(), "wide");
        expect(box.chordLane().getWidth() > normal.getWidth(), "wider in its row");
        expect(! box.wideKeysArea().isEmpty() && box.chordLane().contains(box.wideKeysArea()), "its keys inside its lane");
        expect(r320::readOf(panel, "chord.keys").startsWith("screen, the Chord's keys"), r320::readOf(panel, "chord.keys"));
        expect(r320::clicked(panel, "chord.more"), "the wide Chord's › clicked");
        expect(box.fullShown() == coolsynth::panel::ArpBox::Full::chord, "the Chord's full view");
        expect(box.fullHeadWords().joinIntoString(" ").contains("Learn"), "its head: " + box.fullHeadWords().joinIntoString(", "));
        expect(r320::clicked(panel, "chord.full.close"), "× clicked");
        expect(box.fullShown() == coolsynth::panel::ArpBox::Full::none, "closed");
        expect(r320::clicked(panel, "chord.less"), "‹ clicked");
        expect(! box.chordWideShown(), "normal again");
        expect(r320::clicked(panel, "arp.more"), "the Arp's › clicked");
        expect(box.fullShown() == coolsynth::panel::ArpBox::Full::arp, "the Arp's full view");
        const auto head = box.fullHeadWords().joinIntoString(", ");
        expect(head.contains("Hold") && head.contains("Euclid") && head.contains("Div") && head.contains("Plays"), "its head: " + head);
        expect(! head.contains("Latch") && ! head.contains("Ratchet") && ! head.contains("Accent"), "no Latch, Ratchet, Accent");
        expect(panel.keysForMcp({ "escape" }).isNotEmpty());
        panel.frameNow();
        expect(box.fullShown() == coolsynth::panel::ArpBox::Full::none, "Escape closes it");
    }

    R320_TEST_APART void voicesFollow()
    {
        beginTest("The Voices card follows the layer picked in the navigation row; no A / B of its own");
        auto o = r320::open(1, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        if (synth.getInterfaceModel().layerEmpty(1))
        {
            panel.board().addLayerB();
            panel.board().showPair(false);
            panel.frameNow();
        }
        expect(panel.board().map().find("closed.voices.layerA") == nullptr, "its A | B went");
        expect(r320::clicked(panel, "picture.A"), "Layer A picked on the strip");
        expect(r320::readOf(panel, "lane.voices").contains("Layer A"), r320::readOf(panel, "lane.voices"));
        expect(r320::clicked(panel, "picture.B"), "Layer B picked on the strip");
        expect(r320::readOf(panel, "lane.voices").contains("Layer B"), r320::readOf(panel, "lane.voices"));
        expect(r320::readOf(panel, "closed.voices.mode").contains("Layer B"), r320::readOf(panel, "closed.voices.mode"));
    }

    R320_TEST_APART void plays()
    {
        beginTest("The Arp's Plays switch: three stops A, B, A+B; arp.layers.a, .b, .ab take theirs; Hold 44 wide");
        auto o = r320::open(1, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& box = panel.board().arpBox();
        const auto textOf = [&synth] { return synth.getValueTreeState().getParameter(ids::arpLayers)->getCurrentValueAsText(); };
        for (const auto& [name, words] : { std::pair { "arp.layers.a", "A" }, std::pair { "arp.layers.b", "B" }, std::pair { "arp.layers.ab", "A+B" } })
        {
            expect(r320::clicked(panel, name), juce::String(name) + " clicked");
            expectEquals(textOf(), juce::String(words), name);
        }
        const auto track = box.playsTrack();
        const auto hold = r320::areaOf(panel.board(), "arp.latch");
        expectEquals(hold.getWidth(), 44, "Hold's room 44 again");
        expect(track.getRight() < static_cast<float>(hold.getX() - box.getX()) + 22.0f, "the switch left of Hold's pill");
        expectEquals(track.getHeight(), 38.0f, "the pill 38 high, as the Target's");
    }

    R320_TEST_APART void matrixColumns()
    {
        beginTest("The Matrix: with a busy sound the routes in two columns, Layer A at the left, Layer B at the right");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        if (synth.getInterfaceModel().layerEmpty(1))
            panel.board().addLayerB();
        r320::manyRoutes(synth);
        expect(r320::clicked(panel, "tab.matrix"), "Matrix clicked");
        (void) r320::clicked(panel, "matrix.list");
        auto& matrix = panel.board().matrix();
        logMessage("rows listed: " + juce::String(matrix.rowsListed()) + (matrix.inTwoColumns() ? ", two columns" : ", one column"));
        expect(matrix.inTwoColumns(), "two columns");
        const auto first = r320::areaOf(panel.board(), "matrix.row.1");
        bool rightSeen = false;
        for (int n = 1; n <= matrix.rowsListed(); ++n)
            if (matrix.columnOfRow(n - 1) == 1)
            {
                const auto right = r320::areaOf(panel.board(), "matrix.row." + juce::String(n));
                logMessage("row 1 " + r320::said(first) + ", row " + juce::String(n) + " " + r320::said(right));
                rightSeen = right.getX() > first.getRight();
                break;
            }
        expect(rightSeen, "Layer B's rows right of Layer A's");
    }

    R320_TEST_APART void initInList()
    {
        beginTest("Init at the very top of the sound list, under its own heading");
        auto o = r320::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        expect(r320::clicked(panel, "sound.name"), "the sound's name clicked");
        const auto words = r320::readOf(panel, "list.init");
        expect(words.isNotEmpty(), "list.init: " + words);
        const auto init = r320::areaOf(panel.board(), "list.init");
        const auto browse = r320::areaOf(panel.board(), "list.browse");
        expect(! init.isEmpty() && (browse.isEmpty() || init.getY() <= browse.getY() + 40), "Init at the top: " + r320::said(init));
        expect(r320::clicked(panel, "list.init"), "Init clicked");
        expect(o->synth->getInterfaceModel().layerEmpty(1), "Init: one layer");
    }
};

static Release0320Tests release0320Tests;

class Snapshots0320Tests final : public juce::UnitTest
{
public:
    Snapshots0320Tests() : juce::UnitTest("PanelSnapshot (0.32.0): the navigation row, tiles, card states and full views", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            layers(look);
            fullestSound(look);
            playView(look);
            matrix(look);
            fullViews(look);
            menus(look);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    R320_TEST_APART void layers(int look)
    {
        beginTest("panel-0320-one-layer, -two-layers-a, -two-layers-b" + lookWords(look));
        auto o = r320::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        o->synth->loadInit();
        r320::savePicture(*this, r320::shot(panel), "one-layer", look);
        panel.board().addLayerB();
        (void) r320::clicked(panel, "picture.A");
        r320::savePicture(*this, r320::shot(panel), "two-layers-a", look);
        (void) r320::clicked(panel, "picture.B");
        r320::savePicture(*this, r320::shot(panel), "two-layers-b", look);
    }

    R320_TEST_APART void fullestSound(int look)
    {
        beginTest("panel-0320-fullest" + lookWords(look));
        auto o = r320::open(look);
        if (o->panel == nullptr)
            return;
        r320::fullest(*o->synth);
        o->synth->getViewState().cardSizes.clear();
        r320::savePicture(*this, r320::shot(*o->panel), "fullest", look);
    }

    R320_TEST_APART void playView(int look)
    {
        beginTest("panel-0320-play, -plays-a, -plays-b, -plays-ab, -chord-wide" + lookWords(look));
        auto o = r320::open(look, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        r320::setPlain(synth, ids::arpEnabled, 1.0f);
        r320::savePicture(*this, r320::shot(panel), "play", look);
        auto& box = panel.board().arpBox();
        const auto arpArea = (box.arpLane().getSmallestIntegerContainer() + box.getPosition()).expanded(6).withWidth(320);
        for (const auto& [layers, name] : { std::pair { 0.0f, "plays-a" }, std::pair { 1.0f, "plays-b" }, std::pair { 2.0f, "plays-ab" } })
        {
            r320::setPlain(synth, ids::arpLayers, layers);
            r320::savePicture(*this, r320::shot(panel, arpArea, 3.0f), name, look);
        }
        r320::setPlain(synth, pv::soundChordParameterId("on"), 1.0f);
        r320::setPlain(synth, pv::soundChordParameterId("type"), 2.0f);
        box.setChordWide(true);
        const auto chordArea = (box.chordLane().getSmallestIntegerContainer() + box.getPosition()).expanded(6);
        r320::savePicture(*this, r320::shot(panel, chordArea, 2.0f), "chord-wide", look);
    }

    R320_TEST_APART void matrix(int look)
    {
        beginTest("panel-0320-matrix" + lookWords(look));
        auto o = r320::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        if (o->synth->getInterfaceModel().layerEmpty(1))
            panel.board().addLayerB();
        r320::manyRoutes(*o->synth);
        (void) r320::clicked(panel, "tab.matrix");
        (void) r320::clicked(panel, "matrix.list");
        r320::savePicture(*this, r320::shot(panel), "matrix", look);
    }

    R320_TEST_APART void fullViews(int look)
    {
        beginTest("panel-0320-full-ampeg, -full-va, -full-arp, -full-chord" + lookWords(look));
        {
            auto o = r320::open(look);
            if (o->panel == nullptr)
                return;
            auto& panel = *o->panel;
            (void) r320::clicked(panel, "card.A.AMPEG.grow");
            r320::savePicture(*this, r320::shot(panel), "full-ampeg", look);
            panel.board().rack().fold();
            panel.frameNow();
            // VA 1 to its full view: widened until its row has no room
            for (int i = 0; i < 4 && panel.board().rack().unfolded().source() == nullptr; ++i)
                (void) r320::clicked(panel, "card.A.G1.grow");
            r320::savePicture(*this, r320::shot(panel), "full-va", look);
        }
        auto o = r320::open(look, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& box = panel.board().arpBox();
        r320::setPlain(*o->synth, ids::arpEnabled, 1.0f);
        box.openFull(coolsynth::panel::ArpBox::Full::arp);
        r320::savePicture(*this, r320::shot(panel), "full-arp", look);
        box.closeFull();
        r320::setPlain(*o->synth, pv::soundChordParameterId("on"), 1.0f);
        r320::setPlain(*o->synth, pv::soundChordParameterId("type"), 2.0f);
        box.openFull(coolsynth::panel::ArpBox::Full::chord);
        r320::savePicture(*this, r320::shot(panel), "full-chord", look);
    }

    R320_TEST_APART void menus(int look)
    {
        beginTest("panel-0320-layer-menu, -sound-list" + lookWords(look));
        auto o = r320::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        panel.board().editor().showLayerMenu(0);
        r320::savePicture(*this, r320::shot(panel, { 0, 0, 1280, 700 }), "layer-menu", look);
        panel.board().menu().close(0);
        panel.frameNow();
        (void) r320::clicked(panel, "sound.name");
        r320::savePicture(*this, r320::shot(panel, { 0, 0, 1280, 900 }), "sound-list", look);
    }
};

static Snapshots0320Tests snapshots0320Tests;
