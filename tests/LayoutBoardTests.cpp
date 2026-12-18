// 0.14.0 (WP40, D566): the outside designer's layout in the open lid. The rows and cards in his sizes with Fold under
// each card's picture, the tab row with Hide pinned, the Pinned bar's eight places (a free place empty, drawn with the
// designer's dotted ring; the four defaults no longer fill knobs 5 to 8), the panel's heights. The numbers are the
// spec's (docs/design/interface-packages/WP40-simplified-layout.md), on the board's 1280. Groups "WP40: ..." and the
// pictures "PanelSnapshot (0.14.0, WP40)" (panel-wp40-*.png beside the test program, Ice first, then -fresh).
// Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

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
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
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
        beginTest("the open lid 950 with the Pinned bar, 852 without; the closed lid 559 (0.15.0)");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        expect(board.designHeight() == 950, "open, Pinned shown: " + juce::String(board.designHeight()));
        (void) o->panel->clickForMcp("pinned");
        o->panel->frameNow();
        expect(board.designHeight() == 852, "open, Pinned hidden: " + juce::String(board.designHeight()));
        (void) o->panel->clickForMcp("lid");
        o->panel->frameNow();
        expect(board.designHeight() == 559, "closed: " + juce::String(board.designHeight()));
    }

    void tabRow()
    {
        beginTest("the tab row at 194, 28 high (0.15.0); Close the lid to 1264, Hide pinned 8 before it; Balance after Copy to B's room");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& board = o->panel->board();
        const auto lid = board40::areaOf(board, "lid"), pinned = board40::areaOf(board, "pinned");
        expect(lid.getY() == 194 && lid.getHeight() == 28 && lid.getRight() == 1264, "Close the lid: " + board40::said(lid));
        expect(lid.getWidth() >= 88 && lid.getWidth() <= 92, "Close the lid about the designer's 89.5 wide: " + board40::said(lid));
        expect(pinned.getY() == 194 && pinned.getHeight() == 28 && pinned.getRight() == lid.getX() - 8, "Hide pinned 8 before it: " + board40::said(pinned));
        expect(pinned.getWidth() >= 86 && pinned.getWidth() <= 92, "Hide pinned about the designer's 88 wide: " + board40::said(pinned));
        const auto a = board40::areaOf(board, "tab.layerA"), b = board40::areaOf(board, "tab.layerB"), m = board40::areaOf(board, "tab.matrix");
        expect(a.getX() == 16 && a.getY() == 194 && a.getHeight() == 28, "Layer A at 16, 194: " + board40::said(a));
        expect(b.getX() == a.getRight() + 8 && m.getX() == b.getRight() + 8, "the tabs 8 apart");
        expect(std::abs(a.getWidth() - 64) <= 1 && std::abs(m.getWidth() - 58) <= 1, "Layer A 64 and Matrix 57.5 wide as the designer's: " + board40::said(a) + ", " + board40::said(m));
        const auto balance = board40::areaOf(board, "tab.balance");
        expect(balance.getX() >= m.getRight() + 8 + 92 + 16, "Balance after Copy to B's room (8, 92.5 and 18): " + board40::said(balance));
        expect(o->panel->clickForMcp("pinned").isNotEmpty(), "Hide pinned clicks");
    }

    void lanes()
    {
        beginTest("the bar at 232, the lanes from 330 (232 hidden, 0.15.0), the cards 97 high from 44, Amp EG 316 wide at 934");
        for (const bool pinnedShown : { true, false })
        {
            auto o = board40::open(1, pinnedShown);
            if (o->panel == nullptr)
                return;
            auto& board = o->panel->board();
            const int lanesTop = pinnedShown ? 330 : 232;
            const auto g1 = board40::areaOf(board, "card.A.G1");
            expect(g1.getX() == 44 && g1.getY() == lanesTop + 6 && g1.getHeight() == 97, "Src 1 at 44, 6 into its lane, 97 high: " + board40::said(g1));
            const auto amp = board40::areaOf(board, "card.A.AMPEG");
            expect(amp.getX() == 934 && amp.getWidth() == 316 && amp.getY() == lanesTop + 6, "Amp EG at 934, 316 wide: " + board40::said(amp));
            const auto p1 = board40::areaOf(board, "card.A.P1");
            expect(p1.getY() == lanesTop + 109 + 8 + 6, "Filters 8 under Sources: " + board40::said(p1));
            const auto eg = board40::areaOf(board, "card.A.EG");
            expect(eg.getX() == 934 && eg.getY() == p1.getY(), "EG under Amp EG: " + board40::said(eg));
            if (pinnedShown)
            {
                const auto one = board40::areaOf(board, "macro.1");
                // the knob's part runs from the section's top (its tag's room) to the place's foot: 22 in, 64 high
                expect(one.getX() == 50 && one.getY() == 222 && one.getBottom() == 222 + 22 + 64, "place 1 at 50, 22 into the bar's section, 64 high: " + board40::said(one));
                const auto two = board40::areaOf(board, "macro.2");
                expect(two.getX() - one.getX() == 151, "the places 151 apart: " + board40::said(two));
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
        beginTest("Fold at 8, 74 of the card, 52 by 14; a click folds the card; none on Amp EG, EG or a folded card");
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
        expect(folded.getWidth() == 58, "folded, 58 wide: " + board40::said(folded));
        expect(board40::areaOf(board, "card.A.G1.fold").isEmpty(), "no Fold on the folded card");
        (void) panel.clickForMcp("card.A.G1.grow");
        panel.frameNow();
        expect(board40::areaOf(board, "card.A.G1").getWidth() > 58, "the bigger arrow unfolds it again");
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
        beginTest("Hide pinned hides the bar, the panel 98 shorter; Pinned (N) shows it again");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto* button = dynamic_cast<coolsynth::panel::CapButton*>(panel.board().map().find("pinned"));
        expect(button != nullptr && button->text() == "Hide pinned", "the bar shown: Hide pinned");
        const int before = panel.board().designHeight();
        (void) panel.clickForMcp("pinned");
        panel.frameNow();
        expect(! o->synth->getViewState().macrosOpen, "hidden");
        expect(before - panel.board().designHeight() == 98, "98 shorter: " + juce::String(before - panel.board().designHeight()));
        expect(button != nullptr && button->text().startsWith("Pinned ("), "hidden: Pinned (N)");
        (void) panel.clickForMcp("pinned");
        panel.frameNow();
        expect(o->synth->getViewState().macrosOpen && panel.board().designHeight() == before, "shown again");
    }

    void kept()
    {
        beginTest("its state kept per computer under view.pinnedOpen; a new install starts with the bar shown");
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
            coolsynth::ui::ViewState written;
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
        (void) panel.clickForMcp("lid");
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
        beginTest("the button 8 after the Matrix tab, 93 by 28, Balance 18 after it; its words follow the layer in view");
        auto o = board40::open(1, true);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto m = board40::areaOf(board, "tab.matrix"), copy = board40::areaOf(board, "tab.copy"), balance = board40::areaOf(board, "tab.balance");
        expect(copy.getX() == m.getRight() + 8 && copy.getY() == 194 && copy.getWidth() == 93 && copy.getHeight() == 28, "Copy to B: " + board40::said(copy));
        expect(balance.getX() == copy.getRight() + 18, "Balance 18 after it: " + board40::said(balance));
        auto* spot = board.map().find("tab.copy");
        expect(spot != nullptr && spot->getWantsKeyboardFocus(), "the keys reach it");
        expect(spot != nullptr && spot->getTitle() == "Copy to B", "a screen reader hears Copy to B");
        expect(spot != nullptr && spot->getHelpText().startsWith("Copy to B"), "its hint");
        expect(panel.clickForMcp("tab.copy").startsWith("Clicked") && board.menu().showing(), "a click opens its menu");
        expect(board.menu().spec().head == "Copy into Layer B" && board.menu().spec().mapName == "tab.copy.menu", "its head: " + board.menu().spec().head);
        const auto rows = board.menu().rows();
        expect(board40::rowOf(rows, "Whole layer") != nullptr, "the whole layer");
        expect(board40::rowOf(rows, coolsynth::ui::names::nameOf(o->synth->getValueTreeState(), "pA.g1")) != nullptr, "layer A's first source");
        board.menu().close();
        (void) panel.clickForMcp("tab.layerB");
        panel.frameNow();
        expect(spot != nullptr && spot->getTitle() == "Copy to A", "on Layer B: Copy to A");
        (void) panel.clickForMcp("tab.copy");
        expect(board.menu().spec().head == "Copy into Layer A", "into Layer A: " + board.menu().spec().head);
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
        (void) panel.clickForMcp("tab.copy");
        const auto rows = panel.board().menu().rows();
        const auto* row = board40::rowOf(rows, name);
        expect(row != nullptr && row->right == "as a new card", "into an empty place: as a new card");
        const auto answer = panel.clickForMcp("tab.copy.menu." + name);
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
        (void) panel.clickForMcp("tab.copy");
        const auto rows = panel.board().menu().rows();
        const auto* row = board40::rowOf(rows, name);
        const auto there = coolsynth::ui::names::nameOf(synth.getValueTreeState(), "pB.g1");
        expect(row != nullptr && row->right == "over " + there, "over what is there: " + (row != nullptr ? row->right : juce::String("no row")));
        (void) panel.clickForMcp("tab.copy.menu." + name);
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
        (void) panel.clickForMcp("tab.copy");
        (void) panel.clickForMcp("tab.copy.menu.Whole layer");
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
        expect(rack.routings().sourceName(0, static_cast<int>(sv3::ModSource::lfo1)) == "LFO 1", "each voice's LFO 1 keeps its name");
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
            expect(p->getName(100).contains("Global LFO 1"), "the DAW's automation name unchanged: " + p->getName(100));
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
