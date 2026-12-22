// 0.33.0 (D651 to D658): card copy and paste, the modulator card's menu, the arp's enhanced view and its step grid.
// 2026-12-22: the title bar's and the strip's measures, the heights and the pictures "PanelSnapshot (0.33.0)" went (the
// panel pictures show them). Processors and editors on the heap, each check in a member function of its own (MSVC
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
}
}

class Release0330Tests final : public juce::UnitTest
{
public:
    Release0330Tests() : juce::UnitTest("0.33.0: the title bar, the strip's bar, card copy and paste, Tremolo, the arp's enhanced view", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        cardMenu();
        modulatorMenu();
        arpEnhanced();
        arpSteps();
    }

private:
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
        expect(arps.arpViewShown() == View::normal, "a sound without the state: normal");
        expect(! r330::areaOf(board, "arp.edge").isEmpty(), "the down arrow on the normal card");
        expect(r330::areaOf(board, "arp.fold").isEmpty() && r330::areaOf(board, "arp.grid").isEmpty(), "no Fold, no grid on the normal card");
        expect(r330::clicked(panel, "arp.edge"), "the down arrow clicked");
        expect(arps.arpViewShown() == View::enhanced, "enhanced");
        expect(! r330::areaOf(board, "arp.stepCount").isEmpty(), "Steps shown");
        expect(! r330::areaOf(board, "arp.fold").isEmpty(), "Fold shown");
        expect(! r330::areaOf(board, "arp.more").isEmpty(), "the full view's arrow shown");
        // Fold, then Open: back to enhanced
        expect(r330::clicked(panel, "arp.fold"), "Fold clicked");
        expect(arps.arpViewShown() == View::folded, "folded");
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
        o->synth->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        panel.frameNow();
        expect(arps.arpViewShown() == View::enhanced, "the saved state brings the enhanced card back");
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
