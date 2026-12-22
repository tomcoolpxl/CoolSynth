// 0.14.0 (WP40, D566): the outside designer's layout in the open lid. What stays of it here: the pinned row's state kept
// per computer, older sounds' pins as saved with their free knobs empty, and 0.16.0's Copy to B and Copy to A. The spec:
// docs/design/interface-packages/WP40-simplified-layout.md. Groups "WP40: ...".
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
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"

namespace
{
namespace board40
{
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

// ---- Hide pinned: its state; older sounds' pins ------------------------------------------------------------------------

class BoardPinnedTests final : public juce::UnitTest
{
public:
    BoardPinnedTests() : juce::UnitTest("WP40: Hide pinned, kept per computer; an empty place stays empty, its ring starts pinning", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        kept();
        olderSounds();
    }

private:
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

// ---- 0.16.0: Copy to B and Copy to A --------------------------------------------------------------------------------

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
