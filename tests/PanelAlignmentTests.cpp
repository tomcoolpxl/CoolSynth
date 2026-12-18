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
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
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
        view.effectsFolded = view.modulatorRowFolded = false;
        view.cardSizes.clear(); // WP39: no card folded by hand (compactCards went)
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
        beginTest("The lid closed: the top bar, the top strip, the Sounds lane's head and display");
        auto& board = panel.board();
        synth.getInterfaceModel().openHomeFor(0);
        panel.frameNow();
        const auto parts = partsOf(board);
        wholePixels(parts, "lid closed");

        // the top bar: one top and bottom for its caps and wells, one middle for every text, gaps of 8
        const auto inBar = [](const Part& p) { return p.area.getBottom() < 47.0f; };
        const auto bar = ofKind(parts, { "cap", "well" }, inBar);
        expect(bar.size() >= 6, "the bar's caps and wells");
        for (const auto& p : bar)
        {
            same(p.area.getY(), bar.front().area.getY(), "the top bar: a " + p.kind + "'s top");
            same(p.area.getBottom(), bar.front().area.getBottom(), "the top bar: a " + p.kind + "'s bottom");
        }
        const float middle = bar.front().area.getCentreY();
        // (a unit stands on its number's baseline: "BPM")
        for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.area.getCentreY() < 47.0f && p.area.getCentreY() > 1.0f && p.text != "BPM"; }))
            same(t.area.getCentreY(), middle, "the top bar: \"" + t.text + "\" on the bar's middle");
        // previous, the name, next: 10 apart (0.15.0, the designer's gaps); the room line 10 after next; the CPU reading 10 before Undo; Undo, Redo, Panic and
        // Prefs 10 apart
        gaps({ bar[0], bar[1], bar[2] }, 10.0f, "the top bar's left");
        const auto texts = ofKind(parts, { "text" }, inBar);
        for (const auto& t : texts)
        {
            if (t.area.getX() > bar[2].area.getRight() && t.area.getX() < bar[2].area.getRight() + 15.0f) // 0.13.0: Save's centred words start 18.5 after
                same(t.area.getX() - bar[2].area.getRight(), 10.0f, "the room line 10 after next");
            if (t.text.startsWith("CPU"))
            {
                same(bar[bar.size() - 4].area.getX() - t.area.getRight(), 10.0f, "the CPU reading 10 before Undo (WP15, TODO 53; 0.15.0)");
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
        gaps({ bar[bar.size() - 4], bar[bar.size() - 3], bar[bar.size() - 2], bar.back() }, 10.0f, "Undo, Redo, Panic and Prefs");

        // the right line: Prefs, to the designer's 1264 (0.15.0)
        same(bar.back().area.getRight(), 1264.0f, "Prefs on the right line");

        topStrip(board, "lid closed");

        // the Sounds lane's head (0.10.1, WP30): the search and its caps on one top and bottom at the lane's y 4, 8 apart,
        // By kind ending with the display. 0.12.0 (WP38): the Sounds lane's width follows the Arp (to 414 with the arp on,
        // to 694 off): the parts within it (was: x under 420)
        // 0.18.0 (WP42): the lanes 10 under the Pinned bar (292), the head 6 down (298), the list's well 4 under it (330)
        const float soundsRight = coolsynth::panel::closedLid::soundsLane(board.arpBox().arpOnShown(), true).getRight();
        const auto head = ofKind(parts, { "cap", "well" }, [soundsRight](const Part& p) { return p.area.getY() > 293.0f && p.area.getY() < 303.0f && p.area.getX() < soundsRight; });
        expect(head.size() >= 3, "the search and its caps");
        for (const auto& p : head)
        {
            same(p.area.getY(), 298.0f, "the list's head: top at the lane's y 6");
            same(p.area.getBottom(), head.front().area.getBottom(), "the list's head: bottom");
        }
        expectEquals(static_cast<int>(head.size()), 3, "the search, By room, By kind (no Into since WP14)");
        if (head.size() == 3) // 0.18.1: with the Arp on (the lane 244 wide) the two buttons 4 apart and from the search
            gaps({ head[0], head[1], head[2] }, board.arpBox().arpOnShown() ? 4.0f : 8.0f, "the list's head");
        expect(ofKind(parts, { "text" }, [](const Part& p) { return p.text == "Into"; }).empty(), "no Into over the list");
        const auto display = ofKind(parts, { "screen" }, [soundsRight](const Part& p) { return p.area.getY() > 320.0f && p.area.getX() < soundsRight; });
        expectEquals(static_cast<int>(display.size()), 1, "the display");
        if (! display.empty() && ! head.empty())
        {
            same(head.back().area.getRight(), display.front().area.getRight(), "By kind ends with the display");
            same(head.front().area.getX(), display.front().area.getX(), "the search starts with the display");
            same(display.front().area.getY(), 330.0f, "the display at the lane's y 38");
        }
        for (const auto& t : ofKind(parts, { "text" }, [&head, soundsRight](const Part& p) { return ! head.empty() && p.area.getX() < soundsRight
                                                                                     && p.area.getCentreY() > head.front().area.getY() && p.area.getCentreY() < head.front().area.getBottom(); }))
            same(t.area.getCentreY(), head.front().area.getCentreY(), "the list's head: \"" + t.text + "\" on its middle");
    }

    /** The lid closed's lanes (0.10.1, WP30, D406): Sounds, Arp and Chord at 172 to 364 (0.15.0: 192 to 384), 8 apart, the Chord lane under the
        Macros button and the lid's from 206 to the right line; the Sounds head, the Arp card and the display share their
        tops and bottoms with the cards; the Arp head's switches on one middle, 20 high, 6 apart; the Arp's second knob row
        and the Chord's knobs on one name line and one value line; the top bar's Arp cap 8 from the room line's place and
        from the tempo. 0.12.0 (WP38): the Voices lane between the Arp's and the Chord's; the Arp's head and knob rows read
        with the arp on, its six and then the whole Arp opened by its bigger arrow (WP39). */
    ALIGN_TEST_APART void arpBoxLines(PanelEditor& panel)
    {
        beginTest("The lanes: one top and foot, 8 apart, the cards' bottoms, the heads, the knob lines, the right line; the Arp cap");
        auto& board = panel.board();
        auto& box = board.arpBox();
        // 0.12.0 (WP38): the Arp's head and knobs are in view only with the arp on (Supersaw's is off): switched on here,
        // off again at the end
        const bool arpWasOn = box.arpOnShown();
        if (! arpWasOn)
            expect(panel.clickForMcp("arp.on").startsWith("Clicked"), "the arp on");
        panel.frameNow();
        expect(box.isVisible(), "the lanes shown");
        expect(box.arpOnShown(), "the Arp lane with the arp on");
        const auto parts = partsOf(board);
        wholePixels(parts, "the lanes");
        // 0.12.0 (WP38): the Voices lane between the Arp's and the Chord's (was: Sounds, Arp and Chord)
        // 0.18.0 (WP42): his order and his lanes, 10 apart from 292 (under the Pinned bar), 192 high to 484: Sounds, the
        // Arp, the Chord, the Voices; the buttons' column 10 after the Voices, to the right line
        const auto lanes = ofKind(parts, { "lane" }, [](const Part& p) { return p.area.getY() >= 290.0f && p.area.getBottom() <= 485.0f; });
        expectEquals(static_cast<int>(lanes.size()), 4, "Sounds, Arp, Chord and Voices");
        if (lanes.size() == 4)
        {
            for (const auto& l : lanes)
            {
                same(l.area.getY(), 292.0f, "a lane at 292, 10 under the Pinned bar");
                same(l.area.getBottom(), 484.0f, "a lane's foot at 484");
            }
            same(lanes[0].area.getX(), 16.0f, "the Sounds lane on the left line");
            same(lanes[1].area.getX(), 270.0f, "the Arp lane from 270 (on, 400 wide)");
            same(lanes[2].area.getX(), 680.0f, "the Chord lane from 680, 190 wide");
            same(lanes[3].area.getRight(), 1124.0f, "the Voices lane to 1124");
            gaps(lanes, 10.0f, "the lanes");
            if (auto* lid = board.map().find("lid"))
            {
                const auto at = board.getLocalArea(lid, lid->getLocalBounds()).toFloat();
                same(at.getRight(), 1264.0f, "the lid's button on the right line");
                same(at.getX(), lanes[3].area.getRight() + 10.0f, "the buttons' column 10 after the Voices lane");
                same(at.getY(), 292.0f, "the lid's button on the lanes' top");
            }
        }
        // the Arp, Chord and Voices cards (left to right): 24 in, 6 down, 180 high
        const auto inBox = [&box](const Part& p) { return box.getBounds().toFloat().contains(p.area.getCentre()); };
        const auto cards = ofKind(parts, { "plate" }, inBox);
        expectEquals(static_cast<int>(cards.size()), 3, "the Arp, Chord and Voices cards");
        const auto display = ofKind(parts, { "screen" }, [](const Part& p) { return p.area.getY() > 320.0f && p.area.getX() < 260.0f; });
        if (cards.size() == 3)
        {
            for (const auto& c : cards)
            {
                same(c.area.getY(), 298.0f, "a card's top with the Sounds head's, 6 down its lane");
                same(c.area.getHeight(), 180.0f, "a card 180 high");
            }
            if (! display.empty())
                same(display.front().area.getBottom(), cards[0].area.getBottom(), "the Sounds display's bottom with the cards' (330 + 148)");
            logMessage("the cards " + cards[0].area.toString() + ", " + cards[1].area.toString() + " and " + cards[2].area.toString());
        }
        // the Arp head: its switches on one middle, 20 high, 6 apart, 4 down the card (WP42); whose arp it is on that middle
        const auto arpCardOnBoard = box.arpCard() + box.getPosition().toFloat();
        const auto arpHead = [arpCardOnBoard](const Part& p)
        {
            return p.area.getX() > arpCardOnBoard.getX() && p.area.getRight() < arpCardOnBoard.getRight() && p.area.getY() > 298.0f && p.area.getBottom() < 326.0f;
        };
        const auto caps = ofKind(parts, { "cap" }, arpHead);
        expectEquals(static_cast<int>(caps.size()), 3, "On or Off, Latch, New patterns");
        for (const auto& c : caps)
        {
            same(c.area.getY(), 302.0f, "a switch at the card's y 4");
            same(c.area.getHeight(), 20.0f, "a switch 20 high");
        }
        if (! caps.empty())
            same(caps.front().area.getX(), arpCardOnBoard.getX() + 8.0f, "On 8 in from the Arp card's left");
        gaps(caps, 6.0f, "the Arp head's switches");
        if (! caps.empty())
            for (const auto& t : ofKind(parts, { "text" }, arpHead))
                same(t.area.getCentreY(), caps.front().area.getCentreY(), "\"" + t.text + "\" on the Arp head's middle");
        // the Chord card's head: On at its left and Learn at its right, 8 in, 4 down (WP42)
        const auto chordCaps = ofKind(parts, { "cap" }, [](const Part& p) { return p.area.getX() > 700.0f && p.area.getRight() < 870.0f && p.area.getY() > 298.0f && p.area.getY() < 312.0f; });
        expectEquals(static_cast<int>(chordCaps.size()), 2, "On and Learn");
        if (chordCaps.size() == 2 && cards.size() == 3)
        {
            const auto& on = chordCaps.front();
            const auto& learn = chordCaps.back();
            same(learn.area.getY(), cards[1].area.getY() + 4.0f, "Learn at the Chord card's y 4");
            same(learn.area.getRight(), cards[1].area.getRight() - 8.0f, "Learn 8 in from the card's right");
            same(on.area.getY(), cards[1].area.getY() + 4.0f, "On at the Chord card's y 4");
            same(on.area.getX(), cards[1].area.getX() + 8.0f, "On 8 in from the card's left");
            same(on.area.getHeight(), 20.0f, "On 20 high");
        }
        // the knobs' lines: the Arp's first row; its second with the Chord's two
        const auto lines = [&](const std::vector<Knob*>& row, const juce::String& what)
        {
            if (row.size() < 2)
                return;
            const auto at = [&board](Knob& k, juce::Rectangle<float> r) { return r + board.getLocalPoint(&k, juce::Point<int>()).toFloat(); };
            for (auto* k : row)
            {
                same(at(*k, k->nameArea()).getCentreY(), at(*row.front(), row.front()->nameArea()).getCentreY(), what + ": " + k->name + "'s name line");
                same(at(*k, k->numberArea()).getCentreY(), at(*row.front(), row.front()->numberArea()).getCentreY(), what + ": " + k->name + "'s value line");
            }
        };
        const auto rows = [&](int perRow, const juce::String& state)
        {
            std::vector<Knob*> first, second;
            for (auto* k : box.knobs())
                if (k->isVisible())
                    (k->getY() + box.getY() > 360 ? second : first).push_back(k); // WP42: the lanes from 292 (was 192)
            lines(first, state + ": the Arp's first row");
            expectEquals(static_cast<int>(first.size()), perRow, state + ": " + juce::String(perRow) + " in the first row");
            lines(second, state + ": the Arp's second row and the Chord's");
            expectEquals(static_cast<int>(second.size()), perRow + 2, state + ": " + juce::String(perRow) + " in the second row and Chord, Strum");
        };
        // 0.12.0 (WP38): the arp on shows six, three a row; its bigger arrow (WP39) opens all fourteen, seven a row (was:
        // seven a row always); its smaller arrow closes it (WP39: a second click on the bigger no longer does)
        rows(3, "the six in view");
        expect(panel.clickForMcp("closed.arp.grow").startsWith("Clicked"), "the whole Arp opened");
        panel.frameNow();
        expect(box.isOpened(), "the whole Arp open");
        rows(7, "the whole Arp open");
        expect(panel.clickForMcp("closed.arp.shrink").startsWith("Clicked"), "and closed");
        if (! arpWasOn)
            expect(panel.clickForMcp("arp.on").startsWith("Clicked"), "the arp off again");
        panel.frameNow();
        expect(! box.isOpened() && box.arpOnShown() == arpWasOn, "as it was");

        // the top bar's Arp cap: 10 after the room line's place, 10 before the tempo (0.15.0: the designer's gaps); its width from Inter's "Arp", 12 each side and the lens's 14
        auto* cap = board.map().find("play.arp");
        auto* room = board.map().find("sound.room");
        auto* tempo = board.map().find("tempo");
        expect(cap != nullptr && room != nullptr && tempo != nullptr);
        if (cap != nullptr && room != nullptr && tempo != nullptr)
        {
            same(static_cast<float>(cap->getX() - room->getRight()), 10.0f, "the Arp cap 10 after the room line's place");
            same(static_cast<float>(tempo->getX() - cap->getRight()), 10.0f, "the Arp cap 10 before the tempo");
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

    /** The chain's lines (0.10.0, WP29's topStrip, in place of the glass's), from its layout and its printed parts, each
        offset in the log: every chip of a row on one top and one height, its name on the row's baseline and its second
        line on another; the + and the arrows on the chips' middle; the letters on their row's middle; the chain's end
        before the scope, the scope 12 inside its plate; an empty layer B's dashed box on B's row. */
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
        expect(! laid.crowded, "the typical sound on two rows");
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

        // the rows (0.15.0, the designer's): A at 75, B at 127, the master's at 101, each 42 high; names on one baseline a row, lines on another
        const std::array<float, 3> rowTops { 75.0f, 127.0f, 101.0f };
        for (int row = 0; row < 3; ++row)
        {
            std::optional<float> names, lines;
            for (const auto& c : laid.chips)
            {
                if (c.row != row)
                    continue;
                same(c.area.getY(), rowTops[static_cast<std::size_t>(row)], "row " + juce::String(row) + ": " + c.card + "'s top");
                same(c.area.getHeight(), 42.0f, "row " + juce::String(row) + ": " + c.card + "'s height");
                const auto chipArea = c.area + at;
                if (const auto n = printed(c.shown, chipArea))
                {
                    if (! names.has_value())
                        names = n->area.getBottom() - chipArea.getY();
                    same(n->area.getBottom() - chipArea.getY(), *names, "row " + juce::String(row) + ": " + c.shown + " on the row's baseline");
                    same(n->area.getX() - chipArea.getX(), 8.0f, c.card + "'s name 8 in");
                }
                else
                    expect(false, c.card + "'s name printed: " + c.shown);
                if (c.detail.isNotEmpty())
                    if (const auto l = printed(c.detail, chipArea))
                    {
                        if (! lines.has_value())
                            lines = l->area.getBottom() - chipArea.getY();
                        same(l->area.getBottom() - chipArea.getY(), *lines, "row " + juce::String(row) + ": " + c.detail + " on the second line");
                    }
            }
            if (names.has_value() && lines.has_value())
                note("row " + juce::String(row) + ": the second line's baseline less the name's", *lines - *names);
        }
        // the joins on the chips' middle
        for (const auto& j : laid.joins)
        {
            const float middle = j.area.getCentreY();
            bool onRow = false;
            for (const auto top : rowTops)
                onRow = onRow || std::abs(middle - (top + 21.0f)) < 0.01f;
            expect(onRow, "the join " + j.text + " at " + j.area.toString() + " on a row's middle");
        }
        // the letters on their row's middle
        for (int r = 0; r < 2; ++r)
        {
            const auto letter = printed(r == 0 ? "A" : "B", juce::Rectangle<float>(16.0f, rowTops[static_cast<std::size_t>(r)], 28.0f, 42.0f) + at);
            expect(letter.has_value(), juce::String(r == 0 ? "A" : "B") + " printed");
            if (letter.has_value())
            {
                same(letter->area.getCentreY() - at.y, rowTops[static_cast<std::size_t>(r)] + 21.0f, juce::String(r == 0 ? "A" : "B") + " on its row's middle");
                note(juce::String(r == 0 ? "A" : "B") + "'s middle less its row's", letter->area.getCentreY() - at.y - rowTops[static_cast<std::size_t>(r)] - 21.0f);
            }
        }
        // the chain's end before the scope; the scope 12 inside plate 1's right end
        expect(laid.right <= 590.0f, "the chain ends at " + juce::String(laid.right, 1) + ", within its 546 from 44");
        const auto scope = ofKind(parts, { "screen" }, [](const Part& p) { return p.text == "scope"; });
        const auto plates = ofKind(parts, { "strip" }, [](const Part& p) { return std::abs(p.area.getY() - 58.0f) < 0.5f; });
        expect(scope.size() == 1 && plates.size() == 2, "the scope and the two plates");
        if (scope.size() == 1 && plates.size() == 2)
        {
            same(plates[0].area.getRight() - scope[0].area.getRight(), 12.0f, "the scope 12 inside plate 1");
            same(scope[0].area.getX() - at.x, 602.0f, "the scope 12 after the chain's room, at 602");
            note("the scope's room after the chain's end", scope[0].area.getX() - laid.right - at.x);
        }

        // an empty layer B: its dashed box on B's row from 44, its letter on the row's middle
        synth.getInterfaceModel().clearLayer(1);
        panel.frameNow();
        parts = partsOf(board, &strip);
        const auto box = ofKind(parts, { "box" }, [](const Part& p) { return p.text == "empty"; });
        expectEquals(static_cast<int>(box.size()), 1, "an empty layer B: its dashed box");
        if (box.size() == 1)
        {
            same(box[0].area.getY() - at.y, 127.0f, "the box on B's row");
            same(box[0].area.getX() - at.x, 44.0f, "the box from the chain's start");
            if (const auto letterB = printed("B", juce::Rectangle<float>(16.0f, 127.0f, 28.0f, 42.0f) + at))
                same(letterB->area.getCentreY(), box[0].area.getCentreY(), "B on its box's middle");
        }
        logMessage("the chain's offsets: " + offsets.joinIntoString("; "));
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    /** The top strip, the lid's row and the Macros strip (0.10.0, WP29): the two plates on one top and bottom from 16 to
        1264, 8 apart; Always' knobs on one name line and one value line, the faders on theirs; the lid's button on the right
        line; in the Macros strip each grip 3 before its name, on its middle (the drawing's wx and wx + 8). */
    void topStrip(coolsynth::panel::Board& board, const juce::String& what)
    {
        auto& strip = board.playStrip();
        const auto parts = partsOf(board, &strip);
        const auto plates = ofKind(parts, { "strip" }, [](const Part& p) { return p.area.getBottom() <= 185.0f; });
        expectEquals(static_cast<int>(plates.size()), 2, what + ": the strip's two plates");
        if (plates.size() == 2)
        {
            same(plates[0].area.getY(), 58.0f, what + ": the plates at 58 (0.15.0)");
            same(plates[0].area.getY(), plates[1].area.getY(), what + ": the plates' tops");
            same(plates[0].area.getBottom(), plates[1].area.getBottom(), what + ": the plates' bottoms");
            same(plates[0].area.getBottom(), 184.0f, what + ": to 184");
            same(plates[0].area.getX(), 16.0f, what + ": from 16");
            same(plates[1].area.getRight(), 1264.0f, what + ": to 1264");
            gaps(plates, 10.0f, what + ": the plates, the designer's 10 apart");
        }
        expectEquals(static_cast<int>(ofKind(parts, { "text" }, [](const Part& p) { return p.text == "Always"; }).size()), 1, what + ": the Always label");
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
        lines({ "glide", "brightness", "space" }, "Always");
        lines({ "fader.layerA", "fader.layerB", "fader.effects", "fader.volume" }, "the faders");

        // the lid's button on the right line, at 192 (0.15.0), 26 high; WP40 (D566), the lid open: the designer's tab row, at 194,
        // 28 high
        const bool open = what.startsWith("lid open");
        {
            // 0.18.0 (WP42), the lid closed: Open the lid and the Pinned button in the right column, 130 wide, 40 high, 10
            // apart, from the lanes' top (10 under the Pinned bar, 292; 194 with the bar hidden)
            const auto lidParts = partsOf(board, &strip.lidRow());
            const auto caps = ofKind(lidParts, { "cap" }, [](const Part& p) { return std::abs(p.area.getRight() - 1264.0f) < 0.5f; });
            expectEquals(static_cast<int>(caps.size()), open ? 1 : 2, what + ": the lid's button on the right line (closed: and the Pinned button)");
            if (open && caps.size() == 1)
            {
                same(caps[0].area.getY(), 194.0f, what + ": the lid's button at 194");
                same(caps[0].area.getHeight(), 28.0f, what + ": 28 high");
            }
            if (! open && caps.size() == 2)
            {
                const float top = strip.macroStrip().isVisible() ? 292.0f : 194.0f;
                for (int i = 0; i < 2; ++i)
                {
                    same(caps[static_cast<std::size_t>(i)].area.getY(), top + 50.0f * static_cast<float>(i), what + ": the column's buttons from the lanes' top, 10 apart");
                    same(caps[static_cast<std::size_t>(i)].area.getHeight(), 40.0f, what + ": 40 high");
                    same(caps[static_cast<std::size_t>(i)].area.getWidth(), 130.0f, what + ": 130 wide");
                }
            }
        }
        // the Macros strip, when shown: its plate, eight grips each 3 before its name and on its middle
        auto& macros = strip.macroStrip();
        if (! macros.isVisible())
            return;
        const auto macroParts = partsOf(board, &macros);
        const auto plate = ofKind(macroParts, { "strip" });
        expectEquals(static_cast<int>(plate.size()), 1, what + ": the Macros strip's plate");
        if (plate.size() != 1)
            return;
        same(plate[0].area.getX(), 16.0f, what + ": the Macros plate from 16");
        same(plate[0].area.getRight(), 1264.0f, what + ": to 1264");
        // 0.18.0 (WP42): the lid closed shows the open lid's bar, at 184 instead of under the tab row
        const bool bar = true;
        same(plate[0].area.getHeight(), bar ? 88.0f : 64.0f, what + ": 88 high (WP40, the open lid's bar; closed too since 0.18.0)");
        // WP40: the open bar's places 145 wide, 151 apart from 50, 12 under the bar's top; the words 69 in
        const float placeX0 = bar ? 50.0f : 44.0f, placePitch = bar ? 151.0f : 152.0f, placeTop = bar ? 12.0f : 0.0f,
                    wordsX = bar ? 69.0f : 52.0f, knobMiddle = bar ? 36.0f : 24.0f;
        // only a macro has a handle (WP31: a pin, a default and a free knob have nothing to drag; q14 A: the handle in the
        // grip's place, 15 square, 9 down the plate, the name 5 after it)
        const auto grips = ofKind(macroParts, { "handle" });
        int macroKnobs = 0;
        for (int i = 0; i < 8; ++i)
            if (strip.hasGrip(i))
                ++macroKnobs;
        expectEquals(static_cast<int>(grips.size()), macroKnobs, what + ": a handle for every macro (" + juce::String(macroKnobs) + " macros)");
        for (const auto& h : grips)
        {
            same(h.area.getWidth(), 15.0f, what + ": a handle 15 wide");
            same(h.area.getHeight(), 15.0f, what + ": a handle 15 high");
            same(h.area.getY() - plate[0].area.getY(), bar ? placeTop + 41.0f : 9.0f, what + ": a handle 41 into its place (WP40, under a long name)");
            if (bar) // WP40: at its place's right end, 4 in
            {
                const int place = static_cast<int>(std::floor((h.area.getX() - placeX0) / placePitch));
                same(h.area.getRight(), placeX0 + placePitch * static_cast<float>(place) + 145.0f - 4.0f, what + ": a handle 4 in from its place's right end");
            }
        }
        // the Pinned strip's places (WP31): place N's number at 44 + 152 (N - 1) + 2, its tag at the words' x 52 in, y 40,
        // 15 high, at most 94 wide; WP40, the open bar: the tag over the name, 10 into the place, 14 high, at most 72 wide
        for (const auto& tag : ofKind(macroParts, { "tag" }))
        {
            const float rel = tag.area.getX() - placeX0 - wordsX;
            const int place = juce::roundToInt(rel / placePitch);
            same(rel - placePitch * static_cast<float>(place), 0.0f, what + ": tag " + tag.text + " at its place's words");
            same(tag.area.getY() - plate[0].area.getY(), bar ? placeTop + 10.0f : 40.0f, what + ": tag " + tag.text + " 10 into its place");
            same(tag.area.getHeight(), bar ? 14.0f : 15.0f, what + ": tag " + tag.text + " 14 high");
            expect(tag.area.getWidth() <= (bar ? 72.0f : 94.0f), what + ": tag " + tag.text + " at most 72 wide");
        }
        for (const auto& ring : ofKind(macroParts, { "free ring" }))
        {
            const int place = juce::roundToInt((ring.area.getCentreX() - placeX0 - knobMiddle) / placePitch);
            same(ring.area.getCentreX(), placeX0 + placePitch * static_cast<float>(place) + knobMiddle, what + ": a free ring on its knob's middle");
            same(ring.area.getCentreY() - plate[0].area.getY(), placeTop + 32.0f, what + ": a free ring on the strip's middle");
            if (bar)
                same(ring.area.getWidth(), 46.0f, what + ": the designer's dotted ring, 48 less its 2 wide line");
        }
        juce::StringArray offsets;
        for (const auto& grip : grips)
        {
            if (bar) // WP40: the open bar's handle is on the value's line; the name at the place's words, checked by its tag
                break;
            std::optional<Part> nameText;
            for (const auto& t : ofKind(macroParts, { "text" }, [&](const Part& q) { return std::abs(q.area.getCentreY() - grip.area.getCentreY()) < 4.0f && q.area.getX() > grip.area.getRight() - 1.0f; }))
                if (! nameText.has_value() || t.area.getX() < nameText->area.getX())
                    nameText = t;
            expect(nameText.has_value(), what + ": a name after the handle at " + grip.area.toString());
            if (! nameText.has_value())
                continue;
            same(nameText->area.getX() - grip.area.getRight(), 5.0f, what + ": " + nameText->text + "'s handle 5 before it");
            expect(std::abs(nameText->area.getCentreY() - grip.area.getCentreY()) <= 1.0f, what + ": " + nameText->text + "'s handle on its middle within 1");
            offsets.add(nameText->text + " " + juce::String(nameText->area.getX() - grip.area.getRight() - 5.0f, 2) + " / "
                        + juce::String(nameText->area.getCentreY() - grip.area.getCentreY(), 2));
        }
        logMessage(what + ": handle to name less 5 / middle offset: " + offsets.joinIntoString(", "));
        knobLines(board, macros, what + ", the Macros strip");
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
                (r < 2 && c.area.getX() >= 906.0f ? right : cards).push_back(c); // WP40: the right lane from 906
            rows.push_back(all);
            const auto nameText = what + ", row " + juce::String(r + 1);
            expect(! all.empty(), nameText + ": cards");
            if (all.empty())
                continue;
            if (! cards.empty())
                // on 40; in the effects row of a layer with none of its own, the master effects' first card. 0.12.0 (WP38):
                // the master effects in their own lane from 922, its cards from 946 (was: after the layer's wide "+", 8
                // and the upright Master effects label, on 218)
                same(cards.front().area.getX(), r == 2 && cards.front().area.getX() > 100.0f ? 934.0f : 44.0f, nameText + " starts on 44 (934 in the master effects' lane; WP40)");
            if (r < 2)
            {
                expectEquals(static_cast<int>(right.size()), 1, nameText + ": the Amp EG or EG card in the right-hand column");
                if (! right.empty())
                {
                    same(right.front().area.getX(), 934.0f, nameText + ": the right-hand card on 934 (WP40)");
                    // WP34 q4 C: "cards to 1246, tab to 1260". WP36: 946 + 84 + 54 x 4 = 1246; WP39: its side column
                    // always, Amp EG and EG never fold: to 1260
                    same(right.front().area.getRight(), 1250.0f, nameText + ": 316 wide, to 1250 (WP40)");
                }
                if (! cards.empty())
                    expect(cards.back().area.getRight() <= 892.0f, nameText + ": the left lane's cards end by 892 (WP40): " + juce::String(cards.back().area.getRight()));
            }
            else if (! cards.empty())
                expect(cards.back().area.getRight() <= 1258.0f, nameText + ": the effects end by 1258 (WP40): " + juce::String(cards.back().area.getRight()));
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
            same(rows[1].front().area.getY() - bottomOf(rows[0]), 20.0f, what + ": lanes 1 and 2 apart (WP40: 8 between, 6 of padding in each)");
        // the modulation lane (0.15.0, the designer's): the tiles in use on one line from 44, 6 apart; the settings card 6 under them from
        // 44, as wide as its parts (0.11.0, WP34: no Env 1 chip)
        // (the chain's chips in the top strip are chips too: only those under the tab row, 0.10.0)
        const auto chips = ofKind(parts, { "chip" }, [](const Part& p) { return p.area.getY() > 200.0f; });
        expectEquals(static_cast<int>(chips.size()), rack.strip().shownKeys().size(), what + ": the modulation lane's chips");
        expect(rack.strip().shownKeys().size() <= 11, what + ": one line of chips");
        if (! chips.empty())
        {
            gaps(chips, 6.0f, what + ": the chips' line");
            same(chips.front().area.getX(), 44.0f, what + ": the tiles start on 44, the cards' line");
            for (const auto& c : chips)
                same(c.area.getY(), chips.front().area.getY(), what + ": a chip's top");
            // 0.11.0 (WP34, q4 C): the Modulation lane 8 under the Filters lane, the effects lane 8 under the Modulation
            // lane's foot (its cards 4 in)
            if (! rows[1].empty())
                same(chips.front().area.getY() - bottomOf(rows[1]), 21.0f, // 0.15.0: 6, 9 and the tiles' 6
                      what + ": the modulation lane 8 under the Filters lane (the cards and tiles 6 in)");
            const auto& effects = rack.row(2).isVisible() ? rows[2] : std::vector<Part> {};
            const auto modLane = ofKind(parts, { "lane" }, [&chips](const Part& p) { return p.area.contains(chips.front().area.getTopLeft()); });
            expectEquals(static_cast<int>(modLane.size()), 1, what + ": the modulation lane drawn round its chips");
            if (! effects.empty() && ! modLane.empty())
                same(effects.front().area.getY() - modLane.front().area.getBottom(), 16.0f, what + ": the effects lane 10 under the modulation lane (its cards 6 in; WP40)");
            const auto plates = ofKind(parts, { "plate" }, [](const Part& p) { return p.area.getX() == 44.0f && p.area.getWidth() <= 1216.0f && p.area.getHeight() == 96.0f; });
            expect(! plates.empty() || rack.view().modulatorRowFolded, what + ": the modulator row's panel");
            for (const auto& p : plates)
            {
                same(p.area.getY() - chips.front().area.getBottom(), 6.0f, what + ": the settings card 6 under the tiles");
                expect(p.area.getRight() <= 1260.0f, what + ": the settings card inside the effects' right line");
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
        beginTest("The lid open: the tab row, the rack's rows, the strip, the modulator row");
        expect(panel.clickForMcp("lid").startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();
        {
            const auto parts = partsOf(board);
            // 0.10.0 (WP29's tabRow): the tabs at 172, Macros and the lid's button at the row's right end. 0.11.0 (WP34,
            // q5 A): the Own arp switch, a cap after Bend, is in the row too: on the tabs' top and bottom, before the other
            // layer's box; it is not one of the row's two ends
            const auto ownArpArea = [&board]
            {
                auto* own = board.map().find("tab.ownArp");
                return own != nullptr ? board.getLocalArea(own, own->getLocalBounds()).toFloat() : juce::Rectangle<float>();
            }();
            const auto inRow = [](const Part& p) { return p.area.getY() > 184.0f && p.area.getY() < 210.0f; };
            const auto isOwnArp = [&ownArpArea](const Part& p) { return ! ownArpArea.isEmpty() && ownArpArea.contains(p.area.getCentre()); };
            // 0.16.0 (WP40): Copy to B, a cap 8 after the Matrix tab, is not a tab; it shares their top and bottom
            const auto copyArea = [&board]
            {
                auto* copy = board.map().find("tab.copy");
                return copy != nullptr ? board.getLocalArea(copy, copy->getLocalBounds()).toFloat() : juce::Rectangle<float>();
            }();
            const auto isCopy = [&copyArea](const Part& p) { return ! copyArea.isEmpty() && copyArea.contains(p.area.getCentre()); };
            const auto tabs = ofKind(parts, { "cap" }, [&](const Part& p) { return inRow(p) && p.area.getX() < 600.0f && ! isOwnArp(p) && ! isCopy(p); });
            const auto copyCap = ofKind(parts, { "cap" }, [&](const Part& p) { return inRow(p) && isCopy(p); });
            expectEquals(static_cast<int>(copyCap.size()), 1, "Copy to B's cap in the tab row");
            if (copyCap.size() == 1 && ! tabs.empty())
            {
                same(copyCap.front().area.getX(), tabs.back().area.getRight() + 8.0f, "Copy to B 8 after the Matrix tab");
                same(copyCap.front().area.getY(), tabs.front().area.getY(), "Copy to B on the tabs' top");
                same(copyCap.front().area.getBottom(), tabs.front().area.getBottom(), "and their bottom");
            }
            const auto ends = ofKind(parts, { "cap" }, [&](const Part& p) { return inRow(p) && p.area.getX() >= 600.0f && ! isOwnArp(p); });
            const auto ownArp = ofKind(parts, { "cap" }, [&](const Part& p) { return inRow(p) && isOwnArp(p); });
            expectEquals(static_cast<int>(ownArp.size()), 1, "the Own arp switch's cap in the tab row");
            if (ownArp.size() == 1 && ! tabs.empty())
            {
                same(ownArp.front().area.getY(), tabs.front().area.getY(), "Own arp on the tabs' top");
                same(ownArp.front().area.getBottom(), tabs.front().area.getBottom(), "and their bottom");
            }
            expectEquals(static_cast<int>(ends.size()), 2, "Macros and the lid's button");
            if (ends.size() == 2 && ! tabs.empty())
            {
                gaps(ends, 8.0f, "Macros and the lid's button");
                same(ends[1].area.getRight(), 1264.0f, "the lid's button on the right line");
                for (const auto& e : ends)
                {
                    same(e.area.getY(), tabs.front().area.getY(), "Macros and the lid's button on the tabs' top");
                    same(e.area.getBottom(), tabs.front().area.getBottom(), "and their bottom");
                }
            }
            expectEquals(static_cast<int>(tabs.size()), 3, "the three tabs");
            for (const auto& t : tabs)
            {
                same(t.area.getY(), tabs.front().area.getY(), "a tab's top");
                same(t.area.getBottom(), tabs.front().area.getBottom(), "a tab's bottom");
            }
            gaps(tabs, 8.0f, "the tabs");
            for (const auto& t : ofKind(parts, { "text" }, [&tabs](const Part& p) { return ! tabs.empty() && p.area.getCentreY() > tabs.front().area.getY() && p.area.getCentreY() < tabs.front().area.getBottom(); }))
                same(t.area.getCentreY(), tabs.front().area.getCentreY(), "the tab row: \"" + t.text + "\" on its middle");
            const auto box = ofKind(parts, { "box" });
            expect(box.size() == 1, "the other layer's box");
            if (! box.empty() && ends.size() == 2)
                same(ends[0].area.getX() - box.front().area.getRight(), 10.0f, "the other layer's box 10 before Macros");
            if (! box.empty() && ownArp.size() == 1)
                expect(ownArp.front().area.getRight() < box.front().area.getX(), "Own arp before the other layer's box: " + ownArp.front().area.toString());
        }
        rack(board, "layer A");
        topStrip(board, "lid open");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        topStrip(board, "lid open, Macros open");
        rack(board, "layer A, Macros open");
        expect(panel.clickForMcp("macros").startsWith("Clicked"));
        panel.frameNow();
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        panel.frameNow();
        rack(board, "layer B");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));

        // 0.11.0 (WP34, q7 C): the opened card (was "unfolded"), opened by its bigger arrow (WP39: card.X.Y.grow; .arrow and
        // .more aliases):
        // every setting in balanced rows of at most 14 (WP36; 15 before), as many columns as it has across
        beginTest("An unfolded card: its further knobs on the columns of its own; the knob's box");
        // 0.11.0 repair: Supersaw's VA alone shows all 14 (WP39: its bigger arrow dimmed, nothing hidden); a VA in G2
        // while G1 is opened (as PanelRackTests' "Unfold" does), G2 empty again after
        auto* g2Type = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.g2.type"));
        if (g2Type != nullptr)
            synth.getInterfaceModel().setSlotType(0, 0, 1, juce::jmax(0, g2Type->choices.indexOf("VA")));
        panel.frameNow();
        expect(panel.clickForMcp("card.A.G1.grow").startsWith("Clicked"));
        panel.frameNow();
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
            expect(! view.modulatorRowFolded && board.rack().row(2).isVisible(), "unfolded, the effects in their place");
            rack(board, "the modulator row unfolded by a chip");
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
            // ending on the content's right line 1244; a group's number on the rows' 6 (52 + 6), its name on their 26
            const auto matrixArea = board.getLocalArea(&board.matrix(), board.matrix().getLocalBounds()).toFloat();
            const float footTop = matrixArea.getBottom() - 19.0f - 6.0f - 28.0f;
            const auto tools = ofKind(parts, { "cap" }, [footTop](const Part& p) { return std::abs(p.area.getY() - footTop) < 1.0f && p.area.getX() > 1000.0f; });
            expectEquals(static_cast<int>(tools.size()), 2, "List and Grid");
            gaps(tools, 8.0f, "List and Grid");
            for (const auto& t : tools)
                same(t.area.getHeight(), 28.0f, "Grid and List 28 high");
            if (! tools.empty())
                same(tools.back().area.getRight(), 1244.0f, "List on the content's right line");
            for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.text.length() == 2 && p.text[0] == '0' && juce::CharacterFunctions::isDigit(p.text[1]); }))
                same(t.area.getX(), 58.0f, "a group's number " + t.text + " on the rows' 6");
            for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.text == "Layer A" || p.text == "Layer B"; }))
                if (t.area.getY() > 240.0f)
                    same(t.area.getX(), 78.0f, "a group's name on the rows' 26");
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
