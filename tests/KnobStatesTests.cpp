// The knob's states and the tab row of 0.10.0 (WP29 bundle 5, docs/design/interface-packages/WP29-redesign-release-1-lid-open.md,
// "Knobs", "The knob's box and drag to modulate", "The tab row", "Settled details"; the drawing's knob(), knobWords(),
// badge(), tabRow(), floatPlate() and knobBox()): MIDI learn's amber ring and Learn tag and the read_screen word
// "learning"; the knob's box beside the knob (its left 34 after the knob's middle, its top 30 over it), its tail, flipped
// left at the panel's edge; the card in hand's ink frame with its badges 1 to 8, gone with the controller; the tab row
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
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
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

/* MIDI learn waiting (D489, WP29): an amber ring round the knob (r 21.5, 2 wide) and a 34 by 11 amber tag "Learn" in
   its value line, lettered in the amber's ink; read_screen says "learning" on the knob's line, on a card's knob and an
   Always knob alike; Escape takes it away. */
class KnobLearnStateTests final : public juce::UnitTest
{
public:
    KnobLearnStateTests() : juce::UnitTest("Knob states (0.10.0): MIDI learn's amber ring and Learn tag", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A card's knob waiting for MIDI learn: the amber ring, the Learn tag, \"learning\" on read_screen; Escape ends it");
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
        const auto rings = ofKind(parts, "learn ring");
        expectEquals(static_cast<int>(rings.size()), 1, "one learn ring");
        if (! rings.empty())
        {
            expectWithinAbsoluteError(rings[0].area.getCentreX(), centre.x, 0.6f, "the ring round the knob's middle");
            expectWithinAbsoluteError(rings[0].area.getCentreY(), centre.y, 0.6f, "and its middle");
            expectWithinAbsoluteError(rings[0].area.getWidth(), 43.0f, 0.6f, "r 21.5 (the drawing's knob())");
        }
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
            const auto top = juce::Rectangle<int>(juce::roundToInt(centre.x) - 3, juce::roundToInt(centre.y - 23.0f), 6, 3);
            const int ring = nearestIn(image, top, p.amber);
            expect(ring <= 12, which + ": the ring's top in the amber (" + juce::String(ring) + ")");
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
        expect(ofKind(drawnOn(board, cutoff), "learn ring").empty(), "the ring gone");

        beginTest("An Always knob waiting for MIDI learn: its read_screen line says \"learning\" too");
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
            expect(knob->boxOpen(), "the knob ringed");
            const auto said = lineOf(panel.describeForMcp(true), "  the knob's box");
            expect(said.contains(wantLeft ? "to its left" : "to its right"), said);
            // the foot's links from the left, in the drawing's order, 16 apart (their spots 2 outside the words)
            auto* matrix = board.map().find("box.matrix");
            auto* reset = board.map().find("box.reset");
            auto* removeAll = board.map().find("box.removeAll");
            expect(matrix != nullptr && reset != nullptr && removeAll != nullptr, "the foot's links");
            if (matrix != nullptr && reset != nullptr && removeAll != nullptr)
            {
                const auto m = boardArea(board, matrix), r = boardArea(board, reset), a = boardArea(board, removeAll);
                expectWithinAbsoluteError(m.getX(), plate.getX() + 13.0f - 2.0f, 1.0f, "Show in the Matrix at the left");
                const auto before = removeAll->isVisible() ? a : m;
                if (removeAll->isVisible())
                    expectWithinAbsoluteError(a.getX(), m.getRight() + 16.0f - 4.0f, 1.0f, "Remove all 16 after it");
                expectWithinAbsoluteError(r.getX(), before.getRight() + 16.0f - 4.0f, 1.0f, "Reset value 16 after");
            }
            box.close();
            panel.frameNow();
            expect(box.tailArea().isEmpty() && ! knob->boxOpen(), "closed: the tail and the ring go");
        };
        check("card.A.P1.knob.1", false);
        beginTest("The box flips to the knob's left at the panel's right edge (the Amp card's knob)");
        check("card.A.AMP.knob.2", true);
        rig.editor.reset();
    }
};

/* The card in hand (WP29, WP27 finding 2): with a controller set up, the chosen card is the only ink frame (2 wide, 3
   outside its plate) and its knobs carry the badges 1 to 8: 13 round, in ink, the number in the card's colour, at the
   knob's top right (the drawing's badge(): 9 right of the knob's middle, 25 over it). The controller unplugged: frame
   and badges go. */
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
            expectWithinAbsoluteError(found->area.getX(), c.x + 9.0f, 0.6f, "9 right of the knob's middle");
            expectWithinAbsoluteError(found->area.getY(), c.y - 25.0f, 0.6f, "25 over it");
        }
        expect(numbered >= 4, "the card's knobs numbered: " + juce::String(numbered));
        for (int look = 0; look < 2; ++look)
        {
            board.setSkin(look, true);
            const auto image = snapshotOf(panel);
            const auto& p = board.skin().colours;
            for (const auto& b : badges)
            {
                const auto a = b.area.toNearestInt();
                expect(nearestIn(image, a.withSizeKeepingCentre(3, 3).translated(-4, 0), p.ink) <= 6, "badge " + b.text + ": filled in ink");
                expect(nearestIn(image, a.reduced(3), p.plate) <= 50, "badge " + b.text + ": its number in the card's colour");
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

/* The tab row (WP29's tabRow()): Layer A, Layer B and Matrix from x 16 at y 172, 26 high, 8 apart, the chosen filled in
   ink with its lettering in tabOnInk; 20 after them Balance, Detune and Spread, each its label in the dim ink, 6, a
   dark well 22 high at y 174 (58, 58 and 50 wide) with a 2 px fill line in wellDim at its foot, 14 to the next; the
   other layer's box 16 after the last well to 10 before Macros, a 1 px hairline, "Layer B", its chain, "Edit" at its
   right; "Empty" for an empty layer. Solo on a tab moves what follows, the box still ends 10 before Macros. */
class TabRowStateTests final : public juce::UnitTest
{
public:
    TabRowStateTests() : juce::UnitTest("Tab row (0.10.0): the tabs, the wells, the other layer's box", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The tabs at 172, 26 high, from x 16, 8 apart; the wells 58, 58 and 50 wide at 174; the box 10 before Macros");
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
            const auto a = area("tab.layerA"), b = area("tab.layerB"), m = area("tab.matrix");
            logMessage(when + ": tabs " + a.toString() + ", " + b.toString() + ", " + m.toString());
            expectEquals(a.getX(), 16.0f, when + ": Layer A at x 16");
            for (const auto& t : { a, b, m })
            {
                expectEquals(t.getY(), 172.0f, when + ": a tab at 172");
                expectEquals(t.getHeight(), 26.0f, when + ": 26 high");
            }
            expectEquals(b.getX(), a.getRight() + 8.0f, when + ": Layer B 8 after");
            expectEquals(m.getX(), b.getRight() + 8.0f, when + ": Matrix 8 after");
            const auto parts = drawnOn(board, &board.editor());
            const auto wells = ofKind(parts, "well");
            expectEquals(static_cast<int>(wells.size()), 3, when + ": three wells");
            const juce::String names[] { "tab.balance", "tab.detune", "tab.spread" };
            const float widths[] { 58.0f, 58.0f, 50.0f };
            float lastRight = m.getRight() + 20.0f - 14.0f;
            for (int i = 0; i < 3 && i < static_cast<int>(wells.size()); ++i)
            {
                const auto w = wells[static_cast<std::size_t>(i)].area, c = area(names[i]);
                logMessage(when + ": " + names[i] + " " + c.toString() + ", its well " + w.toString());
                expectWithinAbsoluteError(w.getWidth(), widths[i], 0.01f, names[i] + ": the well's width");
                expectWithinAbsoluteError(w.getHeight(), 22.0f, 0.01f, names[i] + ": 22 high");
                expectWithinAbsoluteError(w.getY(), 174.0f, 0.01f, names[i] + ": at y 174");
                expectWithinAbsoluteError(c.getX(), lastRight + 14.0f, 0.51f, names[i] + ": 14 after the one before (20 after the tabs)");
                expectWithinAbsoluteError(w.getRight(), c.getRight(), 0.51f, names[i] + ": its well ends it");
                expectEquals(c.getY(), 172.0f, names[i] + " in the row");
                const auto labels = ofKind(parts, "text", [&](const Drawn& d) { return d.area.getRight() <= w.getX() && d.area.getX() >= c.getX() - 0.5f && d.area.getCentreY() > 172.0f && d.area.getCentreY() < 198.0f; });
                expect(! labels.empty() && std::abs(w.getX() - labels.back().area.getRight() - 6.0f) <= 1.5f, names[i] + ": its label 6 before its well");
                lastRight = c.getRight();
            }
            const auto other = area("tab.other");
            const auto macros = coolsynth::panel::PlayStrip::macrosButtonArea();
            logMessage(when + ": the other layer's box " + other.toString() + ", Macros at " + juce::String(macros.getX()));
            expectWithinAbsoluteError(other.getX(), lastRight + 16.0f, 0.51f, when + ": the box 16 after the last well");
            expectWithinAbsoluteError(other.getRight(), macros.getX() - 10.0f, 0.51f, when + ": 10 before Macros");
            expectEquals(other.getY(), 172.0f, when + ": the box in the row");
            expectEquals(other.getHeight(), 26.0f, when + ": 26 high");
        };
        measure("as it opens");

        beginTest("The other layer's box: a solid hairline, \"Layer B\", its chain, \"Edit\" at its right; \"Empty\" for an empty layer");
        {
            const auto other = area("tab.other");
            auto parts = drawnOn(board, &board.editor());
            const auto texts = ofKind(parts, "text", [&](const Drawn& d) { return other.contains(d.area.getCentre()); });
            juce::StringArray words;
            for (const auto& t : texts)
                words.add(t.text);
            logMessage("in the box: " + words.joinIntoString(" | "));
            expect(! texts.empty() && texts.front().text == "Layer B", "\"Layer B\" first");
            expect(! texts.empty() && texts.back().text == "Edit", "\"Edit\" last");
            if (! texts.empty())
                expectWithinAbsoluteError(texts.back().area.getRight(), other.getRight() - 10.0f, 1.0f, "Edit 10 in from the right");
            expect(! words.contains("Click to edit"), "no \"Click to edit\"");
            for (int look = 0; look < 2; ++look)
            {
                board.setSkin(look, true);
                const auto image = snapshotOf(panel);
                const auto& p = board.skin().colours;
                int off = 0, worst = 0;
                for (int x = juce::roundToInt(other.getX()) + 10; x < juce::roundToInt(other.getRight()) - 10; x += 3)
                {
                    const int d = distance(image.getPixelAt(x, 172), p.hair);
                    worst = juce::jmax(worst, d);
                    off += d > 24 ? 1 : 0;
                }
                expectEquals(off, 0, juce::String(look == 0 ? "Fresh" : "Ice") + ": the top edge a solid hairline (worst " + juce::String(worst) + ")");
            }
            board.setSkin(0, true);
            // layer B empty: "Empty" in place of its chain, no "Edit"
            model.clearLayer(1);
            panel.frameNow();
            parts = drawnOn(board, &board.editor());
            juce::StringArray emptyWords;
            for (const auto& t : ofKind(parts, "text", [&](const Drawn& d) { return other.contains(d.area.getCentre()); }))
                emptyWords.add(t.text);
            logMessage("layer B empty: " + emptyWords.joinIntoString(" | "));
            expect(emptyWords.contains("Empty") && ! emptyWords.contains("Edit"), "\"Empty\", no Edit: " + emptyWords.joinIntoString(" | "));
            expect(rig.synth->undo(), "undone");
            panel.frameNow();
        }

        beginTest("The chosen tab filled in ink, its lettering in tabOnInk; the others in the button's colour; both looks");
        for (int look = 0; look < 2; ++look)
        {
            board.setSkin(look, true);
            const auto image = snapshotOf(panel);
            const auto& p = board.skin().colours;
            const juce::String which = look == 0 ? "Fresh" : "Ice";
            const auto a = area("tab.layerA").toNearestInt(), b = area("tab.layerB").toNearestInt();
            expect(distance(image.getPixelAt(a.getX() + 4, a.getCentreY()), p.tabOn) <= 4, which + ": Layer A filled in tabOn");
            expect(nearestIn(image, a.reduced(10, 7), p.tabOnInk) <= 40, which + ": its lettering in tabOnInk");
            expect(distance(image.getPixelAt(b.getX() + 4, b.getCentreY()), p.button) <= 4, which + ": Layer B in the button's colour");
        }
        board.setSkin(0, true);

        beginTest("The wells: the well's ground, a 2 px fill line in wellDim at the foot; Spread full runs the line across");
        {
            auto* spread = rig.synth->getValueTreeState().getParameter(coolsynth::parameters::v3::layerSpreadParameterId);
            expect(spread != nullptr);
            if (spread != nullptr)
                spread->setValueNotifyingHost(1.0f);
            for (int look = 0; look < 2; ++look)
            {
                board.setSkin(look, true);
                const auto image = snapshotOf(panel);
                const auto& p = board.skin().colours;
                const juce::String which = look == 0 ? "Fresh" : "Ice";
                const auto wells = ofKind(drawnOn(board, &board.editor()), "well");
                if (wells.size() != 3)
                {
                    expect(false, which + ": three wells");
                    continue;
                }
                const auto w = wells[2].area.toNearestInt();
                expect(distance(image.getPixelAt(w.getX() + 6, w.getY() + 4), p.well) <= 4, which + ": the well's ground");
                expect(distance(image.getPixelAt(w.getX() + 8, w.getY() + 20), p.wellDim) <= 8, which + ": the fill line at its foot, left");
                expect(distance(image.getPixelAt(w.getRight() - 6, w.getY() + 20), p.wellDim) <= 8, which + ": and right, Spread at 100 %");
            }
            board.setSkin(0, true);
            if (spread != nullptr)
                spread->setValueNotifyingHost(0.0f);
            panel.frameNow();
        }

        beginTest("Solo on a tab: its tag drawn; the tabs share one top and bottom; the wells move, the box still ends 10 before Macros");
        {
            model.doLayerAction(6, 0);
            panel.frameNow();
            const auto parts = drawnOn(board, &board.editor());
            expect(! ofKind(parts, "tag", [](const Drawn& d) { return d.text == "Solo"; }).empty(), "Solo on Layer A");
            expect(! ofKind(parts, "tag", [](const Drawn& d) { return d.text == "Muted"; }).empty(), "Muted on Layer B");
            measure("Solo on A");
            model.doLayerAction(6, 0);
            panel.frameNow();
        }
        rig.editor.reset();
    }
};

static KnobLearnStateTests knobLearnStateTests;
static KnobBoxStateTests knobBoxStateTests;
static CardInHandStateTests cardInHandStateTests;
static TabRowStateTests tabRowStateTests;
