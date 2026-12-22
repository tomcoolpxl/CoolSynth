// 0.33.0 (D651 to D658): the navigation in the title bar and the strip's bar with the sound's block and six wide sliders
// (D652, D653, D656, D657). The checks, then the pictures "PanelSnapshot (0.33.0): ..." (panel-0330-*.png beside the test
// program, Ice first, then -fresh). Processors and editors on the heap, each check in a member function of its own (MSVC
// Debug frames).

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/SlotClipboard.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/ArpStepGrid.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

#if JUCE_MSVC
 #define R330_TEST_APART __declspec(noinline)
#else
 #define R330_TEST_APART
#endif

namespace
{
namespace r330
{
    namespace ids = coolsynth::parameters::ids;
    namespace tl = coolsynth::panel::topLayout;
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

    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0330-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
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

    juce::String typeOf(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type"));
        return t != nullptr ? t->getCurrentChoiceName() : juce::String();
    }

    bool setType(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& name)
    {
        auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type"));
        if (t == nullptr || t->choices.indexOf(name) < 0)
            return false;
        t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(t->choices.indexOf(name))));
        return true;
    }

    /** The open menu's rows, "Paste (dim: nothing copied)" for an idle one with its reason. */
    juce::String rowsOf(coolsynth::panel::Menu& menu)
    {
        juce::StringArray out;
        for (const auto& r : menu.rows())
            if (r.text.isNotEmpty())
                out.add(r.text + (r.enabled ? juce::String() : " (dim: " + r.right + ")"));
        return out.joinIntoString(" | ");
    }

    juce::String rightOf(coolsynth::panel::Menu& menu, const juce::String& text)
    {
        for (const auto& r : menu.rows())
            if (r.text == text)
                return r.right;
        return {};
    }

    const juce::StringArray navNames { "tab.layerA", "tab.layerB", "tab.matrix", "view.play", "view.editor", "view.controls", "view.keys" };
    const juce::StringArray sliderNames { "tab.balance", "tab.detune", "tab.spread", "glide", "brightness", "space" };
}
}

namespace tl = coolsynth::panel::topLayout;

class Release0330Tests final : public juce::UnitTest
{
public:
    Release0330Tests() : juce::UnitTest("0.33.0: the title bar, the strip's bar, card copy and paste, Tremolo, the arp's enhanced view", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        titleBar();
        stripBar();
        heights();
        cardMenu();
        modulatorMenu();
        arpEnhanced();
        arpSteps();
    }

private:
    R330_TEST_APART void titleBar()
    {
        beginTest("The navigation in the title bar: four recessed groups after the logo, the bar's parts after them, nothing on another");
        auto o = r330::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        std::vector<juce::Rectangle<int>> areas;
        for (const auto& name : r330::navNames)
        {
            const auto a = r330::areaOf(board, name);
            expect(! a.isEmpty(), name + " shown");
            expectEquals(a.getY(), static_cast<int>(tl::buttonTop), name + ": 10 down in the title bar");
            expectEquals(a.getHeight(), static_cast<int>(tl::buttonHeight), name + ": 28 high");
            expect(a.getX() >= static_cast<int>(tl::navLeft), name + " after the logo: " + r330::said(a));
            areas.push_back(a);
        }
        for (std::size_t i = 1; i < areas.size(); ++i)
            expect(areas[i].getX() > areas[i - 1].getRight() - 1, "left to right, apart: " + r330::navNames[static_cast<int>(i)]);
        expectEquals(areas[1].getX() - areas[0].getRight(), 1, "Layer A | Layer B joined 1 apart");
        expectEquals(areas[4].getX() - areas[3].getRight(), 1, "Play | Editor joined 1 apart");
        expectEquals(areas[6].getX() - areas[5].getRight(), 8, "Controls and Keys 8 apart");
        // the bar's own parts after the navigation, and the right end's parts clear of them
        const auto tempo = r330::areaOf(board, "tempo"), arp = r330::areaOf(board, "play.arp"), panic = r330::areaOf(board, "play.panic");
        expect(tempo.getX() >= areas.back().getRight() + 15, "the tempo after the navigation's last recess: " + r330::said(tempo));
        expect(! arp.isEmpty() && ! panic.isEmpty() && arp.getRight() < panic.getX(), "the Arp before Panic: " + r330::said(arp) + ", " + r330::said(panic));
        for (const auto& name : { "voices", "load" })
            if (const auto a = r330::areaOf(board, name); ! a.isEmpty())
                expect(! a.intersects(arp) && a.getX() >= arp.getRight(), juce::String(name) + " clear of the Arp: " + r330::said(a));
        // pairs without lamps, the picked layer and the chosen view filled; lamps only on Matrix, Controls, Keys
        expect(r330::readOf(panel, "tab.layerA").contains("picked: filled pale blue"), "Layer A picked: " + r330::readOf(panel, "tab.layerA"));
        expect(r330::readOf(panel, "tab.layerB").contains("paler"), "+ Layer B paler with one layer: " + r330::readOf(panel, "tab.layerB"));
        expect(r330::readOf(panel, "view.editor").contains("chosen: filled light"), "Editor chosen: " + r330::readOf(panel, "view.editor"));
        expect(r330::readOf(panel, "view.controls").contains("lamp lit"), "Controls' lamp lit: " + r330::readOf(panel, "view.controls"));
        expect(r330::readOf(panel, "tab.matrix").contains("lamp dark"), "Matrix's lamp dark: " + r330::readOf(panel, "tab.matrix"));
        // a click on Layer B adds a layer and picks it; the bar's parts after the navigation stay
        expect(r330::clicked(panel, "tab.layerB"), "+ Layer B clicked");
        expect(! o->synth->getInterfaceModel().layerEmpty(1) && o->synth->getViewState().tab == 1, "layer B made and picked");
        expectEquals(r330::areaOf(board, "tempo").getX(), tempo.getX(), "the tempo stays where it was");
        expect(r330::readOf(panel, "tab.layerB").contains("picked"), "Layer B picked: " + r330::readOf(panel, "tab.layerB"));
        // the strip's letters: plain, a click on a row still picks its layer
        expect(r330::clicked(panel, "picture.A"), "row A clicked");
        expectEquals(o->synth->getViewState().tab, 0, "a click on row A picks layer A");
    }

    R330_TEST_APART void stripBar()
    {
        beginTest("The strip's bar: the sound's block under the faders' plate, six sliders of one length evenly spread");
        auto o = r330::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto block = tl::soundBlock().toNearestInt();
        expectEquals(block.getX(), juce::roundToInt(tl::fadersPlate().getX()), "the block on the faders' plate's left edge");
        expectEquals(block.getRight(), juce::roundToInt(tl::fadersPlate().getRight()), "and its right edge");
        expectEquals(block.getHeight(), 62, "the bar 62 high");
        const auto name = r330::areaOf(board, "sound.name");
        expect(name == tl::nameLine().toNearestInt(), "the name box the block's first line: " + r330::said(name));
        std::vector<juce::Rectangle<int>> line2;
        for (const auto& n : { "sound.previous", "sound.next", "sound.init", "sound.save", "sound.revert" })
        {
            const auto a = r330::areaOf(board, n);
            expect(! a.isEmpty() && tl::buttonsLine().toNearestInt().contains(a), juce::String(n) + " on the second line: " + r330::said(a));
            line2.push_back(a);
        }
        if (line2.size() == 5)
        {
            expectEquals(line2.front().getX(), block.getX(), "‹ on the block's left edge");
            expectEquals(line2.back().getRight(), block.getRight(), "Revert on its right edge");
            for (std::size_t i = 1; i < line2.size(); ++i)
                expect(line2[i].getX() >= line2[i - 1].getRight() + 4, "the buttons apart");
        }
        // Init loads the plain starting sound
        (void) r330::clicked(panel, "sound.init");
        expect(o->synth->getInterfaceModel().layerEmpty(1), "Init: no layer B");
        expect(o->synth->getPatchName().containsIgnoreCase("init"), "Init loaded: " + o->synth->getPatchName());
        // the sliders
        std::vector<juce::Rectangle<int>> sliders;
        for (const auto& n : r330::sliderNames)
        {
            const auto a = r330::areaOf(board, n);
            expect(! a.isEmpty(), n + " shown");
            expect(tl::slidersRow().toNearestInt().expanded(1).contains(a), n + " inside the bar left of the block: " + r330::said(a));
            sliders.push_back(a);
        }
        if (sliders.size() == 6)
        {
            for (const auto& s : sliders)
                expectEquals(s.getWidth(), sliders.front().getWidth(), "one length");
            for (std::size_t i = 2; i < sliders.size(); ++i)
                expect(std::abs((sliders[i].getX() - sliders[i - 1].getRight()) - (sliders[1].getX() - sliders[0].getRight())) <= 1, "even gaps");
            expect(sliders.back().getRight() < block.getX(), "clear of the block");
            expect(sliders.front().getWidth() >= 120, "long sliders: " + juce::String(sliders.front().getWidth()));
        }
        // layer B's three pale with one layer
        expect(r330::readOf(panel, "tab.balance").isNotEmpty(), "Balance read: " + r330::readOf(panel, "tab.balance"));
    }

    R330_TEST_APART void cardMenu()
    {
        namespace clip = coolsynth::ui::clip;
        beginTest("A card's head menu as Bitwig's: Cut, Copy, Paste, Duplicate, Delete; Paste only where it fits, else idle with why");
        clip::keepInProgramForTesting(); // never the computer's clipboard
        clip::setText({});
        auto o = r330::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& synth = *o->synth;
        auto& menu = board.menu();
        expect(r330::setType(synth, "pA.i1", "Chorus"), "A's first effect a Chorus");
        for (int i = 2; i <= 6; ++i)
            (void) r330::setType(synth, "pA.i" + juce::String(i), "Off");
        panel.frameNow();
        expect(r330::clicked(panel, "card.A.I1.menu") && menu.showing(), "the Chorus's menu by its name");
        expectEquals(r330::rowsOf(menu), juce::String("Cut | Copy | Paste (dim: nothing copied) | Duplicate | Delete | Copy with modulation | Copy to layer B | "
                                                     "Change type | Swap with | Reset | Keep this size"),
                     "Bitwig's five first");
        r330::savePicture(*this, r330::shot(panel), "card-menu", 1);
        expect(r330::clicked(panel, "card.A.I1.menu.Copy"), "Copy");
        expectEquals(clip::familyOf(clip::text()), juce::String("effect"));
        // an effect pastes into an effect slot of either lane and either layer, nowhere else
        expect(clip::fits(synth, clip::text(), { clip::Spot::Kind::insert, 1, 3 }), "into B's third effect");
        expect(clip::fits(synth, clip::text(), { clip::Spot::Kind::master, 0, 2 }), "into a master effect");
        expect(! clip::fits(synth, clip::text(), { clip::Spot::Kind::source, 0, 1 }), "not into a source");
        expect(! clip::fits(synth, clip::text(), { clip::Spot::Kind::filter, 0, 1 }), "not into a filter");
        expect(r330::clicked(panel, "card.A.G1.menu") && menu.showing(), "the source's menu");
        expectEquals(r330::rightOf(menu, "Paste"), juce::String("an effect copied"), "Paste idle, with why");
        menu.close();
        juce::String said;
        expect(clip::paste(synth, clip::text(), { clip::Spot::Kind::master, 0, 2 }, said), said);
        expectEquals(r330::typeOf(synth, "f2"), juce::String("Chorus"), "pasted into the master's second effect");
        // Duplicate: the next empty effect slot of the layer, the clipboard as it was
        const auto held = clip::text();
        expect(r330::clicked(panel, "card.A.I1.menu") && r330::clicked(panel, "card.A.I1.menu.Duplicate"), "Duplicate");
        expectEquals(r330::typeOf(synth, "pA.i2"), juce::String("Chorus"), "duplicated into A's second effect");
        expect(clip::text() == held, "the clipboard untouched");
        expect(board.hintLine().says().startsWith("Duplicated "), board.hintLine().says());
        // Delete and Cut
        expect(r330::clicked(panel, "card.A.I2.menu") && r330::clicked(panel, "card.A.I2.menu.Delete"), "Delete");
        expectEquals(r330::typeOf(synth, "pA.i2"), juce::String("Off"), "deleted");
        expect(synth.undo() && r330::typeOf(synth, "pA.i2") == "Chorus", "Delete one undo step");
        panel.frameNow();
        clip::setText({});
        expect(r330::clicked(panel, "card.A.I2.menu") && r330::clicked(panel, "card.A.I2.menu.Cut"), "Cut");
        expectEquals(r330::typeOf(synth, "pA.i2"), juce::String("Off"), "cut away");
        expectEquals(clip::familyOf(clip::text()), juce::String("effect"), "and on the clipboard");
        expect(board.hintLine().says().startsWith("Cut A"), board.hintLine().says());
        // across sounds in a session: another sound loaded, the copy still pastes
        synth.setCurrentProgram(juce::jmax(0, r330::soundNamed("Supersaw")));
        panel.frameNow();
        expect(clip::paste(synth, clip::text(), { clip::Spot::Kind::insert, 0, 4 }, said), said);
        expectEquals(r330::typeOf(synth, "pA.i4"), juce::String("Chorus"), "pasted into another sound");
        // Ctrl+X and Ctrl+D over a card
        (void) r330::setType(synth, "pA.p2", "Off");
        (void) r330::setType(synth, "pA.p3", "Off");
        panel.frameNow();
        board.pointAtForTesting(board.map().find("card.A.P1"));
        const auto filter = r330::typeOf(synth, "pA.p1");
        expect(panel.keyPressed(juce::KeyPress('d', juce::ModifierKeys::commandModifier, 0)), "Ctrl+D taken");
        expectEquals(r330::typeOf(synth, "pA.p2"), filter, "Ctrl+D duplicated the filter");
        expect(panel.keyPressed(juce::KeyPress('x', juce::ModifierKeys::commandModifier, 0)), "Ctrl+X taken");
        expectEquals(r330::typeOf(synth, "pA.p1"), juce::String("Off"), "Ctrl+X cut it");
        expectEquals(clip::familyOf(clip::text()), juce::String("filter or shaper"));
        board.pointAtForTesting(nullptr);
    }

    R330_TEST_APART void modulatorMenu()
    {
        namespace clip = coolsynth::ui::clip;
        beginTest("The modulator card's menu: Cut, Copy, Paste, Duplicate, Delete, Reset; Duplicate to the next free LFO");
        clip::keepInProgramForTesting();
        clip::setText({});
        auto o = r330::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& menu = board.menu();
        auto& strip = board.rack().strip();
        if (! strip.shows("lfo1"))
            (void) panel.clickForMcp("source.add", std::nullopt, "LFO 1");
        (void) r330::clicked(panel, "source.lfo1");
        expect(strip.shows("lfo1"), "LFO 1's tile");
        expect(r330::clicked(panel, "modrow.menu") && menu.showing(), "its menu");
        expectEquals(r330::rowsOf(menu), juce::String("Cut | Copy | Paste (dim: nothing copied) | Duplicate | Delete | Reset"));
        r330::setPlain(*o->synth, "pA.lfo1.rate", 7.0f);
        expect(r330::clicked(panel, "modrow.menu.Duplicate"), "Duplicate");
        juce::String twin;
        for (const auto& k : { "lfo2", "glfo1", "glfo2" })
            if (strip.shows(k) && twin.isEmpty())
                twin = k;
        expect(twin.isNotEmpty(), "a second LFO's tile shown: " + twin);
        expect(board.hintLine().says().startsWith("Duplicated "), board.hintLine().says());
        expect(r330::clicked(panel, "modrow.menu") && r330::clicked(panel, "modrow.menu.Delete"), "Delete the chosen one");
        expect(board.hintLine().says().startsWith("Deleted "), board.hintLine().says());
    }

    R330_TEST_APART void heights()
    {
        beginTest("The window keeps 0.32.0's heights; the rows below share the freed 14");
        coolsynth::ui::ViewState v;
        v.macrosOpen = true;
        v.lidOpen = true;
        v.playOpen = false;
        v.keysFolded = false;
        expectEquals(v.designHeight(), 994, "Controls, Editor and Keys: 994 as before");
        v.lidOpen = false;
        v.playOpen = true;
        expectEquals(v.designHeight(), 279 + 86 + 214 + 12 + 26 + 68, "Controls, Play and Keys as 0.32.0's");
        v.arpEnhanced = true;
        expectEquals(v.designHeight(), 279 + 86 + 214 + 12 + 26 + 68 + 114, "the Arp enhanced: a row and a gap more");
    }

    R330_TEST_APART void arpEnhanced()
    {
        beginTest("The Arp card's states: the edge tab opens the enhanced view, its up arrow goes back, Fold and Open, kept with the sound");
        using View = coolsynth::panel::ArpBox::ArpView;
        auto o = r330::open(1, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& arps = board.arpBox();
        const int heightBefore = board.designHeight();
        const auto voicesBefore = r330::areaOf(board, "lane.voices");
        expect(arps.arpViewShown() == View::normal, "a sound without the state: normal");
        expect(! r330::areaOf(board, "arp.edge").isEmpty(), "the down arrow on the normal card");
        expect(r330::areaOf(board, "arp.fold").isEmpty() && r330::areaOf(board, "arp.grid").isEmpty(), "no Fold, no grid on the normal card");
        expect(r330::clicked(panel, "arp.edge"), "the down arrow clicked");
        expect(arps.arpViewShown() == View::enhanced, "enhanced");
        expectEquals(board.designHeight(), heightBefore + 114, "the window a row and a gap taller");
        expectEquals(r330::areaOf(board, "lane.voices").getY(), voicesBefore.getY() + 114, "the Voices row 114 lower");
        const auto card = arps.arpCard();
        expectEquals(juce::roundToInt(card.getWidth()), 966, "the card 966 wide (the drawing's)");
        expectEquals(juce::roundToInt(card.getHeight()), 199, "two rows and their gap high, 9 and 10 inside the lane");
        const auto grid = arps.stepGridArea();
        expectEquals(juce::roundToInt(grid.getX() - card.getX()), 538, "the grid 538 in");
        expectEquals(juce::roundToInt(grid.getWidth()), 392, "the grid 392 wide");
        expect(card.contains(grid), "the grid inside the card");
        expect(! r330::areaOf(board, "arp.stepCount").isEmpty(), "Steps shown");
        expect(! r330::areaOf(board, "arp.fold").isEmpty(), "Fold shown");
        expect(! r330::areaOf(board, "arp.more").isEmpty(), "the full view's arrow shown");
        // every control inside the card, none on another
        std::vector<juce::Rectangle<int>> parts;
        for (auto* k : arps.knobs())
            if (k->isVisible() && arps.arpCard().contains(k->getBounds().toFloat().getCentre()))
                parts.push_back(k->getBounds());
        parts.push_back(arps.stepsKnob().getBounds());
        for (std::size_t i = 0; i < parts.size(); ++i)
        {
            expect(card.toNearestInt().contains(parts[i]), "a knob inside the card: " + r330::said(parts[i]));
            for (std::size_t j = i + 1; j < parts.size(); ++j)
                expect(! parts[i].intersects(parts[j]), "knobs apart: " + r330::said(parts[i]) + " " + r330::said(parts[j]));
            expect(! parts[i].toFloat().intersects(grid), "a knob off the grid");
        }
        // Fold, then Open: back to enhanced
        expect(r330::clicked(panel, "arp.fold"), "Fold clicked");
        expect(arps.arpViewShown() == View::folded, "folded");
        expectEquals(juce::roundToInt(arps.arpLane().getWidth()), 102, "the folded lane 102 wide");
        expectEquals(board.designHeight(), heightBefore, "the window back to its height");
        expect(r330::areaOf(board, "arp.edge").isEmpty() && r330::areaOf(board, "arp.more").isEmpty(), "folded: no arrows");
        expect(! r330::areaOf(board, "arp.on").isEmpty(), "the Arp switch stays");
        expect(r330::clicked(panel, "arp.open"), "Open clicked");
        expect(arps.arpViewShown() == View::enhanced, "Open: enhanced again, as it was left");
        // the full view from it, and back
        expect(r330::clicked(panel, "arp.more") && arps.fullShown() == coolsynth::panel::ArpBox::Full::arp, "the full view from the enhanced card");
        arps.closeFull();
        panel.frameNow();
        expect(arps.arpViewShown() == View::enhanced, "closing the full view: enhanced still");
        // kept with the sound: its state saved and loaded
        juce::MemoryBlock state;
        o->synth->getStateInformation(state);
        expect(r330::clicked(panel, "arp.edge") && arps.arpViewShown() == View::normal, "the up arrow: normal again");
        expectEquals(board.designHeight(), heightBefore, "its height again");
        o->synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        panel.frameNow();
        expect(arps.arpViewShown() == View::enhanced, "the saved state brings the enhanced card back");
        expectEquals(board.designHeight(), heightBefore + 114, "and its height");
        // a factory sound has none: normal
        o->synth->setCurrentProgram(juce::jmax(0, r330::soundNamed("Basic Saw")));
        panel.frameNow();
        expect(arps.arpViewShown() == View::normal, "a factory sound: normal");
        // Init: normal
        (void) r330::clicked(panel, "arp.edge");
        o->synth->loadInit();
        panel.frameNow();
        expect(arps.arpViewShown() == View::normal, "Init: normal");
    }

    R330_TEST_APART void arpSteps()
    {
        beginTest("The step grid: Steps, each step's on, velocity and length drawn; old sounds all on at full velocity and length");
        using Lane = coolsynth::panel::ArpStepGrid::Lane;
        auto o = r330::open(1, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& arps = panel.board().arpBox();
        const auto value = [&synth](const char* id)
        {
            auto* p = synth.getValueTreeState().getParameter(id);
            return p != nullptr ? p->convertFrom0to1(p->getValue()) : -1.0f;
        };
        // an old sound: every step on, at 100 %, 16 steps
        for (std::size_t i = 0; i < 16; ++i)
            expect(value(r330::ids::arpStepOnIds[i]) == 1.0f && value(r330::ids::arpStepVelocityIds[i]) == 1.0f && value(r330::ids::arpStepLengthIds[i]) == 1.0f,
                   "step " + juce::String(static_cast<int>(i) + 1) + " on, 100 %, 100 %");
        expectEquals(juce::roundToInt(value(r330::ids::arpSteps)), 16, "16 steps");
        expect(r330::clicked(panel, "arp.edge"), "enhanced");
        auto& grid = arps.stepGrid();
        // the mouse: a click on step 3's mark, a drag over steps 5 to 8 in Velocity at half height, a click in step 2's
        // Length at a quarter across
        const auto press = [&grid](juce::Point<float> from, juce::Point<float> to)
        {
            const auto event = [&grid](juce::Point<float> at, bool dragging, juce::Point<float> down)
            {
                return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys(dragging ? juce::ModifierKeys::leftButtonModifier : 0),
                                        juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &grid, &grid, juce::Time::getCurrentTime(), down,
                                        juce::Time::getCurrentTime(), 1, dragging);
            };
            grid.mouseDown(event(from, false, from));
            grid.mouseDrag(event(to, true, from));
            grid.mouseUp(event(to, true, from));
        };
        const auto column = [](int i, Lane lane) { return coolsynth::panel::ArpStepGrid::stepColumn(i, lane); };
        press(column(2, Lane::on).getCentre(), column(2, Lane::on).getCentre());
        expect(value(r330::ids::arpStepOnIds[2]) == 0.0f, "step 3 off");
        const auto velocityLane = coolsynth::panel::ArpStepGrid::laneSpan(Lane::velocity);
        const float half = velocityLane.getEnd() - (velocityLane.getLength() - 2.0f) * 0.5f;
        press({ column(4, Lane::velocity).getCentreX(), half }, { column(7, Lane::velocity).getCentreX(), half });
        expectWithinAbsoluteError(value(r330::ids::arpStepVelocityIds[4]), 0.5f, 0.02f, "step 5 velocity half");
        expectWithinAbsoluteError(value(r330::ids::arpStepVelocityIds[7]), 0.5f, 0.02f, "step 8 velocity half");
        expectWithinAbsoluteError(value(r330::ids::arpStepVelocityIds[8]), 1.0f, 0.001f, "step 9 untouched");
        const auto len = column(1, Lane::length);
        press({ len.getX() + 2.0f + (len.getWidth() - 4.0f) * 0.25f, len.getCentreY() }, { len.getX() + 2.0f + (len.getWidth() - 4.0f) * 0.25f, len.getCentreY() });
        expectWithinAbsoluteError(value(r330::ids::arpStepLengthIds[1]), 0.25f, 0.02f, "step 2 a quarter long");
        // one gesture, one undo step: undo the length, the velocity drag stays
        synth.undo();
        panel.frameNow();
        expectWithinAbsoluteError(value(r330::ids::arpStepLengthIds[1]), 1.0f, 0.001f, "undo: step 2 whole again");
        expectWithinAbsoluteError(value(r330::ids::arpStepVelocityIds[4]), 0.5f, 0.02f, "the velocity drag kept");
        // read_screen's words
        panel.frameNow();
        const auto words = r330::readOf(panel, "arp.grid");
        expect(words.contains("16 steps") && words.contains("off") && words.contains(" 50 "), words);
        // Steps: the knob sets the count, the steps past it faint
        r330::setPlain(synth, r330::ids::arpSteps, 8.0f);
        panel.frameNow();
        expectEquals(grid.stepsNow(), 8, "Steps 8");
    }
};

static Release0330Tests release0330Tests;

class Snapshots0330Tests final : public juce::UnitTest
{
public:
    Snapshots0330Tests() : juce::UnitTest("PanelSnapshot (0.33.0): the title bar, the strip's bar, copy and paste, Tremolo, the arp", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            panels(look);
            closeUps(look);
            arpPictures(look);
            tremolo(look);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    R330_TEST_APART void panels(int look)
    {
        beginTest("panel-0330-one-layer, -two-layers-b, -play" + lookWords(look));
        {
            auto o = r330::open(look);
            if (o->panel == nullptr)
                return;
            auto& panel = *o->panel;
            o->synth->loadInit();
            r330::savePicture(*this, r330::shot(panel), "one-layer", look);
            panel.board().addLayerB();
            (void) r330::clicked(panel, "picture.B");
            r330::savePicture(*this, r330::shot(panel), "two-layers-b", look);
        }
        {
            auto o = r330::open(look, "Basic Saw", false);
            if (o->panel == nullptr)
                return;
            r330::setPlain(*o->synth, r330::ids::arpEnabled, 1.0f);
            r330::savePicture(*this, r330::shot(*o->panel), "play", look);
        }
    }

    R330_TEST_APART void closeUps(int look)
    {
        beginTest("panel-0330-title-bar, -strip-bar, -edited-long (2x)" + lookWords(look));
        auto o = r330::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        panel.board().addLayerB();
        (void) r330::clicked(panel, "picture.B");
        r330::savePicture(*this, r330::shot(panel, { 0, 0, 1280, 48 }, 2.0f), "title-bar", look);
        r330::savePicture(*this, r330::shot(panel, { 0, 50, 1280, 220 }, 2.0f), "strip-bar", look);
        // the longest factory name with "(edited)": shortened with an ellipsis, "(edited)" whole; Save lit
        const auto font = coolsynth::panel::type::wellName();
        juce::String longest;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (const auto& n = coolsynth::presets::getFactoryPreset(i).name; coolsynth::panel::widthOf(font, n) > coolsynth::panel::widthOf(font, longest))
                longest = n;
        o->synth->setPatchIdentity(longest + " and a much longer name", true);
        r330::setPlain(*o->synth, "pA.g1.level", 0.3f);
        r330::savePicture(*this, r330::shot(panel, tl_block(), 3.0f), "edited-long", look);
    }

    static juce::Rectangle<int> tl_block() { return coolsynth::panel::topLayout::soundBlock().toNearestInt().expanded(8); }

    R330_TEST_APART void arpPictures(int look)
    {
        beginTest("panel-0330-arp-enhanced, -arp-enhanced-card (2x), -arp-normal-card (2x), -arp-folded (2x)" + lookWords(look));
        auto o = r330::open(look, "Basic Saw", false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& arps = board.arpBox();
        r330::setPlain(*o->synth, r330::ids::arpEnabled, 1.0f);
        const auto lanes = [&board, &arps] { return board.getLocalArea(&arps, arps.arpLane().toNearestInt()).expanded(4); };
        r330::savePicture(*this, r330::shot(panel, lanes(), 2.0f), "arp-normal-card", look);
        // the drawing's steps (its data-on, data-vel, data-len) and its playing step 6, notes as Up over four keys
        const int onSteps[] { 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 1 };
        const int velocities[] { 100, 62, 80, 70, 92, 55, 80, 76, 98, 60, 84, 66, 90, 58, 80, 72 };
        const int lengths[] { 45, 30, 50, 70, 40, 100, 50, 25, 45, 35, 60, 80, 40, 30, 50, 95 };
        for (std::size_t i = 0; i < 16; ++i)
        {
            r330::setPlain(*o->synth, r330::ids::arpStepOnIds[i], static_cast<float>(onSteps[i]));
            r330::setPlain(*o->synth, r330::ids::arpStepVelocityIds[i], static_cast<float>(velocities[i]) / 100.0f);
            r330::setPlain(*o->synth, r330::ids::arpStepLengthIds[i], static_cast<float>(lengths[i]) / 100.0f);
        }
        (void) r330::clicked(panel, "arp.edge");
        std::array<int, 16> notes {};
        const int keys[] { 60, 64, 67, 71 };
        for (std::size_t i = 0, k = 0; i < 16; ++i)
            notes[i] = onSteps[i] != 0 ? keys[k++ % 4] : -1;
        arps.stepGrid().showLive(5, notes);
        arps.stepGrid().holdLive(true);
        r330::savePicture(*this, r330::shot(panel), "arp-enhanced", look);
        r330::savePicture(*this, r330::shot(panel, lanes(), 2.0f), "arp-enhanced-card", look);
        (void) r330::clicked(panel, "arp.fold");
        r330::savePicture(*this, r330::shot(panel, board.getLocalArea(&arps, arps.arpLane().toNearestInt()).expanded(4).withWidth(300), 2.0f), "arp-folded", look);
    }

    R330_TEST_APART void tremolo(int look)
    {
        beginTest("panel-0330-tremolo" + lookWords(look));
        auto o = r330::open(look);
        if (o->panel == nullptr)
            return;
        expect(r330::setType(*o->synth, "pA.i1", "Tremolo"), "A's first effect a Tremolo");
        // its defaults (Rate 4 Hz, Depth 50 %, Mix 100 %) with Shape 30 % and Stereo Phase 90°: both sides drawn
        const float plain[] { 4.0f, 0.5f, 0.3f, 90.0f, 1.0f };
        for (int i = 0; i < 5; ++i)
            r330::setPlain(*o->synth, "pA.i1.p" + juce::String(i + 1), plain[i]);
        r330::savePicture(*this, r330::shot(*o->panel), "tremolo", look);
    }
};

static Snapshots0330Tests snapshots0330Tests;
