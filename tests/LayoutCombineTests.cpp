// The combine block of 0.11.0, bundle 2 (WP34 "The combine block", D520: 44 wide): a block 44 by 114 between two source
// cards, 5 after the left card's side column and 3 before the next card, with the on/off dot, the mode in a well and Amount as a
// 44 knob; Combine and Amount leave G2's and G3's cards and the Sources lane's rule takes the blocks' widths. Read
// through the map and the MCP's calls, as an agent reads the panel, so these fail at run time before the block exists.
// 0.25.0 (D604): the designer's newest block, 60 by 97, the dot at (14, 15), Amount a 39 dial, the mode on its dark foot;
// a link of the chain puts it in hand (D605, LayoutChainFixesTests' "Chain links (D605)").
// Groups "Layout (0.11.0 b2): the combine block ...", and the pictures "PanelSnapshot (0.11.0 b2): the combine block".
// The processors and editors live on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/AccessTree.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"

namespace
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::AccessTree;

    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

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

    /** The editor on Supersaw, the lid open on layer A's tab, the Pinned strip hidden; no panel: null. */
    Opened openLid()
    {
        Opened o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        o.synth->getViewState().macrosOpen = false;
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            if (! o.synth->getViewState().lidOpen)
                (void) o.panel->clickForMcp("lid");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->frameNow();
        }
        return o;
    }

    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& part)
    {
        for (const auto& e : map.all())
            if (e.name == part)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> areaOf(coolsynth::panel::Board& board, const juce::String& part)
    {
        auto* c = board.map().find(part);
        return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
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

    /** WP29's typical sound: A two VAs, a Ladder, LoFi and Reverb; B a VA, an SVF, Chorus; the master's Delay and Reverb. */
    void typical(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        masterOf(synth, { "Delay", "Reverb", "", "", "", "" });
    }

    /** WP34's worst case: three sources, three filters, twelve effects. */
    void worst(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "Wavetable", "VA", "Sample" }, { "Ladder", "Drive", "Comb" }, { "LoFi", "Chorus", "Phaser", "Compressor", "EQ", "Drive" });
        masterOf(synth, { "Delay", "Reverb", "Room", "Pump", "Grain", "Stutter" });
    }

    /** A slot's type names, Off left out. */
    juce::StringArray typesOf(SynthAudioProcessor& synth, int section, int slot)
    {
        const auto slots = synth.getInterfaceModel().slotsOf(section, 0);
        juce::StringArray out;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            for (const auto& c : choice->choices)
                if (c != "Off")
                    out.add(c);
        return out;
    }

    juce::String parameterOf(coolsynth::panel::Board& board, const juce::String& part)
    {
        if (auto* k = dynamic_cast<Knob*>(board.map().find(part)))
            if (auto* p = k->parameter())
                return p->getParameterID();
        return {};
    }

    /** Layer A's source slot `g` (1 to 3): its Combine parameter's id, "pA.g2.combine". */
    juce::String combineId(int g) { return "pA.g" + juce::String(g) + ".combine"; }
    juce::String amountId(int g) { return "pA.g" + juce::String(g) + ".amount"; }

    /** The mode stored in layer A's G`g`: "Off", "Sync", "Ring", "FM", "AM", "Live". */
    juce::String modeOf(SynthAudioProcessor& synth, int g)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(combineId(g))))
            return c->getCurrentChoiceName();
        return "(no parameter)";
    }

    /** Sets layer A's G`g` mode as the DAW would (not through the block). */
    void setMode(SynthAudioProcessor& synth, int g, const juce::String& mode)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(combineId(g))))
            c->setValueNotifyingHost(c->convertTo0to1(static_cast<float>(juce::jmax(0, c->choices.indexOf(mode)))));
    }

    void setAmount(SynthAudioProcessor& synth, int g, float amount)
    {
        if (auto* p = synth.getValueTreeState().getParameter(amountId(g)))
            p->setValueNotifyingHost(p->convertTo0to1(amount));
    }

    /** WP34's modes a type uses, never Off, in the word's order (checked against the engine's generators: VA and Chip
        take Sync and FM, FM2, FM4 and Wavetable FM, Grain Live, every type Ring and AM). */
    juce::StringArray modesFor(const juce::String& type)
    {
        if (type == "VA" || type == "Chip")
            return { "Sync", "Ring", "FM", "AM" };
        if (type == "FM2" || type == "FM4" || type == "Wavetable")
            return { "Ring", "FM", "AM" };
        if (type == "Grain")
            return { "Ring", "AM", "Live" };
        return { "Ring", "AM" };
    }

    juce::MouseEvent mouseOn(juce::Component& target, juce::Point<float> at, juce::ModifierKeys mods = {})
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, 1, false);
    }

    juce::MouseWheelDetails notch(float deltaY)
    {
        juce::MouseWheelDetails w {};
        w.deltaX = 0.0f;
        w.deltaY = deltaY;
        w.isReversed = false;
        w.isSmooth = false;
        w.isInertial = false;
        return w;
    }

    /** The open menu's rows' words. */
    juce::StringArray menuWords(coolsynth::panel::Board& board)
    {
        juce::StringArray out;
        for (const auto& r : board.menu().rows())
            out.add(r.text);
        return out;
    }

    /** The open menu's row with these words picked, as a click on it does; false when there is none. */
    bool pickRow(coolsynth::panel::Board& board, const juce::String& words)
    {
        for (const auto& r : board.menu().rows())
            if (r.text == words && r.enabled)
            {
                board.menu().close(r.id);
                return true;
            }
        return false;
    }
}

class LayoutCombinePlaceTests final : public juce::UnitTest
{
public:
    LayoutCombinePlaceTests() : juce::UnitTest("Layout (0.11.0 b2): the combine block's place and the Sources lane's rule", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The editor open on layer A's tab, the typical sound, G2 on Sync");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        const auto area = [&](const juce::String& part) { return areaOf(board, part); };
        typical(synth);
        setMode(synth, 2, "Sync");
        setAmount(synth, 2, 0.5f);
        // 0.32.0 (D647): the rows laid out as a load lays them out (no card with a size yet; Supersaw's would hold)
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        panel.frameNow();
        panel.frameNow();

        // 0.14.0 (WP40, D566): the designer's tile, 60 wide, 6 from each card
        beginTest("A block 60 by 97 between VA 1 and VA 2: 6 after VA 1's side column, 6 before VA 2, on the cards' top");
        const auto g1 = area("card.A.G1"), g2 = area("card.A.G2"), block = area("card.A.G2.combine");
        expect(! block.isEmpty(), "the block shows: card.A.G2.combine");
        expectEquals(block.getX(), g1.getRight() + 6, "6 after the card before (its side column included)");
        expectEquals(block.getWidth(), 60, "60 wide (WP40)");
        expectEquals(block.getHeight(), 97, "the card's height");
        expectEquals(block.getY(), g1.getY(), "on the cards' top");
        expectEquals(g2.getX(), block.getRight() + 6, "the next card 6 after it");
        expect(area("card.A.G1.combine").isEmpty(), "G1 has no block");
        expect(lineOf(map, "card.A.G2.combine").startsWith("combine block, "), lineOf(map, "card.A.G2.combine"));

        // 0.25.0 (D604, the designer's newest block): the power dot's middle at (14, 15), Amount's 39 dial on the block's
        // middle from 23 down (its middle at 42.5), the dark foot the bottom 20 with the mode and its arrow ("Sync →")
        beginTest("Its parts: the dot at (14, 15), Amount's 39 dial in the middle, the mode on the dark foot (0, 77, 60, 20)");
        const auto power = area("card.A.G2.combine.power"), mode = area("card.A.G2.combine.mode"), amount = area("card.A.G2.combine.amount");
        expect(! power.isEmpty() && ! mode.isEmpty() && ! amount.isEmpty(), "the dot, the mode and Amount named and shown");
        expect(std::abs(power.getCentreX() - (block.getX() + 14)) <= 1 && std::abs(power.getCentreY() - (block.getY() + 15)) <= 1,
               "the dot's middle at (14, 15) of the block: " + power.toString() + " in " + block.toString());
        expectEquals(mode.getX() - block.getX(), 0, "the foot from the block's left");
        expectEquals(mode.getY() - block.getY(), 77, "the foot the bottom 20");
        expectEquals(mode.getWidth(), 60, "the foot the block's width");
        expectEquals(mode.getHeight(), 20, "the foot 20 high");
        if (auto* k = dynamic_cast<Knob*>(map.find("card.A.G2.combine.amount")))
        {
            const auto middle = board.getLocalPoint(k, k->centre());
            expect(std::abs(middle.x - (static_cast<float>(block.getX()) + 30.0f)) <= 1.0f && std::abs(middle.y - (static_cast<float>(block.getY()) + 42.5f)) <= 1.0f,
                   "Amount's dial middle at (30, 42.5) of the block: " + middle.toString());
        }
        else
            expect(false, "Amount a knob");
        expectEquals(parameterOf(board, "card.A.G2.combine.amount"), amountId(2), "Amount is G2's Combine Amount");

        beginTest("The lane's rule with the block: two sources 5 and 5 (840 less the + 28, the side columns 21, the block 60 + 6 + 6; the + 2 into the margin)");
        // WP40 (the room 848): 2 x (80 + 54 x 5 + 21) + 72 + 28 = 842 of 848; 6 knobs would be 2 x 425 + 72 + 28 = 950.
        // 0.25.0 (D604, the room 840, as the designer drew it): his row is 842 in his 840, his CSS letting the "+" run 2
        // into the lane's margin: five knobs each, the + ending at 890 of the lane's 894
        expectEquals(g1.getX(), 48, "G1 at 48");
        expectEquals(g1.getWidth(), 80 + 54 * 5 + 21, "VA 1: five knobs and its side column");
        expectEquals(g2.getWidth(), 80 + 54 * 5 + 21, "VA 2: five knobs and its side column");
        expect(lineOf(map, "card.A.G1").contains("5 knobs"), lineOf(map, "card.A.G1"));
        expect(lineOf(map, "card.A.G2").contains("5 knobs"), lineOf(map, "card.A.G2"));
        const auto plus = area("add.A.sources");
        expectEquals(plus.getX(), g2.getRight() + 6, "the + 6 after VA 2");
        expect(plus.getRight() <= 890, "the sources' + inside 890 (his 2 into the margin): " + plus.toString());
        expect(g2.getRight() <= 888, "the cards inside 888: " + g2.toString());
        logMessage("two sources: G1 " + g1.toString() + ", block " + block.toString() + ", G2 " + g2.toString() + ", + " + plus.toString());

        // 0.32.0 (D647): the › widens a card by four of its own knobs in the row, the others stepping down (the card
        // touched longest ago first: a wide card to four knobs, then one at four folds); a card the row cannot widen any
        // more opens its full view over the dimmed rows
        beginTest("Combine and Amount left VA 2's card: its places as VA 1's, its hidden count, wide and in its full view");
        for (int k = 1; k <= 16; ++k)
        {
            const auto id = parameterOf(board, "card.A.G2.knob." + juce::String(k));
            expect(id != combineId(2) && id != amountId(2), "VA 2's knob " + juce::String(k) + " is not Combine or Amount: " + id);
        }
        expect(lineOf(map, "card.A.G2.grow").contains("9 hidden"), "VA 2 hides 14 - 5 (0.25.0, as drawn): " + lineOf(map, "card.A.G2.grow"));
        expect(lineOf(map, "card.A.G1.grow").contains("9 hidden"), "VA 1 the same: " + lineOf(map, "card.A.G1.grow"));
        expect(panel.clickForMcp("card.A.G2.grow").startsWith("Clicked"), "VA 2's ›");
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "VA 2 wide in its row, no full view yet");
        expectEquals(area("card.A.G2").getWidth(), 80 + 54 * 9 + 21, "VA 2 four knobs wider: nine");
        expect(lineOf(map, "card.A.G2").contains("9 knobs, 5 hidden"), lineOf(map, "card.A.G2"));
        expect(area("card.A.G1").getWidth() < 80 + 54 * 5 + 21, "VA 1, touched longest ago, stepped down: " + lineOf(map, "card.A.G1"));
        expect(area("card.A.G2").getRight() <= 888, "VA 2 inside the lane's card room: " + area("card.A.G2").toString());
        for (int k = 1; k <= 16; ++k)
        {
            const auto id = parameterOf(board, "card.A.G2.knob." + juce::String(k));
            expect(id != combineId(2) && id != amountId(2), "the wide VA 2's knob " + juce::String(k) + ": " + id);
        }
        // more clicks: wider while the row has room, then its full view
        for (int i = 0; i < 4 && rack.unfolded().source() == nullptr; ++i)
        {
            expect(panel.clickForMcp("card.A.G2.grow").startsWith("Clicked"), "VA 2's › again");
            panel.frameNow();
        }
        expect(rack.unfolded().source() != nullptr, "the full view once the row cannot widen VA 2: " + lineOf(map, "card.A.G2"));
        const auto full = area("card.A.G2.opened");
        logMessage("VA 2's full view: " + lineOf(map, "card.A.G2.opened"));
        expect(lineOf(map, "card.A.G2.opened").startsWith("full view, A"), lineOf(map, "card.A.G2.opened"));
        expect(full.getX() >= 48 && full.getRight() <= 888, "inside the left lane's card room: " + full.toString());
        const int knobs = static_cast<int>(rack.unfolded().knobs().size()), heads = rack.unfolded().headWords().size();
        expectEquals(knobs + heads, 14, "VA's 14 places: knobs below, switches and choices in the head (" + rack.unfolded().headWords().joinIntoString(", ") + ")");
        for (int k = 1; k <= 16; ++k)
        {
            const auto id = parameterOf(board, "card.A.G2.opened.knob." + juce::String(k));
            expect(id != combineId(2) && id != amountId(2), "the full view's place " + juce::String(k) + ": " + id);
        }
        expect(map.find("card.A.G2.opened.knob.15") == nullptr, "fourteen, no more");
        rack.closeAll();
        panel.frameNow();

        beginTest("Off keeps the block: nothing moves when it is switched off");
        const auto blockBefore = area("card.A.G2.combine"), g2Before = area("card.A.G2");
        setMode(synth, 2, "Off");
        panel.frameNow();
        expect(area("card.A.G2.combine") == blockBefore, "the block where it was: " + area("card.A.G2.combine").toString());
        expect(area("card.A.G2") == g2Before, "VA 2 where it was: " + area("card.A.G2").toString());
        expect(lineOf(map, "card.A.G2.combine").startsWith("combine block, Off"), lineOf(map, "card.A.G2.combine"));

        // WP36: 2 at the 54 pitch (3 at 52): 3 x (84 + 54 x 3 + 14) + 2 x 52 = 884 is past the 870, so each card shows two
        // and the rest behind its bigger arrow; 3 x 206 + 2 x 52 = 722 of 870
        // WP40: 3 x (80 + 54 x 3 + 21) + 2 x 72 = 933 is past the 848: two each, 3 x 209 + 2 x 72 = 771 (0.25.0: of 840)
        // 0.32.0 (D647): as the sound loads, every card at four knobs (3 x 317 + 2 x 72 past the 840), the last folding
        // from the right while that does not fit: the Sample, then VA 2 (2 x 317 + 68 + 144 is still past it); then
        // Wavetable from the left a knob more while there is room
        beginTest("The worst case with two blocks: G3 and G2 folded from the right, G1 open, the blocks 6 from their cards");
        worst(synth);
        setMode(synth, 2, "Sync");
        setMode(synth, 3, "Ring");
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
        const auto w1 = area("card.A.G1"), b2 = area("card.A.G2.combine"), w2 = area("card.A.G2"), b3 = area("card.A.G3.combine"), w3 = area("card.A.G3");
        logMessage("three sources: G1 " + w1.toString() + ", block " + b2.toString() + ", G2 " + w2.toString() + ", block " + b3.toString() + ", G3 " + w3.toString());
        expect(lineOf(map, "card.A.G1").contains("(normal, "), "card.A.G1: " + lineOf(map, "card.A.G1"));
        expect(! area("card.A.G1.grow").isEmpty(), "card.A.G1 has its ›");
        for (const auto* code : { "G2", "G3" })
        {
            const auto name = "card.A." + juce::String(code);
            expect(lineOf(map, name).contains("(folded"), name + ": " + lineOf(map, name));
            expectEquals(area(name).getWidth(), 68, name + " folded, 68");
        }
        expectEquals(w1.getX(), 48, "G1 at 48");
        expect(w1.getWidth() >= 80 + 54 * 4 + 21 && (w1.getWidth() - 80 - 21) % 54 == 0, "G1 four knobs or more and its side column: " + juce::String(w1.getWidth()));
        expectEquals(b2.getX(), w1.getRight() + 6, "G2's block 6 after G1");
        expectEquals(w2.getX(), b2.getRight() + 6, "G2 6 after its block");
        expectEquals(b3.getX(), w2.getRight() + 6, "G3's block 6 after G2");
        expectEquals(w3.getX(), b3.getRight() + 6, "G3 6 after its block");
        expect(w3.getRight() <= 888, "the lane ends inside 888: " + w3.toString());
        expect(w3.getRight() + 54 > 888 || ! lineOf(map, "card.A.G1").contains("hidden"), "no knob's room left while G1 hides settings: " + w3.toString());
        expect(area("add.A.sources").isEmpty(), "no + with three sources");
        // the Sample opened, then widened until its full view opens
        expect(panel.clickForMcp("card.A.G3.open").startsWith("Clicked"), "the Sample's Open");
        panel.frameNow();
        expect(area("card.A.G3").getWidth() > 68, "the Sample open: " + lineOf(map, "card.A.G3"));
        for (int i = 0; i < 5 && rack.unfolded().source() == nullptr; ++i)
        {
            expect(panel.clickForMcp("card.A.G3.grow").startsWith("Clicked"), "the Sample's ›");
            panel.frameNow();
        }
        expect(rack.unfolded().source() != nullptr, "the Sample's full view");
        for (int k = 1; k <= 24; ++k)
        {
            const auto id = parameterOf(board, "card.A.G3.opened.knob." + juce::String(k));
            expect(id != combineId(3) && id != amountId(3), "the full view's place " + juce::String(k) + ": " + id);
        }
        rack.closeAll();

        beginTest("G2 empty and G3 filled: no block before G3, its mode stored");
        layerOf(synth, 0, { "VA", "", "VA" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        setMode(synth, 3, "Ring");
        panel.frameNow();
        expect(area("card.A.G2.combine").isEmpty(), "no G2 block: G2 is empty");
        expect(area("card.A.G3.combine").isEmpty(), "no G3 block: no source right before it");
        expectEquals(area("card.A.G3").getX(), area("card.A.G1").getRight() + 6, "G3 6 after G1, as two cards without a block");
        expectEquals(modeOf(synth, 3), juce::String("Ring"), "G3's Combine stays Ring");
    }
};

static LayoutCombinePlaceTests layoutCombinePlaceTests;

class LayoutCombineControlsTests final : public juce::UnitTest
{
public:
    LayoutCombineControlsTests() : juce::UnitTest("Layout (0.11.0 b2): the combine block's dot, word, wheel and menu", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        typical(synth);
        setMode(synth, 2, "Sync");
        setAmount(synth, 2, 0.5f);
        panel.frameNow();
        const auto mode = [&] { return modeOf(synth, 2); };
        const auto click = [&](const juce::String& part)
        {
            const auto said = panel.clickForMcp("card.A.G2.combine." + part);
            panel.frameNow();
            return said;
        };

        beginTest("The dot: Off, one undo step; on again to the mode it had");
        expect(click("power").startsWith("Clicked"), "the dot clicked");
        expectEquals(mode(), juce::String("Off"), "off");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(mode(), juce::String("Sync"), "undone: Sync");
        expect(click("power").startsWith("Clicked"));
        expectEquals(mode(), juce::String("Off"));
        expect(click("power").startsWith("Clicked"));
        expectEquals(mode(), juce::String("Sync"), "on again: the mode it had");

        beginTest("The word: a click steps through VA's modes, never Off; one undo step each");
        expect(click("mode").startsWith("Clicked"), "the word clicked");
        expectEquals(mode(), juce::String("Ring"), "Sync, then Ring");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(mode(), juce::String("Sync"), "undone: Sync");
        juce::StringArray walked;
        for (int i = 0; i < 4; ++i)
        {
            (void) click("mode");
            walked.add(mode());
        }
        expectEquals(walked.joinIntoString(", "), juce::String("Ring, FM, AM, Sync"), "round VA's four, back to Sync");

        beginTest("The dot remembers the mode last set: Ring, off, on is Ring");
        (void) click("mode");
        expectEquals(mode(), juce::String("Ring"));
        (void) click("power");
        expectEquals(mode(), juce::String("Off"));
        (void) click("power");
        expectEquals(mode(), juce::String("Ring"), "Ring again");

        beginTest("The word takes the mouse: a press and a release on it step");
        if (auto* word = map.find("card.A.G2.combine.mode"))
        {
            const auto at = word->getLocalBounds().getCentre().toFloat();
            word->mouseDown(mouseOn(*word, at));
            word->mouseUp(mouseOn(*word, at));
            panel.frameNow();
            expectEquals(mode(), juce::String("FM"), "Ring, then FM by the mouse");
        }
        else
            expect(false, "no card.A.G2.combine.mode");

        beginTest("The wheel steps too: down the next mode, up the one before; one undo step");
        setMode(synth, 2, "Ring");
        panel.frameNow();
        if (auto* word = map.find("card.A.G2.combine.mode"))
        {
            const auto at = word->getLocalBounds().getCentre().toFloat();
            word->mouseWheelMove(mouseOn(*word, at), notch(-0.25f));
            panel.frameNow();
            expectEquals(mode(), juce::String("FM"), "a notch down: Ring to FM");
            expect(synth.undo(), "one undo step");
            panel.frameNow();
            expectEquals(mode(), juce::String("Ring"), "undone: Ring");
            word->mouseWheelMove(mouseOn(*word, at), notch(0.25f));
            panel.frameNow();
            expectEquals(mode(), juce::String("Sync"), "a notch up: Ring to Sync");
            expect(mode() != "Off", "never Off");
        }
        else
            expect(false, "no card.A.G2.combine.mode");

        beginTest("Right-click: a menu with Off and VA's modes, the mode in use ticked; a pick is one undo step");
        setMode(synth, 2, "Ring");
        panel.frameNow();
        expect(click("mode.menu").startsWith("Clicked"), "its menu opened by name");
        auto& menu = board.menu();
        expect(menu.showing(), "the menu shows");
        const auto words = menuWords(board);
        logMessage("the mode's menu: " + words.joinIntoString(" | "));
        juce::StringArray modesListed;
        for (const auto& w : words)
            if (juce::StringArray { "Off", "Sync", "Ring", "FM", "AM", "Live" }.contains(w))
                modesListed.add(w);
        expectEquals(modesListed.joinIntoString(", "), juce::String("Off, Sync, Ring, FM, AM"), "Off and VA's modes, no Live");
        for (const auto& r : menu.rows())
            if (r.text == "Ring")
                expect(r.ticked, "Ring ticked");
        expect(pickRow(board, "Off"), "Off picked");
        panel.frameNow();
        expectEquals(mode(), juce::String("Off"), "Off from the menu");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(mode(), juce::String("Ring"), "undone: Ring");
        // the mouse's own right click on the word opens it too
        if (auto* word = map.find("card.A.G2.combine.mode"))
        {
            expect(panel.openMenuOf(word) && menu.showing(), "a right click on the word opens its menu");
            menu.close(0);
        }

        beginTest("The MCP: the word takes a mode by name");
        expect(panel.clickForMcp("card.A.G2.combine.mode", {}, "AM").startsWith("Clicked"), "AM by name");
        panel.frameNow();
        expectEquals(mode(), juce::String("AM"));

        beginTest("After a load the dot turns on to the type's first mode: VA Sync, Noise Ring");
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        typical(synth);
        setMode(synth, 2, "Off");
        panel.frameNow();
        expect(click("power").startsWith("Clicked"));
        expectEquals(mode(), juce::String("Sync"), "VA's first");
        put(synth, 0, 0, 1, "Noise");
        setMode(synth, 2, "Off");
        panel.frameNow();
        expect(click("power").startsWith("Clicked"));
        expectEquals(mode(), juce::String("Ring"), "Noise's first");
    }
};

static LayoutCombineControlsTests layoutCombineControlsTests;

class LayoutCombineTypesTests final : public juce::UnitTest
{
public:
    LayoutCombineTypesTests() : juce::UnitTest("Layout (0.11.0 b2): the combine modes of every source type", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        typical(synth);
        panel.frameNow();

        beginTest("Every type in G2: the word steps round its modes from Ring, the menu lists Off and them");
        juce::StringArray said;
        for (const auto& type : typesOf(synth, 0, 1))
        {
            put(synth, 0, 0, 0, "VA");
            put(synth, 0, 0, 1, type);
            setMode(synth, 2, "Ring"); // every type uses Ring
            panel.frameNow();
            expect(! areaOf(board, "card.A.G2.combine").isEmpty(), type + ": the block shows");
            const auto modes = modesFor(type);
            juce::StringArray expected, walked;
            const int ring = modes.indexOf("Ring");
            for (int i = 1; i <= modes.size(); ++i)
                expected.add(modes[(ring + i) % modes.size()]);
            for (int i = 0; i < modes.size(); ++i)
            {
                (void) panel.clickForMcp("card.A.G2.combine.mode");
                panel.frameNow();
                walked.add(modeOf(synth, 2));
            }
            expectEquals(walked.joinIntoString(", "), expected.joinIntoString(", "), type + ": the word's steps");
            expect(panel.clickForMcp("card.A.G2.combine.mode.menu").startsWith("Clicked"), type + ": its menu");
            juce::StringArray listed;
            for (const auto& w : menuWords(board))
                if (juce::StringArray { "Off", "Sync", "Ring", "FM", "AM", "Live" }.contains(w))
                    listed.add(w);
            board.menu().close(0);
            juce::StringArray wanted { "Off" };
            for (const auto& m : juce::StringArray { "Sync", "Ring", "FM", "AM", "Live" }) // the parameter's order
                if (modes.contains(m))
                    wanted.add(m);
            expectEquals(listed.joinIntoString(", "), wanted.joinIntoString(", "), type + ": the menu");
            said.add(type + ": " + walked.joinIntoString(" "));
        }
        logMessage("the word's steps from Ring: " + said.joinIntoString("; "));
    }
};

static LayoutCombineTypesTests layoutCombineTypesTests;

class LayoutCombineStatesTests final : public juce::UnitTest
{
public:
    LayoutCombineStatesTests() : juce::UnitTest("Layout (0.11.0 b2): the combine block's states, hints and read_screen", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        typical(synth);
        setAmount(synth, 2, 0.5f);
        panel.frameNow();
        const auto amountKnob = [&] { return dynamic_cast<Knob*>(map.find("card.A.G2.combine.amount")); };
        const auto wordHint = [&]
        {
            auto* c = map.find("card.A.G2.combine.mode");
            return c != nullptr ? c->getHelpText() : juce::String("(no word)");
        };

        beginTest("Off: the word Off, Amount pale; read_screen [Off]");
        setMode(synth, 2, "Off");
        panel.frameNow();
        expect(lineOf(map, "card.A.G2.combine.mode").contains("Off"), lineOf(map, "card.A.G2.combine.mode"));
        expect(amountKnob() != nullptr && amountKnob()->idle(), "Amount pale at Off");
        expect(rack.row(0).says().contains("[Off"), rack.row(0).says());

        beginTest("Sync: Amount pale, \"idle: Sync takes no amount\" and the step; the word's hint as WP34 says");
        setMode(synth, 2, "Sync");
        panel.frameNow();
        if (auto* k = amountKnob())
        {
            expect(k->idle(), "Amount pale at Sync");
            expectEquals(k->idleReason(), juce::String("Sync takes no amount"), "its reason");
            expect(k->idleStep().contains("choose Ring, FM or AM"), "its step: " + k->idleStep());
            expect(k->hint().contains("idle: Sync takes no amount"), k->hint());
        }
        else
            expect(false, "no Amount knob");
        expectEquals(wordHint(), "A" + dot + "VA 2" + dot + "Combine: Sync with VA 1" + dot + "click: Ring" + dot + "right-click: menu", "the word's hint");
        const auto hovered = panel.hoverForMcp("card.A.G2.combine.mode");
        expect(hovered.contains("Combine: Sync with VA 1"), "the hint line: " + hovered);
        expect(lineOf(map, "card.A.G2.combine").startsWith("combine block, Sync with VA 1"), lineOf(map, "card.A.G2.combine"));
        expect(lineOf(map, "card.A.G2.combine").contains("(a click on .mode steps to Ring"), lineOf(map, "card.A.G2.combine"));
        expect(rack.row(0).says().contains("[Sync, Amount 50 % idle]"), "read_screen: " + rack.row(0).says());
        expect(panel.describeForMcp(true).contains("[Sync, Amount 50 % idle]"), "in read_screen's rack block");

        beginTest("Ring, FM, AM: all live; read_screen [Ring 40 %]");
        setAmount(synth, 2, 0.4f);
        for (const auto* m : { "Ring", "FM", "AM" })
        {
            setMode(synth, 2, m);
            panel.frameNow();
            expect(amountKnob() != nullptr && ! amountKnob()->idle(), juce::String(m) + ": Amount live");
            expect(! lineOf(map, "card.A.G2.combine").contains("idle"), juce::String(m) + ": " + lineOf(map, "card.A.G2.combine"));
            expect(! wordHint().contains("idle"), juce::String(m) + ": " + wordHint());
        }
        setMode(synth, 2, "Ring");
        panel.frameNow();
        expect(rack.row(0).says().contains("[Ring 40 %]"), "read_screen: " + rack.row(0).says());
        expectEquals(wordHint(), "A" + dot + "VA 2" + dot + "Combine: Ring with VA 1" + dot + "click: FM" + dot + "right-click: menu", "Ring's hint");

        beginTest("A Grain on Live: Amount pale, \"Live takes no amount\"");
        put(synth, 0, 0, 1, "Grain");
        setMode(synth, 2, "Live");
        panel.frameNow();
        if (auto* k = amountKnob())
        {
            expect(k->idle(), "Amount pale at Live");
            expectEquals(k->idleReason(), juce::String("Live takes no amount"), "its reason");
        }
        else
            expect(false, "no Amount knob on the Grain");

        beginTest("A mode the type lacks (Noise left on Sync): the word and Amount pale; \"idle: Noise has no Sync\", a click: Ring");
        put(synth, 0, 0, 1, "VA");
        setMode(synth, 2, "Sync");
        put(synth, 0, 0, 1, "Noise");
        logMessage("G2's Combine after VA to Noise: " + modeOf(synth, 2));
        setMode(synth, 2, "Sync");
        panel.frameNow();
        expect(wordHint().contains("idle: Noise has no Sync"), "the word's hint: " + wordHint());
        expect(wordHint().contains("click: Ring"), "the word's hint: " + wordHint());
        if (auto* k = amountKnob())
        {
            expect(k->idle(), "Amount pale");
            expectEquals(k->idleReason(), juce::String("Noise has no Sync"), "its reason");
        }
        expect(lineOf(map, "card.A.G2.combine").contains("idle"), "read_screen says it: " + lineOf(map, "card.A.G2.combine"));
        expect(rack.row(0).says().contains("[Sync"), rack.row(0).says());
        expect(panel.clickForMcp("card.A.G2.combine.mode").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(modeOf(synth, 2), juce::String("Ring"), "a click: Ring");
        expect(! wordHint().contains("idle"), wordHint());

        beginTest("read_screen's Sources line: each block between its cards");
        worst(synth);
        setMode(synth, 2, "Sync");
        setAmount(synth, 2, 0.5f);
        setMode(synth, 3, "Ring");
        setAmount(synth, 3, 0.4f);
        panel.frameNow();
        const auto sources = rack.row(0).says();
        logMessage(sources);
        const int wavetable = sources.indexOf("Wavetable ("), sync = sources.indexOf("[Sync, Amount 50 % idle]");
        const int va = sources.indexOf(juce::jmax(0, sync), "VA ("), ring = sources.indexOf("[Ring 40 %]");
        const int sample = sources.indexOf(juce::jmax(0, ring), "Sample (");
        expect(wavetable >= 0 && sync > wavetable && va > sync && ring > va && sample > ring,
               "Wavetable, [Sync, Amount 50 % idle], VA, [Ring 40 %], Sample in that order: " + sources);
    }
};

static LayoutCombineStatesTests layoutCombineStatesTests;

class LayoutCombineAmountTests final : public juce::UnitTest
{
public:
    LayoutCombineAmountTests() : juce::UnitTest("Layout (0.11.0 b2): Amount and Combine pinned and modulated; the block to a screen reader", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        typical(synth);
        setMode(synth, 2, "Ring");
        setAmount(synth, 2, 0.4f);
        panel.frameNow();

        // WP36 (D535): no mod rings any more; a modulated knob shows its rest dot, named ".mod" (was ".ring.1")
        beginTest("Amount is a knob as any: set by the MCP, its rest dot, its menu with Modulate with and Pin to knob");
        expect(panel.clickForMcp("card.A.G2.combine.amount", 0.75).startsWith("Clicked"), "Amount set to 0.75");
        if (auto* p = synth.getValueTreeState().getParameter(amountId(2)))
            expectWithinAbsoluteError(p->getValue(), 0.75f, 0.001f, "G2's Amount moved");
        auto& routings = board.rack().routings();
        expect(! shownOn(map.find("card.A.G2.combine.amount.mod"), &board), "no rest dot before a modulation");
        expect(routings.add(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1), amountId(2), 0.3f) >= 0, "LFO 1 on Amount");
        panel.frameNow();
        if (auto* amountKnob = dynamic_cast<Knob*>(map.find("card.A.G2.combine.amount")))
        {
            const auto restDot = amountKnob->restDot();
            expect(restDot.has_value(), "Amount's rest dot");
            expect(! amountKnob->rings.empty() && restDot.has_value() && *restDot == amountKnob->rings.front().colour, "in LFO 1's colour, its one source");
            // drawn by the knob, once, at 6 o'clock on its ring's middle line
            std::vector<coolsynth::kit::DrawnPart> drawn;
            juce::Image image(juce::Image::ARGB, juce::jmax(1, amountKnob->getWidth()), juce::jmax(1, amountKnob->getHeight()), true);
            coolsynth::kit::listDrawnParts(&drawn);
            {
                juce::Graphics g(image);
                amountKnob->paint(g);
            }
            coolsynth::kit::listDrawnParts(nullptr);
            int dots = 0;
            const auto middle = coolsynth::kit::knobGeometry(amountKnob->look()).middle;
            for (const auto& part : drawn)
                if (part.kind == "rest dot")
                {
                    ++dots;
                    const auto at = part.area.getCentre() - amountKnob->centre();
                    expect(std::abs(at.x) < 0.01f && std::abs(at.y - middle) < 0.01f, "the rest dot under Amount's middle, on the ring's middle line: " + at.toString());
                }
            expectEquals(dots, 1, "one rest dot drawn on Amount");
        }
        else
            expect(false, "Amount a knob");
        expect(shownOn(map.find("card.A.G2.combine.amount.mod"), &board), "its rest dot named");
        expect(lineOf(map, "card.A.G2.combine.amount.mod").startsWith("rest dot, modulated by Voice LFO 1"), lineOf(map, "card.A.G2.combine.amount.mod"));
        expect(map.find("card.A.G2.combine.amount.ring.1") == nullptr, "no .ring.1 any more");
        expect(panel.clickForMcp("card.A.G2.combine.amount.menu").startsWith("Clicked"), "its knob menu");
        const auto knobMenu = menuWords(board);
        logMessage("Amount's menu: " + knobMenu.joinIntoString(" | "));
        expect(knobMenu.contains("Modulate with"), "Modulate with");
        expect(knobMenu.contains("Pin to knob"), "Pin to knob");
        expect(panel.clickForMcp("card.A.G2.combine.amount.menu.pin").startsWith("Clicked"), "Pin to knob opened");
        expect(panel.clickForMcp("card.A.G2.combine.amount.menu.pin.1").startsWith("Clicked"), "knob 1 picked");
        panel.frameNow();
        expectEquals(synth.pinOf(0).parameterId, amountId(2), "knob 1 is a pin to G2's Amount");

        beginTest("Combine can be pinned: Pin to knob in the word's menu");
        expect(panel.clickForMcp("card.A.G2.combine.mode.menu").startsWith("Clicked"), "the word's menu");
        expect(menuWords(board).contains("Pin to knob"), "Pin to knob: " + menuWords(board).joinIntoString(" | "));
        expect(panel.clickForMcp("card.A.G2.combine.mode.menu.pin").startsWith("Clicked"), "Pin to knob opened");
        expect(panel.clickForMcp("card.A.G2.combine.mode.menu.pin.2").startsWith("Clicked"), "knob 2 picked");
        panel.frameNow();
        expectEquals(synth.pinOf(1).parameterId, combineId(2), "knob 2 is a pin to G2's Combine");

        beginTest("A screen reader: a group \"Combine, VA 2 with VA 1\" holding the dot (toggle On), the mode (combo box Mode), Amount (slider)");
        auto* group = map.find("card.A.G2.combine");
        auto* power = map.find("card.A.G2.combine.power");
        auto* word = map.find("card.A.G2.combine.mode");
        auto* amount = map.find("card.A.G2.combine.amount");
        expect(group != nullptr && power != nullptr && word != nullptr && amount != nullptr, "the four named");
        if (group == nullptr || power == nullptr || word == nullptr || amount == nullptr)
            return;
        const auto g = AccessTree::elementOf(*group);
        expect(g.role == juce::AccessibilityRole::group, "a group: " + AccessTree::line(g));
        expectEquals(g.name, juce::String("Combine, VA 2 with VA 1"), "its name");
        const auto p = AccessTree::elementOf(*power);
        expect(p.role == juce::AccessibilityRole::toggleButton, "the dot a toggle: " + AccessTree::line(p));
        expectEquals(p.name, juce::String("On"), "named On");
        expect(p.state.isChecked(), "checked while on (Ring)");
        const auto m = AccessTree::elementOf(*word);
        expect(m.role == juce::AccessibilityRole::comboBox, "the mode a combo box: " + AccessTree::line(m));
        expectEquals(m.name, juce::String("Mode"), "named Mode");
        expect(m.value.contains("Ring"), "its value Ring: " + AccessTree::line(m));
        const auto a = AccessTree::elementOf(*amount);
        expect(a.role == juce::AccessibilityRole::slider, "Amount a slider: " + AccessTree::line(a));
        {
            AccessTree tree(board.rack().row(0));
            const auto* inGroup = tree.find(group);
            const auto* dotIn = tree.find(power);
            expect(inGroup != nullptr && dotIn != nullptr && dotIn->depth == inGroup->depth + 1, "the dot inside the group in the Sources lane's tree");
        }
        expect(AccessTree::act(*power, juce::AccessibilityActionType::toggle), "the dot toggled as a screen reader does");
        panel.frameNow();
        expectEquals(modeOf(synth, 2), juce::String("Off"), "off by the screen reader's toggle");
    }
};

static LayoutCombineAmountTests layoutCombineAmountTests;

class LayoutCombineSnapshotTests final : public juce::UnitTest
{
public:
    LayoutCombineSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 b2): the combine block", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The combine block's pictures, Ice and Fresh, beside the test program");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::String theme;
        const auto shoot = [&](const juce::String& name)
        {
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-layout-" + name + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), name);
        };
        for (int t = 1; t >= 0; --t)
        {
            theme = t == 0 ? juce::String("-fresh") : juce::String(); // Ice first, the plain name (D521)
            board.setSkin(t, true);
            synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
            typical(synth);
            setAmount(synth, 2, 0.5f);
            setMode(synth, 2, "Off");
            shoot("combine-off");
            setMode(synth, 2, "Sync");
            shoot("combine-sync");
            worst(synth);
            setMode(synth, 2, "Sync");
            setAmount(synth, 2, 0.5f);
            setMode(synth, 3, "Ring");
            setAmount(synth, 3, 0.4f);
            shoot("combine-three");
            typical(synth);
            put(synth, 0, 0, 1, "Noise");
            setMode(synth, 2, "Sync");
            shoot("combine-missing-mode");
        }
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static LayoutCombineSnapshotTests layoutCombineSnapshotTests;
