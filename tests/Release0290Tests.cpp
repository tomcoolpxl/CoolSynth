// 0.29.0 (D633, D634): the designer's note of 20 December 2026 on the panel. The scope's padlock pinning the module with
// its trace live; the pinned row's x at every place's top right, a macro's place cleared by it, the tags' short names;
// the card's x nearer its corner; the folded card with its head, picture and "Open ›" and its one dot; the Mods eye;
// Mods in yellow, the step sequencer in lime; the knob rings without the dark line along the arc. The checks, then the
// pictures "PanelSnapshot (0.29.0): ..." (panel-0290-*.png beside the test program, Ice first, then -fresh). Processors
// and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Skin.h"

#if JUCE_MSVC
 #define R290_TEST_APART __declspec(noinline)
#else
 #define R290_TEST_APART
#endif

namespace
{
namespace r290
{
    namespace kit = coolsynth::kit;
    using coolsynth::panel::Board;
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    void setNormalised(SynthAudioProcessor& synth, const juce::String& id, float normalised)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(normalised);
    }

    void choose(SynthAudioProcessor& synth, const juce::String& id, const juce::String& word)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id)))
            choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(juce::jmax(0, choice->choices.indexOf(word)))));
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

    /** The type of a slot (layer A's) with the widest name, Off left out. */
    juce::String widestType(SynthAudioProcessor& synth, int section, int slot)
    {
        const auto slots = synth.getInterfaceModel().slotsOf(section, 0);
        juce::String best;
        float most = -1.0f;
        if (slot < static_cast<int>(slots.size()))
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
                for (const auto& t : choice->choices)
                    if (t != "Off")
                        if (const float w = kit::shapedWidth(kit::cssFont(kit::Face::labelBold, 12.0f), t); w > most)
                        {
                            most = w;
                            best = t;
                        }
        return best;
    }

    /** The designer's screen of 20 December: layer A two VAs (the second on FM), a Ladder, LoFi and Reverb; layer B a VA
        and a Ladder; the master's Reverb. Pinned: the Ladder's Cutoff, VA 1's Level, LoFi's Mix, macro 4 on VA 1's Pan,
        B's Ladder Cutoff, Reverb's Size. */
    void designersSound(SynthAudioProcessor& synth)
    {
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        layerOf(synth, 1, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        masterOf(synth, { "", "", "", "", "", "" });
        choose(synth, "pA.g2.combine", "FM");
        setNormalised(synth, "pA.g2.amount", 0.5f);
        int knob = 0;
        for (const auto* id : { "pA.p1.p1", "pA.g1.level", "pA.i1.p4" })
            if (synth.canPin(id))
                synth.pinToKnob(id, knob++);
        (void) synth.getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::macroSource(3)), "pA.g1.pan", 0.3f); // knob 4 a macro
        for (const auto& [id, at] : { std::pair { "pB.p1.p1", 4 }, std::pair { "pA.i2.p1", 5 } })
            if (synth.canPin(id))
                synth.pinToKnob(id, at);
    }

    /** The engine's limit: each layer three VAs, three filters, six effects, the master's six, the widest names. */
    void fullestSound(SynthAudioProcessor& synth)
    {
        const auto filter = widestType(synth, 1, 0), effect = widestType(synth, 3, 0), master = widestType(synth, 3, 6);
        for (int layer = 0; layer < 2; ++layer)
            layerOf(synth, layer, { "VA", "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
        masterOf(synth, { master, master, master, master, master, master });
    }

    struct Opened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** A panel of the look (1 Ice, 0 Fresh): Controls, Editor and Keys open, layer A's tab, the sound as made by `make`. */
    std::unique_ptr<Opened> open(int look, void (*make)(SynthAudioProcessor&) = designersSound)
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
        view.playOpen = false;
        view.lidOpen = true;
        view.keysFolded = false;
        view.selectedModulator = "glfo1";
        view.showTab(0);
        if (make != nullptr)
            make(*o->synth);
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
        auto wanted = name; // a second name reads as the name it stands for
        for (const auto& a : panel.board().map().allAliases())
            if (a.alias == name)
                wanted = a.name;
        const auto screen = panel.describeForMcp(true);
        for (auto line : juce::StringArray::fromLines(screen))
            if ((line = line.trimStart()).startsWith(wanted + ": "))
                return line.fromFirstOccurrenceOf(": ", false, false);
        return {};
    }

    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0290-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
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

    /** Folds the cards named, by their Fold buttons. */
    void fold(PanelEditor& panel, const juce::StringArray& cards)
    {
        for (const auto& c : cards)
            (void) panel.clickForMcp(c + ".fold");
        panel.frameNow();
    }
}
}

namespace kit = coolsynth::kit;
using Kind = r290::Kind;

class Release0290Tests final : public juce::UnitTest
{
public:
    Release0290Tests() : juce::UnitTest("0.29.0: the designer's note of 20 December on the panel", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        scopeLock();
        pinnedRow();
        macroCross();
        cardCross();
        foldedCard();
        worstLanes();
        eye();
        colours();
        rings();
    }

private:
    R290_TEST_APART void scopeLock()
    {
        beginTest("Item 2: the padlock pins the module, a chip or the scope does not move it, read_screen says it");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& play = panel.board().playStrip();
        expect(panel.clickForMcp("chain.A.P1").startsWith("Clicked"), "the Ladder's chip");
        expect(panel.clickForMcp("scope.lock").startsWith("Clicked"), "locked");
        expect(play.scopeLocked() && play.chosenStage() == "A.P1", "locked to the Ladder: " + play.chosenStage());
        (void) panel.clickForMcp("chain.A.G1");
        (void) panel.clickForMcp("scope");
        expect(play.scopeLocked() && play.chosenStage() == "A.P1", "a chip and the scope leave it: " + play.chosenStage());
        const auto lock = r290::readOf(panel, "scope.lock");
        expect(lock.contains("locked to") && lock.contains("the trace live"), lock);
        logMessage("scope.lock: " + lock);
        logMessage("scope: " + r290::readOf(panel, "scope"));
        expect(panel.clickForMcp("scope.lock").startsWith("Clicked") && ! play.scopeLocked(), "unlocked");
        // nothing chosen: the lock pins layer A's Amp
        (void) panel.clickForMcp("chain.A.G1"); // a second click on the chosen chip: the output
        expect(panel.clickForMcp("scope.lock").startsWith("Clicked"));
        logMessage("locked with the output on the scope: " + play.chosenStage());
        (void) panel.clickForMcp("scope.lock");
    }

    R290_TEST_APART void pinnedRow()
    {
        beginTest("Items 3 and 5: the x at every filled place's top right, the tags' short names, 1.5 times the x's edge distance kept");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        for (int n = 1; n <= 8; ++n)
        {
            const auto kind = model.knobKind(n);
            auto& play = board.playStrip();
            // placeArea is in the place knobs' parent's frame (it starts from the knob's position)
            const auto* knob = board.map().find("macro." + juce::String(n));
            const auto place = knob == nullptr ? juce::Rectangle<int>() : board.getLocalArea(knob->getParentComponent(), play.placeArea(n).toNearestInt());
            const auto x = r290::areaOf(board, "macro." + juce::String(n) + ".unpin");
            const auto read = r290::readOf(panel, "macro." + juce::String(n));
            logMessage("knob " + juce::String(n) + ": " + read);
            if (kind == Kind::free)
            {
                expect(x.isEmpty(), "no x on free place " + juce::String(n));
                continue;
            }
            expect(! x.isEmpty() && x.getRight() == place.getRight() - 3 && x.getY() == place.getY() + 3,
                   "knob " + juce::String(n) + ": the x 3 from the right and the top: " + r290::said(x) + " in " + r290::said(place));
            // read_screen says "(lettered ...)" only where the tag is drawn otherwise than it reads: a tag whose short name
            // is itself ("A · VA 1", "A · LoFi") is lettered whole
            const auto tag = read.fromFirstOccurrenceOf(", its tag ", false, false).upToFirstOccurrenceOf(" (lettered ", false, false).upToFirstOccurrenceOf(", ", false, false);
            if (kind == Kind::pin)
                expect(tag.isNotEmpty() && (coolsynth::panel::PlayStrip::pinTagShort(tag) == tag || read.contains("(lettered ")),
                       "knob " + juce::String(n) + "'s tag lettered: " + read);
        }
        expect(r290::readOf(panel, "macro.1").contains("lettered A " + juce::String(juce::CharPointer_UTF8("\xc2\xb7")) + " Ldr"),
               "the Ladder's tag short: " + r290::readOf(panel, "macro.1"));
        // the room each tag has: the tag's right at least 1.5 times the x's edge distance before the x's ink
        using coolsynth::panel::PlayStrip;
        logMessage("a place's tag ends at most at its right - " + juce::String(-PlayStrip::tagRightMost(0.0f), 2) + "; the x's ink from its right - "
                   + juce::String(-PlayStrip::crossGlyphLeft(0.0f), 2));
        expect(PlayStrip::crossGlyphLeft(0.0f) - PlayStrip::tagRightMost(0.0f) >= 1.5f * 3.0f - 0.01f, "1.5 times the edge distance kept");
        // the short names
        for (const auto& [full, shortName] : { std::pair { "A \xc2\xb7 Ladder", "A \xc2\xb7 Ldr" }, std::pair { "Master \xc2\xb7 Reverb", "Master \xc2\xb7 Rev" },
                                               std::pair { "B \xc2\xb7 Wavetable 2", "B \xc2\xb7 Wave 2" }, std::pair { "A \xc2\xb7 VA 1", "A \xc2\xb7 VA 1" } })
            expectEquals(PlayStrip::pinTagShort(juce::String(juce::CharPointer_UTF8(full))), juce::String(juce::CharPointer_UTF8(shortName)));
        // item 3: the pointer on a pinned knob of a card: its numbered circle not inverted (checked in OneRingLookTests)
    }

    R290_TEST_APART void macroCross()
    {
        beginTest("Item 5: a macro's place has the x; a click clears the macro, one undo step; read_screen says Clear");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& model = o->synth->getInterfaceModel();
        expect(model.knobKind(4) == Kind::macro, "knob 4 a macro");
        const auto read = r290::readOf(panel, "macro.4.unpin");
        expect(read.contains("button, x at the place's top right: Clear "), read);
        expect(! r290::areaOf(panel.board(), "macro.4.x").isEmpty(), "macro.4.x names it too");
        const auto answer = panel.clickForMcp("macro.4.unpin");
        expect(answer.startsWith("Clicked"), answer);
        panel.frameNow();
        expect(model.knobKind(4) == Kind::free, "cleared: knob 4 free");
        expect(o->synth->undo(), "one undo step");
        panel.frameNow();
        expect(model.knobKind(4) == Kind::macro, "undone: the macro again");
    }

    R290_TEST_APART void cardCross()
    {
        beginTest("Item 4: the card's x half as far from the plate's right and top edges");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        board.pointAtForTesting(board.map().find("card.A.G1"));
        panel.frameNow();
        const auto card = r290::areaOf(board, "card.A.G1");
        const auto spot = r290::areaOf(board, "card.A.G1.clear");
        expect(! spot.isEmpty() && card.contains(spot), "its spot on the card: " + r290::said(spot) + " in " + r290::said(card));
        logMessage("card " + r290::said(card) + ", the x's spot " + r290::said(spot) + "; read: " + r290::readOf(panel, "card.A.G1.clear"));
        board.pointAtForTesting(nullptr);
    }

    R290_TEST_APART void foldedCard()
    {
        beginTest("Item 10: a folded card keeps its on/off button, name, picture and Open; one dot while driven; Open gives the normal card");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto before = r290::areaOf(board, "card.A.G2");
        r290::fold(panel, { "card.A.G2" });
        const auto folded = r290::areaOf(board, "card.A.G2");
        expectEquals(folded.getWidth(), 68, "68 wide");
        expect(r290::readOf(panel, "card.A.G2").contains("VA 2 (folded"), r290::readOf(panel, "card.A.G2"));
        expect(r290::readOf(panel, "card.A.G2.open").contains("button, Open: folded"), r290::readOf(panel, "card.A.G2.open"));
        expect(! r290::areaOf(board, "card.A.G2.lamp").isEmpty(), "its on/off button");
        expect(r290::areaOf(board, "card.A.G2.grow").isEmpty(), "no side column");
        expect(r290::areaOf(board, "card.A.G2.knob.1").isEmpty(), "no knobs");
        expect(r290::readOf(panel, "card.A.G2.dot").contains("no dot"), r290::readOf(panel, "card.A.G2.dot"));
        // an LFO on its first setting: the one dot
        (void) o->synth->getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::ModSource::glfo1), "pA.g2.p1", 0.4f);
        panel.frameNow();
        const auto dotRead = r290::readOf(panel, "card.A.G2.dot");
        expect(dotRead.contains("dot, 6 across"), dotRead);
        const auto dotArea = r290::areaOf(board, "card.A.G2.dot"), lamp = r290::areaOf(board, "card.A.G2.lamp");
        expect(! dotArea.isEmpty() && std::abs(dotArea.getCentreX() - lamp.getCentreX()) <= 1 && std::abs(dotArea.getCentreY() - lamp.getCentreY()) <= 1,
               "in the button's middle: " + r290::said(dotArea) + " and " + r290::said(lamp));
        // a macro on it too: still one dot, the button's outline colour
        (void) o->synth->getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::macroSource(3)), "pA.g2.p2", 0.4f);
        panel.frameNow();
        expect(r290::readOf(panel, "card.A.G2.dot").contains("dot, 6 across"), "one dot");
        // Open: the normal card, not all settings
        expect(panel.clickForMcp("card.A.G2.open").startsWith("Clicked"));
        panel.frameNow();
        const auto opened = r290::areaOf(board, "card.A.G2");
        // 0.32.0 (D647): Open gives the card at four knobs (the load may have given it more: then it is narrower)
        const auto& sizes = o->synth->getViewState().cardSizes;
        expect(sizes.count("A.G2") > 0 && sizes.at("A.G2") == 104, "open at four knobs");
        expect(opened.getWidth() > folded.getWidth() && opened.getWidth() <= before.getWidth(),
               "wider than folded, no wider than as loaded: " + r290::said(opened) + ", as loaded " + r290::said(before));
        expect(r290::readOf(panel, "card.A.G2").contains("VA 2 (normal"), r290::readOf(panel, "card.A.G2"));
    }

    R290_TEST_APART void lanesOf(PanelEditor& panel, const juce::String& layer)
    {
        auto& board = panel.board();
        juce::StringArray widths;
        int lowest = 1000;
        for (const auto& owner : { layer, juce::String("M") })
        {
            juce::StringArray lane;
            for (int i = 1; i <= 6; ++i)
            {
                const auto name = "card." + owner + (owner == "M" ? ".F" : ".I") + juce::String(i);
                const auto a = r290::areaOf(board, name);
                if (a.isEmpty())
                    continue;
                lane.add(juce::String(a.getWidth()) + " at " + juce::String(a.getX()));
                lowest = juce::jmin(lowest, a.getWidth());
                expect(a.getRight() <= 1260, name + " inside the panel: " + r290::said(a));
            }
            widths.add((owner == "M" ? "master: " : layer + ": ") + lane.joinIntoString(", "));
        }
        logMessage("folded effects, layer " + layer + ": " + widths.joinIntoString("; ") + " (the narrowest " + juce::String(lowest) + ")");
    }

    R290_TEST_APART void worstLanes()
    {
        beginTest("Item 10: the worst lanes folded (twelve effects, the fullest chain, both layers): widths reported");
        auto o = r290::open(1, r290::fullestSound);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        for (const auto* layer : { "A", "B" })
        {
            (void) panel.clickForMcp(juce::String("tab.layer") + layer);
            panel.frameNow();
            juce::StringArray all;
            for (int i = 1; i <= 6; ++i)
                all.add("card." + juce::String(layer) + ".I" + juce::String(i));
            if (juce::String(layer) == "A")
                for (int i = 1; i <= 6; ++i)
                    all.add("card.M.F" + juce::String(i));
            r290::fold(panel, all);
            lanesOf(panel, layer);
            for (const auto* group : { "G", "P" })
            {
                juce::StringArray cards;
                for (int i = 1; i <= 3; ++i)
                    cards.add("card." + juce::String(layer) + "." + group + juce::String(i));
                r290::fold(panel, cards);
            }
            juce::StringArray sources;
            for (const auto* group : { "G", "P" })
                for (int i = 1; i <= 3; ++i)
                    if (const auto a = r290::areaOf(panel.board(), "card." + juce::String(layer) + "." + group + juce::String(i)); ! a.isEmpty())
                        sources.add(juce::String(group) + juce::String(i) + " " + juce::String(a.getWidth()));
            logMessage("folded sources and filters, layer " + juce::String(layer) + ": " + sources.joinIntoString(", "));
        }
    }

    R290_TEST_APART void eye()
    {
        beginTest("Item 11: the Mods eye at the tile row's start, 44 square; the tiles after it; read_screen and the click");
        auto o = r290::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& view = o->synth->getViewState();
        const auto& keys = board.rack().strip().shownKeys();
        expect(! keys.isEmpty(), "a tile shown");
        const auto eyeArea = r290::areaOf(board, "mods.eye"), first = r290::areaOf(board, "source." + keys[0]);
        expect(eyeArea.getWidth() == 44 && eyeArea.getHeight() == 44, "44 square: " + r290::said(eyeArea));
        expect(! first.isEmpty() && first.getX() == eyeArea.getRight() + 6 && first.getY() == eyeArea.getY(), "the tiles 6 after it: " + r290::said(first));
        expect(r290::readOf(panel, "mods.eye").contains("the card shown"), r290::readOf(panel, "mods.eye"));
        const int whole = board.getHeight();
        expect(panel.clickForMcp("mods.eye").startsWith("Clicked") && view.modulatorRowFolded, "hidden");
        panel.frameNow();
        expectEquals(board.getHeight(), whole - 102, "only the tile row");
        expect(r290::readOf(panel, "mods.eye").contains("the card hidden"), r290::readOf(panel, "mods.eye"));
        const auto last = keys[keys.size() - 1];
        expect(panel.clickForMcp("source." + last).startsWith("Clicked"), "a tile clicked");
        expect(view.modulatorRowFolded && view.selectedModulator == last, "a tile chooses without showing the card");
        expect(panel.clickForMcp("mods.eye").startsWith("Clicked") && ! view.modulatorRowFolded, "shown again");
    }

    R290_TEST_APART void colours()
    {
        beginTest("Mods in #ffcc00, the step sequencer in lime with a darker one on Ice's card; the Arp keeps its blue");
        for (const auto& [lookName, p] : { std::pair { "Ice", kit::ice() }, std::pair { "Fresh", kit::fresh() } })
        {
            expect(p.lfo == juce::Colour(0xffffcc00) && p.laneModulationHue == juce::Colour(0xffffcc00), juce::String(lookName) + ": Mods #ffcc00");
            expect(p.arp == juce::Colour(0xff7fd4ff), juce::String(lookName) + ": the Arp's blue");
            expect(p.seqHue == juce::Colour(0xffb6e04a), juce::String(lookName) + ": the step sequencer #b6e04a");
            const float onWell = kit::contrastRatio(p.seqHue, p.well), onPlate = kit::contrastRatio(p.seqOnPlate, p.plate);
            const float lfoOnPlate = kit::contrastRatio(p.ringLfo, p.plate);
            logMessage(juce::String(lookName) + ": lime on the well " + juce::String(onWell, 2) + ", on the card " + p.seqOnPlate.toDisplayString(false) + " "
                       + juce::String(onPlate, 2) + "; the yellow ring on the card " + p.ringLfo.toDisplayString(false) + " " + juce::String(lfoOnPlate, 2));
            expect(onWell >= 3.0f && onPlate >= 3.0f && lfoOnPlate >= 3.0f, juce::String(lookName) + ": 3 to 1 or better");
        }
    }

    R290_TEST_APART void rings()
    {
        beginTest("The knob rings: no dark line along the coloured arc (the track only where the arc is not)");
        for (const auto& [lookName, palette] : { std::pair { "Ice", kit::ice() }, std::pair { "Fresh", kit::fresh() } })
        {
            kit::Skin skin;
            skin.colours = palette;
            constexpr float scale = 4.0f;
            juce::Image image(juce::Image::ARGB, 60 * 4, 60 * 4, true, juce::SoftwareImageType());
            const juce::Colour band(0xffff3d7a);
            {
                juce::Graphics g(image);
                g.addTransform(juce::AffineTransform::scale(scale));
                g.fillAll(palette.plate);
                const kit::KnobLook look { 44.0f, 0.5f, band, false, 0.0f };
                kit::drawKnobStill(g, skin, { 30.0f, 30.0f }, look);
                kit::drawKnobMoving(g, skin, { 30.0f, 30.0f }, look);
            }
            const auto geo = kit::knobGeometry({ 44.0f, 0.5f, band, false, 0.0f });
            // along the arc's middle (a quarter of the travel, 67.5 degrees left of the top), across its outer edge: the
            // edge's pixels lie between the arc's colour and the plate's, never darker than both
            const float angle = juce::MathConstants<float>::pi * (-0.75f + 0.375f);
            const auto at = [&](float r) { return juce::Point<float>(30.0f + r * std::sin(angle), 30.0f - r * std::cos(angle)) * scale; };
            float darkest = 1.0f;
            for (float r = geo.outer - 1.5f; r <= geo.outer + 1.5f; r += 0.25f)
            {
                const auto pt = at(r);
                darkest = juce::jmin(darkest, image.getPixelAt(juce::roundToInt(pt.x), juce::roundToInt(pt.y)).getPerceivedBrightness());
            }
            const float floor = juce::jmin(band.getPerceivedBrightness(), palette.plate.getPerceivedBrightness());
            logMessage(juce::String(lookName) + ": the darkest across the arc's outer edge " + juce::String(darkest, 3) + ", the arc " + juce::String(band.getPerceivedBrightness(), 3)
                       + ", the card " + juce::String(palette.plate.getPerceivedBrightness(), 3));
            expect(darkest >= floor - 0.03f, juce::String(lookName) + ": no dark line along the arc's outer edge");
            // past the arc's end the track is drawn: the empty half of the ring dark
            const float emptyAngle = juce::MathConstants<float>::pi * (-0.75f + 1.5f * 0.75f);
            const auto empty = juce::Point<float>(30.0f + geo.middle * std::sin(emptyAngle), 30.0f - geo.middle * std::cos(emptyAngle)) * scale;
            const auto track = image.getPixelAt(juce::roundToInt(empty.x), juce::roundToInt(empty.y));
            expect(std::abs(track.getPerceivedBrightness() - palette.track.getPerceivedBrightness()) < 0.05f, juce::String(lookName) + ": the track where the arc is not: " + track.toDisplayString(false));
        }
    }
};

static Release0290Tests release0290Tests;

class Snapshots0290Tests final : public juce::UnitTest
{
public:
    Snapshots0290Tests() : juce::UnitTest("PanelSnapshot (0.29.0): the designer's note of 20 December", "CoolSynth") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            main(look);
            folded(look);
            worst(look);
            closeUps(look);
            eyes(look);
        }
    }

private:
    static juce::String lookWords(int look) { return look == 0 ? " (Fresh)" : " (Ice)"; }

    R290_TEST_APART void main(int look)
    {
        beginTest("panel-0290-main" + lookWords(look));
        auto o = r290::open(look);
        if (o->panel == nullptr)
            return;
        r290::savePicture(*this, r290::shot(*o->panel), "main", look);
    }

    R290_TEST_APART void folded(int look)
    {
        beginTest("panel-0290-folded: VA 2, LoFi and Reverb folded, the Mods card hidden, the scope locked to A Amp" + lookWords(look));
        auto o = r290::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        (void) o->synth->getModRoutings().add(0, static_cast<int>(coolsynth::synth::v3::ModSource::glfo1), "pA.g2.p1", 0.4f); // VA 2's dot
        r290::fold(panel, { "card.A.G2", "card.A.I1", "card.A.I2" });
        if (! panel.clickForMcp("chain.A.AMP").startsWith("Clicked"))
            (void) panel.clickForMcp("chain.A.amp");
        (void) panel.clickForMcp("scope.lock");
        (void) panel.clickForMcp("mods.eye");
        r290::savePicture(*this, r290::shot(panel), "folded", look);
        auto& board = panel.board();
        const auto cards = r290::areaOf(board, "card.A.G1").getUnion(r290::areaOf(board, "card.A.G2")).expanded(8);
        r290::savePicture(*this, r290::shot(panel, cards, 2.0f), "folded-sources", look);
        const auto scope = r290::areaOf(board, "scope").expanded(6);
        r290::savePicture(*this, r290::shot(panel, scope, 2.0f), "scope-locked", look);
    }

    R290_TEST_APART void worst(int look)
    {
        beginTest("panel-0290-folded-worst: every effect folded, the fullest chain" + lookWords(look));
        auto o = r290::open(look, r290::fullestSound);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        juce::StringArray all;
        for (int i = 1; i <= 6; ++i)
        {
            all.add("card.A.I" + juce::String(i));
            all.add("card.M.F" + juce::String(i));
        }
        for (const auto* group : { "G", "P" })
            for (int i = 1; i <= 3; ++i)
                all.add("card.A." + juce::String(group) + juce::String(i));
        r290::fold(panel, all);
        r290::savePicture(*this, r290::shot(panel), "folded-worst", look);
    }

    R290_TEST_APART void closeUps(int look)
    {
        beginTest("panel-0290-pinned, -pinned-pointed, -cross-under, -mods-step, -knob-rings" + lookWords(look));
        auto o = r290::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        juce::Rectangle<int> row;
        for (int n = 1; n <= 8; ++n)
            row = row.getUnion(r290::areaOf(board, "macro." + juce::String(n)));
        r290::savePicture(*this, r290::shot(panel, row.expanded(6), 2.0f), "pinned", look);
        // item 3: the pointer on the Ladder's Cutoff, pinned to knob 1: its card knob's numbered circle not inverted
        board.pointAtForTesting(board.map().find("card.A.P1.knob.1"));
        const auto ladder = r290::areaOf(board, "card.A.P1");
        r290::savePicture(*this, r290::shot(panel, ladder.expanded(6), 3.0f), "pinned-pointed", look);
        r290::savePicture(*this, r290::shot(panel, row.expanded(6), 2.0f), "pinned-row-pointed", look);
        board.pointAtForTesting(board.map().find("card.A.G1"));
        const auto head = r290::areaOf(board, "card.A.G1");
        r290::savePicture(*this, r290::shot(panel, head.withHeight(40).withTrimmedLeft(head.getWidth() - 90).expanded(4), 4.0f), "cross-under", look);
        board.pointAtForTesting(nullptr);
        // the step sequencer beside the LFO: its tile, its card's bars and knobs in lime
        o->panel->board().rack().strip().addSource("step");
        panel.frameNow();
        const auto lane = board.getLocalArea(&board.rack().strip(), board.rack().strip().getLocalBounds());
        const auto mods = lane.getUnion(board.getLocalArea(&board.rack().modulatorRow(), board.rack().modulatorRow().getLocalBounds()));
        r290::savePicture(*this, r290::shot(panel, mods, 1.0f), "mods-step", look);
        o->panel->board().rack().strip().addSource("glfo1");
        r290::savePicture(*this, r290::shot(panel, mods, 1.0f), "mods-lfo", look);
        const auto knobs = r290::areaOf(board, "card.A.G1.knob.1").getUnion(r290::areaOf(board, "card.A.G1.knob.3"));
        r290::savePicture(*this, r290::shot(panel, knobs.expanded(4), 4.0f), "knob-rings", look);
    }

    R290_TEST_APART void eyes(int look)
    {
        beginTest("panel-0290-eye-shown, -eye-hidden" + lookWords(look));
        auto o = r290::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto& keys = board.rack().strip().shownKeys();
        const auto firstTile = keys.isEmpty() ? juce::String() : "source." + keys[0];
        auto row = r290::areaOf(board, "mods.eye").getUnion(r290::areaOf(board, firstTile));
        r290::savePicture(*this, r290::shot(panel, row.expanded(8), 3.0f), "eye-shown", look);
        (void) panel.clickForMcp("mods.eye");
        row = r290::areaOf(board, "mods.eye").getUnion(r290::areaOf(board, firstTile));
        r290::savePicture(*this, r290::shot(panel, row.expanded(8), 3.0f), "eye-hidden", look);
    }
};

static Snapshots0290Tests snapshots0290Tests;
