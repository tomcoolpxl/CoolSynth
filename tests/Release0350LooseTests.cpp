// 0.35.0, the loose ends (the drawing docs/design/mockups/loose-ends-2026-12-23): a card dragged along its lane moves
// there (the insertion line, Escape, a source's Combine with it, the first source's Combine Off, one undo step); every
// card opens a big screen; the Matrix's Scaled by column in two columns; the app's window that grows past the screen's
// foot moves up in the same step. Behaviour and real faults only (the owner: no checks that pin a pixel); the pictures
// "PanelSnapshot (0.35.0 loose)" write panel-0350-loose-*.png beside the test program. Processors and editors on the
// heap, each group a class of its own (MSVC Debug frames).

#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

#if JUCE_WINDOWS
namespace juce::detail
{
    bool dispatchNextMessageOnSystemQueue(bool returnIfNoPendingMessages); // juce_Messaging_windows.cpp
}
#endif

namespace
{
namespace loose
{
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

    /** A panel of the look (1 Ice, 0 Fresh) on `sound`: Controls, the Editor and Keys shown (the lid as `lid`), layer A. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Saw", bool lid = true, int windowPercent = 0)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.macrosOpen = true;
        view.playOpen = false;
        view.lidOpen = lid;
        view.keysFolded = false;
        view.showTab(0);
        if (windowPercent > 0)
            o->synth->chooseWindowSize(windowPercent);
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

    juce::RangedAudioParameter* parameter(SynthAudioProcessor& synth, const juce::String& id)
    {
        return dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id));
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = parameter(synth, id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = parameter(synth, id))
            return p->convertFrom0to1(p->getValue());
        return -1000.0f;
    }

    juce::String typeOf(SynthAudioProcessor& synth, const juce::String& typeId)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId)))
            return choice->getCurrentChoiceName();
        return {};
    }

    /** A slot set by type name (empty: emptied); the master's are layer 0, section 3, slots 6 to 11. */
    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    juce::String readOf(PanelEditor& panel, const juce::String& name)
    {
        for (auto line : juce::StringArray::fromLines(panel.describeForMcp(true)))
            if ((line = line.trimStart()).startsWith(name + ": "))
                return line.fromFirstOccurrenceOf(": ", false, false);
        return {};
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    bool shown(PanelEditor& panel, const juce::String& name)
    {
        auto& board = panel.board();
        return shownOn(board.map().find(name), &board);
    }

    /** The three sources of layer A by type. */
    void sources(SynthAudioProcessor& synth, const juce::StringArray& types)
    {
        for (int i = 0; i < 3; ++i)
            put(synth, 0, 0, i, types[i]);
    }

    /** panel-0350-loose-NAME.png (Ice) or panel-0350-loose-NAME-fresh.png beside the test program. */
    void savePicture(PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0350-loose-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
    }

    /** The open Matrix list in two columns: the first factory sound whose list takes them. False when none does. */
    bool matrixInTwoColumns(Opened& o)
    {
        auto& panel = *o.panel;
        (void) panel.clickForMcp("tab.matrix");
        (void) panel.clickForMcp("matrix.list");
        panel.frameNow();
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            o.synth->setCurrentProgram(i);
            panel.frameNow();
            panel.frameNow();
            if (panel.board().matrix().inTwoColumns() && ! panel.board().matrix().lines().empty())
                return true;
        }
        return false;
    }
} // namespace loose
} // namespace

// ---- A card dragged along its lane moves there -----------------------------------------------------------------------

class LooseReorderTests final : public juce::UnitTest
{
public:
    LooseReorderTests() : juce::UnitTest("Release 0.35.0 loose: a card dragged along its lane moves there, one undo step", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = loose::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        loose::sources(synth, { "VA", "Noise", "FM4" });
        loose::setPlain(synth, "pA.g1.combine", 0.0f);
        loose::setPlain(synth, "pA.g2.combine", 1.0f);
        loose::setPlain(synth, "pA.g2.amount", 0.3f);
        loose::setPlain(synth, "pA.g2.level", 0.25f);
        loose::setPlain(synth, "pA.g3.combine", 2.0f);
        panel.frameNow();
        expect(loose::typeOf(synth, "pA.g3.type") == "FM4", "FM4 in source 3: " + loose::typeOf(synth, "pA.g3.type"));
        inTheAir(panel, synth);
        dropped(panel, synth);
        ontoAPlace(panel, synth);
        wiring(panel, synth);
    }

private:
    /** Layer A's matrix rows ending in `destination` ("G2 Level") with `amount`. */
    static int routesTo(SynthAudioProcessor& synth, const juce::String& destination, float amount)
    {
        namespace pv = coolsynth::parameters::v3;
        const int dst = pv::modDestinationCodes().indexOf(destination);
        int found = 0;
        for (int i = 1; i <= coolsynth::synth::v3::matrixSlotCount; ++i)
            if (juce::roundToInt(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "dst"))) == dst
                && std::abs(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "amount")) - amount) < 1.0e-3f)
                ++found;
        return found;
    }

    void wiring(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("A move keeps the wiring: a route on G2's Level follows its module to place 1, one undo step puts it back");
        namespace pv = coolsynth::parameters::v3;
        const auto moved = loose::typeOf(synth, "pA.g2.type");
        int free = -1;
        for (int i = 1; i <= coolsynth::synth::v3::matrixSlotCount && free < 0; ++i)
            if (juce::roundToInt(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "src"))) == 0
                && juce::roundToInt(loose::plainOf(synth, pv::matrixParameterId(pv::Part::a, i, "dst"))) == 0)
                free = i;
        expect(free > 0, "a free matrix row");
        if (free < 0)
            return;
        synth.performUndoableEdit("Add modulation", [&]
        {
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, free, "src"), 12.0f); // LFO 1
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, free, "dst"), static_cast<float>(pv::modDestinationCodes().indexOf("G2 Level")));
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, free, "amount"), 0.45f);
        });
        panel.frameNow();
        expectEquals(routesTo(synth, "G2 Level", 0.45f), 1, "the route on G2's Level");
        const auto said = panel.dragForMcp("card.A.G2.drag", "card.A.G1.before", true);
        expect(said.startsWith("Dragged"), said);
        panel.frameNow();
        expectEquals(loose::typeOf(synth, "pA.g1.type"), moved, "the module in place 1");
        expectEquals(routesTo(synth, "G1 Level", 0.45f), 1, "its route followed it to G1's Level");
        expectEquals(routesTo(synth, "G2 Level", 0.45f), 0, "none left on G2's Level");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(loose::typeOf(synth, "pA.g2.type"), moved);
        expectEquals(routesTo(synth, "G2 Level", 0.45f), 1, "the route back on G2's Level");
    }

    void inTheAir(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("In the air: the card lifted, the insertion line named; Escape puts it back, nothing moved");
        const auto air = panel.dragForMcp("card.A.G3.drag", "card.A.G1.before", false);
        expect(air.startsWith("In the air"), air);
        expect(air.contains("insertion line before VA"), "the gap named: " + air);
        expect(loose::shown(panel, "drag.insert"), "drag.insert shown");
        expect(loose::readOf(panel, "drag.insert").contains("place 1"), "drag.insert: " + loose::readOf(panel, "drag.insert"));
        expect(panel.clickForMcp("escape").isNotEmpty());
        panel.frameNow();
        expect(! panel.board().rack().dragOn(), "Escape ended the drag");
        expect(! loose::shown(panel, "drag.insert"), "the line gone");
        expect(loose::typeOf(synth, "pA.g1.type") == "VA" && loose::typeOf(synth, "pA.g2.type") == "Noise" && loose::typeOf(synth, "pA.g3.type") == "FM4",
               "the order as it was");
    }

    void dropped(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Let go before the first: the order after, Combine with its source, the first Combine Off, one undo step");
        const auto said = panel.dragForMcp("card.A.G3.drag", "card.A.G1.before", true);
        expect(said.startsWith("Dragged"), said);
        panel.frameNow();
        expectEquals(loose::typeOf(synth, "pA.g1.type"), juce::String("FM4"));
        expectEquals(loose::typeOf(synth, "pA.g2.type"), juce::String("VA"));
        expectEquals(loose::typeOf(synth, "pA.g3.type"), juce::String("Noise"));
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g1.combine")), 0, "the first source's Combine Off");
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g3.combine")), 1, "Noise's Combine went with it");
        expectWithinAbsoluteError(loose::plainOf(synth, "pA.g3.amount"), 0.3f, 1.0e-3f, "and its Amount");
        expectWithinAbsoluteError(loose::plainOf(synth, "pA.g3.level"), 0.25f, 1.0e-3f, "and its Level");
        expect(synth.undo(), "one undo step");
        panel.frameNow();
        expectEquals(loose::typeOf(synth, "pA.g1.type"), juce::String("VA"));
        expectEquals(loose::typeOf(synth, "pA.g2.type"), juce::String("Noise"));
        expectEquals(loose::typeOf(synth, "pA.g3.type"), juce::String("FM4"));
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g3.combine")), 2, "FM4's Combine back");
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g2.combine")), 1, "Noise's back");
    }

    void ontoAPlace(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Onto a card of the lane: it takes that place, the cards between one along; another lane moves nothing");
        const auto said = panel.dragForMcp("card.A.G1.drag", "card.A.G3", true);
        expect(said.startsWith("Dragged"), said);
        panel.frameNow();
        expectEquals(loose::typeOf(synth, "pA.g1.type"), juce::String("Noise"));
        expectEquals(loose::typeOf(synth, "pA.g2.type"), juce::String("FM4"));
        expectEquals(loose::typeOf(synth, "pA.g3.type"), juce::String("VA"));
        expectEquals(juce::roundToInt(loose::plainOf(synth, "pA.g1.combine")), 0, "the new first source's Combine Off");
        const auto refused = panel.dragForMcp("card.A.G1.drag", "card.A.P1", true);
        panel.frameNow();
        expectEquals(loose::typeOf(synth, "pA.g1.type"), juce::String("Noise"), "nothing moved: " + refused);
        expect(! panel.board().rack().dragOn(), "no drag left on");
    }
};

static LooseReorderTests looseReorderTests;

// ---- Every card opens a big screen ----------------------------------------------------------------------------------

class LooseBigScreenTests final : public juce::UnitTest
{
public:
    LooseBigScreenTests() : juce::UnitTest("Release 0.35.0 loose: every card type opens a big screen", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = loose::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        beginTest("Each source, filter, effect and master effect: the big screen, its picture large, its knobs under captions");
        // section, layer, slot, the card's name
        struct Lane
        {
            int section, layer, slot;
            const char* card;
        };
        for (const auto& lane : { Lane { 0, 0, 0, "card.A.G1" }, Lane { 1, 0, 0, "card.A.P1" }, Lane { 3, 0, 0, "card.A.I1" }, Lane { 3, 0, 6, "card.M.F1" } })
            everyType(*o, lane.section, lane.layer, lane.slot, lane.card);
        beginTest("The cards with their own big screen keep it: Amp EG's and a Ladder's picture edits");
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        loose::put(*o->synth, 0, 1, 0, "Ladder");
        panel.frameNow();
        for (const auto* card : { "card.A.AMPEG", "card.A.P1" })
        {
            expect(rack.openFullView(card), juce::String(card) + " opens");
            panel.frameNow();
            expect(rack.unfolded().isBig() && rack.unfolded().bigEditor() != nullptr, juce::String(card) + ": its own editor on the picture");
            rack.fold();
            panel.frameNow();
        }
    }

private:
    void everyType(loose::Opened& o, int section, int layer, int slot, const juce::String& card)
    {
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& rack = panel.board().rack();
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
        {
            expect(false, card + ": no slot");
            return;
        }
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId));
        if (type == nullptr)
        {
            expect(false, card + ": no type");
            return;
        }
        int opened = 0;
        for (int t = 1; t < type->choices.size(); ++t)
        {
            model.setSlotType(layer, section, slot, t);
            panel.frameNow();
            const auto name = type->choices[t];
            if (! loose::shown(panel, card))
            {
                expect(false, card + " with " + name + ": not shown");
                continue;
            }
            const bool open = rack.openFullView(card);
            panel.frameNow();
            expect(open && rack.unfolded().isBig(), card + " with " + name + ": a big screen");
            expect(loose::shown(panel, card + ".opened.picture"), card + " with " + name + ": its picture");
            if (loose::shown(panel, card + ".opened.knob.1"))
                expect(loose::shown(panel, card + ".opened.group.1"), card + " with " + name + ": its knobs under a caption");
            opened += open ? 1 : 0;
            rack.fold();
            panel.frameNow();
        }
        logMessage(card + ": " + juce::String(opened) + " of " + juce::String(type->choices.size() - 1) + " types opened a big screen");
        model.setSlotType(layer, section, slot, 0);
        panel.frameNow();
    }
};

static LooseBigScreenTests looseBigScreenTests;

// ---- The Matrix's Scaled by column in two columns -------------------------------------------------------------------

class LooseScaledByTests final : public juce::UnitTest
{
public:
    LooseScaledByTests() : juce::UnitTest("Release 0.35.0 loose: the Matrix's two columns show and change a route's Scaled by", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = loose::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        beginTest("A half row's Scaled by: shown, the route's scaler named, a click changes it");
        if (! loose::matrixInTwoColumns(*o))
        {
            expect(false, "no factory sound's Matrix list in two columns");
            return;
        }
        const auto set = panel.clickForMcp("matrix.row.1.via", {}, "Vibrato");
        expect(set.startsWith("Clicked matrix.row.1.via to Vibrato"), set);
        panel.frameNow();
        expect(loose::shown(panel, "matrix.row.1.via"), "the Scaled by cell shown");
        if (auto* via = panel.board().map().find("matrix.row.1.via"))
        {
            bool self = false, children = false;
            via->getInterceptsMouseClicks(self, children);
            expect(self, "and clickable in a half row");
        }
        expect(loose::readOf(panel, "matrix.row.1.via").contains("Vibrato"), "it names the scaler: " + loose::readOf(panel, "matrix.row.1.via"));
        expect(panel.clickForMcp("matrix.row.1.via", {}, "Off").startsWith("Clicked"));
        panel.frameNow();
        expect(loose::readOf(panel, "matrix.row.1.via").contains("nothing"), "none: " + loose::readOf(panel, "matrix.row.1.via"));
    }
};

static LooseScaledByTests looseScaledByTests;

// ---- The app's window grows and moves up in one step ----------------------------------------------------------------

#if JUCE_WINDOWS
class LooseWindowTests final : public juce::UnitTest
{
public:
    LooseWindowTests() : juce::UnitTest("Release 0.35.0 loose: the app's window grown past the screen's foot moves up in the same step", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        const auto* main = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        if (main == nullptr || main->userBounds.getWidth() * main->scale < 1920.0 || main->userBounds.getHeight() * main->scale < 1000.0)
        {
            logMessage("this computer's main screen is under 1920 x 1000 pixels: the window check is not run here");
            expect(true);
            return;
        }
        const auto screenWas = PanelEditor::screenForEveryEditorForTesting;
        PanelEditor::screenForEveryEditorForTesting.reset();
        PanelEditor::appForTesting = true;
        oneStep(main->userBounds.toNearestInt());
        PanelEditor::appForTesting = false;
        PanelEditor::screenForEveryEditorForTesting = screenWas;
    }

private:
    /** A window built as JUCE's standalone window builds its own (as WindowFoldTests' AppLikeWindow, from
        juce_StandaloneFilterWindow.h): the content that sizes itself to the editor and hands the editor its size, the
        decorator constrainer that asks the editor's. On the desktop, never made visible. */
    class AppLikeWindow final : public juce::DocumentWindow
    {
    public:
        class Content final : public juce::Component, private juce::ComponentListener
        {
        public:
            Content(AppLikeWindow& w, juce::AudioProcessorEditor& e) : owner(w), editor(e)
            {
                editor.addComponentListener(this);
                handleMovedOrResized();
                addAndMakeVisible(editor);
            }
            ~Content() override
            {
                editor.removeComponentListener(this);
                removeChildComponent(&editor);
            }
            void resized() override
            {
                auto r = getLocalBounds();
                const auto newPos = r.getTopLeft().toFloat().transformedBy(editor.getTransform().inverted());
                if (preventResizingEditor)
                    editor.setTopLeftPosition(newPos.roundToInt());
                else
                    editor.setBoundsConstrained(editor.getLocalArea(this, r.toFloat()).withPosition(newPos).toNearestInt());
            }
            juce::ComponentBoundsConstrainer* getEditorConstrainer() const { return editor.getConstrainer(); }
            juce::BorderSize<int> computeBorder() const
            {
                juce::BorderSize<int> native;
                if (auto* peer = owner.getPeer())
                    if (const auto frame = peer->getFrameSizeIfPresent())
                        native = *frame;
                return native.addedTo(owner.getContentComponentBorder());
            }

        private:
            void handleMovedOrResized()
            {
                const juce::ScopedValueSetter<bool> scope(preventResizingEditor, true);
                const auto rect = getLocalArea(&editor, editor.getLocalBounds());
                setSize(rect.getWidth(), rect.getHeight());
            }
            void componentMovedOrResized(juce::Component&, bool, bool) override { handleMovedOrResized(); }

            AppLikeWindow& owner;
            juce::AudioProcessorEditor& editor;
            bool preventResizingEditor = false;
        };

        class DecoratorConstrainer final : public juce::BorderedComponentBoundsConstrainer
        {
        public:
            juce::ComponentBoundsConstrainer* getWrappedConstrainer() const override { return content != nullptr ? content->getEditorConstrainer() : nullptr; }
            juce::BorderSize<int> getAdditionalBorder() const override { return content != nullptr ? content->computeBorder() : juce::BorderSize<int>{}; }
            Content* content = nullptr;
        };

        explicit AppLikeWindow(juce::AudioProcessorEditor& editor)
            : juce::DocumentWindow("CoolSynth", juce::Colours::black, juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, true)
        {
            setConstrainer(&decorator);
            setTitleBarButtonsRequired(juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, false);
            auto* content = new Content(*this, editor);
            decorator.content = content;
            setContentOwned(content, true);
            if (const auto* main = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            {
                const auto area = main->userBounds.toNearestInt();
                setBoundsConstrained(getBounds().withPosition(area.getCentreX() - getWidth() / 2, area.getCentreY() - getHeight() / 2));
            }
            setResizable(editor.isResizable(), false);
        }
        ~AppLikeWindow() override { clearContentComponent(); }
        void closeButtonPressed() override {}

        DecoratorConstrainer decorator;
    };

    /** Moves of a window, recorded as they happen. */
    struct Watch final : private juce::ComponentListener
    {
        explicit Watch(juce::Component& c) : window(c) { window.addComponentListener(this); }
        ~Watch() override { window.removeComponentListener(this); }
        void componentMovedOrResized(juce::Component&, bool moved, bool) override
        {
            if (moved)
                tops.push_back(window.getY());
        }
        juce::Component& window;
        std::vector<int> tops;
    };

    static void settle()
    {
        for (int ran = 0; ran < 400 && juce::detail::dispatchNextMessageOnSystemQueue(true); ++ran)
        {
        }
    }

    void oneStep(juce::Rectangle<int> work)
    {
        auto o = loose::open(1, "Basic Saw", false, 100); // the lid closed: the window grows when it opens
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        // a window as the app's, on the desktop but never shown
        auto window = std::make_unique<AppLikeWindow>(*o->editor);
        settle();
        panel.frameNow();
        settle();
        // its foot 8 over the work area's
        window->setTopLeftPosition(work.getX() + 40, juce::jmax(work.getY(), work.getBottom() - window->getHeight() - 8));
        settle();
        const int topBefore = window->getY(), heightBefore = window->getHeight();
        logMessage("before: the window " + window->getBounds().toString() + ", its border " + juce::String(window->getContentComponentBorder().getTopAndBottom())
                   + ", the editor " + panel.getBounds().toString() + ", the kept scale " + juce::String(o->synth->keptEditorScale(), 3) + ", the global scale "
                   + juce::String(juce::Desktop::getInstance().getGlobalScaleFactor(), 3) + ", the window on the desktop " + juce::String(window->isOnDesktop() ? "yes" : "no")
                   + ", its peer's scale " + juce::String(window->getPeer() != nullptr ? window->getPeer()->getPlatformScaleFactor() : 0.0, 3));
        const int movesBefore = panel.oneStepMovesForTesting;
        beginTest("The lid opened: the window grows, its foot kept in the work area, moved up once in the same step, no later move");
        Watch watch(*window);
        (void) panel.clickForMcp("lid");
        panel.frameNow();
        const int topAfter = window->getY(), bottomAfter = window->getBottom();
        settle();
        panel.frameNow();
        settle();
        logMessage("the window " + juce::String(heightBefore) + " high at " + juce::String(topBefore) + ", then " + juce::String(window->getHeight()) + " high at "
                   + juce::String(topAfter) + " (settled at " + juce::String(window->getY()) + "); the work area " + work.toString() + "; moves seen "
                   + juce::String(static_cast<int>(watch.tops.size())));
        expect(window->getHeight() > heightBefore, "the window grew");
        expect(panel.oneStepMovesForTesting > movesBefore, "moved up in the step that grew it");
        expect(bottomAfter <= work.getBottom(), "its foot in the work area at once (" + juce::String(bottomAfter) + ")");
        expect(topAfter < topBefore, "moved up");
        expectEquals(window->getY(), topAfter, "no later move");
        expect(watch.tops.size() == 1, "one move (" + juce::String(static_cast<int>(watch.tops.size())) + ")");
        window = nullptr; // the window lets the editor go before the editor goes
    }
};

static LooseWindowTests looseWindowTests;
#endif

// ---- Every modulator opens a big screen -----------------------------------------------------------------------------

class LooseModulatorScreenTests final : public juce::UnitTest
{
public:
    LooseModulatorScreenTests() : juce::UnitTest("Release 0.35.0 loose: every modulator kind opens a big screen", "Interface") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = loose::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        beginTest("Each modulator with settings: its ›, a big screen with its picture; the LFOs' and Step Seq's own screens kept");
        using Kind = coolsynth::panel::sources::Kind;
        namespace pv = coolsynth::parameters::v3;
        auto& synth = *o->synth;
        std::set<int> kindsOpened;
        juce::StringArray opened, none;
        for (const auto& source : coolsynth::panel::sources::all())
        {
            if (source.key == "env1" || source.key == "env2") // on the Amp Env and Filter Env cards, their own big screens
                continue;
            // in use, so its tile shows and the settings card takes it (a tile not in use is not chosen)
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, 16, "src"), static_cast<float>(source.id));
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, 16, "dst"), static_cast<float>(pv::modDestinationCodes().indexOf("G1 Level")));
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, 16, "amount"), 0.1f);
            panel.frameNow();
            rack.fold();
            rack.chooseSource(source.key);
            panel.frameNow();
            expect(loose::readOf(panel, "modrow").contains(source.name), source.key + " chosen: " + loose::readOf(panel, "modrow"));
            if (source.kind == Kind::lfo || source.kind == Kind::globalLfo)
            {
                expect(! loose::shown(panel, "modrow.open"), source.key + ": its picture opens its editor, no ›");
                continue;
            }
            if (source.kind == Kind::step)
            {
                expect(loose::shown(panel, "modrow.step.open") && ! loose::shown(panel, "modrow.open"), "the Step Seq keeps its own ›");
                continue;
            }
            if (! loose::shown(panel, "modrow.open"))
            {
                none.add(source.key);
                continue;
            }
            const auto said = panel.clickForMcp("modrow.open");
            panel.frameNow();
            const bool big = rack.unfolded().isBig() && loose::shown(panel, "modrow.big.opened.picture") && ! rack.unfolded().knobs().empty();
            expect(big, source.key + ": a big screen with its picture and knobs (" + said + ")");
            if (big)
            {
                opened.add(source.key);
                kindsOpened.insert(static_cast<int>(source.kind));
            }
        }
        rack.fold();
        logMessage("opened: " + opened.joinIntoString(", ") + "; no settings, no ›: " + none.joinIntoString(", "));
        for (const auto kind : { Kind::envelope, Kind::globalEnvelope, Kind::chaos, Kind::follower, Kind::level })
            expect(kindsOpened.count(static_cast<int>(kind)) == 1, "kind " + juce::String(static_cast<int>(kind)) + " opens a big screen");
    }
};

static LooseModulatorScreenTests looseModulatorScreenTests;

// ---- The pictures ---------------------------------------------------------------------------------------------------

class LooseSnapshotTests final : public juce::UnitTest
{
public:
    LooseSnapshotTests() : juce::UnitTest("PanelSnapshot (0.35.0 loose): the drag, the Matrix's Scaled by, big screens", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = loose::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& rack = panel.board().rack();
        beginTest("A drag with its insertion line");
        loose::sources(synth, { "VA", "Noise", "FM4" });
        panel.frameNow();
        expect(panel.dragForMcp("card.A.G3.drag", "card.A.G1.after", false).startsWith("In the air"));
        loose::savePicture(panel, "drag", 1);
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        beginTest("Big screens: FM4, the effect with the most knobs, Crusher");
        bigScreen(panel, "card.A.G3", "fm4");
        int most = 0, mostType = 1;
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(3, 0);
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots.front().typeId)))
        {
            for (int t = 1; t < type->choices.size(); ++t)
            {
                model.setSlotType(0, 3, 0, t);
                panel.frameNow();
                if (rack.openFullView("card.A.I1"))
                {
                    panel.frameNow();
                    if (const int n = static_cast<int>(rack.unfolded().knobs().size()); n > most)
                    {
                        most = n;
                        mostType = t;
                    }
                    rack.fold();
                    panel.frameNow();
                }
            }
            model.setSlotType(0, 3, 0, mostType);
            panel.frameNow();
            logMessage("the effect with the most knobs: " + type->choices[mostType] + ", " + juce::String(most));
            bigScreen(panel, "card.A.I1", "effect");
        }
        loose::put(synth, 0, 1, 0, "Crusher");
        panel.frameNow();
        bigScreen(panel, "card.A.P1", "crusher");
        beginTest("A modulator's big screen: Env 3");
        {
            namespace pv = coolsynth::parameters::v3;
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, 24, "src"), static_cast<float>(coolsynth::panel::sources::find("env3")->id));
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, 24, "dst"), static_cast<float>(pv::modDestinationCodes().indexOf("G1 Level")));
            loose::setPlain(synth, pv::matrixParameterId(pv::Part::a, 24, "amount"), 0.3f);
            loose::setPlain(synth, pv::envelopeParameterId(pv::Part::a, 3, "attack"), 0.2f);
            loose::setPlain(synth, pv::envelopeParameterId(pv::Part::a, 3, "sustain"), 0.5f);
            panel.frameNow();
        }
        rack.chooseSource("env3");
        panel.frameNow();
        expect(panel.clickForMcp("modrow.open").startsWith("Clicked"), "modrow.open");
        panel.frameNow();
        loose::savePicture(panel, "big-env3", 1);
        rack.fold();
        panel.frameNow();
        beginTest("The Matrix's two columns with Scaled by, Ice and Fresh");
        for (const int look : { 1, 0 })
        {
            auto m = loose::open(look);
            if (m->panel == nullptr || ! loose::matrixInTwoColumns(*m))
            {
                expect(false, "the Matrix in two columns");
                continue;
            }
            (void) m->panel->clickForMcp("matrix.row.1.via", {}, "Vibrato");
            loose::savePicture(*m->panel, "matrix", look);
        }
    }

private:
    void bigScreen(PanelEditor& panel, const juce::String& card, const juce::String& name)
    {
        auto& rack = panel.board().rack();
        expect(rack.openFullView(card), card + " opens");
        panel.frameNow();
        loose::savePicture(panel, "big-" + name, 1);
        rack.fold();
        panel.frameNow();
    }
};

static LooseSnapshotTests looseSnapshotTests;
