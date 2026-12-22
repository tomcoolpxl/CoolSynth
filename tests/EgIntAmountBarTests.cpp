// 0.18.1 (D575, the owner's "do EG int and the amount bar next"): the designer's two parts left out of 0.14.0 to 0.18.0.
// EG int on the EG card (the owner's pick "His four, Release hidden"): the first filter's Env (pX.voice.env2ToP1), a
// second view of one setting, set from outside and idle while it moves nothing. The amount bar on the modulation
// settings card: one of the source's modulations, set as its Matrix row; a menu with several; the Matrix button opens
// the Matrix on it. Groups "0.18.1: ...". Processors and editors on the heap, each check in a member function of its own
// (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

namespace
{
namespace egint181
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;
    using coolsynth::ui::RoutingRow;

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

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Arp")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = true;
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

    Knob* knobAt(PanelEditor& panel, const juce::String& name) { return dynamic_cast<Knob*>(panel.board().map().find(name)); }

    float plainOf(juce::RangedAudioParameter& p) { return p.convertFrom0to1(p.getValue()); }
    void setPlain(juce::RangedAudioParameter& p, float v) { p.setValueNotifyingHost(p.convertTo0to1(v)); }

    /** The settings card's source with the most of the layer's matrix rows and effect routes, none of Env 1 and 2. */
    const coolsynth::panel::sources::Source* routedSource(coolsynth::panel::Rack& rack)
    {
        const coolsynth::panel::sources::Source* best = nullptr;
        int most = 0;
        for (const auto& s : coolsynth::panel::sources::all())
        {
            if (s.key == "env1" || s.key == "env2")
                continue;
            int n = 0;
            for (const auto& r : rack.routings().rows())
                n += r.layer == 0 && r.source == s.id && r.kind != RoutingRow::Kind::builtIn ? 1 : 0;
            if (n > most)
            {
                most = n;
                best = &s;
            }
        }
        return best;
    }
} // namespace egint181
} // namespace

// ---- EG int ---------------------------------------------------------------------------------------------------------------

class EgIntTests final : public juce::UnitTest
{
public:
    EgIntTests() : juce::UnitTest("0.18.1: EG int on the EG card, the first filter's Env", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        bothWays();
        idle();
    }

private:
    void bothWays()
    {
        // 0.34.0 (D664): Env Amount (EG int before) is on the Filter Env card alone; the first filter's card no longer
        // carries it as "Env"
        beginTest("Env Amount on Filter Env alone (0.34.0; EG int and the filter's Env before): set from outside, one undo step");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto* egInt = egint181::knobAt(panel, "card.A.EG.knob.3");
        expect(egInt != nullptr && egInt->parameter() != nullptr && egInt->parameter()->getParameterID().endsWith("env2ToP1"), "Filter Env's knob 3: Env Amount");
        if (egInt == nullptr)
            return;
        for (int k = 1; k <= 4; ++k)
            if (auto* p1 = egint181::knobAt(panel, "card.A.P1.knob." + juce::String(k)); p1 != nullptr && p1->parameter() != nullptr)
                expect(! p1->parameter()->getParameterID().endsWith("env2ToP1"), "no Env on the first filter's card: knob " + juce::String(k));
        expect(panel.clickForMcp("card.A.EG.knob.3", 0.75).startsWith("Clicked"), "Env Amount set from outside");
        panel.frameNow();
        expect(egInt->valueText().contains("50"), "+50 %: " + egInt->valueText());
        expect(panel.clickForMcp("card.A.EG.knob.3", 0.25).startsWith("Clicked"), "and again");
        panel.frameNow();
        expect(o->synth->undo(), "one undo step");
        panel.frameNow();
        expect(egInt->valueText().contains("50"), "back to +50 %: " + egInt->valueText());
    }

    void idle()
    {
        beginTest("EG int idle with no first filter, or with it off, saying why; awake again with it on");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& state = o->synth->getValueTreeState();
        auto* egInt = egint181::knobAt(panel, "card.A.EG.knob.3");
        auto* on = state.getParameter("pA.p1.on");
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.p1.type"));
        expect(egInt != nullptr && on != nullptr && type != nullptr);
        if (egInt == nullptr || on == nullptr || type == nullptr)
            return;
        const int typeWas = type->getIndex();
        on->setValueNotifyingHost(0.0f);
        panel.frameNow();
        expect(egInt->idle() && egInt->idleWords().contains("off"), "the filter off: " + egInt->idleWords());
        on->setValueNotifyingHost(1.0f);
        panel.frameNow();
        expect(! egInt->idleWords().contains("off"), "on again: " + egInt->idleWords());
        type->setValueNotifyingHost(type->convertTo0to1(0.0f));
        panel.frameNow();
        egInt = egint181::knobAt(panel, "card.A.EG.knob.3");
        expect(egInt != nullptr && egInt->idle() && egInt->idleWords().contains("no filter"), "no filter in the layer (0.31.0; was the first filter empty): " + (egInt != nullptr ? egInt->idleWords() : juce::String()));
        type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(typeWas)));
        panel.frameNow();
    }
};

static EgIntTests egIntTests;

// ---- The amount bar ---------------------------------------------------------------------------------------------------------

class AmountBarTests final : public juce::UnitTest
{
public:
    AmountBarTests() : juce::UnitTest("0.18.1: the amount bar on the settings card", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        followsMatrix();
        menu();
    }

private:
    void followsMatrix()
    {
        beginTest("the bar and its Matrix row are one amount: each follows the other; drag, type, double-click, undo");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        const auto* source = egint181::routedSource(rack);
        if (source == nullptr)
            return;
        rack.strip().addSource(source->key);
        panel.frameNow();
        expect(row.amountShown() == 0 && ! row.amountRows().empty(), "the first modulation shown");
        if (row.amountRows().empty())
            return;
        const auto shownRow = row.amountRows().front();
        auto* amount = rack.amountParameterOf(shownRow);
        expect(amount != nullptr, "its amount setting");
        if (amount == nullptr)
            return;
        egint181::setPlain(*amount, -0.35f); // as the Matrix's slider sets it
        panel.frameNow();
        expectEquals(row.amountValueText(), amount->getCurrentValueAsText(), "the bar follows its setting");
        expect(row.amountValueText().contains("35"), row.amountValueText());
        expect(panel.clickForMcp("modrow.amount", 0.75).startsWith("Clicked"), "the bar set from outside: +50 %");
        panel.frameNow();
        expectWithinAbsoluteError(egint181::plainOf(*amount), 0.5f, 0.006f, "the setting follows the bar");
        (void) panel.clickForMcp("tab.matrix");
        panel.frameNow();
        auto& matrix = board.matrix();
        int line = -1;
        for (int i = 0; i < static_cast<int>(matrix.lines().size()); ++i)
            if (matrix.lines()[static_cast<std::size_t>(i)].row.kind == shownRow.kind && matrix.lines()[static_cast<std::size_t>(i)].row.index == shownRow.index
                && matrix.lines()[static_cast<std::size_t>(i)].row.layer == shownRow.layer)
                line = i;
        expect(line >= 0 && matrix.amountText(line) == row.amountValueText(), "the Matrix row reads as the bar: " + (line >= 0 ? matrix.amountText(line) : juce::String("none")));
        expect(o->synth->undo(), "one undo step for the bar's set");
        panel.frameNow();
        expectWithinAbsoluteError(egint181::plainOf(*amount), -0.35f, 0.006f, "undone");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        expectEquals(row.amountValueText(), amount->getCurrentValueAsText(), "the bar after the undo");
        auto* bar = board.map().find("modrow.amount");
        expect(bar != nullptr, "modrow.amount in the map");
        if (bar != nullptr) // a double-click: its default, one undo step
        {
            const auto at = bar->getLocalBounds().getCentre().toFloat();
            const auto e = juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, juce::MouseInputSource::defaultPressure,
                                            0.0f, 0.0f, 0.0f, 0.0f, bar, bar, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 2, false);
            bar->mouseDoubleClick(e);
            panel.frameNow();
            expectWithinAbsoluteError(amount->getValue(), amount->getDefaultValue(), 0.004f, "double-click: its default");
        }
    }

    void menu()
    {
        beginTest("several modulations: the name is a menu choosing the one shown, a view setting; the Matrix button opens that one");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        rack.strip().addSource("glfo2");
        panel.frameNow();
        const int source = static_cast<int>(coolsynth::synth::v3::ModSource::glfo2);
        for (const auto* id : { "pA.g1.p4", "pA.p1.p1" })
            if (row.amountRows().size() < 2)
                (void) rack.routings().add(0, source, id, 0.2f);
        panel.frameNow();
        expect(row.amountRows().size() >= 2, "two modulations from Layer LFO 2: " + juce::String(static_cast<int>(row.amountRows().size())));
        if (row.amountRows().size() < 2)
            return;
        const auto stateBefore = o->synth->getValueTreeState().copyState().toXmlString();
        expect(panel.clickForMcp("modrow.amount.name").startsWith("Clicked") && board.menu().showing(), "the name opens its menu");
        expect(board.menu().spec().mapName == "modrow.amount.menu", board.menu().spec().mapName);
        const auto rows = board.menu().rows();
        expect(static_cast<int>(rows.size()) == static_cast<int>(row.amountRows().size()) && rows.front().ticked, "a row each, the one shown ticked");
        if (rows.size() >= 2)
        {
            const auto answer = panel.clickForMcp("modrow.amount.menu." + rows[1].text);
            expect(answer.startsWith("Clicked"), answer);
            panel.frameNow();
            expectEquals(row.amountShown(), 1, "the second shown");
            expect(o->synth->getViewState().amountBarShows.size() == 1, "kept with the view");
            expectEquals(o->synth->getValueTreeState().copyState().toXmlString(), stateBefore, "nothing of the sound changed");
            expect(row.says().contains("(2 of "), row.says());
            expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "the Matrix button");
            panel.frameNow();
            const int at = board.matrix().selection();
            const auto& wanted = row.amountRows()[1];
            expect(at >= 0 && board.matrix().lines()[static_cast<std::size_t>(at)].row.kind == wanted.kind && board.matrix().lines()[static_cast<std::size_t>(at)].row.index == wanted.index,
                   "the Matrix opens on the modulation the bar shows (TODO 68)");
        }
        else
            board.menu().close();
    }
};

static AmountBarTests amountBarTests;
