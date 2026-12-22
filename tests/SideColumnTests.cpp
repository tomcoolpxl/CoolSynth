// 0.12.0 (WP39): Delete and Backspace clear the card in hand (D544 Q2 A, D545, D546), not while a macro is armed or a
// text box has the focus. Group "WP39: ...". Processors and editors on the heap, each check in a member function of its
// own (MSVC Debug frames). 0.32.0 (D647): a row is laid out once as a sound loads (Rack's loadLayout), then only clicks
// change a card.

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

namespace
{
namespace column
{
    namespace focus = coolsynth::panel::focus;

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

    /** `count` effects in the layer's (master false) or the master's lane, Reverb, Delay, LoFi and again; the rest Off. */
    void effects(SynthAudioProcessor& synth, bool master, int count)
    {
        const juce::StringArray types { "Reverb", "Delay", "LoFi", "Reverb", "Delay", "LoFi" };
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, (master ? 6 : 0) + i, i < count ? types[i] : juce::String());
    }

    /** Layer A: two VAs, a Ladder, two layer effects and one master effect (WP29's typical sound, one master effect). */
    void typical(SynthAudioProcessor& synth)
    {
        const juce::StringArray sources { "VA", "VA", "" }, shapers { "Ladder", "", "" };
        for (int i = 0; i < 3; ++i)
        {
            put(synth, 0, 0, i, sources[i]);
            put(synth, 0, 1, i, shapers[i]);
        }
        effects(synth, false, 2);
        effects(synth, true, 1);
    }

    /** 0.32.0 (D647): the rows as a sound's load lays them out. Slot types set after a load keep the sizes held from it,
        so, right after the types are set (before a frame lays the rows out), the held sizes and the touched cards are
        forgotten; the next frames lay the rows out as a load does. */
    void loadLayout(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& view = synth.getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
    }

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab, nothing folded by hand. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Supersaw", bool withTypical = true)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (withTypical)
                typical(*o->synth);
            loadLayout(*o->panel, *o->synth); // 0.32.0: the sizes the skin's layout kept from Supersaw forgotten
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    juce::String lineOf(const juce::String& screen, const juce::String& name)
    {
        return screen.fromFirstOccurrenceOf("\n  " + name + ": ", false, false).upToFirstOccurrenceOf("\n", false, false);
    }

    /** A card's read_screen line, "card, VA (normal, 5 knobs, 9 hidden): ...". */
    juce::String cardLine(PanelEditor& panel, const juce::String& card) { return lineOf("\n" + panel.describeForMcp(true), card); }

    juce::String saidOn(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        return panel.board().hintLine().says() + " | " + panel.board().hintLine().noticeNow() + " | " + synth.getInterfaceModel().noticeText();
    }
} // namespace column
} // namespace

// ---- Delete and Backspace -------------------------------------------------------------------------------------------

class SideColumnCrossTests final : public juce::UnitTest
{
public:
    SideColumnCrossTests() : juce::UnitTest("WP39: the x under the pointer or with the focus; Delete and Backspace clear the card in hand", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = column::open(1);
        if (o->panel == nullptr)
            return;
        keys(*o);
    }

private:
    void keys(column::Opened& o)
    {
        using namespace column;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        const juce::KeyPress del(juce::KeyPress::deleteKey), back(juce::KeyPress::backspaceKey);
        const juce::KeyPress undo('z', juce::ModifierKeys::commandModifier, 0);

        beginTest("Delete clears the card in hand as one undo step, with the notice and Undo");
        (void) panel.clickForMcp("card.A.P1");
        panel.frameNow();
        expect(panel.keyPressed(del), "Delete taken");
        panel.frameNow();
        expect(cardLine(panel, "card.A.P1").contains("empty"), "the Ladder cleared: " + cardLine(panel, "card.A.P1"));
        expect(saidOn(panel, synth).contains("Cleared"), "the notice: " + saidOn(panel, synth));
        (void) panel.keyPressed(undo);
        panel.frameNow();
        expect(cardLine(panel, "card.A.P1").contains("Ladder"), "one undo brings it back: " + cardLine(panel, "card.A.P1"));

        beginTest("Backspace as Delete");
        (void) panel.clickForMcp("card.A.G2");
        panel.frameNow();
        expect(panel.keyPressed(back), "Backspace taken");
        panel.frameNow();
        expect(cardLine(panel, "card.A.G2").contains("empty"), "VA 2 cleared");
        (void) panel.keyPressed(undo);
        panel.frameNow();
        expect(! cardLine(panel, "card.A.G2").contains("empty"), "back");

        beginTest("Not while a macro is armed");
        (void) panel.clickForMcp("card.A.P1");
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned");
        (void) panel.clickForMcp("macro.1.handle");
        panel.frameNow();
        expect(board.armedMacro() != 0, "macro 1 armed");
        (void) panel.keyPressed(del);
        panel.frameNow();
        expect(! cardLine(panel, "card.A.P1").contains("empty"), "the Ladder kept while armed");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        expectEquals(board.armedMacro(), 0, "disarmed");

        beginTest("Not while a text box has the focus");
        (void) panel.clickForMcp("card.A.P1");
        juce::TextEditor box;
        panel.addAndMakeVisible(box);
        focus::moveTo(box, focus::How::keys);
        (void) panel.keyPressed(del);
        panel.frameNow();
        expect(! cardLine(panel, "card.A.P1").contains("empty"), "the Ladder kept while typing");
        panel.removeChildComponent(&box);
        focus::forgetForTesting();
    }
};

static SideColumnCrossTests sideColumnCrossTests;
