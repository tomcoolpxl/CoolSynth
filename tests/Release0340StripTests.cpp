// 0.34.0 (D662, D666, D667): the strip's low row and its tighter measures, the tall tiles of a long chain, the About box
// under the logo and Preferences' version line. The checks, each a UnitTest class of its own, then the pictures
// "PanelSnapshot (0.34.0 strip)" (panel-0340-*.png beside the test program, Ice first, then -fresh). Processors and
// editors on the heap (MSVC Debug frames).

#include <algorithm>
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
#include "ui/kit/Draw.h"

namespace
{
namespace r340s
{
    namespace tl = coolsynth::panel::topLayout;
    namespace kit = coolsynth::kit;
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

    juce::String said(juce::Rectangle<int> r) { return r.toString(); }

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

    /** What the board's sections draw, each part's area on the board (Release0250Tests' drawnOnBoard). */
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

    /** Layer A's slots as asked (types by name, "" for Off), layer B left empty: one layer of tiles on the strip. */
    void putType(SynthAudioProcessor& synth, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, 0);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(0, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** One layer of `tiles` tiles: three VAs and three Ladders, the Amp, then LoFi effects (7 to 13 tiles). */
    void oneLayerOf(SynthAudioProcessor& synth, int tiles)
    {
        synth.loadInit();
        for (int i = 0; i < 3; ++i)
        {
            putType(synth, 0, i, "VA");
            putType(synth, 1, i, "Ladder");
        }
        for (int i = 0; i < 6; ++i)
            putType(synth, 3, i, i < tiles - 7 ? juce::String("LoFi") : juce::String());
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

    /** The low row as a strip crop: the card's foot, the row (one line or two) and a little round it. */
    juce::Rectangle<int> rowCrop(bool twoLayers = true)
    {
        return { 0, static_cast<int>(tl::lowRowTop) - 8, 1280, static_cast<int>(twoLayers ? tl::lowRowHeight : tl::lowRowOneLayer) + 16 };
    }
    /** The top card, for the tiles (one layer: the card to 248). */
    juce::Rectangle<int> cardCrop(bool twoLayers)
    {
        return { 0, static_cast<int>(tl::cardTop) - 4, 1280, tl::stripHeightFor(twoLayers) - static_cast<int>(tl::cardTop) + 8 };
    }

    const juce::StringArray goneSliders { "tab.balance", "tab.detune", "tab.spread", "glide" };
}
}

namespace tl340 = coolsynth::panel::topLayout;

// ---- The strip's measures and the low row's places ------------------------------------------------------------------

class Release0340StripPlacesTests final : public juce::UnitTest
{
public:
    Release0340StripPlacesTests() : juce::UnitTest("0.34.0: the low row's places with two layers (D666, D667)", "Interface") {}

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
        r340s::twoLayersOf(panel, *o->synth);
        expect(board.playStrip().twoLayerForm(), "two layers: the low row one line");

        beginTest("The block on the faders' plate's right edge, ‹ on the scope's left edge, the parts in the low row");
        const auto block = coolsynth::panel::PlayStrip::lowRowPart("block");
        const auto unit = coolsynth::panel::PlayStrip::lowRowPart("unit");
        expectEquals(juce::roundToInt(block.getRight()), juce::roundToInt(tl340::fadersPlate().getRight()), "the block's right edge the faders' plate's");
        expectEquals(juce::roundToInt(unit.getX()), juce::roundToInt(tl340::scopeLeft()), "‹ on the scope's left edge");
        logMessage("the low row: the unit " + unit.toString() + " (name box " + coolsynth::panel::PlayStrip::lowRowPart("name").toString() + "), the block "
                   + block.toString() + " (Init " + coolsynth::panel::PlayStrip::lowRowPart("init").toString() + ", Save "
                   + coolsynth::panel::PlayStrip::lowRowPart("save").toString() + ", Revert " + coolsynth::panel::PlayStrip::lowRowPart("revert").toString() + ")");
        std::vector<juce::Rectangle<int>> parts;
        for (const auto* n : { "sound.previous", "sound.name", "sound.next", "sound.init", "sound.save", "sound.revert" })
        {
            const auto a = r340s::areaOf(board, n);
            expect(! a.isEmpty(), juce::String(n) + " shown");
            expect(a.getY() >= juce::roundToInt(tl340::lowRowTop) - 1 && a.getBottom() <= juce::roundToInt(tl340::lowRowTop + tl340::lowRowHeight) + 1,
                   juce::String(n) + " in the low row: " + r340s::said(a));
            parts.push_back(a);
        }
        for (std::size_t i = 1; i < parts.size(); ++i)
            expect(parts[i].getX() >= parts[i - 1].getRight() - 1, "left to right");

        beginTest("Brightness and Space in the room left of the unit, from the chain plate's left edge, of one width");
        const auto bright = r340s::areaOf(board, "brightness"), space = r340s::areaOf(board, "space");
        const auto room = tl340::slidersRoom();
        expect(! bright.isEmpty() && ! space.isEmpty(), "both shown");
        expectEquals(bright.getX(), juce::roundToInt(room.getX()), "Brightness from the room's start");
        expectEquals(bright.getWidth(), space.getWidth(), "one width");
        expect(space.getRight() <= juce::roundToInt(unit.getX()) - 12, "Space clear of the unit: " + r340s::said(space));
        logMessage("the sliders: room " + room.toString() + ", Brightness " + r340s::said(bright) + ", Space " + r340s::said(space));
        if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("brightness")); k != nullptr && k->placement.has_value())
            logMessage("Brightness's travel " + k->placement->track.toString() + ", its value " + k->placement->number.toString());

        beginTest("Balance, Detune, Spread and Glide gone from the strip; knobs() is 8 macros, 2 sliders, 4 faders");
        auto& strip = board.playStrip();
        for (const auto& n : r340s::goneSliders)
        {
            auto* c = board.map().find(n);
            expect(c == nullptr || ! strip.isParentOf(c), n + " not on the strip");
        }
        expect(board.map().find("volumeA") == nullptr && board.map().find("volumeB") == nullptr, "volumeA and volumeB not second names");
        expectEquals(static_cast<int>(strip.knobs().size()), 14, "14 knobs");
        expect(r340s::readOf(panel, "fader.effects").contains("FX Mix"), "FX Mix: " + r340s::readOf(panel, "fader.effects"));
    }
};

static Release0340StripPlacesTests release0340StripPlacesTests;

// ---- Save and Revert dim with nothing edited, Save's lamp, the pointer's segment ------------------------------------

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
        const auto lampOf = [&board](const juce::String& state)
        {
            for (const auto& p : r340s::drawnOnBoard(board))
                if (p.kind == "lamp" && p.text == state && p.area.getY() >= tl340::lowRowTop)
                    return true;
            return false;
        };
        expect(lampOf("off") && ! lampOf("on"), "the lamp drawn dark");

        beginTest("Edited: the words light, Save's lamp lit");
        r340s::setPlain(*o->synth, "pA.g1.level", 0.3f);
        panel.frameNow();
        expect(strip.editedDrawn(), "edited");
        expect(r340s::readOf(panel, "play.save").contains("lamp lit"), r340s::readOf(panel, "play.save"));
        expect(lampOf("on"), "the lamp drawn lit");

        beginTest("The pointer on Init: its segment a step lighter; off it, none");
        board.pointAtForTesting(board.map().find("sound.init"));
        panel.frameNow();
        expectEquals(strip.segmentPointed(), 0, "Init pointed");
        expect(r340s::readOf(panel, "sound.init").contains("a step lighter"), r340s::readOf(panel, "sound.init"));
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        expectEquals(strip.segmentPointed(), -1, "none pointed");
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
        expectEquals(logo.getHelpText(), juce::String("About CoolSynth"), "the logo's hint");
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
        expect(prefs.plateArea().contains(prefs.versionArea()), "inside the plate: " + prefs.versionArea().toString());
        prefs.hide();
        panel.frameNow();
        expect(board.map().find("prefs.version") == nullptr, "out of the map while closed");
    }
};

static Release0340AboutTests release0340AboutTests;

// ---- Tall tiles: a picture on each tile of a long one-layer chain ---------------------------------------------------

class Release0340TallTilesTests final : public juce::UnitTest
{
public:
    Release0340TallTilesTests() : juce::UnitTest("0.34.0: one layer of 8 or 13 tiles, each tile with its picture (D666)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (const int tiles : { 8, 13 })
            check(tiles);
    }

private:
    void check(int tiles)
    {
        beginTest(juce::String(tiles) + " tiles in one layer: a picture on each, inside the chain plate");
        auto o = r340s::open(1);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        auto& panel = *o->panel;
        r340s::oneLayerOf(*o->synth, tiles);
        panel.frameNow();
        expect(o->synth->getInterfaceModel().layerEmpty(1), "one layer");
        const auto plate = tl340::chainPlate();
        int pictures = 0;
        for (const auto& p : r340s::drawnOnBoard(panel.board()))
            if (p.kind == "picture" && plate.contains(p.area.getCentre()) && p.area.getBottom() <= tl340::platesBottom)
                ++pictures;
        logMessage(juce::String(tiles) + " tiles: " + juce::String(pictures) + " pictures");
        expect(pictures >= tiles, juce::String(tiles) + " tiles, " + juce::String(pictures) + " pictures");
    }
};

static Release0340TallTilesTests release0340TallTilesTests;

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
        expectEquals(strip.heightNow(), tl340::stripHeightFor(false));

        const auto& names = coolsynth::panel::PlayStrip::rowNames();
        expectEquals(names.size(), 16, "sixteen cells");
        std::array<std::vector<juce::Rectangle<int>>, 2> lines;
        for (int i = 0; i < names.size(); ++i)
        {
            const auto a = r340s::areaOf(board, names[i]);
            expect(! a.isEmpty(), names[i] + " shown");
            lines[static_cast<std::size_t>(i / 8)].push_back(a);
        }

        beginTest("The grid fills its room exactly: no gap between cells, 0 px free at each line's end");
        const auto room = tl340::gridRoom();
        const auto stripTop = board.getLocalArea(&strip, strip.getLocalBounds()).getY();
        for (const auto& line : lines)
        {
            if (line.size() != 8)
                continue;
            expectEquals(line.front().getX(), juce::roundToInt(room.getX()), "the line from the chain plate's left edge");
            expectEquals(line.back().getRight(), juce::roundToInt(room.getRight()), "0 px free: the line's end 12 before the sound's unit");
            for (std::size_t i = 1; i < line.size(); ++i)
                expectEquals(line[i].getX(), line[i - 1].getRight(), "cell " + juce::String(static_cast<int>(i)) + " on its neighbour's edge");
        }
        logMessage("the grid: room " + room.toString() + ", the first cell " + r340s::said(lines[0].front()) + ", line two's " + r340s::said(lines[1].front())
                   + ", strip top " + juce::String(stripTop));

        beginTest("Every line-two cell edge on a line-one cell edge; the lines 4 apart");
        for (std::size_t i = 0; i < 8 && i < lines[1].size() && i < lines[0].size(); ++i)
        {
            expectEquals(lines[1][i].getX(), lines[0][i].getX(), "cell " + juce::String(static_cast<int>(i)) + "'s left edge");
            expectEquals(lines[1][i].getRight(), lines[0][i].getRight(), "cell " + juce::String(static_cast<int>(i)) + "'s right edge");
        }
        expectEquals(lines[1][0].getY() - lines[0][0].getBottom(), juce::roundToInt(tl340::lowRowLineGap), "the lines' gap");

        beginTest("Names and values on shared lines: each line's names on one, its values on one; each knob 6 in from its cell");
        std::array<std::vector<coolsynth::controls::Knob*>, 2> knobs;
        for (int i = 0; i < 15; ++i)
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(names[i])); k != nullptr && k->placement.has_value())
                knobs[static_cast<std::size_t>(i / 8)].push_back(k);
        expectEquals(static_cast<int>(knobs[0].size() + knobs[1].size()), 15, "fifteen knobs");
        for (const auto& line : knobs)
            for (auto* k : line)
            {
                const auto& first = *line.front();
                const float nameY = k->getY() + k->placement->name.getY(), valueY = k->getY() + k->placement->number.getY();
                expectEquals(nameY, first.getY() + first.placement->name.getY(), k->name + ": the names' line");
                expectEquals(valueY, first.getY() + first.placement->number.getY(), k->name + ": the values' line");
                expectEquals(k->placement->name.getX(), k->placement->number.getX(), k->name + ": name over value, one left edge");
                expectWithinAbsoluteError(k->placement->centre.x - k->dial * 0.5f, 6.0f, 0.01f, k->name + ": 6 in from its cell");
            }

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

        beginTest("Unison voices pale unless Mode is Unison");
        auto* unison = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("row.unison"));
        if (unison != nullptr)
        {
            r340s::setPlain(*o->synth, "pA.play.mode", 0.0f);
            panel.frameNow();
            expect(unison->idle(), "idle with Mode not Unison");
            r340s::setPlain(*o->synth, "pA.play.mode", 3.0f);
            panel.frameNow();
            expect(! unison->idle(), "awake with Mode Unison");
        }

        beginTest("One layer, two, one again: the forms switch, no value changes");
        auto& state = o->synth->getValueTreeState();
        std::vector<std::pair<juce::String, float>> before;
        for (int i = 0; i < names.size(); ++i)
            if (auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(names[i])); k != nullptr && k->parameter() != nullptr)
                before.emplace_back(k->parameter()->getParameterID(), k->parameter()->getValue());
        expectEquals(static_cast<int>(before.size()), 15, "fifteen settings");
        r340s::twoLayersOf(panel, *o->synth);
        expect(strip.twoLayerForm(), "two layers");
        expectEquals(strip.heightNow(), tl340::stripHeightFor(true));
        expect(board.map().find("row.pan") == nullptr, "the row's names gone with two layers");
        r340s::oneLayer(panel, *o->synth);
        expect(! strip.twoLayerForm(), "one layer again");
        for (const auto& [id, value] : before)
            if (auto* p = state.getParameter(id))
                expectWithinAbsoluteError(p->getValue(), value, 1.0e-6f, id + " unchanged");
    }
};

static Release0340OneLayerRowTests release0340OneLayerRowTests;

// ---- The pictures ---------------------------------------------------------------------------------------------------

class Release0340StripSnapshots final : public juce::UnitTest
{
public:
    Release0340StripSnapshots() : juce::UnitTest("PanelSnapshot (0.34.0 strip)", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            lowRow(look);
            oneLayerRow(look);
            tiles(look, 8);
            tiles(look, 13);
            about(look);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 1 ? juce::String(" (Ice)") : juce::String(" (Fresh)"); }

    void lowRow(int look)
    {
        beginTest("panel-0340-low-row, -low-row-edited, -low-row-pointed (2x)" + lookWords(look));
        auto o = r340s::open(look);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        auto& panel = *o->panel;
        r340s::twoLayersOf(panel, *o->synth);
        r340s::savePicture(*this, r340s::shot(panel, r340s::rowCrop(), 2.0f), "low-row", look);
        r340s::setPlain(*o->synth, "pA.g1.level", 0.3f);
        r340s::savePicture(*this, r340s::shot(panel, r340s::rowCrop(), 2.0f), "low-row-edited", look);
        panel.board().pointAtForTesting(panel.board().map().find("sound.init"));
        r340s::savePicture(*this, r340s::shot(panel, r340s::rowCrop(), 2.0f), "low-row-pointed", look);
        panel.board().pointAtForTesting(nullptr);
    }

    void tiles(int look, int count)
    {
        beginTest("panel-0340-tiles-" + juce::String(count) + " (one layer, the top card)" + lookWords(look));
        auto o = r340s::open(look);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        r340s::oneLayerOf(*o->synth, count);
        r340s::savePicture(*this, r340s::shot(*o->panel, r340s::cardCrop(false), 2.0f), "tiles-" + juce::String(count), look);
    }

    void oneLayerRow(int look)
    {
        beginTest("panel-0340-one-layer-row, -one-layer-row-unison (2x)" + lookWords(look));
        auto o = r340s::open(look);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        auto& panel = *o->panel;
        r340s::oneLayer(panel, *o->synth);
        expect(! panel.board().playStrip().twoLayerForm(), "one layer");
        r340s::savePicture(*this, r340s::shot(panel, r340s::cardCrop(false), 2.0f), "one-layer-row", look);
        r340s::setPlain(*o->synth, "pA.play.mode", 3.0f); // Unison: Unison voices awake
        r340s::savePicture(*this, r340s::shot(panel, r340s::rowCrop(false), 2.0f), "one-layer-row-unison", look);
    }

    void about(int look)
    {
        beginTest("panel-0340-about (the About box under the logo)" + lookWords(look));
        auto o = r340s::open(look);
        if (o->panel == nullptr)
            return expect(false, "the panel");
        auto& panel = *o->panel;
        (void) r340s::clicked(panel, "logo");
        expect(panel.board().playStrip().aboutBox().showing(), "open");
        r340s::savePicture(*this, r340s::shot(panel, { 0, 0, 640, tl340::stripHeight }, 2.0f), "about", look);
    }
};

static Release0340StripSnapshots release0340StripSnapshots;
