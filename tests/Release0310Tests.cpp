// 0.31.0 (D640, D641): the arp's Layers A, B and A+B; the designer's ten points of 21 December. An older project's arp
// switches, Chord Off and EG Target convert; the effects row in halves from the fifth master effect; a folded card's
// short name; a click on an open card's picture folds it; the on-screen keys C0 to A6. The checks, then the pictures
// "PanelSnapshot (0.31.0): ..." (panel-0310-*.png beside the test program, Ice first, then -fresh). Processors and
// editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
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
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/ChordMemory.h"
#include "synth/v3/Envelope.h"
#include "synth/v3/LiveTap.h"
#include "ui/kit/Draw.h"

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

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float plain)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(synth.getValueTreeState().getParameter(id)))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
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

    void put(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    /** Layer A's effects and the master's, by type name; an empty name an empty slot. */
    void effectsOf(SynthAudioProcessor& synth, const juce::StringArray& inserts, const juce::StringArray& masters)
    {
        for (int i = 0; i < 6; ++i)
        {
            put(synth, 0, 3, i, inserts[i]);
            put(synth, 0, 3, 6 + i, masters[i]);
        }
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

    /** What the kit drew for a component and its children, in board coordinates: (kind, text). */
    std::vector<std::pair<juce::String, juce::String>> drawnIn(Board& board, juce::Component& top)
    {
        std::vector<std::pair<juce::String, juce::String>> out;
        std::vector<coolsynth::kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            list.clear();
            coolsynth::kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                    s->paintStill(g); // a row's still parts, its cards' plates and names among them
                else
                    c.paint(g);
            }
            coolsynth::kit::listDrawnParts(nullptr);
            for (const auto& p : list)
                out.emplace_back(p.kind, p.text);
            for (auto* child : c.getChildren())
                visit(*child);
        };
        visit(top);
        (void) board;
        return out;
    }

    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0310-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    /** The board after a frame, the area `scale` times its size (the whole board without one). */
    juce::Image shot(PanelEditor& panel, juce::Rectangle<int> area = {}, float scale = 1.0f)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(area.isEmpty() ? board.getLocalBounds() : area.getIntersection(board.getLocalBounds()), true, scale);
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
        halves();
        shortNames();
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

    R310_TEST_APART void halves()
    {
        beginTest("Point 3: four master effects in their column; five and six: Fx and Master fx each half the row; an effect opened by hand in a full half folds the others there");
        auto o = r310::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        r310::effectsOf(*o->synth, { "LoFi", "Delay", "", "", "", "" }, { "Reverb", "Delay", "Chorus", "Phaser", "", "" });
        panel.frameNow();
        const auto four = r310::areaOf(board, "card.M.F1");
        expect(! four.isEmpty(), "the master's first effect shown: " + r310::said(four));
        logMessage("four master effects: F1 at " + r310::said(four));
        r310::effectsOf(*o->synth, { "LoFi", "Delay", "", "", "", "" }, { "Reverb", "Delay", "Chorus", "Phaser", "Flanger", "Compressor" });
        panel.frameNow();
        const auto six = r310::areaOf(board, "card.M.F1");
        expect(! six.isEmpty() && six.getX() < four.getX() - 100, "six: the master's half starts further left: " + r310::said(six) + " (four: " + r310::said(four) + ")");
        int lastRight = 0;
        for (int i = 1; i <= 6; ++i)
        {
            const auto a = r310::areaOf(board, "card.M.F" + juce::String(i));
            expect(! a.isEmpty() && a.getX() >= six.getX() && a.getRight() <= 1260, "card.M.F" + juce::String(i) + " in the half and the panel: " + r310::said(a));
            lastRight = juce::jmax(lastRight, a.getRight());
        }
        for (int i = 1; i <= 2; ++i)
        {
            const auto a = r310::areaOf(board, "card.A.I" + juce::String(i));
            expect(! a.isEmpty() && a.getRight() <= six.getX(), "card.A.I" + juce::String(i) + " in Fx's half: " + r310::said(a));
        }
        logMessage("six master effects: F1 at " + r310::said(six) + ", the last ends at " + juce::String(lastRight));
        // opened by hand where its half is full: it opens, the others of the half fold
        juce::String folded;
        for (int i = 1; i <= 6 && folded.isEmpty(); ++i)
            if (r310::areaOf(board, "card.M.F" + juce::String(i)).getWidth() == 68)
                folded = "card.M.F" + juce::String(i);
        if (folded.isEmpty())
        {
            logMessage("no master effect folded by the lane: F6 folded by hand first");
            (void) panel.clickForMcp("card.M.F6.fold");
            panel.frameNow();
            folded = "card.M.F6";
        }
        // 0.32.0 (D647): Fx's half as it was before the click (the load may have folded its cards; nothing there moves)
        const auto fxBefore = r310::areaOf(board, "card.A.I1");
        expect(panel.clickForMcp(folded + ".open").startsWith("Clicked"), folded + " opened");
        panel.frameNow();
        expect(r310::areaOf(board, folded).getWidth() > 68, folded + " open: " + r310::said(r310::areaOf(board, folded)));
        int others = 0;
        for (int i = 1; i <= 6; ++i)
            if (const auto name = "card.M.F" + juce::String(i); name != folded)
                others += r310::areaOf(board, name).getWidth() == 68 ? 1 : 0;
        expectEquals(others, 5, "the other five of the half folded");
        expect(r310::areaOf(board, "card.A.I1") == fxBefore, "Fx's half untouched: " + r310::said(r310::areaOf(board, "card.A.I1")) + ", before " + r310::said(fxBefore));
    }

    R310_TEST_APART void shortNames()
    {
        beginTest("Point 5: a folded card letters the designer's short name, opened the full name");
        using coolsynth::panel::PlayStrip;
        expectEquals(PlayStrip::designerShort("Reverb"), juce::String("Rev"));
        expectEquals(PlayStrip::designerShort("Vintage Chorus 2"), juce::String("V Cho 2"));
        expectEquals(PlayStrip::designerShort("VA 2"), juce::String("VA 2"), "no short name: the name");
        auto o = r310::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        r310::effectsOf(*o->synth, { "LoFi", "Reverb", "", "", "", "" }, { "", "", "", "", "", "" });
        panel.frameNow();
        (void) panel.clickForMcp("card.A.I2.fold");
        panel.frameNow();
        auto* card = board.map().find("card.A.I2");
        expect(card != nullptr && r310::areaOf(board, "card.A.I2").getWidth() == 68, "Reverb folded");
        if (card == nullptr)
            return;
        juce::String name;
        // a card's plate and name are drawn by its row (the section's still parts)
        juce::Component* row = card;
        while (row != nullptr && dynamic_cast<coolsynth::panel::Section*>(row) == nullptr)
            row = row->getParentComponent();
        for (const auto& [kind, text] : r310::drawnIn(board, row != nullptr ? *row : *card))
            if (kind == "folded name")
                name = text;
        expectEquals(name, juce::String("Rev"), "folded: Rev");
        expect(r310::readOf(panel, "card.A.I2").contains("Reverb"), "read_screen keeps the full name: " + r310::readOf(panel, "card.A.I2"));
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

class Snapshots0310Tests final : public juce::UnitTest
{
public:
    Snapshots0310Tests() : juce::UnitTest("PanelSnapshot (0.31.0): the arp's Layers and the designer's ten points", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            play(look);
            effects(look);
            egTarget(look);
            ampDot(look);
            keysView(look);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    R310_TEST_APART void play(int look)
    {
        namespace ids = r310::ids;
        namespace pv = r310::pv;
        beginTest("panel-0310-arp-a, -arp-b, -arp-ab, -arp-off (the greyed knobs), -chord-on, -chord-off, -voices" + lookWords(look));
        auto o = r310::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& box = panel.board().arpBox();
        const auto arpArea = (box.arpLane().getSmallestIntegerContainer() + box.getPosition()).expanded(6);
        const auto chordArea = (box.chordLane().getSmallestIntegerContainer() + box.getPosition()).expanded(6);
        const auto voicesArea = panel.board().rack().layerLane().getBounds().expanded(6); // 0.34.0 (D665): the Voices lane's heir, the Layer lane
        r310::setPlain(synth, ids::arpEnabled, 1.0f);
        for (const auto& [layers, name] : { std::pair { 0.0f, "arp-a" }, std::pair { 1.0f, "arp-b" }, std::pair { 2.0f, "arp-ab" } })
        {
            r310::setPlain(synth, ids::arpLayers, layers);
            r310::savePicture(*this, r310::shot(panel, arpArea, 2.0f), name, look);
        }
        r310::setPlain(synth, ids::arpEnabled, 0.0f);
        r310::savePicture(*this, r310::shot(panel, arpArea, 2.0f), "arp-off", look);
        r310::setPlain(synth, pv::soundChordParameterId("on"), 1.0f);
        r310::setPlain(synth, pv::soundChordParameterId("type"), 2.0f); // Major
        r310::savePicture(*this, r310::shot(panel, chordArea, 3.0f), "chord-on", look);
        r310::setPlain(synth, pv::soundChordParameterId("on"), 0.0f);
        r310::savePicture(*this, r310::shot(panel, chordArea, 3.0f), "chord-off", look);
        r310::savePicture(*this, r310::shot(panel, voicesArea, 2.0f), "voices", look);
    }

    R310_TEST_APART void effects(int look)
    {
        beginTest("panel-0310-fx-four, -fx-six, -fx-six-opened (one opened while its half is full)" + lookWords(look));
        auto o = r310::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto rowOf = [&]
        {
            panel.frameNow(); // the row laid out for the effects just set
            const auto a = r310::areaOf(board, "card.A.I1");
            return juce::Rectangle<int>(0, a.getY() - 12, board.getWidth(), a.getHeight() + 24);
        };
        r310::effectsOf(*o->synth, { "LoFi", "Delay", "", "", "", "" }, { "Reverb", "Delay", "Chorus", "Phaser", "", "" });
        r310::savePicture(*this, r310::shot(panel, rowOf()), "fx-four", look);
        r310::effectsOf(*o->synth, { "LoFi", "Delay", "", "", "", "" }, { "Reverb", "Vintage Chorus", "Chorus", "Phaser", "Flanger", "Compressor" });
        r310::savePicture(*this, r310::shot(panel, rowOf()), "fx-six", look);
        for (int i = 6; i >= 1; --i)
            if (r310::areaOf(board, "card.M.F" + juce::String(i)).getWidth() == 68)
            {
                (void) panel.clickForMcp("card.M.F" + juce::String(i) + ".open");
                break;
            }
        r310::savePicture(*this, r310::shot(panel, rowOf()), "fx-six-opened", look);
    }

    R310_TEST_APART void egTarget(int look)
    {
        namespace pv = r310::pv;
        beginTest("panel-0310-eg-cutoff, -eg-pitch, -eg-cp" + lookWords(look));
        auto o = r310::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        const auto area = r310::areaOf(panel.board(), "card.A.EG").expanded(6);
        for (const auto& [target, name] : { std::pair { 0.0f, "eg-cutoff" }, std::pair { 1.0f, "eg-pitch" }, std::pair { 2.0f, "eg-cp" } })
        {
            r310::setPlain(*o->synth, pv::voiceParameterId(pv::Part::a, "env2Target"), target);
            r310::savePicture(*this, r310::shot(panel, area, 3.0f), name, look);
        }
    }

    R310_TEST_APART void ampDot(int look)
    {
        beginTest("panel-0310-amp-dot-attack, -decay, -sustain, -release: a soft key (peak 0.5) on the Amp EG" + lookWords(look));
        auto o = r310::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        r310::setPlain(*o->synth, "pA.env1.sustain", 0.6f); // a sustain below the peak, so the four moments differ
        panel.frameNow();
        const auto area = r310::areaOf(board, "card.A.AMPEG").expanded(6);
        using Stage = coolsynth::synth::v3::Envelope::Stage;
        struct Moment
        {
            Stage stage;
            float level, progress;
            const char* name;
        };
        auto frame = std::make_unique<coolsynth::synth::v3::LiveFrame>();
        double seconds = 30.0;
        for (const auto& m : { Moment { Stage::attack, 0.25f, 0.5f, "amp-dot-attack" }, Moment { Stage::decay, 0.4f, 0.3f, "amp-dot-decay" },
                               Moment { Stage::sustain, 0.3f, 0.0f, "amp-dot-sustain" }, Moment { Stage::release, 0.15f, 0.5f, "amp-dot-release" } })
        {
            *frame = {};
            for (auto& layer : frame->layers)
            {
                layer.envelopeStage.fill(static_cast<std::int32_t>(m.stage));
                layer.envelopeProgress.fill(m.progress);
                layer.envelopePeak.fill(0.5f);
                layer.envelopeLevel.fill(m.level);
            }
            board.showLive(*frame, seconds);
            seconds += 0.05;
            auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 3.0f);
            r310::savePicture(*this, image, m.name, look);
        }
    }

    R310_TEST_APART void keysView(int look)
    {
        beginTest("panel-0310-keys: C0 to A6" + lookWords(look));
        auto o = r310::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& keysRow = panel.board().keysRow();
        const auto area = panel.board().getLocalArea(keysRow.getParentComponent(), keysRow.getBounds());
        r310::savePicture(*this, r310::shot(panel, area, 1.0f), "keys", look);
    }
};

static Snapshots0310Tests snapshots0310Tests;
