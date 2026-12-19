// 0.11.0, bundle 3 (WP34; D520 to D523): what bundle 2 left. One rule for which combine modes a source type has and
// when its mode acts on the slot before (the block's word and Amount, the idle rules and the chain all read it: the
// block's word goes pale exactly where the chain reads "+"); the combine block's Amount marks drawn whole (WP36: its
// rest dot and span, were two rings past the block's 44), without its hit area growing over the cards beside it; the modulator row's values (LFO 1's Shape
// "Smooth Random") never cut; and the whole panel's pictures with every bundle's parts in. Read through the map, the
// MCP's calls, the chain as laid out, the kit's list of drawn parts and the board's pixels, so these fail at run time
// before the parts are built. Groups "Layout (0.11.0 b3): ...", the pictures "PanelSnapshot (0.11.0 b3): ...". The
// processors and editors live on the heap (MSVC Debug frames).
//
// What the engine does, read in external/coolsynth-engine (Voice.cpp hands a generator the previous slot's link only
// while its Combine is not Off; an empty or switched-off slot plays the off module, whose link is empty): Sync uses the
// link's wrap track, which only VA, Chip, FM2, FM4 and Wavetable hand on; FM is skipped at Amount 0 (useFm needs an
// amount above 0); only the first Grain on Live gets the voice's recording.

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

namespace
{
    namespace lo
    {
        using coolsynth::controls::Knob;
        using coolsynth::panel::PlayStrip;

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

        /** The editor on Supersaw, the lid open on layer A's tab, the Pinned strip hidden; no panel: null. */
        Opened openLid()
        {
            Opened o;
            o.synth = std::make_unique<SynthAudioProcessor>();
            o.synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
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

        juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& part)
        {
            for (const auto& e : map.all())
                if (e.name == part)
                    return e.valueText ? e.valueText() : juce::String();
            return {};
        }

        bool shownOn(const juce::Component* c, const juce::Component* top)
        {
            for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return c != nullptr;
        }

        juce::Rectangle<int> areaOf(coolsynth::panel::Board& board, const juce::String& part)
        {
            auto* c = board.map().find(part);
            return shownOn(c, &board) ? board.getLocalArea(c, c->getLocalBounds()) : juce::Rectangle<int>();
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

        /** WP29's typical sound: A two VAs, a Ladder, LoFi and Reverb; B a VA, an SVF, Chorus; the master's Delay and Reverb. */
        void typical(SynthAudioProcessor& synth)
        {
            layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
            layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
            masterOf(synth, { "Delay", "Reverb", "", "", "", "" });
        }

        /** WP34's worst case: three sources, three filters, twelve effects. */
        void worst(SynthAudioProcessor& synth)
        {
            layerOf(synth, 0, { "Wavetable", "VA", "Sample" }, { "Ladder", "Drive", "Comb" }, { "LoFi", "Chorus", "Phaser", "Compressor", "EQ", "Drive" });
            masterOf(synth, { "Delay", "Reverb", "Room", "Pump", "Grain", "Stutter" });
        }

        /** A small sound for the combine sweeps: layer A's three sources into a Ladder; layer B and the master empty. */
        void sourcesOnly(SynthAudioProcessor& synth, const juce::String& g1, const juce::String& g2, const juce::String& g3)
        {
            layerOf(synth, 0, { g1, g2, g3 }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
            layerOf(synth, 1, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
            masterOf(synth, { "", "", "", "", "", "" });
        }

        /** A slot's type names (layer A's), Off left out. */
        juce::StringArray typesOf(SynthAudioProcessor& synth, int section, int slot)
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

        juce::String combineId(int g) { return "pA.g" + juce::String(g) + ".combine"; }
        juce::String amountId(int g) { return "pA.g" + juce::String(g) + ".amount"; }

        juce::String modeOf(SynthAudioProcessor& synth, int g)
        {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(combineId(g))))
                return c->getCurrentChoiceName();
            return "(no parameter)";
        }

        /** Sets layer A's G`g` mode as the DAW would (not through the block). */
        void setMode(SynthAudioProcessor& synth, int g, const juce::String& mode)
        {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(combineId(g))))
                c->setValueNotifyingHost(c->convertTo0to1(static_cast<float>(juce::jmax(0, c->choices.indexOf(mode)))));
        }

        void setAmount(SynthAudioProcessor& synth, int g, float amount)
        {
            if (auto* p = synth.getValueTreeState().getParameter(amountId(g)))
                p->setValueNotifyingHost(p->convertTo0to1(amount));
        }

        /** Layer A's G`g` switched on or off. */
        void setOn(SynthAudioProcessor& synth, int g, bool on)
        {
            if (auto* p = synth.getValueTreeState().getParameter("pA.g" + juce::String(g) + ".on"))
                p->setValueNotifyingHost(on ? 1.0f : 0.0f);
        }

        const juce::StringArray& allModes()
        {
            static const juce::StringArray modes { "Off", "Sync", "Ring", "FM", "AM", "Live" };
            return modes;
        }

        /** WP34's modes a type uses, never Off (as the engine's generators: VA and Chip take Sync and FM, FM2, FM4 and
            Wavetable FM, Grain Live, every type Ring and AM). */
        juce::StringArray modesFor(const juce::String& type)
        {
            if (type == "VA" || type == "Chip")
                return { "Sync", "Ring", "FM", "AM" };
            if (type == "FM2" || type == "FM4" || type == "Wavetable")
                return { "Ring", "FM", "AM" };
            if (type == "Grain")
                return { "Ring", "AM", "Live" };
            return { "Ring", "AM" };
        }

        /** The types whose link carries a wrap track a Sync follows (the engine's link(): VA, Chip, FM2, FM4, Wavetable). */
        bool handsOnWraps(const juce::String& type)
        {
            return type == "VA" || type == "Chip" || type == "FM2" || type == "FM4" || type == "Wavetable";
        }

        /** Whether the engine does something with `mode` in a slot of type `self` after a playing `before`, at `amount`
            (0 to 1): Off and a mode the type lacks never; Sync only after a wrap track; FM only above Amount 0. */
        bool engineActs(const juce::String& self, const juce::String& before, const juce::String& mode, float amount)
        {
            if (mode == "Off" || ! modesFor(self).contains(mode))
                return false;
            if (mode == "Sync")
                return handsOnWraps(before);
            if (mode == "FM")
                return amount > 0.0f;
            return true;
        }

        /** The chip on the chain shown for a card ("A.G2"), or null. */
        const PlayStrip::Chip* chipOf(const PlayStrip::Chain& chain, const juce::String& card)
        {
            for (const auto& c : chain.chips)
                if (c.card == card)
                    return &c;
            return nullptr;
        }

        /** The word of the join right before a source's chip ("+", "Sync"): the join that names the card, else the one
            ending where the chip starts on its row; empty when there is none (the first chip of its row). */
        juce::String joinBefore(const PlayStrip::Chain& chain, const juce::String& card)
        {
            for (const auto& j : chain.joins)
                if (j.card == card)
                    return j.text;
            if (const auto* chip = chipOf(chain, card))
                for (const auto& j : chain.joins)
                    if (std::abs(j.area.getRight() - chip->area.getX()) < 0.5f && std::abs(j.area.getY() - chip->area.getY()) < 0.5f)
                        return j.text;
            return {};
        }

        /** The block's word as read_screen gives it: pale or not (".mode"'s line, "(pale)"). */
        bool wordPale(coolsynth::panel::UiMap& map, int g)
        {
            return lineOf(map, "card.A.G" + juce::String(g) + ".combine.mode").contains("(pale)");
        }

        juce::String wordHint(coolsynth::panel::UiMap& map, int g)
        {
            auto* c = map.find("card.A.G" + juce::String(g) + ".combine.mode");
            return c != nullptr ? c->getHelpText() : juce::String("(no word)");
        }

        Knob* amountKnob(coolsynth::panel::UiMap& map, int g)
        {
            return dynamic_cast<Knob*>(map.find("card.A.G" + juce::String(g) + ".combine.amount"));
        }

        /** One part drawn on the board: its kind, its area in the board, what shows of the component that drew it (its
            bounds cut by every parent's, in the board) and that component. */
        struct Drawn
        {
            juce::String kind, text;
            juce::Rectangle<float> area, shows;
            const juce::Component* by = nullptr;
        };

        /** Every part the kit or the panel draws on the board, each component painted alone (a section's still part, any
            other's paint, and every one's paint over its children), as PanelAlignmentTests lists them. */
        std::vector<Drawn> drawnOn(coolsynth::panel::Board& board)
        {
            std::vector<Drawn> out;
            std::vector<coolsynth::kit::DrawnPart> list;
            juce::Image image(juce::Image::ARGB, juce::jmax(1, board.getWidth()), juce::jmax(1, board.getHeight()), true, juce::SoftwareImageType());
            std::function<void(juce::Component&)> visit = [&](juce::Component& c)
            {
                if (! c.isVisible())
                    return;
                const auto at = board.getLocalPoint(&c, juce::Point<int>()).toFloat();
                auto shows = board.getLocalBounds().toFloat();
                // JUCE clips a component's paint to its bounds, and its children's to theirs, unless it paints unclipped
                for (const juce::Component* up = &c; up != nullptr && up != &board; up = up->getParentComponent())
                    if (! up->isPaintingUnclipped())
                        shows = shows.getIntersection(board.getLocalArea(up, up->getLocalBounds()).toFloat());
                list.clear();
                coolsynth::kit::listDrawnParts(&list);
                {
                    juce::Graphics g(image);
                    if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                        s->paintStill(g);
                    else
                        c.paint(g);
                    c.paintOverChildren(g);
                }
                coolsynth::kit::listDrawnParts(nullptr);
                for (const auto& p : list)
                    out.push_back({ p.kind, p.text, p.area + at, shows, &c });
                for (auto* child : c.getChildren())
                    visit(*child);
            };
            visit(board);
            return out;
        }

        /** The pixels of a board area that differ between two snapshots. */
        int pixelsApart(const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area)
        {
            int apart = 0;
            area = area.getIntersection(a.getBounds()).getIntersection(b.getBounds());
            for (int y = area.getY(); y < area.getBottom(); ++y)
                for (int x = area.getX(); x < area.getRight(); ++x)
                    if (a.getPixelAt(x, y) != b.getPixelAt(x, y))
                        ++apart;
            return apart;
        }

        juce::Image shot(PanelEditor& panel)
        {
            panel.frameNow();
            auto& board = panel.board();
            return board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        }

        /** True when a press at `p` on the board reaches `part` (it or a component inside it). */
        bool reaches(coolsynth::panel::Board& board, juce::Point<int> p, const juce::Component* part)
        {
            auto* hit = board.getComponentAt(p);
            return part != nullptr && hit != nullptr && (hit == part || part->isParentOf(hit));
        }

        juce::String nameOfHit(coolsynth::panel::Board& board, juce::Point<int> p)
        {
            auto* hit = board.getComponentAt(p);
            if (hit == nullptr)
                return "nothing";
            for (const auto& e : board.map().all())
                if (board.map().find(e.name) == hit)
                    return e.name;
            return hit->getTitle().isNotEmpty() ? hit->getTitle() : juce::String("(unnamed) ") + board.getLocalArea(hit, hit->getLocalBounds()).toString();
        }
    }
}

class LayoutLeftoversCombineRuleTests final : public juce::UnitTest
{
public:
    LayoutLeftoversCombineRuleTests() : juce::UnitTest("Layout (0.11.0 b3): one combine rule for the block, the idle rules and the chain", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = lo::openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& strip = board.playStrip();
        auto& rack = board.rack();

        beginTest("VA 2 on Sync after a Noise: the chain reads \"+\", the block's word and Amount pale, the hint says why");
        lo::sourcesOnly(synth, "Noise", "VA", "");
        lo::setOn(synth, 1, true);
        lo::setMode(synth, 2, "Sync");
        lo::setAmount(synth, 2, 0.5f);
        panel.frameNow();
        expect(! lo::areaOf(board, "card.A.G2.combine").isEmpty(), "the block shows");
        expectEquals(lo::joinBefore(strip.chainShown(), "A.G2"), juce::String("+"), "the chain: Sync takes nothing from a Noise");
        expect(lo::wordPale(map, 2), "the word pale: " + lo::lineOf(map, "card.A.G2.combine.mode"));
        {
            const auto hint = lo::wordHint(map, 2);
            logMessage("the word's hint: " + hint);
            expect(hint.contains("idle: ") && hint.contains("Sync"), "the hint says why, \"idle: Sync needs ...\": " + hint);
            expect(! hint.contains("has no Sync"), "a VA has Sync: the reason is the source before, " + hint);
        }
        if (auto* k = lo::amountKnob(map, 2))
            expect(k->idle(), "Amount pale");
        else
            expect(false, "no Amount knob");
        expect(lo::lineOf(map, "card.A.G2.combine").contains("idle"), "read_screen says it: " + lo::lineOf(map, "card.A.G2.combine"));
        expect(rack.row(0).says().contains("[Sync"), rack.row(0).says());

        beginTest("VA 2 on Sync after a VA: the chain reads Sync, the word lit, no idle words on it");
        lo::put(synth, 0, 0, 0, "VA");
        lo::setMode(synth, 2, "Sync");
        panel.frameNow();
        // 0.25.0 (D604): the bridge letters the designer's word, Sync as "Syn"
        expectEquals(lo::joinBefore(strip.chainShown(), "A.G2"), coolsynth::panel::PlayStrip::bridgeWordOf("Sync"), "the chain");
        expectEquals(coolsynth::panel::PlayStrip::bridgeWordOf("Sync"), juce::String("Syn"), "the bridge's word for Sync");
        expect(! lo::wordPale(map, 2), "the word lit: " + lo::lineOf(map, "card.A.G2.combine.mode"));
        expect(! lo::wordHint(map, 2).contains("idle:"), lo::wordHint(map, 2));
        if (auto* k = lo::amountKnob(map, 2))
            expectEquals(k->idleReason(), juce::String("Sync takes no amount"), "Amount pale for its own reason");

        beginTest("Every pair of source types, every mode, Amount 50 %: the word pale exactly where the chain reads \"+\", as the engine");
        {
            const auto befores = lo::typesOf(synth, 0, 0), afters = lo::typesOf(synth, 0, 1);
            const auto started = juce::Time::getMillisecondCounterHiRes();
            int cases = 0, wrong = 0;
            for (const auto& before : befores)
            {
                juce::StringArray mismatches;
                for (const auto& after : afters)
                {
                    lo::sourcesOnly(synth, before, after, "");
                    lo::setOn(synth, 1, true);
                    lo::setOn(synth, 2, true);
                    lo::setAmount(synth, 2, 0.5f);
                    for (const auto& mode : lo::allModes())
                    {
                        lo::setMode(synth, 2, mode);
                        panel.frameNow();
                        ++cases;
                        const auto chain = lo::joinBefore(strip.chainShown(), "A.G2");
                        const bool pale = lo::wordPale(map, 2);
                        const auto hint = lo::wordHint(map, 2);
                        auto* k = lo::amountKnob(map, 2);
                        const bool acts = lo::engineActs(after, before, mode, 0.5f);
                        juce::StringArray says;
                        if (chain != (acts ? coolsynth::panel::PlayStrip::bridgeWordOf(mode) : juce::String("+"))) // 0.25.0: the bridge's word
                            says.add("the chain reads \"" + chain + "\"");
                        if (pale == acts)
                            says.add(pale ? "the word pale" : "the word lit");
                        if (pale && mode != "Off" && ! hint.contains("idle:"))
                            says.add("no idle words in the hint (" + hint + ")");
                        if (! pale && hint.contains("idle:"))
                            says.add("idle words on a lit word (" + hint + ")");
                        if (k == nullptr)
                            says.add("no Amount knob");
                        else if (k->idle() != (! acts || mode == "Sync" || mode == "Live"))
                            says.add(k->idle() ? "Amount pale (" + k->idleReason() + ")" : juce::String("Amount live"));
                        if (! says.isEmpty())
                        {
                            ++wrong;
                            mismatches.add(after + " on " + mode + " (" + (acts ? "acts" : "does nothing") + "): " + says.joinIntoString(", "));
                        }
                    }
                }
                expect(mismatches.isEmpty(), "after a " + before + ": " + mismatches.joinIntoString("; "));
            }
            logMessage(juce::String(cases) + " cases (" + juce::String(befores.size()) + " types before, " + juce::String(afters.size())
                       + " after, 6 modes), " + juce::String(wrong) + " apart, in " + juce::String((juce::Time::getMillisecondCounterHiRes() - started) / 1000.0, 1) + " s");
        }

        beginTest("FM at Amount 0: the engine skips it; the chain \"+\", the word pale with its reason; Amount 50 % brings it back");
        {
            juce::StringArray mismatches;
            for (const auto& after : { "VA", "Chip", "FM2", "FM4", "Wavetable" })
            {
                lo::sourcesOnly(synth, "VA", after, "");
                lo::setOn(synth, 1, true);
                lo::setOn(synth, 2, true);
                lo::setMode(synth, 2, "FM");
                lo::setAmount(synth, 2, 0.0f);
                panel.frameNow();
                const auto chain = lo::joinBefore(strip.chainShown(), "A.G2");
                if (chain != "+")
                    mismatches.add(juce::String(after) + " at 0: the chain reads " + chain);
                if (! lo::wordPale(map, 2))
                    mismatches.add(juce::String(after) + " at 0: the word lit");
                if (! lo::wordHint(map, 2).contains("idle:"))
                    mismatches.add(juce::String(after) + " at 0: no idle words, " + lo::wordHint(map, 2));
                if (auto* k = lo::amountKnob(map, 2); k != nullptr && k->idle())
                    mismatches.add(juce::String(after) + " at 0: Amount pale (" + k->idleReason() + "), but Amount is what wakes it");
                logMessage(juce::String(after) + " on FM at Amount 0, the word's hint: " + lo::wordHint(map, 2));
                lo::setAmount(synth, 2, 0.5f);
                panel.frameNow();
                if (lo::joinBefore(strip.chainShown(), "A.G2") != coolsynth::panel::PlayStrip::bridgeWordOf("FM"))
                    mismatches.add(juce::String(after) + " at 50 %: the chain reads " + lo::joinBefore(strip.chainShown(), "A.G2"));
                if (lo::wordPale(map, 2))
                    mismatches.add(juce::String(after) + " at 50 %: the word pale");
            }
            expect(mismatches.isEmpty(), mismatches.joinIntoString("; "));
        }

        beginTest("Ring and AM at Amount 0 (logged): the block and the chain agree");
        {
            juce::StringArray seen;
            for (const auto* mode : { "Ring", "AM" })
            {
                lo::sourcesOnly(synth, "VA", "VA", "");
                lo::setMode(synth, 2, mode);
                lo::setAmount(synth, 2, 0.0f);
                panel.frameNow();
                const auto chain = lo::joinBefore(strip.chainShown(), "A.G2");
                const bool pale = lo::wordPale(map, 2);
                expect((chain == "+") == pale, juce::String(mode) + " at 0: the chain \"" + chain + "\", the word " + (pale ? "pale" : "lit"));
                seen.add(juce::String(mode) + " at 0: the chain \"" + chain + "\", the word " + (pale ? "pale" : "lit"));
            }
            logMessage(seen.joinIntoString("; "));
            lo::setAmount(synth, 2, 0.5f);
        }

        beginTest("The slot before switched off: the chain \"+\" (or no join), the word pale for every type and mode");
        {
            juce::StringArray mismatches, amountsLive;
            for (const auto& after : lo::typesOf(synth, 0, 2))
            {
                // G2 off between a VA in G1 and the type in G3: G3 combines with nothing
                lo::sourcesOnly(synth, "VA", "VA", after);
                lo::setOn(synth, 1, true);
                lo::setOn(synth, 2, false);
                lo::setOn(synth, 3, true);
                lo::setAmount(synth, 3, 0.5f);
                for (const auto& mode : lo::allModes())
                {
                    lo::setMode(synth, 3, mode);
                    panel.frameNow();
                    const auto chain = lo::joinBefore(strip.chainShown(), "A.G3");
                    const auto hint = lo::wordHint(map, 3);
                    if (lo::areaOf(board, "card.A.G3.combine").isEmpty())
                        mismatches.add(after + " on " + mode + ": no block before G3 (G2 off is still a card)");
                    if (chain.isNotEmpty() && chain != "+")
                        mismatches.add(after + " on " + mode + ": the chain reads " + chain);
                    if (! lo::wordPale(map, 3))
                        mismatches.add(after + " on " + mode + ": the word lit");
                    if (mode != "Off" && ! hint.contains("idle:"))
                        mismatches.add(after + " on " + mode + ": no idle words, " + hint);
                    if (auto* k = lo::amountKnob(map, 3))
                    {
                        // the engine's VA alone lowers its own level by Ring's and AM's Amount with nothing before it:
                        // there Amount stays live (the lead's call, phase 2), everywhere else it is pale
                        const bool levelOnly = after == "VA" && (mode == "Ring" || mode == "AM");
                        if (levelOnly && k->idle())
                            mismatches.add(after + " on " + mode + ": Amount pale (" + k->idleReason() + "), but it still sets the VA's level");
                        else if (! levelOnly && ! k->idle())
                            mismatches.add(after + " on " + mode + ": Amount live");
                        if (levelOnly)
                            amountsLive.add(after + " on " + mode + ": " + hint);
                    }
                }
            }
            expect(mismatches.isEmpty(), "G2 off: " + mismatches.joinIntoString("; "));
            logMessage("G2 off, Amount live (the engine's VA scales its level by Amount with no signal before it): "
                       + (amountsLive.isEmpty() ? juce::String("none") : amountsLive.joinIntoString("; ")));

            // G1 off before G2: G2 is the first chip of its row; no join, or "+"
            mismatches.clear();
            lo::sourcesOnly(synth, "VA", "VA", "");
            lo::setOn(synth, 2, true);
            lo::setOn(synth, 3, true);
            lo::setOn(synth, 1, false);
            for (const auto& mode : lo::allModes())
            {
                lo::setMode(synth, 2, mode);
                panel.frameNow();
                const auto chain = lo::joinBefore(strip.chainShown(), "A.G2");
                if (chain.isNotEmpty() && chain != "+")
                    mismatches.add("G1 off, VA 2 on " + mode + ": the chain reads " + chain);
                if (! lo::areaOf(board, "card.A.G2.combine").isEmpty() && ! lo::wordPale(map, 2))
                    mismatches.add("G1 off, VA 2 on " + mode + ": the word lit");
            }
            expect(mismatches.isEmpty(), mismatches.joinIntoString("; "));
            lo::setOn(synth, 1, true);
        }

        beginTest("Two Grains on Live: only the first plays the slot before; G3's chain \"+\", its word pale and why");
        lo::sourcesOnly(synth, "VA", "Grain", "Grain");
        lo::setOn(synth, 1, true);
        lo::setOn(synth, 2, true);
        lo::setOn(synth, 3, true);
        lo::setMode(synth, 2, "Live");
        lo::setMode(synth, 3, "Live");
        panel.frameNow();
        expectEquals(lo::joinBefore(strip.chainShown(), "A.G2"), coolsynth::panel::PlayStrip::bridgeWordOf("Live"), "G2 plays the VA live");
        expectEquals(lo::joinBefore(strip.chainShown(), "A.G3"), juce::String("+"), "G3's Live gets no recording");
        expect(lo::wordPale(map, 3), "G3's word pale: " + lo::lineOf(map, "card.A.G3.combine.mode"));
        expect(lo::wordHint(map, 3).contains("idle:"), "G3's hint says why: " + lo::wordHint(map, 3));
        expect(! lo::wordPale(map, 2), "G2's word lit");
        expectEquals(lo::modeOf(synth, 3), juce::String("Live"), "G3's stored mode stays");
    }
};

static LayoutLeftoversCombineRuleTests layoutLeftoversCombineRuleTests;

class LayoutLeftoversAmountRingTests final : public juce::UnitTest
{
public:
    LayoutLeftoversAmountRingTests() : juce::UnitTest("Layout (0.11.0 b3): the combine block's Amount, its rest dot and span drawn whole (WP36)", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = lo::openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();

        beginTest("The typical sound, G2 on Ring at 50 %; a picture unmodulated, then LFO 1 and LFO 2 on Amount, its rest dot and its span shown");
        lo::typical(synth);
        lo::setOn(synth, 1, true);
        lo::setOn(synth, 2, true);
        lo::setMode(synth, 2, "Ring");
        lo::setAmount(synth, 2, 0.5f);
        const auto bare = lo::shot(panel);
        auto& routings = board.rack().routings();
        namespace sv3 = coolsynth::synth::v3;
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo1), lo::amountId(2), 1.0f) >= 0, "LFO 1 on Amount");
        expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo2), lo::amountId(2), 0.9f) >= 0, "LFO 2 on Amount");
        auto* amount = lo::amountKnob(map, 2);
        // WP36 (D535): one ring; the modulations show as the rest dot under it and, pointed at, the span of their reach
        // (was: two rings 3 apart, past the block's 44, named .ring.1 and .ring.2)
        panel.frameNow();
        if (amount != nullptr)
            amount->setHovered(true);
        const auto ringed = lo::shot(panel);
        expect(lo::shownOn(map.find("card.A.G2.combine.amount.mod"), &board), "the rest dot named");
        expect(map.find("card.A.G2.combine.amount.ring.1") == nullptr && map.find("card.A.G2.combine.amount.ring.2") == nullptr, "no rings named (WP36)");

        const auto g1 = lo::areaOf(board, "card.A.G1"), g2 = lo::areaOf(board, "card.A.G2"), block = lo::areaOf(board, "card.A.G2.combine");
        expect(! g1.isEmpty() && ! g2.isEmpty() && ! block.isEmpty() && amount != nullptr, "VA 1, the block, Amount and VA 2 shown");
        if (g1.isEmpty() || g2.isEmpty() || block.isEmpty() || amount == nullptr)
            return;
        expectEquals(block.getWidth(), 60, "the block 60 wide (WP40, the designer's tile)");
        expectEquals(block.getX(), g1.getRight() + 6, "6 after VA 1");
        expectEquals(g2.getX(), block.getRight() + 6, "VA 2 6 after it");
        const auto middle = board.getLocalPoint(amount, amount->centre());
        logMessage("VA 1 " + g1.toString() + ", the block " + block.toString() + ", VA 2 " + g2.toString() + ", Amount's middle " + middle.toString()
                   + ", Amount's component " + board.getLocalArea(amount, amount->getLocalBounds()).toString());

        beginTest("The rest dot and the span drawn whole: inside what shows of the component that drew them; past the block by at most 4");
        {
            const auto geo = coolsynth::kit::knobGeometry(amount->look());
            int dots = 0, spans = 0;
            juce::StringArray said;
            const auto whole = [&](const juce::String& what, juce::Rectangle<float> outer, juce::Rectangle<float> shows)
            {
                said.add(what + ": " + outer.toString() + " in " + shows.toString());
                expect(shows.expanded(0.5f).contains(outer), what + " drawn whole, not cut by its component or a parent: " + outer.toString() + " shows only " + shows.toString());
                expect(outer.getX() >= static_cast<float>(block.getX()) - 4.0f && outer.getRight() <= static_cast<float>(block.getRight()) + 4.0f,
                       what + " past the block's 44 by up to 4: " + outer.toString() + " for " + block.toString());
                expect(outer.getY() >= static_cast<float>(block.getY()) && outer.getBottom() <= static_cast<float>(block.getBottom()), what + " inside the block's height: " + outer.toString());
                expect(outer.getX() >= static_cast<float>(g1.getRight()) - 0.5f && outer.getRight() <= static_cast<float>(g2.getX()) + 0.5f,
                       what + " off VA 1 and VA 2: " + outer.toString());
            };
            for (const auto& d : lo::drawnOn(board))
            {
                if (d.kind == "rest dot" && d.by == amount)
                {
                    ++dots;
                    whole("the rest dot", d.area, d.shows);
                }
                else if (d.kind == "span" && d.by == amount && d.area.getCentre().getDistanceFrom(middle) <= 1.5f)
                {
                    ++spans;
                    // noted on its middle line; its band reaches the ring's outer edge
                    whole("the span", juce::Rectangle<float>(2.0f * geo.outer, 2.0f * geo.outer).withCentre(d.area.getCentre()), d.shows);
                }
            }
            expectEquals(dots, 1, "the rest dot drawn on Amount");
            expectEquals(spans, 1, "the span of its reach drawn on Amount, pointed at");
            logMessage(said.joinIntoString("; "));
        }

        beginTest("The pixels: the cards beside the block untouched by the rest dot and the span");
        {
            // WP36: nothing reaches into the gaps beside the block any more (the old second ring did), so the check that
            // the rings showed there is gone; the cards' edges stay untouched
            const int cy = juce::roundToInt(middle.y);
            const int onG1 = lo::pixelsApart(bare, ringed, { g1.getRight() - 6, cy - 6, 6, 13 });
            const int onG2 = lo::pixelsApart(bare, ringed, { g2.getX(), cy - 6, 6, 13 });
            expectEquals(onG1, 0, "VA 1's edge unchanged by the marks");
            expectEquals(onG2, 0, "VA 2's edge unchanged by the marks");
        }

        beginTest("The cards beside it still take their presses: VA 1's tab and edge, VA 2's edge; Amount's middle reaches Amount");
        {
            const int cy = juce::roundToInt(middle.y);
            auto* card1 = map.find("card.A.G1");
            auto* card2 = map.find("card.A.G2");
            auto* tab1 = map.find("card.A.G1.grow"); // WP39: the bigger arrow in the side column (.arrow its alias)
            auto* blockPart = map.find("card.A.G2.combine");
            const auto onCard = [&](juce::Point<int> p, const juce::Component* card, const juce::Component* tab, juce::Rectangle<int> area)
            {
                auto* hit = board.getComponentAt(p);
                if (hit == nullptr || (blockPart != nullptr && (hit == blockPart || blockPart->isParentOf(hit))) || hit == amount || amount->isParentOf(hit))
                    return false;
                if (lo::reaches(board, p, card) || (tab != nullptr && lo::reaches(board, p, tab)))
                    return true;
                // a part of the card that is the row's child (a knob, a spot): its area inside the card's
                return area.contains(board.getLocalArea(hit, hit->getLocalBounds()).getCentre());
            };
            const auto tabArea = lo::areaOf(board, "card.A.G1.grow");
            if (! tabArea.isEmpty())
                expect(lo::reaches(board, tabArea.getCentre(), tab1), "VA 1's bigger arrow: " + lo::nameOfHit(board, tabArea.getCentre()));
            for (const int dy : { -20, 0, 12 })
            {
                const juce::Point<int> left { g1.getRight() - 1, cy + dy }, right { g2.getX(), cy + dy };
                expect(onCard(left, card1, tab1, g1), "VA 1's last column at " + left.toString() + ": " + lo::nameOfHit(board, left));
                expect(onCard(right, card2, nullptr, g2), "VA 2's first column at " + right.toString() + ": " + lo::nameOfHit(board, right));
            }
            const auto knobMiddle = middle.toInt();
            expect(lo::reaches(board, knobMiddle, amount), "Amount's middle: " + lo::nameOfHit(board, knobMiddle));
            const auto amountArea = board.getLocalArea(amount, amount->getLocalBounds());
            logMessage("Amount's component " + amountArea.toString() + "; the block " + block.toString());
        }
    }
};

static LayoutLeftoversAmountRingTests layoutLeftoversAmountRingTests;

class LayoutLeftoversModulatorValuesTests final : public juce::UnitTest
{
public:
    LayoutLeftoversModulatorValuesTests() : juce::UnitTest("Layout (0.11.0 b3): the modulator row's values whole for every LFO shape", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = lo::openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& row = board.rack().modulatorRow();
        auto& view = synth.getViewState();
        lo::typical(synth);
        panel.frameNow();

        for (const auto* lfo : { "lfo1", "lfo2" })
        {
            const juce::String key(lfo);
            beginTest(key + " in the modulator row: every Shape's value and every other value whole, none over another");
            if (view.selectedModulator != key)
            {
                if (lo::shownOn(map.find("source." + key), &board))
                    (void) panel.clickForMcp("source." + key);
                if (view.selectedModulator != key) // not in use: shown by "+ Add modulator" and chosen (0.11.0 repair)
                    expect(panel.clickForMcp("source.add", std::nullopt, key).startsWith("Clicked"), key + " added");
            }
            panel.frameNow();
            if (! lo::shownOn(map.find("modrow.shape"), &board))
            {
                (void) panel.clickForMcp("modrow.fold");
                panel.frameNow();
            }
            auto* shapeKnob = dynamic_cast<lo::Knob*>(map.find("modrow.shape"));
            auto* shape = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA." + key + ".shape"));
            expect(shapeKnob != nullptr && lo::shownOn(shapeKnob, &board) && shape != nullptr, key + ": its Shape in the row");
            if (shapeKnob == nullptr || shape == nullptr)
                continue;
            expectEquals(shapeKnob->parameter() != nullptr ? shapeKnob->parameter()->getParameterID() : juce::String(), "pA." + key + ".shape", "the row shows " + key);
            const float rowX = board.getLocalPoint(&row, juce::Point<float>()).x;
            const float pictureRight = rowX + coolsynth::panel::ModulatorRow::contentX + coolsynth::panel::ModulatorRow::pictureX + coolsynth::panel::ModulatorRow::pictureWidth;
            const float plateRight = rowX + row.plateArea().getRight();
            juce::StringArray cut;
            for (int i = 0; i < shape->choices.size(); ++i)
            {
                shape->setValueNotifyingHost(shape->convertTo0to1(static_cast<float>(i)));
                panel.frameNow();
                const auto word = shape->choices[i];
                // the stored choice and the DAW's value text stay; the MCP keeps the whole word
                expectEquals(shape->getCurrentValueAsText(), word, "the DAW's value text");
                expectEquals(shapeKnob->valueText(), word, "the knob's value for the MCP");
                expect(row.says().contains("Shape " + word), "read_screen's line keeps the whole word: " + row.says());
                // each knob's value as drawn: its width in the number's lettering, centred in its line
                struct Span { juce::String name, text; float left, right, roomLeft, roomRight; };
                std::vector<Span> spans;
                for (auto* k : row.knobs())
                {
                    if (k == nullptr || ! lo::shownOn(k, &board))
                        continue;
                    const auto text = k->shownValue();
                    const float width = coolsynth::kit::shapedWidth(lo::Knob::numberFont(), text);
                    const auto room = k->numberArea();
                    const auto mid = board.getLocalPoint(k, room.getCentre());
                    const auto shows = board.getLocalArea(k, k->getLocalBounds()).toFloat();
                    spans.push_back({ k->name, text, mid.x - width * 0.5f, mid.x + width * 0.5f, juce::jmax(mid.x - room.getWidth() * 0.5f, shows.getX()),
                                      juce::jmin(mid.x + room.getWidth() * 0.5f, shows.getRight()) });
                }
                std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.left < b.left; });
                for (std::size_t s = 0; s < spans.size(); ++s)
                {
                    const auto& v = spans[s];
                    if (v.left < v.roomLeft - 0.5f || v.right > v.roomRight + 0.5f)
                        cut.add(word + ": " + v.name + " \"" + v.text + "\" " + juce::String(v.right - v.left, 1) + " wide in " + juce::String(v.roomRight - v.roomLeft, 1));
                    if (s + 1 < spans.size() && v.right > spans[s + 1].left + 0.5f)
                        cut.add(word + ": " + v.name + " \"" + v.text + "\" runs into " + spans[s + 1].name + " \"" + spans[s + 1].text + "\"");
                    if (v.left < pictureRight - 0.5f || v.right > plateRight + 0.5f)
                        cut.add(word + ": " + v.name + " \"" + v.text + "\" past the picture or the plate");
                }
                if (word == "Smooth Random")
                    logMessage(key + " on Smooth Random, Shape's value as printed: \"" + shapeKnob->shownValue() + "\" in " + juce::String(shapeKnob->numberArea().getWidth(), 1));
            }
            expect(cut.isEmpty(), key + ": " + cut.joinIntoString("; "));
            shape->setValueNotifyingHost(shape->convertTo0to1(0.0f));
        }
    }
};

static LayoutLeftoversModulatorValuesTests layoutLeftoversModulatorValuesTests;

class LayoutLeftoversAmountSnapshotTests final : public juce::UnitTest
{
public:
    LayoutLeftoversAmountSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 b3): the combine block's Amount modulated", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Amount with two modulations (WP36: its rest dot), Ice and Fresh, beside the test program");
        auto o = lo::openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        namespace sv3 = coolsynth::synth::v3;
        for (int t = 1; t >= 0; --t)
        {
            const auto theme = t == 0 ? juce::String("-fresh") : juce::String(); // Ice first, the plain name (D521)
            board.setSkin(t, true);
            synth.setCurrentProgram(juce::jmax(0, lo::soundNamed("Supersaw")));
            lo::typical(synth);
            lo::setMode(synth, 2, "Ring");
            lo::setAmount(synth, 2, 0.5f);
            auto& routings = board.rack().routings();
            expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo1), lo::amountId(2), 1.0f) >= 0, "LFO 1 on Amount");
            expect(routings.add(0, static_cast<int>(sv3::ModSource::lfo2), lo::amountId(2), 0.9f) >= 0, "LFO 2 on Amount");
            const auto image = lo::shot(panel);
            const auto file = folder.getChildFile("panel-layout-combine-amount-modulated" + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), "combine-amount-modulated" + theme);
        }
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static LayoutLeftoversAmountSnapshotTests layoutLeftoversAmountSnapshotTests;

class LayoutLeftoversWholePanelSnapshotTests final : public juce::UnitTest
{
public:
    LayoutLeftoversWholePanelSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 b3): the whole panel", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The whole panel with every bundle's parts, Ice and Fresh, beside the test program");
        auto o = lo::openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::String theme;
        const auto shoot = [&](const juce::String& name)
        {
            const auto image = lo::shot(panel);
            const auto file = folder.getChildFile("panel-layout-" + name + theme + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), name + theme);
        };
        for (int t = 1; t >= 0; --t)
        {
            theme = t == 0 ? juce::String("-fresh") : juce::String(); // Ice first, the plain name (D521)
            board.setSkin(t, true);
            // a typical sound, lid open: the lanes, Amp EG and EG, the side columns, the combine block and the chain's word,
            // the Env knob, Voices, LFO 1 in the modulator row
            synth.setCurrentProgram(juce::jmax(0, lo::soundNamed("Supersaw")));
            lo::typical(synth);
            lo::setMode(synth, 2, "Sync");
            lo::setAmount(synth, 2, 0.5f);
            shoot("lid-open");
            // the worst lanes, with both combine blocks
            synth.setCurrentProgram(juce::jmax(0, lo::soundNamed("Supersaw")));
            lo::worst(synth);
            lo::setMode(synth, 2, "Sync");
            lo::setAmount(synth, 2, 0.5f);
            lo::setMode(synth, 3, "Ring");
            lo::setAmount(synth, 3, 0.4f);
            shoot("worst");
            // the closed lid's picture (0.25.0, D604: the Editor hidden, the Play view's lanes shown) on the typical sound
            synth.setCurrentProgram(juce::jmax(0, lo::soundNamed("Supersaw")));
            lo::typical(synth);
            lo::setMode(synth, 2, "Sync");
            (void) panel.clickForMcp("view.editor");
            if (! synth.getViewState().playOpen)
                (void) panel.clickForMcp("view.play");
            expect(! synth.getViewState().lidOpen && synth.getViewState().playOpen, "the Editor hidden, Play shown");
            shoot("lid-closed");
            (void) panel.clickForMcp("view.play");
            (void) panel.clickForMcp("view.editor");
            (void) panel.clickForMcp("tab.layerA");
        }
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static LayoutLeftoversWholePanelSnapshotTests layoutLeftoversWholePanelSnapshotTests;
