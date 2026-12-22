// The rack (D375, interface package WP06): a layer tab's cards as InterfaceModel::slotsOf has them, the table of main
// knobs, a knob dragged and a choice stepped, a type chosen, a click opening its slot, rings and the knob's box, opened
// and folded cards with the board's heights, frames, names, the cost; and the same through the MCP. Groups "Panel" and
// "MCP server". The processors and editors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <map>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/PartNames.h"
#include "interface/ViewState.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "plugin/panel/Sources.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/LiveTap.h"
#include "synth/v3/ModMatrix.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

namespace
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Rack;

    int presetNumber(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    juce::MouseEvent mouseOn(juce::Component& target, juce::Point<float> at, juce::ModifierKeys mods, int clicks = 1, bool dragged = false)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(source, at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, at, now, clicks, dragged);
    }

    bool shownWithin(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::String valueOf(coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

}

class PanelRackTests final : public juce::UnitTest
{
public:
    PanelRackTests() : juce::UnitTest("Panel: the rack", "Interface") {}

    void runTest() override
    {
        beginTest("Every type in the table of main knobs names settings it has, and every type the engine has is in the table");
        {
            const auto problems = coolsynth::panel::mainKnobs::problems();
            expect(problems.isEmpty(), problems.joinIntoString("; "));
            logMessage(juce::String(static_cast<int>(coolsynth::panel::mainKnobs::table().size())) + " lines in the table");
        }

        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNumber("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto& view = synth->getViewState();
        auto& model = synth->getInterfaceModel();
        // 0.25.0 (D604): the Editor view ("lid" an alias of view.editor) is shown at first; shown here whatever this
        // computer kept
        if (! view.lidOpen)
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
        expect(view.lidOpen && view.tab == 0);

        beginTest("A layer's cards are InterfaceModel::slotsOf, for three factory sounds: the same types in the same slots, the empty slots empty");
        {
            for (const char* sound : { "Supersaw", "Reese", "Juno Pad" })
            {
                synth->setCurrentProgram(presetNumber(sound));
                panel->frameNow();
                for (int layer = 0; layer < 2; ++layer)
                {
                    expect(panel->clickForMcp(layer == 0 ? "tab.layerA" : "tab.layerB").startsWith("Clicked"));
                    panel->frameNow();
                    const juce::String l = layer == 0 ? "A" : "B";
                    for (int row = 0; row < 3; ++row)
                    {
                        const int section = row == 0 ? 0 : row == 1 ? 1 : 3;
                        const auto slots = model.slotsOf(section, layer);
                        for (std::size_t i = 0; i < slots.size(); ++i)
                        {
                            const auto owner = slots[i].code.startsWith("F") ? juce::String("M") : l;
                            const auto nameText = "card." + owner + "." + slots[i].code;
                            auto* card = map.find(nameText);
                            // WP29: only loaded modules are drawn; an empty slot keeps its name, not shown (WP39: the
                            // effects row no longer folds to a line)
                            expect(card != nullptr && shownWithin(card, &board) == ! slots[i].empty, juce::String(sound) + ": " + nameText);
                            const auto said = valueOf(map, nameText);
                            // 0.11.0 (WP34 bundle 3): a card by its name ("VA 2", "Saturator"), an empty slot "Source 2 empty"
                            const auto prefix = coolsynth::ui::names::prefixOf(layer, slots[i].code);
                            const auto& state = synth->getValueTreeState();
                            if (slots[i].empty)
                                expect(said.startsWith("empty slot, " + coolsynth::ui::names::nameOf(state, prefix) + " empty"), juce::String(sound) + ": " + said);
                            else
                                expect(said.startsWith("card, " + coolsynth::ui::names::nameOf(state, prefix, false) + " ("), juce::String(sound) + ": " + said);
                        }
                    }
                    // 0.11.0 (WP34): the Amp EG card (card.X.AMPEG, its old name card.X.AMP an alias) and the EG card
                    // (card.X.EG); the Notes card is gone
                    expect(map.find("card." + l + ".AMPEG") != nullptr && map.find("card." + l + ".EG") != nullptr, "the Amp EG and EG cards");
                    expect(map.find("card." + l + ".AMP") == map.find("card." + l + ".AMPEG"), "card." + l + ".AMP answers as Amp EG");
                    expect(map.find("card." + l + ".NOTES") == nullptr, "no Notes card");
                }
            }
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
            synth->setCurrentProgram(presetNumber("Supersaw"));
            panel->frameNow();
            logMessage(rack.says());
        }
    }
};

static PanelRackTests panelRackTests;

/** The cards worked with the mouse and by name: knobs, choices, types, slots, rings, the knob's box. */
class PanelRackWorkTests final : public juce::UnitTest
{
public:
    PanelRackWorkTests() : juce::UnitTest("Panel: the rack, worked", "Interface") {}

    void runTest() override
    {
        beginTest("One drag of a card's knob is one undo step");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNumber("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto& view = synth->getViewState();
        auto& model = synth->getInterfaceModel();
        auto& routings = synth->getModRoutings();
        auto& state = synth->getValueTreeState();
        // 0.32.0 (D647): the rows laid out again as a sound load lays them out: every card's size dropped and each row
        // looked at again (Rack.cpp's effectsRow::loadLayout). After a load only clicks change a card's size, so a type
        // chosen into G2 and undone above leaves G1 held at four knobs; laid out afresh, G1 alone shows 13 of its 14
        const auto asLoaded = [&]
        {
            view.cardSizes.clear();
            view.touchedCards.clear();
            for (int r = 0; r < 3; ++r)
                rack.row(r).lookAgain();
            panel->frameNow();
            panel->frameNow();
        };
        if (! view.lidOpen) // 0.25.0 (D604): the Editor view, shown at first
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
        {
            // 0.12.0 (WP38, Q4 B): the VA's order is Shape, Semitone, Fine, Octave, Level, Pan, Unison, Detune, ...: Detune
            // is G1's eighth knob (was its third); G1 alone shows 13
            auto* knob = dynamic_cast<Knob*>(map.find("card.A.G1.knob.8"));
            expect(knob != nullptr && knob->name == "Detune", "G1's eighth knob is Detune");
            if (knob != nullptr)
            {
                auto* p = state.getParameter("pA.g1.p4");
                expect(knob->parameter() == p, "bound to G1's Detune");
                const float before = p->getValue();
                const juce::Point<float> at = knob->centre();
                knob->mouseDown(mouseOn(*knob, at, juce::ModifierKeys::leftButtonModifier));
                for (int i = 1; i <= 20; ++i)
                    knob->mouseDrag(mouseOn(*knob, at.translated(0.0f, -2.0f * static_cast<float>(i)), juce::ModifierKeys::leftButtonModifier, 1, true));
                knob->mouseUp(mouseOn(*knob, at.translated(0.0f, -40.0f), {}, 1, true));
                expectWithinAbsoluteError(p->getValue(), before + 40.0f / 180.0f, 0.002f, "40 pixels up");
                expect(synth->undo(), "one undo step");
                expectWithinAbsoluteError(p->getValue(), before, 1.0e-5f, "the whole drag undone at once");
            }
        }

        beginTest("A choice steps and shows its name");
        {
            auto* mode = dynamic_cast<Knob*>(map.find("card.A.P1.knob.3")); // 0.34.0: no Env on the first filter's card: Cutoff, Resonance, Mode
            expect(mode != nullptr && mode->name == "Mode", "SVF's Mode");
            if (mode != nullptr)
            {
                expectEquals(mode->steps, 7, "SVF's seven modes");
                const juce::StringArray modes { "LP", "HP", "BP", "Notch", "LP>HP", "LP+BP", "BP+HP" };
                const juce::Point<float> at = mode->centre();
                mode->mouseDown(mouseOn(*mode, at, juce::ModifierKeys::leftButtonModifier));
                for (int i = 1; i <= 10; ++i) // 40 pixels: past a stop and a bit
                    mode->mouseDrag(mouseOn(*mode, at.translated(0.0f, -4.0f * static_cast<float>(i)), juce::ModifierKeys::leftButtonModifier, 1, true));
                mode->mouseUp(mouseOn(*mode, at.translated(0.0f, -40.0f), {}, 1, true));
                const float v = mode->parameter()->getValue();
                expectWithinAbsoluteError(v * 6.0f, std::round(v * 6.0f), 1.0e-4f, "on a stop: " + juce::String(v));
                expect(modes.contains(mode->valueText()), "its number is the mode's name: " + mode->valueText());
                expect(synth->undo());
                expectEquals(mode->parameter()->getCurrentValueAsText(), juce::String("HP"), "back to the sound's HP");
            }
        }

        beginTest("A type chosen from the list is one undo step, and the card shows the new type's four");
        {
            auto* empty = dynamic_cast<coolsynth::panel::Choosable*>(map.find("card.A.G2.type"));
            expect(empty != nullptr, "G2 empty takes a type");
            if (empty != nullptr)
            {
                const auto choices = empty->choices();
                expectEquals(choices[choices.size() - 1], juce::String("Off"), "Off last");
                expectEquals(choices[0], juce::String("VA"), "in the engine's order");
                expect(choices.contains("Chip") && choices.indexOf("Off") == choices.size() - 1,
                       "every source to Chip, and Off once: the five that left in 0.21.0 are not offered (D590)");
                juce::String said;
                expect(empty->choose("Wavetable", said), said);
                panel->frameNow();
                juce::StringArray four;
                for (int k = 1; k <= 4; ++k)
                    if (auto* knob = dynamic_cast<Knob*>(map.find("card.A.G2.knob." + juce::String(k))))
                        four.add(knob->name);
                expectEquals(four.joinIntoString(", "), juce::String("Table, Position, Detune, Level"), "Wavetable's four");
                // 0.11.0 (WP34 bundle 3): the card by its name, no code
                expect(valueOf(map, "card.A.G2").startsWith("card, Wavetable"), valueOf(map, "card.A.G2"));
                expect(synth->undo(), "one undo step");
                panel->frameNow();
                expect(valueOf(map, "card.A.G2").startsWith("empty slot"), "empty again: " + valueOf(map, "card.A.G2"));
                expect(! empty->choose("Kazoo", said) && said.contains("Wavetable"), "an unknown type: " + said);
                // a Sample slot's sample is chosen from a list in its knob's place, never turned (a gap, the plainest)
                expect(empty->choose("Sample", said), said);
                panel->frameNow();
                auto* sample = map.find("card.A.G2.knob.1");
                expect(dynamic_cast<Knob*>(sample) == nullptr && dynamic_cast<coolsynth::panel::Choosable*>(sample) != nullptr, "the Sample: a list, not a knob");
                if (auto* list = dynamic_cast<coolsynth::panel::Choosable*>(sample))
                    expect(list->choices().size() > 1, "its choices: " + juce::String(list->choices().size()));
                // a click with no choice does what the mouse's does (D442, WP10 chunk 11): the browser on Samples, the card's
                auto& browser = panel->board().browser();
                const auto opened = panel->clickForMcp("card.A.G2.knob.1");
                expect(opened.startsWith("Clicked") && browser.showing() && browser.tab() == coolsynth::panel::Browser::Tab::samples,
                       "by name, it opens the browser for its card: " + opened.substring(0, 120));
                // 0.11.0 (WP34 bundle 3): "For A · Sample", the card by its name
                expect(browser.says().contains("For A " + juce::String(juce::CharPointer_UTF8("\xc2\xb7")) + " Sample"), browser.says().upToFirstOccurrenceOf("\n", false, false));
                browser.hide();
                panel->frameNow();
                expect(synth->undo(), "the type undone");
                panel->frameNow();
            }
        }

        beginTest("A slot's type changed under a knob: its value reads in the new type's words (Noise's \"White\" to Chip's \"NES\")");
        {
            // the same parameter (pA.g1.p1) at the same place (0) is Noise's Type and Chip's Chip: a knob kept on it
            // once read the old type's word
            const auto choose = [&map](const juce::String& choice, juce::String& said)
            {
                auto* list = dynamic_cast<coolsynth::panel::Choosable*>(map.find("card.A.G1.type"));
                return list != nullptr && list->choose(choice, said);
            };
            const auto first = [&map]
            {
                auto* knob = dynamic_cast<Knob*>(map.find("card.A.G1.knob.1"));
                return knob != nullptr ? knob->name + " " + knob->valueText() : juce::String("no knob");
            };
            juce::String said;
            expect(choose("Noise", said), said);
            panel->frameNow();
            expectEquals(first(), juce::String("Type White"), "Noise's first knob");
            expect(choose("Chip", said), said);
            panel->frameNow();
            expectEquals(first(), juce::String("Chip NES"), "Chip's first knob, the Noise's word gone");
            expect(choose("Wavetable", said), said);
            panel->frameNow();
            expect(first().startsWith("Table ") && ! first().contains("White") && ! first().contains("NES"), "Wavetable's first knob: " + first());
            for (int i = 0; i < 3; ++i)
                expect(synth->undo(), "the types undone");
            panel->frameNow();
            expect(first().startsWith("Shape"), "back to the sound's VA: " + first());
        }

        beginTest("A click on a card opens that slot in the model; a second click on it does not open the MiniLab's type list");
        {
            model.openHomeFor(0);
            auto* p2 = dynamic_cast<coolsynth::panel::Clickable*>(map.find("card.A.P2"));
            expect(p2 != nullptr);
            if (p2 != nullptr)
            {
                p2->click();
                expectEquals(model.openSlotOf(0, 1), 1, "the filters on P2");
                expect(! model.typeListOpen());
                p2->click();
                expectEquals(model.openSlotOf(0, 1), 1);
                expect(! model.typeListOpen(), "no type list");
            }
            // the mouse on one of the card's knobs does as much
            model.openHomeFor(0);
            // (a press on its knobs reaches the card through a listener, which only JUCE's own mouse calls)
            if (auto* card = map.find("card.A.G1"))
            {
                card->mouseDown(mouseOn(*card, { 150.0f, 20.0f }, juce::ModifierKeys::leftButtonModifier));
                card->mouseUp(mouseOn(*card, { 150.0f, 20.0f }, {}));
                expectEquals(model.openSlotOf(0, 0), 0, "the mouse on G1: the sources on G1");
                card->mouseDown(mouseOn(*card, { 150.0f, 20.0f }, juce::ModifierKeys::leftButtonModifier));
                card->mouseUp(mouseOn(*card, { 150.0f, 20.0f }, {}));
                expect(! model.typeListOpen(), "and again: no type list");
            }
            // 0.11.0 (WP34): the Amp EG card (card.X.AMPEG) shows Env 1's Attack, Decay, Sustain and Release, the EG card
            // (card.X.EG) Env 2's; neither is a slot. 0.12.2 (D554): a click makes either the card in hand, as the chain's
            // Amp chip does (Home's Amp page; EG Home's Voice page held on EG), in the layer clicked; no slot opens
            namespace pv = coolsynth::parameters::v3;
            const auto envelopeCard = [&](const juce::String& nameText, pv::Part part, int envelope, const juce::String& what)
            {
                // 0.18.1: EG shows the designer's Attack, Decay, EG int (the first filter's Env) and Sustain
                static const char* const ampFields[] { "attack", "decay", "sustain", "release" };
                static const char* const ampNames[] { "Attack", "Decay", "Sustain", "Release" };
                static const char* const egNames[] { "Attack", "Decay", "Env Amount", "Target" }; // 0.34.0 (D664): EG int before; // 0.19.0 (D582): his Target fourth
                const auto* const names = envelope == 1 ? ampNames : egNames;
                for (int k = 0; k < 4; ++k)
                {
                    auto* knob = dynamic_cast<Knob*>(map.find(nameText + ".knob." + juce::String(k + 1)));
                    expect(knob != nullptr && shownWithin(knob, &board), what + ": knob " + juce::String(k + 1) + " shown");
                    if (knob == nullptr)
                        continue;
                    const auto want = envelope == 2 && k == 2 ? pv::voiceParameterId(part, "env2ToP1")
                                      : envelope == 2 && k == 3 ? pv::voiceParameterId(part, "env2Target")
                                                                : pv::envelopeParameterId(part, envelope, ampFields[k]);
                    expectEquals(knob->parameter() != nullptr ? knob->parameter()->getParameterID() : juce::String(), want, what + "'s knob " + juce::String(k + 1));
                    expectEquals(knob->name, juce::String(names[k]), what + "'s knob " + juce::String(k + 1) + "'s name");
                }
                auto* card = dynamic_cast<coolsynth::panel::Clickable*>(map.find(nameText));
                expect(card != nullptr, what + " is a card");
                if (card == nullptr)
                    return;
                const int layer = part == pv::Part::b ? 1 : 0;
                for (int press = 0; press < 2; ++press)
                {
                    card->click();
                    panel->frameNow();
                    const auto inHand = model.knobsCard();
                    expectEquals(inHand.layer, layer, what + ": the card in hand in its layer");
                    expect(envelope == 1 ? inHand.amp : inHand.notes, what + ": the card in hand (press " + juce::String(press + 1) + ")");
                    // the card in hand has moved to the envelope card: no slot of the layer is the open one any more
                    expect(model.openSlotOf(layer, 0) < 0 && model.openSlotOf(layer, 1) < 0, what + ": no slot open");
                    expect(! model.typeListOpen(), what + ": no type list");
                }
            };
            envelopeCard("card.A.AMPEG", pv::Part::a, 1, "Amp EG");
            expect(map.find("card.A.AMP") == map.find("card.A.AMPEG"), "card.A.AMP answers as Amp EG");
            envelopeCard("card.A.EG", pv::Part::a, 2, "EG");
            expect(map.find("card.A.NOTES") == nullptr, "no Notes card");
            // on layer B, layer B's
            expect(panel->clickForMcp("tab.layerB").startsWith("Clicked"));
            panel->frameNow();
            envelopeCard("card.B.AMPEG", pv::Part::b, 1, "layer B's Amp EG");
            envelopeCard("card.B.EG", pv::Part::b, 2, "layer B's EG");
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
            panel->frameNow();
            model.openHomeFor(0);
            model.clickPage(coolsynth::ui::InterfaceModel::macrosPage);
            panel->frameNow();
        }

        beginTest("A knob's rings are ModRoutings::movers of its setting; a routing removed in the knob's box is gone from the Matrix, in one undo step");
        {
            auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1"));
            expect(cutoff != nullptr);
            if (cutoff != nullptr)
            {
                const auto movers = routings.movers("pA.p2.p1");
                expect(! movers.empty(), "Warmth moves P2's cutoff");
                // WP09: the two largest by size, sign ignored, as rings (Rack::shownOn); one at 0 % none
                const auto shownRings = rack.shownOn("pA.p2.p1").rings;
                expectEquals(static_cast<int>(cutoff->rings.size()), static_cast<int>(shownRings.size()), "a ring each of the two largest");
                for (std::size_t i = 0; i < shownRings.size() && i < cutoff->rings.size(); ++i)
                {
                    expect(cutoff->rings[i].colour == rack.sourceColour(shownRings[i].source), "in its source's colour");
                    const auto ring = rack.ringOf(shownRings[i], cutoff->value());
                    expectWithinAbsoluteError(cutoff->rings[i].to, ring.to, 1.0e-5f);
                    expectWithinAbsoluteError(cutoff->rings[i].from, ring.from, 1.0e-5f);
                }
                {
                    // a synced delay's taps: its Division at the tempo the Play strip shows (D381); F1 is Supersaw's Delay
                    const auto prefix = model.slotsOf(3, 0)[6].typeId.upToLastOccurrenceOf(".", false, false);
                    auto* sync = synth->getValueTreeState().getParameter(prefix + ".p4");
                    auto* division = synth->getValueTreeState().getParameter(prefix + ".p5");
                    expect(sync != nullptr && division != nullptr, "F1's Sync and Division");
                    const auto secondTap = [](const juce::Path& p)
                    {
                        std::vector<float> xs;
                        for (juce::PathFlatteningIterator i(p); i.next();)
                            if (xs.empty() || std::abs(i.x1 - xs.back()) > 0.01f)
                                xs.push_back(i.x1);
                        return xs.size() > 1 ? xs[1] : -1.0f;
                    };
                    if (sync != nullptr && division != nullptr)
                    {
                        const float unsynced = secondTap(rack.screenOf(2, 6).line);
                        sync->setValueNotifyingHost(1.0f);
                        division->setValueNotifyingHost(8.0f / 13.0f); // 1/4
                        const float quarterMs = coolsynth::synth::delayDivisionMs(8, synth->tempoBpm());
                        expectWithinAbsoluteError(secondTap(rack.screenOf(2, 6).line), 10.0f + 16.0f * quarterMs / 375.0f, 0.01f,
                                                  "synced: 1/4 at " + juce::String(synth->tempoBpm(), 1) + " BPM");
                        expect(std::abs(secondTap(rack.screenOf(2, 6).line) - unsynced) > 1.0f, "not the time in ms");
                        sync->setValueNotifyingHost(0.0f);
                        expectWithinAbsoluteError(secondTap(rack.screenOf(2, 6).line), unsynced, 0.01f, "unsynced again: the time in ms");
                    }
                }
                expect(panel->clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"), "its name opens its box");
                expect(rack.box().isOpen());
                expectEquals(static_cast<int>(rack.box().rows().size()), static_cast<int>(movers.size()), "a row each");
                const auto lines = [&]
                {
                    int n = 0;
                    for (const auto& r : routings.rows())
                        n += r.targetId == "pA.p2.p1" && r.kind != coolsynth::ui::RoutingRow::Kind::builtIn ? 1 : 0;
                    return n;
                };
                const int before = lines();
                expect(panel->clickForMcp("box.row.1.remove").startsWith("Clicked"), "remove");
                expectEquals(lines(), before - 1, "gone");
                panel->frameNow();
                expectEquals(static_cast<int>(cutoff->rings.size()), static_cast<int>(rack.shownOn("pA.p2.p1").rings.size()), "and it went");
                {
                    bool warmth = false;
                    for (const auto& r : rack.shownOn("pA.p2.p1").rings)
                        warmth = warmth || routings.sourceName(r.layer, r.source) == "Warmth";
                    expect(! warmth, "Warmth's ring went");
                }
                expect(panel->clickForMcp("tab.matrix").startsWith("Clicked"));
                bool listed = false;
                for (const auto& l : board.matrix().lines())
                    listed = listed || (l.row.targetId == "pA.p2.p1" && l.source == "Warmth");
                expect(! listed, "gone from the Matrix");
                expect(synth->undo(), "one undo step");
                panel->frameNow();
                listed = false;
                for (const auto& l : board.matrix().lines())
                    listed = listed || (l.row.targetId == "pA.p2.p1" && l.source == "Warmth");
                expect(listed, "back in the Matrix");
                expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
                expect(! rack.box().isOpen(), "the tab closed the box");
                // the box's amount: one undo step; "Show in the matrix" selects the routing there
                expect(panel->clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"));
                auto* amount = state.getParameter("pA.mod1.amount");
                const float was = amount->getValue();
                expect(panel->clickForMcp("box.row.1.amount", 0.75).startsWith("Clicked box.row.1.amount to 0.750"), "set as a knob");
                expectWithinAbsoluteError(amount->convertFrom0to1(amount->getValue()), 0.5f, 1.0e-4f);
                expect(synth->undo());
                expectWithinAbsoluteError(amount->getValue(), was, 1.0e-6f);
                expect(panel->clickForMcp("box.matrix").startsWith("Clicked"));
                expectEquals(view.tab, 2, "the Matrix tab");
                const int selected = board.matrix().selection();
                expect(selected >= 0 && board.matrix().lines()[static_cast<std::size_t>(selected)].row.targetId == "pA.p2.p1", "the routing selected");
                expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
                // Reset: the setting back to its start, one undo step
                expect(panel->clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"));
                auto* p = state.getParameter("pA.p2.p1");
                const float cut = p->getValue();
                expect(panel->clickForMcp("box.reset").startsWith("Clicked"));
                expectWithinAbsoluteError(p->getValue(), p->getDefaultValue(), 1.0e-6f, "reset");
                expect(synth->undo());
                expectWithinAbsoluteError(p->getValue(), cut, 1.0e-6f);
                expect(panel->clickForMcp("box.close").startsWith("Clicked"));
                expect(! rack.box().isOpen());
            }
        }

        beginTest("WP09, WP36: the value in use, its live dot: a generator's level, pan, amount and pitch, the Amp's Level and Pan, LFO 1 Rate, none on a silent layer or with Sync");
        {
            namespace sv3 = coolsynth::synth::v3;
            sv3::LiveFrame frame {};
            auto& layer = frame.layers[0];
            const auto in = [&](const char* id) { return rack.liveValueOf(*state.getParameter(id), frame); };
            expect(! in("pA.g1.level").has_value() && ! in("pA.mix.level").has_value() && ! in("pA.lfo1.rate").has_value(), "a silent layer: none");
            layer.voices = 1;
            layer.slots[1].level = 0.5f;
            layer.slots[1].pan = -0.5f;
            layer.slots[1].amount = 0.25f;
            expectWithinAbsoluteError(in("pA.g2.level").value_or(-1.0f), 0.5f, 1.0e-5f);
            expectWithinAbsoluteError(in("pA.g2.pan").value_or(-1.0f), 0.25f, 1.0e-5f);
            expectWithinAbsoluteError(in("pA.g2.amount").value_or(-1.0f), 0.25f, 1.0e-5f);
            // the pitch on Semitone (D444 view 3): the set semitone moved by the difference, held at the knob's end
            auto* semi = state.getParameter("pA.g2.semi");
            const auto plain = [&](const char* p) { auto* q = state.getParameter(p); return q->convertFrom0to1(q->getValue()); };
            layer.slots[1].pitch = plain("pA.g2.oct") * 12.0f + plain("pA.g2.semi") + plain("pA.g2.fine") / 100.0f + 3.0f;
            expectWithinAbsoluteError(in("pA.g2.semi").value_or(-1.0f), semi->convertTo0to1(plain("pA.g2.semi") + 3.0f), 1.0e-4f, "three semitones up");
            layer.slots[1].pitch += 40.0f;
            expectWithinAbsoluteError(in("pA.g2.semi").value_or(-1.0f), 1.0f, 1.0e-5f, "beyond the knob's end: at its end");
            layer.ampLevelDb = -6.0f;
            layer.ampPan = 0.5f;
            auto* level = state.getParameter("pA.mix.level");
            expectWithinAbsoluteError(in("pA.mix.level").value_or(-1.0f), level->convertTo0to1(-6.0f), 1.0e-5f);
            expectWithinAbsoluteError(in("pA.mix.pan").value_or(-1.0f), 0.75f, 1.0e-5f);
            // LFO 1 Rate: the knob's rate times 2 to the octaves; none with Sync on
            auto* rate = state.getParameter("pA.lfo1.rate");
            auto* sync = state.getParameter("pA.lfo1.sync");
            const float wasSync = sync->getValue();
            sync->setValueNotifyingHost(0.0f);
            layer.lfoRateOctaves[0] = 1.0f;
            expectWithinAbsoluteError(in("pA.lfo1.rate").value_or(-1.0f), rate->convertTo0to1(juce::jlimit(0.01f, 50.0f, rate->convertFrom0to1(rate->getValue()) * 2.0f)), 1.0e-4f, "an octave up");
            sync->setValueNotifyingHost(1.0f);
            expect(! in("pA.lfo1.rate").has_value(), "with Sync the knob's rate is not used");
            sync->setValueNotifyingHost(wasSync);
            // the knob draws it only where it differs by more than a pixel of travel (D387). WP36: a live dot on the ring's
            // middle line (the 18 knob's at 6.96, was the arc's 10.5), no live arc
            auto smallOne = std::make_unique<Knob>(rack.skin(), model, rack.repaints(), 18.0f, false);
            auto& small = *smallOne;
            small.place({ 0, 0, 18, 18 });
            small.bind(state.getParameter("pA.g2.level"));
            const float travel = coolsynth::kit::knobGeometry(small.look()).middle * juce::MathConstants<float>::pi * 1.5f;
            expect(! small.setLive(small.value() + 0.9f / travel), "under a pixel: none");
            const float liveAt = small.value() + 1.5f / travel <= 1.0f ? small.value() + 1.5f / travel : small.value() - 1.5f / travel;
            expect(small.setLive(liveAt) || small.liveShown().has_value(), "over a pixel: shown");
        }

        beginTest("WP09: a source dragged onto a knob: a press that does not move chooses the chip; what lights; the hint line; +25 % in one undo step and the box beside the knob");
        {
            namespace sv3 = coolsynth::synth::v3;
            using Reach = coolsynth::ui::ModRoutings::Reach;
            const auto src = [](sv3::ModSource s) { return static_cast<int>(s); };
            const juce::String id = "pA.g1.p4"; // G1 VA's Detune: card.A.G1.knob.8 (0.12.0, WP38, Q4 B: was knob.3)
            for (const auto& r : routings.movers(id))
                routings.remove(r);
            asLoaded(); // 0.32.0 (D647): G1 alone shows 13 again, Detune among them
            // WP29 bundle 4: a chip from "+ Add modulator" where the sound does not use it. 0.11.0 (WP34): Env 1 and Env 2
            // have no chip (they are the Amp EG and EG cards) and are not in the menu, so Env 3's chip is dragged here (was
            // Env 2's), and LFO 1's chip clicked after it (was Env 1's)
            if (map.find("source.env3") == nullptr)
            {
                expect(panel->clickForMcp("source.add", std::nullopt, "Env 3").startsWith("Clicked"));
                expect(panel->clickForMcp("source.lfo1").startsWith("Clicked"));
                panel->frameNow();
            }
            auto* chip = map.find("source.env3");
            auto* detune = dynamic_cast<Knob*>(map.find("card.A.G1.knob.8"));
            expect(chip != nullptr && detune != nullptr, "Env 3's chip and Detune");
            const int env3 = src(sv3::ModSource::env3);
            const auto env3Name = routings.sourceName(0, env3);
            const auto press = [](juce::Component& c, juce::Point<float> at, juce::Point<float> down, bool dragged)
            {
                auto mouse = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent(mouse, at, dragged ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                        &c, &c, now, down, now, 1, dragged);
            };
            const auto envRowOn = [&](const juce::String& on, int source) -> std::optional<coolsynth::ui::RoutingRow>
            {
                for (const auto& r : routings.movers(on))
                    if (r.source == source)
                        return r;
                return std::nullopt;
            };
            const auto onBoard = [&](Knob& k) { return board.getLocalPoint(&k, k.centre()); };
            const auto boxSide = [&](Knob& k, const juce::String& what)
            {
                // D489, WP29's knobBox() (D420 before): right of the knob's 48 column, 10 after it (34 after its middle),
                // else left, 10 before; its top 30 over the knob's middle
                const auto anchor = board.getLocalArea(k.getParentComponent(), k.box().toFloat()).withSizeKeepingCentre(48.0f, static_cast<float>(k.box().getHeight()));
                const auto box = board.getLocalArea(rack.box().getParentComponent(), rack.box().getBounds()).toFloat();
                const bool right = std::abs(box.getX() - (anchor.getRight() + 10.0f)) < 1.0f;
                const bool left = std::abs(box.getRight() - (anchor.getX() - 10.0f)) < 1.0f;
                expect(right || left, what + ": the box 10 beside the knob, at " + box.toString() + ", the knob's column " + anchor.toString());
                expect(box.getX() >= 0.0f && box.getRight() <= static_cast<float>(board.getWidth()), what + ": inside the window");
                logMessage(what + ": the box " + (right ? "right" : left ? "left" : "elsewhere") + " of the knob, at " + box.toString()
                           + "; the knob's column " + anchor.toString());
                return box;
            };
            if (chip != nullptr && detune != nullptr)
            {
                const auto start = chip->getLocalBounds().toFloat().getCentre();
                const auto onDetune = chip->getLocalPoint(detune, detune->centre());
                // a press that does not move is a click: the chip chosen (D420)
                view.selectedModulator = "lfo1"; // 0.11.0 (WP34): another shown chip (Env 1 has none now)
                chip->mouseDown(press(*chip, start, start, false));
                chip->mouseUp(press(*chip, start, start, false));
                expect(! rack.dragOn(), "a click, no drag");
                expectEquals(view.selectedModulator, juce::String("env3"), "the click chose Env 3");
                // a drag from 5 px (the two-faces mock-up); a notice from the last action (the box's x, WP15 E13) goes
                // as the drag starts (0.9.6, TODO 62), not when it times out
                board.setNotice("Modulation removed", 5000);
                chip->mouseDown(press(*chip, start, start, false));
                chip->mouseDrag(press(*chip, start.translated(0.0f, -4.0f), start, true));
                expect(! rack.dragOn(), "4 px: still a press");
                chip->mouseDrag(press(*chip, start.translated(0.0f, -6.0f), start, true));
                expect(rack.dragOn(), "6 px: a drag");
                const auto lit = rack.litNames();
                expect(lit.contains("card.A.G1.knob.8"), "Detune lights for Env 3: " + lit.joinIntoString(", "));
                expect((detune->dashedFor() & Knob::dashDrag) != 0, "WP36: Detune's empty track dashed, no ring");
                for (const auto& n : lit)
                {
                    expect(n.startsWith("card.") || n.startsWith("layer."), n + ": only the rack's knobs and bars light, never a macro"); // 0.34.0: the Layer lane's too
                    juce::RangedAudioParameter* p = nullptr;
                    if (auto* k = dynamic_cast<Knob*>(map.find(n)))
                        p = k->parameter();
                    expect(p == nullptr || routings.reach(0, env3, p->getParameterID()) == Reach::yes, n + " lights and can take Env 3");
                }
                logMessage("Env 3 lights " + juce::String(lit.size()) + ": " + lit.joinIntoString(", "));
                expect(valueOf(map, "drag.copy").contains(env3Name), valueOf(map, "drag.copy"));
                expect(rack.dragLine() == env3Name + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "drop onto a highlighted knob: modulate", rack.dragLine());
                chip->mouseDrag(press(*chip, onDetune, start, true));
                const auto over = env3Name + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 ")) + routings.targetName(0, id)
                                  + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "drop: modulate";
                expect(rack.dragLine() == over, rack.dragLine() + " / " + over);
                expect(rack.dragSays().contains("over card.A.G1.knob.8"), rack.dragSays());
                panel->frameNow(); // a frame keeps the drag's words on the hint line
                expect(board.hintLine().says() == over, "the hint line: " + board.hintLine().says());
                const auto rowsBefore = routings.rows().size();
                chip->mouseUp(press(*chip, onDetune, start, true));
                expect(! rack.dragOn(), "let go");
                expectEquals(detune->dashedFor() & Knob::dashDrag, 0, "the dashed track goes with the drag");
                expectEquals(static_cast<int>(routings.rows().size()), static_cast<int>(rowsBefore) + 1, "one routing more");
                const auto added = envRowOn(id, env3);
                expect(added.has_value() && std::abs(added->amount - 0.25f) < 1.0e-5f, "Env 3 on Detune at +25 %");
                expect(board.hintLine().says().contains("Modulation added: " + env3Name), board.hintLine().says());
                expect(rack.box().isOpen() && rack.box().place().setting.id == id, "Detune's box open");
                if (rack.box().isOpen())
                {
                    const auto box = boxSide(*detune, "Detune");
                    const float middle = onBoard(*detune).y;
                    expect(std::abs(box.getY() - (middle - 30.0f)) < 1.0f, "the box's top 30 over the knob's middle: " + juce::String(box.getY(), 2) + " and " + juce::String(middle, 2));
                }
                expect(synth->undo(), "one undo step");
                panel->frameNow();
                expect(! envRowOn(id, env3).has_value(), "the drop undone at once");
                expect(panel->clickForMcp("box.close").startsWith("Clicked") || ! rack.box().isOpen());
            }
            if (chip != nullptr && detune != nullptr)
            {
                // a source that modulates the knob already: no second routing, its box opens
                expect(routings.add(0, env3, id, 0.4f) >= 0);
                panel->frameNow();
                const auto rowsBefore = routings.rows().size();
                rack.startDrag(env3, *chip);
                rack.moveDrag(onBoard(*detune));
                expect(rack.dragLine().contains("+40 %") && rack.dragLine().endsWith("drop: modulation"), rack.dragLine());
                expect(! rack.litNames().contains("card.A.G1.knob.8"), "a knob it modulates already does not light");
                const auto said = rack.dropDrag(onBoard(*detune));
                expect(said.contains("already"), said);
                expectEquals(static_cast<int>(routings.rows().size()), static_cast<int>(rowsBefore), "no routing more");
                expect(envRowOn(id, env3).has_value() && std::abs(envRowOn(id, env3)->amount - 0.4f) < 1.0e-5f, "its amount kept");
                expect(rack.box().isOpen() && rack.box().place().setting.id == id, "its box open");
                // nothing under the tip: nothing added
                rack.startDrag(env3, *chip);
                expectEquals(rack.dropDrag({ 2.0f, 2.0f }), juce::String("No modulation added."));
                expectEquals(static_cast<int>(routings.rows().size()), static_cast<int>(rowsBefore), "nothing added");
                expect(! rack.box().isOpen(), "a drag closes the box first");
                for (const auto& r : routings.movers(id))
                    routings.remove(r);
                panel->frameNow();
            }
            // what lights for each kind of source: only knobs and bars that can take it; a voice source never an effect of the master
            for (const auto s : { sv3::ModSource::env1, sv3::ModSource::lfo1, sv3::ModSource::glfo1, sv3::ModSource::velocity, sv3::ModSource::macro1 })
            {
                if (chip == nullptr)
                    break;
                rack.startDrag(src(s), *chip);
                const auto lit = rack.litNames();
                int checked = 0;
                for (const auto& n : lit)
                    if (auto* k = dynamic_cast<Knob*>(map.find(n)); k != nullptr && k->parameter() != nullptr)
                    {
                        ++checked;
                        expect(routings.reach(0, src(s), k->parameter()->getParameterID()) == Reach::yes, routings.sourceName(0, src(s)) + " lights " + n);
                    }
                expect(! lit.isEmpty(), routings.sourceName(0, src(s)) + " lights something");
                if (auto* delayTime = dynamic_cast<Knob*>(map.find("card.M.F1.knob.1")); delayTime != nullptr && delayTime->parameter() != nullptr)
                {
                    const bool can = routings.reach(0, src(s), delayTime->parameter()->getParameterID()) == Reach::yes;
                    expect(lit.contains("card.M.F1.knob.1") == can, routings.sourceName(0, src(s)) + " and the master's Delay Time: lit as it can take it");
                    if (s == sv3::ModSource::velocity)
                        expect(! can, "Velocity, a voice's source, cannot reach a master effect");
                }
                logMessage(routings.sourceName(0, src(s)) + " lights " + juce::String(lit.size()) + " (" + juce::String(checked) + " knobs): " + lit.joinIntoString(", "));
                // where a drop would put the box for each knob lit (D489, as dropDrag places it): right of the knob's
                // 48 column, else left where its right would pass 8 before the window's edge; moved in to stay inside
                if (s == sv3::ModSource::glfo1 || s == sv3::ModSource::env1)
                {
                    const float boxWidth = static_cast<float>(rack.box().getWidth());
                    juce::StringArray places;
                    for (const auto& n : lit)
                        if (auto* k = dynamic_cast<Knob*>(map.find(n)))
                        {
                            auto anchor = board.getLocalArea(k->getParentComponent(), k->box().toFloat());
                            if (k->look().size >= 30.0f)
                                anchor = anchor.withSizeKeepingCentre(48.0f, anchor.getHeight());
                            float x = anchor.getRight() + 10.0f;
                            juce::String side = "right";
                            if (x + boxWidth > static_cast<float>(board.getWidth()) - 8.0f)
                            {
                                x = anchor.getX() - 10.0f - boxWidth;
                                side = "left";
                            }
                            if (x < 0.0f)
                                side += ", moved in";
                            places.add(n + " " + side);
                        }
                    logMessage("the box after a drop (" + juce::String(boxWidth, 0) + " wide): " + places.joinIntoString("; "));
                }
                rack.cancelDrag();
            }
            // Velocity dropped on the master's Delay Time: no routing, the reason on the hint line
            if (auto* delayTime = dynamic_cast<Knob*>(map.find("card.M.F1.knob.1")); delayTime != nullptr && chip != nullptr)
            {
                const auto rowsBefore = routings.rows().size();
                rack.startDrag(src(sv3::ModSource::velocity), *chip);
                rack.moveDrag(onBoard(*delayTime));
                expect(rack.dragLine().contains("can't modulate"), rack.dragLine());
                const auto said = rack.dropDrag(onBoard(*delayTime));
                expect(said.contains("can't modulate"), said);
                expectEquals(static_cast<int>(routings.rows().size()), static_cast<int>(rowsBefore), "no routing");
            }
            // a macro's name dragged by the mouse, as a chip (D420)
            if (auto* macroName = map.find("macro.1.name"); macroName != nullptr && detune != nullptr)
            {
                expect(macroName->isVisible() && macroName->getWidth() > 0, "macro 1's name is there to drag");
                const auto start = macroName->getLocalBounds().toFloat().getCentre();
                const auto onDetune = macroName->getLocalPoint(detune, detune->centre());
                macroName->mouseDown(press(*macroName, start, start, false));
                macroName->mouseDrag(press(*macroName, start.translated(0.0f, 8.0f), start, true));
                expect(rack.dragOn(), "a macro's name drags");
                macroName->mouseDrag(press(*macroName, onDetune, start, true));
                macroName->mouseUp(press(*macroName, onDetune, start, true));
                const auto row = envRowOn(id, src(sv3::ModSource::macro1));
                expect(row.has_value() && std::abs(row->amount - 0.25f) < 1.0e-5f, "Macro 1 on Detune at +25 %");
                expect(synth->undo(), "one undo step");
                panel->frameNow();
                if (rack.box().isOpen())
                    expect(panel->clickForMcp("box.close").startsWith("Clicked"));
                logMessage("macro.1.name: " + valueOf(map, "macro.1.name") + "; its hint line: " + macroName->getHelpText());
                expect(macroName->getHelpText().endsWith(juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "drag the handle onto a knob to assign"), macroName->getHelpText()); // q14 A
            }
            // Escape puts the source back
            if (chip != nullptr)
            {
                rack.startDrag(env3, *chip);
                expect(panel->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)), "Escape taken");
                expect(! rack.dragOn(), "Escape ends the drag");
            }
            // the Amp's Level (questions-6.html?q=5): its box headed "A · Amp" and "Level". 0.11.0 (WP34): Level is a
            // hidden place of the Amp EG card (its four show Env 1's A D S R), so the card is opened by its bigger arrow
            // (WP39; was its side tab) and the drop goes onto the opened card's Level; the box is headed "A · Amp EG".
            // 0.34.0 (D665): the layer's level is the Layer lane's Output card's Volume (layer.output.knob.1), in view; the
            // box is headed "A · Output"
            if (panel->board().rack().layerLane().isVisible() == false && synth->getInterfaceModel().layerEmpty(1))
            {
                // the Layer lane only with two layers (0.34.0): layer B added, layer A picked again
                panel->board().addLayerB();
                panel->board().showTab(0);
                panel->frameNow();
            }
            {
                auto* level = dynamic_cast<Knob*>(map.find("layer.output.knob.1"));
                expect(level != nullptr && level->parameter() != nullptr && level->parameter()->getParameterID() == "pA.mix.level", "the layer's Volume knob");
                if (level != nullptr && chip != nullptr)
                {
                    rack.startDrag(env3, *chip);
                    expect(rack.litNames().contains(map.nameOf(*level)), "the layer's Volume lights");
                    const auto said = rack.dropDrag(onBoard(*level));
                    expect(said.startsWith("Modulation added: " + env3Name), said);
                    expect(rack.box().isOpen(), "its box");
                    expectEquals(rack.box().place().where, juce::String(juce::CharPointer_UTF8("A \xc2\xb7 Output")));
                    expectEquals(rack.box().place().setting.name, juce::String("Volume"));
                    if (rack.box().isOpen())
                        (void) boxSide(*level, "the layer's Volume");
                    expect(synth->undo());
                    panel->frameNow();
                    if (rack.box().isOpen())
                        expect(panel->clickForMcp("box.close").startsWith("Clicked"));
                }
                panel->frameNow();
            }
            // the copy holds a long name whole (D427)
            {
                using coolsynth::panel::DragLayer;
                const float longOne = DragLayer::copyWidthFor("Global LFO 1"), shortOne = DragLayer::copyWidthFor("Env 2");
                expect(shortOne >= 74.0f && longOne >= shortOne, "the copy 74 wide at least");
                logMessage("the copy: " + juce::String(shortOne, 1) + " wide for Env 2, " + juce::String(longOne, 1) + " for Global LFO 1");
            }
            // what one move of the drag costs to draw: the board under the copy and the line, at 175 % with the software
            // renderer (WP08's numbers: 3.8 ms a live pass with a note on three LFOs, 4.2 ms every slot filled)
            if (chip != nullptr)
            {
                auto& layerOver = rack.dragLayer();
                rack.startDrag(env3, *chip);
                auto tip = board.getLocalPoint(chip, chip->getLocalBounds().toFloat().getCentre());
                juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(board.getWidth()) * 1.75f), juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f),
                                  true, juce::SoftwareImageType());
                const auto paintRegion = [&](const juce::RectangleList<int>& region)
                {
                    juce::Graphics g(image);
                    g.addTransform(juce::AffineTransform::scale(1.75f));
                    g.reduceClipRegion(region);
                    const double t0 = juce::Time::getMillisecondCounterHiRes();
                    board.paintEntireComponent(g, true);
                    return juce::Time::getMillisecondCounterHiRes() - t0;
                };
                const auto paintArea = [&](juce::Rectangle<int> area) { return paintRegion(juce::RectangleList<int>(area)); };
                const auto medianOf = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
                (void) paintArea(board.getLocalBounds()); // the kept images made
                std::vector<double> whole, parts, union_;
                for (int i = 0; i < 5; ++i)
                {
                    whole.push_back(paintArea(board.getLocalBounds()));
                    parts.push_back(paintRegion(layerOver.litRegion()));
                    union_.push_back(paintArea(layerOver.litRegion().getBounds()));
                }
                const double first = medianOf(parts);
                logMessage("the lit parts at the drag's start and end, " + juce::String(layerOver.litRegion().getNumRectangles()) + " of them: each its own "
                           + juce::String(first, 2) + " ms, as one rectangle " + juce::String(medianOf(union_), 2) + " ms; the whole board "
                           + juce::String(medianOf(whole), 2) + " ms (medians of five)");
                std::vector<double> ms;
                for (int i = 0; i < 9; ++i)
                {
                    const auto before = layerOver.copyArea().getUnion(layerOver.lineArea());
                    tip = tip.translated(-6.0f, -4.0f);
                    rack.moveDrag(tip);
                    const auto area = before.getUnion(layerOver.copyArea().getUnion(layerOver.lineArea())).withTrimmedBottom(-14.0f).expanded(2.0f);
                    ms.push_back(paintArea(area.getSmallestIntegerContainer()));
                }
                std::sort(ms.begin(), ms.end());
                {
                    // the last move's area, split: the board under it without the drag, and the drag's own drawing
                    const auto area = layerOver.copyArea().getUnion(layerOver.lineArea()).withTrimmedBottom(-14.0f).expanded(8.0f).getSmallestIntegerContainer();
                    std::vector<double> under, own;
                    for (int i = 0; i < 5; ++i)
                    {
                        layerOver.setVisible(false);
                        under.push_back(paintArea(area));
                        layerOver.setVisible(true);
                        juce::Graphics g(image);
                        g.addTransform(juce::AffineTransform::scale(1.75f));
                        g.reduceClipRegion(area);
                        const double t0 = juce::Time::getMillisecondCounterHiRes();
                        layerOver.paintEntireComponent(g, true);
                        own.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
                    }
                    logMessage("a move's area " + area.toString() + ": the board under it " + juce::String(medianOf(under), 2) + " ms, the drag's own drawing "
                               + juce::String(medianOf(own), 2) + " ms");
                }
                rack.cancelDrag();
                logMessage("a drag's first frame (every lit part, the copy at the chip): " + juce::String(first, 2) + " ms; a move's frame, median of nine: " + juce::String(ms[4], 2)
                           + " ms, worst " + juce::String(ms.back(), 2) + " ms (WP08: 3.8 and 4.2 ms, the budget 3)");
            }
            // a layer whose 24 mod slots are full: nothing added, the reason on the hint line
            if (chip != nullptr)
            {
                const juce::StringArray targets { "pA.g1.p1", "pA.g1.p2", "pA.g1.p3", "pA.g1.p4", "pA.g1.level", "pA.g1.pan", "pA.g2.level", "pA.g2.pan" };
                std::vector<std::pair<int, juce::String>> filled;
                for (const auto s : { sv3::ModSource::env1, sv3::ModSource::env3, sv3::ModSource::lfo1, sv3::ModSource::lfo2, sv3::ModSource::velocity, sv3::ModSource::key })
                    for (const auto& t : targets)
                        if (routings.reach(0, src(s), t) == Reach::yes && routings.add(0, src(s), t, 0.1f) >= 0)
                            filled.emplace_back(src(s), t);
                auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1"));
                expect(cutoff != nullptr && cutoff->parameter() != nullptr && routings.reach(0, env3, cutoff->parameter()->getParameterID()) == Reach::full,
                       "the layer's slots are full");
                if (cutoff != nullptr)
                {
                    panel->frameNow();
                    const auto rowsBefore = routings.rows().size();
                    rack.startDrag(env3, *chip);
                    expect(! rack.litNames().contains("card.A.P2.knob.1"), "nothing lights on a full layer");
                    const auto said = rack.dropDrag(onBoard(*cutoff));
                    expectEquals(said, juce::String("Layer A: all 24 mod slots in use."));
                    expectEquals(static_cast<int>(routings.rows().size()), static_cast<int>(rowsBefore), "nothing added");
                }
                // the routings taken out again (a sound loaded anew would change what later tests start from)
                for (const auto& [s, t] : filled)
                    for (const auto& r : routings.movers(t))
                        if (r.source == s && r.kind == coolsynth::ui::RoutingRow::Kind::matrix)
                        {
                            routings.remove(r);
                            break;
                        }
                panel->frameNow();
                expect(routings.reach(0, env3, "pA.p2.p1") != Reach::full, "room again");
            }
        }

        beginTest("WP09, WP36: a shown source's span dragged sets its modulation's amount, one undo step, Shift fine, a double-click removes, its order kept until let go; the cap still turns the knob; a fixed connection is not dragged");
        {
            namespace sv3 = coolsynth::synth::v3;
            const auto src = [](sv3::ModSource s) { return static_cast<int>(s); };
            const juce::String id = "pA.g1.p4"; // G1 VA's Detune: card.A.G1.knob.8 (0.12.0, WP38, Q4 B: was knob.3)
            for (const auto& r : routings.movers(id))
                routings.remove(r);
            expect(routings.add(0, src(sv3::ModSource::env2), id, 0.4f) >= 0 && routings.add(0, src(sv3::ModSource::lfo1), id, 0.25f) >= 0);
            asLoaded(); // 0.32.0 (D647): G1 alone shows 13 again, Detune among them
            auto* detune = dynamic_cast<Knob*>(map.find("card.A.G1.knob.8"));
            // the value at 0.3 (WP15 E12: a press takes a span only on its drawn part): Env 2's span from 0.3 to 0.7, -54 to
            // +54 degrees; LFO 1's, both ways, from 0.05 to 0.55, -121.5 to +13.5
            if (detune != nullptr && detune->parameter() != nullptr)
                detune->parameter()->setValueNotifyingHost(0.3f);
            panel->frameNow();
            expect(detune != nullptr && detune->rings.size() == 2, "Detune with two rings");
            const auto amountOf = [&](sv3::ModSource s)
            {
                for (const auto& r : routings.movers(id))
                    if (r.source == src(s))
                        return r.amount;
                return -9.0f;
            };
            const auto at = [](Knob& k, float radius, float degrees)
            {
                const auto c = k.centre();
                const float a = juce::degreesToRadians(degrees);
                return juce::Point<float>(c.x + radius * std::sin(a), c.y - radius * std::cos(a));
            };
            const auto press = [](Knob& k, juce::Point<float> p, juce::Point<float> down, bool dragged, juce::ModifierKeys mods = {}, int clicks = 1)
            {
                auto mouse = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent(mouse, p, mods.withFlags(dragged ? juce::ModifierKeys::leftButtonModifier : 0), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &k, &k, now, down, now, clicks, dragged);
            };
            if (detune != nullptr && detune->rings.size() == 2)
            {
                auto& k = *detune;
                // WP36 (D535): one ring; a press takes a modulation only on the span of the source shown with `draggable`
                // (the Rack sets it for a selected or armed source), from the cap's edge (less 1) to 2 past the ring, a
                // few degrees past its ends (WP15 E12); the rest of the ring and the cap turn the knob
                const auto geo = coolsynth::kit::knobGeometry(k.look());
                const float mid = geo.middle;
                board.pointAtForTesting(nullptr); // no source under the pointer: nothing outlined, no span shown
                panel->frameNow();
                expectEquals(k.sourceShown(), 0, "no source shown");
                expectEquals(k.ringAt(at(k, mid, 0.0f)), -1, "no span shown: the whole ring is the knob's");
                // Env 2 has no chip since WP34 (it is the EG card) and no other way to select it: its span shown directly,
                // draggable, as the Rack shows a selected source's
                const int env2Index = k.rings[0].source == src(sv3::ModSource::env2) ? 0 : 1;
                k.showSource(src(sv3::ModSource::env2), true);
                expectEquals(static_cast<int>(k.spansShown().size()), 1, "Env 2's span shown");
                expectEquals(k.ringAt(at(k, mid, 0.0f)), env2Index, "on Env 2's span");
                expectEquals(k.ringAt(at(k, geo.outer + 1.5f, 30.0f)), env2Index, "2 past the ring still the span's");
                expectEquals(k.ringAt(at(k, mid, -100.0f)), -1, "on LFO 1's range, not shown: the knob's");
                expectEquals(k.ringAt(at(k, mid, 90.0f)), -1, "on the ring past the span: the knob's (WP15 E12)");
                expectEquals(k.ringAt(at(k, geo.cap - 3.0f, 0.0f)), -1, "the cap: the body");
                expectEquals(k.ringAt(at(k, mid, 180.0f)), -1, "under the knob, where no ring runs");
                expect(k.hitTest(juce::roundToInt(at(k, geo.outer + 1.5f, 0.0f).x), juce::roundToInt(at(k, geo.outer + 1.5f, 0.0f).y)), "the span's top takes the mouse");
                const auto env2Words = routings.sourceName(0, src(sv3::ModSource::env2)) + juce::String(juce::CharPointer_UTF8(" \xe2\x86\x92 ")) + routings.targetName(0, id)
                                       + ": +40 %" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "drag" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 "))
                                       + "Shift: fine" + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "double-click: remove"
                                       + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + "Shift+double-click: 0"; // WP15 E13
                expectEquals(k.hintAt(at(k, mid, -30.0f)), env2Words, "the span's hint line");
                // a drag on Env 2's span: 18 up is +10 %
                const auto ring0 = at(k, mid, 20.0f);
                const float set = k.value();
                k.mouseDown(press(k, ring0, ring0, false));
                for (int i = 1; i <= 6; ++i)
                    k.mouseDrag(press(k, ring0.translated(0.0f, -3.0f * static_cast<float>(i)), ring0, true));
                expectEquals(k.hintAt({ 0.0f, 0.0f }), env2Words.replace("+40 %", "+50 %"), "while dragged, the ring's line with its new amount");
                k.mouseUp(press(k, ring0.translated(0.0f, -18.0f), ring0, true));
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), 0.5f, 0.003f, "18 up: +10 %");
                expectWithinAbsoluteError(k.value(), set, 1.0e-6f, "the knob's own value unmoved");
                expect(synth->undo(), "one undo step");
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), 0.4f, 1.0e-4f, "the drag undone at once");
                panel->frameNow();
                // Shift: 80 up is +10 %
                k.mouseDown(press(k, ring0, ring0, false));
                k.mouseDrag(press(k, ring0.translated(0.0f, -80.0f), ring0, true, juce::ModifierKeys::shiftModifier));
                k.mouseUp(press(k, ring0.translated(0.0f, -80.0f), ring0, true));
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), 0.5f, 0.003f, "Shift: 80 up is +10 %");
                expect(synth->undo());
                panel->frameNow();
                // LFO 1's span, shown by the Rack while its chip is under the pointer (WP15 E14's outline, WP36's span),
                // dragged past Env 2: the order holds until the mouse is let go (D425)
                k.showSource(0, false);
                auto* lfoChip = map.find("source.lfo1");
                expect(lfoChip != nullptr, "LFO 1's chip");
                board.pointAtForTesting(lfoChip);
                panel->frameNow();
                expectEquals(k.sourceShown(), src(sv3::ModSource::lfo1), "LFO 1's chip pointed at: its span on Detune");
                if (k.sourceShown() != src(sv3::ModSource::lfo1))
                    k.showSource(src(sv3::ModSource::lfo1), true); // the rest of the check goes on
                const auto ring1 = at(k, mid, -30.0f);
                expectEquals(k.ringAt(ring1), 1 - env2Index, "on LFO 1's span");
                expectEquals(k.ringAt(at(k, mid, 45.0f)), -1, "on Env 2's range, not shown now: the knob's");
                k.mouseDown(press(k, ring1, ring1, false));
                k.mouseDrag(press(k, ring1.translated(0.0f, -45.0f), ring1, true));
                panel->frameNow();
                expect(rack.ringRow(k, 1).has_value() && rack.ringRow(k, 1)->source == src(sv3::ModSource::lfo1), "LFO 1 still the second ring while held");
                expectWithinAbsoluteError(amountOf(sv3::ModSource::lfo1), 0.5f, 0.003f, "45 up: +25 %");
                k.mouseUp(press(k, ring1.translated(0.0f, -45.0f), ring1, true));
                panel->frameNow();
                expect(rack.ringRow(k, 0).has_value() && rack.ringRow(k, 0)->source == src(sv3::ModSource::lfo1), "let go: LFO 1, now the larger, the first ring");
                expect(synth->undo());
                board.pointAtForTesting(nullptr);
                panel->frameNow();
                expectEquals(k.sourceShown(), 0, "the pointer off the chip: no span");
                k.showSource(src(sv3::ModSource::env2), true); // Env 2's again, as above
                panel->frameNow();
                // a double-click removes the modulation (WP15 E13), Shift with it sets 0; each one undo step; the ring goes
                // (0 % has none)
                k.mouseDoubleClick(press(k, ring0, ring0, false, {}, 2));
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), -9.0f, 1.0e-6f, "a double-click: removed");
                panel->frameNow();
                expectEquals(static_cast<int>(k.rings.size()), 1, "its ring gone");
                expect(synth->undo());
                panel->frameNow();
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), 0.4f, 1.0e-4f);
                k.mouseDoubleClick(press(k, ring0, ring0, false, juce::ModifierKeys::shiftModifier, 2));
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), 0.0f, 1.0e-6f, "Shift with a double-click: 0");
                panel->frameNow();
                expectEquals(static_cast<int>(k.rings.size()), 1, "the 0 % one has no ring");
                expect(synth->undo());
                panel->frameNow();
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), 0.4f, 1.0e-4f);
                // what one step of a ring drag costs to draw: the knob's own area and the hint line, at 175 % with the
                // software renderer (WP08's numbers: 3.8 ms a live pass with a note on three LFOs, 4.2 ms every slot filled)
                {
                    juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(board.getWidth()) * 1.75f),
                                      juce::roundToInt(static_cast<float>(board.getHeight()) * 1.75f), true, juce::SoftwareImageType());
                    const auto paintArea = [&](juce::Rectangle<int> area)
                    {
                        juce::Graphics g(image);
                        g.addTransform(juce::AffineTransform::scale(1.75f));
                        g.reduceClipRegion(area);
                        const double t0 = juce::Time::getMillisecondCounterHiRes();
                        board.paintEntireComponent(g, true);
                        return juce::Time::getMillisecondCounterHiRes() - t0;
                    };
                    (void) paintArea(board.getLocalBounds()); // the kept images made
                    const auto knobArea = board.getLocalArea(&k, k.getLocalBounds());
                    const auto hintArea = board.getLocalArea(&board.hintLine(), board.hintLine().getLocalBounds());
                    std::vector<double> knobMs, hintMs;
                    k.mouseDown(press(k, ring0, ring0, false));
                    for (int i = 1; i <= 9; ++i)
                    {
                        k.mouseDrag(press(k, ring0.translated(0.0f, -2.0f * static_cast<float>(i)), ring0, true));
                        knobMs.push_back(paintArea(knobArea));
                        hintMs.push_back(paintArea(hintArea));
                    }
                    k.mouseUp(press(k, ring0.translated(0.0f, -18.0f), ring0, true));
                    std::sort(knobMs.begin(), knobMs.end());
                    std::sort(hintMs.begin(), hintMs.end());
                    logMessage("a ring dragged, one step's frame (median of nine): the knob " + juce::String(knobMs[4], 2) + " ms, worst "
                               + juce::String(knobMs.back(), 2) + "; the hint line " + juce::String(hintMs[4], 2) + " ms (WP08: 3.8 and 4.2 ms, the budget 3)");
                    expect(synth->undo(), "the measured drag: one undo step");
                    panel->frameNow();
                }
                // the cap still turns the knob, the spans' amounts kept
                const auto body = at(k, geo.cap - 3.0f, 0.0f);
                k.mouseDown(press(k, body, body, false));
                k.mouseDrag(press(k, body.translated(0.0f, -18.0f), body, true));
                k.mouseUp(press(k, body.translated(0.0f, -18.0f), body, true));
                expectWithinAbsoluteError(k.value(), juce::jmin(1.0f, set + 0.1f), 0.003f, "the body turned");
                expectWithinAbsoluteError(amountOf(sv3::ModSource::env2), 0.4f, 1.0e-4f, "the span's amount kept");
                expect(synth->undo());
                k.showSource(0, false);
                panel->frameNow();
            }
            // a fixed connection's ring (Env 2 to P1's Cutoff, the engine's own, at its 20 %) is not dragged
            auto* env2ToP1 = state.getParameter(coolsynth::parameters::v3::voiceParameterId(coolsynth::parameters::v3::Part::a, "env2ToP1"));
            const float env2ToP1Was = env2ToP1 != nullptr ? env2ToP1->getValue() : 0.0f;
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(env2ToP1))
                ranged->setValueNotifyingHost(ranged->convertTo0to1(0.2f));
            panel->frameNow();
            if (auto* cutoff = dynamic_cast<Knob*>(map.find("card.A.P1.knob.1")))
            {
                int fixedRing = -1;
                for (int i = 0; i < static_cast<int>(cutoff->rings.size()); ++i)
                    if (const auto row = rack.ringRow(*cutoff, i); row.has_value() && row->kind == coolsynth::ui::RoutingRow::Kind::builtIn)
                        fixedRing = i;
                logMessage("P1's Cutoff: " + juce::String(static_cast<int>(cutoff->rings.size())) + " ring(s), the fixed one " + juce::String(fixedRing + 1));
                if (fixedRing >= 0)
                {
                    // WP36: its span shown draggable (as a selected Env 2's would be; Env 2 has no chip), a press on its
                    // middle
                    const auto& drawn = cutoff->rings[static_cast<std::size_t>(fixedRing)];
                    cutoff->showSource(drawn.source, true);
                    const auto p = at(*cutoff, coolsynth::kit::knobGeometry(cutoff->look()).middle, -135.0f + 270.0f * (drawn.from + drawn.to) * 0.5f);
                    expectEquals(cutoff->ringAt(p), fixedRing, "on the fixed connection's span");
                    const auto row = *rack.ringRow(*cutoff, fixedRing);
                    expect(! cutoff->ringHandler.draggable(fixedRing), "not draggable");
                    expect(cutoff->hintAt(p).endsWith(": fixed"), cutoff->hintAt(p));
                    cutoff->mouseDown(press(*cutoff, p, p, false));
                    cutoff->mouseDrag(press(*cutoff, p.translated(0.0f, -30.0f), p, true));
                    cutoff->mouseUp(press(*cutoff, p.translated(0.0f, -30.0f), p, true));
                    const auto after = rack.ringRow(*cutoff, fixedRing);
                    expect(after.has_value() && std::abs(after->amount - row.amount) < 1.0e-6f, "its amount unmoved");
                    juce::String said;
                    expect(! rack.setRingFromOutside(*cutoff, fixedRing, 0.5f, said) && said.contains("fixed"), said);
                    cutoff->showSource(0, false);
                }
                expect(fixedRing >= 0, "P1's Cutoff draws the fixed ring at 20 %");
            }
            if (env2ToP1 != nullptr)
                env2ToP1->setValueNotifyingHost(env2ToP1Was);
            panel->frameNow();
            // the small knob's one band (WP36: the same rule): a shown source's span from its cap's edge (less 1) to 2 past
            // its 16.2 ring; none without a source shown; its cap the body
            {
                auto smallOne = std::make_unique<Knob>(rack.skin(), model, rack.repaints(), 18.0f, false);
                auto& small = *smallOne;
                small.wearRings();
                small.place({ 0, 0, 18, 18 });
                rack.bindKnob(small, { { id, "Detune" }, "A · G1 VA" });
                expectEquals(static_cast<int>(small.rings.size()), 2, "both modulations on it");
                const auto geo = coolsynth::kit::knobGeometry(small.look());
                expectEquals(small.ringAt(at(small, geo.middle, 30.0f)), -1, "no span shown: the knob's");
                small.showSource(src(sv3::ModSource::env2), true);
                expectEquals(small.ringAt(at(small, geo.middle, 30.0f)), 0, "on Env 2's span");
                expectEquals(small.ringAt(at(small, geo.cap - 2.0f, 30.0f)), -1, "its cap: the body");
            }
            for (const auto& r : routings.movers(id))
                routings.remove(r);
            panel->frameNow();
        }

        beginTest("The full view and back; folded and normal; a lane's strip folds its cards (WP39, 0.32.0): each with the board's height as ViewState gives it");
        {
            const auto heightIs = [&](int wanted, const juce::String& state)
            {
                expectEquals(view.designHeight(), wanted, state);
                expectEquals(board.getHeight(), view.designHeight(), state + ": the board");
            };
            // 0.25.0 (D604): the start's views, Controls, Editor and Keys: 232 + 48 + 86 + 522 + 13 + 26 + 69 (was 950); 0.25.1: 232 + 47 + 86 + 523 + 12 + 26 + 68
            const int startHeight = board.getHeight(); // 0.34.0: the heights are layout; what is kept is that they do not move
            heightIs(startHeight, "normal");
            // G2 and G3 filled with a VA each and the row laid out as a load lays it out (0.32.0, D647): three at four
            // knobs and the two combine blocks do not fit the 840, so VA 3 and VA 2 fold, from the right; G1 then takes a
            // knob more while there is room (8 of its 14; the direction's fullest Sources row the same)
            {
                const auto sources = model.slotsOf(0, 0);
                for (int i = 1; i < 3; ++i)
                    if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter(sources[static_cast<std::size_t>(i)].typeId)); t != nullptr && sources[static_cast<std::size_t>(i)].empty)
                        model.setSlotType(0, 0, i, t->choices.indexOf("VA"));
                panel->frameNow();
                asLoaded();
            }
            // the card shows as many knobs as the load gave it (its knob names, 1 to those)
            int shown = 0;
            while (map.find("card.A.G1.knob." + juce::String(shown + 1)) != nullptr)
                ++shown;
            expect(shown > 4 && shown < 14, "G1 shows more than four of its 14, not all: " + juce::String(shown));
            expect(valueOf(map, "card.A.G2").contains("(folded") && valueOf(map, "card.A.G3").contains("(folded"), "VA 2 and VA 3 folded as loaded");
            // 0.32.0 (D647): G1's › (card.A.G1.grow; ".more" and ".arrow" answer as it) widens a card by four knobs where
            // the row has room; here the others are folded already and G1 is the card touched last, so the row cannot
            // widen it and its full view opens over the rows, which dim. Its × (card.A.G1.opened.close; ".opened.shrink",
            // ".opened.grow" and ".opened.arrow" answer as it) closes it
            expect(map.find("card.A.G1.more") == map.find("card.A.G1.grow") && map.find("card.A.G1.arrow") == map.find("card.A.G1.grow"),
                   ".more and .arrow answer as .grow");
            expect(panel->clickForMcp("card.A.G1.more").startsWith("Clicked"));
            expect(rack.unfolded().source() != nullptr && rack.unfolded().isVisible(), "the row cannot widen it: its full view open");
            expect(valueOf(map, "card.A.G1.opened").startsWith("full view, A"), valueOf(map, "card.A.G1.opened"));
            expect(valueOf(map, "card.A.G1.opened.close").contains("closes the full view"), valueOf(map, "card.A.G1.opened.close"));
            if (auto* cross = map.find("card.A.G1.opened.close"))
                expect(cross->getHelpText().contains("Close the full view"), cross->getHelpText());
            for (const char* alias : { "card.A.G1.opened.shrink", "card.A.G1.opened.grow", "card.A.G1.opened.arrow" })
                expect(map.find(alias) != nullptr && map.find(alias) == map.find("card.A.G1.opened.close"), juce::String(alias) + " answers as ×");
            expect(shownWithin(map.find("card.A.G1.opened.dim"), &board), "the rows dimmed under it");
            expect(valueOf(map, "card.A.G1").contains("(all settings"), valueOf(map, "card.A.G1"));
            // every setting in it: its switches and stepped choices in its head line, only knobs below; the card's names
            // for its knobs lead to the full view's (card.A.G1.knob.N is card.A.G1.opened.knob.N while open)
            const int knobs = static_cast<int>(rack.unfolded().knobs().size());
            expectEquals(knobs + rack.unfolded().headWords().size(), 14, "VA's 14: knobs below, switches and choices in the head");
            for (int k = 1; k <= knobs; ++k)
                expect(map.find("card.A.G1.knob." + juce::String(k)) != nullptr
                           && map.find("card.A.G1.knob." + juce::String(k)) == map.find("card.A.G1.opened.knob." + juce::String(k)),
                       "card.A.G1.knob." + juce::String(k) + " leads to the full view's");
            expect(map.find("card.A.G1.opened.knob." + juce::String(knobs + 1)) == nullptr, "no knob past its knobs");
            const auto firstOfRest = "card.A.G1.knob." + juce::String(shown + 1);
            // rows of at most 12 (the picture's room taken from the left lane's 840), balanced
            const int rows = (knobs + 11) / 12;
            expectEquals(rack.unfolded().rowsNow(), rows, "rows of at most 12");
            expectEquals(rack.unfolded().knobsAcrossNow(), (knobs + rows - 1) / rows, "balanced");
            heightIs(startHeight, "opened: over the rows, the window's height kept");
            // a click elsewhere closes it, as the two-faces mock-up has it
            board.mouseDown(mouseOn(rack.row(2), { 600.0f, 50.0f }, juce::ModifierKeys::leftButtonModifier));
            expect(rack.unfolded().source() == nullptr, "a click elsewhere closes it");
            expect(panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"));
            expect(rack.unfolded().source() != nullptr, "its › opens it again");
            // while its full view shows, the card's own › is dimmed and refused
            const auto again = panel->clickForMcp("card.A.G1.grow");
            expect(again.startsWith("Not clicked: all settings shown (card.A.G1's bigger arrow is dimmed)"), again);
            expect(rack.unfolded().source() != nullptr, "still open after the refused click");
            expect(panel->clickForMcp("card.A.G1.opened.close").startsWith("Clicked"), "its × closes it");
            expect(rack.unfolded().source() == nullptr && ! rack.unfolded().isVisible(), "closed");
            expect(valueOf(map, "card.A.G1.grow").contains("normal, " + juce::String(14 - shown) + " hidden"), valueOf(map, "card.A.G1.grow"));
            expect(map.find(firstOfRest) == nullptr, "the rest's names went with it");
            expect(synth->undo() && synth->undo(), "G2 and G3 empty again");
            panel->frameNow();

            // WP39: compact went; the smaller arrow folds a card (0.29.0: 68 wide, no knob), the lane and the window keep
            // their height
            const int sourcesHeight = rack.row(0).getHeight(), filtersHeight = rack.row(1).getHeight();
            expect(panel->clickForMcp("card.A.G1.shrink").startsWith("Clicked"));
            panel->frameNow();
            heightIs(startHeight, "G1 folded: the window's height kept");
            expectEquals(rack.row(0).getHeight(), sourcesHeight, "G1 folded: the lane's height kept");
            expect(valueOf(map, "card.A.G1").contains("(folded"), valueOf(map, "card.A.G1"));
            expect(map.find("card.A.G1.knob.1") == nullptr, "folded: no knob");
            expect(view.cardSizes.count("A.G1") == 1 && view.cardSizes.find("A.G1")->second == 2, "folded by the player (its size 2)");
            expect(rack.laneFolded(0, false), "G1 alone in the lane: the lane folded");
            // Amp EG and EG never fold: their smaller arrow dimmed and refused (0.11.0, WP34: Amp EG, was card.A.AMP).
            // 0.25.0 (D604): the smaller arrow went; Amp EG and EG have no Fold, so no ".fold" nor ".shrink" to click
            expect(map.find("card.A.AMPEG.shrink") == nullptr && map.find("card.A.AMPEG.fold") == nullptr
                       && map.find("card.A.EG.shrink") == nullptr && map.find("card.A.EG.fold") == nullptr, "Amp EG and EG: nothing that folds");
            const auto ampFold = panel->clickForMcp("card.A.AMPEG.shrink");
            expect(ampFold.startsWith("Nothing called"), ampFold);
            // WP39: compact went, its bars with it (a bar dragged, one undo step); covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
            // the Filters' strip folds every card of the lane; the lanes and the window keep their height
            expect(! rack.laneFolded(1, false), "the filters not folded");
            expect(valueOf(map, "rack.A.filters").startsWith("lane strip, a button: a click folds every card of the lane"), valueOf(map, "rack.A.filters"));
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            panel->frameNow();
            expect(rack.laneFolded(1, false), "the filters' strip folds every card of the lane");
            expect(valueOf(map, "rack.A.filters").startsWith("lane strip, a button: every card folded (a click unfolds them all)"), valueOf(map, "rack.A.filters"));
            heightIs(startHeight, "both lanes folded: the window's height kept");
            expectEquals(rack.row(1).getHeight(), filtersHeight, "the filters' lane keeps its height");
            // the effects row no longer folds to a line (WP39). 0.32.0 (D647): as loaded the master's first card, Delay,
            // is open at fewer knobs and Reverb folded beside it (the first card of a row never folds while one knob
            // fits); the strip's click folds both
            expect(panel->clickForMcp("rack.M.effects").startsWith("Clicked"));
            panel->frameNow();
            expect(rack.laneFolded(2, true), "the master's Delay and Reverb folded");
            heightIs(startHeight, "and the master's effects folded");
            // a type chosen into an empty slot of a folded lane: its new card normal, the lane no longer all folded, the
            // window's height kept (it grew while the row was compact). 0.32.0 (D647): a card new to the row comes at four
            // knobs (G2 was folded as VA 2 above, then emptied)
            if (auto* g2 = dynamic_cast<coolsynth::panel::Choosable*>(map.find("card.A.G2.type")))
            {
                juce::String said;
                expect(g2->choose("Noise", said), said);
                panel->frameNow();
                heightIs(startHeight, "G2 filled: the window's height kept");
                expect(valueOf(map, "card.A.G2").contains("(normal, "), valueOf(map, "card.A.G2"));
                expect(! rack.laneFolded(0, false), "G2 normal: the sources not all folded");
                expect(synth->undo());
                panel->frameNow();
                expect(rack.laneFolded(0, false), "undone: G1 alone, folded");
            }
            expect(panel->clickForMcp("rack.M.effects").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"), "the sources' strip, every card folded, unfolds them");
            panel->frameNow();
            heightIs(startHeight, "normal again");
            expect(valueOf(map, "card.A.G1").contains("(normal, "), valueOf(map, "card.A.G1"));
            expect(! rack.laneFolded(0, false) && ! rack.laneFolded(1, false), "the sources and filters unfolded");
            // 0.32.0 (D647): every row's sizes are held as laid out (2 folded, 100 + its knobs), so "nothing folded by the
            // player" is no size 2 on the layer's cards; the master's strip unfolded lays its lane out as a load does:
            // its first card, Delay, open at four knobs or fewer, Reverb folded from the right
            for (const char* key : { "A.G1", "A.P1", "A.P2", "A.P3" })
                expect(view.cardSizes.count(key) == 0 || view.cardSizes.find(key)->second != 2, juce::String(key) + ": not folded");
            expect(! rack.laneFolded(2, true), "the master's lane unfolded: its first card open");
            expect(valueOf(map, "card.M.F1").contains("(normal, ") && ! valueOf(map, "card.M.F1").contains("(normal, 5 knobs"),
                   "the master's Delay open at four knobs or fewer, as laid out: " + valueOf(map, "card.M.F1"));
            expect(valueOf(map, "card.M.F2").contains("(folded"), "the master's Reverb folded from the right, as laid out: " + valueOf(map, "card.M.F2"));
        }

    }
};

static PanelRackWorkTests panelRackWorkTests;

namespace
{
    juce::var rackRequest(int id, const juce::String& method, const juce::var& params = {})
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("jsonrpc", "2.0");
        o->setProperty("id", id);
        o->setProperty("method", method);
        if (! params.isVoid())
            o->setProperty("params", params);
        return juce::var(o);
    }

    juce::String firstTextOf(const juce::var& response) { return response["result"]["content"][0]["text"].toString(); }
}

class McpRackTests final : public juce::UnitTest
{
public:
    McpRackTests() : juce::UnitTest("MCP server: the rack", "Tools") {}

    void runTest() override
    {
        beginTest("the cards read, a knob, a type and a fold clicked, the box opened and worked, pictures");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNumber("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        juce::Component* shown = editor.get();
        auto server = std::make_unique<coolsynth::mcp::Server>("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, [shown] { return shown; }, nullptr), nullptr);
        int id = 300;
        auto call = [&](const juce::String& arguments) { return server->handleMessage(rackRequest(++id, "tools/call", juce::JSON::parse(arguments))); };
        auto click = [&](const juce::String& args) { return firstTextOf(call(R"({"name":"click","arguments":)" + args + "}")); };
        auto readScreen = [&] { return firstTextOf(call(R"({"name":"read_screen","arguments":{}})")); };
        auto& state = synth->getValueTreeState();

        // 0.25.0 (D604): "lid" is an alias of view.editor, the Editor view shown at first
        if (! synth->getViewState().lidOpen)
            expect(click(R"({"name":"lid"})").startsWith("Clicked lid"));
        auto screen = readScreen();
        expect(screen.contains("RACK: the rack of layer A:"), "the rack as text");
        // WP29: a card says its size and knob count; G1 alone in its lane shows every knob it has, its first values first
        // 0.11.0 (WP34 bundle 3): the cards by their names, no codes; WP39: their size "normal" (was "open")
        const auto g1Line = screen.fromFirstOccurrenceOf("card, VA (normal, ", true, false).upToFirstOccurrenceOf("\n", false, false);
        // 0.12.0 (WP38, Q4 B): the VA's first three are Shape, Semitone and Fine now (were Shape, Unison, Detune)
        expect(g1Line.isNotEmpty() && g1Line.contains("knobs") && g1Line.contains("): Shape Saw, Semitone 0, Fine 0.0 ct"), "G1 with its values: " + g1Line);
        const auto f1Line = screen.fromFirstOccurrenceOf("card, Delay (", true, false).upToFirstOccurrenceOf("\n", false, false);
        // 0.32.0 (D647): the first card of the master's lane never folds while one knob fits: Delay loads normal at
        // fewer knobs than four (a card at four knobs, 317, is wider than the room the master's lane leaves)
        expect(f1Line.startsWith("card, Delay (normal, ") && ! f1Line.startsWith("card, Delay (normal, 5")
                   && f1Line.contains("): Time 375 ms"), "the master's F1, its size in a word (WP29 effects lane): " + f1Line);
        // WP39: the side column's two arrows are card.X.Y.grow and card.X.Y.shrink (".arrow" and ".more" aliases of
        // .grow, not listed; ".compact" and the bars gone); the Amp card is Amp EG, card.A.AMPEG (".AMP" an alias); the
        // Notes card's place is the EG card, card.A.EG; the Master effects strip rack.M.effects. 0.25.0 (D604): the side
        // column's one "›" is .grow; the smaller arrow went, ".shrink" an alias of Fold under the picture (.fold), not listed
        for (const char* nameText : { "card.A.G1", "card.A.G1.type", "card.A.G1.grow", "card.A.G1.fold", "card.A.G1.knob.1", "card.A.G1.knob.1.name",
                                  "card.A.G2", "card.A.G2.type", "card.A.AMPEG", "card.A.EG.knob.2", "card.M.F1.fold", "card.M.F1.knob.1", "card.A.I1", // 0.32.0: F1 normal at fewer knobs
                                  "rack.A.sources", "rack.A.filters", "rack.A.effects", "rack.M.effects", "box", "box.close", "box.matrix", "box.reset" })
            expect(screen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);
        for (const char* gone : { "card.A.G1.arrow: ", "card.A.G1.more: ", "card.A.G1.shrink: ", "card.A.G1.compact: ", "card.A.G1.bar.1: " })
            expect(! screen.contains("  " + juce::String(gone)), juce::String("read_screen lists ") + gone);
        expect(! screen.contains("  card.A.NOTES"), "no Notes card");
        expect(screen.contains("Amp Env: Amp Env (Env 1, ") && screen.contains("Filter Env: Filter Env (Env 2, "), "the Amp Env and Filter Env lines (0.34.0, D664)");

        // a knob by a value, one undo puts it back (0.12.0, WP38, Q4 B: Detune is card.A.G1.knob.8, was knob.3; the same
        // for the drags onto it below)
        auto* detune = state.getParameter("pA.g1.p4");
        const float was = detune->getValue();
        expect(click(R"({"name":"card.A.G1.knob.8","value":0.8})").startsWith("Clicked card.A.G1.knob.8 to 0.800"));
        expectWithinAbsoluteError(detune->getValue(), 0.8f, 1.0e-5f);
        expect(synth->undo(), "undo the knob");
        expectWithinAbsoluteError(detune->getValue(), was, 1.0e-6f);
        // a type by name; without one, the types
        expect(click(R"({"name":"card.A.G2.type"})").contains("Wavetable"), "the types listed");
        expect(click(R"({"name":"card.A.G2.type","choice":"Noise"})").startsWith("Clicked card.A.G2.type to Noise"));
        expect(readScreen().contains("card, Noise (normal"), "G2 is Noise"); // by its name (0.11.0, WP34 bundle 3); WP39: "normal"
        expect(synth->undo(), "undo the type");
        // the box: opened by a knob's name, its amount set, closed
        expect(click(R"({"name":"card.A.P2.knob.1.name"})").startsWith("Clicked"));
        screen = readScreen();
        expect(screen.contains("the knob's box: A · Ladder · Cutoff"), "the box as text"); // by its name (0.11.0, WP34 bundle 3)
        expect(screen.contains("moved by Warmth"), "its routing");
        expect(click(R"({"name":"box.row.1.amount"})").startsWith("Not set"), "an amount wants a value");
        expect(click(R"({"name":"box.close"})").startsWith("Clicked"));
        // WP39: folded by name (compact and its bars went): the smaller arrow folds G1, a second click is refused (dimmed),
        // the bigger arrow unfolds it. 0.25.0 (D604): ".shrink" is Fold (.fold). 0.29.0 (D634): on a folded card the same
        // button reads "Open ›" and a click gives the normal card; ".open" answers as it
        expect(click(R"({"name":"card.A.G1.shrink"})").startsWith("Clicked"));
        expect(readScreen().contains("card, VA (folded"), "G1 folded");
        expect(valueOf(panel->board().map(), "card.A.G1.fold").contains("button, Open: folded (a click opens the card to its normal size)"),
               "folded: its button opens it: " + valueOf(panel->board().map(), "card.A.G1.fold"));
        expect(panel->board().map().find("card.A.G1.open") == panel->board().map().find("card.A.G1.fold"), ".open answers as the button");
        expect(click(R"({"name":"card.A.G1.open"})").startsWith("Clicked"));
        expect(readScreen().contains("card, VA (normal, 4 knobs"), "G1 normal again by Open, at four knobs (0.32.0, D647; not all settings)");
        // 0.32.0 (D647): its › widens it by four of its own knobs where the row has room (G1 alone: 533 of the 814 left
        // beside the +), so Detune, card.A.G1.knob.8, is shown again for the drags below
        expect(click(R"({"name":"card.A.G1.grow"})").startsWith("Clicked"));
        expect(readScreen().contains("card, VA (normal, 8 knobs"), "G1 wide: eight knobs");
        expect(panel->board().rack().unfolded().source() == nullptr, "widened in its row, no full view");
        // the effects row no longer folds to a line (WP39): a lane's strip folds its cards and unfolds them. 0.32.0: on the
        // Filters
        expect(click(R"({"name":"rack.A.filters"})").startsWith("Clicked"));
        screen = readScreen();
        expect(screen.contains("card, SVF (folded") && screen.contains("card, Ladder (folded"), "the layer's SVF and Ladder folded by the strip");
        expect(click(R"({"name":"rack.A.filters"})").startsWith("Clicked"));
        screen = readScreen();
        expect(screen.contains("card, SVF (normal, ") && screen.contains("card, Ladder (normal, "), "unfolded by it again");

        // pictures: a card has its size
        auto& map = panel->board().map();
        auto* g1 = map.find("card.A.G1");
        const auto picture = call(R"({"name":"screenshot","arguments":{"area":"card.A.G1","zoom":1}})");
        expectEquals(picture["result"]["content"][0]["type"].toString(), juce::String("image"));
        expect(g1 != nullptr && picture["result"]["content"][1]["text"].toString().contains(juce::String(g1->getWidth()) + " x " + juce::String(g1->getHeight())),
               picture["result"]["content"][1]["text"].toString());
        const auto pictureOf = [&](const char* area) { return call(R"({"name":"screenshot","arguments":{"area":")" + juce::String(area) + R"(","zoom":1}})")["result"]["content"][0]["data"].toString(); };
        // 0.34.0: no Env on the first filter's card, so SVF's Drive is its fourth
        const auto before = pictureOf("card.A.P1.knob.4");
        expect(firstTextOf(call(R"({"name":"set_values","arguments":{"values":{"pA.p1.p3":"12 dB"}}})")).contains("pA.p1.p3"));
        expect(pictureOf("card.A.P1.knob.4") != before, "a value set from outside is in a picture taken at once");

        // WP09 (D443): the drag tool, a source in the air over its target, the names of the copy, the line and a macro's name
        {
            auto drag = [&](const juce::String& args) { return call(R"({"name":"drag","arguments":)" + args + "}"); };
            // WP29 bundle 4: a chip for each source the drag uses, from "+ Add modulator" where the sound does not use it.
            // 0.11.0 (WP34): Env 1 and Env 2 have no chip and are not in the menu (they are the Amp EG and EG cards):
            // the drags use Env 3's chip (was Env 2's), and LFO 1's chip is clicked after the adds (was Env 1's)
            expect(click(R"({"name":"source.env2"})").startsWith("Not clicked: Env 2 is on the Filter Env card (card.A.EG)"), "source.env2 answers where Env 2 went");
            for (const char* added : { "Env 3", "Layer LFO 1" })
                if (const auto chipName = juce::String(added) == "Env 3" ? juce::String("source.env3") : juce::String("source.glfo1"); ! readScreen().contains("  " + chipName + ": "))
                    expect(click(R"({"name":"source.add","choice":")" + juce::String(added) + R"("})").startsWith("Clicked"), added);
            expect(click(R"({"name":"source.lfo1"})").startsWith("Clicked"));
            screen = readScreen();
            for (const char* nameText : { "macro.1.name", "macro.8.name", "source.env3", "source.glfo1" })
                expect(screen.contains("  " + juce::String(nameText) + ": "), juce::String("read_screen lacks ") + nameText);
            expect(! screen.contains("  source.env1: ") && ! screen.contains("  source.env2: "), "no Env 1 or Env 2 chip");
            auto answer = drag(R"({"from":"source.env3","onto":"card.A.G1.knob.8","drop":false})");
            expect(firstTextOf(answer).startsWith("In the air: dragging") && firstTextOf(answer).contains("over card.A.G1.knob.8"), firstTextOf(answer));
            screen = readScreen();
            expect(screen.contains("DRAG: dragging") && screen.contains("lit: "), "read_screen's DRAG line");
            expect(screen.contains("  drag.copy: ") && screen.contains("  drag.line: "), "the copy and the line by name");
            const auto copy = call(R"({"name":"screenshot","arguments":{"area":"drag.copy","zoom":1}})");
            expectEquals(copy["result"]["content"][0]["type"].toString(), juce::String("image"), "a picture of the copy");
            expect(click(R"({"name":"escape"})").contains("the drag put back"), "escape puts it back");
            expect(! readScreen().contains("DRAG: dragging"), "no drag after escape");
            const int rowsBefore = static_cast<int>(synth->getModRoutings().rows().size());
            answer = drag(R"({"from":"source.env3","onto":"card.A.G1.knob.8"})");
            expect(firstTextOf(answer).contains("Modulation added: "), firstTextOf(answer));
            expectEquals(static_cast<int>(synth->getModRoutings().rows().size()), rowsBefore + 1, "one routing more");
            expect(firstTextOf(answer).contains("the knob's box: A"), "its box open in the answer");
            expect(synth->undo(), "one undo step");
            expect(click(R"({"name":"box.close"})").startsWith("Clicked"));
            // 0.10.0: with the lid open the macros' names are in the Macros strip; 0.14.0 (WP40): the Pinned bar is shown
            // by default, its button now Hide pinned
            expect(synth->getViewState().macrosOpen, "the Pinned bar shown");
            answer = drag(R"({"from":"macro.2.name","onto":"nothing"})");
            expect(firstTextOf(answer).contains("No modulation added."), firstTextOf(answer));
            answer = drag(R"({"from":"source.nothing","onto":"card.A.G1.knob.8"})");
            expect(firstTextOf(answer).startsWith("Nothing called") && static_cast<bool>(answer["result"]["isError"]), firstTextOf(answer));
            expectEquals(static_cast<int>(synth->getModRoutings().rows().size()), rowsBefore, "nothing added");
            // WP36: a selected macro's span dragged to an amount, one undo step; one without an amount, and one with no
            // source selected, not (the old ".ring.1" is gone)
            const int macroOne = static_cast<int>(coolsynth::synth::v3::ModSource::macro1);
            for (const auto& r : synth->getModRoutings().movers("pA.g1.p4"))
                if (r.source == macroOne)
                    synth->getModRoutings().remove(r);
            expect(synth->getViewState().macrosOpen, "the Pinned bar still shown (WP40: no click to open it)");
            answer = drag(R"({"from":"macro.1.name","onto":"card.A.G1.knob.8"})");
            expect(firstTextOf(answer).contains("Modulation added: "), firstTextOf(answer));
            expect(click(R"({"name":"box.close"})").startsWith("Clicked"));
            const auto macroAmount = [&]
            {
                for (const auto& r : synth->getModRoutings().movers("pA.g1.p4"))
                    if (r.source == macroOne)
                        return r.amount;
                return -9.0f;
            };
            expectWithinAbsoluteError(macroAmount(), 0.25f, 1.0e-5f, "Macro 1 on Detune at +25 %");
            (void) call(R"({"name":"hover","arguments":{"name":"nothing"}})"); // no source under the pointer
            answer = drag(R"({"from":"card.A.G1.knob.8.span","amount":0.5})");
            expect(firstTextOf(answer).startsWith("Not dragged") && firstTextOf(answer).contains("shows no span"), "no source selected: " + firstTextOf(answer));
            expect(click(R"({"name":"macro.1"})").startsWith("Clicked"), "macro 1 selected");
            screen = readScreen();
            expect(screen.contains("ONE RING: spans: ") && screen.contains("card.A.G1.knob.8 ("), "read_screen's ONE RING line names Detune's span");
            answer = drag(R"({"from":"card.A.G1.knob.8.span","amount":0.5})");
            expect(firstTextOf(answer).startsWith("Dragged card.A.G1.knob.8.span to "), firstTextOf(answer));
            expectWithinAbsoluteError(macroAmount(), 0.5f, 1.0e-4f, "the span at +50 %");
            expect(synth->undo(), "the span's drag one undo step");
            expectWithinAbsoluteError(macroAmount(), 0.25f, 1.0e-4f, "back to +25 %");
            answer = drag(R"({"from":"card.A.G1.knob.8.span"})");
            expect(firstTextOf(answer).startsWith("Not dragged") && static_cast<bool>(answer["result"]["isError"]), firstTextOf(answer));
            (void) click(R"({"name":"escape"})");
            expect(synth->undo(), "the drop undone");
            expectWithinAbsoluteError(macroAmount(), -9.0f, 1.0e-6f, "Macro 1 gone from Detune");
            expect(click(R"({"name":"macros"})").startsWith("Clicked"));
        }
        expect(click(R"({"name":"lid"})").startsWith("Clicked lid"));
        editor.reset();
    }
};

static McpRackTests mcpRackTests;

/*
    The crowded effects lane (D382, D384, WP06-effects-row.md, WP29): every card 80 + 54 per knob + its side column's 21
    (WP40), folded 68 (0.29.0). 0.32.0 (D647): a row is laid out once as a sound loads (every card at four knobs, the last
    folding from the right while that does not fit, then a knob more each from the left while there is room); after
    that only the player's clicks change a card (Open, Fold, the › that widens or opens the full view), and in a full row
    the card touched longest ago steps down (wide to four knobs, then four to folded). The automatic rule before it (the
    even share, "folded by the lane", a touch from outside unfolding its card) and Keep this size are gone. The page's rows
    (coolsynth-etched-effects-row.html) rebuilt on slots filled here. The processor and editor live on the heap.
*/
class PanelEffectsRowTests final : public juce::UnitTest
{
public:
    PanelEffectsRowTests() : juce::UnitTest("Panel: the effects row", "Interface") {}

    /** The page's rows: the slots filled (I1 to I6, F1 to F6), the order of touching, newest first, the kept cards, and
        the cards the load folds. 0.32.0 (D647): worked out by hand from each lane's room (the layer's 840, the master's
        324, each less 6 and its "+" of 22 while a slot is free; in halves 582 each, D641) and each card's 80 + 54 a knob
        + 21 at four knobs or all it has, folded 68: the last fold from the right while the lane is over. The order of
        touching and the kept cards play no part in a load. */
    struct PageRow
    {
        const char* name;
        std::vector<std::pair<const char*, const char*>> filled;
        std::vector<const char*> newestFirst, kept;
        std::vector<const char*> slim;
    };

    static std::vector<std::pair<const char*, const char*>> twelve()
    {
        return { { "I1", "Drive" }, { "I2", "LoFi" }, { "I3", "Phaser" }, { "I4", "Flanger" }, { "I5", "Chorus" }, { "I6", "Compressor" },
                 { "F1", "Delay" }, { "F2", "Reverb" }, { "F3", "EQ" }, { "F4", "Room" }, { "F5", "Pitch" }, { "F6", "Stutter" } };
    }

    /** 0.31.0 (D641): the layer's six with four master effects, so the row keeps its two lanes. 0.32.0 (D647): as loaded,
        the layer's six in its full 840 (no "+"): Drive 209, LoFi 317, Phaser 209, Flanger 317, Chorus 263, Compressor 209
        and the gaps are 1554, so Compressor, Chorus, Flanger and Phaser fold from the right (828); LoFi's fifth knob does
        not fit. The master's four all fold (296 beside the "+"). byHand, touches and frameTimes work on it. */
    static PageRow tenRow()
    {
        auto filled = twelve();
        filled.resize(10); // F5 and F6 left empty
        return { "ten", filled, { "F2", "F1", "I5", "F3", "F4", "I3", "I6", "I1", "I2", "I4" }, {}, { "I3", "I4", "I5", "I6", "F1", "F2", "F3", "F4" } };
    }

    /** "A.I2", "M.F1": the view's codes for a slot of layer A's row. */
    static juce::String cardOf(const juce::String& code) { return (code.startsWith("F") ? "M." : "A.") + code; }
    static juce::String nameOf(const juce::String& code) { return "card." + cardOf(code); }

    /** Fills layer A's effects lane as the page's row, sets its order of touching and kept cards, and lays it out. */
    static void build(SynthAudioProcessor& synth, PanelEditor& panel, const PageRow& row)
    {
        auto& model = synth.getInterfaceModel();
        auto& view = synth.getViewState();
        for (int i = 0; i < 12; ++i)
        {
            const auto code = (i < 6 ? "I" : "F") + juce::String(i % 6 + 1);
            juce::String type;
            for (const auto& [c, t] : row.filled)
                if (code == c)
                    type = t;
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(model.slotsOf(3, 0)[static_cast<std::size_t>(i)].typeId));
            model.setSlotType(0, 3, i, type.isEmpty() || choice == nullptr ? 0 : choice->choices.indexOf(type));
        }
        panel.frameNow(); // the types changed are touches; the page's order replaces them
        view.touchedCards.clear();
        for (const auto* c : row.newestFirst)
            view.touchedCards.add(cardOf(c));
        view.pinnedCards.clear();
        for (const auto* c : row.kept)
            view.pinnedCards.insert(cardOf(c));
        view.cardSizes.clear();
        panel.board().rack().row(2).lookAgain();
        panel.frameNow();
    }

    /** A card's size as read_screen says it (WP39): "folded by the lane" (a fold with no size stored), "folded" (size 2:
        by the player, the lane's strip, or the row's layout since 0.32.0), "all settings" (its full view open), or the
        knobs of a normal card, "3 knobs" (was "very narrow", "opened", "(open, 3 knobs"; "compact" went). */
    static juce::String sizeOf(coolsynth::panel::UiMap& map, const juce::String& code)
    {
        const auto said = valueOf(map, nameOf(code));
        for (const auto* word : { "folded by the lane", "folded", "all settings" }) // the longer "folded" first
            if (said.contains(juce::String("(") + word))
                return word;
        if (said.contains("(normal, "))
            return said.fromFirstOccurrenceOf("(normal, ", false, false).upToFirstOccurrenceOf(",", false, false).upToFirstOccurrenceOf(")", false, false);
        return "none: " + said;
    }

    /** Folded either way: by the lane's rule or by the player. */
    static bool isFolded(const juce::String& size) { return size.startsWith("folded"); }

    /** A card's knobs as read_screen says them, 0 when folded or not normal. */
    static int knobsOf(coolsynth::panel::UiMap& map, const juce::String& code)
    {
        const auto size = sizeOf(map, code);
        return size.endsWith("knobs") || size.endsWith("knob") ? size.getIntValue() : 0;
    }

    void runTest() override
    {
        beginTest("Fold and Open, the click that opens, the › that widens; the names");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNumber("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        if (! synth->getViewState().lidOpen) // 0.25.0 (D604): the Editor view, shown at first
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
        byHand(*synth, *panel);

        synth->getViewState().touchedCards.clear();
        synth->getViewState().pinnedCards.clear();
        synth->getViewState().cardSizes.clear();
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        editor.reset();
    }

    void byHand(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& view = synth.getViewState();
        auto& model = synth.getInterfaceModel();
        // ten (0.31.0): six layer effects and four master effects, so the layer's lane is its own 840. 0.32.0 (D647): as
        // loaded, Drive (I1) at its two and LoFi (I2) at four, Phaser to Compressor (I3 to I6) folded; the master's four
        // folded in their 296
        build(synth, panel, tenRow());
        expect(knobsOf(map, "I1") == 2 && knobsOf(map, "I2") == 4, "as loaded: Drive " + sizeOf(map, "I1") + ", LoFi " + sizeOf(map, "I2"));
        expect(isFolded(sizeOf(map, "I4")), "Flanger folded as loaded: " + sizeOf(map, "I4"));
        // WP39: the folded card's small knobs went (a press on one turned its setting, one undo step); covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)
        // a click on a folded card touches it and opens it at four knobs; the row is over (1077 in 840), so the card
        // touched longest ago of the others steps down: LoFi (I2), at four, folds (828); Drive keeps its two
        expect(panel.clickForMcp("card.A.I4").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(knobsOf(map, "I4"), 4, "Flanger, touched last, at four knobs: " + sizeOf(map, "I4"));
        expect(isFolded(sizeOf(map, "I2")), "LoFi, touched longest ago, gave way: " + sizeOf(map, "I2"));
        expectEquals(knobsOf(map, "I1"), 2, "Drive kept its size: " + sizeOf(map, "I1"));
        expectEquals(view.touchedCards[0], juce::String("A.I4"));

        // Fold under the picture (".shrink" its alias; WP39, 0.25.0) folds a card by hand; on a folded card the same button
        // reads "Open ›" and opens it at four knobs (or all it has). On Drive (I1)
        expect(panel.clickForMcp("card.A.I1.shrink").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(sizeOf(map, "I1"), juce::String("folded"), "Fold: folded");
        expectEquals(view.cardSizes["A.I1"], 2, "by hand");
        expect(valueOf(map, "card.A.I1.fold").contains("button, Open: folded (a click opens the card to its normal size)"), valueOf(map, "card.A.I1.fold"));
        expect(panel.clickForMcp("card.A.I1.shrink").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(knobsOf(map, "I1"), 2, "a second click, on Open: normal again, all its two: " + sizeOf(map, "I1"));
        expect(view.cardSizes.count("A.I1") == 1 && view.cardSizes["A.I1"] == 102, "Open: its size four knobs or all it has (100 + 2; 0.32.0, was no size)");
        expect(panel.clickForMcp("card.A.I1.fold").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(sizeOf(map, "I1"), juce::String("folded"), "folded again by the player");
        // a click on a folded card opens it and touches it
        expect(panel.clickForMcp("card.A.I1").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(knobsOf(map, "I1"), 2, "Drive opened: " + sizeOf(map, "I1"));
        expectEquals(view.touchedCards[0], juce::String("A.I1"), "and touched");
        expect(view.cardSizes.count("A.I1") == 0 || view.cardSizes["A.I1"] != 2, "no longer folded by hand");
        // Compressor (I6) opened: 969 in 840, so Flanger (I4), the only other open card, touched before Drive, folds
        expect(panel.clickForMcp("card.A.I6").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(knobsOf(map, "I6"), 2, "Compressor opened: " + sizeOf(map, "I6"));
        expect(isFolded(sizeOf(map, "I4")), "Flanger gave way: " + sizeOf(map, "I4"));
        expectEquals(knobsOf(map, "I1"), 2, "Drive, touched after Flanger, kept: " + sizeOf(map, "I1"));
        // the › widens a card by four of its own knobs and the card touched longest ago steps down; with nothing hidden
        // it is dimmed. 0.32.0 (D647): Keep this size went with the rule it held cards against.
        // The layer's lane with Delay, Reverb, Drive, Chorus and EQ: loaded, Delay (I1) takes all its settings and the
        // others fold (Reverb at four does not fit beside Delay at four and three folded in the 812 beside the "+")
        const PageRow keepRow { "keep", { { "I1", "Delay" }, { "I2", "Reverb" }, { "I3", "Drive" }, { "I4", "Chorus" }, { "I5", "EQ" } },
                                { "I2", "I4", "I5", "I1", "I3" }, {}, {} };
        build(synth, panel, keepRow);
        const int delayKnobs = knobsOf(map, "I1");
        expect(delayKnobs > 4, "Delay past four: " + sizeOf(map, "I1"));
        expect(! valueOf(map, nameOf("I1")).upToFirstOccurrenceOf("):", false, false).contains(" hidden"), "Delay shows all its settings: " + valueOf(map, nameOf("I1")));
        for (const char* code : { "I2", "I3", "I4", "I5" })
            expect(isFolded(sizeOf(map, code)), juce::String(code) + " folded as loaded: " + sizeOf(map, code));
        expect(map.find("card.A.I1.pin") == nullptr, "no pin (WP29)");
        for (const int slot : { 2, 3, 4 }) // I3, I4 and I5 emptied
            model.setSlotType(0, 3, slot, 0);
        panel.frameNow();
        panel.board().rack().row(2).lookAgain();
        panel.frameNow();
        expectEquals(knobsOf(map, "I1"), delayKnobs, "the sizes held: Delay as it was though slots emptied");
        expect(isFolded(sizeOf(map, "I2")), "and Reverb still folded: " + sizeOf(map, "I2"));
        expect(panel.clickForMcp("card.A.I2.open").startsWith("Clicked"));
        panel.frameNow();
        expectEquals(knobsOf(map, "I2"), 4, "Reverb opened at four: " + sizeOf(map, "I2"));
        // Reverb's ›: all its seven (479); Delay, touched longest ago, wide, back to four (802 in 812); no full view
        expect(panel.clickForMcp("card.A.I2.grow").startsWith("Clicked"));
        panel.frameNow();
        expect(knobsOf(map, "I2") > 4, "Reverb widened: " + sizeOf(map, "I2"));
        expectEquals(knobsOf(map, "I1"), 4, "Delay stepped back to four: " + sizeOf(map, "I1"));
        expect(panel.board().rack().unfolded().source() == nullptr, "widened in its row, no full view");
        const auto refused = panel.clickForMcp("card.A.I2.grow");
        expect(refused.startsWith("Not clicked: nothing hidden"), "nothing hidden: its › dimmed: " + refused);
        expect(panel.board().rack().unfolded().source() == nullptr, "and no full view");
        // read_screen says each effect card's size in words
        const auto screen = panel.describeForMcp();
        expect(screen.contains("card, Delay (normal, "), screen.fromFirstOccurrenceOf("Effects:", false, false).substring(0, 400)); // 0.11.0 (WP34 bundle 3); WP39: "normal"
    }
};

static PanelEffectsRowTests panelEffectsRowTests;

/*
    A card's lamp is its slot's switch (WP10, chunk 4), since WP29 a power dot: filled in its section's colour while the
    slot plays, hollow when off; a click switches it off and on, one undo step each; off, the card's name pale, on a
    normal, folded and opened card (WP39: compact went); its hint line in WP11's words; its name card.<layer>.<slot>.lamp. The
    processor and editor live on the heap (MSVC Debug frames).
*/
class PanelLampTests final : public juce::UnitTest
{
public:
    PanelLampTests() : juce::UnitTest("Panel: a card's lamp", "Interface") {}

    void runTest() override
    {
        beginTest("A normal card's lamp: a source, a filter and a master effect");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNumber("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& board = panel->board();
        auto& rack = board.rack();
        auto& map = board.map();
        auto& view = synth->getViewState();
        auto& state = synth->getValueTreeState();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        if (! view.lidOpen) // 0.25.0 (D604): the Editor view, shown at first
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
        panel->frameNow();

        // one card's power dot: on, a click off, undone; two clicks two undo steps
        const auto lampOf = [&](const juce::String& card) { return map.find(card + ".lamp"); };
        // the card an opened card's name ("card.A.P2.opened", 0.11.0, WP34) belongs to
        const auto cardOf = [](const juce::String& card) { return card.endsWith(".opened") ? card.dropLastCharacters(7) : card; };
        const auto oneCard = [&](const juce::String& card, const juce::String& id, const juce::String& where, const juce::String& size)
        {
            juce::ignoreUnused(where);
            auto* on = state.getParameter(id);
            auto* spot = lampOf(card);
            expect(on != nullptr && spot != nullptr, size + ": " + card + "'s lamp and " + id);
            if (on == nullptr || spot == nullptr)
                return;
            expect(on->getValue() >= 0.5f, size + ": " + id + " on as the sound loads");
            expect(valueOf(map, card + ".lamp").startsWith("lamp, on"), valueOf(map, card + ".lamp"));
            expect(panel->clickForMcp(card + ".lamp").startsWith("Clicked"), size + ": " + card + ".lamp clicked");
            panel->frameNow();
            expect(on->getValue() < 0.5f, size + ": a click switches " + id + " off");
            expect(valueOf(map, card + ".lamp").startsWith("lamp, off"), valueOf(map, card + ".lamp"));
            expect(valueOf(map, cardOf(card)).contains(", off)"), size + ": the card says it is off: " + valueOf(map, cardOf(card)));
            expect(synth->undo(), size + ": one undo step");
            panel->frameNow();
            expect(on->getValue() >= 0.5f, size + ": undone, on again");
            // two clicks, two steps
            expect(panel->clickForMcp(card + ".lamp").startsWith("Clicked"));
            panel->frameNow();
            expect(panel->clickForMcp(card + ".lamp").startsWith("Clicked"));
            panel->frameNow();
            expect(on->getValue() >= 0.5f, size + ": a second click switches it on");
            expect(synth->undo() && on->getValue() < 0.5f, size + ": one undo: off");
            expect(synth->undo() && on->getValue() >= 0.5f, size + ": another: on");
            panel->frameNow();
        };

        // 0.11.0 (WP34 bundle 3): the places by the cards' names, "A · VA", "Master · Delay"
        oneCard("card.A.G1", "pA.g1.on", "A" + dot + "VA", "normal");
        oneCard("card.A.P2", "pA.p2.on", "A" + dot + "Ladder", "normal");
        // 0.32.0 (D647): the master's Delay, the first card of its lane, loads normal at fewer knobs than four (a card at
        // four, 317, is wider than the room its lane leaves; the first card drops a knob at a time before it folds); only
        // if it is folded does its Open make it a normal card
        if (valueOf(map, "card.M.F1").contains("(folded"))
        {
            expect(panel->clickForMcp("card.M.F1.open").startsWith("Clicked"));
            panel->frameNow();
        }
        expect(valueOf(map, "card.M.F1").contains("(normal, "), valueOf(map, "card.M.F1"));
        oneCard("card.M.F1", "f1.on", "Master" + dot + "Delay", "normal");

        beginTest("A folded effect card's lamp; its name pale (WP39: was very narrow)");
        view.cardSizes["M.F1"] = 2;
        rack.row(2).lookAgain();
        panel->frameNow();
        expect(valueOf(map, "card.M.F1").contains("(folded"), valueOf(map, "card.M.F1"));
        if (map.find("card.M.F1") != nullptr)
            oneCard("card.M.F1", "f1.on", "Master" + dot + "Delay", "folded");
        else
            expect(false, "card.M.F1");
        view.cardSizes.clear();
        rack.row(2).lookAgain();
        panel->frameNow();

        // WP39: compact (no power dot) went; a source folded by its smaller arrow has the power dot at its top left, the
        // same switch, its name pale when off (0.29.0: on the head line, was upright)
        beginTest("A folded source card's lamp: its power dot at the top left, the same switch; its name pale");
        expect(panel->clickForMcp("card.A.G1.shrink").startsWith("Clicked"));
        panel->frameNow();
        expect(valueOf(map, "card.A.G1").contains("(folded"), valueOf(map, "card.A.G1"));
        if (map.find("card.A.G1") != nullptr)
        {
            expect(shownWithin(map.find("card.A.G1.lamp"), &board), "folded: its lamp shown");
            oneCard("card.A.G1", "pA.g1.on", "A" + dot + "VA", "folded");
        }
        else
            expect(false, "card.A.G1");
        expect(panel->clickForMcp("card.A.G1.open").startsWith("Clicked"), "its Open opens it (0.29.0; was the bigger arrow)");
        panel->frameNow();
        expect(valueOf(map, "card.A.G1").contains("(normal, "), valueOf(map, "card.A.G1"));

        // 0.11.0 (WP34): the opened card's lamp has its own name, card.X.Y.opened.lamp (the unfolded card's took the
        // card's); WP39: it opens from the bigger arrow on a card that hides settings. 0.32.0 (D647): the › widens a card
        // in its row first and opens the full view only once the row cannot widen it; a card widened to every setting it
        // has shows its › dimmed and has no full view, which the Ladder (P2) reaches in the Filters' row. So VA 1 (G1):
        // its 14 settings never fit the Sources' row (80 + 54 x 14 + 21 = 857), so its › ends in the full view
        beginTest("The full view's lamp: the same switch, look and words; its card's again when it closes");
        expect(shownWithin(map.find("card.A.G1.grow"), &board), "G1's bigger arrow shown");
        for (int i = 0; i < 8 && rack.unfolded().source() == nullptr; ++i)
        {
            if (valueOf(map, "card.A.G1.grow").contains("dimmed"))
                break;
            expect(panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"));
            panel->frameNow();
        }
        expect(rack.unfolded().source() != nullptr, "G1's full view open: " + valueOf(map, "card.A.G1"));
        expect(lampOf("card.A.G1.opened") != nullptr && lampOf("card.A.G1.opened")->getParentComponent() == static_cast<juce::Component*>(&rack.unfolded()),
               "opened: card.A.G1.opened.lamp is the full view's lamp");
        oneCard("card.A.G1.opened", "pA.g1.on", "A" + dot + "VA", "all settings");
        expect(panel->clickForMcp("card.A.G1.opened.close").startsWith("Clicked")); // 0.32.0: its × closes it (was its "‹", its side tab, "Less")
        panel->frameNow();
        expect(rack.unfolded().source() == nullptr, "closed");
        expect(lampOf("card.A.G1.opened") == nullptr, "closed: the opened card's lamp name gone");
        expect(lampOf("card.A.G1") != nullptr && lampOf("card.A.G1")->getParentComponent() != static_cast<juce::Component*>(&rack.unfolded()),
               "closed: the card's lamp");

        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        editor.reset();
    }
};

static PanelLampTests panelLampTests;
