// 0.11.0, bundle 2 (WP34, docs/design/interface-packages/WP34-redesign-release-6-layout.md; D520, D522): the chain's
// "+" between two sources becomes the combine mode's word while pX.gN.combine is not Off ("Sync", no arrow; 3 + word
// + 3 wide, 600 11 at full size, 600 10 crowded), with its MCP name chain.A.G2.join; and two of bundle 1's fixes sent
// back by D522: the Layer B box in the tab row shows "Layer B" and "Edit" only (as question 5's page), nothing cut at
// the longest values; Amp EG's and EG's small screens mark Loop (a 1 px line) and One Shot (dashed), as the modulator
// panel's picture does. Read through the map, the MCP's calls, the chain as laid out and the kit's list of drawn parts.
// Groups "Layout (0.11.0 b2): ...", the pictures "PanelSnapshot (0.11.0 b2): ...". The processors and editors live on
// the heap (MSVC Debug frames).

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
#include "plugin/panel/Editor.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

namespace
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::panel::PlayStrip;

    // The chain's room (PlayStrip.cpp: chainX 44 + chainW 546, 0.15.0: 12 before the scope at 602) and its joins' widths (the designer's 20)
    constexpr float chainEnd = 590.0f, plusWidth = 20.0f, crowdedPlusWidth = 10.0f;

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

    /** The editor on Supersaw, the lid open on layer A's tab, the Pinned strip hidden; no panel: null. */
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
                (void) o.panel->clickForMcp("lid");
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

    /** A short chain, at full size: A three VAs into a Ladder; B and the master empty. */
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

    /** A crowded chip's width for a type today (PlayStrip's shortWidth: the short name in the chip's 11, + 10, 30 at least). */
    float fixesCrowdedWidth(const juce::String& type)
    {
        const auto font = coolsynth::kit::cssFont(coolsynth::kit::Face::label, 11.0f);
        return std::max(30.0f, std::ceil(coolsynth::kit::shapedWidth(font, PlayStrip::shortNameOf(type))) + 10.0f);
    }

    /** The type of a slot with the widest crowded chip. */
    juce::String fixesWidestType(SynthAudioProcessor& synth, int section, int slot)
    {
        juce::String best;
        float most = -1.0f;
        for (const auto& t : fixesTypesOf(synth, section, slot))
            if (const float w = fixesCrowdedWidth(t); w > most)
            {
                most = w;
                best = t;
            }
        return best;
    }

    /** WP34's modes a type uses, never Off: VA, Chip: Sync, Ring, FM, AM; FM2, FM4, Wavetable: Ring, FM, AM; Grain: Ring,
        AM, Live; the rest: Ring, AM. */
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

    /** The chain's word for a mode a type takes after `before`: Sync acts only after a source with a wrap track (the
        engine's VA, Chip, FM2, FM4 and Wavetable); otherwise the engine does nothing with it and the chain reads "+". */
    juce::String fixesShownJoin(const juce::String& mode, const juce::String& before)
    {
        const bool wraps = before == "VA" || before == "Chip" || before == "FM2" || before == "FM4" || before == "Wavetable";
        return mode == "Sync" && ! wraps ? juce::String("+") : mode;
    }

    /** A choice parameter set by its word. */
    void fixesChoose(SynthAudioProcessor& synth, const juce::String& id, const juce::String& word)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id)))
            choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(juce::jmax(0, choice->choices.indexOf(word)))));
    }

    void fixesSetTo(SynthAudioProcessor& synth, const juce::String& id, float value)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(value));
    }

    void fixesSetNormalised(SynthAudioProcessor& synth, const juce::String& id, float normalised)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(normalised);
    }

    juce::String fixesTextOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            return p->getCurrentValueAsText();
        return {};
    }

    /** The chip on the chain shown for a card ("A.G2"), or null. */
    const PlayStrip::Chip* fixesChipOf(const PlayStrip::Chain& chain, const juce::String& card)
    {
        for (const auto& c : chain.chips)
            if (c.card == card)
                return &c;
        return nullptr;
    }

    /** The join printed right before a chip (ending where the chip starts, on its row), or null. */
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

    bool fixesInside(juce::Rectangle<float> part, juce::Rectangle<float> room)
    {
        return part.getX() >= room.getX() - 0.5f && part.getRight() <= room.getRight() + 0.5f;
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

    /** The MCP's words of a join (my wording, WP34's "join, Sync (VA 2 synced to VA 1)"): per mode. */
    juce::String fixesJoinWords(const juce::String& mode, const juce::String& self, const juce::String& before)
    {
        if (mode == "Sync")
            return "join, Sync (" + self + " synced to " + before + ")";
        if (mode == "Ring")
            return "join, Ring (" + self + " ring-modulated by " + before + ")";
        if (mode == "FM")
            return "join, FM (" + self + " FM from " + before + ")";
        if (mode == "AM")
            return "join, AM (" + self + " AM from " + before + ")";
        if (mode == "Live")
            return "join, Live (" + self + " live from " + before + ")";
        return "join, + (" + self + " mixed with " + before + ")";
    }
}

class LayoutChainWordsTests final : public juce::UnitTest
{
public:
    LayoutChainWordsTests() : juce::UnitTest("Layout (0.11.0 b2): the chain's combine words", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A short chain at full size: three VAs into a Ladder");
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
        expect(! strip.chainShown().crowded, "the short chain at full size");

        beginTest("Off reads \"+\", 20 wide (0.15.0); its MCP name says so");
        float offX = 0.0f;
        {
            const auto& chain = strip.chainShown();
            const auto* join = fixesJoinBefore(chain, "A.G2");
            expect(join != nullptr, "a join before G2");
            if (join != nullptr)
            {
                expectEquals(join->text, juce::String("+"), "Off: \"+\"");
                expectWithinAbsoluteError(join->area.getWidth(), plusWidth, 0.5f, "the \"+\" 20 wide");
            }
            if (const auto* g2 = fixesChipOf(chain, "A.G2"))
                offX = g2->area.getX();
            expect(map.find("chain.A.G2.join") != nullptr, "chain.A.G2.join named while Off");
            expectEquals(fixesLineOf(map, "chain.A.G2.join"), fixesJoinWords("Off", "VA 2", "VA 1"));
            expect(strip.pictureSays().contains(" + "), "read_screen's chain: \" + \" while Off: " + strip.pictureSays());
        }

        beginTest("Sync: the word in the \"+\"'s place, no arrow, 3 + word + 3 at full size, the word in Inter 500 11 (0.15.0); the chips after it move on");
        const float syncWidth = 3.0f + std::ceil(juce::GlyphArrangement::getStringWidth(coolsynth::kit::cssFont(coolsynth::kit::Face::label, 11.0f), "Sync")) + 3.0f;
        fixesChoose(synth, "pA.g2.combine", "Sync");
        panel.frameNow();
        {
            const auto& chain = strip.chainShown();
            expect(! chain.crowded, "still at full size");
            const auto* join = fixesJoinBefore(chain, "A.G2");
            expect(join != nullptr, "a join before G2");
            if (join != nullptr)
            {
                expectEquals(join->text, juce::String("Sync"), "the mode's word, no arrow");
                expectWithinAbsoluteError(join->area.getWidth(), syncWidth, 1.0f, "\"Sync\" 3 + its word + 3");
                logMessage("full size, \"Sync\": " + juce::String(join->area.getWidth(), 1) + " wide");
            }
            if (const auto* g2 = fixesChipOf(chain, "A.G2"))
                expectWithinAbsoluteError(g2->area.getX() - offX, syncWidth - plusWidth, 1.0f, "G2 moved on by the word's extra width");
            expect(chain.ends[0] <= chainEnd, "line A inside 590: " + juce::String(chain.ends[0], 1));
            const auto area = fixesAreaOf(board, "chain.A.G2.join");
            expect(! area.isEmpty(), "chain.A.G2.join shown");
            if (join != nullptr && ! area.isEmpty())
            {
                const auto expected = board.getLocalArea(&strip, join->area.toNearestInt());
                expect(std::abs(area.getX() - expected.getX()) <= 1 && std::abs(area.getWidth() - expected.getWidth()) <= 1,
                       "its MCP part over the word: " + area.toString() + " against " + expected.toString());
            }
            expectEquals(fixesLineOf(map, "chain.A.G2.join"), fixesJoinWords("Sync", "VA 2", "VA 1"), "WP34's words");
            expect(panel.describeForMcp(true).contains("chain.A.G2.join: join, Sync (VA 2 synced to VA 1)"), "read_screen lists the join");
            expect(strip.pictureSays().contains(" Sync "), "read_screen's chain names the mode in the \"+\"'s place: " + strip.pictureSays());
        }

        beginTest("Every mode a VA uses reads its word; G3's join has its own");
        fixesChoose(synth, "pA.g3.combine", "Ring");
        for (const auto& mode : fixesModesOf("VA"))
        {
            fixesChoose(synth, "pA.g2.combine", mode);
            panel.frameNow();
            const auto& chain = strip.chainShown();
            const auto* join = fixesJoinBefore(chain, "A.G2");
            expect(join != nullptr && join->text == mode, mode + ": the join reads " + (join != nullptr ? join->text : juce::String("nothing")));
            if (join != nullptr)
            {
                expect(join->area.getWidth() > plusWidth, mode + ": wider than the \"+\"");
                logMessage("full size, \"" + mode + "\": " + juce::String(join->area.getWidth(), 1) + " wide");
            }
            expectEquals(fixesLineOf(map, "chain.A.G2.join"), fixesJoinWords(mode, "VA 2", "VA 1"), mode + "'s MCP words");
        }
        {
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G3");
            expect(join != nullptr && join->text == "Ring", "G3's join reads Ring");
            expectEquals(fixesLineOf(map, "chain.A.G3.join"), fixesJoinWords("Ring", "VA 3", "VA 2"), "G3's MCP words");
        }

        beginTest("Live: a Grain after a VA (G3 empty, so the VA is the only one and not numbered)");
        fixesPut(synth, 0, 0, 2, "");
        fixesPut(synth, 0, 0, 1, "Grain");
        fixesChoose(synth, "pA.g2.combine", "Live");
        panel.frameNow();
        {
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G2");
            expect(join != nullptr && join->text == "Live", "the join reads Live");
            expectEquals(fixesLineOf(map, "chain.A.G2.join"), fixesJoinWords("Live", "Grain", "VA"), "Live's MCP words");
        }

        beginTest("Where the engine does nothing with the mode, \"+\": G2 empty before G3 on Ring; a Noise left on Sync");
        fixesPut(synth, 0, 0, 1, "");
        fixesPut(synth, 0, 0, 2, "VA");
        fixesChoose(synth, "pA.g3.combine", "Ring");
        panel.frameNow();
        {
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G3");
            expect(join != nullptr && join->text == "+", "G2 empty: G3's Ring takes nothing, \"+\"");
        }
        fixesPut(synth, 0, 0, 1, "Noise");
        fixesChoose(synth, "pA.g2.combine", "Sync");
        panel.frameNow();
        {
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G2");
            expect(join != nullptr && join->text == "+", "Noise has no Sync: \"+\"");
        }

        beginTest("Back to Off: \"+\" again");
        fixesPut(synth, 0, 0, 1, "VA");
        fixesPut(synth, 0, 0, 2, "VA");
        fixesChoose(synth, "pA.g2.combine", "Off");
        fixesChoose(synth, "pA.g3.combine", "Off");
        panel.frameNow();
        {
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G2");
            expect(join != nullptr && join->text == "+", "Off reads \"+\"");
        }

        beginTest("A click on the join does what a click on G2's chip does: the lid open on layer A, G2 chosen");
        fixesChoose(synth, "pA.g2.combine", "Sync");
        panel.frameNow();
        if (synth.getViewState().lidOpen)
            (void) panel.clickForMcp("lid");
        panel.frameNow();
        const auto said = panel.clickForMcp("chain.A.G2.join");
        expect(said.startsWith("Clicked"), said);
        panel.frameNow();
        expect(synth.getViewState().lidOpen, "the lid opened");
        expectEquals(synth.getViewState().tab, 0, "on layer A's tab");
        expectEquals(strip.chosenStage(), juce::String("A.G2"), "G2 chosen, as its chip's click");
    }
};

static LayoutChainWordsTests layoutChainWordsTests;

class LayoutChainCrowdedTests final : public juce::UnitTest
{
public:
    LayoutChainCrowdedTests() : juce::UnitTest("Layout (0.11.0 b2): the fullest crowded chain with the combine words", "Interface") {}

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
        auto& strip = panel.board().playStrip();

        // the fullest line A: G1 the source with the widest crowded chip, the three filters' and six effects' widest, the
        // master full of the widest; G2 and G3 each type below with every mode it uses (bundle 2 keeps today's crowding
        // steps and slot codes; "Sat", "Dist" and names in place of codes are bundle 3's)
        const auto g1 = fixesWidestType(synth, 0, 0), filter = fixesWidestType(synth, 1, 0), effect = fixesWidestType(synth, 3, 0),
                   master = fixesWidestType(synth, 3, 6), wideSource = fixesWidestType(synth, 0, 1);
        logMessage("the fullest sound: G1 " + g1 + ", filters " + filter + ", effects " + effect + ", the master's " + master
                   + ", G2 and G3 among VA, " + wideSource + ", Grain");
        fixesLayerOf(synth, 0, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
        fixesLayerOf(synth, 1, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
        fixesMasterOf(synth, { master, master, master, master, master, master });

        juce::StringArray sources { "VA", wideSource, "Grain" };
        sources.removeDuplicates(false);
        float widestLine = 0.0f;
        juce::String widestCase;
        for (const auto& type : sources)
        {
            fixesPut(synth, 0, 0, 1, type);
            fixesPut(synth, 0, 0, 2, type);
            for (const auto& mode : fixesModesOf(type))
            {
                beginTest("Crowded: G2 and G3 " + type + " on " + mode);
                fixesChoose(synth, "pA.g2.combine", mode);
                fixesChoose(synth, "pA.g3.combine", mode);
                panel.frameNow();
                const auto& chain = strip.chainShown();
                expect(chain.crowded, "the fullest sound takes the three short lines");
                for (const auto* card : { "A.G2", "A.G3" })
                {
                    const auto* join = fixesJoinBefore(chain, card);
                    auto wanted = fixesShownJoin(mode, juce::String(card) == "A.G2" ? g1 : type);
                    // 0.11.0 bundle 3, the one combine rule: only the first Grain on Live gets the recording (Voice.cpp),
                    // so G3's Live after G2's reads "+"
                    if (juce::String(card) == "A.G3" && type == "Grain" && mode == "Live")
                        wanted = "+";
                    expect(join != nullptr && join->text == wanted, juce::String(card) + ": the join reads " + (join != nullptr ? join->text : juce::String("nothing"))
                                                                        + ", not " + wanted);
                    if (join != nullptr && wanted != "+")
                    {
                        // 3 + the word in 600 10 + 3: wider than the crowded "+"'s 10, under the full size's
                        expect(join->area.getWidth() > crowdedPlusWidth && join->area.getWidth() <= 3.0f + 30.0f + 3.0f,
                               juce::String(card) + " " + mode + ": " + juce::String(join->area.getWidth(), 1) + " wide");
                    }
                }
                // line A in one piece: each chip and join starts where the last ended, none over 612
                std::vector<juce::Rectangle<float>> line;
                const auto* first = fixesChipOf(chain, "A.G1");
                const float rowY = first != nullptr ? first->area.getY() : -1.0f;
                for (const auto& c : chain.chips)
                    if (c.row == 0)
                        line.push_back(c.area);
                for (const auto& j : chain.joins)
                    if (std::abs(j.area.getY() - rowY) < 0.5f)
                        line.push_back(j.area);
                std::sort(line.begin(), line.end(), [](const auto& a, const auto& b) { return a.getX() < b.getX(); });
                for (std::size_t i = 1; i < line.size(); ++i)
                    expect(line[i].getX() >= line[i - 1].getRight() - 0.5f, "no overlap on line A at " + juce::String(line[i].getX(), 1));
                expect(chain.ends[0] <= chainEnd, type + " " + mode + ": line A ends at " + juce::String(chain.ends[0], 1) + ", over 590");
                int codes = 0;
                juce::StringArray widths;
                for (const auto& c : chain.chips)
                    if (c.row == 0)
                    {
                        // 0.11.0 (WP34 bundle 3): no chip by its code any more; a code here is a fault
                        codes += c.shown == c.block.code ? 1 : 0;
                        expect(c.block.code.isEmpty() || c.shown != c.block.code, juce::String(c.card) + " shown by its code " + c.shown);
                        widths.add(c.shown + " " + juce::String(c.area.getWidth(), 0));
                    }
                for (const auto* card : { "A.G2", "A.G3" })
                    if (const auto* join = fixesJoinBefore(chain, card))
                        widths.add("[" + join->text + " " + juce::String(join->area.getWidth(), 0) + "]");
                logMessage(type + " " + mode + ": line A ends at " + juce::String(chain.ends[0], 1) + " of 590, " + juce::String(codes)
                           + " chips by their codes; " + widths.joinIntoString(", "));
                if (chain.ends[0] > widestLine)
                {
                    widestLine = chain.ends[0];
                    widestCase = type + " " + mode;
                }
            }
        }
        logMessage("the fullest crowded line A: " + juce::String(widestLine, 1) + " of 590 (" + widestCase + ")");

        beginTest("Crowded, Off: \"+\", 10 wide");
        fixesPut(synth, 0, 0, 1, "VA");
        fixesPut(synth, 0, 0, 2, "VA");
        fixesChoose(synth, "pA.g2.combine", "Off");
        fixesChoose(synth, "pA.g3.combine", "Off");
        panel.frameNow();
        {
            const auto* join = fixesJoinBefore(strip.chainShown(), "A.G2");
            expect(join != nullptr && join->text == "+", "Off reads \"+\"");
            if (join != nullptr)
                expectWithinAbsoluteError(join->area.getWidth(), crowdedPlusWidth, 0.5f, "the crowded \"+\" 10 wide");
        }
    }
};

static LayoutChainCrowdedTests layoutChainCrowdedTests;

class LayoutTabRowBoxTests final : public juce::UnitTest
{
public:
    LayoutTabRowBoxTests() : juce::UnitTest("Layout (0.11.0 b2): the tab row's Layer B box, nothing cut at the longest values", "Interface") {}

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
        auto& editor = board.editor();
        fixesTypical(synth);
        panel.frameNow();
        const auto part = pv::Part::a;
        const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));

        // Balance, Detune and Spread at the value whose text is longest
        for (const auto* name : { "tab.balance", "tab.detune", "tab.spread" })
            if (auto* control = dynamic_cast<coolsynth::controls::SettingControl*>(map.find(name)))
                if (auto* p = control->parameter())
                {
                    float best = 0.0f;
                    int longest = -1;
                    for (int i = 0; i <= 200; ++i)
                    {
                        const float v = static_cast<float>(i) / 200.0f;
                        if (const int n = p->getText(v, 1024).length(); n > longest)
                        {
                            longest = n;
                            best = v;
                        }
                    }
                    p->setValueNotifyingHost(best);
                    logMessage(juce::String(name) + " at its longest: " + p->getCurrentValueAsText());
                }

        // the box's texts and every text of the row, checked at one setting of the longest values. 0.12.0 (WP38): Mode,
        // Voices, Glide and Bend left the row, so the box is wider and its chain fits whole beside the name (D522's rule:
        // shown where it fits, never cut); was "name | Edit" only in q5's box of 112
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        const auto check = [&](const juce::String& when, const juce::String& otherName, const juce::String& otherChain)
        {
            panel.frameNow();
            const auto box = fixesAreaOf(board, "tab.other").toFloat();
            expect(! box.isEmpty(), when + ": the box shown");
            const auto drawn = fixesDrawnUnder(board, editor);
            std::vector<FixesDrawn> inBox;
            for (const auto& d : drawn)
            {
                if (d.kind != "text")
                    continue;
                expect(! d.text.contains(ellipsis) && ! d.text.contains("..."), when + ": \"" + d.text + "\" cut");
                if (d.by == &editor)
                {
                    if (box.contains(d.area.getCentre()))
                    {
                        inBox.push_back(d);
                        expect(fixesInside(d.area, box), when + ": \"" + d.text + "\" inside the box: " + d.area.toString() + " in " + box.toString());
                    }
                }
                else
                {
                    const auto room = board.getLocalArea(d.by, d.by->getLocalBounds()).toFloat();
                    expect(fixesInside(d.area, room), when + ": \"" + d.text + "\" inside its part: " + d.area.toString() + " in " + room.toString());
                }
            }
            std::sort(inBox.begin(), inBox.end(), [](const auto& a, const auto& b) { return a.area.getX() < b.area.getX(); });
            juce::StringArray words;
            for (const auto& d : inBox)
                words.add(d.text);
            expectEquals(words.joinIntoString(" | "), otherName + " | " + otherChain + " | Edit", when + ": the box shows its layer's name, its chain and Edit (0.12.0, WP38: the box wider)");
        };
        // fixesTypical's chains: A two VAs into a Ladder, B a VA into an SVF
        const auto chainA = "VA" + arrow + "VA" + arrow + "Ladder" + arrow + "Amp", chainB = "VA" + arrow + "SVF" + arrow + "Amp";

        for (const auto* mode : { "Legato", "Unison" })
            for (const bool longGlide : { false, true })
            {
                fixesChoose(synth, pv::playParameterId(part, "mode"), mode);
                fixesSetTo(synth, pv::playParameterId(part, "voices"), 16.0f);
                fixesSetTo(synth, pv::playParameterId(part, "bendRange"), 24.0f);
                if (longGlide)
                    fixesSetNormalised(synth, pv::voiceParameterId(part, "glide"), 1.0f);
                else
                    fixesSetTo(synth, pv::voiceParameterId(part, "glide"), 999.0f);
                expectEquals(fixesTextOf(synth, pv::playParameterId(part, "mode")), juce::String(mode), "Mode set");
                const auto when = juce::String(mode) + ", Voices " + fixesTextOf(synth, pv::playParameterId(part, "voices")) + ", Glide " + fixesTextOf(synth, pv::voiceParameterId(part, "glide")) + ", Bend "
                                  + fixesTextOf(synth, pv::playParameterId(part, "bendRange"));
                beginTest("The longest values: " + when);
                check(when, "Layer B", chainB);
            }

        beginTest("Layer B's tab: the box names Layer A");
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        check("layer B in view", "Layer A", chainA);
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();

        beginTest("tab.other keeps its hint and read_screen line with the chain, and its click");
        if (auto* other = map.find("tab.other"))
        {
            expect(other->getHelpText().startsWith("Layer B: VA") && other->getHelpText().contains("Amp"), "the hint keeps the chain: " + other->getHelpText());
        }
        expect(fixesLineOf(map, "tab.other").contains("Layer B") && fixesLineOf(map, "tab.other").contains("VA"), fixesLineOf(map, "tab.other"));
        expect(panel.describeForMcp(true).contains("the other layer's box: Layer B, VA"), "read_screen's editor line keeps the chain");
        expect(panel.clickForMcp("tab.other").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(synth.getViewState().tab, 1, "its click shows layer B");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();

        beginTest("An empty layer B: nothing cut, the box's words inside it");
        fixesLayerOf(synth, 1, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        panel.frameNow();
        {
            const auto box = fixesAreaOf(board, "tab.other").toFloat();
            juce::StringArray words;
            for (const auto& d : fixesDrawnUnder(board, editor))
                if (d.kind == "text" && d.by == &editor && box.contains(d.area.getCentre()))
                {
                    words.add(d.text);
                    expect(! d.text.contains(ellipsis), "\"" + d.text + "\" cut");
                    expect(fixesInside(d.area, box), "\"" + d.text + "\" inside the box");
                }
            expect(words.contains("Layer B"), "the box names Layer B: " + words.joinIntoString(", "));
            logMessage("an empty layer B's box: " + words.joinIntoString(" | "));
        }
    }
};

static LayoutTabRowBoxTests layoutTabRowBoxTests;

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
            expect(panel.describeForMcp(true).containsIgnoreCase(env == 1 ? "Amp env: Amp EG" : "Envelope: EG"), "the env line");
            {
                const auto screenText = panel.describeForMcp(true);
                const auto envLine = screenText.fromFirstOccurrenceOf(env == 1 ? "Amp env: " : "Envelope: ", false, false).upToFirstOccurrenceOf("\n", false, false);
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
    LayoutChainFixesSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 b2): the chain's words, the tab row, the envelope screens", "CoolSynth") {}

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
        auto& map = board.map();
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

            // the chain at full size: VA, VA Sync, VA Ring into a Ladder; B a VA; the master's Delay
            fixesThreeVAs(synth);
            fixesLayerOf(synth, 1, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
            fixesMasterOf(synth, { "Delay", "", "", "", "", "" });
            fixesChoose(synth, "pA.g2.combine", "Sync");
            fixesChoose(synth, "pA.g3.combine", "Ring");
            shoot("chain-modes");
            logMessage("chain-modes" + theme + ": " + (board.playStrip().chainShown().crowded ? "crowded" : "full size"));

            // crowded: the fullest sound, G2 Sync and G3 Ring
            {
                const auto g1 = fixesWidestType(synth, 0, 0), filter = fixesWidestType(synth, 1, 0), effect = fixesWidestType(synth, 3, 0),
                           master = fixesWidestType(synth, 3, 6);
                fixesLayerOf(synth, 0, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
                fixesLayerOf(synth, 1, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
                fixesMasterOf(synth, { master, master, master, master, master, master });
                fixesChoose(synth, "pA.g2.combine", "Sync");
                fixesChoose(synth, "pA.g3.combine", "Ring");
                shoot("chain-modes-crowded");
            }

            // the tab row at its longest: Legato, 16, 999 ms, 24, Balance, Detune and Spread at their longest texts
            synth.setCurrentProgram(juce::jmax(0, fixesSoundNamed("Supersaw")));
            fixesTypical(synth);
            fixesChoose(synth, pv::playParameterId(part, "mode"), "Legato");
            fixesSetTo(synth, pv::playParameterId(part, "voices"), 16.0f);
            fixesSetTo(synth, pv::voiceParameterId(part, "glide"), 999.0f);
            fixesSetTo(synth, pv::playParameterId(part, "bendRange"), 24.0f);
            for (const auto* name : { "tab.balance", "tab.detune", "tab.spread" })
                if (auto* control = dynamic_cast<coolsynth::controls::SettingControl*>(map.find(name)))
                    if (auto* p = control->parameter())
                    {
                        float best = 0.0f;
                        int longest = -1;
                        for (int i = 0; i <= 200; ++i)
                            if (const int n = p->getText(static_cast<float>(i) / 200.0f, 1024).length(); n > longest)
                            {
                                longest = n;
                                best = static_cast<float>(i) / 200.0f;
                            }
                        p->setValueNotifyingHost(best);
                    }
            shoot("tabrow-longest");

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
