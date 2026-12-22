// 0.35.0, the pop-up hints (D665, D669, D672; the drawings docs/design/mockups/hints-2-2026-12-23 and hints-midi-2026-12-23
// part 1): the first hint 500 ms after the pointer rests on a control, the next at once from control to control until
// the pointer rests 1 s on none; never over its control, 8 from the panel's edges; gone on leave, a press, a drag, the
// wheel, Escape and any key; switched by the hint line's "?", kept on this computer, on at first start. Behaviour only
// (the owner: no checks that pin a pixel); the pictures "PanelSnapshot (0.35.0 hints)" write panel-0350-hints-*.png beside
// the test program. Time is the pop-up's own clock, faked. Processors and editors on the heap, each group a class of its
// own (MSVC Debug frames).

#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/HintPopup.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"

namespace
{
namespace hints
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::HintPopup;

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

    void putType(SynthAudioProcessor& synth, int section, const juce::String& id, const juce::String& type)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id)))
            synth.getInterfaceModel().setSlotType(0, section, 0, juce::jmax(0, choice->choices.indexOf(type)));
    }

    /** A panel of the look (1 Ice, 0 Fresh): Controls, the Editor on layer A and Keys shown; a VA in G1, a Ladder in P1. */
    std::unique_ptr<Opened> open(int look)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.macrosOpen = true;
        view.playOpen = false;
        view.lidOpen = true;
        view.keysFolded = false;
        view.popupHints = true;
        view.showTab(0);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
            putType(*o->synth, 0, "pA.g1.type", "VA");
            putType(*o->synth, 1, "pA.p1.type", "Ladder");
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    /** A shown knob of the setting `name`, its map name starting with `prefix`; null for none. */
    Knob* knobNamed(PanelEditor& panel, const juce::String& name, const juce::String& prefix = "card.A.")
    {
        auto& board = panel.board();
        for (const auto& e : board.map().all())
            if (auto* k = dynamic_cast<Knob*>(e.component); k != nullptr && e.name.startsWith(prefix) && k->hasSetting() && k->settingName() == name
                                                             && coolsynth::panel::focus::shownWithin(k, &board))
                return k;
        return nullptr;
    }

    /** VA's Unison: on the card, else after its › widens it or opens its full view. */
    Knob* unisonKnob(PanelEditor& panel)
    {
        for (int i = 0; i < 5; ++i)
        {
            if (auto* k = knobNamed(panel, "Unison"))
                return k;
            if (! panel.clickForMcp("card.A.G1.grow").startsWith("Clicked"))
                break;
            panel.frameNow();
        }
        return knobNamed(panel, "Unison");
    }

    /** The shown knob furthest right. */
    Knob* rightmostKnob(PanelEditor& panel)
    {
        auto& board = panel.board();
        Knob* best = nullptr;
        int right = -1;
        for (const auto& e : board.map().all())
            if (auto* k = dynamic_cast<Knob*>(e.component); k != nullptr && k->hasSetting() && coolsynth::panel::focus::shownWithin(k, &board))
                if (const int r = board.getLocalArea(k, k->getLocalBounds()).getRight(); r > right)
                {
                    right = r;
                    best = k;
                }
        return best;
    }

    juce::MouseEvent eventOn(juce::Component& target, bool dragged)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        const auto at = target.getLocalBounds().getCentre().toFloat();
        return juce::MouseEvent(source, at, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, 1, dragged);
    }

    juce::Rectangle<int> areaOf(PanelEditor& panel, juce::Component& c)
    {
        return panel.board().getLocalArea(&c, c.getLocalBounds());
    }

    /** panel-0350-hints-NAME.png (Ice) or -fresh, beside the test program: the hint and its control, twice the size. */
    void savePicture(PanelEditor& panel, juce::Component& control, const juce::String& name, int look, bool whole = false)
    {
        panel.frameNow();
        auto& board = panel.board();
        auto area = board.getLocalBounds();
        if (! whole)
            area = areaOf(panel, control).getUnion(board.hintPopup().getBounds()).expanded(30).getIntersection(board.getLocalBounds());
        const auto image = board.createComponentSnapshot(area, true, whole ? 1.0f : 2.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0350-hints-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
    }

    /** The pop-up's clock, faked: `now` ms, moved by the test. */
    struct Clock
    {
        juce::uint32 now = 100000;
    };
} // namespace hints
} // namespace

using coolsynth::panel::HintPopup;

// ---- When it shows --------------------------------------------------------------------------------------------------

class HintsWhenTests final : public juce::UnitTest
{
public:
    HintsWhenTests() : juce::UnitTest("Release 0.35.0 hints: 500 ms, then at once from control to control, 1 s on nothing", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        timingAlone();
        hints::Clock clock;
        auto o = hints::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& pop = panel.board().hintPopup();
        pop.clock = [&clock] { return clock.now; };
        auto* cutoff = hints::knobNamed(panel, "Cutoff");
        auto* resonance = hints::knobNamed(panel, "Resonance");
        expect(cutoff != nullptr && resonance != nullptr, "the Ladder's Cutoff and Resonance in view");
        if (cutoff != nullptr && resonance != nullptr)
            onThePanel(panel, pop, clock, *cutoff, *resonance);
        pop.clock = nullptr;
    }

private:
    void timingAlone()
    {
        beginTest("The rule alone: 500 ms of rest, a move restarts it, warm from control to control, cold after 1 s on none");
        coolsynth::panel::HintTiming t;
        int a = 0, b = 0;
        t.pointerOn(&a, 1000);
        expect(! t.shows(1499), "not before 500 ms");
        t.pointerMoved(1400);
        expect(! t.shows(1899), "a move on the control starts the rest again");
        expect(t.shows(1900), "500 ms after the last move");
        t.pointerOn(&b, 1950);
        expect(t.shows(1950), "the next control's at once");
        t.pointerOn(nullptr, 2000);
        expect(! t.shows(2500), "none on nothing");
        t.pointerOn(&a, 2999);
        expect(t.shows(2999), "under 1 s on nothing: still at once");
        t.pointerOn(nullptr, 3000);
        expect(! t.shows(4000), "none on nothing");
        t.pointerOn(&b, 4000);
        expect(! t.shows(4000) && ! t.shows(4499), "after 1 s on nothing: 500 ms again");
        expect(t.shows(4500), "then it shows");
    }

    void onThePanel(PanelEditor& panel, HintPopup& pop, hints::Clock& clock, juce::Component& cutoff, juce::Component& resonance)
    {
        beginTest("On the panel: 500 ms on Cutoff, then Resonance at once; 1 s on nothing, then 500 ms again");
        auto& board = panel.board();
        board.pointAtForTesting(&cutoff);
        panel.frameNow();
        expect(! pop.showing(), "not at once");
        clock.now += 499;
        panel.frameNow();
        expect(! pop.showing(), "not at 499 ms");
        clock.now += 1;
        panel.frameNow();
        expect(pop.showing(), "shown at 500 ms");
        expect(pop.card().title == "Cutoff", "Cutoff's hint: " + pop.card().says());
        expect(panel.describeForMcp(true).contains("HINT POP-UP: on, shown"), "read_screen says it shows");
        board.pointAtForTesting(&resonance);
        panel.frameNow();
        expect(pop.showing() && pop.card().title == "Resonance", "Resonance's at once: " + pop.says());
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        expect(! pop.showing(), "gone on nothing");
        clock.now += 900;
        panel.frameNow();
        board.pointAtForTesting(&cutoff);
        panel.frameNow();
        expect(pop.showing(), "under 1 s on nothing: at once");
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        clock.now += 1000;
        panel.frameNow();
        board.pointAtForTesting(&resonance);
        panel.frameNow();
        expect(! pop.showing(), "after 1 s on nothing: not at once");
        clock.now += 500;
        panel.frameNow();
        expect(pop.showing(), "500 ms later");
        board.pointAtForTesting(nullptr);
        panel.frameNow();
    }
};

static HintsWhenTests hintsWhenTests;

// ---- What ends it ---------------------------------------------------------------------------------------------------

class HintsGoneTests final : public juce::UnitTest
{
public:
    HintsGoneTests() : juce::UnitTest("Release 0.35.0 hints: gone on leave, a press, a drag, the wheel, Escape and any key", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        hints::Clock clock;
        auto o = hints::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& pop = panel.board().hintPopup();
        pop.clock = [&clock] { return clock.now; };
        auto* cutoff = hints::knobNamed(panel, "Cutoff");
        auto* resonance = hints::knobNamed(panel, "Resonance");
        expect(cutoff != nullptr && resonance != nullptr, "the Ladder's Cutoff and Resonance in view");
        if (cutoff != nullptr && resonance != nullptr)
            ends(panel, pop, clock, *cutoff, *resonance);
        pop.clock = nullptr;
    }

private:
    /** Shown on `c` again: from the other knob, then back, 500 ms on it. */
    bool showOn(PanelEditor& panel, HintPopup& pop, hints::Clock& clock, juce::Component& c, juce::Component& other)
    {
        auto& board = panel.board();
        board.pointAtForTesting(&other);
        panel.frameNow();
        board.pointAtForTesting(&c);
        panel.frameNow();
        clock.now += 500;
        panel.frameNow();
        return pop.showing();
    }

    void ends(PanelEditor& panel, HintPopup& pop, hints::Clock& clock, juce::Component& cutoff, juce::Component& resonance)
    {
        auto& board = panel.board();
        beginTest("Leave: the pointer off the control");
        expect(showOn(panel, pop, clock, cutoff, resonance), "shown");
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        expect(! pop.showing(), "gone");

        beginTest("A press: gone, and not back while the pointer stays on the control");
        expect(showOn(panel, pop, clock, cutoff, resonance), "shown");
        pop.mouseWatch().mouseDown(hints::eventOn(cutoff, false));
        panel.frameNow();
        expect(! pop.showing(), "gone on the press");
        clock.now += 2000;
        panel.frameNow();
        expect(! pop.showing(), "still gone on the same control");
        board.pointAtForTesting(&resonance);
        panel.frameNow();
        expect(pop.showing(), "the next control's at once");

        beginTest("A drag");
        expect(showOn(panel, pop, clock, cutoff, resonance), "shown");
        pop.mouseWatch().mouseDrag(hints::eventOn(cutoff, true));
        panel.frameNow();
        expect(! pop.showing(), "gone on the drag");

        beginTest("The wheel");
        expect(showOn(panel, pop, clock, cutoff, resonance), "shown");
        pop.mouseWatch().mouseWheelMove(hints::eventOn(cutoff, false), juce::MouseWheelDetails { 0.0f, 0.1f, false, false, false });
        panel.frameNow();
        expect(! pop.showing(), "gone on the wheel");

        beginTest("Escape and any key");
        expect(showOn(panel, pop, clock, cutoff, resonance), "shown");
        (void) panel.keysForMcp({ "Escape" });
        panel.frameNow();
        expect(! pop.showing(), "gone on Escape");
        expect(showOn(panel, pop, clock, cutoff, resonance), "shown again");
        (void) panel.keysForMcp({ "Tab" });
        panel.frameNow();
        expect(! pop.showing(), "gone on Tab");
        expect(showOn(panel, pop, clock, cutoff, resonance), "shown again");
        coolsynth::panel::focus::countKey(); // a key the computer keys play (the editor's keyStateChanged counts it)
        panel.frameNow();
        expect(! pop.showing(), "gone on a played key");
        board.pointAtForTesting(nullptr);
        panel.frameNow();
    }
};

static HintsGoneTests hintsGoneTests;

// ---- Where it shows -------------------------------------------------------------------------------------------------

class HintsWhereTests final : public juce::UnitTest
{
public:
    HintsWhereTests() : juce::UnitTest("Release 0.35.0 hints: never over its control, 8 from every edge", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        rule();
        hints::Clock clock;
        auto o = hints::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& pop = o->panel->board().hintPopup();
        pop.clock = [&clock] { return clock.now; };
        onThePanel(*o->panel, pop, clock);
        pop.clock = nullptr;
    }

private:
    void rule()
    {
        beginTest("The rule: controls all over a panel, the pointer in each, hints of three sizes");
        const juce::Rectangle<float> panel(0.0f, 0.0f, 1280.0f, 994.0f);
        const auto inside = panel.reduced(8.0f);
        int cases = 0, over = 0, outside = 0;
        for (const auto size : { juce::Point<float>(120.0f, 60.0f), juce::Point<float>(240.0f, 110.0f), juce::Point<float>(300.0f, 160.0f) })
            for (float x = 10.0f; x < 1230.0f; x += 61.0f)
                for (float y = 10.0f; y < 940.0f; y += 47.0f)
                {
                    const juce::Rectangle<float> control(x, y, 44.0f, 44.0f);
                    for (const auto pointer : { control.getCentre(), control.getTopLeft() + juce::Point<float>(2.0f, 2.0f), control.getBottomRight() - juce::Point<float>(2.0f, 2.0f) })
                    {
                        const auto hint = coolsynth::panel::placeHint(pointer, control, size, panel);
                        ++cases;
                        // room above or below the control for the hint: never over it
                        const bool room = control.getY() - 6.0f - size.y >= 8.0f || control.getBottom() + 6.0f + size.y <= panel.getBottom() - 8.0f;
                        if (room && hint.intersects(control))
                            ++over;
                        if (! inside.contains(hint))
                            ++outside;
                    }
                }
        expect(over == 0, juce::String(over) + " of " + juce::String(cases) + " over their control");
        expect(outside == 0, juce::String(outside) + " of " + juce::String(cases) + " nearer than 8 to an edge");
    }

    void check(PanelEditor& panel, HintPopup& pop, hints::Clock& clock, juce::Component& c, const juce::String& what)
    {
        auto& board = panel.board();
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        clock.now += 2000;
        board.pointAtForTesting(&c);
        panel.frameNow();
        clock.now += 500;
        panel.frameNow();
        expect(pop.showing(), what + ": shown");
        const auto card = pop.cardArea();
        expect(! card.intersects(hints::areaOf(panel, c).toFloat()), what + ": not over its control");
        expect(board.getLocalBounds().toFloat().reduced(8.0f).contains(card), what + ": 8 from every edge");
    }

    void onThePanel(PanelEditor& panel, HintPopup& pop, hints::Clock& clock)
    {
        beginTest("On the panel: a knob, the rightmost knob, the hint line's \"?\" at the bottom right");
        if (auto* cutoff = hints::knobNamed(panel, "Cutoff"))
            check(panel, pop, clock, *cutoff, "Cutoff");
        if (auto* right = hints::rightmostKnob(panel))
            check(panel, pop, clock, *right, "the rightmost knob");
        if (auto* q = panel.board().map().find("hint.popups"))
            check(panel, pop, clock, *q, "the \"?\"");
        panel.board().pointAtForTesting(nullptr);
        panel.frameNow();
    }
};

static HintsWhereTests hintsWhereTests;

// ---- The switch -----------------------------------------------------------------------------------------------------

class HintsSwitchTests final : public juce::UnitTest
{
public:
    HintsSwitchTests() : juce::UnitTest("Release 0.35.0 hints: the hint line's \"?\" switches them, kept on this computer, on at first", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        kept();
        hints::Clock clock;
        auto o = hints::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& pop = o->panel->board().hintPopup();
        pop.clock = [&clock] { return clock.now; };
        switched(*o->panel, *o->synth, pop, clock);
        pop.clock = nullptr;
    }

private:
    void kept()
    {
        beginTest("Kept in this computer's options; on with none kept");
        coolsynth::ui::ViewState fresh;
        expect(fresh.popupHints, "on by default");
        const auto file = juce::File::createTempFile(".settings");
        {
            juce::PropertiesFile::Options how;
            juce::PropertiesFile options(file, how);
            coolsynth::ui::ViewState none;
            none.popupHints = false;
            coolsynth::ui::restoreViewState(none, options);
            expect(none.popupHints, "nothing kept: on");
            coolsynth::ui::ViewState off;
            off.popupHints = false;
            coolsynth::ui::storeViewState(off, options);
            coolsynth::ui::ViewState back;
            coolsynth::ui::restoreViewState(back, options);
            expect(! back.popupHints, "off kept");
        }
        file.deleteFile();
    }

    void switched(PanelEditor& panel, SynthAudioProcessor& synth, HintPopup& pop, hints::Clock& clock)
    {
        beginTest("Off: no pop-ups, the line as before; on again: they come");
        auto& board = panel.board();
        auto* cutoff = hints::knobNamed(panel, "Cutoff");
        expect(cutoff != nullptr, "Cutoff in view");
        if (cutoff == nullptr)
            return;
        expect(panel.describeForMcp(true).contains("hint.popups: switch, on"), "the \"?\" by name, on");
        expect(panel.clickForMcp("hint.popups").startsWith("Clicked"), "the \"?\" clicked by name");
        panel.frameNow();
        expect(! synth.getViewState().popupHints, "off");
        expect(panel.describeForMcp(true).contains("hint.popups: switch, off"), "read_screen: off");
        board.pointAtForTesting(cutoff);
        panel.frameNow();
        clock.now += 3000;
        panel.frameNow();
        expect(! pop.showing(), "no pop-up while off");
        expect(board.hintLine().says().contains("Cutoff"), "the hint line says it still: " + board.hintLine().says());
        expect(panel.clickForMcp("hint.popups").startsWith("Clicked"), "clicked again");
        panel.frameNow();
        expect(synth.getViewState().popupHints, "on");
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        clock.now += 2000;
        board.pointAtForTesting(cutoff);
        panel.frameNow();
        clock.now += 500;
        panel.frameNow();
        expect(pop.showing(), "a pop-up again");
        expect(panel.describeForMcp(true).contains("hint.popup: pop-up hint, shown"), "the pop-up by name in read_screen");
        board.pointAtForTesting(nullptr);
        panel.frameNow();
    }
};

static HintsSwitchTests hintsSwitchTests;

// ---- Pictures -------------------------------------------------------------------------------------------------------

class HintsSnapshotTests final : public juce::UnitTest
{
public:
    HintsSnapshotTests() : juce::UnitTest("PanelSnapshot (0.35.0 hints)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        for (const int look : { 1, 0 })
        {
            hints::Clock clock;
            auto o = hints::open(look);
            expect(o->panel != nullptr);
            if (o->panel == nullptr)
                return;
            auto& pop = o->panel->board().hintPopup();
            pop.clock = [&clock] { return clock.now; };
            shoot(*o->panel, pop, clock, look);
            pop.clock = nullptr;
        }
    }

private:
    bool showOn(PanelEditor& panel, HintPopup& pop, hints::Clock& clock, juce::Component& c)
    {
        auto& board = panel.board();
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        clock.now += 2000;
        panel.frameNow();
        board.pointAtForTesting(&c);
        panel.frameNow();
        clock.now += 500;
        panel.frameNow();
        return pop.showing();
    }

    void shoot(PanelEditor& panel, HintPopup& pop, hints::Clock& clock, int look)
    {
        beginTest(juce::String("The hints in ") + (look == 1 ? "Ice" : "Fresh"));
        auto& board = panel.board();
        if (auto* cutoff = hints::knobNamed(panel, "Cutoff"); cutoff != nullptr && showOn(panel, pop, clock, *cutoff))
        {
            expect(pop.card().picture == coolsynth::panel::HintCard::Picture::none, "no picture on Cutoff");
            hints::savePicture(panel, *cutoff, "knob", look);
            if (look == 1)
                hints::savePicture(panel, *cutoff, "knob-whole", look, true);
        }
        else
            expect(false, "Cutoff's hint");
        if (look != 1)
            return;
        if (auto* mode = hints::knobNamed(panel, "Mode", "card.A.P1"); mode != nullptr && showOn(panel, pop, clock, *mode))
        {
            expect(pop.card().picture == coolsynth::panel::HintCard::Picture::mode, "the Ladder's Mode with its picture");
            hints::savePicture(panel, *mode, "mode", look);
        }
        else
            expect(false, "Mode's hint");
        if (auto* right = hints::rightmostKnob(panel); right != nullptr && showOn(panel, pop, clock, *right))
            hints::savePicture(panel, *right, "edge-right", look);
        if (auto* q = board.map().find("hint.popups"); q != nullptr && showOn(panel, pop, clock, *q))
            hints::savePicture(panel, *q, "edge-corner", look);
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        // the hint line's right end, the "?" on and off
        auto& line = board.hintLine();
        const auto whole = hints::areaOf(panel, line);
        const auto lineArea = whole.withLeft(whole.getX() + juce::roundToInt(coolsynth::panel::HintLine::lineEnd) - 420).withRight(board.getWidth());
        for (const bool on : { true, false })
        {
            if (on != panel.describeForMcp(true).contains("hint.popups: switch, on"))
                (void) panel.clickForMcp("hint.popups");
            panel.frameNow();
            const auto image = board.createComponentSnapshot(lineArea, true, 2.0f);
            const auto file = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory()
                                  .getChildFile(juce::String("panel-0350-hints-line-") + (on ? "on" : "off") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
        }
        (void) panel.clickForMcp("hint.popups"); // back on
        panel.frameNow();
        if (auto* unison = hints::unisonKnob(panel); unison != nullptr && showOn(panel, pop, clock, *unison))
        {
            expect(pop.card().picture == coolsynth::panel::HintCard::Picture::unison, "Unison with its picture: " + pop.card().says());
            hints::savePicture(panel, *unison, "unison", look);
        }
        else
            expect(false, "Unison's hint");
        board.pointAtForTesting(nullptr);
        panel.frameNow();
    }
};

static HintsSnapshotTests hintsSnapshotTests;
