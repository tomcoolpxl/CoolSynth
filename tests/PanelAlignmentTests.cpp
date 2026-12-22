// Alignment to shared lines (D406): the new panel's neighbours share their label line, their plates' tops and bottoms,
// the line of their knob names and of their values; equal things have equal gaps; every plate, cap, tab, tag and chip
// edge stands on a whole pixel at scale 1. Measured from the laid-out panel, not from pictures: every section's still
// part and every control drawn once with the kit's list of drawn parts on (kit::listDrawnParts), and the knobs' own
// areas. A difference of 1 or more fails. Group "Panel".

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/ClosedLid.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/TopLayout.h"
#include "midi/ControllerSetup.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"

#if JUCE_MSVC
 #define ALIGN_TEST_APART __declspec(noinline)
#else
 #define ALIGN_TEST_APART
#endif

class PanelAlignmentTests final : public juce::UnitTest
{
public:
    PanelAlignmentTests() : juce::UnitTest("Panel: alignment", "Interface") {}

    using Knob = coolsynth::controls::Knob;
    using Section = coolsynth::panel::Section;

    /** One drawn part in the board's coordinates. */
    struct Part
    {
        juce::String kind, text;
        juce::Rectangle<float> area;
    };

    static int presetIndex(const juce::String& nameText)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == nameText)
                return i;
        return -1;
    }

    /** Every part drawn by every section in view and by every control on it, in the board's coordinates. */
    ALIGN_TEST_APART std::vector<Part> partsOf(coolsynth::panel::Board& board, const juce::Component* under = nullptr)
    {
        std::vector<Part> out;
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
        if (under != nullptr)
            visit(*const_cast<juce::Component*>(under));
        else
            for (auto* child : board.getChildren())
                visit(*child);
        return out;
    }

    static std::vector<Part> ofKind(const std::vector<Part>& parts, std::initializer_list<const char*> kinds, std::function<bool(const Part&)> keep = nullptr)
    {
        std::vector<Part> out;
        for (const auto& p : parts)
            for (const auto* k : kinds)
                if (p.kind == k && (keep == nullptr || keep(p)))
                    out.push_back(p);
        std::sort(out.begin(), out.end(), [](const Part& a, const Part& b) { return a.area.getX() < b.area.getX(); });
        return out;
    }

    void same(float a, float b, const juce::String& what)
    {
        expect(std::abs(a - b) < 1.0f, what + ": " + juce::String(a, 2) + " and " + juce::String(b, 2));
    }

    static bool onWhole(float v) { return std::abs(v - std::round(v)) < 0.01f; }

    /** Every plate, cap, tab, tag, chip, well, screen, bar, slot and box edge on a whole pixel. */
    void wholePixels(const std::vector<Part>& parts, const juce::String& view)
    {
        int checked = 0;
        for (const auto& p : ofKind(parts, { "plate", "strip", "cap", "tag", "chip", "well", "screen", "bar", "slot", "box", "glass" }))
        {

            ++checked;
            const auto& r = p.area;
            expect(onWhole(r.getX()) && onWhole(r.getY()) && onWhole(r.getRight()) && onWhole(r.getBottom()),
                   view + ": a " + p.kind + (p.text.isNotEmpty() ? " \"" + p.text + "\"" : juce::String()) + " between pixels: " + r.toString());
        }
        logMessage(view + ": " + juce::String(checked) + " edges' parts checked for whole pixels");
    }

    /** Equal gaps between neighbours in a line, left to right. */
    void gaps(const std::vector<Part>& line, float gap, const juce::String& what)
    {
        for (std::size_t i = 1; i < line.size(); ++i)
            same(line[i].area.getX() - line[i - 1].area.getRight(), gap, what + ", gap " + juce::String(static_cast<int>(i)));
    }

    /** The knobs of a section and their name and value lines, in the board's coordinates. */
    void knobLines(coolsynth::panel::Board& board, juce::Component& within, const juce::String& what, bool smallToo = false)
    {
        std::vector<Knob*> knobs;
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            if (auto* k = dynamic_cast<Knob*>(&c); k != nullptr && (smallToo || k->look().size >= 40.0f))
                knobs.push_back(k);
            for (auto* child : c.getChildren())
                visit(*child);
        };
        visit(within);
        if (knobs.size() < 2)
            return;
        const auto at = [&board](Knob& k, juce::Rectangle<float> r) { return r + board.getLocalPoint(&k, juce::Point<int>()).toFloat(); };
        const auto name0 = at(*knobs[0], knobs[0]->nameArea()), value0 = at(*knobs[0], knobs[0]->numberArea());
        for (auto* k : knobs)
        {
            same(at(*k, k->nameArea()).getCentreY(), name0.getCentreY(), what + ": " + k->name + "'s name line");
            same(at(*k, k->numberArea()).getCentreY(), value0.getCentreY(), what + ": " + k->name + "'s value line");
        }
    }

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The panel opens");
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetIndex("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& view = synth->getViewState();
        view.keysFolded = false;
        view.modulatorRowFolded = false;
        view.cardSizes.clear(); // WP39: no card folded by hand (compactCards went)
        // 0.25.0 (D604): the closed lid is the Editor view hidden, its lanes the Play view's; the pinned row (Controls) shown
        view.lidOpen = false;
        view.playOpen = true;
        view.macrosOpen = true;
        panel->board().viewChanged();
        panel->frameNow();
        closedLid(*panel, *synth);
        arpBoxLines(*panel);
        chainLines(*panel, *synth);
        openLid(*panel, *synth);
        matrix(*panel);
        prefs(*panel);
    }

    ALIGN_TEST_APART void closedLid(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        // 0.25.0 (D604): the closed lid is the Editor view hidden with the Play view shown; the sound list is the popup
        // under the bar's middle plate (the Sounds lane went)
        beginTest("The Editor hidden: the top bar, the bar's middle and right plates, the top strip, the sound list's popup");
        auto& board = panel.board();
        synth.getInterfaceModel().openHomeFor(0);
        panel.frameNow();
        const auto parts = partsOf(board);
        wholePixels(parts, "Editor hidden");

        // the top bar: one top and bottom for its caps and wells, one middle for every text
        const auto inBar = [](const Part& p) { return p.area.getBottom() < 47.0f; };
        const auto bar = ofKind(parts, { "cap", "well" }, inBar);
        expect(bar.size() >= 6, "the bar's caps and wells");
        if (bar.empty())
            return;
        for (const auto& p : bar)
        {
            same(p.area.getY(), bar.front().area.getY(), "the top bar: a " + p.kind + "'s top");
            same(p.area.getBottom(), bar.front().area.getBottom(), "the top bar: a " + p.kind + "'s bottom");
        }
        const float middle = bar.front().area.getCentreY();
        // (a unit stands on its number's baseline: "BPM"; 0.25.0, D604: the title is the designer's picture, noted over its
        // whole box)
        for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.area.getCentreY() < 47.0f && p.area.getCentreY() > 1.0f && p.text != "BPM" && p.text != "COOLSYNTH"; }))
            same(t.area.getCentreY(), middle, "the top bar: \"" + t.text + "\" on the bar's middle");
        // 0.25.0 (D604, the designer's header): Undo 10 after the tempo, Undo and Redo joined 1 apart, the Arp button 10 after Redo; at the
        // right the CPU reading 10 before Panic, Panic 10 before the gear on the right line. Their places from the
        // components (laid on whole pixels from the drawn areas)
        const auto areaOf = [&board](const char* name)
        {
            auto* c = board.map().find(name);
            return c != nullptr ? board.getLocalArea(c->getParentComponent(), c->getBounds()).toFloat() : juce::Rectangle<float>();
        };
        const auto tempoArea = areaOf("tempo"), undoArea = areaOf("undo"), redoArea = areaOf("redo"), arpArea = areaOf("play.arp"),
                   panicArea = areaOf("play.panic"), prefsArea = areaOf("prefs");
        expect(! tempoArea.isEmpty() && ! undoArea.isEmpty() && ! redoArea.isEmpty() && ! arpArea.isEmpty() && ! panicArea.isEmpty() && ! prefsArea.isEmpty(),
               "the top bar's tempo, Undo, Redo, Arp, Panic and gear");
        same(undoArea.getX() - tempoArea.getRight(), 10.0f, "Undo 10 after the tempo");
        same(redoArea.getX() - undoArea.getRight(), 1.0f, "Undo and Redo joined, 1 apart");
        same(arpArea.getX() - redoArea.getRight(), 10.0f, "the Arp button 10 after Redo");
        same(prefsArea.getX() - panicArea.getRight(), 10.0f, "Panic 10 before the gear");
        const auto texts = ofKind(parts, { "text" }, inBar);
        for (const auto& t : texts)
        {
            if (t.text.startsWith("CPU"))
            {
                same(panicArea.getX() - t.area.getRight(), 10.0f, "the CPU reading 10 before Panic (0.25.0, D604)");
                // 0.16.1 (the designer's top bar): one line, "14/16 voices · CPU 18%": the dot centred between them
                for (const auto& v : texts)
                    if (v.text.endsWith("voices"))
                    {
                        bool dotBetween = false;
                        for (const auto& d : texts)
                            if (d.text == juce::String(juce::CharPointer_UTF8("\xc2\xb7")))
                            {
                                dotBetween = true;
                                same(d.area.getCentreX(), 0.5f * (v.area.getRight() + t.area.getX()), "the dot centred between the voices and the CPU reading");
                                same(d.area.getCentreY(), t.area.getCentreY(), "the dot on their line");
                            }
                        expect(dotBetween, "a dot between the voices and the CPU reading");
                        expect(t.area.getX() - v.area.getRight() > 4.0f && t.area.getX() - v.area.getRight() < 14.0f, "a space and the dot between them");
                    }
            }
        }
        // the right line: the gear, to the designer's 1264 (0.15.0)
        same(prefsArea.getRight(), 1264.0f, "the gear on the right line");
        same(bar.back().area.getRight(), 1264.0f, "the top bar's last cap on the right line");

        topStrip(board, "Editor hidden");

        // the bar (0.25.0, D604): the middle and right plates sunken, 242 to 280, the middle centred between the left
        // plate's end and the right plate's start; their caps 28 high at 247; ‹, the name and › joined 1 apart, Save 8
        // after ›, Revert joined 1 after Save; the eye, then Controls, Play, Editor and Keys joined 1 apart, Keys 5 in from
        // the right plate's end
        namespace top = coolsynth::panel::topLayout;
        const auto plates = ofKind(parts, { "plate" }, [](const Part& p) { return p.text == "sunken"; });
        bool middleSeen = false, rightSeen = false;
        for (const auto& p : plates)
        {
            same(p.area.getY(), top::barTop, "the bar: a sunken plate's top");
            same(p.area.getBottom(), top::barTop + top::barPlateHeight, "the bar: a sunken plate's bottom");
            if (std::abs(p.area.getX() - top::middlePlate().getX()) < 1.0f)
            {
                middleSeen = true;
                same(p.area.getWidth(), top::middlePlateWidth, "the bar's middle plate's width");
            }
            if (std::abs(p.area.getRight() - top::right) < 1.0f)
                rightSeen = true; // 0.32.0 (D647): the sound's plate at the row's right end
        }
        // 0.33.0 (D651): the sound left the title bar for the strip's bar (Release0330Tests measures both)
        juce::ignoreUnused(middleSeen);
        expect(! rightSeen, "no sound's plate at the title bar's right end (0.33.0)");
        const auto inBarRow = [](const Part& p) { return p.area.getY() > top::barTop && p.area.getBottom() < top::barTop + top::barPlateHeight; };
        const auto rowCaps = ofKind(parts, { "cap" }, inBarRow);
        for (const auto& p : rowCaps)
        {
            same(p.area.getY(), top::buttonTop, "the bar: \"" + p.text + "\"'s top");
            same(p.area.getHeight(), top::buttonHeight, "the bar: \"" + p.text + "\"'s height");
        }
        const auto capNamed = [&rowCaps](const juce::String& words)
        {
            for (const auto& p : rowCaps)
                if (p.text == words)
                    return std::optional<Part>(p);
            return std::optional<Part>();
        };
        const auto nameCap = capNamed("sound name"), saveCap = capNamed("Save"), revertCap = capNamed("Revert");
        expect(! nameCap.has_value() && ! saveCap.has_value() && ! revertCap.has_value(), "the name, Save and Revert out of the title bar (0.33.0)");
        if (nameCap && saveCap && revertCap)
        {
            const auto middleCaps = ofKind(rowCaps, { "cap" }, [&](const Part& p) { return p.area.getX() >= top::middlePlate().getX() && p.area.getRight() <= top::middlePlate().getRight(); });
            expectEquals(static_cast<int>(middleCaps.size()), 5, "previous, the name, next, Save and Revert on the middle plate");
            if (middleCaps.size() == 5)
            {
                same(middleCaps[0].area.getX() - top::middlePlate().getX(), top::barPad, "previous 5 in from the middle plate");
                gaps({ middleCaps[0], middleCaps[1], middleCaps[2] }, 1.0f, "previous, the name and next joined");
                same(middleCaps[3].area.getX() - middleCaps[2].area.getRight(), 8.0f, "Save 8 after next");
                same(middleCaps[4].area.getX() - middleCaps[3].area.getRight(), 1.0f, "Save and Revert joined");
                same(top::middlePlate().getRight() - middleCaps[4].area.getRight(), top::barPad, "Revert 5 in from the middle plate's end");
            }
        }
        // 0.32.0 (D647): the views left of the sound's plate, Play and Editor one joined pair; no eye
        const auto views = ofKind(rowCaps, { "cap" }, [](const Part& p) { return p.area.getRight() <= top::middlePlate().getX(); });
        expect(views.size() >= 7, "Layer A, Layer B, Matrix, Play, Editor, Controls and Keys left of the sound: " + juce::String(static_cast<int>(views.size())));
        expect(ofKind(parts, { "mark" }, [](const Part& p) { return p.text == "eye"; }).empty(), "no eye");
        for (const auto& t : ofKind(parts, { "text" }, [&rowCaps](const Part& p)
                                    {
                                        for (const auto& c : rowCaps)
                                            if (c.area.contains(p.area.getCentre()))
                                                return true;
                                        return false;
                                    }))
            same(t.area.getCentreY(), top::buttonTop + top::buttonHeight * 0.5f, "the bar: \"" + t.text + "\" on its buttons' middle");

        // the sound list's popup (D604, the Sounds lane's head and display before): its plate 4 under the middle plate and
        // as wide; the room line, then the search and its two caps on one top and bottom, 8 apart, By kind ending with the
        // display (a well) and the search starting with it; Browse under the display at its right
        board.openBrowser();
        panel.frameNow();
        expect(board.soundListOpen(), "the sound's name opens the popup");
        auto& list = board.soundList();
        const auto at = board.getLocalPoint(&list, juce::Point<int>()).toFloat();
        const auto plate = list.plateArea() + at;
        same(plate.getX(), top::middlePlate().getX(), "the popup under the middle plate");
        same(plate.getY(), top::middlePlate().getBottom() + 4.0f, "the popup 4 under the middle plate");
        same(plate.getWidth(), top::middlePlateWidth, "the popup as wide as the middle plate");
        const auto listParts = partsOf(board, &list);
        wholePixels(listParts, "the sound list's popup");
        // 0.32.0 (D647): Init's block (its heading, its row and a hair line, 60) at the very top, over the room line
        if (auto* init = board.map().find("list.init"))
        {
            const auto initArea = board.getLocalArea(init->getParentComponent(), init->getBounds()).toFloat();
            expect(initArea.getBottom() <= plate.getY() + list.platePad + list.initBlock, "Init over the room line: " + initArea.toString());
            same(initArea.getX(), plate.getX() + list.platePad, "Init 8 in from the plate");
        }
        else
            expect(false, "Init at the top of the popup (list.init)");
        const float headTop = plate.getY() + list.platePad + list.initBlock + list.roomLineHeight + 6.0f;
        const auto head = ofKind(listParts, { "cap", "well" }, [headTop](const Part& p) { return std::abs(p.area.getY() - headTop) < 3.0f; });
        expectEquals(static_cast<int>(head.size()), 3, "the search, By room, By kind (no Into since WP14)");
        for (const auto& p : head)
            same(p.area.getBottom(), head.front().area.getBottom(), "the list's head: bottom");
        if (head.size() == 3)
            gaps({ head[0], head[1], head[2] }, 8.0f, "the list's head"); // 0.25.0: check on the first run
        expect(ofKind(listParts, { "text" }, [](const Part& p) { return p.text == "Into"; }).empty(), "no Into over the list");
        const auto display = ofKind(listParts, { "screen" });
        expectEquals(static_cast<int>(display.size()), 1, "the display");
        if (! display.empty())
        {
            same(display.front().area.getY(), (list.listArea() + at).getY(), "the display where the list says");
            same(display.front().area.getX(), plate.getX() + list.platePad, "the display 8 in from the plate");
            same(plate.getRight() - list.platePad, display.front().area.getRight(), "the display 8 in from the plate's end");
            if (! head.empty())
            {
                same(head.back().area.getRight(), display.front().area.getRight(), "By kind ends with the display");
                same(head.front().area.getX(), display.front().area.getX(), "the search starts with the display");
                same(display.front().area.getY() - head.front().area.getBottom(), 4.0f, "the display 4 under the head");
            }
            if (auto* browse = board.map().find("list.browse"))
            {
                const auto b = board.getLocalArea(browse->getParentComponent(), browse->getBounds()).toFloat();
                same(b.getRight(), display.front().area.getRight(), "Browse ends with the display");
                same(b.getY() - display.front().area.getBottom(), 6.0f, "Browse 6 under the display");
            }
            else
                expect(false, "Browse in the popup's foot");
        }
        for (const auto& t : ofKind(listParts, { "text" }, [&head](const Part& p) { return ! head.empty()
                                                                                     && p.area.getCentreY() > head.front().area.getY() && p.area.getCentreY() < head.front().area.getBottom(); }))
            same(t.area.getCentreY(), head.front().area.getCentreY(), "the list's head: \"" + t.text + "\" on its middle");
        expect(board.closeSoundList(), "the popup closes");
        panel.frameNow();
    }

    /** The Play view's lanes (0.29.0, the designer's note of 20 December; before, 0.25.0's three side by side, D604): two
        rows 10 under the pinned row, 204 high: the Arp 1000 wide from the left line; under it, 10 lower, the Voices 432
        and the Chord 293 10 after it (0.32.0, D647; the Chord 10 after the Arp on the first row before); each 97 high, its card 28 in and 6 from the other edges, 85 high; the upright
        switches' pills and the knobs of a card on one middle; the top bar's Arp cap on the bar's middle. */
    ALIGN_TEST_APART void arpBoxLines(PanelEditor& panel)
    {
        beginTest("The Play lanes: two rows, one top and foot a row, 10 apart, the cards, the pills and knobs on one middle; the Arp cap");
        namespace lid = coolsynth::panel::closedLid;
        auto& board = panel.board();
        auto& box = board.arpBox();
        // the arp's knobs show in either state (pale while it is off); the arp on here, off again at the end
        const bool arpWasOn = box.arpOnShown();
        if (! arpWasOn)
            expect(panel.clickForMcp("arp.on").startsWith("Clicked"), "the arp on");
        panel.frameNow();
        expect(box.isVisible(), "the lanes shown");
        expect(box.arpOnShown(), "the Arp lane with the arp on");
        const auto parts = partsOf(board);
        wholePixels(parts, "the lanes");
        // the lanes 10 under the pinned row (Controls shown, runTest): 375 to 579
        const float lanesTop = lid::lanesTopOf(true);
        const auto lanes = ofKind(parts, { "lane" }, [lanesTop](const Part& p) { return p.area.getY() >= lanesTop - 2.0f && p.area.getBottom() <= lanesTop + lid::laneHeight + 1.0f; });
        expectEquals(static_cast<int>(lanes.size()), 3, "Arp, Chord and Voices");
        const std::array<juce::Rectangle<float>, 3> laneOf { lid::arpLane(lanesTop), lid::chordLane(lanesTop), lid::voicesLane(lanesTop) };
        const std::array<const char*, 3> laneName { "the Arp lane", "the Chord lane", "the Voices lane" };
        for (std::size_t i = 0; i < laneOf.size(); ++i)
        {
            bool found = false;
            for (const auto& l : lanes)
                found = found || (std::abs(l.area.getX() - laneOf[i].getX()) < 0.5f && std::abs(l.area.getY() - laneOf[i].getY()) < 0.5f);
            expect(found, juce::String(laneName[i]) + " at " + laneOf[i].toString());
        }
        same(laneOf[0].getX(), lid::left, "the Arp lane on the left line");
        // 0.32.0 (D647): the Chord on the second row, 10 after the Voices
        same(laneOf[1].getX() - laneOf[2].getRight(), lid::gap, "the Chord lane 10 after the Voices'");
        same(laneOf[1].getY(), laneOf[2].getY(), "the Chord lane on the Voices' row");
        same(laneOf[2].getY() - laneOf[0].getBottom(), lid::gap, "the Voices lane 10 under the Arp's");
        same(laneOf[2].getX(), lid::left, "the Voices lane on the left line");
        same(laneOf[2].getBottom() - lanesTop, lid::laneHeight, "the two rows 204 high");
        for (const auto& l : lanes)
        {
            same(l.area.getHeight(), lid::rowHeight, "a lane 97 high");
            expect(l.area.getRight() <= lid::right + 0.01f, "inside the right line: " + l.area.toString());
        }

        // the cards: 28 in, 6 from the other edges, 85 high
        const auto inBox = [&box](const Part& p) { return box.getBounds().toFloat().contains(p.area.getCentre()); };
        const auto cards = ofKind(parts, { "plate" }, inBox);
        expectEquals(static_cast<int>(cards.size()), 3, "the Arp, Chord and Voices cards");
        for (std::size_t i = 0; i < laneOf.size(); ++i)
        {
            const auto want = lid::cardOf(laneOf[i]);
            bool found = false;
            for (const auto& c : cards)
                found = found || c.area == want;
            expect(found, juce::String(laneName[i]) + "'s card at " + want.toString());
            same(want.getHeight(), lid::cardHeight, "a card 85 high");
        }

        // a card's pills and knobs on one middle (his cs-knob and cs-pill, centred on the card's row)
        const auto onBoard = [&board](juce::Component& c, juce::Rectangle<float> r) { return r + board.getLocalPoint(&c, juce::Point<int>()).toFloat(); };
        const auto pillOf = [&](const char* name)
        {
            auto* b = dynamic_cast<coolsynth::panel::CapButton*>(board.map().find(name));
            expect(b != nullptr, juce::String(name) + " a switch");
            return b != nullptr ? box.pillTrack(*b) + box.getPosition().toFloat() : juce::Rectangle<float>();
        };
        const auto middles = [&](const std::vector<const char*>& pills, const std::vector<Knob*>& row, const juce::String& what)
        {
            if (row.empty())
                return;
            const float middle = onBoard(*row.front(), row.front()->getLocalBounds().toFloat()).getCentreY();
            for (auto* k : row)
            {
                same(onBoard(*k, k->nameArea()).getCentreY(), onBoard(*row.front(), row.front()->nameArea()).getCentreY(), what + ": " + k->name + "'s name line");
                same(onBoard(*k, k->numberArea()).getCentreY(), onBoard(*row.front(), row.front()->numberArea()).getCentreY(), what + ": " + k->name + "'s value line");
            }
            for (const auto* name : pills)
            {
                const auto pill = pillOf(name);
                same(pill.getWidth(), 14.0f, what + ": " + name + "'s pill 14 wide");
                same(pill.getHeight(), 38.0f, what + ": " + name + "'s pill 38 high");
                logMessage(what + ": " + name + "'s pill " + pill.toString() + ", the knobs' middle " + juce::String(middle, 1));
            }
        };
        std::vector<Knob*> arpRow, chordRow;
        const auto all = box.knobs();
        for (std::size_t i = 0; i < all.size(); ++i)
            (i < static_cast<std::size_t>(coolsynth::panel::ArpBox::arpKnobCount) ? arpRow : chordRow).push_back(all[i]);
        expectEquals(static_cast<int>(arpRow.size()), 11, "the Arp's eleven knobs");
        expectEquals(static_cast<int>(chordRow.size()), 2, "Chord and Strum");
        middles({ "arp.on", "arp.latch", "arp.rhythm" }, arpRow, "the Arp card");
        middles({ "chord.on" }, chordRow, "the Chord card");
        middles({}, box.voicesKnobs(), "the Voices card"); // 0.31.0: no Arp switch in it
        // 0.32.0 (D647): the Chord on the second row: its names on the Voices' name line, and a row lower than the Arp's
        const auto voicesRow = box.voicesKnobs();
        if (! voicesRow.empty() && ! chordRow.empty())
            same(onBoard(*chordRow.front(), chordRow.front()->nameArea()).getCentreY(), onBoard(*voicesRow.front(), voicesRow.front()->nameArea()).getCentreY(),
                 "the Chord's names on the Voices' name line");
        if (! arpRow.empty() && ! chordRow.empty())
            same(onBoard(*chordRow.front(), chordRow.front()->nameArea()).getCentreY() - onBoard(*arpRow.front(), arpRow.front()->nameArea()).getCentreY(),
                 lid::rowHeight + lid::gap, "the Chord's names a row under the Arp's");
        // the three pills of the Arp card on one top and foot; the Chord's at the same place in its lane, a row lower
        const auto arpPill = pillOf("arp.on");
        for (const auto* name : { "arp.latch", "arp.rhythm" })
        {
            const auto pill = pillOf(name);
            same(pill.getY(), arpPill.getY(), juce::String(name) + "'s pill on Arp's top");
            same(pill.getBottom(), arpPill.getBottom(), juce::String(name) + "'s pill on Arp's foot");
        }
        {
            const auto pill = pillOf("chord.on");
            same(pill.getY() - laneOf[1].getY(), arpPill.getY() - laneOf[0].getY(), "chord.on's pill on Arp's top, a row lower");
            same(pill.getBottom() - laneOf[1].getY(), arpPill.getBottom() - laneOf[0].getY(), "chord.on's pill on Arp's foot, a row lower");
        }
        if (! arpWasOn)
            expect(panel.clickForMcp("arp.on").startsWith("Clicked"), "the arp off again");
        panel.frameNow();
        expect(box.arpOnShown() == arpWasOn, "as it was");

        // the top bar's Arp cap: 10 after Redo (0.25.0, D604, the designer's header); its width from Inter's "Arp", 12
        // each side and the lens's 14
        auto* cap = board.map().find("play.arp");
        auto* redo = board.map().find("redo");
        expect(cap != nullptr && redo != nullptr);
        if (cap != nullptr && redo != nullptr)
        {
            same(static_cast<float>(cap->getX() - redo->getRight()), 10.0f, "the Arp cap 10 after Redo");
            same(static_cast<float>(cap->getBounds().getCentreY()), 24.0f, "the Arp cap on the bar's middle, 10 + 14");
            expectEquals(cap->getWidth(), static_cast<int>(std::ceil(coolsynth::panel::widthOf(coolsynth::panel::type::cap(), "Arp") + 24.0f + 14.0f)), "Inter's Arp, 24 and the lens");
        }
    }

    /** A layer's slots by type name, an empty name an empty slot: sources, filters and shapers, inserts; or the master
        effects with layer -1. */
    void setSlots(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        auto& model = synth.getInterfaceModel();
        const auto put = [&](int owner, int section, int slot, const juce::String& type)
        {
            const auto slots = model.slotsOf(section, owner);
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId));
            expect(choice != nullptr);
            if (choice == nullptr)
                return;
            const int index = type.isEmpty() ? 0 : choice->choices.indexOf(type);
            expect(index >= 0, "the type " + type);
            model.setSlotType(owner, section, slot, std::max(0, index));
        };
        if (layer < 0)
        {
            for (int i = 0; i < 6; ++i)
                put(0, 3, 6 + i, inserts[i]);
            return;
        }
        for (int i = 0; i < 3; ++i)
        {
            put(layer, 0, i, sources[i]);
            put(layer, 1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(layer, 3, i, inserts[i]);
    }

    /** The chain's lines (0.10.0, WP29's topStrip, in place of the glass's; 0.25.0, D604: the designer's one-line chips),
        from its layout and its printed parts, each offset in the log: every chip of a row on one top and one height, its
        name on the row's baseline, 10 in; the links and the master's chevrons on a row's middle or on both rows' middle;
        the letters on their row's middle; the chain's end at the scope, the scope 12 inside its plate; an empty layer
        B: one row the plate's full height (0.32.0, D647; its dashed box on B's row before). */
    ALIGN_TEST_APART void chainLines(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        using PlayStrip = coolsynth::panel::PlayStrip;
        beginTest("The chain: its rows, names and lines on their baselines, its joins on the chips' middle, its letters, the scope in its plate");
        auto& board = panel.board();
        auto& strip = board.playStrip();
        // WP29's typical sound: two sources in A, a filter each, two master effects
        setSlots(synth, 0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        setSlots(synth, 1, { "Wavetable", "", "" }, { "SVF", "", "" }, { "", "", "", "", "", "" });
        setSlots(synth, -1, {}, {}, { "Delay", "Reverb", "", "", "", "" });
        panel.frameNow();
        const auto& laid = strip.chainShown();
        // D604, the designer's flex: four chips on A (VA, Noise, Ladder, Amp) and one master column share his rows' column
        // (the chain plate's inside less the scope's 180 and the 14 before it; the chips from its letter's 12 and 4): the
        // links of 20, the bracket's 3 + 9 and a link each side of the column counted; at most five a row's width
        const auto plateOfChain = coolsynth::panel::topLayout::chainPlate();
        const float hisColumn = (plateOfChain.getRight() - 12.0f - 180.0f - 14.0f) - (plateOfChain.getX() + 12.0f);
        const float fullChip = std::floor((hisColumn - 4.0f * 4.0f) / 5.0f - 16.0f);
        same(PlayStrip::chipFullWidth, fullChip, "the full width, five a row filling the designer's column");
        // 0.32.0 (D647): every tile one width, the room shared evenly up to 140: the tiles start 6 after the row's letter
        // (a button 20 wide), so the column is 26 shorter than the letter's 12 and 4 left; row A's four tiles and the one
        // master column share it after three links of 20, the bracket (3 + 9) and a link each side of the column
        const float tilesColumn = hisColumn - 20.0f - 6.0f;
        const float sharedChip = std::min(PlayStrip::tileLargest, std::floor((tilesColumn - 3.0f * 20.0f - (3.0f + 9.0f) - 2.0f * 20.0f) / 5.0f));
        same(laid.chipWidth, sharedChip, "the chain's one tile width");
        // over 70: not crowded, the links stay 20, the middle step (the lamp, the name 16 in, the bar)
        expect(! laid.crowded && sharedChip > 70.0f && sharedChip >= PlayStrip::tileFloor, "the typical sound's chips at the rows' even share, " + juce::String(sharedChip, 0));
        const auto at = strip.getPosition().toFloat();
        juce::StringArray offsets;
        const auto note = [&offsets](const juce::String& what, float offset) { offsets.add(what + " " + juce::String(offset, 2)); };
        auto parts = partsOf(board, &strip);
        const auto printed = [&](const juce::String& text, juce::Rectangle<float> within)
        {
            for (const auto& p : ofKind(parts, { "text" }, [&](const Part& q) { return q.text == text; }))
                if (within.contains(p.area.getCentre()))
                    return std::optional<Part>(p);
            return std::optional<Part>();
        };

        // the rows (0.25.0, D604): A and B 42 high, 10 apart, centred in the chain plate (80 and 132); the master's
        // columns after the bracket, a pair on A's and B's rows, a single on both rows' middle (106); each chip one line,
        // its name on one baseline a row, 10 in (its edge 2 and padding 8; D604 took the second line away)
        const auto chainPlate = coolsynth::panel::topLayout::chainPlate();
        const float rowA = std::floor(chainPlate.getCentreY() - 42.0f - 5.0f), rowB = rowA + 52.0f, both = rowA + 26.0f;
        const std::array<float, 3> rowTops { rowA, rowB, both };
        for (int row = 0; row < 3; ++row)
        {
            std::optional<float> names;
            for (const auto& c : laid.chips)
            {
                if (c.row != row)
                    continue;
                if (row < 2)
                    same(c.area.getY(), rowTops[static_cast<std::size_t>(row)], "row " + juce::String(row) + ": " + c.card + "'s top");
                else
                    expect(std::abs(c.area.getY() - rowA) < 1.0f || std::abs(c.area.getY() - rowB) < 1.0f || std::abs(c.area.getY() - both) < 1.0f,
                           c.card + " on A's row, B's or both rows' middle: " + c.area.toString());
                same(c.area.getHeight(), 42.0f, "row " + juce::String(row) + ": " + c.card + "'s height");
                same(c.area.getWidth(), sharedChip, c.card + " at the rows' even share");
                expectEquals(c.step, 1, c.card + ": the middle step (42 high, " + juce::String(c.area.getWidth(), 0) + " wide)");
                const auto chipArea = c.area + at;
                if (const auto n = printed(c.shown, chipArea))
                {
                    if (! names.has_value())
                        names = n->area.getBottom() - chipArea.getY();
                    same(n->area.getBottom() - chipArea.getY(), *names, "row " + juce::String(row) + ": " + c.shown + " on the row's baseline");
                    // 0.32.0 (D647): from the middle step on, the lamp's room (6 in, 6 across, 4 after) before the name
                    same(n->area.getX() - chipArea.getX(), 16.0f, c.card + "'s name 16 in, after the lamp");
                }
                else
                    expect(false, c.card + "'s name printed: " + c.shown);
            }
            if (names.has_value())
                note("row " + juce::String(row) + ": the name's baseline in its chip", *names);
        }
        // the links on their row's middle; the master's chevrons (into and between its columns, and down a pair) on both
        // rows' middle
        for (const auto& j : laid.joins)
        {
            const float middle = j.area.getCentreY();
            bool onRow = false;
            for (const auto top : rowTops)
                onRow = onRow || std::abs(middle - (top + 21.0f)) < 0.01f;
            expect(onRow, "the join " + j.text + " at " + j.area.toString() + " on a row's middle");
        }
        // the letters on their row's middle (in 12 from the chain's left, 34); 0.32.0 (D647): each a button 20 wide by its
        // row, the picked row's (layer A's here) lit, its letter 4 under the middle with the lamp's dot over it
        for (int r = 0; r < 2; ++r)
        {
            const auto letter = printed(r == 0 ? "A" : "B", juce::Rectangle<float>(chainPlate.getX(), rowTops[static_cast<std::size_t>(r)], 28.0f, 42.0f) + at);
            expect(letter.has_value(), juce::String(r == 0 ? "A" : "B") + " printed");
            const float below = 0.0f; // 0.33.0: plain letters, the picked one on its plate
            if (letter.has_value())
            {
                same(letter->area.getCentreY() - at.y, rowTops[static_cast<std::size_t>(r)] + 21.0f + below,
                     juce::String(r == 0 ? "A on" : "B on") + " its row's middle");
                note(juce::String(r == 0 ? "A" : "B") + "'s middle less its row's", letter->area.getCentreY() - at.y - rowTops[static_cast<std::size_t>(r)] - 21.0f);
            }
            const auto button = ofKind(parts, { "letter" }, [&](const Part& p) { return p.text.startsWith(r == 0 ? "A" : "B") && p.area.getWidth() < 21.0f; });
            expectEquals(static_cast<int>(button.size()), 1, juce::String(r == 0 ? "A" : "B") + "'s letter button");
            if (button.size() == 1)
            {
                same(button[0].area.getWidth(), 20.0f, juce::String(r == 0 ? "A" : "B") + "'s button 20 wide");
                same(button[0].area.getY() - at.y, rowTops[static_cast<std::size_t>(r)], juce::String(r == 0 ? "A" : "B") + "'s button on its row");
            }
        }
        expect(! ofKind(parts, { "letter" }, [](const Part& p) { return p.text.endsWith("picked"); }).empty(), "the picked row's letter on its plate");
        // the chain's end at the scope (D604: the last chevron reaches the scope's edge); the scope 180 by 94 on A's row,
        // 12 inside the chain plate's right end (804 since the frame of 20 to 1260)
        const auto scopeBox = PlayStrip::scopeBoxArea();
        expect(laid.right <= scopeBox.getX() + 0.5f, "the chain ends at " + juce::String(laid.right, 1) + ", at the scope's " + juce::String(scopeBox.getX(), 1));
        const auto scope = ofKind(parts, { "screen" }, [](const Part& p) { return p.text == "scope"; });
        const auto plates = ofKind(parts, { "strip" }, [](const Part& p) { return std::abs(p.area.getY() - coolsynth::panel::topLayout::platesTop) < 0.5f; });
        expect(scope.size() == 1 && plates.size() == 2, "the scope and the two plates");
        if (scope.size() == 1 && plates.size() == 2)
        {
            same(plates[0].area.getRight() - scope[0].area.getRight(), 12.0f, "the scope 12 inside the chain plate");
            same(scope[0].area.getX() - at.x, chainPlate.getRight() - 12.0f - 180.0f, "the scope 180 wide, at 804");
            same(scope[0].area.getY() - at.y, rowA, "the scope's top on A's row");
            same(scope[0].area.getBottom() - at.y, rowB + 42.0f, "the scope's foot on B's row's");
            note("the scope's room after the chain's end", scope[0].area.getX() - laid.right - at.x);
        }

        // an empty layer B (0.32.0, D647: no row, no dashed box): one layer, its row the plate's full height from A's top
        // to B's foot (94), A's letter on that row's middle, no B
        synth.getInterfaceModel().clearLayer(1);
        panel.frameNow();
        parts = partsOf(board, &strip);
        expect(ofKind(parts, { "box" }, [](const Part& p) { return p.text == "empty"; }).empty(), "an empty layer B: no dashed box");
        const auto& one = strip.chainShown();
        expect(one.single, "one layer: the chain in one row");
        for (const auto& c : one.chips)
            if (c.row == 0)
            {
                same(c.area.getY(), rowA, c.card + " from A's top");
                same(c.area.getBottom(), rowB + 42.0f, c.card + " to B's foot, the plate's full height");
            }
        expect(! printed("B", juce::Rectangle<float>(chainPlate.getX(), rowB, 28.0f, 42.0f) + at).has_value(), "no B letter");
        if (const auto letterA = printed("A", juce::Rectangle<float>(chainPlate.getX(), rowA, 28.0f, rowB + 42.0f - rowA) + at))
            same(letterA->area.getCentreY() - at.y, 0.5f * (rowA + rowB + 42.0f), "A on its full row's middle");
        else
            expect(false, "A printed");
        logMessage("the chain's offsets: " + offsets.joinIntoString("; "));
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    /** The top card and the pinned row (0.10.0, WP29; 0.25.0, D604: the designer's "Consolidate master stuff"): the card
        from 20 to 1260 (his face 10 in, 10 of padding), 58 to 231; its chain plate and faders plate on one top and bottom
        (64 to 191), from 26 to 1254, 6 apart, the faders plate 252 wide; the six sliders on one name line and one value
        line along the card's foot, the faders on theirs; in the pinned row his card alone, the places, handles, tags and
        free rings. */
    void topStrip(coolsynth::panel::Board& board, const juce::String& what)
    {
        namespace top = coolsynth::panel::topLayout;
        auto& strip = board.playStrip();
        const auto parts = partsOf(board, &strip);
        const auto card = ofKind(parts, { "card" }, [](const Part& p) { return p.area.getBottom() <= top::cardBottom + 1.0f; });
        expectEquals(static_cast<int>(card.size()), 1, what + ": the top card");
        if (card.size() == 1)
        {
            same(card[0].area.getX(), 20.0f, what + ": the card from 20 (his face's margin 10 and padding 10)");
            same(card[0].area.getRight(), 1260.0f, what + ": the card to 1260");
            same(card[0].area.getY(), top::cardTop, what + ": the card at 58");
            same(card[0].area.getBottom(), top::cardBottom, what + ": the card to 231");
        }
        const auto plates = ofKind(parts, { "strip" }, [](const Part& p) { return p.area.getBottom() <= top::platesBottom + 1.0f; });
        expectEquals(static_cast<int>(plates.size()), 2, what + ": the card's two plates");
        if (plates.size() == 2)
        {
            same(plates[0].area.getY(), top::platesTop, what + ": the plates at 64 (6 into the card)");
            same(plates[0].area.getY(), plates[1].area.getY(), what + ": the plates' tops");
            same(plates[0].area.getBottom(), plates[1].area.getBottom(), what + ": the plates' bottoms");
            same(plates[0].area.getBottom(), top::platesBottom, what + ": to 191");
            same(plates[0].area.getX(), top::left + top::cardPad, what + ": from 26");
            same(plates[1].area.getRight(), top::right - top::cardPad, what + ": to 1254");
            same(plates[1].area.getWidth(), top::fadersWidth, what + ": the faders plate 252 wide");
            gaps(plates, top::platesGap, what + ": the plates, the designer's 6 apart");
        }
        // D604: the Always plate and its label went; its Glide, Brightness and Space are three of the card's sliders
        expect(ofKind(parts, { "text" }, [](const Part& p) { return p.text == "Always"; }).empty(), what + ": no Always label");
        const auto lines = [&](std::initializer_list<const char*> names, const juce::String& group)
        {
            std::optional<float> nameLine, valueLine;
            for (const auto* n : names)
                if (auto* k = dynamic_cast<Knob*>(board.map().find(n)))
                {
                    const auto origin = board.getLocalPoint(k, juce::Point<int>()).toFloat();
                    const float nameY = (k->nameArea() + origin).getCentreY(), valueY = (k->numberArea() + origin).getCentreY();
                    if (! nameLine.has_value())
                    {
                        nameLine = nameY;
                        valueLine = valueY;
                    }
                    same(nameY, *nameLine, what + ": " + n + "'s name on " + group + "'s line");
                    same(valueY, *valueLine, what + ": " + n + "'s value on " + group + "'s line");
                }
                else
                    expect(false, what + ": " + n + " a knob");
        };
        // D604: the six sliders along the card's foot (Balance, Detune, Spread from the editor's row; Glide, Brightness,
        // Space from the Always plate), their names and values on one line each
        lines({ "tab.balance", "tab.detune", "tab.spread", "glide", "brightness", "space" }, "the sliders");
        // the item (its name, slider and value, what takes the mouse) inside the row; the component is 8 taller under it
        // for the handle's shadows (PlayStrip::placeSliders)
        for (const auto* n : { "tab.balance", "space" })
            if (auto* k = dynamic_cast<Knob*>(board.map().find(n)))
            {
                const auto origin = board.getLocalPoint(k, juce::Point<int>()).toFloat();
                const auto r = k->placement.has_value() ? k->placement->hit + origin : k->getLocalBounds().toFloat() + origin;
                expect(r.getY() >= top::stripBarTop - 0.5f && r.getBottom() <= top::stripBarTop + top::stripBarHeight + 0.5f,
                       what + ": " + n + " within the sliders' row, 197 to 225: " + r.toString());
            }
        lines({ "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" }, "the faders");

        // D604: the lid's button and the Pinned button's column went; the bar's view switch is checked in closedLid

        // the pinned row (Controls), when shown: his card alone (his .lane holds it with no margin: no inset, no grained
        // plate round it), 20 to 1260, 76 high 10 down its section (290 to 366 in the main view), 6 of padding round
        // eight places 148 by 64 at 16 (296 on the board), from 26 on 154.25 (whole pixels)
        auto& macros = strip.macroStrip();
        if (! macros.isVisible())
            return;
        const auto macroParts = partsOf(board, &macros);
        const auto plate = ofKind(macroParts, { "strip" });
        expectEquals(static_cast<int>(plate.size()), 1, what + ": the pinned row's box");
        if (plate.size() != 1)
            return;
        same(plate[0].area.getX(), 20.0f, what + ": the pinned row from 20");
        same(plate[0].area.getRight(), 1260.0f, what + ": to 1260");
        same(plate[0].area.getHeight(), 76.0f, what + ": 76 high (his card: 6 + 64 + 6)");
        same(plate[0].area.getY() - static_cast<float>(board.getLocalPoint(&macros, juce::Point<int>()).y), static_cast<float>(top::sectionGap),
             what + ": 10 down its section");
        const auto box = ofKind(macroParts, { "pinned box" });
        expectEquals(static_cast<int>(box.size()), 1, what + ": the pinned row's card");
        if (box.size() == 1)
            expect(box[0].area == plate[0].area, what + ": the card is the row's whole box, nothing round it: " + box[0].area.toString());
        const float placeX0 = 26.0f, placePitch = 154.25f, placeWidth = 148.0f, placeTop = 6.0f, wordsX = 69.0f, knobMiddle = 36.0f;
        const auto placeX = [placeX0, placePitch](int i) { return std::round(placeX0 + placePitch * static_cast<float>(i)); };
        // a place's x is rounded (place 8 at 1106, not 1105.75): a pixel of slack, or its own left edge reads as the place before
        const auto placeOf = [placeX0, placePitch](float x) { return juce::jlimit(0, 7, static_cast<int>(std::floor((x - placeX0 + 1.0f) / placePitch))); };
        const auto places = ofKind(macroParts, { "place" });
        expectEquals(static_cast<int>(places.size()), 8, what + ": eight places");
        for (std::size_t i = 0; i < places.size() && i < 8; ++i)
        {
            same(places[i].area.getX(), placeX(static_cast<int>(i)), what + ": place " + juce::String(static_cast<int>(i) + 1) + "'s x");
            same(places[i].area.getWidth(), placeWidth, what + ": a place 148 wide");
            same(places[i].area.getHeight(), 64.0f, what + ": a place 64 high");
            same(places[i].area.getY() - plate[0].area.getY(), placeTop, what + ": a place 6 into the card (16 into the section)");
        }
        // only a macro has a handle (WP31: a pin, a default and a free knob have nothing to drag; q14 A: 15 square);
        // D604: in the place's lower right corner, 3 from its right and its foot
        const auto grips = ofKind(macroParts, { "handle" });
        int macroKnobs = 0;
        for (int i = 0; i < 8; ++i)
            if (strip.hasGrip(i))
                ++macroKnobs;
        expectEquals(static_cast<int>(grips.size()), macroKnobs, what + ": a handle for every macro (" + juce::String(macroKnobs) + " macros)");
        for (const auto& h : grips)
        {
            same(h.area.getWidth(), coolsynth::panel::PlayStrip::handleSize, what + ": a handle 15 wide");
            same(h.area.getHeight(), coolsynth::panel::PlayStrip::handleSize, what + ": a handle 15 high");
            same(h.area.getBottom() - plate[0].area.getY(), placeTop + 64.0f - 3.0f, what + ": a handle 3 over its place's foot");
            same(h.area.getRight(), placeX(placeOf(h.area.getX())) + placeWidth - 3.0f, what + ": a handle 3 in from its place's right end");
        }
        // the tags: at the place's words (69 in), 9 into the place, 14 high, no wider than the words' room (148 - 69 - 10)
        for (const auto& tag : ofKind(macroParts, { "tag" }))
        {
            const int place = placeOf(tag.area.getX());
            same(tag.area.getX(), placeX(place) + wordsX, what + ": tag " + tag.text + " at its place's words");
            same(tag.area.getY() - plate[0].area.getY(), placeTop + 9.0f, what + ": tag " + tag.text + " 9 into its place");
            same(tag.area.getHeight(), 14.0f, what + ": tag " + tag.text + " 14 high");
            expect(tag.area.getWidth() <= placeWidth - wordsX - 10.0f + 0.5f, what + ": tag " + tag.text + " at most 69 wide");
        }
        for (const auto& ring : ofKind(macroParts, { "free ring" }))
        {
            const int place = placeOf(ring.area.getCentreX() - knobMiddle);
            same(ring.area.getCentreX(), placeX(place) + knobMiddle, what + ": a free ring on its knob's middle");
            same(ring.area.getCentreY() - plate[0].area.getY(), placeTop + 32.0f, what + ": a free ring on the place's middle");
            same(ring.area.getWidth(), 46.0f, what + ": the designer's dotted ring, 48 less its 2 wide line");
        }
        knobLines(board, macros, what + ", the pinned row");
    }

    /** A layer's rack: each row's cards on one top (and one bottom when whole), from 71, the Sources and Filters rows on
        the four columns ending on 1263, the rows 8 apart, the head tags on one line, knob names and values on one line
        a row; the strip 8 under the effects and 8 over the modulator row, its chips 6 apart from 71 to 1263.
        0.11.0 (WP34, q4 C): the Sources' and Filters' cards end by 914 (WP36; 918 before); Amp EG and EG at 946 (WP36; 954
        before), to 1260 with their side column (WP39: always, 946 + 314; compact went); the Modulation lane 8 under the
        Filters lane, the effects 8 under it. WP39: a folded card is as tall as a normal one, so every card of a row
        shares one top and one bottom. */
    ALIGN_TEST_APART void rack(coolsynth::panel::Board& board, const juce::String& what)
    {
        auto& rack = board.rack();
        const auto parts = partsOf(board);
        wholePixels(parts, what);
        std::vector<std::vector<Part>> rows;
        for (int r = 0; r < 3; ++r)
        {
            auto& row = rack.row(r);
            if (! row.isVisible())
            {
                rows.push_back({});
                continue;
            }
            const auto bounds = board.getLocalArea(&row, row.getLocalBounds()).toFloat();
            // WP29: the loaded cards packed left from 40 (the effects' to 1260); no slot tag in a head. 0.11.0 (WP34): the
            // left lanes' cards to 914, Amp EG and EG in the right-hand column (from 922) at 946 (WP36: the column 342 at
            // 922, was 334 at 930 with its cards at 954)
            const auto all = ofKind(parts, { "plate" }, [&bounds](const Part& p) { return bounds.contains(p.area.getTopLeft()) && p.area.getHeight() >= 50.0f; });
            std::vector<Part> cards, right;
            for (const auto& c : all)
                (r < 2 && c.area.getX() >= 902.0f ? right : cards).push_back(c); // WP40: the right lane from 902 (0.25.0: his 20 to 1260)
            rows.push_back(all);
            const auto nameText = what + ", row " + juce::String(r + 1);
            expect(! all.empty(), nameText + ": cards");
            if (all.empty())
                continue;
            if (! cards.empty())
                // on 40; in the effects row of a layer with none of its own, the master effects' first card. 0.12.0 (WP38):
                // the master effects in their own lane from 922, its cards from 946 (was: after the layer's wide "+", 8
                // and the upright Master effects label, on 218)
                same(cards.front().area.getX(), r == 2 && cards.front().area.getX() > 100.0f ? 930.0f : 48.0f, nameText + " starts on 48 (930 in the master effects' lane; WP40, 0.25.0)");
            if (r < 2)
            {
                expectEquals(static_cast<int>(right.size()), 1, nameText + ": the Amp EG or EG card in the right-hand column");
                if (! right.empty())
                {
                    same(right.front().area.getX(), 930.0f, nameText + ": the right-hand card on 930 (WP40, 0.25.0)");
                    // WP34 q4 C: "cards to 1246, tab to 1260". WP36: 946 + 84 + 54 x 4 = 1246; WP39: its side column
                    // always, Amp EG and EG never fold: to 1260
                    same(right.front().area.getRight(), 1246.0f, nameText + ": 316 wide, to 1246 (WP40, 0.25.0)");
                }
                if (! cards.empty())
                    expect(cards.back().area.getRight() <= 888.0f, nameText + ": the left lane's cards end by 888 (WP40, 0.25.0): " + juce::String(cards.back().area.getRight()));
            }
            else if (! cards.empty())
                expect(cards.back().area.getRight() <= 1254.0f, nameText + ": the effects end by 1254 (WP40, 0.25.0): " + juce::String(cards.back().area.getRight()));
            for (const auto& c : all)
            {
                same(c.area.getY(), all.front().area.getY(), nameText + ": a card's top");
                same(c.area.getBottom(), all.front().area.getBottom(), nameText + ": a card's bottom");
                expect(ofKind(parts, { "tag" }, [&c](const Part& p) { return c.area.contains(p.area.getTopLeft()); }).empty(), nameText + ": no slot tag on a card (WP29)");
            }
            if (r < 2)
                gaps(cards, 6.0f, nameText); // WP40: 6 apart
            knobLines(board, row, nameText);
        }
        // the lanes 8 apart: a card's top 16 under the cards above (8 between the lanes, 4 of padding in each)
        const auto bottomOf = [](const std::vector<Part>& cards)
        {
            float b = 0.0f;
            for (const auto& c : cards)
                b = std::max(b, c.area.getBottom());
            return b;
        };
        // 0.11.0 (WP34, q4 C): the Sources and Filters lanes so; the effects lane follows the Modulation lane (below)
        if (! rows[0].empty() && ! rows[1].empty())
            same(rows[1].front().area.getY() - bottomOf(rows[0]), 24.0f, what + ": lanes 1 and 2 apart (0.33.0: the lanes 4 taller, their cards centred)");
        // the modulation lane (0.15.0, the designer's): the tiles in use on one line from 44, 6 apart; the settings card 6 under them from
        // 44, as wide as its parts (0.11.0, WP34: no Env 1 chip); 0.25.0 (D604): from 48 on his 20 to 1260, the room 1208
        // (the chain's chips in the top strip are chips too: only those under the tab row, 0.10.0)
        const auto chips = ofKind(parts, { "chip" }, [](const Part& p) { return p.area.getY() > 200.0f; });
        expectEquals(static_cast<int>(chips.size()), rack.strip().shownKeys().size(), what + ": the modulation lane's chips");
        expect(rack.strip().shownKeys().size() <= 11, what + ": one line of chips");
        if (! chips.empty())
        {
            gaps(chips, 6.0f, what + ": the chips' line");
            // 0.29.0 (D634): the eye button 44 square on the cards' line, 48; the tiles 6 after it
            same(chips.front().area.getX(), 98.0f, what + ": the tiles start on 98, after the eye on the cards' line");
            for (const auto& c : chips)
                same(c.area.getY(), chips.front().area.getY(), what + ": a chip's top");
            // 0.11.0 (WP34, q4 C): the Modulation lane 8 under the Filters lane, the effects lane 8 under the Modulation
            // lane's foot (its cards 4 in)
            if (! rows[1].empty())
                same(chips.front().area.getY() - bottomOf(rows[1]), 25.0f, // 0.15.0: 6, 9 and the tiles' 6; 0.25.1: his 10; 0.33.0: 3 more
                      what + ": the modulation lane 10 under the Filters lane (the cards and tiles 6 in)");
            const auto& effects = rack.row(2).isVisible() ? rows[2] : std::vector<Part> {};
            const auto modLane = ofKind(parts, { "lane" }, [&chips](const Part& p) { return p.area.contains(chips.front().area.getTopLeft()); });
            expectEquals(static_cast<int>(modLane.size()), 1, what + ": the modulation lane drawn round its chips");
            if (! effects.empty() && ! modLane.empty())
                same(effects.front().area.getY() - modLane.front().area.getBottom(), 17.0f, what + ": the effects lane 10 under the modulation lane (its cards 7 in since 0.33.0)");
            const auto plates = ofKind(parts, { "plate" }, [](const Part& p) { return p.area.getX() == 48.0f && p.area.getWidth() <= 1208.0f && p.area.getHeight() == 96.0f; });
            expect(! plates.empty() || rack.view().modulatorRowFolded, what + ": the modulator row's panel");
            for (const auto& p : plates)
            {
                same(p.area.getY() - chips.front().area.getBottom(), 6.0f, what + ": the settings card 6 under the tiles");
                expect(p.area.getRight() <= 1256.0f, what + ": the settings card inside the lane's room (48 + 1208)");
            }
        }
    }

    /** WP36 (D535; WP09's count and second ring gone): a modulated knob's rest dot at 6 o'clock on its ring's middle line,
        in the track's gap at the bottom, above its name; the value arc on that middle line; no count and no ring drawn.
        From the laid-out and drawn parts. */
    ALIGN_TEST_APART void modulatedKnob(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace sv3 = coolsynth::synth::v3;
        using Reach = coolsynth::ui::ModRoutings::Reach;
        beginTest("A modulated knob: its rest dot at 6 o'clock on the ring's middle line, in the track's gap, above its name; no count");
        auto& board = panel.board();
        auto& map = board.map();
        auto& routings = synth.getModRoutings();
        const auto src = [](sv3::ModSource s) { return static_cast<int>(s); };
        Knob* knob = nullptr;
        for (int k = 1; k <= 3 && knob == nullptr; ++k)
            if (auto* c = dynamic_cast<Knob*>(map.find("card.A.G1.knob." + juce::String(k)));
                c != nullptr && c->isVisible() && c->parameter() != nullptr && routings.reach(0, src(sv3::ModSource::env1), c->parameter()->getParameterID()) == Reach::yes)
                knob = c;
        expect(knob != nullptr, "a G1 knob a source can reach");
        if (knob == nullptr)
            return;
        const auto id = knob->parameter()->getParameterID();
        const auto before = routings.rows().size();
        expect(routings.add(0, src(sv3::ModSource::env1), id, 0.4f) >= 0);
        expect(routings.add(0, src(sv3::ModSource::lfo1), id, 0.25f) >= 0);
        expect(routings.add(0, src(sv3::ModSource::macro1), id, 0.15f) >= 0);
        expect(routings.add(0, src(sv3::ModSource::velocity), id, 0.1f) >= 0);
        panel.frameNow();
        knob->parameter()->setValueNotifyingHost(0.4f);
        panel.frameNow();
        (void) knob->setLive(0.55f);
        // WP36: every modulation kept on the knob (none drawn as a ring), no count; four sources: the rest dot in the ink
        expectEquals(static_cast<int>(knob->rings.size()), 4, "every modulation kept for the rest dot and the spans");
        expectEquals(knob->count, 0, "no count (WP36)");
        const auto ink = board.skin().colours.light ? juce::Colour(0xff1f2a31) : juce::Colour(0xffeef3f6);
        expect(knob->restDot().has_value() && *knob->restDot() == ink, "several sources: the rest dot in the ink");
        auto* card = map.find("card.A.G1");
        if (card != nullptr)
        {
            // the parts of the section the card is on (its kept image) and of the knob, those by this knob
            juce::Component* section = card;
            while (section != nullptr && dynamic_cast<Section*>(section) == nullptr)
                section = section->getParentComponent();
            const auto around = board.getLocalArea(knob->getParentComponent(), knob->getBounds()).toFloat().expanded(8.0f, 0.0f); // not the next knob, 54 on
            std::vector<Part> parts;
            for (const auto& p : partsOf(board, section != nullptr ? section : card))
                if (around.contains(p.area.getCentre()))
                    parts.push_back(p);
            // no "+N" count by the name, no ring round the knob
            const auto counts = ofKind(parts, { "text" }, [](const Part& p) { return p.text.length() > 1 && p.text.startsWith("+") && p.text.substring(1).containsOnly("0123456789"); });
            expectEquals(static_cast<int>(counts.size()), 0, "no count drawn");
            expectEquals(static_cast<int>(ofKind(parts, { "ring" }).size()), 0, "no ring drawn");
            const auto geo = coolsynth::kit::knobGeometry(knob->look());
            const auto hub = board.getLocalPoint(knob, knob->centre()); // the knob's middle on the board
            const auto nameBox = knob->nameArea() + board.getLocalPoint(knob, juce::Point<int>()).toFloat();
            const auto dots = ofKind(parts, { "rest dot" });
            const auto arcs = ofKind(parts, { "arc" });
            expectEquals(static_cast<int>(dots.size()), 1, "one rest dot drawn");
            expectEquals(static_cast<int>(arcs.size()), 1, "the value arc drawn");
            if (dots.size() == 1)
            {
                const auto& d = dots.front().area;
                // 6 o'clock: under the knob's middle, on the ring's middle line (halfway from the cap's edge to the ring's)
                expect(std::abs(d.getCentreX() - hub.x) < 0.01f, "the rest dot under the knob's middle: " + juce::String(d.getCentreX() - hub.x, 3) + " off");
                expect(std::abs(d.getCentreY() - hub.y - geo.middle) < 0.01f,
                       "the rest dot on the ring's middle line: " + juce::String(d.getCentreY() - hub.y, 2) + " under the middle, the line at " + juce::String(geo.middle, 2));
                expect(std::abs(d.getWidth() * 0.5f - geo.dot) < 0.01f, "its size the kit's: " + juce::String(d.getWidth(), 2));
                // in the track's gap at the bottom: the track runs 135 degrees either side of the top with flat ends, each
                // end the line from the track's inner edge (1 under the cap's edge) to the ring's at 135 degrees; the dot
                // keeps clear of both
                juce::Point<float> foot;
                for (const float side : { -1.0f, 1.0f })
                {
                    const auto towards = juce::Point<float>(side * std::sqrt(0.5f), std::sqrt(0.5f));
                    const juce::Line<float> end(hub + towards * (geo.cap - 1.0f), hub + towards * geo.outer);
                    const float clear = end.getDistanceFromPoint(d.getCentre(), foot) - geo.dot;
                    expect(clear > 0.0f, juce::String(side < 0.0f ? "the track's start" : "the track's end") + " clear of the rest dot by " + juce::String(clear, 2));
                }
                // above the name
                expect(d.getBottom() < nameBox.getY(), "the rest dot above the name: " + juce::String(nameBox.getY() - d.getBottom(), 2) + " between");
                logMessage("the rest dot: " + juce::String(d.getCentreY() - hub.y, 2) + " under the middle, "
                           + juce::String(nameBox.getY() - d.getBottom(), 2) + " above the name");
            }
            // the value arc on the same middle line
            if (arcs.size() == 1)
                expect(arcs[0].area.getCentre().getDistanceFrom(hub) < 0.01f && std::abs(arcs[0].area.getWidth() * 0.5f - geo.middle) < 0.01f,
                       "the value arc on the ring's middle line: " + arcs[0].area.toString());
        }
        (void) knob->setLive(std::nullopt);
        for (const auto& r : routings.rows())
            if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn && r.targetId == id)
                routings.remove(r);
        expectEquals(routings.rows().size(), before, "the rows as they were");
        panel.frameNow();
    }

    ALIGN_TEST_APART void openLid(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        auto& board = panel.board();
        auto& view = synth.getViewState();
        beginTest("The Editor shown: the bar's left plate, the rack's rows, the strip, the modulator row");
        // 0.25.0 (D604): "lid" is the view switch's Editor (view.editor)
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        expect(view.lidOpen, "the Editor view shown");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();
        {
            namespace top = coolsynth::panel::topLayout;
            const auto parts = partsOf(board);
            // 0.32.0 (D647): the navigation row under the top bar, its plates 58 to 96 from 20, 12 apart, its buttons 5 in,
            // 28 high at 63: Layer A and Layer B joined 1 apart; the Matrix on its own plate; Play and Editor joined; Controls
            // and Keys 8 apart on theirs. Copy to B went (its rows are in the layer button's menu); no other layer's box
            expect(board.map().find("tab.copy") == nullptr, "no Copy to B (0.32.0: in the layer menu)");
            const auto inRow = [](const Part& p)
            {
                return p.area.getY() > top::barTop && p.area.getBottom() < top::barTop + top::barPlateHeight && p.area.getRight() < top::middlePlate().getX();
            };
            const auto tabs = ofKind(parts, { "cap" }, inRow);
            expectEquals(static_cast<int>(tabs.size()), 7, "Layer A, Layer B, Matrix, Play, Editor, Controls and Keys");
            for (const auto& t : tabs)
            {
                same(t.area.getY(), top::buttonTop, "a button at 63");
                same(t.area.getHeight(), top::buttonHeight, "a button 28 high");
            }
            if (tabs.size() == 7)
            {
                const float plateToPlate = top::barPad + top::navGroupGap + top::barPad; // 5, 12 and 5
                same(tabs[0].area.getX(), top::navLeft + top::barPad, "Layer A 5 in from the first group (0.33.0: in the title bar)");
                same(tabs[1].area.getX() - tabs[0].area.getRight(), 1.0f, "Layer A and Layer B joined, 1 apart");
                same(tabs[2].area.getX() - tabs[1].area.getRight(), plateToPlate, "the Matrix on the next plate, 22 after Layer B");
                same(tabs[3].area.getX() - tabs[2].area.getRight(), plateToPlate, "Play on the next plate, 22 after the Matrix");
                same(tabs[4].area.getX() - tabs[3].area.getRight(), 1.0f, "Play and Editor joined, 1 apart");
                same(tabs[5].area.getX() - tabs[4].area.getRight(), plateToPlate, "Controls on the next plate, 22 after Editor");
                same(tabs[6].area.getX() - tabs[5].area.getRight(), 8.0f, "Keys 8 after Controls");
                same(board.editor().plateArea().getRight() + static_cast<float>(board.getLocalPoint(&board.editor(), juce::Point<int>()).x) - tabs[6].area.getRight(),
                     top::barPad, "Keys 5 in from the last plate's end");
            }
            for (const auto& t : ofKind(parts, { "text" }, [&tabs](const Part& p) { return ! tabs.empty() && p.area.getCentreY() > tabs.front().area.getY() && p.area.getCentreY() < tabs.front().area.getBottom()
                                                                                         && p.area.getRight() < top::middlePlate().getX(); }))
                same(t.area.getCentreY(), tabs.front().area.getCentreY(), "the tab row: \"" + t.text + "\" on its middle");
            const auto plate = ofKind(parts, { "plate" }, [](const Part& p) { return p.text == "recess" && std::abs(p.area.getX() - top::navLeft) < 0.5f; }); // 0.33.0: the title bar's recessed groups
            expectEquals(static_cast<int>(plate.size()), 1, "the bar's left plate");
            if (plate.size() == 1)
            {
                same(plate[0].area.getY(), top::barTop, "the first plate at 58");
                same(plate[0].area.getBottom(), top::barTop + top::barPlateHeight, "the first plate to 96");
            }
            expect(ofKind(parts, { "box" }, [](const Part& p) { return p.area.getY() > top::barTop && p.area.getBottom() < top::barTop + top::barPlateHeight; }).empty(),
                   "no other layer's box on the bar (D604)");
        }
        rack(board, "layer A");
        topStrip(board, "Editor shown");
        // "macros" is the view switch's Controls (D604): the pinned row hidden, then shown again
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        topStrip(board, "Editor shown, Controls hidden");
        rack(board, "layer A, Controls hidden");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        panel.frameNow();
        rack(board, "layer B");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));

        // 0.11.0 (WP34, q7 C): the opened card (was "unfolded"), opened by its bigger arrow (WP39: card.X.Y.grow; .arrow and
        // .more aliases):
        // every setting in balanced rows of at most 13 (0.25.0, D604: what the left lane's 840 holds; WP36's 14, 15 before),
        // as many columns as it has across
        beginTest("An unfolded card: its further knobs on the columns of its own; the knob's box");
        // 0.11.0 repair: Supersaw's VA alone shows all 14 (WP39: its bigger arrow dimmed, nothing hidden); a VA in G2
        // while G1 is opened (as PanelRackTests' "Unfold" does), G2 empty again after
        auto* g2Type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.g2.type"));
        if (g2Type != nullptr)
            synth.getInterfaceModel().setSlotType(0, 0, 1, juce::jmax(0, g2Type->choices.indexOf("VA")));
        panel.frameNow();
        // 0.32.0 (D647): the › widens a card by four knobs while the row has room; once it cannot, it opens the card's
        // full view (Rack::widen): clicked until the full view shows
        for (int i = 0; i < 6 && board.rack().unfolded().source() == nullptr; ++i)
        {
            expect(panel.clickForMcp("card.A.G1.grow").startsWith("Clicked"));
            panel.frameNow();
        }
        expect(board.rack().unfolded().source() != nullptr, "VA 1's full view open");
        {
            auto& unfolded = board.rack().unfolded();
            std::vector<float> columns;
            for (auto* c : unfolded.getChildren())
                if (auto* k = dynamic_cast<Knob*>(c); k != nullptr && k->isVisible())
                {
                    const float x = static_cast<float>(k->getBounds().getCentreX());
                    if (std::none_of(columns.begin(), columns.end(), [x](float at) { return std::abs(at - x) < 1.0f; }))
                        columns.push_back(x);
                }
            expectEquals(static_cast<int>(columns.size()), unfolded.knobsAcrossNow(), "as many columns as it has knobs across (WP34)");
            const auto parts = partsOf(board, &unfolded);
            wholePixels(parts, "the opened card");
        }
        // 0.32.0: the full view dims the rows under it; × closes it before a knob of the rows is clicked
        if (board.rack().unfolded().source() != nullptr)
            expect(panel.clickForMcp("card.A.G1.opened.close").startsWith("Clicked"), "the full view closed by its x");
        panel.frameNow();
        expect(panel.clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"));
        panel.frameNow();
        {
            auto& box = board.rack().box();
            const auto parts = partsOf(board, &box);
            const auto plate = ofKind(parts, { "plate" });
            const auto mark = ofKind(parts, { "mark" });
            const auto head = ofKind(parts, { "text" }, [&plate](const Part& p) { return ! plate.empty() && p.area.getY() < plate.front().area.getY() + 26.0f; });
            expect(! head.empty() && mark.size() == 1, "the box's head and its close mark");
            for (const auto& t : head)
                same(t.area.getCentreY(), head.front().area.getCentreY(), "the box's head: \"" + t.text + "\"");
            if (! head.empty() && ! mark.empty())
                same(mark.front().area.getCentreY(), head.front().area.getCentreY(), "the close mark on the head's middle");
        }
        expect(panel.clickForMcp("box.close").startsWith("Clicked"));
        // WP39: the card's bigger arrow is dimmed while its opened card shows; the opened card's smaller arrow closes it
        if (board.rack().unfolded().source() != nullptr)
            expect(panel.clickForMcp("card.A.G1.opened.shrink").startsWith("Clicked"), "the opened card closed by its smaller arrow");
        panel.frameNow();
        expect(board.rack().unfolded().source() == nullptr, "the opened card closed");
        if (g2Type != nullptr)
            synth.getInterfaceModel().setSlotType(0, 0, 1, 0);
        panel.frameNow();
        modulatedKnob(panel, synth);

        // WP39: compact went; the lane strips fold every card of their lane (58 wide, as tall as normal), the lanes keep
        // their height
        beginTest("Both lanes folded by their strips: one top and bottom, the lanes 8 apart");
        expect(panel.clickForMcp("rack.A.sources").startsWith("Clicked"));
        expect(panel.clickForMcp("rack.A.filters").startsWith("Clicked"));
        panel.frameNow();
        expect(board.rack().laneFolded(0, false) && board.rack().laneFolded(1, false), "the Sources and Filters lanes folded");
        rack(board, "folded");
        expect(panel.clickForMcp("rack.A.filters").startsWith("Clicked"));
        expect(panel.clickForMcp("rack.A.sources").startsWith("Clicked"));
        panel.frameNow();
        expect(! board.rack().laneFolded(0, false) && ! board.rack().laneFolded(1, false), "and unfolded again");

        // WP15 E15: a chip no longer puts the modulator row in the effects' place (D397); it unfolds the row
        beginTest("The modulator row folded, a chip clicked: the row unfolds in its own place, the effects stay");
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
        panel.frameNow();
        {
            // 0.29.0 (item 11): the card hidden by the Mods eye stays hidden when a tile is chosen
            expect(view.modulatorRowFolded && board.rack().row(2).isVisible(), "still hidden, the effects in their place");
            rack(board, "the modulator card hidden, a tile chosen");
        }
        view.modulatorRowFolded = false;
        board.viewChanged();
        panel.frameNow();
    }

    ALIGN_TEST_APART void matrix(PanelEditor& panel)
    {
        auto& board = panel.board();
        beginTest("The Matrix: its tools, its group heads on the rows' lines, the grid on whole pixels");
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"));
        panel.frameNow();
        if (board.matrix().showsGrid())
            expect(panel.clickForMcp("matrix.list").startsWith("Clicked"));
        panel.frameNow();
        {
            const auto parts = partsOf(board);
            wholePixels(parts, "the Matrix as a list");
            // 0.10.0: under the tab row at 198, where it was 360. 0.14.0 (WP40): the Matrix's own layout from its top, under
            // the tab row and the Pinned bar
            // 0.18.0 (WP42): Grid and List at the box's foot, 28 high, 6 over its foot (the lane's foot 13 and the box 6 in),
            // ending on the content's right line 1244; a group's number on the rows' 6 (52 + 6), its name on their 26;
            // 0.25.0 (D604): the face 10 in, as his page: the content from 62 to 1240, so 1240, 62 + 0 and 82
            const auto matrixArea = board.getLocalArea(&board.matrix(), board.matrix().getLocalBounds()).toFloat();
            const float footTop = matrixArea.getBottom() - 19.0f - 6.0f - 28.0f;
            const auto tools = ofKind(parts, { "cap" }, [footTop](const Part& p) { return std::abs(p.area.getY() - footTop) < 1.0f && p.area.getX() > 1000.0f; });
            expectEquals(static_cast<int>(tools.size()), 2, "List and Grid");
            gaps(tools, 8.0f, "List and Grid");
            for (const auto& t : tools)
                same(t.area.getHeight(), 28.0f, "Grid and List 28 high");
            if (! tools.empty())
                same(tools.back().area.getRight(), 1240.0f, "List on the content's right line");
            // 0.32.0 (D647): a busy sound's list in two columns (Matrix::inTwoColumns), a half row each, 16 apart: the rows
            // 56 to 1246 (1190) less the 16, halved, 587; the second column's rows from 56 + 587 + 16 = 659
            const bool two = board.matrix().inTwoColumns();
            logMessage(juce::String("the Matrix's list in ") + (two ? "two columns" : "one column"));
            const float rowsLeft = 56.0f, rowsWidth = 1240.0f - 62.0f + 12.0f, secondLeft = rowsLeft + std::floor((rowsWidth - 16.0f) / 2.0f) + 16.0f;
            const auto onAColumn = [&](float x, float in) { return std::abs(x - (rowsLeft + in)) < 1.0f || (two && std::abs(x - (secondLeft + in)) < 1.0f); };
            for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.text.length() == 2 && p.text[0] == '0' && juce::CharacterFunctions::isDigit(p.text[1]); }))
                expect(onAColumn(t.area.getX(), 6.0f), "a group's number " + t.text + " on a column's rows' 6: " + juce::String(t.area.getX(), 2));
            for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.text == "Layer A" || p.text == "Layer B"; }))
                if (t.area.getY() > coolsynth::panel::topLayout::barTop + coolsynth::panel::topLayout::barPlateHeight) // 0.25.0 (D604): under the bar's tabs
                    expect(onAColumn(t.area.getX(), 26.0f), "a group's name on a column's rows' 26: " + juce::String(t.area.getX(), 2));
        }
        expect(panel.clickForMcp("matrix.grid").startsWith("Clicked"));
        panel.frameNow();
        wholePixels(partsOf(board), "the Matrix as a grid");
        expect(panel.clickForMcp("matrix.list").startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        panel.frameNow();
    }

    ALIGN_TEST_APART void prefs(PanelEditor& panel)
    {
        auto& board = panel.board();
        beginTest("Preferences: every cap on whole pixels, caps in a row 6 apart");
        panel.showPreferences();
        panel.frameNow();
        const auto parts = partsOf(board, &board.prefs());
        wholePixels(parts, "Preferences");
        std::map<int, std::vector<Part>> lines;
        for (const auto& c : ofKind(parts, { "cap" }))
            lines[juce::roundToInt(c.area.getY())].push_back(c);
        int rows = 0;
        for (auto& [y, caps] : lines)
        {
            std::vector<Part> left, right;
            for (const auto& c : caps)
                (c.area.getX() < board.prefs().plateArea().getCentreX() ? left : right).push_back(c);
            for (auto* side : { &left, &right })
                if (side->size() > 1)
                {
                    gaps(*side, 6.0f, "Preferences, the caps at " + juce::String(y));
                    ++rows;
                }
        }
        expect(rows >= 5, "rows of several caps: " + juce::String(rows));
        board.prefs().hide();
        beginTest("The controller setup card: every edge on a whole pixel");
        panel.showControllerSetup();
        panel.frameNow();
        wholePixels(partsOf(board, &board.controllerCard()), "the controller setup");
        panel.showControllerSetup(true);
        panel.frameNow();
        wholePixels(partsOf(board, &board.controllerCard()), "a step of the guided setup");
        board.controllerCard().hide();
        coolsynth::midi::ControllerSetup::instance().stopAllLearning();
    }
};

static PanelAlignmentTests panelAlignmentTests;
