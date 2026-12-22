// 0.11.0, the combined bundle's words (WP34 bundle 3, docs/design/interface-packages/WP34-redesign-release-6-layout.md
// "The words (q9, q10)"; D518, D519, D523): names in place of slot codes on the whole panel, by one rule, "<layer> ·
// <name as the card shows it> · <setting>"; the name numbered ("VA 2") only where its group (a layer's sources, a
// layer's filters and shapers, a layer's effects, the master's effects) holds two or more of the type, in slot order; an
// empty slot "Source 2", "Filter 1", "Effect 3", "Master · Effect 2"; a Grain effect in a layer that also holds a Grain
// source "Grain FX" in these words (its card and its chip keep "Grain"). q9: the effect Drive shown as "Distortion"
// ("Dist" crowded), the shaper Drive as "Saturator" ("Sat"); shown words only, the stored "Drive" stays. The crowded
// chain's last step drops a chip to its first three letters ("Sam", "Wav"), widest first, never to a slot code.
// Untouched and checked here: the DAW's value text of a type. Since 0.30.0 cardWhere's words for the DAW's remote control
// pages, the MiniLab's screen and the DAW's parameter names use the panel's words too (HostNamesTests).
// Read through the map, the MCP's calls, the hint line, the menus, the notices, the undo history and the kit's list of
// drawn parts, so these fail at run time before the words change. Groups "Layout (0.11.0 b3): ...", the pictures
// "PanelSnapshot (0.11.0 b3): ...". The processors and editors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/SlotClipboard.h"
#include "interface/ViewState.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "midi/ControllerMap.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Announcer.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Part.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

namespace
{
    namespace b3w
    {
        namespace pv = coolsynth::parameters::v3;
        namespace clip = coolsynth::ui::clip;
        using coolsynth::controls::Knob;
        using coolsynth::panel::PlayStrip;

        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        // 0.25.0 (D604): the chain ends at the scope's box (its last chevron reaches the box's edge); was 590
        float chainEnd() { return PlayStrip::scopeBoxArea().getX(); }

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
        Rig openLid()
        {
            Rig o;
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

        juce::String helpOf(coolsynth::panel::Board& board, const juce::String& part)
        {
            auto* c = board.map().find(part);
            return c != nullptr ? c->getHelpText() : juce::String("(no " + part + ")");
        }

        juce::String titleOf(coolsynth::panel::Board& board, const juce::String& part)
        {
            auto* c = board.map().find(part);
            return c != nullptr ? c->getTitle() : juce::String("(no " + part + ")");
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

        /** Two of a type in every group of layer A and in the master: VA 1 and 2, Ladder 1 and 2, Chorus 1 and 2, Reverb 1
            and 2; layer B one of each. */
        void twoOfEach(SynthAudioProcessor& synth)
        {
            layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "Ladder", "" }, { "Chorus", "Chorus", "", "", "", "" });
            layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
            masterOf(synth, { "Reverb", "Reverb", "", "", "", "" });
        }

        juce::String typeOf(SynthAudioProcessor& synth, const juce::String& prefix)
        {
            if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type")))
                return t->getCurrentChoiceName();
            return "(no " + prefix + ".type)";
        }

        int typeIndexOf(SynthAudioProcessor& synth, const juce::String& prefix, const juce::String& type)
        {
            if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(prefix + ".type")))
                return t->choices.indexOf(type);
            return -1;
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

        void setTo(SynthAudioProcessor& synth, const juce::String& id, float value)
        {
            if (auto* p = synth.getValueTreeState().getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(value));
        }

        void gestured(juce::RangedAudioParameter& p, float value)
        {
            p.beginChangeGesture();
            p.setValueNotifyingHost(value);
            p.endChangeGesture();
        }

        juce::String parameterOf(coolsynth::panel::Board& board, const juce::String& part)
        {
            if (auto* k = dynamic_cast<Knob*>(board.map().find(part)))
                if (auto* p = k->parameter())
                    return p->getParameterID();
            return {};
        }

        /** True when the text holds a slot code as a word of its own: "G1" to "G3", "P1" to "P3", "I1" to "I6", "F1" to
            "F6" (the words this bundle takes off the panel). */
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

        juce::StringArray textsOf(const std::vector<coolsynth::panel::Menu::Shown>& rows)
        {
            juce::StringArray out;
            for (const auto& r : rows)
                out.add(r.text);
            return out;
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

        juce::StringArray drawnTexts(coolsynth::panel::Board& board, juce::Component& top, const juce::String& kind = "text")
        {
            juce::StringArray out;
            for (const auto& d : drawnUnder(board, top))
                if (d.kind == kind)
                    out.add(d.text);
            return out;
        }

        // ---- the chain's words as WP34 gives them ----------------------------------------------------------------------

        /** A chip's or a card's kind by its code: 0 a source, 1 a filter or shaper, 2 an effect (a layer's or the master's). */
        int kindOfCode(const juce::String& code)
        {
            return code.startsWith("G") ? 0 : code.startsWith("P") ? 1 : 2;
        }

        /** q9: the shown word of a stored type. */
        juce::String shownTypeOf(const juce::String& type, int kind)
        {
            if (type == "Drive")
                return kind == 1 ? "Saturator" : "Distortion";
            return type;
        }

        /** The crowded chain's short word of a stored type: "Sat", "Dist", else the approved list's. */
        juce::String crowdedNameOf(const juce::String& type, int kind)
        {
            if (type == "Drive")
                return kind == 1 ? "Sat" : "Dist";
            return PlayStrip::shortNameOf(type);
        }

        /** 0.25.0 (D604): a chip's one line in the designer's Inter SemiBold 10 (PlayStrip.cpp's chipFont): the width of
            `words` in it. Was a crowded chip's width in the 11. */
        float crowdedWidthOf(const juce::String& words)
        {
            const auto font = coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 10.0f);
            return coolsynth::kit::shapedWidth(font, words);
        }

        /** 0.25.0 (D604): the room for a chip's line, inside its 2 edge and its padding a side (8, 3 once the chips are 70
            or narrower), as PlayStrip.cpp's layOutChain gives it. */
        float chipInnerOf(float chipWidth) { return chipWidth - 2.0f * 2.0f - 2.0f * (chipWidth > 70.0f ? 8.0f : 3.0f); }

        /** A chip's word as the chain shows it (0.25.0): its type as shown, Lo-Fi lettered "LoFi". */
        juce::String chipWordOf(const juce::String& stored, int kind)
        {
            const auto word = shownTypeOf(stored, kind);
            return word == "Lo-Fi" ? juce::String("LoFi") : word;
        }

        juce::String firstThree(const juce::String& name) { return name.substring(0, 3); }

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

        /** A chip's stored type, by its card ("A.P1" is pA.p1's, "M.F2" f2's); empty for the Amp. */
        juce::String storedTypeOfCard(SynthAudioProcessor& synth, const juce::String& card)
        {
            const auto owner = card.upToFirstOccurrenceOf(".", false, false), code = card.fromFirstOccurrenceOf(".", false, false);
            if (code == "AMP" || code.isEmpty())
                return {};
            const auto prefix = owner == "M" ? code.toLowerCase() : "p" + owner + "." + code.toLowerCase();
            return typeOf(synth, prefix);
        }

        const PlayStrip::Chip* chipOf(const PlayStrip::Chain& chain, const juce::String& card)
        {
            for (const auto& c : chain.chips)
                if (c.card == card)
                    return &c;
            return nullptr;
        }

        juce::var request(int id, const juce::String& method, const juce::var& params = {})
        {
            auto* o = new juce::DynamicObject();
            o->setProperty("jsonrpc", "2.0");
            o->setProperty("id", id);
            o->setProperty("method", method);
            if (! params.isVoid())
                o->setProperty("params", params);
            return juce::var(o);
        }

        juce::String firstText(const juce::var& response) { return response["result"]["content"][0]["text"].toString(); }
    }
}

using namespace b3w;

// ---- The rule: names on the hint line, the cards' titles and read_screen ------------------------------------------------

class LayoutWordsNamesTests final : public juce::UnitTest
{
public:
    LayoutWordsNamesTests() : juce::UnitTest("Layout (0.11.0 b3): one rule for a part's name, numbered per group", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Two of a type in every group: the hint line names the part as its card does, no slot code");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        twoOfEach(synth);
        panel.frameNow();

        struct Case
        {
            const char* card;
            const char* where; // "<layer> · <name>"
            const char* name;  // as the card heads it
        };
        const Case cases[] {
            { "card.A.G1", "A \xc2\xb7 VA 1", "VA 1" },          { "card.A.G2", "A \xc2\xb7 VA 2", "VA 2" },
            { "card.A.P1", "A \xc2\xb7 Ladder 1", "Ladder 1" },  { "card.A.P2", "A \xc2\xb7 Ladder 2", "Ladder 2" },
            { "card.A.I1", "A \xc2\xb7 Chorus 1", "Chorus 1" },  { "card.A.I2", "A \xc2\xb7 Chorus 2", "Chorus 2" },
            { "card.M.F1", "Master \xc2\xb7 Reverb 1", "Reverb 1" }, { "card.M.F2", "Master \xc2\xb7 Reverb 2", "Reverb 2" },
        };
        for (const auto& c : cases)
        {
            const juce::String card(c.card), where(juce::CharPointer_UTF8(c.where)), name(c.name);
            beginTest(card + ": " + where);
            auto* knob = dynamic_cast<Knob*>(map.find(card + ".knob.1"));
            // WP39: a card folded by the lane has no knob
            expect(knob != nullptr || lineOf(map, card).startsWith("card, " + name + " (folded"), card + ".knob.1 shows");
            if (knob != nullptr)
            {
                const auto place = rack.placeOf(*knob);
                expect(place.has_value(), "the knob has a place");
                if (place.has_value())
                {
                    expectEquals(place->where, where, "its place's words");
                    const auto described = rack.describe(*place);
                    expect(described.startsWith(where + dot + place->setting.name + ":"), "describe(): " + described);
                    const auto hint = hintOver(panel, card + ".knob.1");
                    expect(hint.startsWith(where + dot + place->setting.name + ":"), "the hint line: " + hint);
                    expect(! hasSlotCode(hint.upToFirstOccurrenceOf(":", false, false)), "no slot code: " + hint);
                }
            }
            expectEquals(titleOf(board, card), where, "the card's accessible title");
            // 0.12.0 (WP38): the master effects have their own lane (314 wide): of two Reverbs one shows a knob and one
            // is folded by the lane (WP39: was "very narrow"), and a folded card's hint says what its click does
            const bool slim = lineOf(map, card).startsWith("card, " + name + " (folded");
            expect(! slim || card.startsWith("card.M."), card + ": only a master card folded here");
            // 0.29.0 (D634): "<where> · folded · click: open" (was "click: unfold")
            expectEquals(helpOf(board, card), slim ? where + dot + "folded" + dot + "click: open" : where, "the card's hint");
            const auto line = lineOf(map, card);
            expect(line.startsWith("card, " + name + " ("), "read_screen's card line: " + line);
            expect(helpOf(board, card + ".type").startsWith(where + dot), "its type's hint: " + helpOf(board, card + ".type"));
        }

        beginTest("A single type is not numbered: B's VA, SVF and Chorus");
        expect(panel.clickForMcp("tab.layerB").startsWith("Clicked"));
        panel.frameNow();
        for (const auto& [card, where] : { std::pair<const char*, const char*> { "card.B.G1", "B \xc2\xb7 VA" },
                                           std::pair<const char*, const char*> { "card.B.P1", "B \xc2\xb7 SVF" },
                                           std::pair<const char*, const char*> { "card.B.I1", "B \xc2\xb7 Chorus" } })
        {
            const juce::String w { juce::CharPointer_UTF8(where) };
            expectEquals(titleOf(board, card), w, juce::String(card) + "'s title");
            const auto hint = hintOver(panel, juce::String(card) + ".knob.1");
            expect(hint.startsWith(w + dot), juce::String(card) + ": " + hint);
        }
        expect(panel.clickForMcp("tab.layerA").startsWith("Clicked"));
        panel.frameNow();

        beginTest("read_screen's rows: each card by its name, no code");
        {
            const auto sources = rack.row(0).says(), filters = rack.row(1).says(), effects = rack.row(2).says();
            logMessage(sources);
            logMessage(filters);
            logMessage(effects);
            expect(sources.startsWith("Sources: VA 1 (") && sources.contains("VA 2 ("), sources);
            expect(filters.contains("Ladder 1 (") && filters.contains("Ladder 2 ("), filters);
            expect(effects.contains("Chorus 2 (") && effects.contains("Reverb 2 ("), effects);
            for (const auto* old : { "G1 VA", "G2 VA", "P1 Ladder", "P2 Ladder", "I2 Chorus", "F2 Reverb" })
            {
                expect(! sources.contains(old) && ! filters.contains(old) && ! effects.contains(old), juce::String("no \"") + old + "\"");
                expect(! panel.describeForMcp(true).contains(juce::String(": card, ") + old), juce::String("read_screen: no card, ") + old);
            }
        }

        beginTest("Empty slots: Source 3, Filter 3, Effect 3, the master's Effect 3");
        for (const auto& [card, words] : { std::pair<const char*, const char*> { "card.A.G3", "Source 3" },
                                           std::pair<const char*, const char*> { "card.A.P3", "Filter 3" },
                                           std::pair<const char*, const char*> { "card.A.I3", "Effect 3" },
                                           std::pair<const char*, const char*> { "card.M.F3", "Effect 3" } })
        {
            const juce::String name(card), w(words);
            auto* c = map.find(name);
            expect(c != nullptr, name + " named while empty");
            if (c == nullptr)
                continue;
            expectEquals(c->getHelpText(), w + ": empty", name + "'s hint (was \"G2: empty\")");
            expect(c->getTitle().contains(w) && ! hasSlotCode(c->getTitle()), name + "'s title: " + c->getTitle());
            if (name.startsWith("card.M"))
                expect(c->getTitle().startsWith("Master" + dot + w), name + ": the master's: " + c->getTitle());
            const auto line = lineOf(map, name);
            expect(line.contains(w) && ! hasSlotCode(line.upToFirstOccurrenceOf("(", false, false)), name + "'s line: " + line);
        }

        beginTest("The type list's head: the card's name, an empty slot's words");
        {
            auto& menu = board.menu();
            const auto headOf = [&](int row, int place, const juce::String& card)
            {
                juce::String head;
                if (auto* c = map.find(card))
                {
                    rack.showTypeList(rack.viewOf(row, place), *c);
                    panel.frameNow();
                    head = menu.showing() ? menu.spec().head : juce::String("(no list)");
                    menu.close();
                    panel.frameNow();
                }
                return head;
            };
            expectEquals(headOf(0, 1, "card.A.G2"), "VA 2" + dot + "Type", "VA 2's");
            expectEquals(headOf(0, 2, "card.A.G3"), "Source 3" + dot + "Type", "an empty source slot's (was \"G3 · Type\")");
            expectEquals(headOf(1, 2, "card.A.P3"), "Filter 3" + dot + "Type", "an empty filter slot's");
        }

        beginTest("The opened card and its bigger arrow name the card");
        // 0.32.0 (D647): the arrow widens the card in its row while the row has room, then opens its full view
        expect(panel.clickForMcp("card.A.G2.grow").startsWith("Clicked"), "VA 2's bigger arrow");
        panel.frameNow();
        for (int i = 0; i < 4 && rack.unfolded().source() == nullptr; ++i)
        {
            expect(panel.clickForMcp("card.A.G2.grow").startsWith("Clicked"), "VA 2's bigger arrow again");
            panel.frameNow();
        }
        expect(rack.unfolded().source() != nullptr, "VA 2's full view once its row cannot widen it: " + lineOf(map, "card.A.G2"));
        expect(lineOf(map, "card.A.G2.opened").startsWith("full view, A" + dot + "VA 2, "), lineOf(map, "card.A.G2.opened"));
        expectEquals(rack.unfoldedTitle(), "A" + dot + "VA 2", "the opened card's title");
        rack.closeAll();
        panel.frameNow();
        expect(helpOf(board, "card.A.G2.grow").startsWith("A" + dot + "VA 2" + dot), "the bigger arrow's hint: " + helpOf(board, "card.A.G2.grow"));

        beginTest("A ring's hint names the target by its card's name");
        {
            auto& routings = rack.routings();
            const auto target = parameterOf(board, "card.A.G2.knob.1");
            expect(target.isNotEmpty(), "VA 2's first knob");
            expect(routings.add(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1), target, 0.3f) >= 0, "LFO 1 on it");
            panel.frameNow();
            for (const auto& row : routings.rows())
                if (row.targetId == target)
                {
                    expect(row.targetName.startsWith("A" + dot + "VA 2" + dot), "the routing's target: " + row.targetName);
                    expect(! hasSlotCode(row.targetName), row.targetName);
                    const auto words = rack.ringWords(row);
                    expect(words.contains("A" + dot + "VA 2" + dot), "the ring's hint: " + words);
                    expect(! hasSlotCode(words), words);
                }
        }
    }
};

static LayoutWordsNamesTests layoutWordsNamesTests;

// ---- The knob's menu and box, the slot menu -------------------------------------------------------------------------------

class LayoutWordsMenusTests final : public juce::UnitTest
{
public:
    LayoutWordsMenusTests() : juce::UnitTest("Layout (0.11.0 b3): the knob's menu and box, the slot menu, Swap with", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        auto& menu = board.menu();
        twoOfEach(synth);
        panel.frameNow();

        beginTest("The knob's menu head: \"A · VA 2 · <setting>\", no code");
        {
            expect(panel.clickForMcp("card.A.G2.knob.1.menu").startsWith("Clicked"), "VA 2's first knob's menu");
            panel.frameNow();
            const auto head = menu.showing() ? menu.spec().head : juce::String("(no menu)");
            logMessage("the knob menu's head: " + head);
            expect(head.startsWith("A" + dot + "VA 2" + dot) && ! hasSlotCode(head), head);
            menu.close();
            panel.frameNow();
            // WP39: two master effects: the lane folds one; Reverb 2 opened by its Open (0.29.0: folded 68, the bigger
            // arrow gone from a folded card)
            if (auto* reverb = map.find("card.M.F2"); reverb != nullptr && reverb->getWidth() <= 68)
                expect(panel.clickForMcp("card.M.F2.open").startsWith("Clicked"), "Reverb 2's Open");
            panel.frameNow();
            expect(panel.clickForMcp("card.M.F2.knob.1.menu").startsWith("Clicked"), "Reverb 2's first knob's menu");
            panel.frameNow();
            const auto master = menu.showing() ? menu.spec().head : juce::String("(no menu)");
            expect(master.startsWith("Master" + dot + "Reverb 2" + dot) && ! hasSlotCode(master), master);
            menu.close();
            panel.frameNow();
        }

        beginTest("The knob's box: its head, its line and its words name the card (\"DETUNE  B · VA 2\")");
        {
            expect(panel.clickForMcp("card.A.G2.knob.1.name").startsWith("Clicked"), "VA 2's first knob's name");
            panel.frameNow();
            auto& box = rack.box();
            expect(box.isOpen(), "the box open");
            expectEquals(box.place().where, "A" + dot + "VA 2", "its place");
            expect(lineOf(map, "box").startsWith("the box of A" + dot + "VA 2" + dot), lineOf(map, "box"));
            expect(box.says().startsWith("A" + dot + "VA 2" + dot), box.says());
            const auto texts = drawnTexts(board, box);
            logMessage("the box's words: " + texts.joinIntoString(" | "));
            bool named = false, coded = false;
            for (const auto& t : texts)
            {
                named = named || t.containsIgnoreCase("VA 2");
                coded = coded || t.containsIgnoreCase("G2 VA") || hasSlotCode(t.toUpperCase());
            }
            expect(named, "the head names VA 2");
            expect(! coded, "no code in the box");
            box.close();
            panel.frameNow();
        }

        beginTest("The slot menu's head, Change type and Swap with: names, empty slots by their words");
        {
            expect(panel.clickForMcp("card.A.P2.menu").startsWith("Clicked"), "Ladder 2's slot menu");
            panel.frameNow();
            expectEquals(menu.spec().head, "A" + dot + "Ladder 2", "its head (was \"A · P2 Ladder\")");
            expect(menu.openRowNamed("Swap with"), "Swap with opens");
            const auto partners = textsOf(menu.subRows());
            logMessage("Swap with: " + partners.joinIntoString(" | "));
            expect(partners.contains("A" + dot + "Ladder 1"), "A's other Ladder");
            expect(partners.contains("A" + dot + "Filter 3 (empty)"), "A's empty third (was \"A · P3 (empty)\")");
            expect(partners.contains("B" + dot + "SVF"), "B's SVF");
            expect(partners.contains("B" + dot + "Filter 2 (empty)"), "B's empty second");
            for (const auto& p : partners)
                expect(! hasSlotCode(p), "no code: " + p);
            menu.close();
            panel.frameNow();

            expect(panel.clickForMcp("card.M.F2.menu").startsWith("Clicked"), "Reverb 2's slot menu");
            panel.frameNow();
            expectEquals(menu.spec().head, "Master" + dot + "Reverb 2", "the master's head (was \"Master · F2 Reverb\")");
            expect(menu.openRowNamed("Swap with"), "Swap with opens");
            const auto effects = textsOf(menu.subRows());
            logMessage("Swap with: " + effects.joinIntoString(" | "));
            expect(effects.contains("Master" + dot + "Reverb 1"), "the master's other Reverb");
            expect(effects.contains("Master" + dot + "Effect 3 (empty)"), "the master's empty third (was \"Master · F3 (empty)\")");
            expect(effects.contains("A" + dot + "Chorus 1"), "A's Chorus 1");
            expect(effects.contains("A" + dot + "Effect 3 (empty)"), "A's empty third effect");
            for (const auto& p : effects)
                expect(! hasSlotCode(p), "no code: " + p);
            menu.close();
            panel.frameNow();
        }
    }
};

static LayoutWordsMenusTests layoutWordsMenusTests;

// ---- Notices, the clipboard and the undo history ---------------------------------------------------------------------------

class LayoutWordsNoticesTests final : public juce::UnitTest
{
public:
    LayoutWordsNoticesTests() : juce::UnitTest("Layout (0.11.0 b3): notices, the clipboard's words and the undo names", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        clip::keepInProgramForTesting();
        clip::setText({});
        typical(synth);
        layerOf(synth, 0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        panel.frameNow();
        const auto notice = [&] { return board.hintLine().noticeNow(); };
        const auto pick = [&](const juce::String& menuName, const juce::String& row)
        {
            board.setNotice({}, 1);
            (void) panel.clickForMcp(menuName);
            panel.frameNow();
            const auto said = panel.clickForMcp(menuName + "." + row);
            panel.frameNow();
            return said;
        };

        beginTest("Copy, Copy with modulation, Reset and Delete: \"Copied A · Ladder\", \"Deleted A · Ladder\"");
        expect(pick("card.A.P1.menu", "Copy").startsWith("Clicked"), "Copy");
        expectEquals(notice(), "Copied A" + dot + "Ladder", "the notice (was \"Copied A · P1 Ladder\")");
        expect(board.rack().routings().add(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1), "pA.p1.p1", 0.3f) >= 0, "LFO 1 on the Cutoff");
        panel.frameNow();
        expect(pick("card.A.P1.menu", "Copy with modulation").startsWith("Clicked"), "Copy with modulation");
        expect(notice().startsWith("Copied A" + dot + "Ladder with "), notice());
        expect(pick("card.A.P1.menu", "Reset").startsWith("Clicked"), "Reset");
        expectEquals(notice(), "Reset A" + dot + "Ladder", "the notice");
        expect(! hasSlotCode(synth.getUndoLabel()), "the undo name: " + synth.getUndoLabel());
        expect(synth.undo());
        panel.frameNow();
        expect(pick("card.A.P1.menu", "Delete").startsWith("Clicked"), "Delete (0.33.0; was Clear)");
        expect(notice().startsWith("Deleted A" + dot + "Ladder"), notice());
        expectEquals(synth.getUndoLabel(), "Clear A" + dot + "Ladder", "the undo name (was \"Clear A · P1\")");
        expect(synth.undo());
        panel.frameNow();

        beginTest("Ctrl+C over a card: \"Copied A · Ladder\"");
        board.setNotice({}, 1);
        board.pointAtForTesting(board.map().find("card.A.P1"));
        expect(panel.keyPressed(juce::KeyPress('c', juce::ModifierKeys::commandModifier, 0)), "Ctrl+C taken");
        expectEquals(notice(), "Copied A" + dot + "Ladder");
        board.pointAtForTesting(nullptr);

        beginTest("A card dragged onto another: \"Swapped A · Noise and A · VA\", no code");
        board.setNotice({}, 1);
        const auto dropped = panel.dragForMcp("card.A.G2.drag", "card.A.G1", true);
        expect(dropped.startsWith("Dragged"), dropped);
        panel.frameNow();
        expect(notice().contains("Swapped ") && notice().contains("A" + dot + "VA") && notice().contains("A" + dot + "Noise") && ! hasSlotCode(notice()), notice());
        expect(! hasSlotCode(synth.getUndoLabel()), "the undo name: " + synth.getUndoLabel());
        expect(synth.undo());
        panel.frameNow();

        beginTest("Paste: \"Pasted A · Ladder into B · Filter 2\"; its undo name");
        {
            const auto text = clip::copy(synth, { clip::Spot::Kind::filter, 0, 1 }, false);
            juce::String said;
            expect(clip::paste(synth, text, { clip::Spot::Kind::filter, 1, 2 }, said), said);
            expectEquals(said, "Pasted A" + dot + "Ladder into B" + dot + "Filter 2", "the notice (was \"Pasted A · P1 Ladder into B · P2\")");
            expect(! hasSlotCode(synth.getUndoLabel()), "the undo name: " + synth.getUndoLabel());
            expect(synth.undo());
        }

        beginTest("Paste refused: \"<place> takes no <type as shown>\", where a slot takes fewer types than another");
        {
            using K = clip::Spot::Kind;
            bool reached = false;
            const std::vector<std::pair<K, int>> groups { { K::source, 3 }, { K::filter, 3 }, { K::insert, 6 }, { K::master, 6 } };
            for (const auto& [kind, count] : groups)
                for (int from = 1; from <= count && ! reached; ++from)
                    for (int to = 1; to <= count && ! reached; ++to)
                    {
                        const clip::Spot a { kind, 0, from }, b { kind, 1, to };
                        const auto ta = clip::Spot(a).prefix(), tb = clip::Spot(b).prefix();
                        auto* typeA = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(ta + ".type"));
                        auto* typeB = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(tb + ".type"));
                        if (typeA == nullptr || typeB == nullptr)
                            continue;
                        for (int i = 1; i < typeA->choices.size() && ! reached; ++i)
                            if (! typeB->choices.contains(typeA->choices[i]))
                            {
                                reached = true;
                                put(synth, 0, kind == K::source ? 0 : kind == K::filter ? 1 : 3, (kind == K::master ? 5 : -1) + from, typeA->choices[i]);
                                juce::String said;
                                expect(! clip::paste(synth, clip::copy(synth, a, false), b, said), "refused");
                                logMessage("refused: " + said);
                                expect(said.startsWith("Paste: ") && said.contains(" takes no ") && ! hasSlotCode(said), said);
                                expect(! said.endsWith(" Drive"), "the type as shown: " + said);
                                typical(synth);
                            }
                    }
            if (! reached)
                logMessage("every slot of a kind takes the same types: \"takes no\" is not reached by a paste");
        }

        beginTest("Swap: \"Swap A · VA and B · Source 2\", the undo name");
        {
            layerOf(synth, 0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
            layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "Chorus", "", "", "", "", "" });
            juce::String said;
            expect(clip::swap(synth, { clip::Spot::Kind::source, 0, 1 }, { clip::Spot::Kind::source, 1, 2 }, said), said);
            expectEquals(synth.getUndoLabel(), "Swap A" + dot + "VA and B" + dot + "Source 2", "the undo name (was \"Swap A · G1 and B · G2\")");
            expect(said.startsWith("Swapped A" + dot + "VA and B" + dot + "Source 2"), said);
            expect(synth.undo());
            panel.frameNow();
        }

        beginTest("A setting's step: \"B · SVF · Cutoff\", the \"B · \" lead kept; Undo says it with its layer");
        {
            auto* cutoff = synth.getValueTreeState().getParameter("pB.p1.p1");
            expect(cutoff != nullptr);
            if (cutoff != nullptr)
            {
                gestured(*cutoff, cutoff->getValue() > 0.5f ? 0.2f : 0.8f);
                const auto label = synth.getUndoLabel();
                expectEquals(label, "B" + dot + "SVF" + dot + coolsynth::parameters::v3::settingNameOf(*cutoff), "the step (was \"B · P1 SVF · Cutoff\")");
                const auto words = board.stepWords(false);
                expect(words.startsWith("Undo: B" + dot + "SVF" + dot) && words.contains("(in layer B)"), words);
                expect(synth.undo());
            }
            layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
            panel.frameNow();
            if (auto* second = synth.getValueTreeState().getParameter(parameterOf(board, "card.A.G2.knob.1")))
            {
                gestured(*second, second->getValue() > 0.5f ? 0.2f : 0.8f);
                expect(synth.getUndoLabel().startsWith("A" + dot + "VA 2" + dot), "numbered: " + synth.getUndoLabel());
                expect(synth.undo());
            }
        }

        beginTest("A change of type: \"Type VA\" (the slot as it showed)");
        {
            layerOf(synth, 0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
            panel.frameNow();
            model.setSlotType(0, 0, 0, typeIndexOf(synth, "pA.g1", "Sample"));
            expectEquals(synth.getUndoLabel(), juce::String("Type VA"), "the undo name (was \"Type G1\")");
            expect(synth.undo());
            panel.frameNow();
        }
    }
};

static LayoutWordsNoticesTests layoutWordsNoticesTests;

// ---- The Matrix ---------------------------------------------------------------------------------------------------------------

class LayoutWordsMatrixTests final : public juce::UnitTest
{
public:
    LayoutWordsMatrixTests() : juce::UnitTest("Layout (0.11.0 b3): the Matrix's tags, box head and target names", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& matrix = board.matrix();
        auto& routings = board.rack().routings();
        twoOfEach(synth);
        panel.frameNow();
        const int lfo1 = static_cast<int>(coolsynth::synth::v3::ModSource::lfo1);
        const juce::String va2 = parameterOf(board, "card.A.G2.knob.1"), ladder = "pA.p1.p1", reverb2 = "f2.p1";
        expect(va2.isNotEmpty(), "VA 2's first setting");
        expect(routings.add(0, lfo1, va2, 0.3f) >= 0, "LFO 1 on VA 2");
        expect(routings.add(0, lfo1, ladder, 0.3f) >= 0, "LFO 1 on Ladder 1");
        const bool masterRoute = routings.add(0, lfo1, reverb2, 0.3f) >= 0;
        if (! masterRoute)
            logMessage("no route onto f2.p1 from layer A: the master's tag is not checked");
        panel.frameNow();

        beginTest("The routings' target names: \"A · VA 2 · …\", \"Master · Reverb 2 · …\"; the tags keep the codes for the MCP");
        const auto expectedName = [&](const juce::String& id)
        {
            return id == va2 ? juce::String("VA 2") : id == ladder ? juce::String("Ladder 1") : id == reverb2 ? juce::String("Reverb 2") : juce::String();
        };
        for (const auto& row : routings.rows())
        {
            if (expectedName(row.targetId).isEmpty())
                continue;
            const auto owner = row.targetId == reverb2 ? juce::String("Master") : juce::String("A");
            expect(row.targetName.startsWith(owner + dot + expectedName(row.targetId) + dot), "its target name: " + row.targetName);
            expect(hasSlotCode(row.targetTag), "the tag keeps the code (matrix.cell.* by codes): " + row.targetTag);
        }

        beginTest("The grid: each tag the slot's name, no type line over the setting");
        expect(panel.clickForMcp("tab.matrix").startsWith("Clicked"));
        expect(panel.clickForMcp("matrix.grid").startsWith("Clicked"));
        panel.frameNow();
        juce::StringArray gridTags;
        for (int r = 0; r < static_cast<int>(matrix.gridRows().size()); ++r)
        {
            const auto name = matrix.gridName(r);
            const int line = matrix.gridRows()[static_cast<std::size_t>(r)].line;
            if (name.tag.isEmpty() || line < 0 || line >= static_cast<int>(matrix.lines().size()))
                continue;
            const auto id = matrix.lines()[static_cast<std::size_t>(line)].row.targetId;
            gridTags.add(name.tag);
            expect(! hasSlotCode(name.tag), "a tag, not a code: " + name.tag);
            if (const auto wanted = expectedName(id); wanted.isNotEmpty())
            {
                expectEquals(name.tag, wanted, id + "'s tag");
                expect(name.type.isEmpty(), id + ": no type line over the setting (it would repeat): " + name.type);
            }
        }
        logMessage("the grid's tags: " + gridTags.joinIntoString(", "));

        const auto checkDrawnTags = [&](const juce::String& view, const juce::String& wanted)
        {
            const auto shot = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
            const auto& c = board.skin().colours;
            juce::StringArray tags;
            for (const auto& d : drawnUnder(board, matrix))
            {
                if (d.kind != "tag")
                    continue;
                tags.add(d.text);
                expect(! hasSlotCode(d.text), view + ": a drawn tag, not a code: " + d.text);
                // the tag's colour by the slot's kind: sampled inside its left edge, on its middle line
                const auto at = juce::Point<int>(juce::roundToInt(d.area.getX() + 2.5f), juce::roundToInt(d.area.getCentreY()));
                // a tag scrolled to the foot is drawn but cut: by every component holding it, and in the grid by the
                // rows' window the Matrix clips its paint to (Grid::top to 10 above its foot, Matrix.cpp's gridArea)
                auto shows = board.getLocalBounds();
                for (const juce::Component* up = d.by; up != nullptr && up != &board; up = up->getParentComponent())
                    shows = shows.getIntersection(board.getLocalArea(up, up->getLocalBounds()));
                if (view == "the grid")
                {
                    using G = coolsynth::panel::Matrix::Grid;
                    shows = shows.getIntersection(board.getLocalArea(&matrix, juce::Rectangle<int>(0, G::top, matrix.getWidth(),
                                                                                                   matrix.getHeight() - G::top - G::bottomGap)));
                }
                // the list's rows are clipped to their own area (matrix.rows) as well: since 0.12.2 its two effects
                // headings put Reverb 2's row past that area's foot
                else if (auto* rows = board.map().find("matrix.rows"))
                    shows = shows.getIntersection(board.getLocalArea(rows, rows->getLocalBounds()));
                if (! shows.contains(d.area.toNearestInt()))
                {
                    logMessage(view + ": " + d.text + " at " + d.area.toString() + " cut by its holder (" + shows.toString() + "), not sampled");
                    continue;
                }
                // nor one under another section (the keys' row lies over the Matrix's foot)
                if (auto* top = board.getComponentAt(at); top == nullptr || ! (top == &matrix || matrix.isParentOf(top)))
                {
                    logMessage(view + ": " + d.text + " at " + at.toString() + " lies under another part, not sampled");
                    continue;
                }
                const auto px = shot.getPixelAt(at.x, at.y);
                const auto near = [&](juce::Colour want)
                {
                    return std::abs(px.getRed() - want.getRed()) <= 12 && std::abs(px.getGreen() - want.getGreen()) <= 12 && std::abs(px.getBlue() - want.getBlue()) <= 12;
                };
                if (d.text.startsWith("VA"))
                    expect(near(c.source), view + ": " + d.text + " in the sources' colour: " + px.toDisplayString(false));
                else if (d.text.startsWith("Ladder"))
                    expect(near(c.filter), view + ": " + d.text + " in the filters' colour: " + px.toDisplayString(false));
                else if (d.text.startsWith("Reverb") || d.text.startsWith("Chorus"))
                    expect(near(c.effect), view + ": " + d.text + " in the effects' colour: " + px.toDisplayString(false) + " at " + at.toString()
                                               + " (the tag " + d.area.toString() + ", the Matrix " + matrix.getBounds().toString() + ")");
            }
            logMessage(view + "'s drawn tags: " + tags.joinIntoString(", "));
            expect(tags.contains(wanted), view + ": " + wanted + "'s tag drawn");
        };
        // 0.22.0 (D591): on the Matrix tab the modulation section lies under the grid, whose rows' window shows fewer rows;
        // each routing's row is brought into view first, its tag drawn there
        for (const auto& [id, tag] : { std::pair { va2, juce::String("VA 2") }, std::pair { ladder, juce::String("Ladder 1") }, std::pair { reverb2, juce::String("Reverb 2") } })
        {
            if (id == reverb2 && ! masterRoute)
                continue;
            int line = -1;
            for (int i = 0; i < static_cast<int>(matrix.lines().size()) && line < 0; ++i)
                if (matrix.lines()[static_cast<std::size_t>(i)].row.targetId == id)
                    line = i;
            expect(line >= 0, tag + "'s routing in the Matrix");
            if (line < 0)
                continue;
            matrix.bringIntoView(line);
            panel.frameNow();
            checkDrawnTags("the grid, " + tag + " in view", tag);
        }

        beginTest("The box head of a selected routing: \"Master · Reverb 2\", not \"M · F2 Reverb\"");
        if (masterRoute)
        {
            juce::String cellName;
            for (const auto& cell : matrix.gridCells())
                if (cell.kind == coolsynth::panel::Matrix::GridCell::Kind::knob && cell.line >= 0 && cell.line < static_cast<int>(matrix.lines().size())
                    && matrix.lines()[static_cast<std::size_t>(cell.line)].row.targetId == reverb2)
                    for (const auto& e : map.all())
                        if (e.name.startsWith("matrix.cell.") && map.find(e.name) == cell.part)
                            cellName = e.name;
            expect(cellName.isNotEmpty(), "the Reverb 2 routing's cell by name");
            if (cellName.isNotEmpty())
            {
                expect(panel.clickForMcp(cellName).startsWith("Clicked"), cellName);
                panel.frameNow();
                expect(matrix.boxOpen(), "its box open");
                bool head = false, coded = false;
                for (const auto& t : drawnTexts(board, matrix))
                {
                    head = head || t.containsIgnoreCase("Master" + dot + "Reverb 2");
                    coded = coded || t.containsIgnoreCase("M" + dot + "F2") || t.containsIgnoreCase("F2 Reverb");
                }
                expect(head, "the box's head names the master's Reverb 2");
                expect(! coded, "no code in the Matrix's words");
            }
        }

        // 0.18.0 (WP42): the list prints the target as the designer's words, "→ VA 2 · Detune", in the ink (no tag)
        beginTest("The list: the slots' names the same, in the target's words");
        expect(panel.clickForMcp("matrix.list").startsWith("Clicked"));
        panel.frameNow();
        {
            juce::StringArray targets;
            for (const auto& d : drawnUnder(board, matrix))
                if (d.kind == "text" && d.text.startsWith(juce::String(juce::CharPointer_UTF8("\xe2\x86\x92 "))))
                {
                    targets.add(d.text);
                    expect(! hasSlotCode(d.text.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf(dot, false, false)), "the list: a name, not a code: " + d.text);
                }
            logMessage("the list's targets: " + targets.joinIntoString(" | "));
            const auto named = [&targets](const juce::String& name)
            {
                for (const auto& t : targets)
                    if (t.contains(juce::String(juce::CharPointer_UTF8("\xe2\x86\x92 ")) + name + dot))
                        return true;
                return false;
            };
            expect(named("VA 2"), "the list: VA 2 named");
            expect(named("Ladder 1"), "the list: Ladder 1 named");
            if (masterRoute)
                expect(named("Reverb 2"), "the list: Reverb 2 named");
        }
    }
};

static LayoutWordsMatrixTests layoutWordsMatrixTests;

// ---- The idle words -------------------------------------------------------------------------------------------------------------

class LayoutWordsIdleTests final : public juce::UnitTest
{
public:
    LayoutWordsIdleTests() : juce::UnitTest("Layout (0.11.0 b3): the idle words name slots by their names", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        const auto part = pv::Part::a;
        typical(synth);
        panel.frameNow();
        const auto idle = [&](const juce::String& id) { return model.idleOf(id); };
        const auto envKnob = pv::voiceParameterId(part, "env2ToP1");

        // 0.31.0: EG int moves every Ladder, SVF and Diode of the layer, so with none it is "no filter" (was "Filter 1 empty")
        beginTest("Env with no filter: \"no filter · add a Ladder, SVF or Diode\"");
        layerOf(synth, 0, { "VA", "VA", "" }, { "", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        panel.frameNow();
        {
            const auto i = idle(envKnob);
            expectEquals(i.reason, juce::String("no filter"), "was \"Filter 1 empty\", \"P1 empty\" before");
            expectEquals(i.step, juce::String("add a Ladder, SVF or Diode"), "was \"add a filter\"");
        }

        beginTest("Env with its filter off: \"Ladder off · turn it on\"");
        layerOf(synth, 0, { "VA", "VA", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        setTo(synth, "pA.p1.on", 0.0f);
        panel.frameNow();
        {
            const auto i = idle(envKnob);
            expectEquals(i.reason, juce::String("Ladder off"), "was \"P1 off\"");
            expectEquals(i.step, juce::String("turn it on"), "was \"turn on P1\"");
        }
        setTo(synth, "pA.p1.on", 1.0f);

        beginTest("The combine block with the source before it off or empty: \"VA off\", \"Source 1 empty\"");
        layerOf(synth, 0, { "VA", "Noise", "" }, { "Ladder", "", "" }, { "LoFi", "Reverb", "", "", "", "" });
        choose(synth, "pA.g2.combine", "Ring");
        setTo(synth, "pA.g1.on", 0.0f);
        panel.frameNow();
        {
            const auto i = idle("pA.g2.amount");
            expectEquals(i.reason, juce::String("VA off"), "was \"G1 off\"");
            expectEquals(i.step, juce::String("turn it on"), "was \"turn on G1\"");
            if (auto* amount = dynamic_cast<Knob*>(map.find("card.A.G2.combine.amount")))
            {
                expectEquals(amount->idleReason(), juce::String("VA off"), "the block's Amount");
                expect(amount->hint().contains("idle: VA off") && ! hasSlotCode(amount->hint()), "its hint: " + amount->hint());
            }
            else
                expect(false, "no card.A.G2.combine.amount");
        }
        setTo(synth, "pA.g1.on", 1.0f);
        put(synth, 0, 0, 0, "");
        panel.frameNow();
        {
            const auto i = idle("pA.g2.amount");
            expectEquals(i.reason, juce::String("Source 1 empty"), "was \"G1 empty\"");
            expectEquals(i.step, juce::String("add a source"), "was \"add a source to G1\"");
        }

        beginTest("The FX fader with no master effects: \"no master effects · add one\"");
        masterOf(synth, { "", "", "", "", "", "" });
        panel.frameNow();
        {
            const auto i = idle(coolsynth::parameters::ids::volumeFx);
            expectEquals(i.reason, juce::String("no master effects"));
            expectEquals(i.step, juce::String("add one"), "was \"add an effect to F1\"");
        }

        beginTest("The Ladder's G3 To Cutoff (its DAW name the panel's \"Source 3 To Cutoff\" since 0.30.0) with G3 empty or off: \"Source 3 empty\", \"Noise off\"");
        typical(synth);
        panel.frameNow();
        {
            juce::String g3ToCutoff;
            for (int k = 1; k <= 12; ++k)
                if (auto* p = synth.getValueTreeState().getParameter("pA.p1.p" + juce::String(k)); p != nullptr && p->getName(100).endsWith("Source 3 To Cutoff"))
                    g3ToCutoff = p->getParameterID();
            expect(g3ToCutoff.isNotEmpty(), "the Ladder's G3 To Cutoff");
            if (g3ToCutoff.isNotEmpty())
            {
                const auto empty = idle(g3ToCutoff);
                expectEquals(empty.reason, juce::String("Source 3 empty"), "was \"G3 empty\"");
                expectEquals(empty.step, juce::String("add a source"), "was \"add a source to G3\"");
                put(synth, 0, 0, 2, "Noise");
                setTo(synth, "pA.g3.on", 0.0f);
                panel.frameNow();
                const auto off = idle(g3ToCutoff);
                expectEquals(off.reason, juce::String("Noise off"), "was \"G3 off\"");
                expectEquals(off.step, juce::String("turn it on"), "was \"turn on G3\"");
                expect(synth.getValueTreeState().getParameter(g3ToCutoff)->getName(100) == "A Filter 1 Source 3 To Cutoff", "the DAW's name in the panel's words");
            }
        }

        beginTest("Env 2 moving nothing: \"turn up Env on Ladder\" (was \"on Filter 1\")");
        typical(synth);
        setTo(synth, envKnob, 0.0f);
        {
            std::vector<coolsynth::ui::RoutingRow> fromEnv2;
            for (const auto& row : board.rack().routings().rows())
                if (row.layer == 0 && row.source == static_cast<int>(coolsynth::synth::v3::ModSource::env2) && row.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                    fromEnv2.push_back(row);
            if (! fromEnv2.empty())
                (void) board.rack().removeModulations(fromEnv2);
        }
        panel.frameNow();
        {
            const auto i = idle(pv::envelopeParameterId(part, 2, "attack"));
            expectEquals(i.reason, juce::String("not routed"));
            expectEquals(i.step, juce::String("turn up Env on Ladder"));
        }
    }
};

static LayoutWordsIdleTests layoutWordsIdleTests;

// ---- The pins --------------------------------------------------------------------------------------------------------------------

class LayoutWordsPinsTests final : public juce::UnitTest
{
public:
    LayoutWordsPinsTests() : juce::UnitTest("Layout (0.11.0 b3): the pins' tags and hints, a macro's targets", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        auto& strip = board.playStrip();
        twoOfEach(synth);
        panel.frameNow();
        const auto va2 = parameterOf(board, "card.A.G2.knob.1");
        expect(va2.isNotEmpty(), "VA 2's first setting");
        if (va2.isEmpty())
            return;

        beginTest("A pin on VA 2's setting: its tag \"A · VA 2\", its place words, settingWhere \"A VA 2\"");
        synth.pinToKnob(va2, 2); // knob 3
        if (! synth.getViewState().macrosOpen)
            board.toggleMacros();
        panel.frameNow();
        expectEquals(model.pinTagOf(va2).words, "A" + dot + "VA 2", "pinTagOf (was \"A · VA\")");
        expectEquals(model.knobTag(3), "A" + dot + "VA 2", "the strip's tag");
        expectEquals(model.settingWhere(va2), juce::String("A VA 2"), "settingWhere");
        expectEquals(strip.placeWordsOf(va2), "A" + dot + "VA 2", "placeWordsOf (was \"A · G2 VA\")");
        expect(strip.kindWords(2).contains("A" + dot + "VA 2" + dot), "the MCP's kind words: " + strip.kindWords(2));
        expect(model.pinRowWords(3, "pA.p1.p1").endsWith(dot + "A VA 2"), "Pin to knob ›'s row: " + model.pinRowWords(3, "pA.p1.p1"));
        expectEquals(model.pinTagOf("pA.p2.p1").words, "A" + dot + "Ladder 2", "Ladder 2's");
        expectEquals(model.pinTagOf("f2.p1").words, "Master" + dot + "Reverb 2", "Reverb 2's");
        expectEquals(model.pinTagOf("pB.p1.p1").words, "B" + dot + "SVF", "a single SVF");

        beginTest("The pinned knob's hint: \"Knob 3 · A · VA 2 · <setting>: …\"");
        if (auto* knob3 = dynamic_cast<Knob*>(map.find("macro.3")))
        {
            const auto hint = knob3->hint();
            logMessage(hint);
            expect(hint.startsWith("Knob 3" + dot + "A" + dot + "VA 2" + dot), hint);
            expect(! hasSlotCode(hint), hint);
        }
        else
            expect(false, "no macro.3");

        beginTest("The hover ring's words name the card");
        board.pointAtForTesting(map.find("card.A.G2.knob.1"));
        panel.frameNow();
        logMessage(board.hoverRingsShown());
        expect(board.hoverRingsShown().contains("A" + dot + "VA 2" + dot), board.hoverRingsShown());
        board.pointAtForTesting(nullptr);
        panel.frameNow();

        beginTest("A macro's targets: \"moves A · VA 2 <setting> +40 %\", no code");
        {
            const int macro = 1; // knob 2
            if (model.knobKind(macro + 1) == coolsynth::ui::InterfaceModel::KnobKind::macro
                || model.knobKind(macro + 1) == coolsynth::ui::InterfaceModel::KnobKind::free)
            {
                expect(board.rack().routings().add(0, static_cast<int>(coolsynth::synth::v3::macroSource(macro)), "pA.g2.p2", 0.4f) >= 0, "knob 2 onto VA 2");
                panel.frameNow();
                const auto moves = strip.macroMoves(macro);
                logMessage("knob 2" + moves);
                expect(moves.contains("A" + dot + "VA 2 "), moves);
                expect(! hasSlotCode(moves), moves);
            }
            else
                logMessage("knob 2 is no macro in Supersaw: macroMoves not checked");
        }
    }
};

static LayoutWordsPinsTests layoutWordsPinsTests;

// ---- Grain FX -----------------------------------------------------------------------------------------------------------------

class LayoutWordsGrainTests final : public juce::UnitTest
{
public:
    LayoutWordsGrainTests() : juce::UnitTest("Layout (0.11.0 b3): a Grain effect beside a Grain source is \"Grain FX\" in words", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        auto& strip = board.playStrip();
        layerOf(synth, 0, { "VA", "Grain", "" }, { "Ladder", "", "" }, { "Grain", "", "", "", "", "" });
        layerOf(synth, 1, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
        masterOf(synth, { "Grain", "", "", "", "", "" });
        choose(synth, "pA.g2.combine", "Live");
        panel.frameNow();

        beginTest("The effect's hint, menu head, pin tag and chip hint say \"Grain FX\"; its card and chip keep \"Grain\"");
        {
            const auto hint = hintOver(panel, "card.A.I1.knob.1");
            expect(hint.startsWith("A" + dot + "Grain FX" + dot), "the hint line: " + hint);
            expect(lineOf(map, "card.A.I1").startsWith("card, Grain ("), "the card keeps Grain: " + lineOf(map, "card.A.I1"));
            expectEquals(titleOf(board, "card.A.I1"), "A" + dot + "Grain FX", "its title, in words");
            expectEquals(model.pinTagOf("pA.i1.p1").words, "A" + dot + "Grain FX", "its pin tag");
            const auto& chain = strip.chainShown();
            if (const auto* chip = chipOf(chain, "A.I1"))
                expect(chip->shown == "Grain" || chip->shown == PlayStrip::shortNameOf("Grain"), "the chip keeps Grain: " + chip->shown);
            else
                expect(false, "no A.I1 chip");
            expect(helpOf(board, "chain.A.I1").startsWith("A" + dot + "Grain FX" + dot), "the chip's hint: " + helpOf(board, "chain.A.I1"));
        }

        beginTest("The source stays \"Grain\": its hint, its block and its join");
        {
            const auto hint = hintOver(panel, "card.A.G2.knob.1");
            expect(hint.startsWith("A" + dot + "Grain" + dot), "the source's hint: " + hint);
            expect(helpOf(board, "card.A.G2.combine.mode").startsWith("A" + dot + "Grain" + dot + "Combine: Live with VA"), helpOf(board, "card.A.G2.combine.mode"));
            // 0.25.0 (D605): the link's words, its pink flag and where its click goes
            expectEquals(lineOf(map, "chain.A.G2.join"),
                         juce::String("link between VA and Grain: Live, a pink flag lettered Live (Grain live from VA); a click goes to its block, card.A.G2.combine"),
                         "the link's words");
        }

        beginTest("The master's Grain is the master's: \"Master · Grain\"");
        {
            // 0.32.0 (D647): the master's row may show a card folded (its head, picture and Open); opened to normal first
            if (! shownOn(map.find("card.M.F1.knob.1"), &board))
            {
                (void) panel.clickForMcp("card.M.F1.open");
                panel.frameNow();
            }
            expect(shownOn(map.find("card.M.F1.knob.1"), &board), "the master's Grain shows its first knob: " + lineOf(map, "card.M.F1"));
            const auto hint = hintOver(panel, "card.M.F1.knob.1");
            expect(hint.startsWith("Master" + dot + "Grain" + dot), hint);
        }

        beginTest("No Grain source: the effect is \"Grain\" again");
        put(synth, 0, 0, 1, "Noise");
        panel.frameNow();
        {
            const auto hint = hintOver(panel, "card.A.I1.knob.1");
            expect(hint.startsWith("A" + dot + "Grain" + dot), hint);
            expectEquals(model.pinTagOf("pA.i1.p1").words, "A" + dot + "Grain");
        }
    }
};

static LayoutWordsGrainTests layoutWordsGrainTests;

// ---- The chain's words -------------------------------------------------------------------------------------------------------------

class LayoutWordsChainTests final : public juce::UnitTest
{
public:
    LayoutWordsChainTests() : juce::UnitTest("Layout (0.11.0 b3): the chain's chip titles, hints, picture and off list", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& strip = board.playStrip();
        layerOf(synth, 0, { "Sample", "VA", "VA" }, { "Ladder", "", "" }, { "LoFi", "", "", "", "", "" });
        layerOf(synth, 1, { "VA", "", "" }, { "SVF", "", "" }, { "", "", "", "", "", "" });
        masterOf(synth, { "Reverb", "Reverb", "", "", "", "" });
        choose(synth, "pA.g2.combine", "Off");
        choose(synth, "pA.g3.combine", "Off");
        panel.frameNow();

        beginTest("Chip hints and titles: \"A · Sample · click: scope and edit\", numbered where two");
        for (const auto& [chip, where] : { std::pair<const char*, const char*> { "chain.A.G1", "A \xc2\xb7 Sample" },
                                           std::pair<const char*, const char*> { "chain.A.G2", "A \xc2\xb7 VA 1" },
                                           std::pair<const char*, const char*> { "chain.A.G3", "A \xc2\xb7 VA 2" },
                                           std::pair<const char*, const char*> { "chain.A.P1", "A \xc2\xb7 Ladder" },
                                           std::pair<const char*, const char*> { "chain.master.F2", "Master \xc2\xb7 Reverb 2" } })
        {
            const juce::String w { juce::CharPointer_UTF8(where) };
            expectEquals(helpOf(board, chip), w + dot + "click: scope and edit", juce::String(chip) + "'s hint at rest");
            expect(titleOf(board, chip).startsWith(w), juce::String(chip) + "'s title: " + titleOf(board, chip));
            expect(! hasSlotCode(titleOf(board, chip)), titleOf(board, chip));
        }

        beginTest("read_screen's chain: names, no codes; the off list \"A · VA 2\"");
        {
            const auto says = strip.pictureSays();
            logMessage(says);
            expect(says.startsWith("A: Sample"), says);
            expect(! hasSlotCode(says), "no code: " + says);
            setTo(synth, "pA.g3.on", 0.0f);
            setTo(synth, "f1.on", 0.0f);
            panel.frameNow();
            const auto off = strip.pictureShown().off;
            logMessage("off: " + off.joinIntoString(", "));
            expect(off.contains("A" + dot + "VA 2"), "G3 off: \"A · VA 2\" (was \"A G3 VA\"): " + off.joinIntoString(", "));
            expect(off.contains("Master" + dot + "Reverb 1"), "F1 off: \"Master · Reverb 1\": " + off.joinIntoString(", "));
            expect(strip.pictureSays().contains("off, left out: ") && ! hasSlotCode(strip.pictureSays()), strip.pictureSays());
            setTo(synth, "pA.g3.on", 1.0f);
            setTo(synth, "f1.on", 1.0f);
            panel.frameNow();
        }

        beginTest("The joins name the sources as the shared rule numbers them");
        choose(synth, "pA.g3.combine", "Ring");
        panel.frameNow();
        {
            auto& map = board.map();
            // 0.25.0 (D605): Ring's flag lettered "Rng" (PlayStrip::bridgeWordOf)
            expectEquals(lineOf(map, "chain.A.G3.join"),
                         juce::String("link between VA 1 and VA 2: Ring, a pink flag lettered Rng (VA 2 ring-modulated by VA 1); a click goes to its block, card.A.G3.combine"));
        }
    }
};

static LayoutWordsChainTests layoutWordsChainTests;

// ---- The crowded chain ----------------------------------------------------------------------------------------------------------

class LayoutWordsCrowdedTests final : public juce::UnitTest
{
public:
    LayoutWordsCrowdedTests() : juce::UnitTest("Layout (0.11.0 b3): the crowded chain, never a slot code, three letters widest first", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& strip = panel.board().playStrip();

        float widestLine = 0.0f;
        juce::String widestCase;
        int dropsSeen = 0;
        // one layout's checks (0.25.0, D604: every chip one width, narrowed alike; the master's effects in columns of two
        // after a bracket): the chain inside the scope's left edge, no chip or link over another, no chip by its code,
        // every chip by the one rule (its word and mode where they fit its line, else its word, else its short name,
        // else its first three letters), never under three letters' room while the links can still tighten
        const auto check = [&](const juce::String& when, bool mustCrowd)
        {
            panel.frameNow();
            const auto& chain = strip.chainShown();
            if (mustCrowd)
                expect(chain.crowded, when + ": the chips narrowed");
            expect(chain.chipWidth >= PlayStrip::tileFloor || chain.link <= 10.0f + 0.5f, // 0.32.0 (D647): the floor 34, the links 10 there
                   when + ": chips " + juce::String(chain.chipWidth, 1) + " wide while the links (" + juce::String(chain.link, 1) + ") could still tighten");
            std::vector<juce::Rectangle<float>> parts;
            for (const auto& c : chain.chips)
                parts.push_back(c.area);
            for (const auto& j : chain.joins)
                parts.push_back(j.area);
            for (std::size_t i = 0; i < parts.size(); ++i)
            {
                expect(parts[i].getRight() <= chainEnd() + 0.5f, when + ": a part ends at " + juce::String(parts[i].getRight(), 1) + ", past the scope's "
                                                                       + juce::String(chainEnd(), 1));
                for (std::size_t k = i + 1; k < parts.size(); ++k)
                    expect(! parts[i].reduced(0.5f).intersects(parts[k].reduced(0.5f)),
                           when + ": " + parts[i].toString() + " over " + parts[k].toString());
            }
            if (chain.ends[0] > widestLine)
            {
                widestLine = chain.ends[0];
                widestCase = when;
            }
            juce::StringArray dropped;
            // 0.32.0 (D647): from the middle step on (64 and wider) the lamp's room before the name (16 in)
            const bool smallest = chain.chipWidth < PlayStrip::tileMiddle;
            const float inner = smallest ? chipInnerOf(chain.chipWidth) : chain.chipWidth - 16.0f - 2.0f - (chain.chipWidth > 70.0f ? 8.0f : 3.0f);
            for (const auto& chip : chain.chips)
            {
                const auto* c = &chip;
                expectWithinAbsoluteError(c->area.getWidth(), chain.chipWidth, 0.01f, when + ": " + c->card + "'s width");
                if (c->block.code.isEmpty())
                    continue; // the Amp
                const auto stored = storedTypeOfCard(synth, c->card);
                const int kind = kindOfCode(c->block.code);
                const auto whole = chipWordOf(stored, kind);
                juce::String expected;
                const auto fitsIn = [&](const juce::String& s) { return crowdedWidthOf(s) <= inner; };
                const auto brief = PlayStrip::shortNameOf(whole);
                const auto numberOf = [](const juce::String& numbered)
                { return numbered.length() > 2 && numbered[numbered.length() - 2] == ' ' ? numbered.getLastCharacters(2) : juce::String(); };
                if (smallest)
                {
                    // 0.32.0 (D647): the smallest step (a tile under 64): the designer's short name (designerShort, his own
                    // list: "Phsr", "Flngr", "Wave 2"), a source's from its numbered name; else, never under three letters:
                    // where its first word has three or more, that word or its first three letters; else the short name
                    // with its spaces taken out ("V Cho" to "VCho") or that's first three letters ("VCh")
                    const auto designer = PlayStrip::designerShort(c->block.colour == 0 && c->block.numbered.isNotEmpty() ? c->block.numbered : whole);
                    const auto bare = designer.upToFirstOccurrenceOf(" ", false, false), joined = designer.removeCharacters(" ");
                    if (fitsIn(designer))
                        expected = designer;
                    else if (bare.length() >= 3)
                        expected = fitsIn(bare) ? bare : bare.substring(0, 3);
                    else
                        expected = fitsIn(joined) ? joined : joined.substring(0, 3);
                    // never fewer than three letters where the name is longer (STRIP-CARD's three letters inside its edge
                    // and padding)
                    expect(c->shown.length() >= juce::jmin(3, whole.length()), when + ": " + c->card + " (" + stored + ") at least three letters: " + c->shown);
                }
                else if (c->block.colour == 0 && c->block.numbered.isNotEmpty())
                {
                    // 0.25.0 (D604, his chain's "VA 1"): a source by its numbered name, else its short name with the
                    // number, each only where every source of its type on the chain fits that form (D524), else three letters
                    const auto allFit = [&](bool shortForm)
                    {
                        for (const auto& other : chain.chips)
                            if (other.block.colour == 0 && other.block.numbered.isNotEmpty() && other.block.code.isNotEmpty()
                                && chipWordOf(storedTypeOfCard(synth, other.card), kindOfCode(other.block.code)) == whole)
                                if (! fitsIn(shortForm ? brief + numberOf(other.block.numbered) : other.block.numbered))
                                    return false;
                        return true;
                    };
                    expected = allFit(false) ? c->block.numbered : allFit(true) ? brief + numberOf(c->block.numbered) : brief.substring(0, 3);
                }
                else if (c->block.mode.isNotEmpty() && c->block.missing.isEmpty() && fitsIn(whole + dot + c->block.mode))
                    expected = whole + dot + c->block.mode;
                else if (fitsIn(whole))
                    expected = whole;
                // 0.25.0: a short name only where it fits its chip ("Comp" in a 32 chip is cut to "Com"), never under three
                else if (brief != whole && fitsIn(brief))
                    expected = brief;
                else
                    expected = firstThree(brief);
                expect(c->shown != c->block.code, when + ": " + c->card + " by its code");
                expect(c->shown != "Drive", when + ": " + c->card + " reads Drive");
                expectEquals(c->shown, expected, when + ": " + c->card + " (" + stored + ") in a line of " + juce::String(inner, 1));
                if (c->shown == firstThree(whole) && c->shown != whole && c->shown != crowdedNameOf(stored, kind))
                    dropped.add(c->card + " " + c->shown);
            }
            dropsSeen += dropped.size();
            logMessage(when + ": A ends " + juce::String(chain.ends[0], 1) + ", B ends " + juce::String(chain.ends[1], 1) + ", the right "
                       + juce::String(chain.right, 1) + (chain.crowded ? ", narrowed to " + juce::String(chain.chipWidth, 1) + ", links " + juce::String(chain.link, 1) : juce::String(", full size"))
                       + (dropped.isEmpty() ? juce::String() : "; three letters: " + dropped.joinIntoString(", ")));
        };

        // the fullest sound: each group full of its widest crowded type (Sat and Dist counted as shown), as bundle 2's walk
        const auto g1 = widestType(synth, 0, 0, 0), wideSource = widestType(synth, 0, 1, 0), filter = widestType(synth, 1, 0, 1),
                   effect = widestType(synth, 3, 0, 2), master = widestType(synth, 3, 6, 2);
        logMessage("the fullest sound: G1 " + g1 + ", filters " + filter + ", effects " + effect + ", the master's " + master
                   + ", G2 and G3 among VA, " + wideSource + ", Grain");
        const auto fullest = [&]
        {
            layerOf(synth, 0, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
            layerOf(synth, 1, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
            masterOf(synth, { master, master, master, master, master, master });
        };
        fullest();

        beginTest("The fullest sound with every mode G2 and G3 take");
        {
            juce::StringArray sources { "VA", wideSource, "Grain" };
            sources.removeDuplicates(false);
            for (const auto& type : sources)
            {
                put(synth, 0, 0, 1, type);
                put(synth, 0, 0, 2, type);
                for (const auto& mode : modesOf(type))
                {
                    choose(synth, "pA.g2.combine", mode);
                    choose(synth, "pA.g3.combine", mode);
                    check("G2 and G3 " + type + " on " + mode, true);
                }
            }
        }

        beginTest("Every type in each group, the rest the fullest");
        {
            struct Group
            {
                const char* name;
                int section, first, count, kind;
            };
            const Group groups[] { { "sources", 0, 0, 3, 0 }, { "filters", 1, 0, 3, 1 }, { "effects", 3, 0, 6, 2 }, { "the master's", 3, 6, 6, 2 } };
            for (const auto& g : groups)
                for (const auto& type : typesOf(synth, g.section, g.first))
                {
                    fullest();
                    choose(synth, "pA.g2.combine", "Off");
                    choose(synth, "pA.g3.combine", "Off");
                    for (int i = 0; i < g.count; ++i)
                        put(synth, 0, g.section, g.first + i, type);
                    if (g.section == 0)
                    {
                        // the widest word a type's link can read (0.25.0: the flag's word, PlayStrip::bridgeWordOf, in
                        // its Inter SemiBold 9)
                        const auto flagWidth = [](const juce::String& mode)
                        {
                            return coolsynth::kit::shapedWidth(coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 9.0f), PlayStrip::bridgeWordOf(mode));
                        };
                        juce::String widestMode;
                        for (const auto& m : modesOf(type))
                            if (widestMode.isEmpty() || flagWidth(m) > flagWidth(widestMode))
                                widestMode = m;
                        choose(synth, "pA.g2.combine", widestMode);
                        choose(synth, "pA.g3.combine", widestMode);
                    }
                    check(juce::String(g.name) + " all " + type, false);
                }
        }
        logMessage("the fullest line A: " + juce::String(widestLine, 1) + " of " + juce::String(chainEnd(), 1) + " (" + widestCase + "); chips at three letters seen: "
                   + juce::String(dropsSeen));
    }
};

static LayoutWordsCrowdedTests layoutWordsCrowdedTests;

// ---- q9: Distortion and Saturator -----------------------------------------------------------------------------------------------

class LayoutWordsDriveTests final : public juce::UnitTest
{
public:
    LayoutWordsDriveTests() : juce::UnitTest("Layout (0.11.0 b3): the effect Drive shown as Distortion, the shaper as Saturator", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& rack = board.rack();
        auto& menu = board.menu();
        auto& model = synth.getInterfaceModel();
        auto& strip = board.playStrip();
        const auto drive = [&]
        {
            layerOf(synth, 0, { "VA", "", "" }, { "Ladder", "Drive", "" }, { "Drive", "", "", "", "", "" });
            layerOf(synth, 1, { "VA", "", "" }, { "Drive", "", "" }, { "", "", "", "", "", "" });
            masterOf(synth, { "Drive", "", "", "", "", "" });
            panel.frameNow();
        };
        drive();

        beginTest("The cards: \"Saturator\", \"Distortion\"; the stored type and the DAW's value text stay \"Drive\"");
        expect(lineOf(map, "card.A.P2").startsWith("card, Saturator ("), lineOf(map, "card.A.P2"));
        expect(lineOf(map, "card.A.I1").startsWith("card, Distortion ("), lineOf(map, "card.A.I1"));
        expect(lineOf(map, "card.M.F1").startsWith("card, Distortion ("), lineOf(map, "card.M.F1"));
        expect(lineOf(map, "card.A.P2.type").contains("the type Saturator"), "the MCP's .type: " + lineOf(map, "card.A.P2.type"));
        expect(lineOf(map, "card.A.I1.type").contains("the type Distortion"), "the MCP's .type: " + lineOf(map, "card.A.I1.type"));
        expectEquals(titleOf(board, "card.A.P2"), "A" + dot + "Saturator");
        expectEquals(titleOf(board, "card.M.F1"), "Master" + dot + "Distortion");
        expect(drawnTexts(board, rack.row(1)).contains("Saturator"), "the card head drawn: " + drawnTexts(board, rack.row(1)).joinIntoString(" | "));
        expect(drawnTexts(board, rack.row(2)).contains("Distortion"), "the card head drawn: " + drawnTexts(board, rack.row(2)).joinIntoString(" | "));
        for (const auto* prefix : { "pA.p2", "pA.i1", "f1", "pB.p1" })
        {
            expectEquals(typeOf(synth, prefix), juce::String("Drive"), juce::String(prefix) + ": stored Drive");
            if (auto* t = synth.getValueTreeState().getParameter(juce::String(prefix) + ".type"))
            {
                expectEquals(t->getCurrentValueAsText(), juce::String("Drive"), juce::String(prefix) + ": the DAW's value text");
                expect(! t->getName(100).contains("Saturator") && ! t->getName(100).contains("Distortion"), "the DAW's name: " + t->getName(100));
            }
        }
        expect(hintOver(panel, "card.A.P2.knob.1").startsWith("A" + dot + "Saturator" + dot), "the shaper's hint");
        expect(hintOver(panel, "card.A.I1.knob.1").startsWith("A" + dot + "Distortion" + dot), "the effect's hint");

        beginTest("The chain: the chips' words; the bends hint still knows they bend");
        {
            const auto& chain = strip.chainShown();
            for (const auto& [card, whole, crowdedWord] : { std::tuple<const char*, const char*, const char*> { "A.P2", "Saturator", "Sat" },
                                                            std::tuple<const char*, const char*, const char*> { "A.I1", "Distortion", "Dist" },
                                                            std::tuple<const char*, const char*, const char*> { "B.P1", "Saturator", "Sat" },
                                                            std::tuple<const char*, const char*, const char*> { "M.F1", "Distortion", "Dist" } })
                if (const auto* chip = chipOf(chain, card))
                    // 0.25.0 (D604): a narrowed chip keeps its whole word where it fits its line, else the short one
                    expect(chip->shown == juce::String(whole) || (chain.crowded && chip->shown == juce::String(crowdedWord)), juce::String(card) + " reads " + chip->shown);
                else
                    expect(false, juce::String("no chip ") + card);
            const auto follows = strip.followsWords("A.G1", false);
            logMessage(follows);
            expect(follows.contains("the Saturator") && follows.contains("Distortion") && follows.contains("after it bend"), follows);
            expect(strip.pictureSays().contains("Saturator") && strip.pictureSays().contains("Distortion"), strip.pictureSays());
            expect(helpOf(board, "chain.A.P2").startsWith("A" + dot + "Saturator" + dot), helpOf(board, "chain.A.P2"));
        }

        beginTest("The \"+\" menus: Saturator under Shapers, Distortion among the effects; a pick stores Drive");
        {
            expect(panel.clickForMcp("add.A.filters").startsWith("Clicked"), "the filters' +");
            panel.frameNow();
            const auto rows = menu.rows();
            expect(textsOf(rows).contains("Saturator") && ! textsOf(rows).contains("Drive"), textsOf(rows).joinIntoString(" | "));
            for (const auto& r : rows)
                if (r.text == "Saturator" && r.column < static_cast<int>(menu.spec().columns.size()))
                    expectEquals(menu.spec().columns[static_cast<std::size_t>(r.column)].head, juce::String("Shapers"), "under Shapers");
            expect(panel.clickForMcp("add.A.filters.menu.Saturator").startsWith("Clicked"), "Saturator picked by name");
            panel.frameNow();
            expectEquals(typeOf(synth, "pA.p3"), juce::String("Drive"), "stored Drive");
            expect(synth.undo());
            panel.frameNow();
            for (const auto* plus : { "add.A.effects", "add.master" })
            {
                expect(panel.clickForMcp(plus).startsWith("Clicked"), plus);
                panel.frameNow();
                const auto words = textsOf(menu.rows());
                expect(words.contains("Distortion") && ! words.contains("Drive"), juce::String(plus) + ": " + words.joinIntoString(" | "));
                menu.close();
                panel.frameNow();
            }
        }

        beginTest("The type list and Change type ›: \"Saturator · Type\", the rows' words");
        {
            if (auto* card = map.find("card.A.P2"))
            {
                rack.showTypeList(rack.viewOf(1, 1), *card);
                panel.frameNow();
                expectEquals(menu.spec().head, "Saturator" + dot + "Type", "its head (was \"Drive · Type\")");
                bool lit = false;
                for (const auto& r : menu.rows())
                    lit = lit || (r.text == "Saturator" && r.ticked);
                expect(lit && ! textsOf(menu.rows()).contains("Drive"), textsOf(menu.rows()).joinIntoString(" | "));
                menu.close();
                panel.frameNow();
            }
            if (auto* card = map.find("card.A.I1"))
            {
                rack.showTypeList(rack.viewOf(2, 0), *card);
                panel.frameNow();
                expect(textsOf(menu.rows()).contains("Distortion") && ! textsOf(menu.rows()).contains("Drive"), textsOf(menu.rows()).joinIntoString(" | "));
                menu.close();
                panel.frameNow();
            }
            expect(panel.clickForMcp("card.A.P2.menu").startsWith("Clicked"));
            expect(panel.clickForMcp("card.A.P2.menu.Change type").startsWith("Clicked") && menu.openRow() == "Change type");
            expect(textsOf(menu.subRows()).contains("Saturator") && ! textsOf(menu.subRows()).contains("Drive"), textsOf(menu.subRows()).joinIntoString(" | "));
            menu.close();
            panel.frameNow();
        }

        beginTest("A type by name, the MCP's way: the shown word and the stored one both choose it");
        for (const auto* word : { "Saturator", "Drive" })
        {
            expect(panel.clickForMcp("card.A.P3.type", {}, word).startsWith("Clicked"), juce::String("P3 as ") + word);
            panel.frameNow();
            expectEquals(typeOf(synth, "pA.p3"), juce::String("Drive"), juce::String(word) + " stores Drive");
            expect(synth.undo());
            panel.frameNow();
        }
        {
            auto other = std::make_unique<SynthAudioProcessor>();
            coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*other, nullptr, nullptr), nullptr);
            int id = 100;
            for (const auto& [slot, word] : { std::pair<const char*, const char*> { "pA.p1", "Saturator" }, std::pair<const char*, const char*> { "pA.i1", "Distortion" },
                                              std::pair<const char*, const char*> { "f1", "Drive" }, std::pair<const char*, const char*> { "pA.p2", "Drive" } })
            {
                auto* args = new juce::DynamicObject();
                args->setProperty("slot", slot);
                args->setProperty("type", word);
                auto* params = new juce::DynamicObject();
                params->setProperty("name", "set_slot_type");
                params->setProperty("arguments", juce::var(args));
                const auto reply = server.handleMessage(request(id++, "tools/call", juce::var(params)));
                expect(! static_cast<bool>(reply["result"]["isError"]), juce::String("set_slot_type ") + slot + " " + word + ": " + firstText(reply));
                expectEquals(typeOf(*other, slot), juce::String("Drive"), juce::String(slot) + " stored Drive");
            }
        }

        // WP39: the effects row no longer folds to a line; its strip folds its cards, each still named by its shown type
        beginTest("The layer's effects folded by their strip: \"Distortion (folded)\"");
        rack.foldLane(2, false);
        panel.frameNow();
        expect(rack.row(2).says().contains("Distortion (folded"), rack.row(2).says());
        rack.foldLane(2, false);
        panel.frameNow();

        // 0.25.0 (D604): the tab row's Layer B box (tab.other) is gone with the designer's Editor row; its check went
        // with it (layer B's Saturator is read on the chain above, B.P1)

        beginTest("Pin tags and undo names");
        expectEquals(model.pinTagOf("pA.p2.p1").words, "A" + dot + "Saturator");
        expectEquals(model.pinTagOf("pA.i1.p1").words, "A" + dot + "Distortion");
        expectEquals(model.pinTagOf("f1.p1").words, "Master" + dot + "Distortion");
        if (auto* p = synth.getValueTreeState().getParameter("pA.p2.p1"))
        {
            gestured(*p, p->getValue() > 0.5f ? 0.2f : 0.8f);
            expect(synth.getUndoLabel().startsWith("A" + dot + "Saturator" + dot), synth.getUndoLabel());
            expect(synth.undo());
        }

        // 0.31.0: Env Amount stays when P1 turns a shaper (it moves every filter with a cutoff); 0.34.0 (D664): Velocity to
        // Cutoff too (it went to 0 before)
        beginTest("Code that checks the stored word still works: Velocity to Cutoff kept after P1 turns Saturator");
        {
            const auto velocityId = pv::voiceParameterId(pv::Part::a, "velToP1");
            put(synth, 0, 1, 0, "Ladder");
            setTo(synth, velocityId, 0.4f);
            const float before = synth.getValueTreeState().getParameter(velocityId)->getValue();
            put(synth, 0, 1, 0, "Drive");
            panel.frameNow();
            if (auto* velocity = synth.getValueTreeState().getParameter(velocityId))
                expectWithinAbsoluteError(velocity->getValue(), before, 1.0e-4f, "Velocity to Cutoff kept (" + velocity->getCurrentValueAsText() + ")");
        }

        beginTest("The MiniLab's screen in the panel's words since 0.30.0: \"Saturator\", no \"P1 Drive\"");
        {
            auto other = std::make_unique<SynthAudioProcessor>();
            auto& mini = other->getInterfaceModel();
            mini.setSlotType(0, 1, 0, typeIndexOf(*other, "pA.p1", "Drive"));
            mini.openSlot(0, 1, 0);
            other->getViewState().lidOpen = true; // the screen shows the card with the lid open (D448); closed, the sound list
            expectEquals(mini.deviceScreen().line2, juce::String("Saturator"), "the MiniLab names the slot as the card does");
        }
    }
};

static LayoutWordsDriveTests layoutWordsDriveTests;

// ---- Every factory sound with a Drive -----------------------------------------------------------------------------------------

class LayoutWordsDriveSoundsTests final : public juce::UnitTest
{
public:
    LayoutWordsDriveSoundsTests() : juce::UnitTest("Layout (0.11.0 b3): every factory sound with a Drive loads and shows its word", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
        auto& strip = board.playStrip();

        beginTest("The bank: the sounds whose slots hold a Drive (counted from the bank's own entries)");
        struct Found
        {
            int index = -1;
            juce::StringArray prefixes; // "pA.p2", "pA.i1", "f1"
        };
        std::vector<Found> found;
        int shapers = 0, effects = 0;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            Found f { i, {} };
            for (const auto& e : coolsynth::presets::getFactoryPreset(i).entries)
                if (e.parameterId.endsWith(".type") && e.text.trim() == "Drive")
                    f.prefixes.addIfNotAlreadyThere(e.parameterId.upToLastOccurrenceOf(".", false, false));
            if (f.prefixes.isEmpty())
                continue;
            bool shaper = false, effect = false;
            for (const auto& p : f.prefixes)
                (p.fromLastOccurrenceOf(".", false, false).startsWith("p") && p.contains(".") ? shaper : effect) = true;
            shapers += shaper ? 1 : 0;
            effects += effect ? 1 : 0;
            found.push_back(f);
        }
        logMessage(juce::String(static_cast<int>(found.size())) + " sounds with a Drive: " + juce::String(shapers) + " with the shaper, " + juce::String(effects)
                   + " with the effect");
        // 0.26.0 (D621): Succession 808, with a Drive effect, left the bank
        expectEquals(static_cast<int>(found.size()), 36, "the coordinator's count, and the bank's (17 shaper, 19 effect, none both)");

        for (const auto& f : found)
        {
            const auto& sound = coolsynth::presets::getFactoryPreset(f.index);
            beginTest(sound.category + " / " + sound.name);
            synth.setCurrentProgram(f.index);
            panel.frameNow();
            expectEquals(synth.getCurrentProgram(), f.index, "it loads");
            for (const auto& prefix : f.prefixes)
            {
                expectEquals(typeOf(synth, prefix), juce::String("Drive"), prefix + ": stored Drive");
                const bool master = ! prefix.startsWith("p");
                const int layer = prefix.startsWith("pB.") ? 1 : 0;
                const auto slot = prefix.fromLastOccurrenceOf(".", false, false).toUpperCase(); // "P2", "I1", "F1"
                const int kind = kindOfCode(slot);
                const auto word = shownTypeOf("Drive", kind);
                (void) panel.clickForMcp(layer == 1 ? "tab.layerB" : "tab.layerA");
                panel.frameNow();
                const auto card = "card." + (master ? juce::String("M") : juce::String(layer == 1 ? "B" : "A")) + "." + slot;
                const auto line = lineOf(map, card);
                expect(line.startsWith("card, " + word), card + " shows " + word + ": " + line);
                const auto chipCard = (master ? juce::String("M") : juce::String(layer == 1 ? "B" : "A")) + "." + slot;
                if (const auto* chip = chipOf(strip.chainShown(), chipCard))
                    expect(chip->shown == word || chip->shown == crowdedNameOf("Drive", kind) || chip->shown == firstThree(word),
                           chipCard + "'s chip reads " + chip->shown);
                else
                    expect(strip.pictureShown().off.joinIntoString(", ").contains(word), chipCard + ": no chip, so off: " + strip.pictureShown().off.joinIntoString(", "));
            }
            (void) panel.clickForMcp("tab.layerA");
        }
    }
};

static LayoutWordsDriveSoundsTests layoutWordsDriveSoundsTests;

// ---- The browser's For words ----------------------------------------------------------------------------------------------------

class LayoutWordsBrowserTests final : public juce::UnitTest
{
public:
    LayoutWordsBrowserTests() : juce::UnitTest("Layout (0.11.0 b3): the browser's For words name the card", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& browser = board.browser();
        typical(synth);
        panel.frameNow();

        beginTest("From a Sample card: \"For A · Sample\"");
        put(synth, 0, 0, 0, "Sample");
        panel.frameNow();
        board.openSamples(0, 1);
        panel.frameNow();
        expect(browser.showing(), "the browser open");
        expectEquals(titleOf(board, "browser.for"), "For A" + dot + "Sample", "was \"For A · G1 Sample\"");
        expect(helpOf(board, "browser.for").startsWith("For A" + dot + "Sample"), helpOf(board, "browser.for"));
        browser.hide();
        panel.frameNow();

        beginTest("The Samples tab with an empty slot as its target: \"For A · Source 3 (empty)\"");
        put(synth, 0, 0, 0, "VA");
        panel.frameNow();
        board.openFullBrowser(); // 0.25.0 (D604): the name's click opens the sound list; the full browser is its Browse…
        browser.chooseTab(coolsynth::panel::Browser::Tab::samples);
        panel.frameNow();
        expectEquals(titleOf(board, "browser.for"), "For A" + dot + "Source 3 (empty)", "was \"For A · G3 (empty)\"");
        expect(! hasSlotCode(helpOf(board, "browser.for")), "its hint: " + helpOf(board, "browser.for"));
        browser.hide();
        panel.frameNow();
    }
};

static LayoutWordsBrowserTests layoutWordsBrowserTests;

// ---- The controller's words; cardWhere for the DAW, the panel's words since 0.30.0 -------------------------------------------------

class LayoutWordsControllerTests final : public juce::UnitTest
{
public:
    LayoutWordsControllerTests() : juce::UnitTest("Layout (0.11.0 b3): the knobs' notice and read_screen's outline; the DAW's pages by cardWhere", "Interface") {}

    void runTest() override
    {
        beginTest("Setup"); // before the first expect: the group may run alone (0.18.4)
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& model = synth.getInterfaceModel();
        typical(synth);
        panel.frameNow();

        namespace cm = coolsynth::midi;
        auto& setup = cm::ControllerSetup::instance();
        cm::ControllerMap map;
        map.name = "Your controller";
        map.link(cm::Place::knob1, { cm::ControlId::Kind::cc, 1, 21 }, cm::Encoding::absolute);
        setup.useForTesting(map);
        setup.setOpenInputs({ "Some keyboard" });
        panel.frameNow();

        beginTest("The knobs moving to a card: \"Knobs: A · Ladder\", not \"A · P1 Ladder\"");
        expect(panel.clickForMcp("card.A.G1").startsWith("Clicked"));
        panel.frameNow();
        expect(panel.clickForMcp("card.A.P1").startsWith("Clicked"));
        panel.frameNow();
        juce::String said;
        for (const auto& l : board.announcer().lines())
            if (l.text.startsWith("Knobs: "))
                said = l.text;
        expect(said.startsWith("Knobs: A" + dot + "Ladder") && ! hasSlotCode(said), "said: " + said);

        beginTest("read_screen: \"outlined in ink: A · Ladder\"");
        const auto screen = panel.describeForMcp(true);
        const auto outlined = screen.fromFirstOccurrenceOf("outlined in ink: ", false, false).upToFirstOccurrenceOf(",", false, false);
        expectEquals(outlined, "A" + dot + "Ladder", "was \"A · P1 Ladder\"");

        beginTest("cardWhere, for the DAW's remote control pages, in the panel's words since 0.30.0");
        expectEquals(model.cardWhere(model.controllerCard()), "A" + dot + "Ladder", "the DAW's page name, no slot code");

        setup.setOpenInputs({});
        setup.forgetOpenInputsForTesting();
        setup.useForTesting({});
        panel.frameNow();
    }
};

static LayoutWordsControllerTests layoutWordsControllerTests;

// ---- The pictures -----------------------------------------------------------------------------------------------------------------

class LayoutWordsSnapshotTests final : public juce::UnitTest
{
public:
    LayoutWordsSnapshotTests() : juce::UnitTest("PanelSnapshot (0.11.0 b3): the names and the words", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The pictures, Ice and Fresh, beside the test program");
        auto o = openLid();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& panel = *o.panel;
        auto& synth = *o.synth;
        auto& board = panel.board();
        auto& map = board.map();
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
        const auto hovered = [&](const juce::String& part, const juce::String& name)
        {
            board.setNotice({}, 1);
            const auto said = panel.hoverForMcp(part);
            expect(said.startsWith("Hovered"), part + ": " + said);
            shoot(name);
            logMessage(name + theme + ": " + board.hintLine().says());
            (void) panel.hoverForMcp("nothing");
        };
        for (int t = 1; t >= 0; --t)
        {
            theme = t == 1 ? juce::String() : juce::String("-fresh"); // Ice first, the plain name (D521)
            board.setSkin(t, true);
            synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
            if (! synth.getViewState().lidOpen)
                (void) panel.clickForMcp("lid");
            (void) panel.clickForMcp("tab.layerA");

            // the hint line on a knob of each group, two of a type there so a number shows
            twoOfEach(synth);
            panel.frameNow();
            hovered("card.A.G2.knob.1", "names-hint-source");
            hovered("card.A.P2.knob.1", "names-hint-filter");
            hovered("card.A.I2.knob.1", "names-hint-effect");
            // WP39: two master effects: the lane folds one; Reverb 2 opened by its Open (0.29.0: folded 68, no bigger
            // arrow on a folded card)
            if (auto* reverb = board.map().find("card.M.F2"); reverb != nullptr && reverb->getWidth() <= 68)
                (void) panel.clickForMcp("card.M.F2.open");
            panel.frameNow();
            hovered("card.M.F2.knob.1", "names-hint-master");

            // the knob's box on VA 2
            (void) panel.clickForMcp("card.A.G2.knob.1.name");
            shoot("names-knob-box");
            board.rack().box().close();

            // the Matrix: routings onto VA 2, Ladder 1 and Reverb 2, the grid, Reverb 2's selected
            {
                auto& routings = board.rack().routings();
                const int lfo1 = static_cast<int>(coolsynth::synth::v3::ModSource::lfo1);
                const auto va2 = parameterOf(board, "card.A.G2.knob.1");
                (void) routings.add(0, lfo1, va2, 0.3f);
                (void) routings.add(0, lfo1, "pA.p1.p1", 0.3f);
                (void) routings.add(0, lfo1, "f2.p1", 0.3f);
                (void) panel.clickForMcp("tab.matrix");
                (void) panel.clickForMcp("matrix.grid");
                panel.frameNow();
                auto& matrix = board.matrix();
                for (const auto& cell : matrix.gridCells())
                    if (cell.kind == coolsynth::panel::Matrix::GridCell::Kind::knob && cell.line >= 0 && cell.line < static_cast<int>(matrix.lines().size())
                        && matrix.lines()[static_cast<std::size_t>(cell.line)].row.targetId == "f2.p1")
                        for (const auto& e : map.all())
                            if (e.name.startsWith("matrix.cell.") && map.find(e.name) == cell.part)
                                (void) panel.clickForMcp(e.name);
                shoot("names-matrix");
                (void) panel.clickForMcp("tab.layerA");
            }

            // a Grain source and a Grain effect in one layer: the hint on the effect says Grain FX
            synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
            if (! synth.getViewState().lidOpen)
                (void) panel.clickForMcp("lid");
            (void) panel.clickForMcp("tab.layerA");
            layerOf(synth, 0, { "Grain", "", "" }, { "Ladder", "", "" }, { "Grain", "", "", "", "", "" });
            layerOf(synth, 1, { "VA", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
            masterOf(synth, { "Delay", "", "", "", "", "" });
            panel.frameNow();
            hovered("card.A.I1.knob.1", "names-grain-twice");

            // both Drives in one layer: the cards and the chain
            layerOf(synth, 0, { "VA", "", "" }, { "Ladder", "Drive", "" }, { "Drive", "", "", "", "", "" });
            layerOf(synth, 1, { "", "", "" }, { "", "", "" }, { "", "", "", "", "", "" });
            masterOf(synth, { "Delay", "", "", "", "", "" });
            shoot("distortion-saturator");

            // the fullest crowded chain
            {
                const auto g1 = widestType(synth, 0, 0, 0), filter = widestType(synth, 1, 0, 1), effect = widestType(synth, 3, 0, 2), master = widestType(synth, 3, 6, 2);
                layerOf(synth, 0, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
                layerOf(synth, 1, { g1, "VA", "VA" }, { filter, filter, filter }, { effect, effect, effect, effect, effect, effect });
                masterOf(synth, { master, master, master, master, master, master });
                choose(synth, "pA.g2.combine", "Sync");
                choose(synth, "pA.g3.combine", "Ring");
                shoot("chain-crowded-fullest");
                logMessage("chain-crowded-fullest" + theme + ": " + board.playStrip().pictureSays());
            }
        }
        board.setSkin(synth.panelTheme(), synth.panelValueMarks());
    }
};

static LayoutWordsSnapshotTests layoutWordsSnapshotTests;
