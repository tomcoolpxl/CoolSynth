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

    static int presetIndex(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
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
        view.compactCards.clear();
        panel->board().viewChanged();
        panel->frameNow();
        closedLid(*panel, *synth);
        arpBoxLines(*panel);
        glassLines(*panel, *synth);
        openLid(*panel, *synth);
        matrix(*panel);
        prefs(*panel);
    }

    ALIGN_TEST_APART void closedLid(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("The lid closed: the top bar, the glass, the sound list");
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
        // previous, the name, next: 8 apart; the room line 8 after next; the CPU reading 8 before Panic; Panic 8 before Prefs
        gaps({ bar[0], bar[1], bar[2] }, 8.0f, "the top bar's left");
        const auto texts = ofKind(parts, { "text" }, inBar);
        for (const auto& t : texts)
        {
            if (t.area.getX() > bar[2].area.getRight() && t.area.getX() < bar[2].area.getRight() + 20.0f)
                same(t.area.getX() - bar[2].area.getRight(), 8.0f, "the room line 8 after next");
            if (t.text.startsWith("CPU"))
            {
                same(bar[bar.size() - 2].area.getX() - t.area.getRight(), 8.0f, "the CPU reading 8 before Panic");
                for (const auto& v : texts)
                    if (v.text.endsWith("VOICES"))
                        same(t.area.getX() - v.area.getRight(), 8.0f, "the voices 8 before the CPU reading");
            }
        }
        gaps({ bar[bar.size() - 2], bar.back() }, 8.0f, "Panic and Prefs");

        // the right line: Prefs, the glass
        same(bar.back().area.getRight(), 1263.0f, "Prefs on the right line");
        const auto glass = ofKind(parts, { "glass" });
        expect(glass.size() == 1);
        if (! glass.empty())
            same(glass.front().area.getRight(), 1263.0f, "the glass on the right line");

        playStrip(board, parts, "lid closed");

        // the sound list's head: the search and its caps on one top and bottom, 8 apart, By kind ending with the list
        const auto head = ofKind(parts, { "cap", "well" }, [](const Part& p) { return p.area.getY() > 324.0f && p.area.getY() < 340.0f && p.area.getX() < 500.0f; });
        expect(head.size() >= 3, "the search and its caps");
        for (const auto& p : head)
        {
            same(p.area.getY(), head.front().area.getY(), "the list's head: top");
            same(p.area.getBottom(), head.front().area.getBottom(), "the list's head: bottom");
        }
        expectEquals(static_cast<int>(head.size()), 5, "the search, By room, By kind, Into A and B");
        if (head.size() == 5)
        {
            gaps({ head[0], head[1], head[2] }, 8.0f, "the list's head");
            gaps({ head[3], head[4] }, 8.0f, "Into A and B");
            for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.text == "INTO"; }))
            {
                same(head[3].area.getX() - t.area.getRight(), 6.0f, "Into 6 before A");
                same(t.area.getX() - head[2].area.getRight(), 8.0f, "Into 8 after By kind");
            }
        }
        const auto plates = ofKind(parts, { "plate" }, [](const Part& p) { return p.area.getY() > 340.0f && p.area.getX() < 500.0f; });
        if (! plates.empty() && ! head.empty())
            same(head.back().area.getRight(), plates.front().area.getRight(), "By kind ends with the list");
        for (const auto& t : ofKind(parts, { "text" }, [&head](const Part& p) { return ! head.empty() && p.area.getX() < 500.0f
                                                                                     && p.area.getCentreY() > head.front().area.getY() && p.area.getCentreY() < head.front().area.getBottom(); }))
            same(t.area.getCentreY(), head.front().area.getCentreY(), "the list's head: \"" + t.text + "\" on its middle");
    }

    /** The Play face's body (WP10 chunk 7, D406): the sound list, the Arp plate and the Chord plate share their top; the
        two plates their bottom folded; the Arp's and the Chord's heads one middle; their knob names one line and their
        values one line, the nine's too when open; the Chord plate ends on 1263; the top bar's Arp cap 8 from the room
        line's place and from the tempo. The list's bottom and the widths go to the log. */
    ALIGN_TEST_APART void arpBoxLines(PanelEditor& panel)
    {
        beginTest("The Arp and Chord box: one top with the list, one bottom folded, the heads on one middle, knob lines, the right line; the Arp cap");
        auto& board = panel.board();
        auto& box = board.arpBox();
        panel.frameNow();
        expect(box.isVisible() && ! box.isOpen(), "the box shown, folded");
        const auto inBox = [&box](const Part& p) { return box.getBounds().toFloat().contains(p.area.getCentre()); };
        const auto heads = [&box, &inBox](const Part& p) { return inBox(p) && p.area.getBottom() < static_cast<float>(box.getY()) + 40.0f; };
        const auto check = [&](const juce::String& state)
        {
            const auto parts = partsOf(board);
            wholePixels(parts, state);
            const auto plates = ofKind(parts, { "plate" }, inBox);
            expectEquals(static_cast<int>(plates.size()), 2, state + ": the Arp and Chord plates");
            if (plates.size() == 2)
            {
                same(plates[0].area.getY(), plates[1].area.getY(), state + ": the plates' tops");
                if (! box.isOpen())
                    same(plates[0].area.getBottom(), plates[1].area.getBottom(), state + ": the plates' bottoms");
                same(plates[1].area.getRight(), 1263.0f, state + ": the Chord plate on the panel's right line");
                same(plates[1].area.getX() - plates[0].area.getRight(), 8.0f, state + ": the plates 8 apart");
                // the list's top is its search well's; the list's plate 8 before the Arp plate
                const auto wells = ofKind(parts, { "well" }, [](const Part& p) { return p.area.getY() > 324.0f && p.area.getY() < 340.0f && p.area.getX() < 495.0f; });
                if (! wells.empty())
                    same(wells.front().area.getY(), plates[0].area.getY(), state + ": the list's top and the box's");
                const auto list = ofKind(parts, { "plate" }, [](const Part& p) { return p.area.getY() > 340.0f && p.area.getRight() <= 495.0f; });
                if (! list.empty())
                {
                    same(plates[0].area.getX() - list.front().area.getRight(), 8.0f, state + ": the Arp plate 8 after the list");
                    logMessage(state + ": widths " + juce::String(list.front().area.getWidth(), 1) + ", " + juce::String(plates[0].area.getWidth(), 1) + " and "
                               + juce::String(plates[1].area.getWidth(), 1) + "; the list's bottom " + juce::String(list.front().area.getBottom(), 1)
                               + ", the plates' " + juce::String(plates[0].area.getBottom(), 1) + " and " + juce::String(plates[1].area.getBottom(), 1));
                }
            }
            // the heads: every cap and word of both on one middle
            const auto caps = ofKind(parts, { "cap" }, heads);
            expect(caps.size() >= 3, state + ": the switch, Latch and Learn");
            if (caps.empty())
                return;
            const float middle = caps.front().area.getCentreY();
            for (const auto& c : caps)
            {
                same(c.area.getCentreY(), middle, state + ": a cap of the heads on their middle");
                same(c.area.getHeight(), 26.0f, state + ": a head's cap 26 high");
            }
            for (const auto& t : ofKind(parts, { "text" }, heads))
                same(t.area.getCentreY(), middle, state + ": \"" + t.text + "\" on the heads' middle");
            // the knobs' lines: the first five and the Chord's two; the nine apart, on their own
            std::vector<Knob*> first, further;
            for (auto* k : box.knobs())
                if (k->isVisible())
                    (k->getY() > 100 ? further : first).push_back(k);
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
            lines(first, state + ", the first line and the Chord's");
            expectEquals(static_cast<int>(first.size()), 7, state + ": the first five and Chord, Strum");
            lines(further, state + ", the nine");
            expectEquals(static_cast<int>(further.size()), box.isOpen() ? 9 : 0, state + ": the nine");
        };
        check("the Arp box folded");
        expect(panel.clickForMcp("arp.more").startsWith("Clicked"));
        panel.frameNow();
        check("the Arp box open");
        expect(panel.clickForMcp("arp.more").startsWith("Clicked"));
        panel.frameNow();

        // the top bar's Arp cap: 8 after the room line's place, 8 before the tempo (D406)
        auto* cap = board.map().find("play.arp");
        auto* room = board.map().find("sound.room");
        auto* tempo = board.map().find("tempo");
        expect(cap != nullptr && room != nullptr && tempo != nullptr);
        if (cap != nullptr && room != nullptr && tempo != nullptr)
        {
            same(static_cast<float>(cap->getX() - room->getRight()), 8.0f, "the Arp cap 8 after the room line's place");
            same(static_cast<float>(tempo->getX() - cap->getRight()), 8.0f, "the Arp cap 8 before the tempo");
            same(static_cast<float>(cap->getBounds().getCentreY()), 23.0f, "the Arp cap on the bar's middle");
            expectEquals(cap->getWidth(), 60, "the drawing's 60");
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

    /** The glass's lines (D406, WP10 chunk 2), from its layout and its printed parts, each offset in the log: the same
        margin left and right; the layer letters on their row's trace middle; on a row every tag on one line, the names on
        one baseline, the + and the arrows on the trace's middle line; "Out" on the tags' line; the shared ground as far
        before its first source as after its last; an empty layer B's letter on A's line. */
    ALIGN_TEST_APART void glassLines(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        using PlayStrip = coolsynth::panel::PlayStrip;
        using M = PlayStrip::Measures;
        beginTest("The glass: its margins, its letters, its tags, names and marks on their lines, its ground");
        auto& board = panel.board();
        auto& strip = board.playStrip();
        // the live picture page's middle case: two sources in A, every kind of gap, three master effects
        setSlots(synth, 0, { "VA", "Noise", "" }, { "SVF", "Ladder", "" }, { "Chorus", "", "", "", "", "" });
        setSlots(synth, 1, { "Wavetable", "", "" }, { "Formant", "", "" }, { "Drive", "Phaser", "Delay", "", "", "" });
        setSlots(synth, -1, {}, {}, { "Compressor", "Delay", "Reverb", "", "", "" });
        panel.frameNow();
        const auto& laid = strip.glassShown();
        const auto area = PlayStrip::glassBounds() + strip.getPosition().toFloat();
        juce::StringArray offsets;
        const auto note = [&offsets](const juce::String& what, float offset) { offsets.add(what + " " + juce::String(offset, 2)); };

        // the margins: the letters 16 in, the meter's scale ending 16 from the right; the meter 42 after the last effect
        const float right = M::width - (laid.meterX + M::scaleEnd);
        same(right, M::letterX, "the glass: the right margin as the left");
        note("right margin less left", right - M::letterX);
        const PlayStrip::Laid* lastEffect = nullptr;
        for (const auto& b : laid.blocks)
            if (b.row == 2)
                lastEffect = &b;
        expect(lastEffect != nullptr, "the master effects");
        if (lastEffect != nullptr)
        {
            same(lastEffect->x + lastEffect->w + M::toMeter, laid.meterX, "the glass: the contents span it, the meter 42 after the last effect");
            note("meter less last effect's end and 42", laid.meterX - (lastEffect->x + lastEffect->w + M::toMeter));
        }

        // the printed parts, the print's own (its shadow lies 0.9 right and 1.5 down)
        auto parts = partsOf(board, &strip);
        // `head`: a block's top in the glass, for a text on that block's head alone (rows A and B have the same codes at
        // the same places: B's G1 under A's G1)
        const auto printed = [&](const juce::String& text, float left, float head = -1.0f)
        {
            for (const auto& p : ofKind(parts, { "text" }, [&](const Part& q) { return q.text == text; }))
                if (std::abs(p.area.getX() - left) < 0.05f && area.contains(p.area.getCentre())
                    && (head < 0.0f || (p.area.getCentreY() > area.getY() + head - 2.0f && p.area.getCentreY() < area.getY() + head + M::traceTop)))
                    return std::optional<Part>(p);
            return std::optional<Part>();
        };
        const auto letterA = printed("A", area.getX() + M::letterX), letterB = printed("B", area.getX() + M::letterX);
        expect(letterA.has_value() && letterB.has_value(), "the letters A and B");
        if (letterA.has_value() && letterB.has_value())
        {
            same(letterA->area.getX() - area.getX(), M::letterX, "the left margin");
            same(letterA->area.getCentreY(), area.getY() + M::rowA + M::middle, "A on row A's trace middle");
            same(letterB->area.getCentreY(), area.getY() + M::rowB + M::middle, "B on row B's trace middle");
            note("A's middle less row A's trace middle", letterA->area.getCentreY() - (area.getY() + M::rowA + M::middle));
            note("B's middle less row B's trace middle", letterB->area.getCentreY() - (area.getY() + M::rowB + M::middle));
        }

        // on each row: the tags on one line, the names on one baseline (a text's noted bottom is its baseline), the + and
        // the arrows on the trace's middle line
        std::array<float, 3> tagLine { -1.0f, -1.0f, -1.0f };
        for (int row = 0; row < 3; ++row)
        {
            std::optional<float> tags, names;
            for (const auto& b : laid.blocks)
            {
                if (b.row != row)
                    continue;
                const float traceMiddle = b.y + M::traceTop + M::traceHeight / 2.0f;
                if (b.after != PlayStrip::Laid::After::none)
                    same(b.y + M::middle, traceMiddle, "row " + juce::String(row) + ": the mark after " + b.block.code + " on the trace's middle");
                if (b.block.code.isNotEmpty())
                    if (const auto tag = printed(b.block.code, area.getX() + b.x + 3.5f, b.y))
                    {
                        if (! tags.has_value())
                            tags = tag->area.getBottom();
                        same(tag->area.getBottom(), *tags, "row " + juce::String(row) + ": " + b.block.code + "'s tag on the row's line");
                    }
                if (b.shown.isNotEmpty())
                    if (const auto name = printed(b.shown, area.getX() + b.nameX, b.y))
                    {
                        if (! names.has_value())
                            names = name->area.getBottom();
                        same(name->area.getBottom(), *names, "row " + juce::String(row) + ": " + b.shown + " on the row's baseline");
                    }
            }
            expect(tags.has_value(), "row " + juce::String(row) + ": its tags printed");
            if (tags.has_value())
                tagLine[static_cast<std::size_t>(row)] = *tags;
            if (tags.has_value() && names.has_value())
                note("row " + juce::String(row) + ": names' baseline less tags'", *names - *tags);
        }
        // "Out" on the tags' line of row A
        if (const auto out = printed("OUT", area.getX() + laid.meterX); out.has_value() && tagLine[0] >= 0.0f)
        {
            same(out->area.getBottom(), tagLine[0], "Out on the tags' line");
            note("Out's baseline less row A's tags'", out->area.getBottom() - tagLine[0]);
        }
        else
            expect(false, "Out printed");

        // the shared ground: 9 before A's first source and 9 after its last
        expectEquals(static_cast<int>(laid.grounds.size()), 1, "A's two sources on a ground");
        if (! laid.grounds.empty())
        {
            std::vector<PlayStrip::Laid> sources;
            for (const auto& b : laid.blocks)
                if (b.row == 0 && b.block.colour == 0)
                    sources.push_back(b);
            if (sources.size() >= 2)
            {
                const auto& g = laid.grounds.front();
                const float before = sources.front().x - g.getX(), after = g.getRight() - (sources.back().x + sources.back().w);
                same(before, after, "the ground as far before its first source as after its last");
                note("the ground's before less its after", before - after);
            }
        }

        // an empty layer B: its letter where A's is, on its own line's middle
        synth.getInterfaceModel().clearLayer(1);
        panel.frameNow();
        parts = partsOf(board, &strip);
        const auto emptyA = printed("A", area.getX() + M::letterX), emptyB = printed("B", area.getX() + M::letterX);
        expect(emptyA.has_value() && emptyB.has_value(), "an empty layer B: both letters");
        if (emptyA.has_value() && emptyB.has_value())
        {
            same(emptyB->area.getX(), emptyA->area.getX(), "an empty layer B's letter on A's line");
            same(emptyB->area.getCentreY(), area.getY() + M::rowB + M::middle, "on its row's trace middle");
            note("empty B's letter less A's, across", emptyB->area.getX() - emptyA->area.getX());
        }
        logMessage("the glass's offsets: " + offsets.joinIntoString("; "));
        synth.setCurrentProgram(presetIndex("Supersaw"));
        panel.frameNow();
    }

    /** The Play strip (D406): Macros and Always on one label line, one plate top and bottom, one line for knob names and
        one for values, the lid's button centred on the plates and 8 or more clear of Always. */
    void playStrip(coolsynth::panel::Board& board, const std::vector<Part>& parts, const juce::String& what)
    {
        const auto plates = ofKind(parts, { "strip" }, [](const Part& p) { return p.area.getY() > 180.0f && p.area.getBottom() < 324.0f; });
        expectEquals(static_cast<int>(plates.size()), 2, what + ": the Macros and Always plates");
        if (plates.size() != 2)
            return;
        same(plates[0].area.getY(), plates[1].area.getY(), what + ": the plates' tops");
        same(plates[0].area.getBottom(), plates[1].area.getBottom(), what + ": the plates' bottoms");
        const auto labels = ofKind(parts, { "text" }, [](const Part& p) { return p.text == "MACROS" || p.text == "ALWAYS"; });
        expectEquals(static_cast<int>(labels.size()), 2, what + ": the labels");
        if (labels.size() == 2)
            same(labels[0].area.getCentreY(), labels[1].area.getCentreY(), what + ": one label line");
        knobLines(board, board.playStrip(), what + ", the Play strip");
        // WP09: each macro's grip, its right edge 4 before its name's capitals, on their middle (D420, questions-2.html?q=2 way B)
        {
            const auto grips = ofKind(parts, { "grip" });
            expectEquals(static_cast<int>(grips.size()), 8, what + ": eight grips");
            juce::StringArray offsets;
            for (const auto& grip : grips)
            {
                std::optional<Part> name;
                for (const auto& t : ofKind(parts, { "text" }, [&](const Part& q) { return std::abs(q.area.getCentreY() - grip.area.getCentreY()) < 4.0f && q.area.getX() > grip.area.getRight() - 1.0f; }))
                    if (! name.has_value() || t.area.getX() < name->area.getX())
                        name = t;
                expect(name.has_value(), what + ": a name after the grip at " + grip.area.toString());
                if (! name.has_value())
                    continue;
                same(name->area.getX() - grip.area.getRight(), 4.0f, what + ": " + name->text + "'s grip 4 before it");
                same(name->area.getCentreY(), grip.area.getCentreY(), what + ": " + name->text + "'s grip on its middle");
                offsets.add(name->text + " " + juce::String(name->area.getX() - grip.area.getRight() - 4.0f, 2) + " / "
                            + juce::String(name->area.getCentreY() - grip.area.getCentreY(), 2));
            }
            logMessage(what + ": grip to name less 4 / middle offset: " + offsets.joinIntoString(", "));
        }
        const auto lid =ofKind(parts, { "cap" }, [](const Part& p) { return p.area.getHeight() > 30.0f && p.area.getY() > 180.0f && p.area.getBottom() < 324.0f; });
        expectEquals(static_cast<int>(lid.size()), 1, what + ": the lid's button");
        if (lid.size() == 1)
        {
            same(lid[0].area.getCentreY(), plates[0].area.getCentreY(), what + ": the lid's button centred on the plates");
            same(lid[0].area.getRight(), 1263.0f, what + ": the lid's button on the right line");
            const float spare = lid[0].area.getX() - plates[1].area.getRight();
            expect(spare >= 8.0f, what + ": the strip fits, " + juce::String(spare, 1) + " spare between Always and the lid's button");
            logMessage(what + ": " + juce::String(spare, 1) + " spare between Always (to " + juce::String(plates[1].area.getRight(), 1) + ") and the lid's button (from "
                       + juce::String(lid[0].area.getX(), 1) + ")");
        }
    }

    /** A layer's rack: each row's cards on one top (and one bottom when whole), from 71, the Sources and Filters rows on
        the four columns ending on 1263, the rows 8 apart, the head tags on one line, knob names and values on one line
        a row; the strip 8 under the effects and 8 over the modulator row, its chips 6 apart from 71 to 1263. */
    ALIGN_TEST_APART void rack(coolsynth::panel::Board& board, const juce::String& what, bool compact = false)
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
            const auto cards = ofKind(parts, { "plate", "slot" }, [&bounds](const Part& p) { return bounds.contains(p.area.getTopLeft()) && p.area.getHeight() >= 50.0f; });
            rows.push_back(cards);
            const auto name = what + ", row " + juce::String(r + 1);
            expect(! cards.empty(), name + ": cards");
            if (cards.empty())
                continue;
            same(cards.front().area.getX(), 71.0f, name + " starts on 71");
            if (r < 2)
                same(cards.back().area.getRight(), 1263.0f, name + " ends on 1263");
            for (const auto& c : cards)
            {
                same(c.area.getY(), cards.front().area.getY(), name + ": a " + c.kind + "'s top");
                if (! compact || r == 2)
                    same(c.area.getBottom(), cards.front().area.getBottom(), name + ": a " + c.kind + "'s bottom");
                // a card's head tag: 6 down in a whole card's head, 7 in a compact one's (on its bars' middle)
                if (c.kind == "plate")
                    for (const auto& t : ofKind(parts, { "tag" }, [&c](const Part& p) { return c.area.contains(p.area.getTopLeft()) && p.area.getY() < c.area.getY() + 12.0f; }))
                        same(t.area.getY() - c.area.getY(), c.area.getHeight() < 60.0f ? 7.0f : 6.0f, name + ": " + t.text + "'s tag in its head");
            }
            if (r < 2)
                gaps(cards, 8.0f, name);
            knobLines(board, row, name);
        }
        // the Sources and Filters columns
        if (rows[0].size() == 4 && rows[1].size() == 4)
            for (std::size_t c = 0; c < 4; ++c)
                same(rows[0][c].area.getX(), rows[1][c].area.getX(), what + ": column " + juce::String(static_cast<int>(c + 1)));
        // the rows 8 apart
        const auto bottomOf = [](const std::vector<Part>& cards)
        {
            float b = 0.0f;
            for (const auto& c : cards)
                b = std::max(b, c.area.getBottom());
            return b;
        };
        for (std::size_t r = 1; r < rows.size(); ++r)
            if (! rows[r - 1].empty() && ! rows[r].empty())
                same(rows[r].front().area.getY() - bottomOf(rows[r - 1]), 8.0f, what + ": rows " + juce::String(static_cast<int>(r)) + " and " + juce::String(static_cast<int>(r + 1)) + " apart");
        // the source strip
        const auto chips = ofKind(parts, { "chip" });
        expectEquals(static_cast<int>(chips.size()), 19, what + ": the strip's chips");
        if (chips.size() == 19)
        {
            std::vector<Part> first, second;
            for (const auto& c : chips)
                (c.area.getY() < chips.front().area.getY() + 30.0f && c.area.getY() > chips.front().area.getY() - 30.0f ? first : second).push_back(c);
            if (first.front().area.getY() > second.front().area.getY())
                std::swap(first, second);
            gaps(first, 6.0f, what + ": the chips' first line");
            gaps(second, 6.0f, what + ": the chips' second line");
            same(first.front().area.getX(), 71.0f, what + ": the chips start on 71");
            same(first.back().area.getRight(), 1263.0f, what + ": the chips end on 1263");
            const auto& effects = rack.row(2).isVisible() ? rows[2] : std::vector<Part> {};
            if (! effects.empty())
                same(first.front().area.getY() - bottomOf(effects), 8.0f, what + ": the strip 8 under the effects");
            const auto plates = ofKind(parts, { "plate" }, [](const Part& p) { return p.area.getX() == 17.0f && p.area.getWidth() == 1246.0f; });
            for (const auto& p : plates)
                if (p.area.getY() > second.front().area.getY())
                    same(p.area.getY() - second.front().area.getBottom(), 8.0f, what + ": the modulator row 8 under the strip");
                else
                    same(first.front().area.getY() - p.area.getBottom(), 8.0f, what + ": the strip 8 under the modulator row in the effects' place");
            for (const auto& p : plates)
                same(p.area.getRight(), 1263.0f, what + ": the modulator row on the right line");
        }
    }

    /** WP09 (D406): a knob's count on its name's line and baseline, 3 after the name on a whole pixel; the second ring
        3 outside the first; the moving arc on the first ring's track. From the laid-out and drawn parts. */
    ALIGN_TEST_APART void modulatedKnob(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        namespace sv3 = coolsynth::synth::v3;
        using Reach = coolsynth::ui::ModRoutings::Reach;
        beginTest("A modulated knob: its count on its name's line and baseline, the second ring 3 outside, the arc on the first track");
        auto& board = panel.board();
        auto& map = board.map();
        auto& routings = synth.getModRoutings();
        const auto src = [](sv3::ModSource s) { return static_cast<int>(s); };
        Knob* knob = nullptr;
        for (int k = 1; k <= 3 && knob == nullptr; ++k) // not the last: the count needs the room before the next name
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
        expectEquals(static_cast<int>(knob->rings.size()), 2, "two rings");
        expectEquals(knob->count, 2, "the count");
        auto* card = map.find("card.A.G1");
        if (card != nullptr)
        {
            // the count is in its row's kept image: the parts of the section the card is on, those by this knob
            juce::Component* section = card;
            while (section != nullptr && dynamic_cast<Section*>(section) == nullptr)
                section = section->getParentComponent();
            const auto around = board.getLocalArea(knob->getParentComponent(), knob->getBounds()).toFloat().expanded(8.0f, 0.0f); // not the next knob, 56 on
            std::vector<Part> parts;
            for (const auto& p : partsOf(board, section != nullptr ? section : card))
                if (around.contains(p.area.getCentre()))
                    parts.push_back(p);
            const auto counts = ofKind(parts, { "text" }, [](const Part& p) { return p.text == "+2"; });
            expectEquals(static_cast<int>(counts.size()), 1, "the count drawn");
            const auto name = knob->nameArea() + board.getLocalPoint(knob, juce::Point<int>()).toFloat();
            const auto nameText = coolsynth::panel::Rack::nameTextArea(*knob) + board.getLocalPoint(knob->getParentComponent(), juce::Point<int>()).toFloat();
            if (! counts.empty())
            {
                const auto& c = counts.front().area;
                // one font, both centred up and down in boxes of one top and height: one baseline
                same(c.getY(), name.getY(), "the count's box top on the name's");
                same(c.getHeight(), name.getHeight(), "the count's box as high as the name's");
                expect(std::abs(c.getY() - name.getY()) < 0.01f && std::abs(c.getHeight() - name.getHeight()) < 0.01f,
                       "one baseline: " + juce::String(c.getY() - name.getY(), 3) + " and " + juce::String(c.getHeight() - name.getHeight(), 3) + " off");
                expect(onWhole(c.getX()), "the count on a whole pixel: " + juce::String(c.getX(), 2));
                const float after = c.getX() - nameText.getRight();
                expect(after >= 3.0f - 0.01f && after < 4.0f, "the count 3 after the name, on the next whole pixel: " + juce::String(after, 2));
                logMessage("the count: " + juce::String(after, 2) + " after the name, top and height "
                           + juce::String(c.getY() - name.getY(), 2) + " and " + juce::String(c.getHeight() - name.getHeight(), 2) + " from the name's");
            }
            const auto rings = ofKind(parts, { "ring" });
            const auto arcs = ofKind(parts, { "arc" });
            expect(rings.size() == 2 && arcs.size() == 1, "two rings' tracks and the arc's drawn: " + juce::String(static_cast<int>(rings.size())) + " and " + juce::String(static_cast<int>(arcs.size())));
            if (rings.size() == 2 && arcs.size() == 1)
            {
                const auto first = rings[0].area.getWidth() < rings[1].area.getWidth() ? rings[0].area : rings[1].area;
                const auto second = rings[0].area.getWidth() < rings[1].area.getWidth() ? rings[1].area : rings[0].area;
                same(second.getWidth() * 0.5f - first.getWidth() * 0.5f, 3.0f, "the second ring's radius 3 past the first's");
                expect(std::abs(second.getWidth() * 0.5f - first.getWidth() * 0.5f - 3.0f) < 0.01f, "the second ring 3 outside");
                expect(first.getCentre().getDistanceFrom(second.getCentre()) < 0.01f, "the rings on one middle");
                expect(arcs[0].area.getCentre().getDistanceFrom(first.getCentre()) < 0.01f && std::abs(arcs[0].area.getWidth() - first.getWidth()) < 0.01f,
                       "the moving arc on the first ring's track: " + arcs[0].area.toString() + " and " + first.toString());
                logMessage("the rings: radii " + juce::String(first.getWidth() * 0.5f, 2) + " and " + juce::String(second.getWidth() * 0.5f, 2)
                           + ", the arc's " + juce::String(arcs[0].area.getWidth() * 0.5f, 2));
            }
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
            const auto tabs = ofKind(parts, { "cap" }, [](const Part& p) { return p.area.getY() > 324.0f && p.area.getY() < 340.0f; });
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
            if (! box.empty())
                same(box.front().area.getRight(), 1263.0f, "the other layer's box on the right line");
        }
        rack(board, "layer A");
        playStrip(board, partsOf(board, &board.playStrip()), "lid open");
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        panel.frameNow();
        rack(board, "layer B");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));

        beginTest("An unfolded card: its further knobs on the four columns of the main ones; the knob's box");
        expect(panel.clickForMcp("card.A.G1.more").startsWith("Clicked"));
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
            expectEquals(static_cast<int>(columns.size()), 4, "four columns of knobs");
            const auto parts = partsOf(board, &unfolded);
            wholePixels(parts, "the unfolded card");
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
        expect(panel.clickForMcp("card.A.G1.more").startsWith("Clicked"));
        modulatedKnob(panel, synth);

        beginTest("Both rows compact: one top, the head tags on the bars' middle, the rows 8 apart");
        expect(panel.clickForMcp("rack.A.sources").startsWith("Clicked"));
        expect(panel.clickForMcp("rack.A.filters").startsWith("Clicked"));
        panel.frameNow();
        rack(board, "compact", true);
        expect(panel.clickForMcp("rack.A.filters").startsWith("Clicked"));
        expect(panel.clickForMcp("rack.A.sources").startsWith("Clicked"));

        beginTest("The modulator row in the effects' place: as high as the effects row");
        expect(panel.clickForMcp("modrow.fold").startsWith("Clicked"));
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
        panel.frameNow();
        {
            auto& inPlace = board.rack().modulatorRowInEffects();
            expect(inPlace.isVisible());
            const auto plate = inPlace.plateArea() + board.getLocalPoint(&inPlace, juce::Point<int>()).toFloat();
            same(plate.getHeight(), 114.0f, "as high as the effects row");
            const auto effectsTop = static_cast<float>(board.rack().row(1).getBottom());
            same(plate.getY(), effectsTop, "in its place");
            rack(board, "the modulator row in the effects' place");
        }
        expect(panel.clickForMcp("source.lfo1").startsWith("Clicked"));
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
            const auto tools = ofKind(parts, { "cap" }, [](const Part& p) { return p.area.getY() > 360.0f && p.area.getY() < 380.0f; });
            expectEquals(static_cast<int>(tools.size()), 2, "List and Grid");
            gaps(tools, 8.0f, "List and Grid");
            for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.text.length() == 2 && p.text[0] == '0' && juce::CharacterFunctions::isDigit(p.text[1]); }))
                same(t.area.getX(), 27.0f, "a group's number " + t.text + " on the rows' lamp line");
            for (const auto& t : ofKind(parts, { "text" }, [](const Part& p) { return p.text == "LAYER A" || p.text == "LAYER B"; }))
                if (t.area.getY() > 400.0f)
                    same(t.area.getX(), 44.0f, "a group's name on the rows' names line");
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
