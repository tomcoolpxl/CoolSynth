// 0.11.0's repair build, the words (D524 "Differs from the picks" and "Small, same build"; the lead's D524 pick "Src 3 >
// Cut"): one type reads alike on a crowded chain line (six Compressors read "Com" twice and "Comp" four times); the
// Ladder's G3 To Cutoff lettered "Src 3 > Cut" on the panel, its hint in full words, the DAW's name kept; the sample undo
// names by the shared names rule, no slot code; the widest Matrix tag measured inside its column; a card's side tab by
// the MCP refuses where nothing is hidden (0.12.0, WP39: the bigger arrow, dimmed there). Read through the MCP's calls, the hint line, the undo history, the chain's
// layout and the kit's list of drawn parts. Groups "Repair (0.11.0): ...", the pictures "PanelSnapshot (0.11.0 repair):
// ...". The processors and editors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SampleChoices.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

namespace
{
    namespace repairWords
    {
        namespace pv = coolsynth::parameters::v3;
        namespace names = coolsynth::ui::names;
        using coolsynth::controls::Knob;
        using coolsynth::panel::PlayStrip;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // 0.25.0 (D604): the chain ends at the scope's left, 804 (PlayStrip.cpp: the chain plate's right 996 in his card of
        // 20 to 1260, less 12 and the scope's 180); was 590 (chainX 44 + chainW 546, 0.15.0)
        constexpr float chainEnd = 804.0f;

        int soundNamed(const juce::String& wanted)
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

        /** The editor on Supersaw, the lid open on layer A's tab, the Pinned strip hidden; no panel: null. */
        std::unique_ptr<Rig> openLid()
        {
            auto o = std::make_unique<Rig>();
            o->synth = std::make_unique<SynthAudioProcessor>();
            o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
            o->synth->getViewState().macrosOpen = false;
            o->editor.reset(o->synth->createEditorAndMakeActive());
            o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
            if (o->panel != nullptr)
            {
                if (! o->synth->getViewState().lidOpen)
                    (void) o->panel->clickForMcp("lid");
                (void) o->panel->clickForMcp("tab.layerA");
                o->panel->frameNow();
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

        juce::String typeOf(SynthAudioProcessor& synth, const juce::String& prefix)
        {
            if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type")))
                return t->getCurrentChoiceName();
            return "(no " + prefix + ".type)";
        }

        /** A slot's type names (layer A's, or the master's for section 3 past 6), Off left out. */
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

        void choose(SynthAudioProcessor& synth, const juce::String& id, const juce::String& word)
        {
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(id)))
                choice->setValueNotifyingHost(choice->convertTo0to1(static_cast<float>(juce::jmax(0, choice->choices.indexOf(word)))));
        }

        /** True when the text holds a slot code as a word of its own: "G1" to "G3", "P1" to "P3", "I1" to "I6", "F1" to
            "F6". */
        bool hasSlotCode(const juce::String& s)
        {
            for (int i = 0; i + 1 < s.length(); ++i)
            {
                const auto c = s[i], d = s[i + 1];
                if (juce::String("GPIF").containsChar(c) && d >= '1' && d <= '6')
                {
                    const bool clearBefore = i == 0 || ! juce::CharacterFunctions::isLetterOrDigit(s[i - 1]);
                    const bool clearAfter = i + 2 >= s.length() || ! juce::CharacterFunctions::isLetterOrDigit(s[i + 2]);
                    if (clearBefore && clearAfter)
                        return true;
                }
            }
            return false;
        }

        /** The hint line while the pointer rests on a part, the notices cleared first. */
        juce::String hintOver(PanelEditor& panel, const juce::String& part)
        {
            panel.board().setNotice({}, 1);
            (void) panel.hoverForMcp(part);
            const auto words = panel.board().hintLine().says();
            (void) panel.hoverForMcp("nothing");
            return words;
        }

        /** One part the kit or the panel drew, in the board's coordinates, and the component that drew it. */
        struct Drawn
        {
            juce::String kind, text;
            juce::Rectangle<float> area;
            const juce::Component* by = nullptr;
        };

        /** Every part drawn by `top` and the components under it (a section's still part, any other's paint). */
        std::vector<Drawn> drawnUnder(coolsynth::panel::Board& board, juce::Component& top)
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

        // ---- the crowded chain ---------------------------------------------------------------------------------------

        /** A chip's word as the chain shows it whole: the type as shown ("Distortion"), else its name; the Amp's "Amp". */
        juce::String wordOf(const PlayStrip::Block& b)
        {
            return b.code.isEmpty() ? juce::String("Amp") : b.word.isNotEmpty() ? b.word : b.name;
        }

        /** A crowded chip's width for its words (0.15.0's rule: the words in the chip's 11, + 10, 30 at least); 0.25.0 narrows
            every chip alike, and this only picks the type with the longest short word to fill the chain with. */
        float crowdedWidthOf(const juce::String& words)
        {
            const auto font = coolsynth::kit::cssFont(coolsynth::kit::Face::label, 11.0f);
            return std::max(30.0f, std::ceil(coolsynth::kit::shapedWidth(font, words)) + 10.0f);
        }

        /** The crowded chain's short word of a stored type: "Sat", "Dist", else the approved list's. */
        juce::String crowdedNameOf(const juce::String& type, int kind)
        {
            if (type == "Drive")
                return kind == 1 ? "Sat" : "Dist";
            return PlayStrip::shortNameOf(type);
        }

        /** The type of a slot (layer A's, or the master's) whose crowded chip is widest. */
        juce::String widestType(SynthAudioProcessor& synth, int section, int slot, int kind)
        {
            juce::String best;
            float most = -1.0f;
            for (const auto& t : typesOf(synth, section, slot))
                if (const float w = crowdedWidthOf(crowdedNameOf(t, kind)); w > most)
                {
                    most = w;
                    best = t;
                }
            return best;
        }

        /** WP34's modes a type uses, never Off. */
        juce::StringArray modesOf(const juce::String& type)
        {
            if (type == "VA" || type == "Chip")
                return { "Sync", "Ring", "FM", "AM" };
            if (type == "FM2" || type == "FM4" || type == "Wavetable")
                return { "Ring", "FM", "AM" };
            if (type == "Grain")
                return { "Ring", "AM", "Live" };
            return { "Ring", "AM" };
        }

        /** What a laid chain breaks of the rule: a type read two ways on one line, a line past the scope's 804 (0.25.0), a chip
            by its code or, narrowed, by a word that is neither its whole name (with its mode), its short word nor its first
            three letters (0.25.0: a narrowed chip keeps its whole name where it fits). Empty when it keeps the rule. */
        struct LineFaults
        {
            juce::StringArray faults;
            juce::StringArray said; // each line's words, for the log
        };

        LineFaults faultsOf(const PlayStrip::Chain& chain)
        {
            LineFaults out;
            for (int row = 0; row < 3; ++row)
            {
                std::map<juce::String, juce::StringArray> shownBy;
                juce::StringArray words;
                float rowY = -1.0f, right = -1.0f;
                for (const auto& c : chain.chips)
                    if (c.row == row)
                    {
                        rowY = c.area.getY();
                        right = std::max(right, c.area.getRight());
                        words.add(c.shown);
                        if (c.block.code.isEmpty())
                            continue; // the Amp
                        const auto word = wordOf(c.block);
                        // 0.25.0 (D604): a source's chip may carry the panel's number ("VA 1", "Str 1"); its form is read
                        // without it, and one type keeps one form on a line, the number with it or without
                        const auto& numbered = c.block.numbered;
                        const auto number = c.block.colour == 0 && numbered.length() > 2 && numbered[numbered.length() - 2] == ' '
                                                ? numbered.getLastCharacters(2) : juce::String();
                        const bool withNumber = number.isNotEmpty() && c.shown.endsWith(number);
                        const auto form = withNumber ? c.shown.dropLastCharacters(number.length()) : c.shown;
                        shownBy[word].addIfNotAlreadyThere(form + (withNumber ? " (numbered)" : ""));
                        if (c.shown == c.block.code || hasSlotCode(c.shown))
                            out.faults.add(c.card + " by its code: " + c.shown);
                        // 0.25.0 (D604, PlayStrip::layOutChain's labelOf): narrowed, a chip reads its name and mode, else
                        // its name, where they fit; else its short word, else its first three letters ("Lo-Fi" lettered "LoFi")
                        const auto whole = word == "Lo-Fi" ? juce::String("LoFi") : word;
                        // 0.32.0 (D647): the smallest step (a tile under 64) reads the designer's short name (his list:
                        // "Phsr", "Flngr", "Wave 2"; a source's from its numbered name), else, never under three letters:
                        // where its first word has three or more, that word or its first three letters; else the short
                        // name with its spaces taken out ("V Cho" to "VCho") or that's first three letters ("VCh")
                        if (chain.chipWidth < PlayStrip::tileMiddle)
                        {
                            const auto designer = PlayStrip::designerShort(c.block.colour == 0 && numbered.isNotEmpty() ? numbered : whole);
                            const auto bare = designer.upToFirstOccurrenceOf(" ", false, false), joined = designer.removeCharacters(" ");
                            const bool byRule = c.shown == designer
                                                || (bare.length() >= 3 ? (c.shown == bare || c.shown == bare.substring(0, 3))
                                                                       : (c.shown == joined || c.shown == joined.substring(0, 3)));
                            if (! byRule)
                                out.faults.add(c.card + " reads " + c.shown + ", not " + designer + ", "
                                               + (bare.length() >= 3 ? bare + " or " + bare.substring(0, 3) : joined + " or " + joined.substring(0, 3)));
                        }
                        else if (chain.crowded && form != whole && form != whole + dot + c.block.mode && form != PlayStrip::shortNameOf(whole)
                            && form != whole.substring(0, 3)
                            && form != PlayStrip::shortNameOf(whole).substring(0, 3)) // 0.26.0: "VCh" of Vintage Chorus's "VCho"
                            out.faults.add(c.card + " reads " + c.shown + ", not " + whole + ", " + PlayStrip::shortNameOf(whole) + " or " + whole.substring(0, 3));
                    }
                if (rowY < 0.0f)
                    continue;
                for (const auto& j : chain.joins)
                    if (std::abs(j.area.getY() - rowY) < 0.5f)
                        right = std::max(right, j.area.getRight());
                if (right > chainEnd + 0.5f)
                    out.faults.add("line " + juce::String(row) + " ends at " + juce::String(right, 1) + ", past the scope's 804");
                for (const auto& [word, shown] : shownBy)
                    if (shown.size() > 1)
                        out.faults.add("line " + juce::String(row) + ": " + word + " reads " + shown.joinIntoString(" and "));
                out.said.add("line " + juce::String(row) + " to " + juce::String(right, 1) + ": " + words.joinIntoString(" "));
            }
            return out;
        }

        PlayStrip::Block blockOf(const juce::String& code, const juce::String& name, int colour, const juce::String& join = {})
        {
            PlayStrip::Block b;
            b.code = code;
            b.name = name;
            b.colour = colour;
            b.join = join;
            return b;
        }

        /** A layer's line: three sources (G2 and G3 after `join`, "" the "+"), three shapers, the Amp, six inserts. */
        std::vector<PlayStrip::Block> lineOfBlocks(const juce::String& source, const juce::String& join, const juce::String& shaper, const juce::String& insert)
        {
            std::vector<PlayStrip::Block> line;
            for (int i = 1; i <= 3; ++i)
                line.push_back(blockOf("G" + juce::String(i), source, 0, i > 1 ? join : juce::String()));
            for (int i = 1; i <= 3; ++i)
                line.push_back(blockOf("P" + juce::String(i), shaper, 1));
            line.push_back(blockOf({}, "Amp", 3));
            for (int i = 1; i <= 6; ++i)
                line.push_back(blockOf("I" + juce::String(i), insert, 2));
            return line;
        }

        // ---- the Ladder's G3 To Cutoff ---------------------------------------------------------------------------------

        /** The Ladder's G3 To Cutoff in layer A's first filter slot, by its DAW name's end ("Source 3 To Cutoff" since 0.30.0). */
        juce::String g3ToCutoffId(SynthAudioProcessor& synth)
        {
            for (int k = 1; k <= pv::genericParameterCount; ++k)
                if (auto* p = synth.getValueTreeState().getParameter("pA.p1.p" + juce::String(k)); p != nullptr && p->getName(100).endsWith("Source 3 To Cutoff"))
                    return p->getParameterID();
            return {};
        }

        struct FoundKnob
        {
            Knob* knob = nullptr;
            juce::String name; // its MCP name
        };

        /** The knob of a card (opened or not) that turns `id`, by its MCP name. */
        FoundKnob knobTurning(coolsynth::panel::UiMap& map, const juce::String& card, bool opened, const juce::String& id)
        {
            for (int i = 1; i <= 32; ++i)
            {
                const auto name = card + (opened ? ".opened.knob." : ".knob.") + juce::String(i);
                if (auto* k = dynamic_cast<Knob*>(map.find(name)); k != nullptr && k->parameter() != nullptr && k->parameter()->getParameterID() == id)
                    return { k, name };
            }
            return {};
        }

        /** The Ladder's card shown with its G3 To Cutoff in view: opened by its side tab when the card hides it. */
        FoundKnob showG3ToCutoff(PanelEditor& panel, const juce::String& id)
        {
            auto& map = panel.board().map();
            panel.board().rack().closeAll();
            panel.frameNow();
            if (auto onCard = knobTurning(map, "card.A.P1", false, id); onCard.knob != nullptr && onCard.knob->isVisible())
                return onCard;
            // 0.32.0 (D647): the bigger arrow (.arrow its alias) widens the card in its row, four knobs a click, while the
            // row has room, then opens its full view
            for (int i = 0; i < 5 && panel.board().rack().unfolded().source() == nullptr; ++i)
            {
                (void) panel.clickForMcp("card.A.P1.grow");
                panel.frameNow();
                if (auto onCard = knobTurning(map, "card.A.P1", false, id); onCard.knob != nullptr && onCard.knob->isVisible())
                    return onCard;
            }
            return knobTurning(map, "card.A.P1", true, id);
        }

        /** A parameter of a slot by its setting's name ("Snappy Decay"), or empty. */
        juce::String settingNamed(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& setting)
        {
            for (int k = 1; k <= pv::genericParameterCount; ++k)
                if (auto* p = synth.getValueTreeState().getParameter(prefix + ".p" + juce::String(k)); p != nullptr && pv::settingNameOf(*p) == setting)
                    return p->getParameterID();
            return {};
        }
    }
}

using namespace repairWords;

// ---- 1. The crowded chain: one type reads alike on a line ----------------------------------------------------------------

class RepairCrowdedTypesTests final : public juce::UnitTest
{
public:
    RepairCrowdedTypesTests() : juce::UnitTest("Repair (0.11.0): the crowded chain, one type reads alike on a line", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        laidOut();
        onThePanel();
    }

private:
    void expectRule(const PlayStrip::Chain& chain, const juce::String& when)
    {
        const auto f = faultsOf(chain);
        for (const auto& s : f.said)
            logMessage(when + ": " + s);
        expect(f.faults.isEmpty(), when + ": " + f.faults.joinIntoString("; "));
    }

    /** The chain's layout alone (PlayStrip::layOutChain), with lines made to need cuts. */
    void laidOut()
    {
        beginTest("Six Compressors on a line that needs some cut: every one reads the same (was \"Com\" and \"Comp\")");
        {
            PlayStrip::Picture p;
            p.layers[0] = lineOfBlocks("VA", "Sync", "SVF", "Compressor");
            const auto chain = PlayStrip::layOutChain(p);
            expect(chain.crowded, "thirteen chips are wider than the chain at full size (five a row)");
            expectRule(chain, "six Compressors after VA, VA Sync, VA Sync, three SVFs");
        }

        beginTest("Two types each cut on one line: three Crushers and six Compressors");
        {
            PlayStrip::Picture p;
            p.layers[0] = lineOfBlocks("VA", "Sync", "Crusher", "Compressor");
            const auto chain = PlayStrip::layOutChain(p);
            expect(chain.crowded);
            expectRule(chain, "three Crushers, six Compressors");
        }

        beginTest("Both layers and the master full of their widest crowded words");
        {
            PlayStrip::Picture p;
            p.layers[0] = lineOfBlocks("Modal", "Ring", "Crusher", "Compressor");
            p.layers[1] = lineOfBlocks("Noise", "Ring", "Comb", "Room");
            for (int i = 1; i <= 6; ++i)
                p.effects.push_back(blockOf("F" + juce::String(i), "Compressor", 2));
            const auto chain = PlayStrip::layOutChain(p);
            expect(chain.crowded);
            expectRule(chain, "Modal, Crusher, Compressor; Noise, Comb, Room; the master's Compressors");
        }
    }

    /** One layout of the running panel, by the rule. */
    void checkPanel(PanelEditor& panel, const juce::String& when)
    {
        panel.frameNow();
        const auto& chain = panel.board().playStrip().chainShown();
        expectRule(chain, when + (chain.crowded ? juce::String(" (crowded)") : juce::String(" (full size)")));
    }

    void fullest(SynthAudioProcessor& synth)
    {
        const auto g1 = widestType(synth, 0, 0, 0), filter = widestType(synth, 1, 0, 1), effect = widestType(synth, 3, 0, 2),
                   master = widestType(synth, 3, 6, 2);
        layerOf(synth, 0, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
        layerOf(synth, 1, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
        masterOf(synth, { master, master, master, master, master, master });
    }

    /** The panel's chain, as the running app laid it (D524: six Compressors, then every type in each group). */
    void onThePanel()
    {
        auto o = openLid();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;

        beginTest("The panel: six Compressors in A and B beside the fullest rest, G2 and G3 on Sync");
        fullest(synth);
        layerOf(synth, 0, { "VA", "VA", "VA" }, { "SVF", "SVF", "SVF" }, { "Compressor", "Compressor", "Compressor", "Compressor", "Compressor", "Compressor" });
        layerOf(synth, 1, { "VA", "VA", "VA" }, { "Formant", "Formant", "Formant" },
                { "Compressor", "Compressor", "Compressor", "Compressor", "Compressor", "Compressor" });
        choose(synth, "pA.g2.combine", "Sync");
        choose(synth, "pA.g3.combine", "Sync");
        checkPanel(panel, "six Compressors");

        beginTest("The panel: every type in each group, the rest the fullest, the widest mode word on G2 and G3");
        struct Group
        {
            const char* name;
            int section, first, count;
        };
        const Group groups[] { { "sources", 0, 0, 3 }, { "filters", 1, 0, 3 }, { "effects", 3, 0, 6 }, { "the master's", 3, 6, 6 } };
        for (const auto& g : groups)
            for (const auto& type : typesOf(synth, g.section, g.first))
            {
                fullest(synth);
                choose(synth, "pA.g2.combine", "Off");
                choose(synth, "pA.g3.combine", "Off");
                for (int i = 0; i < g.count; ++i)
                    put(synth, 0, g.section, g.first + i, type);
                const auto g2 = typeOf(synth, "pA.g2");
                // 0.25.0 (D604): every link has one room; the widest word a bridge letters (PlayStrip::bridgeWordOf)
                const auto bridgeWidth = [](const juce::String& mode)
                { return coolsynth::kit::shapedWidth(coolsynth::kit::cssFont(coolsynth::kit::Face::label, 11.0f), PlayStrip::bridgeWordOf(mode)); };
                juce::String widestMode;
                for (const auto& m : modesOf(g2))
                    if (widestMode.isEmpty() || bridgeWidth(m) > bridgeWidth(widestMode))
                        widestMode = m;
                choose(synth, "pA.g2.combine", widestMode);
                choose(synth, "pA.g3.combine", widestMode);
                checkPanel(panel, juce::String(g.name) + " all " + type);
            }
    }
};

static RepairCrowdedTypesTests repairCrowdedTypesTests;

// ---- 2. The Ladder's "Src 3 > Cut" -----------------------------------------------------------------------------------------

class RepairSrc3CutTests final : public juce::UnitTest
{
public:
    RepairSrc3CutTests() : juce::UnitTest("Repair (0.11.0): the Ladder's Src 3 > Cut, its hint in full words, the DAW's name kept", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        typical(synth);
        panel.frameNow();
        const auto id = g3ToCutoffId(synth);
        expect(id.isNotEmpty(), "the Ladder's G3 To Cutoff");
        if (id.isEmpty())
            return;
        const auto found = showG3ToCutoff(panel, id);
        expect(found.knob != nullptr, "its knob shown, on the card or the opened card");
        if (found.knob == nullptr)
            return;
        lettered(panel, *found.knob);
        hinted(panel, found, synth);
        panel.board().rack().closeAll();
        panel.frameNow();
        inTheMatrix(panel, id);

        beginTest("The DAW's parameter name in the panel's words since 0.30.0: \"A Filter 1 Source 3 To Cutoff\"");
        expectEquals(synth.getValueTreeState().getParameter(id)->getName(100), juce::String("A Filter 1 Source 3 To Cutoff"),
               "the DAW's name: " + synth.getValueTreeState().getParameter(id)->getName(100));
        panel.board().rack().closeAll();
        panel.frameNow();
    }

private:
    void lettered(PanelEditor& panel, Knob& knob)
    {
        beginTest("The label under the knob: \"Src 3 > Cut\" (was \"G3 > Cut\"), as drawn");
        expectEquals(knob.lettered, juce::String("Src 3 > Cut"), "the knob's lettered name");
        bool shown = false, old = false;
        juce::StringArray texts;
        // from the section that holds the knob: its kept picture letters the knobs' names, not the card's own paint
        juce::Component* holder = knob.getParentComponent();
        for (auto* at = holder; at != nullptr && at != &panel.board(); at = at->getParentComponent())
            if (dynamic_cast<coolsynth::panel::Section*>(at) != nullptr)
            {
                holder = at;
                break;
            }
        for (const auto& d : drawnUnder(panel.board(), *holder))
        {
            if (d.text.isEmpty())
                continue;
            texts.add(d.kind + " " + d.text);
            shown = shown || d.text == "Src 3 > Cut";
            old = old || d.text == "G3 > Cut" || (d.text.contains("Cut") && hasSlotCode(d.text));
        }
        logMessage("drawn under the knob's card: " + texts.joinIntoString(" | "));
        expect(shown, "\"Src 3 > Cut\" in the kit's list of drawn parts");
        expect(! old, "no \"G3 > Cut\" drawn");
    }

    void hinted(PanelEditor& panel, const FoundKnob& found, SynthAudioProcessor& synth)
    {
        beginTest("Its hint and title in full words: \"A · Ladder · Source 3 ... Cutoff\", no slot code");
        const auto hint = hintOver(panel, found.name);
        logMessage("the hint line: " + hint);
        const auto lead = "A" + dot + "Ladder" + dot;
        expect(hint.startsWith(lead), "the hint's place: " + hint);
        const auto setting = hint.fromFirstOccurrenceOf(lead, false, false).upToFirstOccurrenceOf(":", false, false);
        expect(! hasSlotCode(setting), "no slot code in the setting's words: " + setting);
        expect(setting.contains("Cutoff"), "the setting names Cutoff whole: " + setting);
        const auto third = names::nameOf(synth.getValueTreeState(), "pA.g3");
        expect(setting.contains("Source 3") || setting.contains(third), "the source by the names rule (\"Source 3\" or \"" + third + "\"): " + setting);
        expect(! hasSlotCode(found.knob->getTitle()), "its title to a screen reader: " + found.knob->getTitle());
    }

    void inTheMatrix(PanelEditor& panel, const juce::String& id)
    {
        beginTest("The Matrix prints the setting in the panel's words (grid and list); the cell's MCP name keeps the code");
        auto& board = panel.board();
        auto& matrix = board.matrix();
        const int lfo1 = static_cast<int>(coolsynth::synth::v3::ModSource::lfo1);
        expect(board.rack().routings().add(0, lfo1, id, 0.3f) >= 0, "LFO 1 on the Ladder's G3 To Cutoff");
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"));
        expect(panel.clickForMcp("matrix.grid").startsWith("Clicked"));
        panel.frameNow();
        bool seen = false;
        for (int r = 0; r < static_cast<int>(matrix.gridRows().size()); ++r)
        {
            const int line = matrix.gridRows()[static_cast<std::size_t>(r)].line;
            if (line < 0 || line >= static_cast<int>(matrix.lines().size()) || matrix.lines()[static_cast<std::size_t>(line)].row.targetId != id)
                continue;
            seen = true;
            const auto name = matrix.gridName(r);
            logMessage("the grid's row: \"" + name.tag + "\" beside \"" + name.setting + "\"");
            expect(! hasSlotCode(name.setting) && name.setting.contains("Source 3") && name.setting.contains("Cutoff"), "the grid's setting: " + name.setting);
        }
        expect(seen, "its grid row");
        bool coded = false;
        for (const auto& e : board.map().all())
            coded = coded || (e.name.startsWith("matrix.cell.") && e.name.contains("G3ToCutoff"));
        expect(coded, "the cell's MCP name keeps the routing's own words (matrix.cell.*.G3ToCutoff)");

        expect(panel.clickForMcp("matrix.list").startsWith("Clicked"));
        panel.frameNow();
        juce::StringArray texts;
        bool words = false, old = false;
        for (const auto& d : drawnUnder(board, matrix))
            if (d.kind == "text")
            {
                words = words || d.text.endsWith(juce::String(juce::CharPointer_UTF8("\xc2\xb7 Source 3 To Cutoff"))); // 0.18.0 (WP42): the target as words, "→ Ladder · Source 3 To Cutoff"
                old = old || d.text.contains("G3 To Cutoff");
                if (d.text.contains("Cutoff"))
                    texts.add(d.text);
            }
        logMessage("the list's words with Cutoff: " + texts.joinIntoString(" | "));
        expect(words, "the list prints \"Source 3 To Cutoff\"");
        expect(! old, "no \"G3 To Cutoff\" printed");
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();
    }
};

static RepairSrc3CutTests repairSrc3CutTests;

// ---- 3. Sample undo names by the names rule -----------------------------------------------------------------------------------

class RepairSampleUndoTests final : public juce::UnitTest
{
public:
    RepairSampleUndoTests() : juce::UnitTest("Repair (0.11.0): a sample's undo name by the names rule, no slot code", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        intoSampleCard(*synth);
        intoEmptySlot(*synth);
    }

private:
    /** The made samples in turn until one changes what the slot plays (Recent untouched). */
    bool applyOne(SynthAudioProcessor& synth, const coolsynth::samples::Target& target)
    {
        for (const auto* key : { "sample/Choir", "sample/Glass", "sample/Air" })
            if (const auto choice = coolsynth::samples::findChoice(coolsynth::samples::Card::sample, key))
                if (coolsynth::samples::apply(synth, target, *choice, false))
                    return true;
        return false;
    }

    void intoSampleCard(SynthAudioProcessor& synth)
    {
        beginTest("A sample into A's Sample card: its undo name names the place (was \"Sample A G1\")");
        layerOf(synth, 0, { "Sample", "VA", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        const auto target = coolsynth::samples::targetOfCard(synth, { 0, 1 });
        expect(target.has_value(), "A's first source is a Sample card");
        if (! target.has_value())
            return;
        expect(applyOne(synth, *target), "a made sample chosen");
        const auto label = synth.getUndoLabel();
        logMessage("the undo name: " + label);
        expect(label.startsWith("Sample"), label);
        expect(! hasSlotCode(label), "no slot code: " + label);
        expect(label.contains(names::placeOf(synth.getValueTreeState(), "pA.g1")), "the place by the names rule (\"A · Sample\"): " + label);
    }

    void intoEmptySlot(SynthAudioProcessor& synth)
    {
        beginTest("A sample into B's empty second slot (made a Sample): its undo name, no slot code (was \"Sample B G2\")");
        layerOf(synth, 1, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        const auto target = coolsynth::samples::targetFor(synth, 1);
        expect(target.has_value() && target->becomesSample && target->slot.slot == 2, "B's empty second slot is the target");
        if (! target.has_value())
            return;
        expect(applyOne(synth, *target), "a made sample chosen");
        const auto label = synth.getUndoLabel();
        logMessage("the undo name: " + label);
        expect(label.startsWith("Sample"), label);
        expect(! hasSlotCode(label), "no slot code: " + label);
        expect(label.contains("B" + dot), "its layer in the names rule's words: " + label);
        expect(synth.undo(), "undone");
        expect(coolsynth::samples::isEmptySlot(synth, { 1, 2 }), "the slot empty again");
    }
};

static RepairSampleUndoTests repairSampleUndoTests;

// ---- 4. The widest Matrix tag inside its column ------------------------------------------------------------------------------

class RepairMatrixTagTests final : public juce::UnitTest
{
public:
    RepairMatrixTagTests() : juce::UnitTest("Repair (0.11.0): the widest Matrix tag inside its column, grid and list", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        everyName();
        drawn();
    }

private:
    // the grid's name column: the tag from the row's 17 + 10, the words clipped at Grid::cellsX - 6 (Matrix.cpp)
    static constexpr float tagLeft = 27.0f, columnRight = static_cast<float>(coolsynth::panel::Matrix::Grid::cellsX - 6);
    // the list's target words (0.18.0, WP42): from 52 + 480 to 12 before the Scaled by column at 52 + 922
    static constexpr float listRight = 962.0f;

    static float tagWidthOf(const juce::String& tag) { return std::ceil(coolsynth::kit::shapedWidth(coolsynth::kit::tagFont(), tag) + 10.0f); }

    /** Every name a slot's tag can take, numbered as far as its group goes, measured as the Matrix draws a tag. */
    void everyName()
    {
        beginTest("Every slot name a tag can take, numbered to its group's last, inside the grid's column");
        auto synth = std::make_unique<SynthAudioProcessor>();
        struct Group
        {
            int section, slot, most;
        };
        juce::String widest;
        float most = 0.0f;
        for (const auto& g : { Group { 0, 0, 3 }, Group { 1, 0, 3 }, Group { 3, 0, 6 }, Group { 3, 6, 6 } })
            for (const auto& t : typesOf(*synth, g.section, g.slot))
            {
                juce::StringArray words { names::shownType(g.section, t) + " " + juce::String(g.most) };
                if (g.section == 3 && g.slot == 0 && t == "Grain")
                    words.add("Grain FX " + juce::String(g.most)); // beside a Grain source
                for (const auto& w : words)
                {
                    const float width = tagWidthOf(w);
                    expect(tagLeft + width <= columnRight + 0.5f, "\"" + w + "\" " + juce::String(width, 0) + " wide ends at " + juce::String(tagLeft + width, 1)
                                                                       + ", past the column's " + juce::String(columnRight, 0));
                    if (width > most)
                    {
                        most = width;
                        widest = w;
                    }
                }
            }
        logMessage("the widest tag: \"" + widest + "\", " + juce::String(most, 0) + " wide, from 27 to " + juce::String(tagLeft + most, 1) + " of "
                   + juce::String(columnRight, 0));
    }

    /** "Wavetable 2", the longest source tag since "808 Snare & Clap 2" left (D590), routed, drawn in the grid and the list. */
    void drawn()
    {
        auto o = openLid();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& synth = *o->synth;
        auto& board = panel.board();
        auto& matrix = board.matrix();
        layerOf(synth, 0, { "Wavetable", "Wavetable", "" }, { "Ladder", "", "" }, { "", "", "", "", "", "" });
        panel.frameNow();
        const int lfo1 = static_cast<int>(coolsynth::synth::v3::ModSource::lfo1);
        auto target = settingNamed(synth, "pA.g2", "Position");
        auto& routings = board.rack().routings();
        if (target.isEmpty() || routings.add(0, lfo1, target, 0.3f) < 0)
        {
            logMessage("Position not routed (" + target + "): the second's first setting instead");
            target = "pA.g2.p1";
            expect(routings.add(0, lfo1, target, 0.3f) >= 0, "LFO 1 on the second Wavetable");
        }
        panel.frameNow();
        const auto tag = names::nameOf(synth.getValueTreeState(), "pA.g2");
        expectEquals(tag, juce::String("Wavetable 2"), "the slot's name by the rule");
        const auto setting = pv::settingNameOf(*synth.getValueTreeState().getParameter(target));

        beginTest("The grid: \"Wavetable 2\" and its setting inside the name column (to 207)");
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"));
        expect(panel.clickForMcp("matrix.grid").startsWith("Clicked"));
        panel.frameNow();
        bool seen = false;
        for (int r = 0; r < static_cast<int>(matrix.gridRows().size()); ++r)
        {
            const auto name = matrix.gridName(r);
            if (name.tag != tag)
                continue;
            seen = true;
            logMessage("grid: the tag \"" + name.tag + "\" " + name.tagBox.toString() + ", \"" + name.setting + "\" to " + juce::String(name.settingRight, 1));
            expect(name.tagBox.getRight() <= columnRight + 0.5f, "the tag ends at " + juce::String(name.tagBox.getRight(), 1));
            expect(name.settingRight <= columnRight + 0.5f, "its setting \"" + name.setting + "\" ends at " + juce::String(name.settingRight, 1));
        }
        expect(seen, "its grid row");
        drawnInside(board, matrix, tag, setting, columnRight, "the grid");

        beginTest("The list: the tag and its setting before the Scaled by column");
        expect(panel.clickForMcp("matrix.list").startsWith("Clicked"));
        panel.frameNow();
        drawnInside(board, matrix, tag, setting, listRight, "the list");
    }

    void drawnInside(coolsynth::panel::Board& board, coolsynth::panel::Matrix& matrix, const juce::String& tag, const juce::String& setting, float right,
                     const juce::String& view)
    {
        const float x0 = static_cast<float>(board.getLocalPoint(&matrix, juce::Point<int>()).x);
        bool tagSeen = false;
        for (const auto& d : drawnUnder(board, matrix))
        {
            if (d.kind == "tag" && d.text.startsWith("Wavetable"))
            {
                tagSeen = true;
                expectEquals(d.text, tag, view + ": the tag whole, no cut needed");
                logMessage(view + ": the tag \"" + d.text + "\" from " + juce::String(d.area.getX() - x0, 1) + " to " + juce::String(d.area.getRight() - x0, 1));
                expect(d.area.getRight() - x0 <= right + 0.5f, view + ": the tag ends at " + juce::String(d.area.getRight() - x0, 1) + ", past " + juce::String(right, 0));
            }
            if (d.kind == "text" && d.text == setting)
                expect(d.area.getRight() - x0 <= right + 0.5f, view + ": \"" + setting + "\" ends at " + juce::String(d.area.getRight() - x0, 1));
            // 0.18.0 (WP42): the list prints no tag; the target as words, "→ Wavetable … · setting", the tag's name whole in it
            if (view == "the list" && d.kind == "text" && d.text.contains(tag) && d.text.contains(juce::String(juce::CharPointer_UTF8("\xe2\x86\x92"))))
            {
                tagSeen = true;
                logMessage(view + ": \"" + d.text + "\" from " + juce::String(d.area.getX() - x0, 1) + " to " + juce::String(d.area.getRight() - x0, 1));
                expect(d.area.getRight() - x0 <= right + 0.5f, view + ": the words end at " + juce::String(d.area.getRight() - x0, 1) + ", past " + juce::String(right, 0));
            }
        }
        expect(tagSeen, view + ": the tag drawn");
    }
};

static RepairMatrixTagTests repairMatrixTagTests;

// ---- 5. A side tab by the MCP on a card with nothing hidden ----------------------------------------------------------------

class RepairArrowTests final : public juce::UnitTest
{
public:
    RepairArrowTests() : juce::UnitTest("Repair (0.11.0): a card's arrow by the MCP with nothing hidden: \"Not clicked: nothing hidden\"", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        nothingHidden(*o->panel, *o->synth);
        somethingHidden(*o->panel, *o->synth);
    }

private:
    /** The normal cards that show every setting, by their read_screen lines (WP39: their bigger arrow, .grow, dimmed;
        .arrow and .more are its aliases, not listed in the map). */
    static juce::StringArray cardsShowingAll(coolsynth::panel::UiMap& map)
    {
        juce::StringArray out;
        for (const auto& e : map.all())
            if (e.name.startsWith("card.") && e.name.endsWith(".grow") && ! e.name.contains(".opened") && e.valueText)
            {
                const auto card = e.name.dropLastCharacters(5);
                const auto line = lineOf(map, card);
                if (e.valueText().startsWith("button, the bigger arrow, dimmed: normal") && line.startsWith("card, ") && line.contains("(normal, ")
                    && ! line.contains(" hidden"))
                    out.add(card);
            }
        return out;
    }

    void nothingHidden(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("Factory Supersaw: a normal card showing every setting; its bigger arrow (and .arrow, .more) answer \"Not clicked: nothing hidden\", nothing opens");
        auto& board = panel.board();
        auto& rack = board.rack();
        // 0.12.0 (WP38): Supersaw's cards that showed every setting were its master Delay and Reverb in the shared
        // effects lane; the master effects' own lane (314) shows one knob of one of them now. The same Delay in layer A's
        // empty effects lane (870) shows all four
        put(synth, 0, 3, 0, "Delay");
        panel.frameNow();
        const auto cards = cardsShowingAll(board.map());
        logMessage("cards showing every setting: " + cards.joinIntoString(", ") + " (card.A.G1: " + lineOf(board.map(), "card.A.G1") + ")");
        expect(! cards.isEmpty(), "Supersaw has a card with nothing hidden");
        for (const auto& card : cards)
            for (const auto* part : { ".grow", ".arrow", ".more" })
            {
                rack.closeAll();
                panel.frameNow();
                const auto said = panel.clickForMcp(card + part);
                panel.frameNow();
                expect(said.startsWith("Not clicked") && said.containsIgnoreCase("nothing hidden"), card + part + ": " + said);
                expect(rack.unfolded().source() == nullptr, card + part + ": nothing opened (" + rack.unfoldedTitle() + ")");
            }
        rack.closeAll();
        panel.frameNow();
    }

    void somethingHidden(PanelEditor& panel, SynthAudioProcessor& synth)
    {
        beginTest("A card that hides settings still answers its arrow: wider in its row, then its full view (0.32.0)");
        auto& board = panel.board();
        auto& rack = board.rack();
        typical(synth);
        panel.frameNow();
        // WP39: a normal card hiding settings, its bigger arrow not dimmed ("button, the bigger arrow: normal, N hidden ...")
        juce::String card;
        for (const auto& e : board.map().all())
            if (card.isEmpty() && e.name.startsWith("card.") && e.name.endsWith(".grow") && ! e.name.contains(".opened") && e.valueText
                && e.valueText().startsWith("button, the bigger arrow: normal, "))
                card = e.name.dropLastCharacters(5);
        if (card.isEmpty())
        {
            logMessage("no normal card hiding settings on the typical sound: not checked");
            return;
        }
        rack.closeAll();
        panel.frameNow();
        const auto hiddenBefore = lineOf(board.map(), card + ".grow");
        const auto said = panel.clickForMcp(card + ".arrow");
        panel.frameNow();
        expect(said.startsWith("Clicked"), card + ".arrow (the bigger arrow's alias): " + said);
        // 0.32.0 (D647): the arrow widens the card in its row (four knobs a click) while the row has room, then opens its
        // full view; either way the click did something: fewer hidden, or opened
        expect(rack.unfolded().source() != nullptr || lineOf(board.map(), card + ".grow") != hiddenBefore,
               card + ": wider or opened after one click: " + lineOf(board.map(), card + ".grow"));
        for (int i = 0; i < 4 && rack.unfolded().source() == nullptr && lineOf(board.map(), card + ".grow").startsWith("button, the bigger arrow: normal, "); ++i)
        {
            expect(panel.clickForMcp(card + ".arrow").startsWith("Clicked"), card + ".arrow again");
            panel.frameNow();
        }
        logMessage(card + " after its arrow: " + lineOf(board.map(), card) + (rack.unfolded().source() != nullptr ? juce::String(" (full view)") : juce::String()));
        expect(rack.unfolded().source() != nullptr || ! lineOf(board.map(), card + ".grow").startsWith("button, the bigger arrow: normal, "),
               card + ": opened, or widened to show every setting: " + lineOf(board.map(), card + ".grow"));
        rack.closeAll();
        panel.frameNow();
    }
};

static RepairArrowTests repairArrowTests;

// ---- The pictures -----------------------------------------------------------------------------------------------------------

class RepairWordsSnapshotTests final : public juce::UnitTest
{
public:
    RepairWordsSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 repair): crowded Compressors, Src 3 > Cut", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The pictures, Ice and Fresh, beside the test program");
        auto o = openLid();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        for (int t = 1; t >= 0; --t)
        {
            const juce::String theme = t == 1 ? juce::String() : juce::String("-fresh"); // Ice first, the plain name (D521)
            o->panel->board().setSkin(t, true);
            compressors(*o, theme);
            src3Cut(*o, theme);
        }
        o->panel->board().setSkin(o->synth->panelTheme(), o->synth->panelValueMarks());
    }

private:
    void shoot(PanelEditor& panel, const juce::String& name)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto file = folder.getChildFile("panel-layout-" + name + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        expect(image.isValid(), name);
    }

    void compressors(Rig& o, const juce::String& theme)
    {
        auto& synth = *o.synth;
        auto& panel = *o.panel;
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        if (! synth.getViewState().lidOpen)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        const juce::StringArray six { "Compressor", "Compressor", "Compressor", "Compressor", "Compressor", "Compressor" };
        layerOf(synth, 0, { "VA", "VA", "VA" }, { "SVF", "SVF", "SVF" }, six);
        layerOf(synth, 1, { "VA", "VA", "VA" }, { "Formant", "Formant", "Formant" }, six);
        masterOf(synth, six);
        choose(synth, "pA.g2.combine", "Sync");
        choose(synth, "pA.g3.combine", "Sync");
        shoot(panel, "chain-crowded-compressors" + theme);
        logMessage("chain-crowded-compressors" + theme + ": " + panel.board().playStrip().pictureSays());
    }

    void src3Cut(Rig& o, const juce::String& theme)
    {
        auto& synth = *o.synth;
        auto& panel = *o.panel;
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        if (! synth.getViewState().lidOpen)
            (void) panel.clickForMcp("lid");
        (void) panel.clickForMcp("tab.layerA");
        typical(synth);
        panel.frameNow();
        const auto found = showG3ToCutoff(panel, g3ToCutoffId(synth));
        expect(found.knob != nullptr, "the Ladder's G3 To Cutoff shown");
        panel.board().setNotice({}, 1);
        if (found.knob != nullptr)
            (void) panel.hoverForMcp(found.name);
        shoot(panel, "src3-cut" + theme);
        logMessage("src3-cut" + theme + ": " + panel.board().hintLine().says());
        (void) panel.hoverForMcp("nothing");
        panel.board().rack().closeAll();
        panel.frameNow();
    }
};

static RepairWordsSnapshotTests repairWordsSnapshotTests;
