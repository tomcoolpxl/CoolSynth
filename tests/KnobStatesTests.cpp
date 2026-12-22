// The knob's states and the tab row of 0.10.0 (WP29 bundle 5, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md,
// "Knobs", "The knob's box and drag to modulate", "The tab row", "Settled details"; the drawing's knob(), knobWords(),
// badge(), tabRow(), floatPlate() and knobBox()): MIDI learn's Learn tag (WP36: no amber ring on a knob) and the
// read_screen word "learning"; the knob's box beside the knob (its left 34 after the knob's middle, its top 30 over it),
// its tail, flipped left at the panel's edge; the card in hand's ink frame with its badges 1 to 8 (WP36: rounded
// squares), gone with the controller; the tab row
// at 172, its wells 58, 58 and 50 wide, the other layer's hairline box with "Edit". Read through the map, the drawn
// parts (kit::listDrawnParts) and the pixels of a snapshot, in both looks. Groups "Knob states (0.10.0): ..." and
// "Tab row (0.10.0): ...". The processors and editors live on the heap (MSVC Debug frames).

#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/BarDraw.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Skin.h"

namespace
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Section;

    int soundCalled(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct Rig
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The editor on Supersaw, the lid open on layer A's tab, the Macros strip closed; no panel: null. */
    Rig openOnLayerA()
    {
        Rig r;
        r.synth = std::make_unique<SynthAudioProcessor>();
        r.synth->setCurrentProgram(juce::jmax(0, soundCalled("Supersaw")));
        r.synth->getViewState().macrosOpen = false;
        r.editor.reset(r.synth->createEditorAndMakeActive());
        r.panel = dynamic_cast<PanelEditor*>(r.editor.get());
        if (r.panel != nullptr)
        {
            if (! r.synth->getViewState().lidOpen)
                (void) r.panel->clickForMcp("lid");
            (void) r.panel->clickForMcp("tab.layerA");
            r.panel->board().viewChanged();
            r.panel->frameNow();
        }
        return r;
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::String lineOf(const juce::String& text, const juce::String& start)
    {
        return text.fromFirstOccurrenceOf(start, true, false).upToFirstOccurrenceOf("\n", false, false);
    }

    struct Drawn
    {
        juce::String kind, text;
        juce::Rectangle<float> area; // in the board
    };

    /** What every visible component under `top` (the whole board when null) draws, in the board's pixels. */
    std::vector<Drawn> drawnOn(coolsynth::panel::Board& board, const juce::Component* top = nullptr)
    {
        std::vector<Drawn> out;
        std::vector<coolsynth::kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            const auto at = board.getLocalPoint(&c, juce::Point<int>()).toFloat();
            list.clear();
            coolsynth::kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                if (auto* s = dynamic_cast<Section*>(&c))
                    s->paintStill(g);
                else
                    c.paint(g);
            }
            coolsynth::kit::listDrawnParts(nullptr);
            for (const auto& p : list)
                out.push_back({ p.kind, p.text, p.area + at });
            for (auto* child : c.getChildren())
                visit(*child);
        };
        if (top != nullptr)
            visit(*const_cast<juce::Component*>(top));
        else
            for (auto* child : board.getChildren())
                visit(*child);
        return out;
    }

    std::vector<Drawn> ofKind(const std::vector<Drawn>& parts, const juce::String& kind, std::function<bool(const Drawn&)> keep = nullptr)
    {
        std::vector<Drawn> out;
        for (const auto& p : parts)
            if (p.kind == kind && (keep == nullptr || keep(p)))
                out.push_back(p);
        std::sort(out.begin(), out.end(), [](const Drawn& a, const Drawn& b) { return a.area.getX() < b.area.getX(); });
        return out;
    }

    juce::Image snapshotOf(PanelEditor& panel)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
    }

    /** The largest difference of the three channels. */
    int distance(juce::Colour a, juce::Colour b)
    {
        return juce::jmax(std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()), std::abs(a.getBlue() - b.getBlue()));
    }

    /** The pixel nearest `wanted` in `area` of the image, and how near. */
    int nearestIn(const juce::Image& image, juce::Rectangle<int> area, juce::Colour wanted)
    {
        int best = 999;
        area = area.getIntersection(image.getBounds());
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                best = juce::jmin(best, distance(image.getPixelAt(x, y), wanted));
        return best;
    }

    juce::Rectangle<float> boardArea(coolsynth::panel::Board& board, const juce::Component* c)
    {
        return c != nullptr && c->getParentComponent() != nullptr ? board.getLocalArea(c->getParentComponent(), c->getBounds()).toFloat() : juce::Rectangle<float>();
    }
}

/* MIDI learn waiting (D489, WP29): a 34 by 11 amber tag "Learn" in its value line, lettered in the amber's ink (WP36:
   no amber ring round the knob any more); read_screen says "learning" on the knob's line, on a card's knob and a top
   card's slider alike (0.25.0, D604: the Always knobs became sliders); Escape takes it away. */
class KnobLearnStateTests final : public juce::UnitTest
{
public:
    KnobLearnStateTests() : juce::UnitTest("Knob states (0.10.0): MIDI learn's Learn tag (WP36: no amber ring)", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A card's knob waiting for MIDI learn: the Learn tag, no ring, \"learning\" on read_screen; Escape ends it");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        auto* cutoff = dynamic_cast<Knob*>(board.map().find("card.A.P1.knob.1"));
        expect(cutoff != nullptr && shownOn(cutoff, &board), "P1's first knob shown");
        if (cutoff == nullptr)
            return;
        expect(! lineOf(panel.describeForMcp(true), "  card.A.P1.knob.1:").contains("learning"), "not learning before");
        expect(panel.clickForMcp("card.A.P1.knob.1.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("card.A.P1.knob.1.menu.MIDI learn").startsWith("Clicked"));
        panel.frameNow();
        expect(cutoff->learning(), "learn waits for it");
        const auto line = lineOf(panel.describeForMcp(true), "  card.A.P1.knob.1:");
        logMessage(line);
        expect(line.contains("learning"), "read_screen: " + line);
        const auto centre = board.getLocalPoint(cutoff, cutoff->centre());
        const auto parts = drawnOn(board, cutoff);
        // WP36 (D535): no amber ring round the knob any more; the Learn tag says it
        expect(ofKind(parts, "learn ring").empty(), "no learn ring (WP36)");
        const auto tags = ofKind(parts, "tag", [](const Drawn& d) { return d.text == "Learn"; });
        expectEquals(static_cast<int>(tags.size()), 1, "the Learn tag");
        const auto number = cutoff->numberArea() + board.getLocalPoint(cutoff, juce::Point<int>()).toFloat();
        if (! tags.empty())
        {
            const auto t = tags[0].area;
            logMessage("the Learn tag at " + t.toString() + ", the value line " + number.toString());
            expectWithinAbsoluteError(t.getWidth(), 34.0f, 0.6f, "34 wide");
            expectWithinAbsoluteError(t.getHeight(), 11.0f, 0.6f, "11 high");
            expectWithinAbsoluteError(t.getCentreX(), centre.x, 0.6f, "under the knob's middle");
            expectWithinAbsoluteError(t.getCentreY(), number.getCentreY(), 1.0f, "in the value line");
        }
        for (int look = 0; look < 2; ++look)
        {
            board.setSkin(look, true);
            const auto& p = board.skin().colours;
            const auto image = snapshotOf(panel);
            const juce::String which = look == 0 ? "Fresh" : "Ice";
            // where the old ring's top was (r 21.5): no amber (WP36)
            const auto top = juce::Rectangle<int>(juce::roundToInt(centre.x) - 3, juce::roundToInt(centre.y - 23.0f), 6, 3);
            const int ring = nearestIn(image, top, p.amber);
            expect(ring > 40, which + ": no amber ring over the knob (" + juce::String(ring) + ")");
            if (! tags.empty())
            {
                const auto t = tags[0].area.toNearestInt();
                const int ground = nearestIn(image, { t.getX() + 1, t.getCentreY() - 1, 3, 3 }, p.amber);
                expect(ground <= 6, which + ": the tag's ground in the amber (" + juce::String(ground) + ")");
                const int ink = nearestIn(image, t.reduced(4, 2), p.amberInk);
                expect(ink <= 40, which + ": its word in the amber's ink (" + juce::String(ink) + ")");
            }
        }
        board.setSkin(0, true);
        logMessage("Escape: " + panel.clickForMcp("escape"));
        panel.frameNow();
        expect(! cutoff->learning(), "Escape: no longer waiting");
        expect(! lineOf(panel.describeForMcp(true), "  card.A.P1.knob.1:").contains("learning"), "read_screen: no longer learning");
        expect(ofKind(drawnOn(board, cutoff), "tag", [](const Drawn& d) { return d.text == "Learn"; }).empty(), "the Learn tag gone");

        beginTest("A top card's slider (Brightness, 0.25.0; was an Always knob) waiting for MIDI learn: its read_screen line says \"learning\" too");
        {
            auto* brightness = dynamic_cast<Knob*>(board.map().find("brightness"));
            expect(brightness != nullptr, "Brightness");
            expect(panel.clickForMcp("brightness.menu").startsWith("Clicked"), "its menu");
            expect(panel.clickForMcp("brightness.menu.MIDI learn").startsWith("Clicked"), "MIDI learn");
            panel.frameNow();
            const auto l = lineOf(panel.describeForMcp(true), "  brightness:");
            logMessage(l);
            expect(brightness != nullptr && brightness->learning(), "waiting");
            expect(l.contains("learning"), "read_screen: " + l);
            expect(! lineOf(panel.describeForMcp(true), "  card.A.P1.knob.1:").contains("learning"), "only the knob waited for");
            (void) panel.clickForMcp("escape");
            panel.frameNow();
        }
        rig.editor.reset();
    }
};

/* The knob's box (D489, WP29's knobBox()): beside the knob, its plate's left 34 after the knob's middle and its top 30
   over it, 320 wide, 46 + 26 per row + 8 + 29.5 high; its tail 10 by 16 on the knob's middle; at the panel's right edge
   (its right past 1272) it flips to the knob's left, its right 34 before the knob's middle. The foot's links from the
   left in the drawing's order, 16 apart. */
class KnobBoxStateTests final : public juce::UnitTest
{
public:
    KnobBoxStateTests() : juce::UnitTest("Knob states (0.10.0): the knob's box beside the knob, its tail, flipped at the edge", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The box beside the knob: 34 after its middle, 30 over it, 320 wide, its tail on the knob's middle");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        auto& box = board.rack().box();
        const auto check = [&](const juce::String& knobName, bool wantLeft)
        {
            auto* knob = dynamic_cast<Knob*>(board.map().find(knobName));
            expect(knob != nullptr && shownOn(knob, &board), knobName + " shown");
            if (knob == nullptr)
                return;
            expect(panel.clickForMcp(knobName + ".name").startsWith("Clicked"), knobName + "'s name");
            panel.frameNow();
            expect(box.isOpen(), "the box open");
            const auto c = board.getLocalPoint(knob, knob->centre());
            const auto plates = ofKind(drawnOn(board, &box), "plate");
            expect(! plates.empty(), "its plate");
            if (plates.empty())
                return;
            const auto plate = plates[0].area;
            const int rows = juce::jmax(1, static_cast<int>(box.rows().size()));
            logMessage(knobName + ": the knob's middle " + c.toString() + ", the plate " + plate.toString() + ", the tail " + box.tailArea().toString()
                       + ", " + juce::String(rows) + " row(s)");
            expectWithinAbsoluteError(plate.getWidth(), 320.0f, 0.01f, "320 wide");
            expectWithinAbsoluteError(plate.getHeight(), 46.0f + 26.0f * static_cast<float>(rows) + 8.0f + 29.5f, 0.01f, "46 + 26 a row + 8 + 29.5 high");
            if (wantLeft)
                expectWithinAbsoluteError(plate.getRight(), c.x - 34.0f, 0.6f, knobName + ": flipped, its right 34 before the knob's middle");
            else
                expectWithinAbsoluteError(plate.getX(), c.x + 34.0f, 0.6f, knobName + ": its left 34 after the knob's middle");
            expectWithinAbsoluteError(plate.getY(), c.y - 30.0f, 0.6f, knobName + ": its top 30 over the knob's middle");
            const auto tail = box.tailArea().toFloat();
            expect(! tail.isEmpty(), "a tail");
            expectWithinAbsoluteError(tail.getWidth(), 10.0f, 0.01f, "the tail 10 wide");
            expectWithinAbsoluteError(tail.getHeight(), 16.0f, 0.01f, "16 high");
            expectWithinAbsoluteError(tail.getCentreY(), c.y, 0.6f, "on the knob's middle");
            if (wantLeft)
                expectWithinAbsoluteError(tail.getX(), plate.getRight() - 1.0f, 1.0f, "out of the plate's right side");
            else
                expectWithinAbsoluteError(tail.getX(), plate.getX() - 9.0f, 1.0f, "out of the plate's left side");
            expect(box.tailPointsLeft() == ! wantLeft, "the tail toward the knob");
            expect(knob->boxOpen(), "the knob knows its box is open");
            expect(ofKind(drawnOn(board, knob), "box ring").empty(), "WP36: no ring drawn round the knob");
            const auto said = lineOf(panel.describeForMcp(true), "  the knob's box");
            expect(said.contains(wantLeft ? "to its left" : "to its right"), said);
            // the foot's links from the left, in the drawing's order; WP41: the designer's small buttons, 6 apart, the first at
            // the box's 13
            auto* matrix = board.map().find("box.matrix");
            auto* reset = board.map().find("box.reset");
            auto* removeAll = board.map().find("box.removeAll");
            expect(matrix != nullptr && reset != nullptr && removeAll != nullptr, "the foot's links");
            if (matrix != nullptr && reset != nullptr && removeAll != nullptr)
            {
                const auto m = boardArea(board, matrix), r = boardArea(board, reset), a = boardArea(board, removeAll);
                expectWithinAbsoluteError(m.getX(), plate.getX() + 13.0f, 1.0f, "Show in the Matrix at the left");
                const auto before = removeAll->isVisible() ? a : m;
                if (removeAll->isVisible())
                    expectWithinAbsoluteError(a.getX(), m.getRight() + 6.0f, 1.0f, "Remove all 6 after it");
                expectWithinAbsoluteError(r.getX(), before.getRight() + 6.0f, 1.0f, "Reset value 6 after");
                expect(m.getHeight() == 14 && r.getHeight() == 14, "14 high, the small buttons (WP41)");
            }
            box.close();
            panel.frameNow();
            expect(box.tailArea().isEmpty() && ! knob->boxOpen(), "closed: the tail goes");
        };
        check("card.A.P1.knob.1", false);
        beginTest("The box flips to the knob's left at the panel's right edge (the Amp card's knob)");
        check("card.A.AMP.knob.2", true);
        rig.editor.reset();
    }
};

/* The card in hand (WP29, WP27 finding 2): with a controller set up, the chosen card is the only ink frame (WP36: 2 wide
   inside its plate) and its knobs carry the badges 1 to 8 at the knob's top right. WP36: a 13 rounded square filled in
   the card's colour with a 1.5 ink edge and the number in ink, 12 right of the knob's middle and 28 over it (was the
   drawing's badge(): 13 round in ink, the number in the card's colour, 9 right and 25 over). The controller unplugged:
   frame and badges go. */
class CardInHandStateTests final : public juce::UnitTest
{
public:
    CardInHandStateTests() : juce::UnitTest("Knob states (0.10.0): the card in hand, its ink frame and badges 1 to 8", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A controller set up: the chosen card's ink frame, its knobs' badges at their top right; unplugged, both go");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        auto& model = rig.synth->getInterfaceModel();
        model.setHardwareConnected(true);
        expect(panel.clickForMcp("card.A.P1").startsWith("Clicked"), "P1 in hand");
        panel.frameNow();
        auto parts = drawnOn(board);
        const auto frames = ofKind(parts, "outline");
        expectEquals(static_cast<int>(frames.size()), 1, "one ink frame on the panel");
        auto badges = ofKind(parts, "badge");
        int numbered = 0;
        for (int n = 1; n <= 8; ++n)
        {
            auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.P1.knob." + juce::String(n)));
            if (knob == nullptr || ! shownOn(knob, &board) || knob->controllerMarksShown().isEmpty() || ! knob->controllerMarksShown()[0].containsOnly("0123456789"))
                continue;
            ++numbered;
            const auto number = knob->controllerMarksShown()[0];
            const auto c = board.getLocalPoint(knob, knob->centre());
            const Drawn* found = nullptr;
            for (const auto& b : badges)
                if (b.text == number)
                    found = &b;
            expect(found != nullptr, "knob " + juce::String(n) + ": its badge " + number);
            if (found == nullptr)
                continue;
            logMessage("knob " + juce::String(n) + " at " + c.toString() + ": badge " + number + " at " + found->area.toString());
            expectWithinAbsoluteError(found->area.getWidth(), 13.0f, 0.01f, "13 across");
            expectWithinAbsoluteError(found->area.getHeight(), 13.0f, 0.01f, "13 high");
            // WP36: 12 right of the knob's middle and 28 over it (were 9 and 25), off the larger ring
            expectWithinAbsoluteError(found->area.getX(), c.x + 12.0f, 0.6f, "12 right of the knob's middle");
            expectWithinAbsoluteError(found->area.getY(), c.y - 28.0f, 0.6f, "28 over it");
        }
        expect(numbered >= 4, "the card's knobs numbered: " + juce::String(numbered));
        for (int look = 0; look < 2; ++look)
        {
            board.setSkin(look, true);
            const auto image = snapshotOf(panel);
            const auto& p = board.skin().colours;
            // WP36: a rounded square filled in the card's colour, its 1.5 edge and its number in ink (was a circle in ink,
            // its number in the card's colour)
            for (const auto& b : badges)
            {
                const auto a = b.area.toNearestInt();
                expect(nearestIn(image, a.withSizeKeepingCentre(3, 3).translated(-4, 0), p.plate) <= 6, "badge " + b.text + ": filled in the card's colour");
                expect(nearestIn(image, { a.getX(), a.getCentreY() - 1, 2, 3 }, p.ink) <= 12, "badge " + b.text + ": its edge in ink");
                expect(nearestIn(image, a.reduced(3), p.ink) <= 50, "badge " + b.text + ": its number in ink");
            }
        }
        board.setSkin(0, true);
        model.setHardwareConnected(false);
        panel.frameNow();
        parts = drawnOn(board);
        expect(ofKind(parts, "outline").empty(), "unplugged: no frame");
        expect(ofKind(parts, "badge").empty(), "and no badge");
        rig.editor.reset();
    }
};

/* The bar's left plate (0.25.0, D604; was WP29's tabRow(), WP40's tab row): Layer A and Layer B as one joined pair (1
   apart), Matrix 8 after, Copy to B 8 after it (94 wide), each 28 high on the bar's button line (topLayout::buttonTop,
   247), from the plate's 16 and its padding 5; the plate 38 high at 242, 308 wide as it opens (topLayout::leftPlateWidth),
   wider with a Solo or Muted tag (at most 397), ending 5 after Copy. The chosen tab filled in tabOn with its lettering in
   tabOnInk, the others in the cap's colour. Balance, Detune and Spread left the row for the top card's sliders, and the
   other layer's box went (D604). */
class TabRowStateTests final : public juce::UnitTest
{
public:
    TabRowStateTests() : juce::UnitTest("Tab row (0.10.0): the tabs, the wells, the other layer's box", "Interface") {}

    void runTest() override
    {
        namespace tl = coolsynth::panel::topLayout;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The bar's left plate: the tabs at 247, 28 high, from x 21, the pair 1 apart, Matrix and Copy 8 after; the plate 308 (0.25.0)");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        auto& map = board.map();
        auto& model = rig.synth->getInterfaceModel();
        const auto area = [&](const juce::String& n) { return boardArea(board, map.find(n)); };
        const auto measure = [&](const juce::String& when)
        {
            // 0.32.0 (D647): the navigation row: Layer A and Layer B joined (1 apart) on the first plate, Matrix on its own
            // plate 12 after it; Copy to B went into the layer button's menu
            const auto a = area("tab.layerA"), b = area("tab.layerB"), m = area("tab.matrix");
            const auto plate = board.getLocalArea(&board.editor(), board.editor().plates().front());
            logMessage(when + ": tabs " + a.toString() + ", " + b.toString() + ", " + m.toString() + ", the first plate " + plate.toString());
            expectEquals(a.getX(), tl::left + tl::barPad, when + ": Layer A 5 into the row");
            for (const auto& t : { a, b, m })
            {
                expectEquals(t.getY(), tl::buttonTop, when + ": a button on the button line");
                expectEquals(t.getHeight(), tl::buttonHeight, when + ": 28 high");
            }
            expectEquals(b.getX(), a.getRight() + 1.0f, when + ": Layer B joined to A, 1 after");
            expectEquals(m.getX(), b.getRight() + tl::barPad + tl::navGroupGap + tl::barPad, when + ": Matrix on the next plate");
            expect(map.find("tab.copy") == nullptr, when + ": no Copy to B button");
            expectEquals(plate.getX(), tl::left, when + ": the plate from the left line");
            expectEquals(plate.getY(), tl::barTop, when + ": the plate on the bar's top");
            expectEquals(plate.getHeight(), tl::barPlateHeight, when + ": 38 high");
            expectWithinAbsoluteError(plate.getRight(), b.getRight() + tl::barPad, 0.51f, when + ": the plate 5 after Layer B");
            // nothing else of the old row on it: the layer settings are the top card's sliders, the other layer's box gone
            const auto parts = drawnOn(board, &board.editor());
            expect(ofKind(parts, "well").empty(), when + ": no wells on the bar's left plate");
            expect(map.find("tab.other") == nullptr, when + ": no other layer's box");
        };
        measure("as it opens");
        const float openedWidth = board.editor().plates().front().getWidth();

        // 0.32.0 (D647): the navigation row's buttons are all filled in the button's colour; the chosen one says so by
        // its light (lit in the lamp's pink, the others dark), 7 across, its centre 14 in on the button's middle
        beginTest("The chosen layer's light lit, the other's dark; both filled in the button's colour, lettered in its ink; both looks");
        for (int look = 0; look < 2; ++look)
        {
            board.setSkin(look, true);
            const auto image = snapshotOf(panel);
            const auto& p = board.skin().colours;
            const juce::String which = look == 0 ? "Fresh" : "Ice";
            const auto a = area("tab.layerA").toNearestInt(), b = area("tab.layerB").toNearestInt();
            namespace bar = coolsynth::kit::bar;
            expect(distance(image.getPixelAt(a.getX() + 4, a.getCentreY()), p.button) <= 4, which + ": Layer A filled in the button's colour");
            expect(distance(image.getPixelAt(b.getRight() - 4, b.getCentreY()), p.button) <= 4, which + ": Layer B filled in the button's colour");
            expect(distance(image.getPixelAt(a.getX() + 14, a.getY() + 14), bar::colour::lamp(true)) <= 12, which + ": Layer A's light lit");
            expect(distance(image.getPixelAt(b.getX() + 14, b.getY() + 14), bar::colour::lamp(false)) <= 12, which + ": Layer B's light dark");
            expect(nearestIn(image, a.withTrimmedLeft(22).reduced(0, 7), p.buttonInk) <= 40, which + ": Layer A lettered in the button's ink");
        }
        board.setSkin(0, true);

        beginTest("Solo on a tab: its tag drawn; the tabs share one top and bottom; the plate wider, at most 397");
        {
            model.doLayerAction(6, 0);
            panel.frameNow();
            const auto parts = drawnOn(board, &board.editor());
            expect(! ofKind(parts, "tag", [](const Drawn& d) { return d.text == "Solo"; }).empty(), "Solo on Layer A");
            expect(! ofKind(parts, "tag", [](const Drawn& d) { return d.text == "Muted"; }).empty(), "Muted on Layer B");
            measure("Solo on A");
            const auto plate = board.editor().plates().front();
            expect(plate.getWidth() > openedWidth && plate.getWidth() <= openedWidth + 100.0f, "Solo on A: the layers' plate wider: " + plate.toString());
            model.doLayerAction(6, 0);
            panel.frameNow();
        }
        rig.editor.reset();
    }
};

/* 0.10.1, TODO 66's loose ends of 0.10.0: Balance, Detune and Spread show MIDI learn (the amber ring round the well,
   which WP36 keeps there though a knob has none now, and the Learn tag, "learning" on read_screen; 0.25.0, D604: they
   are the top card's sliders, the amber outline round the groove, the tag in the value's place); a modulated knob beside a long neighbour (Cutoff beside Resonance): WP36
   has no "+N" count (0.10.1 moved the name left for it), so the rest dot shows and both names stand whole; the type
   list's head names the module; an off card's screen glass at 0.4 over the card (WP36: the glass a gradient, so
   compared with the lit glass at the same spot), so Ice's turns grey; a level source's words in the name column's type. */
class LayerSettingLearnTests final : public juce::UnitTest
{
public:
    LayerSettingLearnTests() : juce::UnitTest("Knob states (0.10.1): MIDI learn on Balance, Detune and Spread", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Balance, Detune and Spread waiting for MIDI learn: the amber ring, the Learn tag, \"learning\"; Escape ends it");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        for (const char* name : { "tab.balance", "tab.detune", "tab.spread" })
        {
            const juce::String n(name);
            auto* setting = board.map().find(n);
            expect(shownOn(setting, &board), n + " shown");
            if (setting == nullptr)
                continue;
            expect(! lineOf(panel.describeForMcp(true), "  " + n + ":").contains("learning"), n + ": not learning before");
            expect(panel.clickForMcp(n + ".menu").startsWith("Clicked"), n + ": its menu");
            expect(panel.clickForMcp(n + ".menu.MIDI learn").startsWith("Clicked"), n + ": MIDI learn");
            panel.frameNow();
            const auto line = lineOf(panel.describeForMcp(true), "  " + n + ":");
            logMessage(line);
            expect(line.contains("learning"), n + ": read_screen says learning: " + line);
            // 0.25.0 (D604): a slider on the top card (was a well in the lid's tab row): the amber outline round its
            // groove, the Learn tag in its value's place
            auto* slider = dynamic_cast<Knob*>(setting);
            expect(slider != nullptr && slider->placement.has_value(), n + ": a placed slider");
            if (slider == nullptr || ! slider->placement.has_value())
                continue;
            const auto parts = drawnOn(board, setting);
            const auto rings = ofKind(parts, "learn ring");
            const auto tags = ofKind(parts, "tag", [](const Drawn& d) { return d.text == "Learn"; });
            expectEquals(static_cast<int>(rings.size()), 1, n + ": one learn ring");
            expectEquals(static_cast<int>(tags.size()), 1, n + ": the Learn tag");
            const auto whole = boardArea(board, setting);
            const auto groove = board.getLocalArea(slider, slider->placement->track);
            const auto number = board.getLocalArea(slider, slider->numberArea());
            if (! rings.empty())
            {
                expect(whole.contains(rings[0].area.expanded(0.99f)), n + ": the ring and its 2 px stroke inside the setting: " + rings[0].area.toString() + " in " + whole.toString());
                expectWithinAbsoluteError(rings[0].area.getCentreX(), groove.getCentreX(), 0.1f, n + ": round the groove");
            }
            if (! tags.empty())
            {
                expectWithinAbsoluteError(tags[0].area.getWidth(), 34.0f, 0.1f, n + ": the tag 34 wide, as a knob's");
                expectWithinAbsoluteError(tags[0].area.getCentreX(), number.getCentreX(), 0.6f, n + ": in the value's place");
            }
            for (int look = 0; look < 2 && ! rings.empty() && ! tags.empty(); ++look)
            {
                board.setSkin(look, true);
                const auto& p = board.skin().colours;
                const auto image = snapshotOf(panel);
                const juce::String which = look == 0 ? "Fresh" : "Ice";
                const auto r = rings[0].area;
                const int ring = nearestIn(image, juce::Rectangle<float>(r.getCentreX() - 3.0f, r.getY() - 1.0f, 6.0f, 2.0f).toNearestInt(), p.amber);
                expect(ring <= 12, which + " " + n + ": the ring's top in the amber (" + juce::String(ring) + ")");
                const auto t = tags[0].area.toNearestInt();
                expect(nearestIn(image, { t.getX() + 1, t.getCentreY() - 1, 3, 3 }, p.amber) <= 6, which + " " + n + ": the tag's ground in the amber");
                expect(nearestIn(image, t.reduced(4, 2), p.amberInk) <= 40, which + " " + n + ": its word in the amber's ink");
            }
            board.setSkin(0, true);
            (void) panel.clickForMcp("escape");
            panel.frameNow();
            expect(! lineOf(panel.describeForMcp(true), "  " + n + ":").contains("learning"), n + ": Escape, no longer learning");
            expect(ofKind(drawnOn(board, setting), "learn ring").empty(), n + ": the ring gone");
        }
        rig.editor.reset();
    }
};

class CountBesideNeighbourTests final : public juce::UnitTest
{
public:
    CountBesideNeighbourTests() : juce::UnitTest("Knob states (0.10.1): a modulated knob beside a long neighbour (WP36: no \"+N\"), the type list's head, an off card's screen", "Interface") {}

    void runTest() override
    {
        namespace sv3 = coolsynth::synth::v3;
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Cutoff with three modulations beside Resonance: WP36, no count; the rest dot, both names whole and apart");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        auto& map = board.map();
        auto& routings = rig.synth->getModRoutings();
        // 0.11.0 (WP34 bundle 2): P1's second knob is Env, a short name; Supersaw's P2 Ladder keeps Cutoff beside Resonance
        auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1"));
        auto* next = dynamic_cast<Knob*>(map.find("card.A.P2.knob.2"));
        expect(cutoff != nullptr && next != nullptr && cutoff->parameter() != nullptr, "P2's first two knobs");
        if (cutoff == nullptr || next == nullptr || cutoff->parameter() == nullptr)
            return;
        logMessage("P2's first two knobs: " + cutoff->name + ", " + next->name);
        const auto id = cutoff->parameter()->getParameterID();
        // three more modulations from sources the sound does not route there yet (0.10.1: two rings, then a count)
        int added = 0;
        for (const auto s : { sv3::ModSource::lfo1, sv3::ModSource::lfo2, sv3::ModSource::env3, sv3::ModSource::macro1, sv3::ModSource::wheel,
                              sv3::ModSource::aftertouch, sv3::ModSource::velocity, sv3::ModSource::env2 })
        {
            if (added == 3)
                break;
            if (routings.reach(0, static_cast<int>(s), id) == coolsynth::ui::ModRoutings::Reach::yes && routings.add(0, static_cast<int>(s), id, 0.3f) >= 0)
                ++added;
        }
        expectEquals(added, 3, "three routings added on " + id);
        panel.frameNow();
        panel.frameNow();
        logMessage(cutoff->name + ": rings " + juce::String(static_cast<int>(cutoff->rings.size())) + ", count " + juce::String(cutoff->count));
        // WP36 (D535): every modulation is on the knob, no "+N" count; several sources show one rest dot in ink
        expect(cutoff->rings.size() >= 3, "every modulation on the knob: " + juce::String(static_cast<int>(cutoff->rings.size())));
        expectEquals(cutoff->count, 0, "no count (WP36)");
        expect(map.find("card.A.P2.knob.1.count") == nullptr, "no count's name");
        expect(lineOf(panel.describeForMcp(true), "  card.A.P2.knob.1.count:").isEmpty(), "read_screen lists no count");
        {
            const auto dot = cutoff->restDot();
            const auto ink = juce::Colour(board.skin().colours.light ? 0xff1f2a31 : 0xffeef3f6);
            expect(dot.has_value() && *dot == ink, "the rest dot in ink for several sources");
            expect(lineOf(panel.describeForMcp(true), "  card.A.P2.knob.1:").contains("rest dot ("), "read_screen names the rest dot");
        }
        // both names whole where they stand: unmoved, lettered in full in the row's kept image, apart
        {
            const auto parent = cutoff->getParentComponent();
            const auto name = coolsynth::panel::Rack::nameTextArea(*cutoff);
            const auto nextName = coolsynth::panel::Rack::nameTextArea(*next);
            logMessage("the name " + name.toString() + ", the next name " + nextName.toString() + ", the name moved " + juce::String(cutoff->nameShift, 1));
            expectEquals(cutoff->nameShift, 0.0f, "the name not moved (no count to make room for)");
            expect(name.getRight() <= nextName.getX(), "the two names apart");
            const auto letteredOf = [](const Knob& k) { return k.lettered.isNotEmpty() ? k.lettered : k.name; };
            const auto names = drawnOn(board, parent->getParentComponent());
            for (const auto* k : { cutoff, next })
            {
                const auto area = board.getLocalArea(parent, coolsynth::panel::Rack::nameTextArea(*k));
                const auto drawn = ofKind(names, "knob name", [&](const Drawn& d) { return d.text == letteredOf(*k) && d.area.contains(area.getCentre()); });
                expectEquals(static_cast<int>(drawn.size()), 1, k->name + ": its name lettered whole");
            }
            // 0.10.4: the name's click spot on the name, centred within 1 px
            auto* nameSpot = map.find("card.A.P2.knob.1.name");
            expect(nameSpot != nullptr, "the name's spot");
            if (nameSpot != nullptr)
            {
                const auto spotAt = boardArea(board, nameSpot);
                const auto drawnName = board.getLocalArea(parent, name);
                expectWithinAbsoluteError(spotAt.getCentreX(), drawnName.getCentreX(), 1.0f, "the spot centred on the name");
            }
        }

        beginTest("The type list's head names the module, not the slot (\"Ladder · Type\", not \"P1 · Type\")");
        {
            const auto cardLine = lineOf(panel.describeForMcp(true), "  card.A.P1:");
            // as a click on the card's type name opens it (the MCP picks a type by name instead)
            auto& rack = board.rack();
            const auto view = rack.viewOf(1, 0);
            expectEquals(view.code, juce::String("P1"), "the filters' first slot");
            if (auto* card = map.find("card.A.P1"); card != nullptr)
                rack.showTypeList(view, *card);
            panel.frameNow();
            const auto head = board.menu().spec().head;
            logMessage("the head: " + head + "; the card: " + cardLine);
            expect(board.menu().showing(), "the list open");
            expect(head.endsWith(juce::String::fromUTF8(" \xc2\xb7 Type")) && ! head.startsWith("P1"), "the module's name: " + head);
            expect(cardLine.contains(head.upToFirstOccurrenceOf(juce::String::fromUTF8(" \xc2\xb7"), false, false)), "the card's own type");
            (void) panel.clickForMcp("escape");
            panel.frameNow();
        }

        // WP36: the glass is a gradient, so the off pixel is compared with the lit pixel at the same spot, at 0.4 over the
        // card (the screen as one piece at 0.4, as the drawing's screen() with dim)
        beginTest("An off card's screen glass at 0.4 of the lit glass over the card, in both looks");
        {
            auto* card = map.find("card.A.P1");
            const auto screenOf = [&]
            {
                // the glass is in the row's kept image: the screen drawn inside the card
                if (card == nullptr || card->getParentComponent() == nullptr)
                    return juce::Rectangle<float>();
                const auto inside = boardArea(board, card);
                for (const auto& s : ofKind(drawnOn(board, card->getParentComponent()), "screen"))
                    if (inside.contains(s.area))
                        return s.area;
                return juce::Rectangle<float>();
            };
            const auto glass = screenOf();
            expect(! glass.isEmpty(), "P1's screen");
            for (int look = 0; look < 2 && ! glass.isEmpty(); ++look)
            {
                board.setSkin(look, true);
                const juce::String which = look == 0 ? "Fresh" : "Ice";
                const auto spot = juce::Point<int>(juce::roundToInt(glass.getX()) + 3, juce::roundToInt(glass.getY()) + 3);
                const auto plateSpot = juce::Point<int>(juce::roundToInt(glass.getX()) - 3, juce::roundToInt(glass.getCentreY()));
                const auto on = snapshotOf(panel);
                const auto lit = on.getPixelAt(spot.x, spot.y), plate = on.getPixelAt(plateSpot.x, plateSpot.y);
                expect(panel.clickForMcp("card.A.P1.lamp").startsWith("Clicked"), "P1 off");
                const auto off = snapshotOf(panel);
                const auto grey = off.getPixelAt(spot.x, spot.y);
                const auto wanted = plate.interpolatedWith(lit, 0.4f);
                logMessage(which + ": the glass on " + lit.toDisplayString(false) + ", off " + grey.toDisplayString(false) + ", wanted "
                           + wanted.toDisplayString(false) + " (the card " + plate.toDisplayString(false) + ")");
                expect(distance(grey, wanted) <= 6, which + ": the off glass at 0.4 (" + juce::String(distance(grey, wanted)) + ")");
                expect(panel.clickForMcp("card.A.P1.lamp").startsWith("Clicked"), "P1 on again");
                panel.frameNow();
            }
            board.setSkin(0, true);
        }
        rig.editor.reset();
    }
};

class LevelSourceWordsTests final : public juce::UnitTest
{
public:
    LevelSourceWordsTests() : juce::UnitTest("Knob states (0.10.1): a level source's words in the name column's type", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Velocity chosen: \"No Matrix use.\" and \"Drag onto a knob.\" in one small type, 13.3 apart (0.22.0: its knobs beside them)");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        rig.synth->getViewState().modulatorRowFolded = false;
        // shown by "+ Add modulator" and chosen (0.11.0 repair: a source not in use has no chip until it is added)
        const auto chose = shownOn(board.map().find("source.velocity"), &board) ? panel.clickForMcp("source.velocity")
                                                                                : panel.clickForMcp("source.add", std::nullopt, "Velocity");
        expect(chose.startsWith("Clicked"), "Velocity added: " + chose);
        expectEquals(rig.synth->getViewState().selectedModulator, juce::String("velocity"), "and chosen");
        board.viewChanged();
        panel.frameNow();
        panel.frameNow();
        auto* row = board.map().find("modrow");
        expect(shownOn(row, &board), "the modulator row shown");
        if (! shownOn(row, &board))
            return;
        const auto parts = drawnOn(board, row);
        const auto none = ofKind(parts, "text", [](const Drawn& d) { return d.text == "No Matrix use."; });
        const auto moves = ofKind(parts, "text", [](const Drawn& d) { return d.text == "Drag onto a knob."; });
        expectEquals(static_cast<int>(none.size()), 1, "\"No Matrix use.\"");
        expectEquals(static_cast<int>(moves.size()), 1, "how to make one");
        if (none.empty() || moves.empty())
            return;
        logMessage("\"" + none[0].text + "\" " + none[0].area.toString() + ", \"" + moves[0].text + "\" " + moves[0].area.toString());
        expectWithinAbsoluteError(moves[0].area.getHeight(), none[0].area.getHeight(), 0.01f, "one type: as high");
        expectWithinAbsoluteError(moves[0].area.getX(), none[0].area.getX(), 0.01f, "one left edge");
        expectWithinAbsoluteError(moves[0].area.getCentreY() - none[0].area.getCentreY(), 13.3f, 0.05f, "the name column's line pitch");
        rig.editor.reset();
    }
};

/* 0.10.4 (WP33 "Pins: the hover ring, the square, the marks"), WP36: pointing at strip knob 1 with a pin lights the
   setting's knob's pin number and strip knob 1's place (no ring round a knob any more); pointing at the setting's knob
   does the same; on layer B's tab no card part rings; a folded card rings its Open (0.29.0; WP39: its bigger arrow;
   before, a compact card's bar). The strip's hint names the place
   first and says the right-click once. A pinned and learned knob: its pin on the cap, no square; its learned mark at
   its own place, on the card in hand too. */
class PinHoverRingTests final : public juce::UnitTest
{
public:
    PinHoverRingTests() : juce::UnitTest("Pins (0.10.4): the pin lit on hover (WP36), the strip's hint, the learned mark", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Strip knob 1 lights P1's Cutoff's pin and its own place; the Cutoff the same; layer B's tab rings no card; a folded card its bigger arrow");
        auto rig = openOnLayerA();
        expect(rig.panel != nullptr);
        if (rig.panel == nullptr)
            return;
        auto& panel = *rig.panel;
        auto& board = panel.board();
        auto& model = rig.synth->getInterfaceModel();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        if (! rig.synth->getViewState().macrosOpen)
            (void) panel.clickForMcp("pinned");
        panel.frameNow();
        auto* cutoff = dynamic_cast<Knob*>(board.map().find("card.A.P1.knob.1"));
        auto* knob1 = dynamic_cast<Knob*>(board.map().find("macro.1"));
        expect(cutoff != nullptr && cutoff->parameter() != nullptr && knob1 != nullptr, "P1's first knob and strip knob 1");
        if (cutoff == nullptr || cutoff->parameter() == nullptr || knob1 == nullptr)
            return;
        const auto id = cutoff->parameter()->getParameterID();
        rig.synth->pinToKnob(id, 0);
        panel.frameNow();
        const auto cardCentre = board.getLocalPoint(cutoff, cutoff->centre());
        const auto ringsOf = [&](const juce::String& which)
        {
            return ofKind(drawnOn(board), "hover ring", [&](const Drawn& d) { return which.isEmpty() || d.text == which; });
        };
        // WP36 (D535): no hover ring round a knob; the Cutoff's pin number on its cap turns lit and strip knob 1's place
        // on the Pinned strip lights (was: an ink ring round each, r 21.5 on the strip, 18.5 and 3 a ring on the card)
        const auto checkLit = [&](const juce::String& from)
        {
            expect(ringsOf("strip").empty() && ringsOf("card").empty(), from + ": no ring round a knob (" + board.hoverRingsShown() + ")");
            expect(cutoff->pinShown() == 1 && cutoff->pinLit(), from + ": the Cutoff's pin 1 lit");
            expectEquals(board.playStrip().placeLit(), 1, from + ": strip knob 1's place lit");
            const auto pins = ofKind(drawnOn(board, cutoff), "pin lit");
            expectEquals(static_cast<int>(pins.size()), 1, from + ": the lit pin drawn on the Cutoff's cap");
            if (! pins.empty())
            {
                expectEquals(pins[0].text, juce::String("1"), from + ": its number");
                expect(pins[0].area.contains(cardCentre), from + ": on the cap");
            }
            const auto line = lineOf(panel.describeForMcp(true), "hover ring:");
            logMessage(line);
            // 0.11.0 (WP34 bundle 3): the card by its name ("A · Ladder · Cutoff"), no "P1" code; WP36: "(its place lit)"
            expect(line.startsWith("hover ring: knob 1 (its place lit) and A" + dot) && ! line.contains(dot + "P1 ") && line.endsWith(dot + cutoff->name),
                   from + ": read_screen " + line);
        };
        board.pointAtForTesting(knob1);
        checkLit("strip knob 1");
        board.pointAtForTesting(cutoff);
        checkLit("the Cutoff");
        board.pointAtForTesting(nullptr);
        expect(ringsOf({}).empty() && board.hoverRingsShown().isEmpty(), "the pointer off: no ring, no hover line");
        expect(cutoff->pinShown() == 1 && ! cutoff->pinLit(), "the pointer off: the pin unlit");
        expectEquals(board.playStrip().placeLit(), 0, "the pointer off: no place lit");

        // on layer B's tab, strip knob 1 rings no card part
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        panel.frameNow();
        board.pointAtForTesting(knob1);
        const auto onB = ringsOf({});
        int cardParts = 0;
        // 0.11.0 (WP34 bundle 4): the way to the setting (its chip, Layer A's tab) rings too; the cards' parts are
        // "card", "bar" and "plate"
        for (const auto& d : onB)
            cardParts += d.text == "card" || d.text == "bar" || d.text == "plate" ? 1 : 0;
        expectEquals(cardParts, 0, "layer B's tab: nothing rings on the cards (" + board.hoverRingsShown() + ")");
        board.pointAtForTesting(nullptr);
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();

        // 0.12.0 (WP39): compact went (its bars with it); P1 folded by its smaller arrow hides the Cutoff. 0.29.0 (D634):
        // the way rings the folded card's Open (its .fold part; was the bigger arrow, which a folded card no longer shows)
        expect(panel.clickForMcp("card.A.P1.shrink").startsWith("Clicked"), "P1 folded");
        panel.frameNow();
        board.pointAtForTesting(knob1);
        expectEquals(static_cast<int>(ringsOf("arrow").size()), 1, "folded: P1's Open rings (" + board.hoverRingsShown() + ")");
        expect(board.hoverRingsShown().contains("card.A.P1.fold") && ! board.hoverRingsShown().contains("card.A.P1.grow"),
               "named card.A.P1.fold: " + board.hoverRingsShown());
        board.pointAtForTesting(nullptr);
        (void) panel.clickForMcp("card.A.P1.open");
        panel.frameNow();

        beginTest("The strip's hint names the place first, as a card knob does, and says the right-click once");
        {
            const auto hint = knob1->hint();
            const auto card = cutoff->hint();
            logMessage(hint);
            logMessage(card);
            const auto place = card.upToFirstOccurrenceOf(": ", false, false); // "A · Ladder · Cutoff" (0.11.0, WP34 bundle 3)
            expect(hint.startsWith("Knob 1" + dot + place + ": "), "the strip's line: " + hint);
            expectEquals(hint.indexOf("right-click"), hint.lastIndexOf("right-click"), "one right-click");
            expect(hint.contains("right-click: menu") && ! hint.contains("unpin"), "the knob's own tail");
        }

        beginTest("A pinned and learned knob: its pin on the cap, no square, its mark at its own place; on the card in hand beside the circle");
        namespace cm = coolsynth::midi;
        cm::ControllerMap learned;
        learned.link(id, { cm::ControlId::Kind::cc, 1, 74 }, cm::Encoding::absolute);
        cm::ControllerSetup::instance().useForTesting(learned);
        model.setHardwareConnected(true); // the marks show with a controller set up
        expect(panel.clickForMcp("card.A.G1").startsWith("Clicked"), "G1 in hand, not P1");
        panel.frameNow();
        const auto near =[&](const Drawn& d) { return d.area.intersects(juce::Rectangle<float>(80.0f, 40.0f).withCentre(cardCentre)); };
        // WP36: a knob's pin is its number on the cap, no square beside it; the learned mark keeps a learned knob's own
        // place, the knob's box's middle - 24 at its top (was: 2 after the square, from cx - 7 at cy - 24)
        const auto ownPlace = board.getLocalArea(cutoff->getParentComponent(), cutoff->box()).toFloat();
        {
            const auto parts = drawnOn(board);
            expect(ofKind(parts, "pin badge", near).empty(), "no square on the Cutoff (WP36)");
            const auto pins = ofKind(parts, "pin", [&](const Drawn& d) { return d.area.contains(cardCentre); });
            expectEquals(static_cast<int>(pins.size()), 1, "the Cutoff's pin on its cap");
            const auto marks = ofKind(parts, "tag", near);
            expectEquals(static_cast<int>(marks.size()), 1, "its learned mark");
            if (! marks.empty())
            {
                logMessage("the mark " + marks[0].text + " " + marks[0].area.toString() + ", the knob's box " + ownPlace.toString() + ", its middle "
                           + cardCentre.toString());
                expectWithinAbsoluteError(marks[0].area.getX(), ownPlace.getCentreX() - 24.0f, 0.01f, "from the box's middle - 24");
                expectWithinAbsoluteError(marks[0].area.getY(), ownPlace.getY(), 0.01f, "at the box's top");
                for (const auto& p : pins)
                    expect(! marks[0].area.intersects(p.area), "the mark off the pin");
            }
        }
        expect(panel.clickForMcp("card.A.P1").startsWith("Clicked"), "P1 in hand");
        panel.frameNow();
        {
            // WP36: the controller's badge at 12 right and 28 over the middle no longer takes the mark's place, so the
            // learned mark stays at its own place beside it (was: left out on the card in hand)
            const auto parts = drawnOn(board);
            const auto circles = ofKind(parts, "badge", near);
            const auto marks = ofKind(parts, "tag", near);
            expectEquals(static_cast<int>(circles.size()), 1, "the controller's badge");
            for (const auto& m : marks)
                for (const auto& c : circles)
                    expect(! m.area.intersects(c.area), "no mark over the badge: " + m.text);
            expectEquals(static_cast<int>(marks.size()), 1, "the learned mark kept");
            if (! marks.empty())
            {
                expectWithinAbsoluteError(marks[0].area.getX(), ownPlace.getCentreX() - 24.0f, 0.01f, "card in hand: at its own place");
                expectWithinAbsoluteError(marks[0].area.getY(), ownPlace.getY(), 0.01f, "card in hand: at the box's top");
            }
            expect(cutoff->controllerMarksShown().size() >= 2, "its description still says it: " + cutoff->controllerMarksShown().joinIntoString(" "));
        }
        model.setHardwareConnected(false);
        cm::ControllerSetup::instance().useForTesting({});
        rig.synth->unpinKnob(0);
        panel.frameNow();
        rig.editor.reset();
    }
};

static PinHoverRingTests pinHoverRingTests;
static LayerSettingLearnTests layerSettingLearnTests;
static CountBesideNeighbourTests countBesideNeighbourTests;
static LevelSourceWordsTests levelSourceWordsTests;

static KnobLearnStateTests knobLearnStateTests;
static KnobBoxStateTests knobBoxStateTests;
static CardInHandStateTests cardInHandStateTests;
static TabRowStateTests tabRowStateTests;
