// The chain's links between sources and the chain at the engine's limit (0.25.0, D604, D605; first written for 0.11.0
// bundle 2, WP34): one-line chips 42 high on the rows A and B, a chevron between two chips and from the last source on;
// between two sources simply mixed a "+" in the chevron's room (D605, picks-2026-12-19/sources.html), between two
// combined sources the designer's pink flag with the mode's word ("FM", "Syn", "Rng"); the master effects after a
// bracket in columns of two, into the scope (no "-> Out", no third row). A click on a link goes to its block: that
// layer's tab, the Editor view shown, the combine block between the two source cards in hand; nothing in the sound
// changes. Also Amp EG's and EG's small screens marking Loop and One Shot (D522). Read through the map, the MCP's calls,
// the chain as laid out and the kit's list of drawn parts. Groups "Layout (0.25.0): ...", "Chain links (D605)", the
// pictures "PanelSnapshot (0.25.0): ...". The processors and editors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

namespace
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::panel::PlayStrip;

    // the chain's measures (PlayStrip.cpp, 0.25.0): the chips 42 high from 54 (the chain plate's x, 26, its 12 of
    // padding, the row letter's 12 and 4), a link 4 + 12 + 4 at full size and 1 + 12 + 1 at its tightest, never under
    // 32; the scope's box from 804
    // 0.32.0 (D647): the tiles from 64 (the row's letter a button 20 wide, then 6), never under 34 (PlayStrip::tileFloor);
    // at the floor the links narrow from 20 to 10, a link with a mode flag stays 16; one layer's row the plate's full
    // height, 94 (both rows' 42 and the 10 between)
    constexpr float rowHeight = 42.0f, fullLink = 20.0f, narrowLink = 10.0f, flagLink = 16.0f, leastChip = PlayStrip::tileFloor;
    constexpr float oneLayerHeight = 2.0f * rowHeight + 10.0f;
    constexpr float chipsFrom = coolsynth::panel::topLayout::left + coolsynth::panel::topLayout::cardPad + 12.0f + 20.0f + 6.0f;
    constexpr float linkMark = 12.0f;

    /** A chip in full (D604), as the designer's page sizes it: his rows' column (the chain plate's inside, 12 of padding,
        less the scope's 180 and the 14 before it) holds a row's chips, each "flex: 1" with its 12 wide link mark and 4
        before the chip, 4 between them; five a row: (column - 4 x 4) / 5 - 16, in whole pixels (131 on today's face, as on his page).
        0.32.0 (D647): every tile one width, the row's room shared evenly up to 140 (PlayStrip::tileLargest): one row of
        five with four links of 20 from the tiles' start (64): (column - 26 - 4 x 20) / 5, whole pixels (129). */
    float fixesFullChip()
    {
        const auto plate = coolsynth::panel::topLayout::chainPlate();
        const float column = (plate.getRight() - 12.0f - 180.0f - 14.0f) - (plate.getX() + 12.0f);
        return std::min(PlayStrip::tileLargest, std::floor((column - 26.0f - 4.0f * fullLink) / 5.0f));
    }
    const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));

    int fixesSoundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    struct FixesOpened
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The editor on Supersaw, the Editor view shown on layer A's tab, the Controls view hidden; no panel: null. */
    FixesOpened fixesOpenLid()
    {
        FixesOpened o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, fixesSoundNamed("Supersaw")));
        o.synth->getViewState().macrosOpen = false;
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            if (! o.synth->getViewState().lidOpen)
                (void) o.panel->clickForMcp("view.editor");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->frameNow();
        }
        return o;
    }

    juce::String fixesLineOf(const coolsynth::panel::UiMap& map, const juce::String& part)
    {
        for (const auto& e : map.all())
            if (e.name == part)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    bool fixesShownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<int> fixesAreaOf(coolsynth::panel::Board& board, const juce::String& part)
    {
        auto* c = board.map().find(part);
        return fixesShownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
    }

    void fixesPut(SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
    {
        auto& model = synth.getInterfaceModel();
        const auto slots = model.slotsOf(section, layer);
        if (slot >= static_cast<int>(slots.size()))
            return;
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
            model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
    }

    void fixesLayerOf(SynthAudioProcessor& synth, int layer, const juce::StringArray& sources, const juce::StringArray& shapers, const juce::StringArray& inserts)
    {
        for (int i = 0; i < 3; ++i)
        {
            fixesPut(synth, layer, 0, i, sources[i]);
            fixesPut(synth, layer, 1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            fixesPut(synth, layer, 3, i, inserts[i]);
    }

    void fixesMasterOf(SynthAudioProcessor& synth, const juce::StringArray& effects)
    {
        for (int i = 0; i < 6; ++i)
            fixesPut(synth, 0, 3, 6 + i, effects[i]);
    }

    /** WP29's typical sound: A two VAs, a Ladder, LoFi and Reverb; B a VA, an SVF, Chorus; the master's Delay and Reverb. */
    void fixesTypical(SynthAudioProcessor& synth)
    {
        fixesLayerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        fixesLayerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
        fixesMasterOf(synth, { "Delay", "Reverb", "", "", "", "" });
    }

    /** A short chain, at full size: A three VAs into a Ladder (five chips with the Amp); B and the master empty. */
    void fixesThreeVAs(SynthAudioProcessor& synth)
    {
        fixesLayerOf(synth, 0, { "VA", "VA", "VA" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        fixesLayerOf(synth, 1, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        fixesMasterOf(synth, { "", "", "", "", "", "" });
    }

    /** A slot's type names (layer A's), Off left out. */
    juce::StringArray fixesTypesOf(SynthAudioProcessor& synth, int section, int slot)
    {
        const auto slots = synth.getInterfaceModel().slotsOf(section, 0);
        juce::StringArray out;
        if (slot < static_cast<int>(slots.size()))
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
                for (const auto& c : choice->choices)
                    if (c != "Off")
                        out.add(c);
        return out;
    }

    /** The type of a slot with the widest name in the chip's lettering (Inter SemiBold 10). */
    juce::String fixesWidestType(SynthAudioProcessor& synth, int section, int slot)
    {
        const auto font = coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 10.0f);
        juce::String best;
        float most = -1.0f;
        for (const auto& t : fixesTypesOf(synth, section, slot))
            if (const float w = coolsynth::kit::shapedWidth(font, t); w > most)
            {
                most = w;
                best = t;
            }
        return best;
    }

    /** WP34's modes a type uses, never Off. */
    juce::StringArray fixesModesOf(const juce::String& type)
    {
        if (type == "VA" || type == "Chip")
            return { "Sync", "Ring", "FM", "AM" };
        if (type == "FM2" || type == "FM4" || type == "Wavetable")
            return { "Ring", "FM", "AM" };
        if (type == "Grain")
            return { "Ring", "AM", "Live" };
        return { "Ring", "AM" };
    }

    /** A choice parameter set by its word. */
    void fixesChoose(SynthAudioProcessor& synth, const juce::String& id, const juce::String& word)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id)))
            choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(juce::jmax(0, choice->choices.indexOf(word)))));
    }

    void fixesSetNormalised(SynthAudioProcessor& synth, const juce::String& id, float normalised)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(normalised);
    }

    /** The chip on the chain shown for a card ("A.G2"), or null. */
    const PlayStrip::Chip* fixesChipOf(const PlayStrip::Chain& chain, const juce::String& card)
    {
        for (const auto& c : chain.chips)
            if (c.card == card)
                return &c;
        return nullptr;
    }

    /** The link printed right before a chip (ending where the chip starts, on its row), or null. */
    const PlayStrip::Join* fixesJoinBefore(const PlayStrip::Chain& chain, const juce::String& card)
    {
        const auto* chip = fixesChipOf(chain, card);
        if (chip == nullptr)
            return nullptr;
        for (const auto& j : chain.joins)
            if (std::abs(j.area.getRight() - chip->area.getX()) < 0.5f && std::abs(j.area.getY() - chip->area.getY()) < 0.5f)
                return &j;
        return nullptr;
    }

    /** One part the kit or the panel drew, in the board's coordinates, and the component that drew it. */
    struct FixesDrawn
    {
        juce::String kind, text;
        juce::Rectangle<float> area;
        const juce::Component* by = nullptr;
    };

    /** Every part drawn by `top` and the components under it (a section's still part, any other's paint), as
        PanelAlignmentTests lists them. */
    std::vector<FixesDrawn> fixesDrawnUnder(coolsynth::panel::Board& board, juce::Component& top)
    {
        std::vector<FixesDrawn> out;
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
                if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                    s->paintStill(g);
                else
                    c.paint(g);
            }
            coolsynth::kit::listDrawnParts(nullptr);
            for (const auto& p : list)
                out.push_back({ p.kind, p.text, p.area + at, &c });
            for (auto* child : c.getChildren())
                visit(*child);
        };
        visit(top);
        return out;
    }

    /** The pixels of a board area that differ between two snapshots. */
    int fixesPixelsApart(const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area)
    {
        int apart = 0;
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                if (a.getPixelAt(x, y) != b.getPixelAt(x, y))
                    ++apart;
        return apart;
    }

    /** The whole board after a frame, snapped at 1:1. */
    juce::Image fixesShot(PanelEditor& panel)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
    }

    /** The designer's bridge word for a mode (Sync "Syn", Ring "Rng", the rest whole). */
    juce::String fixesFlagWord(const juce::String& mode)
    {
        return mode == "Sync" ? juce::String("Syn") : mode == "Ring" ? juce::String("Rng") : mode;
    }

    /** How the MCP words a link's sound: "VA 2 synced to VA 1", "VA 2 mixed with VA 1". */
    juce::String fixesHow(const juce::String& mode, const juce::String& self, const juce::String& before)
    {
        if (mode == "Sync")
            return self + " synced to " + before;
        if (mode == "Ring")
            return self + " ring-modulated by " + before;
        if (mode == "FM")
            return self + " FM from " + before;
        if (mode == "AM")
            return self + " AM from " + before;
        if (mode == "Live")
            return self + " live from " + before;
        return self + " mixed with " + before;
    }

    /** The MCP's words of a link (D605): "link between VA 1 and VA 2: FM, a pink flag lettered FM (VA 2 FM from VA 1); a
        click goes to its block, card.A.G2.combine"; a plain pair "...: mixed, a plus (...)". `mode` empty: plain. */
    juce::String fixesLinkWords(const juce::String& mode, const juce::String& before, const juce::String& self, const juce::String& card)
    {
        const auto kind = mode.isEmpty() ? juce::String("mixed") : mode;
        const auto drawn = mode.isEmpty() ? juce::String("a plus") : "a pink flag lettered " + fixesFlagWord(mode);
        return "link between " + before + " and " + self + ": " + kind + ", " + drawn + " (" + fixesHow(mode, self, before) + "); a click goes to its block, card." + card
               + ".combine";
    }

    /** The hint line pointed at a link (D605): "Link between VA 1 and VA 2: FM · click: go to its block". */
    juce::String fixesLinkHint(const juce::String& kind, const juce::String& before, const juce::String& self)
    {
        return "Link between " + before + " and " + self + ": " + kind + dot + "click: go to its block";
    }

    /** Every parameter's value, in the processor's order. */
    std::vector<float> fixesValues(SynthAudioProcessor& synth)
    {
        std::vector<float> out;
        for (auto* p : synth.getParameters())
            out.push_back(p->getValue());
        return out;
    }

    /** The parameters whose values differ between two readings, by name. */
    juce::StringArray fixesMoved(SynthAudioProcessor& synth, const std::vector<float>& before, const std::vector<float>& after)
    {
        juce::StringArray out;
        const auto& all = synth.getParameters();
        for (int i = 0; i < all.size() && i < static_cast<int>(before.size()) && i < static_cast<int>(after.size()); ++i)
            if (before[static_cast<std::size_t>(i)] != after[static_cast<std::size_t>(i)])
                out.add(all[i]->getName(64));
        if (before.size() != after.size())
            out.add("(the count)");
        return out;
    }

    /** No two of the chain's parts overlap (chips and links; touching edges allowed); each pair that does, named. */
    juce::StringArray fixesOverlaps(const PlayStrip::Chain& chain)
    {
        std::vector<std::pair<juce::String, juce::Rectangle<float>>> parts;
        for (const auto& c : chain.chips)
            parts.emplace_back("chip " + c.card, c.area);
        for (std::size_t i = 0; i < chain.joins.size(); ++i)
            parts.emplace_back("link " + juce::String(static_cast<int>(i)) + " (kind " + juce::String(chain.joins[i].kind) + ")", chain.joins[i].area);
        juce::StringArray out;
        for (std::size_t i = 0; i < parts.size(); ++i)
            for (std::size_t k = i + 1; k < parts.size(); ++k)
                if (parts[i].second.reduced(0.25f).intersects(parts[k].second.reduced(0.25f)))
                    out.add(parts[i].first + " " + parts[i].second.toString() + " over " + parts[k].first + " " + parts[k].second.toString());
        return out;
    }
}

class LayoutChainLinksTests final : public juce::UnitTest
{
public:
    LayoutChainLinksTests() : juce::UnitTest("Layout (0.25.0): the chain's chips, links, bracket and master columns", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A short chain at full size: three VAs into a Ladder, one-line chips the designer's full width (five a row fill his column), links 20");
        auto o = fixesOpenLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& strip = board.playStrip();
        fixesThreeVAs(synth);
        fixesChoose(synth, "pA.g2.combine", "Off");
        fixesChoose(synth, "pA.g3.combine", "Off");
        panel.frameNow();
        {
            const auto& chain = strip.chainShown();
            expect(! chain.crowded, "the short chain at full size");
            expectWithinAbsoluteError(chain.chipWidth, fixesFullChip(), 0.01f, "chips " + juce::String(fixesFullChip(), 0) + ": " + juce::String(chain.chipWidth, 1));
            // five chips and four links of 20 end 14 before the scope, within the pixel the whole width leaves
            const auto* last = fixesChipOf(chain, "A.AMP");
            expect(last != nullptr && last->area.getRight() <= PlayStrip::scopeBoxArea().getX() - 14.0f + 0.01f
                       && last->area.getRight() > PlayStrip::scopeBoxArea().getX() - 14.0f - 5.0f,
                   "the row fills his column: the Amp ends " + (last != nullptr ? juce::String(last->area.getRight(), 1) : juce::String("nowhere")));
            expectWithinAbsoluteError(chain.link, fullLink, 0.01f, "links 4 + 12 + 4");
            expectEquals(static_cast<int>(chain.chips.size()), 5, "VA 1, VA 2, VA 3, Ladder, Amp");
            const auto* g1 = fixesChipOf(chain, "A.G1");
            expect(g1 != nullptr && std::abs(g1->area.getX() - chipsFrom) < 0.5f, "the first chip at 64 (54 before 0.32.0): " + (g1 != nullptr ? juce::String(g1->area.getX(), 1) : juce::String("none")));
            // 0.32.0 (D647): layer B empty here, so one layer: its row the plate's full height
            expect(chain.single, "one layer");
            for (const auto& c : chain.chips)
            {
                expectWithinAbsoluteError(c.area.getHeight(), oneLayerHeight, 0.01f, c.card + ": one line, the one layer's full height, 94");
                expect(! c.shown.containsChar('\n'), c.card + ": one line: " + c.shown);
                expectEquals(c.row, 0, c.card + " on row A");
            }
            expect(chain.bracketX < 0.0f, "no master effects: no bracket");
            expect(map.find("chain.out") == nullptr, "no \"-> Out\" (0.25.0: a click on the scope)");
        }

        beginTest("Off: a \"+\" between two plain sources (D605), in the chevron's room; a chevron from the last source on");
        float plainX = 0.0f;
        {
            const auto& chain = strip.chainShown();
            for (const auto* card : { "A.G2", "A.G3" })
            {
                const auto* join = fixesJoinBefore(chain, card);
                expect(join != nullptr, juce::String("a link before ") + card);
                if (join == nullptr)
                    continue;
                expectEquals(join->kind, 2, juce::String(card) + ": a \"+\"");
                expectEquals(join->text, juce::String("+"));
                expectEquals(join->card, juce::String(card), "it names the source after it");
                expectWithinAbsoluteError(join->area.getWidth(), chain.link, 0.01f, "no wider than a chevron's room");
            }
            if (const auto* ladder = fixesJoinBefore(chain, "A.P1"))
            {
                expectEquals(ladder->kind, 1, "a chevron after the last source");
                expect(ladder->card.isEmpty(), "no link's name on a chevron");
            }
            else
                expect(false, "a chevron before the Ladder");
            if (const auto* g2 = fixesChipOf(chain, "A.G2"))
                plainX = g2->area.getX();
            expectEquals(fixesLineOf(map, "chain.A.G2.join"), fixesLinkWords({}, "VA 1", "VA 2", "A.G2"));
            expectEquals(fixesLineOf(map, "chain.A.G3.join"), fixesLinkWords({}, "VA 2", "VA 3", "A.G3"));
            expect(strip.pictureSays().contains(" + "), "read_screen's chain: \" + \" between plain sources: " + strip.pictureSays());
            expect(strip.pictureSays().contains("links: A: VA 1 and VA 2 mixed (a plus), A: VA 2 and VA 3 mixed (a plus)"), strip.pictureSays());
            // the "+" drawn in the dim ink inside its link, no wider than the chevron's 12
            int pluses = 0;
            for (const auto& d : fixesDrawnUnder(board, strip))
                if (d.kind == "text" && d.text == "+" && d.by == &strip)
                {
                    ++pluses;
                    expect(d.area.getWidth() <= linkMark + 0.5f, "the \"+\" " + juce::String(d.area.getWidth(), 1) + " wide, no wider than 12");
                }
            expectEquals(pluses, 2, "two \"+\" drawn");
        }

        beginTest("Every mode a VA uses: the pink flag with its word, the same room as the \"+\" (nothing moves)");
        fixesSetNormalised(synth, "pA.g2.amount", 0.5f);
        for (const auto& mode : fixesModesOf("VA"))
        {
            fixesChoose(synth, "pA.g2.combine", mode);
            panel.frameNow();
            const auto& chain = strip.chainShown();
            const auto* join = fixesJoinBefore(chain, "A.G2");
            expect(join != nullptr && join->kind == 0 && join->text == fixesFlagWord(mode),
                   mode + ": the flag lettered " + (join != nullptr ? join->text : juce::String("nothing")));
            if (join != nullptr)
                expectWithinAbsoluteError(join->area.getWidth(), chain.link, 0.01f, mode + ": the flag in the chevron's room");
            if (const auto* g2 = fixesChipOf(chain, "A.G2"))
                expectWithinAbsoluteError(g2->area.getX(), plainX, 0.01f, mode + ": G2 where it was");
            expectEquals(fixesLineOf(map, "chain.A.G2.join"), fixesLinkWords(mode, "VA 1", "VA 2", "A.G2"), mode + "'s MCP words");
            expect(strip.pictureSays().contains(" " + mode + " "), "read_screen's chain names the mode: " + strip.pictureSays());
        }
        {
            // the flag drawn as the designer's (M0 0 H12 L20 12 L12 24 H0 Z): the link's whole room, 24 high on the row's middle
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G2");
            int flags = 0;
            for (const auto& d : fixesDrawnUnder(board, strip))
                if (d.kind == "mark" && d.text == "bridge" && join != nullptr)
                {
                    ++flags;
                    expectWithinAbsoluteError(d.area.getHeight(), 24.0f, 0.5f, "the flag 24 high");
                    expectWithinAbsoluteError(d.area.getWidth(), join->area.getWidth(), 0.5f, "the flag the link's width");
                }
            expectEquals(flags, 1, "one flag drawn (G2's)");
        }

        beginTest("Where the engine does nothing with the mode, the \"+\": a Noise left on Sync");
        fixesPut(synth, 0, 0, 1, "Noise");
        fixesChoose(synth, "pA.g2.combine", "Sync");
        panel.frameNow();
        {
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G2");
            expect(join != nullptr && join->kind == 2 && join->text == "+", "Noise has no Sync: \"+\"");
        }
        fixesPut(synth, 0, 0, 1, "VA");

        beginTest("The typical sound: two rows, the bracket after the longer one, the master's columns of two, into the scope");
        synth.setCurrentProgram(juce::jmax(0, fixesSoundNamed("Supersaw")));
        fixesTypical(synth);
        panel.frameNow();
        {
            const auto& chain = strip.chainShown();
            const float rowA = fixesChipOf(chain, "A.G1") != nullptr ? fixesChipOf(chain, "A.G1")->area.getY() : -1.0f;
            const float rowB = fixesChipOf(chain, "B.G1") != nullptr ? fixesChipOf(chain, "B.G1")->area.getY() : -1.0f;
            expect(rowA >= 0.0f && rowB > rowA, "rows A and B");
            expectWithinAbsoluteError(rowB - rowA, rowHeight + 10.0f, 0.01f, "10 apart");
            expect(chain.bracketX > std::max(chain.ends[0], chain.ends[1]), "the bracket after both rows");
            std::vector<const PlayStrip::Chip*> master;
            for (const auto& c : chain.chips)
            {
                expect(c.row <= 2, "no fourth row");
                if (c.row < 2)
                    expectWithinAbsoluteError(c.area.getY(), c.row == 0 ? rowA : rowB, 0.01f, c.card + " on its layer's row");
                else
                    master.push_back(&c);
            }
            expectEquals(static_cast<int>(master.size()), 2, "Delay and Reverb");
            if (master.size() == 2)
            {
                expect(master[0]->area.getX() > chain.bracketX, "the master after the bracket");
                expectWithinAbsoluteError(master[1]->area.getX(), master[0]->area.getX(), 0.01f, "one column of two");
                expectWithinAbsoluteError(master[0]->area.getY(), rowA, 0.01f, "the first on row A's line");
                expectWithinAbsoluteError(master[1]->area.getY(), rowB, 0.01f, "the second on row B's line (no third row)");
            }
            expect(std::abs(chain.right - PlayStrip::scopeBoxArea().getX()) < 0.5f, "the chain ends at the scope: " + juce::String(chain.right, 1));
            const auto overlaps = fixesOverlaps(chain);
            expect(overlaps.isEmpty(), overlaps.joinIntoString("; "));
            expect(map.find("chain.out") == nullptr, "no \"-> Out\"");
            logMessage("the typical chain: " + strip.pictureSays());
        }
    }
};

static LayoutChainLinksTests layoutChainLinksTests;

class ChainLinksD605Tests final : public juce::UnitTest
{
public:
    ChainLinksD605Tests() : juce::UnitTest("Chain links (D605)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup: VA 1 + VA 2 mixed, VA 3 linked to VA 2 by FM, into a Ladder"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = fixesOpenLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& strip = board.playStrip();
        auto& rack = board.rack();
        auto& view = synth.getViewState();
        fixesThreeVAs(synth);
        fixesChoose(synth, "pA.g2.combine", "Off");
        fixesChoose(synth, "pA.g3.combine", "FM");
        fixesSetNormalised(synth, "pA.g3.amount", 0.5f);
        panel.frameNow();

        beginTest("Each link's kind and words: a \"+\" between VA 1 and VA 2, the FM flag between VA 2 and VA 3");
        {
            const auto& chain = strip.chainShown();
            const auto* plain = fixesJoinBefore(chain, "A.G2");
            const auto* linked = fixesJoinBefore(chain, "A.G3");
            expect(plain != nullptr && plain->kind == 2 && plain->text == "+", "VA 1 + VA 2: a \"+\"");
            expect(linked != nullptr && linked->kind == 0 && linked->text == "FM", "VA 2 to VA 3: the flag lettered FM");
        }
        expectEquals(fixesLineOf(map, "chain.A.G2.join"), fixesLinkWords({}, "VA 1", "VA 2", "A.G2"), "the plain link's MCP words");
        expectEquals(fixesLineOf(map, "chain.A.G3.join"), fixesLinkWords("FM", "VA 2", "VA 3", "A.G3"), "the FM link's MCP words");
        {
            const auto hint = panel.hoverForMcp("chain.A.G3.join");
            expect(hint.contains(fixesLinkHint("FM", "VA 2", "VA 3")), "the hint line on the flag: " + hint);
            const auto plainHint = panel.hoverForMcp("chain.A.G2.join");
            expect(plainHint.contains(fixesLinkHint("mixed", "VA 1", "VA 2")), "the hint line on the \"+\": " + plainHint);
        }
        expect(strip.pictureSays().contains("links: A: VA 1 and VA 2 mixed (a plus), A: VA 2 and VA 3 FM (a pink flag lettered FM)"),
               "read_screen tells each link: " + strip.pictureSays());
        expect(panel.describeForMcp(true).contains("chain.A.G3.join: " + fixesLinkWords("FM", "VA 2", "VA 3", "A.G3")), "read_screen lists the link by its name");

        beginTest("A click on the flag from the Matrix's tab (layer B's before 0.32.0) with the Editor view hidden: layer A, Editor on, the FM block in hand, nothing set");
        // 0.32.0 (D647): layer B is empty in this sound, so its button reads "+ Layer B" and would add one; the click comes
        // from the Matrix's tab instead, another tab than layer A's. Play and Editor are one pair: Play's click hides the
        // Editor (a click on the lit Editor keeps it)
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"), "the Matrix's tab");
        panel.frameNow();
        if (view.lidOpen)
            (void) panel.clickForMcp("view.play");
        panel.frameNow();
        expectEquals(view.tab, 2, "on the Matrix's tab");
        expect(! view.lidOpen, "the Editor view hidden");
        const auto chosenBefore = strip.chosenStage();
        const auto before = fixesValues(synth);
        const auto said = panel.clickForMcp("chain.A.G3.join");
        expect(said.startsWith("Clicked"), said);
        panel.frameNow();
        expectEquals(view.tab, 0, "switched to layer A");
        expect(view.lidOpen, "the Editor view turned on");
        expectEquals(rack.combineInHand(), juce::String("card.A.G3.combine"), "the block between VA 2 and VA 3 in hand");
        expect(fixesLineOf(map, "card.A.G3.combine").contains("the card in hand"), fixesLineOf(map, "card.A.G3.combine"));
        expect(! fixesLineOf(map, "card.A.G2.combine").contains("the card in hand"), "the other block not: " + fixesLineOf(map, "card.A.G2.combine"));
        {
            const auto inHand = synth.getInterfaceModel().knobsCard();
            expectEquals(inHand.layer, 0, "the model's card on layer A");
            expectEquals(inHand.section, 0, "a source");
            expectEquals(inHand.slot, 2, "G3, whose screen holds Combine and Amount");
        }
        {
            // the block framed in the ink as the card in hand, its area the block's
            const auto block = fixesAreaOf(board, "card.A.G3.combine").toFloat();
            expect(! block.isEmpty(), "the block shows");
            int frames = 0;
            for (const auto& d : fixesDrawnUnder(board, rack.row(0)))
                if (d.kind == "outline" && d.text == "in hand")
                {
                    ++frames;
                    expect(std::abs(d.area.getX() - block.getX()) <= 1.0f && std::abs(d.area.getWidth() - block.getWidth()) <= 1.0f,
                           "the frame on the block: " + d.area.toString() + " against " + block.toString());
                }
            expectEquals(frames, 1, "one block framed");
        }
        const auto moved = fixesMoved(synth, before, fixesValues(synth));
        expect(moved.isEmpty(), "nothing in the sound changed: " + moved.joinIntoString(", "));
        expectEquals(strip.chosenStage(), chosenBefore, "the scope's stage as it was");
        expect(fixesJoinBefore(strip.chainShown(), "A.G3") != nullptr && fixesJoinBefore(strip.chainShown(), "A.G3")->text == "FM", "the link not switched");

        beginTest("A click on the \"+\": the block between VA 1 and VA 2 in hand, still nothing set");
        const auto before2 = fixesValues(synth);
        expect(panel.clickForMcp("chain.A.G2.join").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(rack.combineInHand(), juce::String("card.A.G2.combine"), "VA 2's block in hand");
        expect(! fixesLineOf(map, "card.A.G3.combine").contains("the card in hand"), "the FM block let go");
        {
            const auto inHand = synth.getInterfaceModel().knobsCard();
            expectEquals(inHand.slot, 1, "G2 the model's card");
        }
        const auto moved2 = fixesMoved(synth, before2, fixesValues(synth));
        expect(moved2.isEmpty(), "nothing in the sound changed: " + moved2.joinIntoString(", "));
        expect(fixesJoinBefore(strip.chainShown(), "A.G2") != nullptr && fixesJoinBefore(strip.chainShown(), "A.G2")->kind == 2, "still a plain \"+\"");

        beginTest("A card clicked lets the block go");
        expect(panel.clickForMcp("card.A.G1").startsWith("Clicked"));
        panel.frameNow();
        expect(rack.combineInHand().isEmpty(), "no block in hand: " + rack.combineInHand());
    }
};

static ChainLinksD605Tests chainLinksD605Tests;

class LayoutChainLimitTests final : public juce::UnitTest
{
public:
    LayoutChainLimitTests() : juce::UnitTest("Layout (0.25.0): the chain at the engine's limit, links as flags", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = fixesOpenLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& map = panel.board().map();
        auto& strip = panel.board().playStrip();

        // the engine's limit: each layer three sources, three filters, the Amp and six inserts (13 chips), the master six
        // effects (three columns); the widest names
        const auto filter = fixesWidestType(synth, 1, 0), effect = fixesWidestType(synth, 3, 0), master = fixesWidestType(synth, 3, 6);
        logMessage("the limit's sound: three VAs, filters " + filter + ", inserts " + effect + ", the master's " + master);
        for (int layer = 0; layer < 2; ++layer)
            fixesLayerOf(synth, layer, { "VA", "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
        fixesMasterOf(synth, { master, master, master, master, master, master });
        for (const auto* p : { "pA", "pB" })
            for (const auto* g : { "g2", "g3" })
            {
                fixesChoose(synth, juce::String(p) + "." + g + ".combine", "FM");
                fixesSetNormalised(synth, juce::String(p) + "." + g + ".amount", 0.5f);
            }
        panel.frameNow();

        beginTest("Both rows 13 chips, both links of each a flag, six master effects: chips 32, links 14, the chain taking the 14 before the scope (the last chip ends a link short of it)");
        {
            const auto& chain = strip.chainShown();
            const auto scope = PlayStrip::scopeBoxArea();
            int rowChips[3] {};
            for (const auto& c : chain.chips)
                ++rowChips[juce::jlimit(0, 2, c.row)];
            expectEquals(rowChips[0], 13, "row A's 13");
            expectEquals(rowChips[1], 13, "row B's 13");
            expectEquals(rowChips[2], 6, "six master effects");
            // 0.32.0 (D647): the floor, 34 (the fullest chain spread over the strip), the links narrowed to 10, a flag's
            // link 16
            expect(chain.crowded, "narrowed");
            expect(chain.chipWidth >= leastChip, "chips at least 34: " + juce::String(chain.chipWidth, 1));
            expectWithinAbsoluteError(chain.link, narrowLink, 0.01f, "links narrowed to 10");
            for (const auto* card : { "A.G2", "A.G3", "B.G2", "B.G3" })
            {
                const auto* join = fixesJoinBefore(chain, card);
                expect(join != nullptr && join->kind == 0 && join->text == "FM", juce::String(card) + ": the FM flag");
                if (join != nullptr)
                    expectWithinAbsoluteError(join->area.getWidth(), std::max(chain.link, flagLink), 0.01f, juce::String(card) + ": the flag's link 16");
                expect(fixesLineOf(map, "chain." + juce::String(card) + ".join").startsWith("link between "), juce::String(card) + "'s link named");
            }
            float lastChip = 0.0f;
            for (const auto& c : chain.chips)
            {
                lastChip = std::max(lastChip, c.area.getRight());
                expect(c.area.getRight() <= scope.getX() + 0.01f, c.card + " short of the scope: " + c.area.toString());
                // the shortest name at least three letters (STRIP-CARD's 32: three letters inside its edge and padding)
                const auto whole = c.block.code.isEmpty() ? juce::String("Amp") : c.block.word.isNotEmpty() ? c.block.word : c.block.name;
                expect(c.shown.length() >= std::min(3, whole.length()), c.card + " shows " + c.shown + " of " + whole);
                expect(coolsynth::kit::shapedWidth(coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 10.0f), c.shown) <= c.area.getWidth() - 4.0f + 0.5f,
                       c.card + ": \"" + c.shown + "\" inside its chip");
            }
            for (const auto& j : chain.joins)
                if (j.area.getRight() > scope.getX() + 0.01f)
                    expect(std::abs(j.area.getRight() - scope.getX()) < 0.5f, "only the last link reaches the scope's edge: " + j.area.toString());
            expect(chain.bracketX > std::max(chain.ends[0], chain.ends[1]) && chain.bracketX < scope.getX(), "the bracket between the rows and the scope");
            const auto overlaps = fixesOverlaps(chain);
            expect(overlaps.isEmpty(), overlaps.joinIntoString("; "));
            expect(lastChip <= scope.getX() - narrowLink, "a link's room before the scope: the last chip ends " + juce::String(lastChip, 1));
            logMessage("the limit: chips " + juce::String(chain.chipWidth, 1) + ", links " + juce::String(chain.link, 1) + ", the rows end "
                       + juce::String(chain.ends[0], 1) + ", the bracket at " + juce::String(chain.bracketX, 1) + ", the last chip ends "
                       + juce::String(lastChip, 1) + ", the scope at " + juce::String(scope.getX(), 1));
            logMessage("the limit's chain: " + strip.pictureSays());
        }

        // 0.32.0 (D647): at the floor a flag's link stays 16 while a plain link narrows to 10, so every mode's flag keeps
        // the same room and the plain "+" takes the 6 less; the tiles keep their width (row B still holds its flags)
        beginTest("At the limit every VA mode's flag and the plain \"+\" keep the same room");
        const float rowsEnd = strip.chainShown().ends[0], tilesWide = strip.chainShown().chipWidth;
        for (const auto& mode : juce::StringArray { "Off", "Sync", "Ring", "AM" })
        {
            fixesChoose(synth, "pA.g2.combine", mode);
            panel.frameNow();
            const auto& chain = strip.chainShown();
            const auto* join = fixesJoinBefore(chain, "A.G2");
            const bool plain = mode == "Off";
            expect(join != nullptr && join->kind == (plain ? 2 : 0) && join->text == (plain ? juce::String("+") : fixesFlagWord(mode)),
                   mode + ": the link reads " + (join != nullptr ? join->text : juce::String("nothing")));
            const float room = plain ? chain.link : std::max(chain.link, flagLink);
            if (join != nullptr)
                expectWithinAbsoluteError(join->area.getWidth(), room, 0.01f, mode + ": the link's room");
            expectWithinAbsoluteError(chain.chipWidth, tilesWide, 0.01f, mode + ": the tiles keep their width");
            expectWithinAbsoluteError(chain.ends[0], rowsEnd - (std::max(chain.link, flagLink) - room), 0.01f, mode + ": row A ends where it did, less a plain link's narrowing");
        }
    }
};

static LayoutChainLimitTests layoutChainLimitTests;

class LayoutEnvelopeMarksTests final : public juce::UnitTest
{
public:
    LayoutEnvelopeMarksTests() : juce::UnitTest("Layout (0.11.0 b2): Amp EG's and EG's screens mark Loop and One Shot", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = fixesOpenLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        fixesTypical(synth);
        const auto part = pv::Part::a;

        for (int env = 1; env <= 2; ++env)
        {
            const auto card = juce::String(env == 1 ? "card.A.AMPEG" : "card.A.EG");
            const auto id = [&](const char* field) { return pv::envelopeParameterId(part, env, field); };
            // a sustain under the peak and a decay to see: the loop rises from it again
            fixesSetNormalised(synth, id("attack"), 0.2f);
            fixesSetNormalised(synth, id("decay"), 0.4f);
            fixesSetNormalised(synth, id("sustain"), 0.5f);
            fixesSetNormalised(synth, id("loop"), 0.0f);
            fixesSetNormalised(synth, id("oneShot"), 0.0f);
            const auto plain = fixesShot(panel);
            const auto cardArea = fixesAreaOf(board, card);
            const auto screen = juce::Rectangle<int>(cardArea.getX() + 8, cardArea.getY() + 26, 52, 44); // the card's 52 by 44 screen (WP40)
            auto* cardPart = map.find(card);
            expect(cardPart != nullptr, card + " named");
            if (cardPart == nullptr)
                return;
            const auto marks = [&]
            {
                juce::StringArray out;
                for (const auto& d : fixesDrawnUnder(board, *cardPart))
                    if (d.kind == "envelope mark")
                    {
                        out.add(d.text);
                        expect(screen.toFloat().expanded(0.5f).contains(d.area), card + ": the mark on the screen: " + d.area.toString() + " in " + screen.toString());
                    }
                return out;
            };

            beginTest(card + ": neither on, no mark and no words");
            expect(marks().isEmpty(), "no mark drawn: " + marks().joinIntoString(", "));
            expect(! fixesLineOf(map, card).containsIgnoreCase("loop") && ! fixesLineOf(map, card).containsIgnoreCase("one shot"), fixesLineOf(map, card));

            beginTest(card + ": Loop on, a 1 px line on the screen; its line says loop");
            fixesSetNormalised(synth, id("loop"), 1.0f);
            const auto looped = fixesShot(panel);
            expect(marks().contains("Loop"), "the Loop mark drawn: " + marks().joinIntoString(", "));
            expect(fixesPixelsApart(plain, looped, screen) > 10, "the screen changed: " + juce::String(fixesPixelsApart(plain, looped, screen)) + " pixels");
            expect(fixesLineOf(map, card).containsIgnoreCase("loop"), "its line: " + fixesLineOf(map, card));
            expect(panel.describeForMcp(true).containsIgnoreCase(env == 1 ? "Amp Env: Amp Env" : "Filter Env: Filter Env"), "the env line (0.34.0 names)");
            {
                const auto screenText = panel.describeForMcp(true);
                const auto envLine = screenText.fromFirstOccurrenceOf(env == 1 ? "Amp Env: " : "Filter Env: ", false, false).upToFirstOccurrenceOf("\n", false, false);
                expect(envLine.containsIgnoreCase("loop"), "read_screen's env line says loop: " + envLine);
            }

            beginTest(card + ": One Shot on, the sustain dashed; its line says one shot");
            fixesSetNormalised(synth, id("loop"), 0.0f);
            fixesSetNormalised(synth, id("oneShot"), 1.0f);
            const auto oneShot = fixesShot(panel);
            expect(marks().contains("One Shot"), "the One Shot mark drawn: " + marks().joinIntoString(", "));
            expect(fixesPixelsApart(plain, oneShot, screen) > 10, "the screen changed: " + juce::String(fixesPixelsApart(plain, oneShot, screen)) + " pixels");
            expect(fixesPixelsApart(looped, oneShot, screen) > 10, "Loop and One Shot drawn apart");
            expect(fixesLineOf(map, card).containsIgnoreCase("one shot"), "its line: " + fixesLineOf(map, card));
            expect(! fixesLineOf(map, card).containsIgnoreCase("loop"), "no loop words with Loop off: " + fixesLineOf(map, card));

            beginTest(card + ": both off again, the plain picture");
            fixesSetNormalised(synth, id("oneShot"), 0.0f);
            const auto again = fixesShot(panel);
            expect(marks().isEmpty(), "no mark");
            expectEquals(fixesPixelsApart(plain, again, screen), 0, "the plain picture again");
        }
    }
};

static LayoutEnvelopeMarksTests layoutEnvelopeMarksTests;

class LayoutChainFixesSnapshotTests final : public juce::UnitTest
{
public:
    LayoutChainFixesSnapshotTests() : juce::UnitTest("PanelSnapshot (0.25.0): the chain's links, the envelope screens", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The pictures, Ice and Fresh, beside the test program");
        auto o = fixesOpenLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        const auto part = pv::Part::a;
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::String theme;
        const auto shoot = [&](const juce::String& name)
        {
            panel.frameNow();
            const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile("panel-layout-" + name + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), name);
        };
        for (int t = 1; t >= 0; --t)
        {
            theme = t == 1 ? juce::String() : juce::String("-fresh"); // Ice first, the plain name (D521)
            board.setSkin(t, true);
            synth.setCurrentProgram(juce::jmax(0, fixesSoundNamed("Supersaw")));

            // D605: VA 1 + VA 2 mixed (a "+"), VA 3 on FM (the flag) into a Ladder; B a VA; the master's Delay
            fixesThreeVAs(synth);
            fixesLayerOf(synth, 1, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
            fixesMasterOf(synth, { "Delay", "", "", "", "", "" });
            fixesChoose(synth, "pA.g2.combine", "Off");
            fixesChoose(synth, "pA.g3.combine", "FM");
            fixesSetNormalised(synth, "pA.g3.amount", 0.5f);
            shoot("chain-links");
            fixesChoose(synth, "pA.g2.combine", "Sync");
            fixesChoose(synth, "pA.g3.combine", "Ring");
            shoot("chain-modes");

            // the engine's limit: 13 chips a row, all four links flags, six master effects
            {
                const auto filter = fixesWidestType(synth, 1, 0), effect = fixesWidestType(synth, 3, 0), master = fixesWidestType(synth, 3, 6);
                for (int layer = 0; layer < 2; ++layer)
                    fixesLayerOf(synth, layer, { "VA", "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
                fixesMasterOf(synth, { master, master, master, master, master, master });
                for (const auto* g : { "pA.g2", "pA.g3", "pB.g2", "pB.g3" })
                {
                    fixesChoose(synth, juce::String(g) + ".combine", "FM");
                    fixesSetNormalised(synth, juce::String(g) + ".amount", 0.5f);
                }
                shoot("chain-limit");
            }

            // Amp EG's small screen with Env 1's Loop on
            synth.setCurrentProgram(juce::jmax(0, fixesSoundNamed("Supersaw")));
            fixesTypical(synth);
            fixesSetNormalised(synth, pv::envelopeParameterId(part, 1, "sustain"), 0.5f);
            fixesSetNormalised(synth, pv::envelopeParameterId(part, 1, "loop"), 1.0f);
            shoot("ampeg-loop");
            fixesSetNormalised(synth, pv::envelopeParameterId(part, 1, "loop"), 0.0f);
        }
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static LayoutChainFixesSnapshotTests layoutChainFixesSnapshotTests;
