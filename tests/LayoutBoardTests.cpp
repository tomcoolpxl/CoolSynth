// 0.14.0 (WP40, D566): the outside designer's layout in the open lid. The rows and cards in his sizes with Fold under
// each card's picture, the tab row with Hide pinned, the Pinned bar's eight places (a free place empty, drawn with the
// designer's dotted ring; the four defaults no longer fill knobs 5 to 8), the panel's heights. The numbers are the
// spec's (docs/design/interface-packages/WP40-simplified-layout.md), on the board's 1280. Groups "WP40: ..." and the
// pictures "PanelSnapshot (0.14.0, WP40)" (panel-wp40-*.png beside the test program, Ice first, then -fresh).
// Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <array>
#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "interface/SlotClipboard.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/TopLayout.h"
#include "plugin/panel/UiMap.h"
#include "parameters/ParameterIDs.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"

namespace
{
namespace board40
{
    using coolsynth::panel::Board;
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;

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

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab, the Pinned bar as `pinned`. */
    std::unique_ptr<Opened> open(int look, bool pinned = true, const juce::String& sound = "Supersaw")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = pinned;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->board().pointAtForTesting(nullptr);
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

    bool near(float a, float b, float within = 1.0f) { return std::abs(a - b) <= within; }

    juce::String said(const juce::Rectangle<int>& r) { return r.toString(); }

    void savePicture(juce::UnitTest& t, PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-wp40-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }
} // namespace board40
} // namespace

// ---- The places, from the spec ------------------------------------------------------------------------------------------

class BoardPlacesTests final : public juce::UnitTest
{
public:
    BoardPlacesTests() : juce::UnitTest("WP40: the tab row, the Pinned bar, the lanes and the cards in the designer's sizes", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        heights();
        tabRow();
        lanes();
    }

private:
    void heights()
    {
        // 0.25.0 (D604): the four views stacked under the bar (ViewState::exactDesignHeight): Controls, Editor and Keys
        // 996 (the pinned row 76); Controls hidden 86 less; the Editor hidden too 388; the old closed lid's picture (Play
        // shown) 590
        // 0.25.1 (D619): the bar 47, the Editor 523, the hint line 12 under the last section, the keys 68
        // 0.32.0 (D647): Play and Editor are one pair, exactly one on; "the Editor hidden too" (385) is gone: Play in its
        // place, 599 with Controls hidden; a click on the lit Editor keeps it
        beginTest("Controls, Editor and Keys 994; Controls hidden 908; Play in the Editor's place 599 (0.32.0: the Editor alone hidden no more)");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        expectEquals(board.designHeight(), 994, "Controls, Editor, Keys");
        (void) o->panel->clickForMcp("view.controls");
        o->panel->frameNow();
        expectEquals(board.designHeight(), 908, "Controls hidden");
        (void) o->panel->clickForMcp("view.editor");
        o->panel->frameNow();
        expect(o->synth->getViewState().lidOpen && ! o->synth->getViewState().playOpen, "a click on the lit Editor keeps it");
        expectEquals(board.designHeight(), 908, "Controls hidden, the Editor kept");
        (void) o->panel->clickForMcp("view.play");
        o->panel->frameNow();
        expect(o->synth->getViewState().playOpen && ! o->synth->getViewState().lidOpen, "Play on turns the Editor off");
        expectEquals(board.designHeight(), 599, "Play shown, Controls hidden (0.29.0: the lanes two rows, 204)");
        (void) o->panel->clickForMcp("view.controls");
        o->panel->frameNow();
        expectEquals(board.designHeight(), 685, "Play shown with Controls and Keys");
    }

    void tabRow()
    {
        // 0.25.0 (D604, TopLayout.h): the bar's plates 10 under the strip (242), 38 high, their buttons 5 in (247), 28 high.
        // The left plate from 20 (his content, 20 to 1260): Layer A and B joined 1 apart, Matrix 8 after, Copy to B 8 after
        // that, 94 wide. The right plate ending on 1260: the eye, then Controls, Play, Editor, Keys joined, Keys 5 in from
        // its right. Balance is the top card's first slider now, 6 into the sliders' row
        // 0.32.0 (D647, Editor.cpp): the navigation row under the top bar, its plates 58 to 96, the buttons 5 in (63), 28
        // high, each plate 12 after the one before: Layer A and B joined 1 apart, the Matrix, Play and Editor joined 1
        // apart, Controls and Keys 8 apart. Each button as wide as its light and words (their sums, no literal widths
        // here); the sound's plate at the row's right end. Copy to B and the eye are gone
        beginTest("the navigation row's buttons at 63, 28 high; the plates 12 apart from 20; the sound's plate at the end; Balance in the sliders' row");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        namespace tl = coolsynth::panel::topLayout;
        const int buttonTop = static_cast<int>(tl::buttonTop), buttonHeight = static_cast<int>(tl::buttonHeight);
        const int plateStep = static_cast<int>(2.0f * tl::barPad + tl::navGroupGap); // 5 + 12 + 5 from a plate's last button to the next plate's first
        const auto a = board40::areaOf(board, "tab.layerA"), b = board40::areaOf(board, "tab.layerB"), m = board40::areaOf(board, "tab.matrix");
        // 0.33.0 (D651): the row in the title bar from 201, its buttons at 10
        expect(a.getX() == static_cast<int>(tl::navLeft) + 5 && a.getY() == buttonTop && a.getHeight() == buttonHeight, "Layer A at 206, 10: " + board40::said(a));
        expect(b.getX() == a.getRight() + 1 && b.getY() == buttonTop, "Layer B joined 1 after A: " + board40::said(b));
        expect(m.getX() == b.getRight() + plateStep && m.getY() == buttonTop, "Matrix on its own plate, 12 after: " + board40::said(m));
        const auto play = board40::areaOf(board, "view.play"), editor = board40::areaOf(board, "view.editor");
        const auto controls = board40::areaOf(board, "view.controls"), keys = board40::areaOf(board, "view.keys");
        const std::array<std::pair<const char*, juce::Rectangle<int>>, 4> views { { { "view.play", play }, { "view.editor", editor },
                                                                                    { "view.controls", controls }, { "view.keys", keys } } };
        for (const auto& [name, v] : views)
            expect(v.getY() == buttonTop && v.getHeight() == buttonHeight && v.getWidth() > buttonHeight, juce::String(name) + " at 63, 28 high: " + board40::said(v));
        expect(play.getX() == m.getRight() + plateStep, "Play on the pair's plate, 12 after the Matrix's: " + board40::said(play));
        expect(editor.getX() == play.getRight() + 1, "Editor joined 1 after Play: " + board40::said(editor));
        expect(controls.getX() == editor.getRight() + plateStep, "Controls on its plate, 12 after the pair's: " + board40::said(controls));
        expect(keys.getX() == controls.getRight() + 8, "Keys 8 after Controls: " + board40::said(keys));
        const auto plates = board.editor().plates();
        expect(! plates.empty() && board40::near(plates.back().getRight(), static_cast<float>(keys.getRight()) + 5.0f, 0.5f), "Keys 5 in from its plate's end");
        expect(board.map().find("tab.copy") == nullptr && board.map().find("bar.eye") == nullptr, "Copy to B and the eye gone (0.32.0)");
        const auto previous = board40::areaOf(board, "sound.previous");
        // 0.33.0 (D653): the sound's buttons in the strip's sound block, on its second line
        expect(tl::soundBlock().contains(previous.toFloat()) && previous.getY() == juce::roundToInt(tl::buttonsLine().getY()),
               "the sound's previous button in the sound block's second line: " + board40::said(previous));
        expect(board40::areaOf(board, "pinned") == board40::areaOf(board, "view.controls"), "\"pinned\" names Controls");
        expect(board40::areaOf(board, "lid") == board40::areaOf(board, "view.editor"), "\"lid\" names Editor");
        const auto balance = board40::areaOf(board, "tab.balance");
        const auto sliders = tl::slidersRow();
        expect(balance.getX() == juce::roundToInt(sliders.getX()) && sliders.contains(balance.toFloat().getCentre()), // 0.33.0: the wide sliders from the row's start
               "Balance the first slider, at the sliders' row's start " + sliders.toString() + ": " + board40::said(balance));
        expect(o->panel->clickForMcp("view.controls").isNotEmpty(), "Controls clicks");
    }

    void lanes()
    {
        // 0.25.0 (D604): the Editor's first lane 10 under the pinned row (its 10 and 76 under the bar), or 10 under the bar
        beginTest("the lanes from 376 (290 with Controls hidden), the cards 97 high from 48, Amp EG 316 wide at 930; the places 148 by 64");
        namespace tl = coolsynth::panel::topLayout;
        for (const bool pinnedShown : { true, false })
        {
            auto o = board40::open(1, pinnedShown);
            if (o->panel == nullptr)
                return;
            auto& board = o->panel->board();
            const int barFoot = tl::stripHeight + tl::barHeight; // 280
            const int lanesTop = barFoot + (pinnedShown ? tl::sectionGap + tl::pinnedLaneHeight : 0) + tl::sectionGap;
            const auto g1 = board40::areaOf(board, "card.A.G1");
            // 0.33.0: the lanes 4 taller, the cards centred: 8 in
            expect(g1.getX() == 48 && g1.getY() == lanesTop + 8 && g1.getHeight() == 97, "Src 1 at 48, 8 into its lane, 97 high: " + board40::said(g1));
            const auto amp = board40::areaOf(board, "card.A.AMPEG");
            expect(amp.getX() == 930 && amp.getWidth() == 316 && amp.getY() == lanesTop + 8, "Amp EG at 930, 316 wide: " + board40::said(amp));
            const auto p1 = board40::areaOf(board, "card.A.P1");
            expect(p1.getY() == lanesTop + 113 + 8 + 8, "Filters 8 under Sources: " + board40::said(p1));
            const auto eg = board40::areaOf(board, "card.A.EG");
            expect(eg.getX() == 930 && eg.getY() == p1.getY(), "EG under Amp EG: " + board40::said(eg));
            if (pinnedShown)
            {
                const auto one = board40::areaOf(board, "macro.1");
                // the knob's part runs from the section's top to the place's foot: 16 in (296 on the board), 64 high;
                // 0.25.0 (D604): the places 148 wide at 26 + 154.25 i in his card (20 to 1260, 6 of padding), the section
                // under the bar (280)
                expect(one.getX() == 26 && one.getY() == barFoot && one.getBottom() == barFoot + 16 + 64 && one.getWidth() == 148,
                       "place 1 at 26, 16 into the pinned row's section, 64 high, 148 wide: " + board40::said(one));
                const auto two = board40::areaOf(board, "macro.2");
                expect(two.getX() - one.getX() == 154, "the second place at round(26 + 154.25): " + board40::said(two));
                const auto eight = board40::areaOf(board, "macro.8");
                expectEquals(eight.getX(), 1106, "the eighth place, round(26 + 154.25 x 7), ending on 1254");
            }
            else
                expect(board40::areaOf(board, "macro.1").isEmpty(), "no place while the bar is hidden");
        }
    }
};

static BoardPlacesTests boardPlacesTests;

// ---- Fold ---------------------------------------------------------------------------------------------------------------

class BoardFoldTests final : public juce::UnitTest
{
public:
    BoardFoldTests() : juce::UnitTest("WP40: Fold under a card's picture folds it as the smaller arrow does", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        fold();
    }

private:
    void fold()
    {
        beginTest("Fold at 8, 74 of the card, 52 by 14; a click folds the card; none on Amp EG or EG; Open in its place on a folded card");
        auto o = board40::open(1, false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto card = board40::areaOf(board, "card.A.G1"), fold = board40::areaOf(board, "card.A.G1.fold");
        expect(fold.getX() == card.getX() + 8 && fold.getY() == card.getY() + 74 && fold.getWidth() == 52 && fold.getHeight() == 14,
               "Fold under the picture: " + board40::said(fold) + " on " + board40::said(card));
        auto* spot = board.map().find("card.A.G1.fold");
        expect(spot != nullptr && spot->getWantsKeyboardFocus(), "the keys reach Fold");
        expect(spot != nullptr && spot->getTitle() == "Fold", "a screen reader hears Fold");
        expect(spot != nullptr && spot->getHelpText().contains("Fold"), "its hint");
        expect(board.map().find("card.A.AMPEG.fold") == nullptr && board.map().find("card.A.EG.fold") == nullptr, "Amp EG and EG do not fold");
        const auto words = panel.clickForMcp("card.A.G1.fold");
        expect(words.isNotEmpty(), "Fold clicks: " + words);
        panel.frameNow();
        const auto folded = board40::areaOf(board, "card.A.G1");
        // 0.29.0 (D634): folded 68 wide (was 58); the same button, at the same place, reads "Open ›" and opens it again
        // (was none on a folded card, the bigger arrow unfolding it)
        expect(folded.getWidth() == 68, "folded, 68 wide: " + board40::said(folded));
        const auto open = board40::areaOf(board, "card.A.G1.fold");
        expect(open.getX() == folded.getX() + 8 && open.getY() == folded.getY() + 74 && open.getWidth() == 52 && open.getHeight() == 14,
               "Open on the folded card where Fold was: " + board40::said(open));
        expect(spot != nullptr && spot->getTitle() == "Open", "a screen reader hears Open");
        (void) panel.clickForMcp("card.A.G1.fold");
        panel.frameNow();
        expect(board40::areaOf(board, "card.A.G1").getWidth() > 68, "Open opens it again");
        expect(spot != nullptr && spot->getTitle() == "Fold", "Fold again on the normal card");
    }
};

static BoardFoldTests boardFoldTests;

// ---- Hide pinned and the empty places -----------------------------------------------------------------------------------

class BoardPinnedTests final : public juce::UnitTest
{
public:
    BoardPinnedTests() : juce::UnitTest("WP40: Hide pinned, kept per computer; an empty place stays empty, its ring starts pinning", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        hide();
        kept();
        empty();
        olderSounds();
    }

private:
    void hide()
    {
        // 0.25.0 (D604): the view switch's Controls (was Hide pinned and Pinned (N)): on while the pinned row shows
        beginTest("Controls hides the pinned row, the panel 86 shorter, the switch off; a second click shows it again");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        // 0.32.0 (D647): a button of the navigation row with its light (Editor.cpp), lit while the row shows; its hint
        // "Controls · click" either way (the light says the state)
        using Nav = coolsynth::panel::Editor;
        auto& nav = panel.board().editor();
        auto* button = panel.board().map().find("view.controls");
        expect(button != nullptr && nav.wordsOf(Nav::controls) == "Controls" && nav.lampOn(Nav::controls), "the row shown: Controls on");
        expect(button != nullptr && button->getHelpText().startsWith("Controls"), "its hint: " + (button != nullptr ? button->getHelpText() : juce::String()));
        const int before = panel.board().designHeight();
        (void) panel.clickForMcp("view.controls");
        panel.frameNow();
        expect(! o->synth->getViewState().macrosOpen, "hidden");
        expect(before - panel.board().designHeight() == 86, "86 shorter (its 10 and his 76): " + juce::String(before - panel.board().designHeight()));
        expect(! nav.lampOn(Nav::controls), "hidden: Controls off");
        expect(button != nullptr && button->getHelpText().startsWith("Controls"), "its hint: " + (button != nullptr ? button->getHelpText() : juce::String()));
        (void) panel.clickForMcp("view.controls");
        panel.frameNow();
        expect(o->synth->getViewState().macrosOpen && panel.board().designHeight() == before, "shown again");
    }

    void kept()
    {
        beginTest("its state kept per computer under view.controlsShown (0.25.0; view.pinnedOpen read once); a new install starts with the row shown");
        juce::PropertiesFile::Options options;
        options.applicationName = "CoolSynthWp40Test";
        options.filenameSuffix = "settings";
        options.folderName = juce::File::getSpecialLocation(juce::File::tempDirectory).getFullPathName();
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        const auto file = options.getDefaultFile();
        file.deleteFile();
        {
            juce::PropertiesFile fresh(options);
            coolsynth::ui::ViewState read;
            read.macrosOpen = false;
            coolsynth::ui::restoreViewState(read, fresh);
            expect(read.macrosOpen, "a new install: shown");
            fresh.setValue("view.macrosOpen", false); // what 0.13 wrote: not read any more
            coolsynth::ui::restoreViewState(read, fresh);
            expect(read.macrosOpen, "the old key left alone: shown");
            fresh.setValue("view.pinnedOpen", false); // what 0.14 to 0.24 wrote: read once, while no view.controlsShown
            coolsynth::ui::restoreViewState(read, fresh);
            expect(! read.macrosOpen, "the pinned bar hidden before 0.25.0: Controls off");
            coolsynth::ui::ViewState written;
            written.macrosOpen = true;
            coolsynth::ui::storeViewState(written, fresh);
            expect(! fresh.containsKey("view.pinnedOpen") && fresh.containsKey("view.controlsShown"), "stored under view.controlsShown, the old key gone");
            coolsynth::ui::restoreViewState(read, fresh);
            expect(read.macrosOpen, "shown kept");
            written.macrosOpen = false;
            coolsynth::ui::storeViewState(written, fresh);
            coolsynth::ui::restoreViewState(read, fresh);
            expect(! read.macrosOpen, "hidden kept");
        }
        file.deleteFile();
    }

    void empty()
    {
        beginTest("a fresh sound shows only what is pinned; knobs 5 to 8 free, no default; a ring's click starts pick mode");
        auto o = board40::open(1, true, "Supersaw");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& model = o->synth->getInterfaceModel();
        int free = 0;
        for (int n = 1; n <= 8; ++n)
        {
            const auto kind = model.knobKind(n);
            expect(kind != board40::Kind::defaultPin, "knob " + juce::String(n) + " no default");
            expect(o->synth->defaultPinOf(n - 1).isEmpty(), "knob " + juce::String(n) + " moves no default");
            if (kind == board40::Kind::free)
            {
                ++free;
                expect(model.knobTarget(n) == nullptr, "a free knob " + juce::String(n) + " moves nothing");
                expect(! board40::areaOf(panel.board(), "macro." + juce::String(n) + ".pick").isEmpty(), "its ring shows");
            }
        }
        expect(free > 0, "the sound leaves a place free");
        for (int n = 8; n >= 1; --n)
            if (model.knobKind(n) == board40::Kind::free)
            {
                const auto pick = board40::areaOf(panel.board(), "macro." + juce::String(n) + ".pick");
                expect(pick.getWidth() == 48 && pick.getHeight() == 48, "the dotted ring's 48: " + board40::said(pick));
                (void) panel.clickForMcp("macro." + juce::String(n) + ".pick");
                expect(panel.board().pickingKnob() == n, "pick mode for knob " + juce::String(n));
                (void) panel.clickForMcp("escape");
                break;
            }
    }

    void olderSounds()
    {
        beginTest("older sounds load: their pins as saved, their free knobs empty");
        for (const auto* name : { "Supersaw", "Basic Arp", "Quill Tines" })
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            const int index = board40::soundNamed(name);
            if (index < 0)
                continue;
            synth->setCurrentProgram(index);
            auto& model = synth->getInterfaceModel();
            for (int n = 1; n <= 8; ++n)
            {
                const auto kind = model.knobKind(n);
                expect(kind != board40::Kind::defaultPin, juce::String(name) + ": knob " + juce::String(n) + " no default");
                if (kind == board40::Kind::free)
                    expect(model.knobTarget(n) == nullptr, juce::String(name) + ": free knob " + juce::String(n) + " moves nothing");
                else
                    expect(model.knobTarget(n) != nullptr || kind == board40::Kind::macro, juce::String(name) + ": knob " + juce::String(n) + " as saved");
            }
            juce::MemoryBlock state;
            synth->getStateInformation(state);
            auto again = std::make_unique<SynthAudioProcessor>();
            again->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            for (int n = 1; n <= 8; ++n)
                expect(again->getInterfaceModel().knobKind(n) == model.knobKind(n), juce::String(name) + ": knob " + juce::String(n) + " the same after a save and load");
        }
    }
};

static BoardPinnedTests boardPinnedTests;

// ---- Pictures ---------------------------------------------------------------------------------------------------------

class BoardSnapshotTests final : public juce::UnitTest
{
public:
    BoardSnapshotTests() : juce::UnitTest("PanelSnapshot (0.14.0, WP40): the designer's layout", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    void pictures(int look)
    {
        beginTest("panel-wp40-open, -open-hidden and -closed");
        auto o = board40::open(look, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        board40::savePicture(*this, panel, "open", look);
        (void) panel.clickForMcp("pinned");
        board40::savePicture(*this, panel, "open-hidden", look);
        (void) panel.clickForMcp("pinned");
        (void) panel.clickForMcp("tab.matrix"); // 0.16.0: the Matrix tab under the same band and bar
        board40::savePicture(*this, panel, "matrix", look);
        (void) panel.clickForMcp("tab.layerA");
        // 0.25.0 (D604): the closed lid's picture is the Editor hidden with the Play view's lanes
        (void) panel.clickForMcp("view.editor");
        if (! o->synth->getViewState().playOpen)
            (void) panel.clickForMcp("view.play");
        board40::savePicture(*this, panel, "closed", look);
    }
};

static BoardSnapshotTests boardSnapshotTests;

// ---- 0.16.0: Copy to B and Copy to A --------------------------------------------------------------------------------

namespace
{
namespace board40
{
    juce::AudioParameterChoice* typeAt(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        return dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type"));
    }
    int typeIndex(SynthAudioProcessor& synth, const juce::String& prefix)
    {
        auto* t = typeAt(synth, prefix);
        return t != nullptr ? t->getIndex() : -1;
    }
    void setType(SynthAudioProcessor& synth, const juce::String& prefix, int index)
    {
        if (auto* t = typeAt(synth, prefix))
            t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(index)));
    }
    /** The open menu's row with these words, or none. */
    const coolsynth::panel::Menu::Shown* rowOf(const std::vector<coolsynth::panel::Menu::Shown>& rows, const juce::String& words)
    {
        for (const auto& r : rows)
            if (r.text == words)
                return &r;
        return nullptr;
    }
} // namespace board40
} // namespace

class BoardCopyTests final : public juce::UnitTest
{
public:
    BoardCopyTests() : juce::UnitTest("WP40: Copy to B and Copy to A, the layer or a card into the other layer, one undo step each", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        button();
        card();
        occupied();
        wholeLayer();
    }

private:
    void button()
    {
        // 0.25.0 (D604): the bar's left plate, Copy to B its last button. 0.32.0 (D647): the button is gone; its menu's
        // rows are in the layer button's right-click menu (tab.layerA.menu): "Copy to Layer B" first in its column (the
        // whole layer), and a second column "Copy one card to Layer B" with a row per card
        beginTest("Copy to the other layer in the layer button's menu: the whole layer first, a column of one card each; on Layer B, to A");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        expect(board.map().find("tab.copy") == nullptr, "no Copy to B button (0.32.0)");
        expect(panel.clickForMcp("tab.layerA.menu").startsWith("Clicked") && board.menu().showing(), "Layer A's menu by name");
        expect(board.menu().spec().head == "Layer A" && board.menu().spec().mapName == "tab.layerA.menu", "its head: " + board.menu().spec().head);
        {
            const auto rows = board.menu().rows();
            expect(! rows.empty() && rows.front().text == "Copy to Layer B", "the whole layer, the first row: " + (rows.empty() ? juce::String() : rows.front().text));
            const auto& columns = board.menu().spec().columns;
            expect(columns.size() == 2 && columns[1].head == "Copy one card to Layer B", "the cards' column: " + (columns.size() > 1 ? columns[1].head : juce::String()));
            const auto* first = board40::rowOf(rows, coolsynth::ui::names::nameOf(o->synth->getValueTreeState(), "pA.g1"));
            expect(first != nullptr && first->column == 1, "layer A's first source in the cards' column");
        }
        board.menu().close();
        (void) panel.clickForMcp("tab.layerB");
        panel.frameNow();
        expect(panel.clickForMcp("tab.layerB.menu").startsWith("Clicked") && board.menu().showing(), "Layer B's menu by name");
        {
            const auto rows = board.menu().rows();
            expect(! rows.empty() && rows.front().text == "Copy to Layer A", "on Layer B: Copy to Layer A");
            const auto& columns = board.menu().spec().columns;
            expect(columns.size() == 2 && columns[1].head == "Copy one card to Layer A", "into Layer A: " + (columns.size() > 1 ? columns[1].head : juce::String()));
        }
        board.menu().close();
    }

    void card()
    {
        beginTest("a card into the same place on the other layer: its type and settings; the notice; one undo step");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& state = synth.getValueTreeState();
        board40::setType(synth, "pB.g1", 0); // the other place empty
        panel.frameNow();
        const auto name = coolsynth::ui::names::nameOf(state, "pA.g1");
        (void) panel.clickForMcp("tab.layerA.menu"); // 0.32.0: the layer button's menu, its cards' column (Copy to B before)
        const auto rows = panel.board().menu().rows();
        const auto* row = board40::rowOf(rows, name);
        expect(row != nullptr && row->right == "as a new card", "into an empty place: as a new card");
        const auto answer = panel.clickForMcp("tab.layerA.menu." + name);
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(board40::typeIndex(synth, "pB.g1") == board40::typeIndex(synth, "pA.g1"), "B's place takes A's type");
        for (const auto* field : { "level", "pan", "fine" })
            if (auto* a = state.getParameter(juce::String("pA.g1.") + field); a != nullptr)
                expect(std::abs(a->getValue() - state.getParameter(juce::String("pB.g1.") + field)->getValue()) < 1.0e-6f, juce::String("and its ") + field);
        const auto said = panel.board().hintLine().says();
        expect(said.contains("Copied A") && said.contains("into B"), "the notice: " + said);
        expect(! panel.board().hintLine().noticeOffersUndo(), "nothing replaced: no Undo on the line");
        expect(synth.undo(), "one undo step");
        expect(board40::typeIndex(synth, "pB.g1") == 0, "undone: the place empty again");
    }

    void occupied()
    {
        beginTest("an occupied place: the row says over what; it is replaced as Paste replaces it; the notice offers Undo");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto* typeA = board40::typeAt(synth, "pA.g1");
        if (typeA == nullptr || typeA->getIndex() == 0)
            return;
        const int other = typeA->getIndex() == 1 ? 2 : 1;
        board40::setType(synth, "pB.g1", other);
        panel.frameNow();
        const auto name = coolsynth::ui::names::nameOf(synth.getValueTreeState(), "pA.g1");
        (void) panel.clickForMcp("tab.layerA.menu"); // 0.32.0: the layer button's menu (Copy to B before)
        const auto rows = panel.board().menu().rows();
        const auto* row = board40::rowOf(rows, name);
        const auto there = coolsynth::ui::names::nameOf(synth.getValueTreeState(), "pB.g1");
        expect(row != nullptr && row->right == "over " + there, "over what is there: " + (row != nullptr ? row->right : juce::String("no row")));
        (void) panel.clickForMcp("tab.layerA.menu." + name);
        panel.frameNow();
        expect(board40::typeIndex(synth, "pB.g1") == typeA->getIndex(), "replaced");
        expect(panel.board().hintLine().noticeOffersUndo(), "the notice offers Undo: " + panel.board().hintLine().says());
        expect(panel.clickForMcp("undo").startsWith("Clicked"), "the top bar's Undo");
        expect(board40::typeIndex(synth, "pB.g1") == other, "undone: what was there is back");
    }

    void wholeLayer()
    {
        beginTest("the whole layer, as the layer's menu copies it; one undo step");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        board40::setType(synth, "pB.p1", 0);
        panel.frameNow();
        const int before = board40::typeIndex(synth, "pB.g1");
        // 0.32.0: the layer button's menu's first row (Copy to B's "Whole layer" before)
        (void) panel.clickForMcp("tab.layerA.menu");
        (void) panel.clickForMcp("tab.layerA.menu.Copy to Layer B");
        panel.frameNow();
        for (const auto* slot : { "g1", "g2", "p1", "i1" })
            expect(board40::typeIndex(synth, juce::String("pB.") + slot) == board40::typeIndex(synth, juce::String("pA.") + slot), juce::String("B's ") + slot + " as A's");
        expect(panel.board().hintLine().says().contains("Copied layer A"), "the notice: " + panel.board().hintLine().says());
        expect(synth.undo(), "one undo step");
        expect(board40::typeIndex(synth, "pB.p1") == 0 && board40::typeIndex(synth, "pB.g1") == before, "undone");
    }
};

static BoardCopyTests boardCopyTests;

// ---- 0.16.0: Layer LFO 1 and the settings card's Matrix button --------------------------------------------------------

class BoardModulatorTests final : public juce::UnitTest
{
public:
    BoardModulatorTests() : juce::UnitTest("WP40: Layer LFO 1 by name; the settings card's Matrix button", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        names();
        matrixButton();
    }

private:
    void names()
    {
        beginTest("the engine's global LFOs are Layer LFO 1 and 2 on the tile, the card, the Matrix, the pins and the controllers; the DAW's names stay");
        namespace sv3 = coolsynth::synth::v3;
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        expect(rack.routings().sourceName(0, static_cast<int>(sv3::ModSource::glfo1)) == "Layer LFO 1", "the Matrix's source");
        expect(rack.routings().sourceName(0, static_cast<int>(sv3::ModSource::glfo2)) == "Layer LFO 2", "and the second");
        expect(rack.routings().sourceName(0, static_cast<int>(sv3::ModSource::lfo1)) == "Voice LFO 1", "each voice's LFO 1 is Voice LFO 1 (0.22.0)");
        const auto* source = coolsynth::panel::sources::find("glfo1");
        expect(source != nullptr && coolsynth::panel::sources::lettered(*source) == "Layer LFO 1", "the tile and the add menu");
        rack.strip().addSource("glfo1");
        panel.frameNow();
        expect(board40::areaOf(panel.board(), "source.glfo1").getWidth() > 0, "its tile");
        const auto card = rack.modulatorRow().says();
        expect(card.contains("Layer LFO 1") && ! card.contains("Global LFO"), "the settings card: " + card);
        auto& model = o->synth->getInterfaceModel();
        expect(model.pinTagOf("pA.glfo1.rate").words.endsWith("Layer LFO 1"), "a pin's tag: " + model.pinTagOf("pA.glfo1.rate").words);
        expect(model.settingWhere("pA.glfo1.rate").contains("Layer LFO 1"), "the controllers' place: " + model.settingWhere("pA.glfo1.rate"));
        const auto spot = coolsynth::ui::clip::Spot::ofSource("glfo1", 0);
        expect(spot.has_value() && spot->label() == "A" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "Layer LFO 1", "Copy's and Paste's notices");
        if (auto* p = o->synth->getValueTreeState().getParameter("pA.glfo1.rate"))
            expect(p->getName(100) == "A Layer LFO 1 Rate" && ! p->getName(100).contains("Global LFO"),
                   "the DAW's automation name in the panel's words (0.30.0): " + p->getName(100));
    }

    void matrixButton()
    {
        beginTest("the Matrix button 104 by 14 at 9, 74 of the card (the step sequencer's on its head line); it opens the Matrix at the source");
        auto o = board40::open(1, true, "Basic Arp"); // it routes Layer LFO 1 to the filter
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        for (const auto& s : coolsynth::panel::sources::all())
        {
            if (s.key == "env1" || s.key == "env2")
                continue; // the Amp EG and EG cards (WP34): no tile
            rack.strip().addSource(s.key);
            panel.frameNow();
            if (row.source() == nullptr || row.source()->key != s.key)
            {
                expect(false, "the card shows " + s.key);
                continue;
            }
            const auto plate = board.getLocalArea(&row, row.plateArea().toNearestInt());
            const auto button = board40::areaOf(board, "modrow.matrix");
            if (s.kind == coolsynth::panel::sources::Kind::step)
                expect(button.getY() == plate.getY() + 7 && button.getWidth() == 104 && button.getHeight() == 14, s.key + " on the head line: " + board40::said(button));
            else
                expect(button.getX() == plate.getX() + 9 && button.getY() == plate.getY() + 74 && button.getWidth() == 104 && button.getHeight() == 14,
                       s.key + ": " + board40::said(button) + " on " + board40::said(plate));
            expect(button.getRight() <= plate.getRight() && button.getBottom() <= plate.getBottom(), s.key + " inside its card");
        }
        auto* spot = board.map().find("modrow.matrix");
        expect(spot != nullptr && spot->getWantsKeyboardFocus() && spot->getTitle() == "Matrix", "the keys and a screen reader reach it");
        // a source the layer routes: the Matrix tab with its first routing selected
        const coolsynth::panel::sources::Source* routed = nullptr;
        for (const auto& r : rack.routings().rows())
            for (const auto& s : coolsynth::panel::sources::all())
                if (routed == nullptr && r.layer == 0 && ! r.stale && r.kind != coolsynth::ui::RoutingRow::Kind::builtIn && r.source == s.id
                    && s.key != "env1" && s.key != "env2")
                    routed = &s;
        expect(routed != nullptr, "Basic Arp routes a source of the strip");
        if (routed != nullptr)
            {
                const auto& s = *routed;
                rack.strip().addSource(s.key);
                panel.frameNow();
                expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "it clicks");
                panel.frameNow();
                expect(o->synth->getViewState().tab == 2, "the Matrix tab");
                const int at = board.matrix().selection();
                expect(at >= 0 && board.matrix().lines()[static_cast<std::size_t>(at)].row.source == s.id, "its routing selected: " + s.key);
            }
    }
};

static BoardModulatorTests boardModulatorTests;

// ---- 0.16.1: the finishing pass (D571) ------------------------------------------------------------------------------------
// The pinned place's x, Loop and Trigger as switches, a card's own Copy to layer B, the faders' handles whole at both
// ends of their travel, a card folded and unfolded again moving nothing else, and the pictures of the open lid on a
// small screen and of Volume at its top.

namespace
{
namespace board40
{
    /** A pinned place's x drawn: its spot shown and its x painted. */
    bool crossDrawn(PanelEditor& panel, int knob)
    {
        panel.frameNow();
        return panel.board().playStrip().unpinCrossDrawn(knob);
    }

    juce::String readOf(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(not in the map)";
    }
} // namespace board40
} // namespace

class FinishingPassTests final : public juce::UnitTest
{
public:
    FinishingPassTests() : juce::UnitTest("WP40 (0.16.1): the pinned place's x, Loop and Trigger, a card's Copy to layer B, the faders' handles, a fold's round trip", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        unpinCross();
        envelopeSwitches();
        cardCopy();
        faderHandles();
        for (const int room : { 0, 785 })
            foldRoundTrip(room);
        names();
    }

private:
    void unpinCross()
    {
        // 0.25.0 (D604): the designer's page draws the x on every pinned place, 16 square (0.29.0: 3 from its right and top)
        beginTest("A pinned place's x: always drawn on a pinned place; a click unpins, one undo step, the knob menu's notice");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        synth.pinToKnob("pA.p1.p1", 3); // knob 4
        panel.frameNow();
        expect(model.knobKind(4) == board40::Kind::pin, "knob 4 pinned");
        auto* x = board.map().find("macro.4.unpin");
        expect(x != nullptr && board40::shownOn(x, &board), "its x's spot on the place");
        const auto place = board40::areaOf(board, "macro.4");
        const auto at = board40::areaOf(board, "macro.4.unpin");
        logMessage("place " + board40::said(place) + ", its x " + board40::said(at));
        expect(at.getWidth() == 16 && at.getHeight() == 16, "16 square: " + board40::said(at));
        expect(place.contains(at), "inside the place");
        // 0.29.0 (the designer's note of 20 December, item 5): at the top right, 3 from the drawn place's right and top
        // (the place 148 by 64 in macro.4's column, placeArea in the place knobs' parent's frame)
        const auto* knob4 = board.map().find("macro.4");
        const auto drawnPlace = knob4 == nullptr ? juce::Rectangle<int>() : board.getLocalArea(knob4->getParentComponent(), board.playStrip().placeArea(4).toNearestInt());
        expect(at.getRight() == drawnPlace.getRight() - 3 && at.getY() == drawnPlace.getY() + 3,
               "3 from the place's right and top: " + board40::said(at) + " in " + board40::said(drawnPlace));
        expect(board40::crossDrawn(panel, 4), "at rest: its x drawn");
        board.pointAtForTesting(board.map().find("macro.4"));
        expect(board40::crossDrawn(panel, 4), "the pointer on the place: its x still");
        expect(! board40::crossDrawn(panel, 1) || model.knobKind(1) == board40::Kind::pin || model.knobKind(1) == board40::Kind::macro,
               "on a pinned or a macro's place only");
        expect(board40::readOf(panel, "macro.4.unpin").startsWith("button, x at the place's top right: Unpin "), board40::readOf(panel, "macro.4.unpin"));
        board.pointAtForTesting(nullptr);
        expect(board40::crossDrawn(panel, 4), "the pointer gone: still drawn");
        if (x != nullptr)
        {
            coolsynth::panel::focus::moveTo(*x, coolsynth::panel::focus::How::keys);
            expect(board40::crossDrawn(panel, 4), "the keys on it: its x");
            expect(x->getWantsKeyboardFocus(), "the keys reach it");
            expect(x->getTitle().startsWith("Unpin "), "a screen reader hears " + x->getTitle());
            expect(x->getHelpText().startsWith("Unpin ") && x->getHelpText().contains("knob 4"), "its hint: " + x->getHelpText());
            coolsynth::panel::focus::forgetForTesting();
        }
        for (int n = 1; n <= 8; ++n)
            if (model.knobKind(n) == board40::Kind::free)
                expect(board40::areaOf(board, "macro." + juce::String(n) + ".unpin").isEmpty(), "no x on free place " + juce::String(n));
        const auto name = model.knobName(4);
        const auto answer = panel.clickForMcp("macro.4.unpin");
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(model.knobKind(4) == board40::Kind::free, "unpinned: knob 4 free");
        const auto said = board.hintLine().says();
        expect(said.contains(name + " unpinned from knob 4"), "the knob menu's notice: " + said);
        expect(board.hintLine().noticeOffersUndo(), "with Undo");
        expect(board40::areaOf(board, "macro.4.unpin").isEmpty(), "no x on the free place");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expect(model.knobKind(4) == board40::Kind::pin, "undone: pinned again");
        if (x != nullptr)
            expect(x->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)), "Return on it");
        panel.frameNow();
        expect(model.knobKind(4) == board40::Kind::free, "Return unpins too");
        (void) synth.undo();
        panel.frameNow();
        (void) panel.clickForMcp("lid");
        panel.frameNow();
        expect(! board40::areaOf(board, "macro.4.unpin").isEmpty(), "the lid closed: the open bar's x on the strip too (0.18.0, WP42: the closed lid shows the open lid's bar)");
    }

    void envelopeSwitches()
    {
        beginTest("Loop and Trigger on the envelope cards: upright switches as Sync, a click and Space flip them, one undo step each");
        auto o = board40::open(1, false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        synth.getViewState().modulatorRowFolded = false;
        board.viewChanged();
        const auto chosen = panel.clickForMcp("source.add", std::nullopt, "Layer env");
        expect(chosen.startsWith("Clicked"), "Layer env chosen: " + chosen);
        panel.frameNow();
        for (const char* field : { "loop", "trigger" })
        {
            auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(juce::String("modrow.") + field));
            expect(k != nullptr && board40::shownOn(k, &board), juce::String("modrow.") + field + " in view");
            if (k == nullptr || k->parameter() == nullptr)
                continue;
            expect(k->pill, juce::String(field) + " drawn as a switch");
            expect(k->placement.has_value() && k->placement->track.getWidth() == 14.0f && k->placement->track.getHeight() == 38.0f, "the pill 14 by 38");
            auto& p = *k->parameter();
            const float before = p.getValue();
            const auto answer = panel.clickForMcp(juce::String("modrow.") + field);
            expect(answer.startsWith("Clicked") && answer.contains("flipped"), answer);
            expect((p.getValue() >= 0.5f) != (before >= 0.5f), "flipped");
            expect(synth.undo(), "one undo step");
            expectWithinAbsoluteError(p.getValue(), before, 1.0e-4f, "undone");
            expect(k->keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)), "Space takes it");
            expect((p.getValue() >= 0.5f) != (before >= 0.5f), "Space flipped it");
            expect(synth.undo(), "one undo step");
            panel.frameNow();
        }
        if (auto* a = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("modrow.attack")))
            expect(! a->pill, "Attack stays a knob");
    }

    void cardCopy()
    {
        beginTest("A card's own menu: Copy to layer B, the Copy menu's step for that card; Copy to layer A on Layer B; none on a master effect");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto* typeA = board40::typeAt(synth, "pA.g1");
        if (typeA == nullptr || typeA->getIndex() == 0)
            return;
        board40::setType(synth, "pB.g1", 0);
        panel.frameNow();
        expect(panel.clickForMcp("card.A.G1.menu").startsWith("Clicked") && board.menu().showing(), "the card's menu");
        const auto rows = board.menu().rows();
        const auto* row = board40::rowOf(rows, "Copy to layer B");
        expect(row != nullptr, "Copy to layer B in it");
        const auto answer = panel.clickForMcp("card.A.G1.menu.Copy to layer B");
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(board40::typeIndex(synth, "pB.g1") == typeA->getIndex(), "B's place takes A's type");
        const auto said = board.hintLine().says();
        expect(said.contains("Copied A") && said.contains("into B"), "the Copy menu's notice: " + said);
        expect(! board.hintLine().noticeOffersUndo(), "nothing replaced: no Undo");
        expect(synth.undo(), "one undo step");
        expect(board40::typeIndex(synth, "pB.g1") == 0, "undone");
        // an occupied place: replaced, the notice offers Undo
        const int other = typeA->getIndex() == 1 ? 2 : 1;
        board40::setType(synth, "pB.g1", other);
        panel.frameNow();
        (void) panel.clickForMcp("card.A.G1.menu");
        (void) panel.clickForMcp("card.A.G1.menu.Copy to layer B");
        panel.frameNow();
        expect(board40::typeIndex(synth, "pB.g1") == typeA->getIndex(), "replaced");
        expect(board.hintLine().noticeOffersUndo(), "replaced: the notice offers Undo, " + board.hintLine().says());
        (void) synth.undo();
        (void) panel.clickForMcp("tab.layerB");
        panel.frameNow();
        if (panel.clickForMcp("card.B.G1.menu").startsWith("Clicked"))
        {
            const auto bRows = board.menu().rows();
            expect(board40::rowOf(bRows, "Copy to layer A") != nullptr, "on Layer B: Copy to layer A");
            board.menu().close();
        }
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        if (board.map().find("card.M.F1") != nullptr && panel.clickForMcp("card.M.F1.menu").startsWith("Clicked"))
        {
            const auto mRows = board.menu().rows();
            expect(board40::rowOf(mRows, "Copy to layer B") == nullptr, "a master effect: none");
            board.menu().close();
        }
    }

    void faderHandles()
    {
        beginTest("The faders' handles whole inside what is painted at the top and the foot of their travel (the owner's finding)");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        for (const auto* name : { "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" })
        {
            auto* k = dynamic_cast<coolsynth::controls::Knob*>(board.map().find(name));
            expect(k != nullptr && k->placement.has_value(), juce::String(name) + " a fader");
            if (k == nullptr || ! k->placement.has_value())
                continue;
            const auto painted = k->getLocalBounds().toFloat();
            for (const float v : { 0.0f, 1.0f })
            {
                const auto thumb = coolsynth::kit::faderThumb(k->placement->track, v);
                expect(painted.contains(thumb), juce::String(name) + " at " + juce::String(v, 0) + ": the handle " + thumb.toString() + " inside " + painted.toString());
            }
            // its place on the strip (0.25.0, D604): the fader's box 91 high centred with its value line in the faders
            // plate (64 to 191: from 74), the travel 6 into the box and 12 shorter: from 80, 79 long; no name drawn (the
            // designer's lettered caps). 0.32.0 (D647): the top card 48 lower (the plate from 112), the travel from 128
            const auto trackOnStrip = k->placement->track.translated(static_cast<float>(k->getX()), static_cast<float>(k->getY()));
            const float travelTop = coolsynth::panel::topLayout::fadersPlate().getY() + 16.0f;
            expect(trackOnStrip.getY() == travelTop && trackOnStrip.getHeight() == 79.0f, juce::String(name) + ": the travel " + trackOnStrip.toString());
            expect(k->placement->name.isEmpty(), juce::String(name) + ": no name drawn");
        }
        // Volume at its very top (the boost at +12 dB) and at 0 dB
        auto& state = o->synth->getValueTreeState();
        auto* volume = dynamic_cast<coolsynth::controls::Knob*>(board.map().find("fader.volume"));
        if (auto* master = state.getParameter(coolsynth::parameters::ids::volumeMaster); master != nullptr && volume != nullptr)
            if (auto* boost = state.getParameter(coolsynth::parameters::ids::masterBoost))
            {
                master->setValueNotifyingHost(1.0f);
                boost->setValueNotifyingHost(1.0f);
                panel.frameNow();
                const auto thumb = coolsynth::kit::faderThumb(volume->placement->track, volume->value());
                expect(volume->getLocalBounds().toFloat().contains(thumb), "Volume at +12 dB: " + thumb.toString());
                boost->setValueNotifyingHost(0.0f);
                panel.frameNow();
                const auto at0 = coolsynth::kit::faderThumb(volume->placement->track, volume->value());
                expect(volume->getLocalBounds().toFloat().contains(at0), "Volume at 0 dB: " + at0.toString());
            }
    }

    /** The owner's finding: a card folded, unfolded and folded again moved the whole window a little. Nothing but the
        card and those after it in its lane may move, and the window is not placed again, at 100 % and fitted. */
    void foldRoundTrip(int room)
    {
        beginTest(juce::String("A card unfolded and folded again: the window and every other part where they were (") + (room > 0 ? "fitted to 785" : "100 %") + ")");
        const auto screenWas = PanelEditor::screenForEveryEditorForTesting;
        if (room > 0)
            PanelEditor::screenForEveryEditorForTesting = room;
        auto o = board40::open(1, true);
        PanelEditor::screenForEveryEditorForTesting = screenWas;
        if (o->panel == nullptr)
            return;
        if (room > 0)
            o->panel->screenForTesting = room; // every later fit on the same screen
        logMessage("the editor " + o->panel->getBounds().toString() + ", design height " + juce::String(o->panel->board().designHeight()));
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto fixed = juce::StringArray { "tab.layerA", "pinned", "fader.volume", "macro.1", "card.A.AMPEG", "card.A.EG" };
        // an effect in A's first insert and the master's first place, so all four kinds of card are folded
        for (const auto* slot : { "pA.i1.type", "f1.type" })
            if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(o->synth->getValueTreeState().getParameter(slot)); t != nullptr && t->getIndex() == 0)
                t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(juce::jmax(1, t->choices.indexOf("Chorus")))));
        panel.frameNow();
        for (const auto* card : { "card.A.G1", "card.A.P1", "card.A.I1", "card.M.F1" })
        {
            if (board.map().find(card) == nullptr || board40::areaOf(board, card).isEmpty())
            {
                logMessage(juce::String(card) + ": not in this sound, left out");
                continue;
            }
            // a narrow card first. 0.32.0 (D647): ".shrink" is Fold, which opens a card folded already (a master effect
            // the load laid out folded), so it is clicked only on a card not folded (68 wide)
            if (board40::areaOf(board, card).getWidth() != 68)
                (void) panel.clickForMcp(juce::String(card) + ".shrink");
            panel.frameNow();
            const auto editorBefore = panel.getBounds();
            const auto transformBefore = board.getTransform();
            const int asksBefore = panel.placeAsksForTesting;
            juce::Array<juce::Rectangle<int>> before;
            for (const auto& f : fixed)
                before.add(board40::areaOf(board, f));
            const auto shrunk = board40::areaOf(board, card);
            (void) panel.clickForMcp(juce::String(card) + ".grow");
            panel.frameNow();
            expect(board40::areaOf(board, card).getWidth() > shrunk.getWidth(), juce::String(card) + " unfolded");
            for (int i = 0; i < fixed.size(); ++i)
                expect(board40::areaOf(board, fixed[i]) == before[i], juce::String(card) + " unfolded: " + fixed[i] + " where it was, " + board40::said(board40::areaOf(board, fixed[i])));
            expect(board40::areaOf(board, card).getPosition() == shrunk.getPosition(), juce::String(card) + " keeps its left and top");
            (void) panel.clickForMcp(juce::String(card) + ".shrink");
            panel.frameNow();
            expect(panel.getBounds() == editorBefore, juce::String(card) + ": the editor's bounds the same, " + panel.getBounds().toString());
            expect(board.getTransform().mat00 == transformBefore.mat00 && board.getTransform().mat02 == transformBefore.mat02
                       && board.getTransform().mat12 == transformBefore.mat12, juce::String(card) + ": the board's scale and place the same");
            expect(panel.placeAsksForTesting == asksBefore, juce::String(card) + ": the window not placed again (" + juce::String(panel.placeAsksForTesting - asksBefore) + " asks)");
            expect(board40::areaOf(board, card) == shrunk, juce::String(card) + " back as it was");
            for (int i = 0; i < fixed.size(); ++i)
                expect(board40::areaOf(board, fixed[i]) == before[i], juce::String(card) + " folded again: " + fixed[i] + " where it was");
            (void) panel.clickForMcp(juce::String(card) + ".grow");
            panel.frameNow();
        }
    }

    void names()
    {
        beginTest("The names: the right lane Envelope, the global envelope Layer env in the panel and, since 0.30.0, in the DAW");
        auto o = board40::open(1, false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        const auto screen = panel.describeForMcp(true);
        expect(screen.contains("  Envelope: EG") && ! screen.contains("Filter env:"), "read_screen's lane line");
        const auto* genv = coolsynth::panel::sources::find("genv");
        expect(genv != nullptr && genv->name == "Layer env" && coolsynth::panel::sources::lettered(*genv) == "Layer env", "the tile's and the menu's name");
        expect(synth.getModRoutings().sourceName(0, static_cast<int>(coolsynth::synth::v3::ModSource::genv)) == "Layer env", "the Matrix's source");
        if (auto* p = synth.getValueTreeState().getParameter("pA.genv.attack"))
            expect(p->getName(100) == "A Layer env Attack" && ! p->getName(100).contains("GEnv"), "the DAW's lane in the panel's words: " + p->getName(100));
        // the voices and the CPU reading on one line: the voices' room ends at the reading's first letter
        auto& board = panel.board();
        const auto voices = board40::areaOf(board, "voices"), load = board40::areaOf(board, "load");
        expect(! voices.isEmpty() && ! load.isEmpty() && voices.getRight() <= load.getRight() && voices.getY() == load.getY(), "one line: " + board40::said(voices) + ", " + board40::said(load));
        bool dot = false;
        for (const auto& line : juce::StringArray::fromLines(screen))
            dot = dot || line.contains("voices");
        expect(dot, "read_screen still names the voices");
    }
};

static FinishingPassTests finishingPassTests;

class FinishingPassSnapshotTests final : public juce::UnitTest
{
public:
    FinishingPassSnapshotTests() : juce::UnitTest("PanelSnapshot (0.16.1): the open lid on a 1080 screen at 125 and 150 %, Volume at its top", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            smallScreen(look);
            volumeTop(look);
        }
    }

private:
    /** A 1920 by 1080 screen leaves the app's window 785 at 125 % and 641 at 150 % (a 48 taskbar and a 31 title bar,
        WindowSizeRowTests); the window fitted to it as PanelEditor::fitToDesign fits it, the picture in device pixels. */
    void smallScreen(int look)
    {
        for (const auto& [percent, room] : { std::pair<int, int> { 125, 785 }, std::pair<int, int> { 150, 641 } })
        {
            beginTest("panel-wp40-open-" + juce::String(percent) + ": the open lid with the Pinned bar, fitted to " + juce::String(room));
            const auto screenWas = PanelEditor::screenForEveryEditorForTesting;
            PanelEditor::screenForEveryEditorForTesting = room;
            auto o = std::make_unique<board40::Opened>();
            o->synth = std::make_unique<SynthAudioProcessor>();
            o->synth->setCurrentProgram(juce::jmax(0, board40::soundNamed("Supersaw")));
            o->synth->getViewState().macrosOpen = true;
            o->synth->getViewState().lidOpen = true;
            o->synth->getViewState().tab = 0;
            o->synth->pinToKnob("pA.p1.p1", 0);
            o->editor.reset(o->synth->createEditorAndMakeActive());
            o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
            PanelEditor::screenForEveryEditorForTesting = screenWas;
            if (o->panel == nullptr)
                continue;
            o->panel->board().setSkin(look, true);
            const int design = o->panel->board().designHeight();
            expect(o->editor->getHeight() == juce::jmin(room, design), "fitted: " + juce::String(o->editor->getHeight()) + " of " + juce::String(design));
            const float scale = static_cast<float>(o->editor->getHeight()) / static_cast<float>(design) * static_cast<float>(percent) / 100.0f;
            logMessage(juce::String(percent) + " %: the board at " + juce::String(static_cast<float>(o->editor->getHeight()) / static_cast<float>(design), 4)
                       + ", " + juce::String(scale, 4) + " device pixels a design pixel");
            auto& board = o->panel->board();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, scale);
            const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
            const auto file = folder.getChildFile("panel-wp40-open-" + juce::String(percent) + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid());
        }
    }

    void volumeTop(int look)
    {
        beginTest("panel-wp40-volume-top: Volume at +12 dB, its handle whole");
        auto o = board40::open(look, true);
        if (o->panel == nullptr)
            return;
        auto& state = o->synth->getValueTreeState();
        if (auto* master = state.getParameter(coolsynth::parameters::ids::volumeMaster))
            master->setValueNotifyingHost(1.0f);
        if (auto* boost = state.getParameter(coolsynth::parameters::ids::masterBoost))
            boost->setValueNotifyingHost(1.0f);
        if (auto* a = state.getParameter(coolsynth::parameters::ids::volumeA))
            a->setValueNotifyingHost(1.0f);
        board40::savePicture(*this, *o->panel, "volume-top", look);
    }
};

static FinishingPassSnapshotTests finishingPassSnapshotTests;
