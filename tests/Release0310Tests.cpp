// 0.31.0 (D640, D641): the arp's Layers A, B and A+B; the designer's ten points of 21 December. An older project's arp
// switches, Chord Off and EG Target convert; a click on an open card's picture folds it; the on-screen keys C0 to A6.
// Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

#if JUCE_MSVC
 #define R310_TEST_APART __declspec(noinline)
#else
 #define R310_TEST_APART
#endif

namespace
{
namespace r310
{
    namespace ids = coolsynth::parameters::ids;
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::panel::Board;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id)))
            return p->convertFrom0to1(p->getValue());
        return -1.0f;
    }

    juce::String textOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            return p->getCurrentValueAsText();
        return "<none>";
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A panel of the look (1 Ice, 0 Fresh): Controls, Play, the Editor and Keys shown, layer A's tab, Basic Saw. */
    std::unique_ptr<Opened> open(int look)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        auto& view = o->synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        view.modulatorRowFolded = false;
        view.macrosOpen = true;
        view.playOpen = true;
        view.lidOpen = true;
        view.keysFolded = false;
        view.showTab(0);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            o->panel->board().setSkin(look, true);
            (void) o->panel->clickForMcp("tab.layerA");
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

    juce::String said(juce::Rectangle<int> r) { return juce::String(r.getX()) + ", " + juce::String(r.getY()) + ", " + juce::String(r.getWidth()) + " by " + juce::String(r.getHeight()); }

    /** A name's line of read_screen, without its name. */
    juce::String readOf(PanelEditor& panel, const juce::String& name)
    {
        for (auto line : juce::StringArray::fromLines(panel.describeForMcp(true)))
            if ((line = line.trimStart()).startsWith(name + ": "))
                return line.fromFirstOccurrenceOf(": ", false, false);
        return {};
    }

    juce::MouseEvent mouseOn(juce::Component& c, juce::Point<float> p)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, {}, juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p, now, 1, false);
    }

    /** A 0.30.0 project: Basic Saw's state with the two old arp switches, the chord's type counted with Off first and
        EG Target counted Cutoff, Pitch, Pitch 2, Cutoff + Pitch, Cutoff + Pitch 2; formatVersion 30. */
    juce::MemoryBlock oldProject(bool arpA, bool arpB, int chordTypeSaved, int targetA, int targetB)
    {
        auto maker = std::make_unique<SynthAudioProcessor>();
        maker->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        juce::MemoryBlock block;
        maker->getStateInformation(block);
        auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        if (root == nullptr)
            return block;
        root->setAttribute("formatVersion", 30);
        if (auto* parameters = root->getChildByName(maker->getParameterStateTypeName()))
        {
            std::vector<juce::XmlElement*> gone;
            for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                if (const auto id = child->getStringAttribute("id"); id == ids::arpLayers || id == pv::soundChordParameterId("on"))
                    gone.push_back(child);
            for (auto* g : gone)
                parameters->removeChildElement(g, true);
            const auto set = [parameters](const juce::String& id, double value)
            {
                for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                    if (child->getStringAttribute("id") == id)
                    {
                        child->setAttribute("value", value);
                        return;
                    }
                auto* added = parameters->createNewChildElement("PARAM");
                added->setAttribute("id", id);
                added->setAttribute("value", value);
            };
            set(ids::arpLayerABefore0310, arpA ? 1.0 : 0.0);
            set(ids::arpLayerBBefore0310, arpB ? 1.0 : 0.0);
            set(pv::soundChordParameterId("type"), static_cast<double>(chordTypeSaved));
            set(pv::voiceParameterId(pv::Part::a, "env2Target"), static_cast<double>(targetA));
            set(pv::voiceParameterId(pv::Part::b, "env2Target"), static_cast<double>(targetB));
        }
        block.reset();
        juce::AudioProcessor::copyXmlToBinary(*root, block);
        return block;
    }
}
}

class Release0310Tests final : public juce::UnitTest
{
public:
    Release0310Tests() : juce::UnitTest("0.31.0: the arp's Layers and the designer's ten points of 21 December", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        oldProjects();
        pictureFolds();
        keys();
    }

private:
    R310_TEST_APART void oldProjects()
    {
        namespace ids = r310::ids;
        namespace pv = r310::pv;
        beginTest("A 0.30.0 project: the two arp switches to Layers, Chord Off to the switch off, EG Target by position");
        struct Case
        {
            bool a, b;
            const char* layers;
        };
        for (const auto& c : { Case { true, false, "A" }, Case { false, true, "B" }, Case { true, true, "A+B" }, Case { false, false, "A+B" } })
        {
            const auto old = r310::oldProject(c.a, c.b, 0, 2, 4);
            auto synth = std::make_unique<SynthAudioProcessor>();
            synth->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
            const auto what = juce::String("A ") + (c.a ? "on" : "off") + ", B " + (c.b ? "on" : "off");
            expectEquals(r310::textOf(*synth, ids::arpLayers), juce::String(c.layers), what);
            expect(r310::plainOf(*synth, pv::soundChordParameterId("on")) < 0.5f, what + ": Chord Off, the switch off");
            expectEquals(r310::textOf(*synth, pv::soundChordParameterId("type")), pv::chordTypeNames()[0], what + ": the first choice");
            expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::a, "env2Target")), juce::String("Pitch"), what + ": Pitch 2 is Pitch");
            expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::b, "env2Target")), juce::String("Cutoff + Pitch"), what + ": Cutoff + Pitch 2 is Cutoff + Pitch");
        }
        // a chord on: Major (0.30.0's 3) is Major, the switch on; Cutoff + Pitch (3) stays; Cutoff stays
        const auto old = r310::oldProject(true, true, 3, 3, 0);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expect(r310::plainOf(*synth, pv::soundChordParameterId("on")) > 0.5f, "Major: the switch on");
        expectEquals(r310::textOf(*synth, pv::soundChordParameterId("type")), juce::String("Major"), "Major kept");
        expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::a, "env2Target")), juce::String("Cutoff + Pitch"));
        expectEquals(r310::textOf(*synth, pv::voiceParameterId(pv::Part::b, "env2Target")), juce::String("Cutoff"));
        expect(synth->getValueTreeState().getParameter(ids::arpLayerABefore0310) == nullptr, "the old switches are no settings");
    }

    R310_TEST_APART void pictureFolds()
    {
        beginTest("Point 6: a click on an open card's picture folds it, as its Fold; one undo-free view change; a click elsewhere on the card does not");
        auto o = r310::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto* card = board.map().find("card.A.G1");
        const auto before = r310::areaOf(board, "card.A.G1");
        expect(card != nullptr && before.getWidth() > 68, "VA 1 open: " + r310::said(before));
        if (card == nullptr)
            return;
        // the head, away from the picture: nothing
        card->mouseUp(r310::mouseOn(*card, { 40.0f, 8.0f }));
        panel.frameNow();
        expectEquals(r310::areaOf(board, "card.A.G1").getWidth(), before.getWidth(), "a click on the head leaves it open");
        // the picture, 52 by 44 at the card's (8, 26)
        card->mouseUp(r310::mouseOn(*card, { 34.0f, 48.0f }));
        panel.frameNow();
        expectEquals(r310::areaOf(board, "card.A.G1").getWidth(), 68, "a click on its picture folds it");
        expect(r310::readOf(panel, "card.A.G1.fold").contains("button, Open: folded"), "read_screen says it: " + r310::readOf(panel, "card.A.G1.fold"));
        expect(panel.clickForMcp("card.A.G1.fold").startsWith("Clicked"));
        panel.frameNow();
        // 0.32.0 (D647): Open gives the card at four knobs, the load's wider card not restored
        const auto& sizes = o->synth->getViewState().cardSizes;
        expect(sizes.count("A.G1") > 0 && sizes.at("A.G1") == 104, "Open: at four knobs");
        const auto reopened = r310::areaOf(board, "card.A.G1");
        expect(reopened.getWidth() > 68 && reopened.getWidth() <= before.getWidth(), "Open: open again, no wider than as loaded: " + r310::said(reopened));
    }

    R310_TEST_APART void keys()
    {
        beginTest("Point 10: the on-screen keys C0 to A6; the octave buttons move them by 12; the computer keys C4 to F5");
        auto o = r310::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& keysRow = panel.board().keysRow();
        auto* keyboard = dynamic_cast<juce::KeyboardComponentBase*>(&keysRow.keyboard());
        expect(keyboard != nullptr, "the keys a keyboard");
        if (keyboard == nullptr)
            return;
        auto& model = o->synth->getInterfaceModel();
        while (model.octaveShift() != 0)
            (void) panel.clickForMcp(model.octaveShift() > 0 ? "keys.octave.down" : "keys.octave.up");
        panel.frameNow();
        expectEquals(keyboard->getRangeStart(), 12, "C0 the first key");
        expectEquals(keyboard->getRangeEnd(), 93, "A6 the last");
        expect(r310::readOf(panel, "keys.octave").contains("C4 to F5"), r310::readOf(panel, "keys.octave"));
        expect(panel.clickForMcp("keys.octave.up").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(keyboard->getRangeStart(), 24, "an octave up: C1");
        expect(panel.clickForMcp("keys.octave.down").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(keyboard->getRangeStart(), 12, "and back");
    }
};

static Release0310Tests release0310Tests;
