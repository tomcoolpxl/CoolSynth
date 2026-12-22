// 0.12.0 (WP39), the side column and the x the owner picked (D544 Q2 A, D545, D546; q3b variant B, q2 variant A): at a
// card's right edge only two arrows, the bigger over the smaller, the one that cannot go further dimmed; three sizes
// (folded 58 wide, normal, all settings raised); compact gone, a lane's name strip folding its cards; no digit and no
// band at the edge; the x drawn only under the pointer or with the focus, Delete and Backspace clearing the card in
// hand. Groups "WP39: ..." and the pictures "PanelSnapshot (0.12.0, WP39)" (panel-wp39-*.png beside the test program,
// Ice first, then -fresh). Processors and editors on the heap, each check in a member function of its own (MSVC Debug
// frames). 0.25.0 (D604): the two arrows became the designer's one strip ("›", "‹" on the opened card; .arrow and .more
// its names); Fold under the picture folds (.shrink its second name, none on Amp EG and EG); the closed lid's Arp arrows
// went with the closed lid (the Play view shows all fourteen). 0.29.0 (D634): folded is 68 wide, its name on the head
// line, no side column, the button under its picture "Open ›" (.open) giving the normal card; the x's ink noted "cross".
// 0.32.0 (D647): a row is laid out once as a sound loads (Rack's loadLayout), then only clicks change a card; the "›"
// widens a card by four knobs while the row has room, else opens its FULL VIEW (card.X.Y.opened, its × .opened.close,
// the dimmed rows .opened.dim), which replaced the raised "all settings" card; a card showing all its settings has its
// "›" dimmed. The first card of a lane (or a half) never folds while one knob fits: a lone master effect loads normal at
// fewer knobs (the master lane's 296 is under a four-knob card's 317), the cards after it fold from the right. The lane's
// automatic folding and Keep this size went; the Play view's Arp has a side column again ("arp.more", its full view).

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Skin.h"

namespace
{
namespace column
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    namespace kit = coolsynth::kit;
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

    /** Layer A: two VAs, a Ladder, two layer effects and one master effect (WP29's typical sound, one master effect:
        two in the master lane's 314 leave one folded by the lane, both with their column). */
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
        forgotten; the next frames lay the rows out as a load does (the effects row when it comes into view). */
    void loadLayout(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& view = synth.getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        panel.frameNow();
        panel.frameNow();
    }

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab, nothing folded by hand; 0.32.0:
        the rows as the load lays them out (VA 1 and VA 2 at five knobs in the Sources' 748 after the "+" and the combine
        block, the Ladder at what fits, the layer's Reverb at six, the master's Reverb at three: the first card of its lane
    never folds while a knob fits). */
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

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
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

    /** What the whole board draws (each visible component, its still pictures included), in the board's pixels. */
    std::vector<kit::DrawnPart> drawnOnBoard(Board& board)
    {
        std::vector<kit::DrawnPart> out, list;
        juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            const auto at = board.getLocalPoint(&c, juce::Point<int>()).toFloat();
            list.clear();
            kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                    s->paintStill(g);
                else
                    c.paint(g);
            }
            kit::listDrawnParts(nullptr);
            for (auto p : list)
            {
                p.area = p.area + at;
                out.push_back(p);
            }
            for (auto* child : c.getChildren())
                visit(*child);
        };
        for (auto* child : board.getChildren())
            visit(*child);
        return out;
    }

    /** The parts drawn inside `area` (their middles in it). */
    std::vector<kit::DrawnPart> within(const std::vector<kit::DrawnPart>& parts, juce::Rectangle<float> area)
    {
        std::vector<kit::DrawnPart> out;
        for (const auto& p : parts)
            if (area.contains(p.area.getCentre()))
                out.push_back(p);
        return out;
    }

    std::optional<kit::DrawnPart> first(const std::vector<kit::DrawnPart>& parts, const juce::String& kind)
    {
        for (const auto& p : parts)
            if (p.kind == kind)
                return p;
        return std::nullopt;
    }

    /** What one component paints itself (its live layer), in its own pixels. */
    std::vector<kit::DrawnPart> paintedBy(juce::Component& c)
    {
        std::vector<kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, juce::jmax(1, c.getWidth()), juce::jmax(1, c.getHeight()), true, juce::SoftwareImageType());
        kit::listDrawnParts(&list);
        {
            juce::Graphics g(image);
            c.paint(g);
        }
        kit::listDrawnParts(nullptr);
        return list;
    }

    juce::String lineOf(const juce::String& screen, const juce::String& name)
    {
        return screen.fromFirstOccurrenceOf("\n  " + name + ": ", false, false).upToFirstOccurrenceOf("\n", false, false);
    }

    /** A card's read_screen line, "card, VA (normal, 5 knobs, 9 hidden): ...". */
    juce::String cardLine(PanelEditor& panel, const juce::String& card) { return lineOf("\n" + panel.describeForMcp(true), card); }

    /** Its size word from its line: "folded", "folded by the lane", "normal" or "all settings". */
    juce::String sizeOf(PanelEditor& panel, const juce::String& card)
    {
        const auto line = cardLine(panel, card);
        for (const char* word : { "folded by the lane", "folded", "normal", "all settings" })
            if (line.contains("(" + juce::String(word) + ",") || line.contains("(" + juce::String(word) + ")"))
                return word;
        return "none: " + line;
    }

    /** The knobs a normal card shows, from its line ("5 knobs"); 0 when none is said. */
    int knobsOf(PanelEditor& panel, const juce::String& card)
    {
        const auto line = cardLine(panel, card).fromFirstOccurrenceOf("(", false, false);
        const auto at = line.indexOf(" knob");
        return at > 0 ? line.substring(0, at).fromLastOccurrenceOf(" ", false, false).getIntValue() : 0;
    }

    int hiddenOf(PanelEditor& panel, const juce::String& card)
    {
        const auto line = cardLine(panel, card).fromFirstOccurrenceOf("(", false, false).upToFirstOccurrenceOf(")", false, false);
        const auto at = line.indexOf(" hidden");
        return at > 0 ? line.substring(0, at).fromLastOccurrenceOf(" ", false, false).getIntValue() : 0;
    }

    /** The card's name as its line gives it: "VA", "Reverb". */
    juce::String nameOf(PanelEditor& panel, const juce::String& card)
    {
        return cardLine(panel, card).fromFirstOccurrenceOf("card, ", false, false).upToFirstOccurrenceOf(" (", false, false);
    }

    /** 0.32.0 (D647): a card's full view reached as a player does: a folded card opened by its Open, then its "›" clicked
        (each click widens it by four knobs while the row has room) until the full view shows; stops where the "›" is
        dimmed (the card shows all its settings: no full view). True when the full view shows. */
    bool openFull(PanelEditor& panel, const juce::String& card)
    {
        auto& board = panel.board();
        const auto shown = [&] { return ! areaOf(board, card + ".opened").isEmpty(); };
        if (cardLine(panel, card).contains("(folded"))
        {
            (void) panel.clickForMcp(card + ".open");
            panel.frameNow();
        }
        for (int i = 0; i < 8 && ! shown(); ++i)
        {
            if (lineOf(panel.describeForMcp(true), card + ".grow").contains("dimmed"))
                break;
            (void) panel.clickForMcp(card + ".grow");
            panel.frameNow();
        }
        return shown();
    }

    /** What a section draws in its kept picture alone (not the parts under it), in its own pixels. */
    std::vector<kit::DrawnPart> stillOf(coolsynth::panel::Section& s)
    {
        std::vector<kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, juce::jmax(1, s.getWidth()), juce::jmax(1, s.getHeight()), true, juce::SoftwareImageType());
        kit::listDrawnParts(&list);
        {
            juce::Graphics g(image);
            s.paintStill(g);
        }
        kit::listDrawnParts(nullptr);
        return list;
    }

    juce::MouseEvent mouseAt(juce::Component& target, juce::Point<float> at)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, 1, false);
    }

    juce::String saidOn(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        return panel.board().hintLine().says() + " | " + panel.board().hintLine().noticeNow() + " | " + synth.getInterfaceModel().noticeText();
    }

    /** panel-wp39-NAME.png (Ice) or panel-wp39-NAME-fresh.png beside the test program. */
    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-wp39-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    const juce::StringArray fourCards { "card.A.G1", "card.A.P1", "card.A.I1", "card.M.F1" };
} // namespace column
} // namespace

// ---- The three sizes ------------------------------------------------------------------------------------------------

class SideColumnSizesTests final : public juce::UnitTest
{
public:
    SideColumnSizesTests() : juce::UnitTest("WP39: the three sizes on a source, a filter, a layer effect and a master effect", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The panel opens");
        auto o = column::open(1);
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        for (const auto& card : column::fourCards)
        {
            normal(*o->panel, card);
            folded(*o->panel, card);
            allSettings(*o->panel, card);
        }
        oneAtATime(*o->panel);
        envelopes(*o->panel);
    }

private:
    void normal(PanelEditor& panel, const juce::String& card)
    {
        using namespace column;
        auto& board = panel.board();
        // 0.25.0 (D604): the designer's strip, one "›" the whole column; Fold under the picture folds (the smaller arrow went)
        beginTest(card + " normal: 80 + 54 a knob + its column's 21 (WP40); one strip, dimmed only when nothing hides; Fold under the picture");
        panel.frameNow();
        // 0.32.0 (D647): a lone master effect, the first card of its lane, never folds while it fits at fewer knobs: the
        // master lane's 324 less its "+" is under a four-knob card's 317, so it loads normal at fewer than four (the
        // Reverb at three)
        if (card.startsWith("card.M."))
        {
            expect(cardLine(panel, card).contains("(normal, ") && knobsOf(panel, card) >= 1 && knobsOf(panel, card) < 4,
                   "a lone master effect loads normal at fewer than four knobs: " + cardLine(panel, card));
            if (cardLine(panel, card).contains("(folded")) // only a folded card is opened by its Open (on a normal one it is Fold)
            {
                expect(panel.clickForMcp(card + ".open").startsWith("Clicked"));
                panel.frameNow();
            }
        }
        expectEquals(sizeOf(panel, card), juce::String("normal"));
        const int n = knobsOf(panel, card), hidden = hiddenOf(panel, card);
        const auto area = areaOf(board, card).toFloat();
        expectEquals(juce::roundToInt(area.getWidth()), 80 + 54 * n + 21, card + " at " + juce::String(n) + " knobs");
        const auto parts = within(drawnOnBoard(board), area);
        const auto grow = first(parts, "bigger arrow");
        expect(grow.has_value(), "the strip's arrow drawn");
        expect(! first(parts, "smaller arrow").has_value(), "no smaller arrow on the card (D604)");
        if (grow.has_value())
        {
            expectEquals(grow->text, hidden > 0 ? juce::String() : juce::String("dimmed"), "the strip: " + juce::String(hidden) + " hidden");
            expect(grow->area.getWidth() >= 20.0f && grow->area.getHeight() >= 20.0f, "the strip's spot the whole column, 21 wide: " + grow->area.toString());
            expectWithinAbsoluteError(grow->area.getRight(), area.getRight(), 0.6f, "at the card's right edge");
            expectWithinAbsoluteError(grow->area.getHeight(), area.getHeight(), 0.6f, "the card's height");
        }
        expect(areaOf(board, card + ".grow") == areaOf(board, card + ".arrow") && areaOf(board, card + ".grow") == areaOf(board, card + ".more"),
               ".arrow and .more name the strip");
        const auto fold = areaOf(board, card + ".fold");
        expect(! fold.isEmpty() && area.contains(fold.toFloat()), "Fold shown inside the card: " + fold.toString());
        expect(board.map().find(card + ".shrink") == board.map().find(card + ".fold"), ".shrink names Fold");
        expect(board.map().find(card + ".compact") == nullptr, ".compact went");
    }

    void folded(PanelEditor& panel, const juce::String& card)
    {
        using namespace column;
        auto& board = panel.board();
        const auto name = nameOf(panel, card);
        // 0.29.0 (D634): 68 wide, the name on the head line (was upright), the picture whole, "Open ›" under it, no side
        // column; Open, .shrink or a click on the body gives the normal card
        beginTest(card + " folded by Fold (.shrink): 68 wide, the dot at the top, the name on the head line, no knob; its Open opens it");
        expect(panel.clickForMcp(card + ".shrink").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(sizeOf(panel, card), juce::String("folded"));
        const auto area = areaOf(board, card).toFloat();
        expectEquals(juce::roundToInt(area.getWidth()), 68, "68 wide (0.29.0; was 58)");
        expectEquals(juce::roundToInt(area.getHeight()), 97, "at the lane's card height (WP40)");
        expect(areaOf(board, card + ".knob.1").isEmpty(), "no knob");
        const auto parts = within(drawnOnBoard(board), area);
        expect(first(parts, "knob").has_value() == false, "no small knob drawn");
        // 0.31.0 (the designer's point 5): folded, the designer's short name where it has one ("Rev")
        const auto shortName = coolsynth::panel::PlayStrip::designerShort(name);
        bool headName = false;
        for (const auto& p : parts)
            headName = headName || ((p.kind == "text" || p.kind == "folded name") && p.text == shortName && p.area.getY() < area.getY() + 26.0f);
        expect(headName, "its name " + shortName + " (" + name + ") lettered on the head line");
        // 0.29.0: no side column, so no strip; the button under the picture reads "Open ›"
        expect(! first(parts, "bigger arrow").has_value(), "no strip on a folded card");
        expect(areaOf(board, card + ".grow").isEmpty(), "no .grow shown on a folded card");
        expect(! first(parts, "smaller arrow").has_value(), "no smaller arrow");
        const auto open = areaOf(board, card + ".fold");
        expect(! open.isEmpty() && area.contains(open.toFloat()), "its Open shown inside the card: " + open.toString());
        expect(board.map().find(card + ".open") == board.map().find(card + ".fold"), ".open names it");
        expect(cardLine(panel, card).contains("(folded)"), "read_screen: " + cardLine(panel, card));
        if (auto* help = board.map().find(card + ".fold"))
            expect(help->getHelpText().contains("Open"), "its Open's hint: " + help->getHelpText());
        expect(panel.clickForMcp(card + ".shrink").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(sizeOf(panel, card), juce::String("normal"), ".shrink on the folded card opens it to its normal size (not all settings)");

        beginTest(card + " opened by its Open, then by a click on its body");
        (void) panel.clickForMcp(card + ".shrink");
        panel.frameNow();
        expectEquals(sizeOf(panel, card), juce::String("folded"));
        expect(panel.clickForMcp(card + ".open").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(sizeOf(panel, card), juce::String("normal"));
        (void) panel.clickForMcp(card + ".shrink");
        panel.frameNow();
        expectEquals(sizeOf(panel, card), juce::String("folded"));
        if (auto* c = board.map().find(card))
            c->mouseUp(mouseAt(*c, { 29.0f, 70.0f }));
        panel.frameNow();
        expectEquals(sizeOf(panel, card), juce::String("normal"), "a click on the folded body");
    }

    void allSettings(PanelEditor& panel, const juce::String& card)
    {
        using namespace column;
        auto& board = panel.board();
        auto& rack = board.rack();
        if (hiddenOf(panel, card) == 0)
        {
            beginTest(card + " hides nothing: its bigger arrow dimmed and refused");
            expect(panel.clickForMcp(card + ".grow").startsWith("Not clicked"), panel.clickForMcp(card + ".grow"));
            expect(rack.unfolded().source() == nullptr, "nothing opened");
            return;
        }
        // 0.32.0 (D647): the "›" widens the card by four knobs while its row has room (the others stepping down); where
        // the row cannot, it opens the card's full view over the rows (the raised "all settings" card went)
        beginTest(card + " wider by its side column: four knobs more while the row has room, else its full view");
        const int before = knobsOf(panel, card);
        expect(panel.clickForMcp(card + ".grow").startsWith("Clicked"));
        panel.frameNow();
        if (rack.unfolded().source() == nullptr)
        {
            const int after = knobsOf(panel, card);
            expect(after > before && after <= before + 4, "wider: " + juce::String(before) + " to " + juce::String(after) + " knobs: " + cardLine(panel, card));
            expectEquals(juce::roundToInt(areaOf(board, card).toFloat().getWidth()), 80 + 54 * after + 21, "80 + 54 a knob + its column's 21");
        }

        beginTest(card + " its full view by its side column: over the rows, which dim; its x, Escape and a click on the dimmed rows close it");
        const bool opened = openFull(panel, card);
        // the VA (14 settings) and the master Reverb (3 knobs in the master lane's room) cannot show all theirs in the
        // row; a card the row widened to every setting it has shows its "›" dimmed and has no full view
        if (card == "card.A.G1" || card == "card.M.F1")
            expect(opened, card + "'s full view: " + cardLine(panel, card));
        if (! opened)
        {
            logMessage(card + " widened to every setting, no full view: " + cardLine(panel, card));
            expectEquals(hiddenOf(panel, card), 0, "every setting on the card: " + cardLine(panel, card));
            expect(panel.clickForMcp(card + ".grow").startsWith("Not clicked"), "its side column's arrow dimmed and refused");
            expect(rack.unfolded().source() == nullptr, "nothing opened");
            return;
        }
        auto& full = rack.unfolded();
        expect(full.source() != nullptr, "opened");
        expectEquals(sizeOf(panel, card), juce::String("all settings"));
        const auto plate = areaOf(board, card + ".opened");
        const auto words = lineOf(panel.describeForMcp(true), card + ".opened");
        logMessage(card + " full view: " + words);
        // read_screen puts the part's kind first: the full view is a section ("section, full view, ...")
        expect(words.startsWith("section, full view, "), words);
        const int across = full.knobsAcrossNow(), rows = full.rowsNow();
        expect(rows >= 1 && across <= 12, "rows of at most 12: " + juce::String(across) + " across, " + juce::String(rows));
        expect(plate.getWidth() >= 80 + 54 * across + 66 + 12, "80 + 54 a knob + the picture's 66 + 12: " + juce::String(plate.getWidth()));
        expectEquals(juce::roundToInt(full.cardHeight()), rows == 1 ? 142 : 208, "142 high with one row of knobs, 208 with two");
        // no side column of its own (its kept picture alone; the cards under it draw theirs); × at its head's right end
        for (const auto& p : stillOf(full))
            expect(p.kind != "side column" && p.kind != "bigger arrow" && p.kind != "smaller arrow", "no side column on the full view: " + p.kind);
        const auto close = areaOf(board, card + ".opened.close");
        expect(! close.isEmpty() && plate.contains(close) && plate.getRight() - close.getRight() <= 8, "its x at its right end: " + close.toString() + " in " + plate.toString());
        for (const auto* old : { ".opened.shrink", ".opened.grow", ".opened.arrow" })
            expect(board.map().find(card + old) == board.map().find(card + ".opened.close"), juce::String(old) + " answers as its x");
        if (auto* s = board.map().find(card + ".opened.close"))
            expect(s->getHelpText().contains("Close the full view"), "the x's hint: " + s->getHelpText());
        expect(! areaOf(board, card + ".opened.dim").isEmpty(), "the rows dimmed");
        expect(panel.clickForMcp(card + ".opened.close").startsWith("Clicked"));
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "its x closed it");
        expectEquals(sizeOf(panel, card), juce::String("normal"));

        expect(openFull(panel, card), "open again");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "Escape closed it");

        expect(openFull(panel, card), "open again");
        expect(panel.clickForMcp(card + ".opened.dim").startsWith("Clicked"));
        panel.frameNow();
        expect(rack.unfolded().source() == nullptr, "a click on the dimmed rows closed it");
    }

    void oneAtATime(PanelEditor& panel)
    {
        using namespace column;
        auto& rack = panel.board().rack();
        // 0.32.0 (D647): one full view at a time: VA 1's, then the master Reverb's (the Ladder and the layer's Reverb
        // may show all theirs in their rows)
        beginTest("One card open at a time");
        expect(openFull(panel, "card.A.G1"), "VA 1's full view");
        expect(openFull(panel, "card.M.F1"), "the master Reverb's full view");
        expectEquals(sizeOf(panel, "card.A.G1"), juce::String("normal"), "VA back to normal");
        expectEquals(sizeOf(panel, "card.M.F1"), juce::String("all settings"), "the effect open");
        expect(rack.unfolded().source() != nullptr);
        (void) panel.clickForMcp("escape");
        panel.frameNow();
    }

    void envelopes(PanelEditor& panel)
    {
        using namespace column;
        // 0.25.0 (D604): no smaller arrow to dim; they have no Fold and no .fold or .shrink name
        beginTest("Amp EG and EG never fold: no Fold, no .shrink");
        for (const juce::String card : { "card.A.AMPEG", "card.A.EG" })
        {
            if (panel.board().map().find(card) == nullptr)
                continue;
            expect(panel.board().map().find(card + ".fold") == nullptr && panel.board().map().find(card + ".shrink") == nullptr, card + ": no .fold or .shrink");
            const auto said = panel.clickForMcp(card + ".shrink");
            expect(! said.startsWith("Clicked"), card + ": " + said);
            panel.frameNow();
            expectEquals(sizeOf(panel, card), juce::String("normal"));
            const auto parts = within(drawnOnBoard(panel.board()), areaOf(panel.board(), card).toFloat());
            expect(! first(parts, "smaller arrow").has_value(), card + ": no smaller arrow");
            bool foldDrawn = false;
            for (const auto& p : parts)
                foldDrawn = foldDrawn || (p.kind == "text" && p.text.contains("Fold"));
            expect(! foldDrawn, card + ": no Fold drawn");
        }
    }
};

static SideColumnSizesTests sideColumnSizesTests;

// ---- No band and no digit at the edge -------------------------------------------------------------------------------

class SideColumnEdgeTests final : public juce::UnitTest
{
public:
    SideColumnEdgeTests() : juce::UnitTest("WP39: no band and no digit at the edge, a card hiding 9 settings with a pinned hidden one", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            edge(look);
    }

private:
    void edge(int look)
    {
        using namespace column;
        auto o = column::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        beginTest(juce::String(look == 1 ? "Ice" : "Fresh") + ": VA hides 9, Detune pinned among them; the column draws its strip's arrow (0.25.0: one) and nothing else");
        expectEquals(hiddenOf(panel, "card.A.G1"), 9, "VA at five knobs hides 9: " + cardLine(panel, "card.A.G1"));
        expect(synth.canPin("pA.g1.p4"), "VA's Detune can be pinned");
        synth.pinToKnob("pA.g1.p4", 2);
        panel.frameNow();
        const auto card = areaOf(board, "card.A.G1").toFloat();
        const juce::Rectangle<float> edgeColumn { card.getRight() - 21.0f, card.getY(), 21.0f, card.getHeight() }; // WP40: 21
        const auto parts = within(drawnOnBoard(board), edgeColumn);
        for (const auto& p : parts)
        {
            expect(p.kind == "bigger arrow" || p.kind == "smaller arrow" || p.kind == "side column" || p.kind == "dot",
                   "only the arrows at the edge: " + p.kind + " \"" + p.text + "\" at " + p.area.toString());
            expect(! p.text.containsAnyOf("0123456789"), "no digit: " + p.kind + " \"" + p.text + "\"");
        }
        expect(board.map().find("card.A.G1.arrow.pin") == nullptr, "no pin square");
        if (auto* grow = board.map().find("card.A.G1.grow"))
        {
            expect(grow->getHelpText().contains("All settings") && grow->getHelpText().contains("9 more"), "the hint says the count: " + grow->getHelpText());
            expect(grow->getHelpText().contains("pinned: Detune on knob 3"), "and the pinned name: " + grow->getHelpText());
        }
        beginTest(juce::String(look == 1 ? "Ice" : "Fresh") + ": no band pixel, the column's ground the plate's (2x)");
        panel.frameNow();
        const auto shot = board.createComponentSnapshot(card.toNearestInt().expanded(4), true, 2.0f);
        savePicture(*this, shot, "edge", look);
        // WP40: the column's ground away from its hair line, the arrow (0.25.0: one, on the column's middle) and the dot
        // (84), against the plate at the card's left edge (4 in, left of the screen and Fold), on the same line
        int differing = 0, checked = 0;
        for (const int y : { 8, 14, 20, 24, 72, 76, 92 })
            for (const int x : { 4, 10, 16 })
            {
                const int px = (juce::roundToInt(edgeColumn.getX() - card.getX()) + x + 4) * 2, py = (y + 4) * 2;
                const int refX = (4 + 4) * 2;
                const auto a = shot.getPixelAt(px, py), b = shot.getPixelAt(refX, py);
                ++checked;
                if (std::abs(a.getRed() - b.getRed()) + std::abs(a.getGreen() - b.getGreen()) + std::abs(a.getBlue() - b.getBlue()) > 6)
                    ++differing;
            }
        expectEquals(differing, 0, "of " + juce::String(checked) + " column pixels, none differs from the plate");
        synth.unpinKnob(2);
        panel.frameNow();
    }
};

static SideColumnEdgeTests sideColumnEdgeTests;

// ---- The lane's name strip, and compact read as folded ---------------------------------------------------------------

class SideColumnLaneTests final : public juce::UnitTest
{
public:
    SideColumnLaneTests() : juce::UnitTest("WP39: a lane's name strip folds and unfolds its cards; compact read as folded", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        strips();
        savedCompact();
    }

private:
    void strips()
    {
        using namespace column;
        auto o = column::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        const juce::StringArray strips { "rack.A.sources", "rack.A.filters", "rack.A.effects", "rack.M.effects" };
        const std::vector<juce::StringArray> cards { { "card.A.G1", "card.A.G2" }, { "card.A.P1" }, { "card.A.I1", "card.A.I2" }, { "card.M.F1" } };
        for (int i = 0; i < strips.size(); ++i)
        {
            beginTest(strips[i] + ": a click folds every card of the lane, again unfolds them; the lane and the window keep their height");
            // 0.32.0 (D647): the master Reverb loads normal at fewer knobs (the first card of its lane); were it folded, it
            // is opened first by its Open
            const bool master = strips[i] == "rack.M.effects";
            if (master && cardLine(panel, "card.M.F1").contains("(folded"))
            {
                (void) panel.clickForMcp("card.M.F1.open");
                panel.frameNow();
                expectEquals(sizeOf(panel, "card.M.F1"), juce::String("normal"), "the master Reverb opened");
            }
            const auto lane = areaOf(board, strips[i]);
            const int height = synth.getViewState().designHeight();
            expect(! lane.isEmpty(), strips[i] + " shows");
            expect(panel.clickForMcp(strips[i]).startsWith("Clicked"));
            panel.frameNow();
            for (const auto& c : cards[static_cast<std::size_t>(i)])
                expectEquals(sizeOf(panel, c), juce::String("folded"), c);
            expect(areaOf(board, strips[i]) == lane, "the lane's height kept: " + areaOf(board, strips[i]).toString());
            expectEquals(synth.getViewState().designHeight(), height, "the window's height kept");
            expect(lineOf(panel.describeForMcp(true), strips[i]).contains("every card folded"), "read_screen: " + lineOf(panel.describeForMcp(true), strips[i]));
            if (i < 2)
                expectEquals(sizeOf(panel, i == 0 ? "card.A.AMPEG" : "card.A.EG"), juce::String("normal"), "the envelope card never folds");
            expect(panel.clickForMcp(strips[i]).startsWith("Clicked"));
            panel.frameNow();
            // 0.32.0 (D647): unfolded, the lane's cards are laid out as a load lays them out: the master Reverb, the first
            // card of its lane, normal at the knobs that fit (it folds only if one knob does not)
            for (const auto& c : cards[static_cast<std::size_t>(i)])
                expect(sizeOf(panel, c) == "normal", c + " unfolded: " + cardLine(panel, c));
            expect(areaOf(board, strips[i]) == lane, "and again");
        }
        beginTest("One card folded by hand: the strip folds the rest; then all folded, it unfolds all");
        (void) panel.clickForMcp("card.A.G2.shrink");
        (void) panel.clickForMcp("rack.A.sources");
        panel.frameNow();
        expectEquals(sizeOf(panel, "card.A.G1"), juce::String("folded"));
        expectEquals(sizeOf(panel, "card.A.G2"), juce::String("folded"));
        (void) panel.clickForMcp("rack.A.sources");
        panel.frameNow();
        expectEquals(sizeOf(panel, "card.A.G1"), juce::String("normal"));
        expectEquals(sizeOf(panel, "card.A.G2"), juce::String("normal"));
    }

    void savedCompact()
    {
        beginTest("A saved compactCards state is read once as folded; Amp EG is not; nothing compact is written back");
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("coolsynth-wp39-view.settings");
        file.deleteFile();
        juce::PropertiesFile::Options options;
        options.applicationName = "wp39";
        options.filenameSuffix = ".settings";
        {
            juce::PropertiesFile saved(file, options);
            saved.setValue("view.compactCards", "A.G1 B.P2 A.AMP");
            saved.setValue("view.effectsFolded", true);
            coolsynth::ui::ViewState view;
            coolsynth::ui::restoreViewState(view, saved);
            expect(view.cardSizes.count("A.G1") == 1 && view.cardSizes["A.G1"] == 2, "A.G1 folded");
            expect(view.cardSizes.count("B.P2") == 1 && view.cardSizes["B.P2"] == 2, "B.P2 folded");
            expect(view.cardSizes.count("A.AMP") == 0, "Amp EG never folds");
            coolsynth::ui::storeViewState(view, saved);
            expect(saved.getValue("view.compactCards").isEmpty(), "compact written empty");
            expect(saved.getValue("view.effectSizes").contains("A.G1:2"), "the folded size kept: " + saved.getValue("view.effectSizes"));
            coolsynth::ui::ViewState again;
            coolsynth::ui::restoreViewState(again, saved);
            expect(again.cardSizes.count("A.G1") == 1 && again.cardSizes["A.G1"] == 2, "still folded after the round trip");
        }
        file.deleteFile();
    }
};

static SideColumnLaneTests sideColumnLaneTests;

// ---- A full effects row: the load's layout, then clicks (0.32.0; was the lane's own fold and Keep this size) -----------

class SideColumnEffectsTests final : public juce::UnitTest
{
public:
    SideColumnEffectsTests() : juce::UnitTest("WP39: a full effects lane laid out as a sound loads; then only clicks change a card (0.32.0)", "Interface") {}

    void runTest() override
    {
        using namespace column;
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = column::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        effects(synth, false, 6);
        loadLayout(panel, synth); // the row as a load of these six lays it out
        auto& board = panel.board();
        const auto folded = [&](int i) { return cardLine(panel, "card.A.I" + juce::String(i)).contains("(folded"); };

        // 0.32.0 (D647): laid out once: every card at four knobs, folded from the right while the row is over its 840,
        // then from the left a knob more each round while it fits: Reverb at six, the five after it folded (68 each)
        beginTest("Six layer effects loaded: the first at four knobs or more, the rest folded from the right, all within the lane");
        expect(! folded(1), "I1 open: " + cardLine(panel, "card.A.I1"));
        expect(knobsOf(panel, "card.A.I1") >= 4, "I1 at four knobs or more: " + cardLine(panel, "card.A.I1"));
        for (int i = 2; i <= 6; ++i)
            expect(folded(i), "I" + juce::String(i) + " folded: " + cardLine(panel, "card.A.I" + juce::String(i)));
        expect(areaOf(board, "card.A.I6").getRight() <= 888, "the last card within the left lane's 888: " + areaOf(board, "card.A.I6").toString());
        const juce::String laneFolded = "card.A.I2"; // the Delay: four settings on its card at least
        const auto parts = within(drawnOnBoard(board), areaOf(board, laneFolded).toFloat());
        expectEquals(juce::roundToInt(areaOf(board, laneFolded).toFloat().getWidth()), 68, "68 wide (0.29.0; was 58)");
        // 0.29.0 (D634): no side column on a folded card; its button under the picture reads "Open ›"
        const auto open = areaOf(board, laneFolded + ".fold");
        expect(! open.isEmpty() && areaOf(board, laneFolded).contains(open), "its Open on the folded card: " + open.toString());
        expect(! first(parts, "bigger arrow").has_value() && areaOf(board, laneFolded + ".grow").isEmpty(), "no strip on it");

        // 0.32.0 (D647): after the load only clicks change a card: one opened needs room, so the card touched longest ago
        // steps down (wide to four knobs, then folded); the one clicked last gives way last (Keep this size went)
        beginTest("Open on a folded card: it opens at four knobs; the card touched longest ago steps down to make room");
        expect(panel.clickForMcp(laneFolded + ".open").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(sizeOf(panel, laneFolded), juce::String("normal"), laneFolded + " opened");
        expectEquals(knobsOf(panel, laneFolded), 4, "at four knobs: " + cardLine(panel, laneFolded));
        expect(folded(1), "Reverb (I1), wide, stepped down to folded: " + cardLine(panel, "card.A.I1"));
        for (const int i : { 3, 4, 5, 6 })
            expect(folded(i), "I" + juce::String(i) + " still folded");
        expect(panel.clickForMcp("card.A.I1.open").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(sizeOf(panel, "card.A.I1"), juce::String("normal"), "I1 opened again, touched last");
        expect(folded(2), "I2, touched before it, folded: " + cardLine(panel, laneFolded));
        expect(areaOf(board, "card.A.I6").getRight() <= 888, "the row within its lane: " + areaOf(board, "card.A.I6").toString());
    }
};

static SideColumnEffectsTests sideColumnEffectsTests;

// ---- The x and Delete -----------------------------------------------------------------------------------------------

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
        cross(*o);
        keys(*o);
    }

private:
    bool crossDrawn(PanelEditor& panel, const juce::String& card)
    {
        using namespace column;
        auto* x = panel.board().map().find(card + ".clear");
        if (x == nullptr || ! x->isVisible())
            return false;
        for (const auto& p : paintedBy(*x))
            if (isCross(p))
                return true;
        return false;
    }

    /** The x as drawn: 0.29.0 (D634) its ink filled and noted "cross", nearer the top right (was the lettered "×"). */
    template <typename DrawnPart>
    static bool isCross(const DrawnPart& p)
    {
        return p.kind == "cross" || (p.kind == "text" && p.text == juce::String(juce::CharPointer_UTF8("\xc3\x97")));
    }

    void cross(column::Opened& o)
    {
        using namespace column;
        auto& panel = *o.panel;
        auto& board = panel.board();
        beginTest("At rest: no x drawn, its room kept; under the pointer it shows, the name not moving; with the focus too");
        panel.frameNow();
        const auto nameAt = areaOf(board, "card.A.G1.type");
        expect(board.map().find("card.A.G1.clear") != nullptr && shownOn(board.map().find("card.A.G1.clear"), &board), "its spot there");
        expect(! crossDrawn(panel, "card.A.G1"), "no x at rest");
        bool inStill = false;
        for (const auto& p : within(drawnOnBoard(board), areaOf(board, "card.A.G1.clear").toFloat()))
            inStill = inStill || isCross(p);
        expect(! inStill, "none in the kept picture");
        board.pointAtForTesting(board.map().find("card.A.G1.knob.2"));
        panel.frameNow();
        expect(crossDrawn(panel, "card.A.G1"), "the pointer on the card: the x");
        expect(! crossDrawn(panel, "card.A.G2"), "not on the card next to it");
        expect(areaOf(board, "card.A.G1.type") == nameAt, "the name in its place");
        expect(lineOf(panel.describeForMcp(true), "card.A.G1.clear").contains("drawn now"), lineOf(panel.describeForMcp(true), "card.A.G1.clear"));
        board.pointAtForTesting(nullptr);
        panel.frameNow();
        expect(! crossDrawn(panel, "card.A.G1"), "the pointer gone: none");
        if (auto* c = board.map().find("card.A.P1"))
            focus::moveTo(*c, focus::How::keys);
        panel.frameNow();
        expect(crossDrawn(panel, "card.A.P1"), "the focus on the Ladder: its x");
        focus::forgetForTesting();
        panel.frameNow();

        beginTest("None on a folded card nor on Amp EG; the opened card always shows it");
        (void) panel.clickForMcp("card.A.G2.shrink");
        board.pointAtForTesting(board.map().find("card.A.G2"));
        panel.frameNow();
        expect(! crossDrawn(panel, "card.A.G2"), "folded: none");
        board.pointAtForTesting(board.map().find("card.A.AMPEG"));
        panel.frameNow();
        expect(! crossDrawn(panel, "card.A.AMPEG"), "Amp EG: none");
        board.pointAtForTesting(nullptr);
        (void) panel.clickForMcp("card.A.G2.open"); // 0.29.0: a folded card opens by its Open (was its bigger arrow)
        panel.frameNow();
        // 0.32.0 (D647): the full view (was the raised card) by the side column's clicks; its x closes it
        expect(openFull(panel, "card.A.G1"), "VA 1's full view");
        bool opened = false;
        for (const auto& p : drawnOnBoard(board))
            opened = opened || (isCross(p) && areaOf(board, "card.A.G1.opened").toFloat().contains(p.area.getCentre()));
        expect(opened, "the opened card's x");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        // VA 1 widened on the way, VA 2 stepped down: opened again for the keys below
        if (cardLine(panel, "card.A.G2").contains("(folded"))
            (void) panel.clickForMcp("card.A.G2.open");
        panel.frameNow();
    }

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

// ---- The way mark, the MCP's names, the Arp's arrows ------------------------------------------------------------------

class SideColumnNamesTests final : public juce::UnitTest
{
public:
    SideColumnNamesTests() : juce::UnitTest("WP39: the way mark on the bigger arrow, the MCP's names and the Play view's Arp", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        way();
        arp();
    }

private:
    void way()
    {
        using namespace column;
        auto o = column::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        beginTest("A hidden setting pinned: pointing at its knob rings the card's bigger arrow");
        synth.pinToKnob("pA.g1.p4", 2);
        if (! synth.getViewState().macrosShown())
            (void) panel.clickForMcp("pinned");
        panel.frameNow();
        board.pointAtForTesting(board.map().find("macro.3"));
        panel.frameNow();
        std::vector<kit::DrawnPart> rings;
        for (const auto& p : drawnOnBoard(board))
            if (p.kind == "hover ring" && p.text == "arrow")
                rings.push_back(p);
        expectEquals(static_cast<int>(rings.size()), 1, "one ring on an arrow (" + board.hoverRingsShown() + ")");
        if (! rings.empty())
            expect(rings[0].area.intersects(areaOf(board, "card.A.G1.grow").toFloat()), "on the bigger arrow: " + rings[0].area.toString());
        expect(board.hoverRingsShown().contains("card.A.G1.grow"), "read_screen names it: " + board.hoverRingsShown());
        board.pointAtForTesting(nullptr);
        synth.unpinKnob(2);

        beginTest("The MCP: .grow, .shrink, .arrow and .more, .clear's words, the server's text, read_screen's sizes");
        const auto screen = panel.describeForMcp(true);
        for (const auto& card : fourCards)
        {
            expect(board.map().find(card + ".grow") != nullptr && board.map().find(card + ".shrink") != nullptr, card + ": .grow and .shrink");
            expect(board.map().find(card + ".shrink") == board.map().find(card + ".fold"), card + ".shrink is .fold (0.25.0)");
            expect(board.map().find(card + ".arrow") == board.map().find(card + ".grow"), card + ".arrow is .grow");
            expect(board.map().find(card + ".more") == board.map().find(card + ".grow"), card + ".more is .grow");
            // 0.32.0 (D647): the master Reverb, the first card of its lane, loads normal at the knobs that fit
            expect(lineOf(screen, card).contains("(normal"), "read_screen's size: " + lineOf(screen, card));
        }
        expect(lineOf(screen, "card.A.G1.clear").contains("drawn while the pointer is on the card"), lineOf(screen, "card.A.G1.clear"));
        // 0.25.0 (D604): .shrink is Fold's second name, read_screen lists Fold
        expect(lineOf(screen, "card.A.G1.fold").contains("Fold"), lineOf(screen, "card.A.G1.fold"));
        expect(lineOf(screen, "card.A.G1.grow").contains("bigger arrow"), lineOf(screen, "card.A.G1.grow"));
        expect(panel.clickForMcp("card.A.G1.compact").startsWith("Nothing called"), "no .compact: " + panel.clickForMcp("card.A.G1.compact"));
    }

    void arp()
    {
        using namespace column;
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Arp")));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        // 0.25.0 (D604): the closed lid's Arp is the Play view's Arp lane, full width, all fourteen always shown; its two
        // arrows (closed.arp.grow, .more, .shrink) went with the more and fewer tab
        const bool playWasShown = o->synth->getViewState().playOpen;
        if (! playWasShown)
            (void) panel.clickForMcp("view.play");
        panel.frameNow();
        auto& arps = board.arpBox();
        beginTest("The Play view's Arp: all fourteen settings shown; its side column's arrow opens its full view (0.32.0)");
        expect(arps.isVisible(), "the Play lanes shown");
        expect(arps.arpOnShown(), "the arp on");
        for (const auto* gone : { "closed.arp.grow", "closed.arp.more", "closed.arp.shrink" })
            expect(board.map().find(gone) == nullptr, juce::String(gone) + " went");
        const auto knobs = arps.knobs();
        expect(static_cast<int>(knobs.size()) >= coolsynth::panel::ArpBox::arpKnobCount, "its knobs");
        for (int i = 0; i < coolsynth::panel::ArpBox::arpKnobCount && i < static_cast<int>(knobs.size()); ++i)
            expect(shownOn(knobs[static_cast<std::size_t>(i)], &board), "the Arp's knob " + juce::String(i + 1) + " shown");
        // 0.32.0 (D647): the Arp card has a card's side column again, 21 wide at its right, one "›" (not dimmed) that
        // opens its full view ("arp.more", "arp.full"); ×, Escape or the dimmed rows close it
        const auto card = arps.arpCard() + arps.getPosition().toFloat();
        const juce::Rectangle<float> edgeColumn { card.getRight() - 21.0f, card.getY(), 21.0f, card.getHeight() };
        int columns = 0, bigger = 0, smaller = 0;
        for (const auto& p : within(drawnOnBoard(board), edgeColumn))
        {
            columns += p.kind == "side column" ? 1 : 0;
            smaller += p.kind == "smaller arrow" ? 1 : 0;
            if (p.kind == "bigger arrow")
            {
                ++bigger;
                expect(p.text != "dimmed", "its arrow not dimmed");
            }
        }
        expectEquals(columns, 1, "one side column at the Arp card's right edge");
        expectEquals(bigger, 1, "one bigger arrow in it");
        expectEquals(smaller, 0, "no smaller arrow");
        const auto more = areaOf(board, "arp.more").toFloat();
        expect(std::abs(more.getWidth() - 21.0f) <= 1.0f && std::abs(more.getRight() - card.getRight()) <= 1.0f,
               "arp.more the column, 21 wide at the card's right: " + more.toString() + " on " + card.toString());
        expect(panel.clickForMcp("arp.more").startsWith("Clicked"));
        panel.frameNow();
        expect(arps.fullShown() == coolsynth::panel::ArpBox::Full::arp, "the Arp's full view");
        expect(! areaOf(board, "arp.full").isEmpty(), "arp.full shown");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        expect(arps.fullShown() == coolsynth::panel::ArpBox::Full::none, "Escape closed it");
        if (! playWasShown)
            (void) panel.clickForMcp("view.editor"); // the computer's views as they were (0.32.0: Play and Editor a pair)
    }
};

static SideColumnNamesTests sideColumnNamesTests;

// ---- Pictures ---------------------------------------------------------------------------------------------------------

class SideColumnSnapshotTests final : public juce::UnitTest
{
public:
    SideColumnSnapshotTests() : juce::UnitTest("PanelSnapshot (0.12.0, WP39): the side column and the x", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            sizes(look);
            arpArrows(look);
        }
    }

private:
    juce::Image whole(PanelEditor& panel)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
    }

    void sizes(int look)
    {
        using namespace column;
        beginTest("panel-wp39-sizes, -effects and -x");
        auto o = column::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        (void) panel.clickForMcp("card.A.G2.shrink");
        (void) panel.clickForMcp("card.A.I2.shrink");
        panel.frameNow();
        // 0.32.0 (D647): VA 1's full view over the dimmed rows (was the Ladder's raised card; the Ladder shows all it has)
        expect(openFull(panel, "card.A.G1"), "VA 1's full view");
        savePicture(*this, whole(panel), "sizes", look);
        (void) panel.clickForMcp("escape");
        (void) panel.clickForMcp("card.A.G2.grow");
        (void) panel.clickForMcp("card.A.I2.grow");
        effects(*o->synth, false, 6);
        effects(*o->synth, true, 6);
        loadLayout(panel, *o->synth); // 0.32.0: the rows as a load of these lays them out (the master's in halves)
        savePicture(*this, whole(panel), "effects", look);
        effects(*o->synth, false, 2);
        effects(*o->synth, true, 2);
        board.pointAtForTesting(board.map().find("card.A.G1.knob.2"));
        savePicture(*this, whole(panel), "x", look);
        board.pointAtForTesting(nullptr);
    }

    void arpArrows(int look)
    {
        using namespace column;
        // 0.25.0 (D604): the Play view's Arp lane, all fourteen shown; -arp-open went with the closed lid's arrows
        beginTest("panel-wp39-arp: the Play view's Arp lane");
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Arp")));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        panel.board().setSkin(look, true);
        const bool playWasShown = o->synth->getViewState().playOpen;
        if (! playWasShown)
            (void) panel.clickForMcp("view.play");
        savePicture(*this, whole(panel), "arp", look);
        if (! playWasShown)
            (void) panel.clickForMcp("view.editor"); // the computer's views as they were (0.32.0: Play and Editor a pair)
    }
};

static SideColumnSnapshotTests sideColumnSnapshotTests;
