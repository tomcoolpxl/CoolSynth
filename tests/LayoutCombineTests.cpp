// The combine block of 0.11.0, bundle 2 (WP34 "The combine block", D520): between two source cards, the on/off dot, the
// mode in a well and Amount as a knob; Combine and Amount left G2's and G3's cards. What stays here is what the block
// does: the dot, the word, the wheel and the menu, every source type's modes, Amount and Combine pinned and modulated.
// Read through the map and the MCP's calls, as an agent reads the panel.
// Groups "Layout (0.11.0 b2): the combine block ...". The processors and editors live on the heap (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

namespace
{
    using coolsynth::controls::Knob;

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
    }
};

static LayoutCombineAmountTests layoutCombineAmountTests;
