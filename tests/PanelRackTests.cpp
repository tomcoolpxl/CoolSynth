// The rack (D375, interface package WP06): a layer tab's cards as InterfaceModel::slotsOf has them, the table of main
// knobs, a knob dragged and a choice stepped, a type chosen, a click opening its slot, rings and the knob's box, unfolding
// and compact cards with the board's heights, frames, names, the cost; and the same through the MCP. Groups "Panel" and
// "MCP server". The processors and editors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Screens.h"
#include "presets/FactoryPresets.h"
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

    /** The median of nine paints, in ms, at 175 %, with the software renderer (as WP05's). */
    template <class Paint>
    double medianOfNine(int w, int h, Paint&& paint)
    {
        std::vector<double> ms;
        for (int i = 0; i < 9; ++i)
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(w) * 1.75f), juce::roundToInt(static_cast<float>(h) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            paint(g);
            ms.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
        }
        std::sort(ms.begin(), ms.end());
        return ms[ms.size() / 2];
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
                            const auto name = "card." + owner + "." + slots[i].code;
                            auto* card = map.find(name);
                            expect(card != nullptr && shownWithin(card, &board) == ! (row == 2 && view.effectsFolded), juce::String(sound) + ": " + name);
                            const auto said = valueOf(map, name);
                            if (slots[i].empty)
                                expect(said.startsWith("empty slot, " + slots[i].code + " empty"), juce::String(sound) + ": " + said);
                            else
                                expect(said.startsWith("card, " + slots[i].code + " " + slots[i].typeName + " ("), juce::String(sound) + ": " + said);
                        }
                    }
                    expect(map.find("card." + l + ".AMP") != nullptr && map.find("card." + l + ".NOTES") != nullptr, "the Amp and Notes cards");
                }
            }
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
            // for the report: how many factory sounds fill more effects in a layer's row than fit at the drawing's width
            int crowded = 0, most = 0;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            {
                synth->setCurrentProgram(i);
                for (int layer = 0; layer < 2; ++layer)
                {
                    int filled = 0;
                    for (const auto& slot : model.slotsOf(3, layer))
                        filled += slot.empty ? 0 : 1;
                    most = juce::jmax(most, filled);
                    if (filled > 2)
                    {
                        ++crowded;
                        break;
                    }
                }
            }
            {
                // a crowded effects row (Washed Poly, six of layer A's): each card narrowed, its first knob still there
                synth->setCurrentProgram(presetNumber("Washed Poly"));
                panel->frameNow();
                int narrowed = 0;
                for (const auto& slot : model.slotsOf(3, 0))
                {
                    if (slot.empty)
                        continue;
                    const auto owner = slot.code.startsWith("F") ? juce::String("M") : juce::String("A");
                    auto* card = map.find("card." + owner + "." + slot.code);
                    narrowed += card != nullptr && card->getWidth() < 292 ? 1 : 0;
                    expect(shownWithin(map.find("card." + owner + "." + slot.code + ".knob.1"), &board), "Washed Poly's " + slot.code + ": its first knob");
                }
                expect(narrowed >= 3, "narrowed: " + juce::String(narrowed));
            }
            logMessage(juce::String(crowded) + " of " + juce::String(coolsynth::presets::getFactoryPresetCount())
                       + " factory sounds fill more than two effects in a layer's row (at most " + juce::String(most) + ")");
            synth->setCurrentProgram(presetNumber("Supersaw"));
            panel->frameNow();
            logMessage(rack.says());
        }

        beginTest("The seven little screens: with the drawing's example settings each is the drawing's own path, within a pixel; a changed setting changes it");
        {
            namespace sc = coolsynth::panel::screens;
            // in the card's glass: the drawing's 96 by 70 stretched to 68 by 70
            const auto toGlass = juce::AffineTransform::scale(68.0f / sc::boxWidth, 1.0f);
            const auto farthest = [&](const juce::Path& a, const juce::Path& b)
            {
                float most = 0.0f;
                juce::Path glass(b);
                glass.applyTransform(toGlass);
                for (juce::PathFlatteningIterator it(a, toGlass, 0.05f); it.next();)
                    for (const auto& q : { juce::Point<float>(it.x1, it.y1), juce::Point<float>(it.x2, it.y2) })
                    {
                        juce::Point<float> onPath;
                        (void) glass.getNearestPoint(q, onPath);
                        most = std::max(most, q.getDistanceFrom(onPath));
                    }
                return most;
            };
            const auto same = [&](const juce::String& what, const juce::Path& ours, const char* drawing)
            {
                const auto theirs = juce::Drawable::parseSVGPath(drawing);
                const float d = std::max(farthest(ours, theirs), farthest(theirs, ours));
                expect(d <= 1.0f, what + ": " + juce::String(d, 2) + " pixels from the drawing's");
                logMessage(what + ": at most " + juce::String(d, 2) + " pixels from the drawing's");
            };
            const auto moved = [&](const juce::String& what, const juce::Path& a, const juce::Path& b)
            {
                const float d = std::max(farthest(a, b), farthest(b, a));
                expect(d > 1.0f, what + " moves the picture: " + juce::String(d, 2));
            };
            same("VA's Saw", sc::wave(2.0f, 0.5f), sc::drawn::saw);
            moved("VA's Shape", sc::wave(2.0f, 0.5f), sc::wave(0.0f, 0.5f));
            moved("a pulse's width", sc::wave(3.0f, 0.5f), sc::wave(3.0f, 0.2f));
            same("the SVF's HP at 120 Hz", sc::filter("HP", sc::example::svfCutoff, sc::example::svfResonance), sc::drawn::hp);
            moved("the SVF's Cutoff", sc::filter("HP", sc::example::svfCutoff, 0.1f), sc::filter("HP", 0.6f, 0.1f));
            same("the Ladder's LP24 at 12 kHz", sc::filter("LP24", sc::example::ladderCutoff, sc::example::ladderResonance), sc::drawn::lp);
            moved("the Ladder's Cutoff", sc::filter("LP24", sc::example::ladderCutoff, 0.05f), sc::filter("LP24", 0.5f, 0.05f));
            moved("the Ladder's Resonance", sc::filter("LP24", 0.7f, 0.05f), sc::filter("LP24", 0.7f, 0.8f));
            moved("a mode", sc::filter("LP", 0.5f, 0.1f), sc::filter("BP", 0.5f, 0.1f));
            same("the Delay's taps", sc::taps(sc::example::delayFeedback, sc::example::delayTimeMs), sc::drawn::delay);
            moved("the Delay's Time", sc::taps(0.25f, 375.0f), sc::taps(0.25f, 200.0f));
            moved("the Delay's Feedback", sc::taps(0.25f, 375.0f), sc::taps(0.7f, 375.0f));
            same("the Reverb's decay", sc::decay(sc::example::reverbSize), sc::drawn::verb);
            moved("the Reverb's Size", sc::decay(0.75f), sc::decay(0.3f));
            same("the Amp's envelope", sc::envelope(sc::example::attack, sc::example::decay, sc::example::sustain, sc::example::release), sc::drawn::env);
            moved("the Amp's sustain", sc::envelope(0.3f, 0.6f, 0.75f, 0.55f), sc::envelope(0.3f, 0.6f, 0.2f, 0.55f));
            moved("the Amp's attack", sc::envelope(0.3f, 0.6f, 0.75f, 0.55f), sc::envelope(0.9f, 0.6f, 0.75f, 0.55f));
            same("the Notes' eight voices", sc::dashes(sc::example::voices), sc::drawn::notes);
            moved("the Notes' voices", sc::dashes(8), sc::dashes(4));
            expectEquals(sc::dashes(16).getBounds().getBottom(), sc::dashes(sc::mostDashes).getBounds().getBottom(), "past 12 voices, the first 12");
        }

        beginTest("Every setting a card can show, read for a raw number with four decimals or more (listed, not held)");
        {
            namespace mk = coolsynth::panel::mainKnobs;
            auto& state = synth->getValueTreeState();
            juce::StringArray raw;
            const auto look = [&](const juce::String& where, const mk::Settings& settings)
            {
                std::vector<mk::Setting> all(settings.main.begin(), settings.main.end());
                all.insert(all.end(), settings.rest.begin(), settings.rest.end());
                for (const auto& s : all)
                    if (auto* p = state.getParameter(s.id))
                        for (const float v : { 0.0f, 0.37f, 1.0f })
                        {
                            const auto text = p->getText(v, 64);
                            bool many = false;
                            for (int i = 0; i + 4 < text.length() && ! many; ++i)
                                many = juce::CharacterFunctions::isDigit(text[i]) && text[i + 1] == '.' && text.substring(i + 2, i + 6).containsOnly("0123456789")
                                       && text.substring(i + 2, i + 6).length() == 4;
                            if (many)
                            {
                                raw.addIfNotAlreadyThere(where + " " + s.name + " (" + s.id + "): \"" + text + "\"");
                                break;
                            }
                        }
            };
            const std::array<std::pair<int, mk::Kind>, 3> places { std::pair { 0, mk::Kind::source }, std::pair { 1, mk::Kind::filter }, std::pair { 3, mk::Kind::effect } };
            for (const auto& [section, kind] : places)
            {
                const auto slot = model.slotsOf(section, 0)[section == 3 ? 0u : 1u]; // G2, P2, I1
                auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slot.typeId));
                for (int t = 1; type != nullptr && t < type->choices.size(); ++t)
                {
                    model.setSlotType(0, section, section == 3 ? 0 : 1, t);
                    look(type->choices[t], mk::settingsOf(state, kind, slot.typeId.upToLastOccurrenceOf(".", false, false), type->choices[t]));
                }
            }
            look("Amp", mk::ampSettings(0));
            look("Notes", mk::notesSettings(0));
            logMessage("settings whose text is a raw number: " + (raw.isEmpty() ? juce::String("none") : raw.joinIntoString("; ")));
            synth->setCurrentProgram(presetNumber("Supersaw"));
            panel->frameNow();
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
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        {
            auto* knob = dynamic_cast<Knob*>(map.find("card.A.G1.knob.3"));
            expect(knob != nullptr && knob->name == "Detune", "G1's third knob is Detune");
            if (knob != nullptr)
            {
                auto* p = state.getParameter("pA.g1.p4"); // VA: Shape, Pulse Width, Unison, Detune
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
            auto* mode = dynamic_cast<Knob*>(map.find("card.A.P1.knob.3"));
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
                expect(choices.contains("808 Metal") && choices.contains("808 Snare & Clap"), "the two 808 types too");
                juce::String said;
                expect(empty->choose("Wavetable", said), said);
                panel->frameNow();
                juce::StringArray four;
                for (int k = 1; k <= 4; ++k)
                    if (auto* knob = dynamic_cast<Knob*>(map.find("card.A.G2.knob." + juce::String(k))))
                        four.add(knob->name);
                expectEquals(four.joinIntoString(", "), juce::String("Table, Position, Detune, Level"), "Wavetable's four");
                expect(valueOf(map, "card.A.G2").startsWith("card, G2 Wavetable"), valueOf(map, "card.A.G2"));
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
                expect(panel->clickForMcp("card.A.G2.knob.1").startsWith("Not set"), "by name, it lists its choices");
                expect(synth->undo(), "the type undone");
                panel->frameNow();
            }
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
                expectEquals(static_cast<int>(cutoff->rings.size()), static_cast<int>(movers.size()), "a ring each");
                for (std::size_t i = 0; i < movers.size() && i < cutoff->rings.size(); ++i)
                {
                    expect(cutoff->rings[i].colour == rack.sourceColour(movers[i].source), "in its source's colour");
                    expectWithinAbsoluteError(cutoff->rings[i].to - cutoff->rings[i].from, juce::jlimit(0.0f, 1.0f, cutoff->value() + movers[i].amount) - cutoff->value(), 1.0e-5f);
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
                expectEquals(static_cast<int>(cutoff->rings.size()), static_cast<int>(movers.size()) - 1, "and it went");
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

        beginTest("Unfold and Less; compact and open; a row compact when its filled cards are; the effects row folded: each with the board's height as ViewState gives it");
        {
            const auto heightIs = [&](int wanted, const juce::String& state)
            {
                expectEquals(view.designHeight(), wanted, state);
                expectEquals(board.getHeight(), view.designHeight(), state + ": the board");
            };
            heightIs(1075, "open");
            expect(panel->clickForMcp("card.A.G1.more").startsWith("Clicked"));
            expect(rack.unfolded().source() != nullptr && rack.unfolded().isVisible(), "unfolded");
            expect(valueOf(map, "card.A.G1.more").contains("Less"), valueOf(map, "card.A.G1.more"));
            expect(map.find("card.A.G1.knob.5") != nullptr, "its fifth knob, the first of the rest");
            heightIs(1075, "unfolded: over the rows below");
            expect(rack.unfolded().getBottom() > rack.row(1).getY(), "it lies over the filters");
            // a click elsewhere folds it, as the two-faces mock-up has it
            board.mouseDown(mouseOn(rack.row(2), { 600.0f, 50.0f }, juce::ModifierKeys::leftButtonModifier));
            expect(rack.unfolded().source() == nullptr, "a click elsewhere folds it");
            expect(panel->clickForMcp("card.A.G1.more").startsWith("Clicked"));
            expect(panel->clickForMcp("card.A.G1.more").startsWith("Clicked"), "Less");
            expect(rack.unfolded().source() == nullptr && ! rack.unfolded().isVisible(), "folded again");
            expect(valueOf(map, "card.A.G1.more").contains("more"), valueOf(map, "card.A.G1.more"));
            expect(map.find("card.A.G1.knob.5") == nullptr, "the rest's names went with it");

            expect(panel->clickForMcp("card.A.G1.compact").startsWith("Clicked"));
            heightIs(1075, "G1 compact, the Amp card open: the row is not");
            expect(shownWithin(map.find("card.A.G1.bar.1"), &board) && ! shownWithin(map.find("card.A.G1.knob.1"), &board), "bars, not knobs");
            expect(panel->clickForMcp("card.A.AMP.compact").startsWith("Clicked"));
            heightIs(juce::roundToInt(coolsynth::ui::designHeights::layerOpen - coolsynth::ui::designHeights::compactSources), "the sources compact");
            expect(rack.row(0).getHeight() < 80, "the row is low");
            // a bar dragged: one undo step
            if (auto* bar = map.find("card.A.G1.bar.4"))
            {
                auto* level = state.getParameter("pA.g1.level");
                const float before = level->getValue();
                bar->mouseDown(mouseOn(*bar, { 40.0f, 9.0f }, juce::ModifierKeys::leftButtonModifier));
                for (int i = 1; i <= 10; ++i)
                    bar->mouseDrag(mouseOn(*bar, { 40.0f - 2.0f * static_cast<float>(i), 9.0f }, juce::ModifierKeys::leftButtonModifier, 1, true));
                bar->mouseUp(mouseOn(*bar, { 20.0f, 9.0f }, {}, 1, true));
                expectWithinAbsoluteError(level->getValue(), before - 20.0f / static_cast<float>(bar->getWidth() - 2), 0.002f, "the bar's width for the whole travel");
                expect(synth->undo(), "one undo step");
                expectWithinAbsoluteError(level->getValue(), before, 1.0e-5f);
            }
            else
                expect(false, "G1's fourth bar");
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            heightIs(juce::roundToInt(coolsynth::ui::designHeights::layerOpen - coolsynth::ui::designHeights::compactSources - coolsynth::ui::designHeights::compactFilters),
                     "both rows compact");
            expect(panel->clickForMcp("rack.A.effects").startsWith("Clicked"));
            heightIs(juce::roundToInt(coolsynth::ui::designHeights::layerOpen - coolsynth::ui::designHeights::compactSources - coolsynth::ui::designHeights::compactFilters
                                      - coolsynth::ui::designHeights::effectsFolded), "and the effects folded");
            expect(valueOf(map, "rack.A.effects").contains("Effects: Delay, Reverb"), valueOf(map, "rack.A.effects"));
            // a type chosen into an empty slot of a compact row: the row opens, the window grows (its new card is open)
            if (auto* g2 = dynamic_cast<coolsynth::panel::Choosable*>(map.find("card.A.G2.type")))
            {
                juce::String said;
                expect(g2->choose("Noise", said), said);
                panel->frameNow();
                heightIs(juce::roundToInt(coolsynth::ui::designHeights::layerOpen - coolsynth::ui::designHeights::compactFilters - coolsynth::ui::designHeights::effectsFolded),
                         "G2 filled and open: the sources are not compact");
                expect(synth->undo());
                panel->frameNow();
                heightIs(juce::roundToInt(coolsynth::ui::designHeights::layerOpen - coolsynth::ui::designHeights::compactSources - coolsynth::ui::designHeights::compactFilters
                                          - coolsynth::ui::designHeights::effectsFolded), "undone: compact again");
            }
            expect(panel->clickForMcp("rack.A.effects").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"), "the sources' label opens the row's cards");
            heightIs(1075, "open again");
            expect(view.compactCards.empty(), "nothing compact");
        }

        auto& repaints = board.repaints();
        board.setShowingForTesting(true);
        double now = 0.0;
        auto frame = [&] { now += 1.0 / 60.0; board.frame(now); };

        beginTest("With the lid open on a layer tab and nothing changing, twenty frames cause no paint call; a setting changed from outside repaints only its knob");
        {
            frame();
            frame();
            const int before = repaints.asked();
            for (int i = 0; i < 20; ++i)
                frame();
            expectEquals(repaints.asked(), before, "no repaint asked for");
            auto* drive = state.getParameter("pA.p1.p3"); // SVF's Drive: on no little screen, moved by nothing
            auto* knob = map.find("card.A.P1.knob.4");
            expect(dynamic_cast<Knob*>(knob) != nullptr && dynamic_cast<Knob*>(knob)->parameter() == drive, "P1's fourth knob is its Drive");
            repaints.forget();
            drive->setValueNotifyingHost(0.4f);
            frame();
            expectEquals(static_cast<int>(repaints.since().size()), 1, "one repaint");
            expect(! repaints.since().empty() && repaints.since().front() == knob, "its knob");
            repaints.forget();
            frame();
            expect(repaints.since().empty(), "and nothing on the next frame");
        }
        board.setShowingForTesting(false);

        beginTest("Every name in the map lies inside its section and has a size, in each state");
        {
            const auto check = [&](const juce::String& what)
            {
                panel->frameNow();
                int checked = 0;
                for (const auto& e : map.all())
                {
                    auto* c = e.component;
                    if (! shownWithin(c, &board))
                        continue;
                    expect(! c->getBounds().isEmpty(), what + ": " + e.name + " has a size");
                    const coolsynth::panel::Section* section = nullptr;
                    for (auto* at = c; at != nullptr && section == nullptr; at = at->getParentComponent())
                        section = dynamic_cast<const coolsynth::panel::Section*>(at);
                    if (section == nullptr)
                        continue;
                    auto area = board.getLocalArea(c, c->getLocalBounds());
                    for (auto* at = c->getParentComponent(); at != nullptr && at != &board; at = at->getParentComponent())
                        area = area.getIntersection(board.getLocalArea(at, at->getLocalBounds()));
                    expect(! area.isEmpty(), what + ": " + e.name + " is in view");
                    expect(section->getBounds().contains(area), what + ": " + e.name + " " + area.toString() + " inside " + section->getBounds().toString());
                    ++checked;
                }
                logMessage(what + ": " + juce::String(checked) + " names checked");
            };
            check("layer A");
            expect(panel->clickForMcp("card.A.G1.more").startsWith("Clicked"));
            check("G1 unfolded");
            expect(panel->clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"));
            check("and P2's Cutoff's box");
            expect(panel->clickForMcp("box.close").startsWith("Clicked"));
            expect(panel->clickForMcp("card.A.G1.more").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            check("both rows compact");
            expect(panel->clickForMcp("rack.A.effects").startsWith("Clicked"));
            check("and the effects folded");
            expect(panel->clickForMcp("rack.A.effects").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"));
            expect(panel->clickForMcp("tab.layerB").startsWith("Clicked"));
            check("layer B");
            expect(map.find("rack.B.sources") != nullptr && map.find("rack.A.sources") == nullptr, "the rows' names follow the layer");
            expect(map.find("card.B.G1") != nullptr && map.find("card.A.G1") == nullptr, "and the cards'");
            expect(map.find("card.M.F1") != nullptr, "the master's under M on both");
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        }

        beginTest("A compact bar's name is cut where it would meet its value, ends in an ellipsis, and is whole when it fits; the hint line has it whole");
        {
            // The etched drawing's lettering (.sk-etched .bar span: ArchivoSC 700, 10.5 px, 0.08 em, capitals, 6 in;
            // .bar em: PlexMono 10 px, 6 in from the right) and its least gap between a name and a value, 1.95
            const auto nameFont = coolsynth::kit::cssFont(coolsynth::kit::Face::labelBold, 10.5f, 0.08f);
            constexpr float gap = 1.95f;
            int sampleSound = -1;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount() && sampleSound < 0; ++i)
            {
                synth->setCurrentProgram(i);
                for (const auto& slot : model.slotsOf(0, 0))
                    if (slot.typeName == "Sample")
                        sampleSound = i;
            }
            expect(sampleSound >= 0, "a sound with a Sample card");
            for (const auto& sound : { juce::String("Supersaw"), juce::String("Reese"), coolsynth::presets::getFactoryPreset(sampleSound).name })
            {
                synth->setCurrentProgram(presetNumber(sound));
                panel->frameNow();
                // every filled card of layer A compact
                for (int row = 0; row < 3; ++row)
                    for (const auto& card : coolsynth::ui::ViewState::rowCards(0, row))
                        if (view.filled(0, card))
                            view.compactCards.insert(card);
                board.viewChanged();
                panel->frameNow();
                int bars = 0, cut = 0;
                juce::StringArray cuts;
                for (const auto& e : map.all())
                {
                    if (! e.name.startsWith("card.") || ! e.name.contains(".bar.") || e.name.endsWith(".name") || ! shownWithin(e.component, &board))
                        continue;
                    const auto said = e.valueText ? e.valueText() : juce::String();
                    const auto name = said.fromFirstOccurrenceOf("bar, ", false, false).upToFirstOccurrenceOf(" = ", false, false);
                    auto value = said.fromFirstOccurrenceOf(" = ", false, false);
                    juce::String lettered = name.toUpperCase();
                    if (value.contains(" (lettered \""))
                    {
                        lettered = value.fromFirstOccurrenceOf(" (lettered \"", false, false).upToLastOccurrenceOf("\")", false, false);
                        value = value.upToFirstOccurrenceOf(" (lettered \"", false, false);
                        ++cut;
                        cuts.add(name + " as " + lettered);
                    }
                    ++bars;
                    const float valueStarts = static_cast<float>(e.component->getWidth()) - 6.0f - coolsynth::kit::shapedWidth(Knob::numberFont(), value);
                    const float nameEnds = 6.0f + coolsynth::kit::shapedWidth(nameFont, lettered);
                    expect(nameEnds + gap <= valueStarts + 0.01f, sound + ": " + e.name + " \"" + lettered + "\" reaches \"" + value + "\"");
                    if (6.0f + coolsynth::kit::shapedWidth(nameFont, name.toUpperCase()) + gap <= valueStarts)
                        expectEquals(lettered, name.toUpperCase(), sound + ": " + e.name + " fits and is whole");
                    else
                        expect(lettered.isEmpty() || lettered.endsWith(juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6"))) || lettered.endsWith("..."),
                               sound + ": " + e.name + " cut with an ellipsis: " + lettered);
                    expect(e.component->getHelpText().contains(name), sound + ": the hint line names " + name + " whole: " + e.component->getHelpText());
                }
                expect(bars >= 8, sound + ": compact bars " + juce::String(bars));
                logMessage(sound + ": " + juce::String(bars) + " bars, cut: " + (cuts.isEmpty() ? juce::String("none") : cuts.joinIntoString("; ")));
                juce::ignoreUnused(cut);
            }
            view.compactCards.clear();
            board.viewChanged();
            synth->setCurrentProgram(presetNumber("Supersaw"));
            panel->frameNow();
        }

        beginTest("What a layer tab costs to draw: the software renderer at 175 %");
        {
            panel->frameNow();
            auto* knob = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1"));
            expect(knob != nullptr);
            if (knob != nullptr)
            {
                std::vector<coolsynth::panel::Section*> parts { &board.editor(), &rack.row(0), &rack.row(1), &rack.row(2) };
                const auto editorArea = board.editor().getBounds();
                const auto knobAt = board.getLocalPoint(knob, juce::Point<int>()) - editorArea.getPosition();
                // a frame of the layer tab: its sections' kept still parts, with one knob moving over them
                const auto tabFrame = [&](juce::Graphics& g)
                {
                    for (auto* s : parts)
                    {
                        juce::Graphics::ScopedSaveState keep(g);
                        g.setOrigin(s->getPosition() - editorArea.getPosition());
                        s->paint(g);
                    }
                    g.setOrigin(knobAt);
                    knob->paint(g);
                };
                // one knob's repaint, as JUCE does it: its row copies that rectangle from its kept image, the knob draws over it
                auto& row = rack.row(1);
                const auto inRow = row.getLocalArea(knob, knob->getLocalBounds());
                const auto knobRepaint = [&](juce::Graphics& g)
                {
                    g.setOrigin(-inRow.getPosition());
                    g.reduceClipRegion(inRow);
                    row.paint(g);
                    g.setOrigin(inRow.getPosition());
                    knob->paint(g);
                };
                // a row made anew (a card unfolding or changing type)
                const auto rowAnew = [&](juce::Graphics& g)
                {
                    row.remake();
                    row.paint(g);
                };
                const auto whole = [&](juce::Graphics& g)
                {
                    board.setSkin(synth->panelTheme(), synth->panelValueMarks());
                    board.paintEntireComponent(g, false);
                };
                medianOfNine(editorArea.getWidth(), editorArea.getHeight(), tabFrame); // the kept images made at this scale once
                const double knobMs = medianOfNine(inRow.getWidth(), inRow.getHeight(), knobRepaint);
                const double frameMs = medianOfNine(editorArea.getWidth(), editorArea.getHeight(), tabFrame);
                const double rowMs = medianOfNine(row.getWidth(), row.getHeight(), rowAnew);
                const double wholeMs = medianOfNine(board.getWidth(), board.getHeight(), whole);
                logMessage("draw, ms (median of 9, software renderer at 175 %): one knob's repaint " + juce::String(knobMs, 3)
                           + "; a frame of the layer tab's kept still parts with one knob moving " + juce::String(frameMs, 2)
                           + " (budget 5); a row made anew " + juce::String(rowMs, 1) + " (a section made anew, budget 30, printed); "
                           + "the whole open window made anew " + juce::String(wholeMs, 1) + " (budget 150, printed)");
                expect(frameMs < 7.5, "a frame of the layer tab with one knob moving: " + juce::String(frameMs, 2) + " ms, over 7.5 (budget 5)");
            }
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
        beginTest("the cards read, a knob, a bar, a type and a fold clicked, the box opened and worked, pictures");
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

        expect(click(R"({"name":"lid"})").startsWith("Clicked lid"));
        auto screen = readScreen();
        expect(screen.contains("RACK: the rack of layer A:"), "the rack as text");
        expect(screen.contains("G1 VA (open, 10 more): Shape Saw, Unison 7, Detune 50 ct"), "G1 with its four values");
        expect(screen.contains("F1 Delay (open, 2 more): Time 375 ms"), "the master's F1");
        for (const char* name : { "card.A.G1", "card.A.G1.type", "card.A.G1.more", "card.A.G1.compact", "card.A.G1.knob.1", "card.A.G1.knob.1.name",
                                  "card.A.G1.bar.1", "card.A.G2", "card.A.G2.type", "card.A.AMP", "card.A.NOTES.knob.2", "card.M.F1.knob.1", "card.A.I1",
                                  "rack.A.sources", "rack.A.filters", "rack.A.effects", "box", "box.close", "box.matrix", "box.reset" })
            expect(screen.contains("  " + juce::String(name) + ": "), juce::String("read_screen lacks ") + name);

        // a knob by a value, one undo puts it back
        auto* detune = state.getParameter("pA.g1.p4");
        const float was = detune->getValue();
        expect(click(R"({"name":"card.A.G1.knob.3","value":0.8})").startsWith("Clicked card.A.G1.knob.3 to 0.800"));
        expectWithinAbsoluteError(detune->getValue(), 0.8f, 1.0e-5f);
        expect(synth->undo(), "undo the knob");
        expectWithinAbsoluteError(detune->getValue(), was, 1.0e-6f);
        // a type by name; without one, the types
        expect(click(R"({"name":"card.A.G2.type"})").contains("Wavetable"), "the types listed");
        expect(click(R"({"name":"card.A.G2.type","choice":"Noise"})").startsWith("Clicked card.A.G2.type to Noise"));
        expect(readScreen().contains("G2 Noise (open"), "G2 is Noise");
        expect(synth->undo(), "undo the type");
        // the box: opened by a knob's name, its amount set, closed
        expect(click(R"({"name":"card.A.P2.knob.1.name"})").startsWith("Clicked"));
        screen = readScreen();
        expect(screen.contains("the knob's box: A · P2 Ladder · Cutoff"), "the box as text");
        expect(screen.contains("moved by Warmth"), "its routing");
        expect(click(R"({"name":"box.row.1.amount"})").startsWith("Not set"), "an amount wants a value");
        expect(click(R"({"name":"box.close"})").startsWith("Clicked"));
        // compact by name: a bar takes a value
        expect(click(R"({"name":"card.A.G1.compact"})").startsWith("Clicked"));
        auto* level = state.getParameter("pA.g1.level");
        expect(click(R"({"name":"card.A.G1.bar.4","value":0.25})").startsWith("Clicked card.A.G1.bar.4 to 0.250"));
        expectWithinAbsoluteError(level->getValue(), 0.25f, 1.0e-5f);
        expect(synth->undo(), "undo the bar");
        expect(click(R"({"name":"card.A.G1.compact"})").startsWith("Clicked"));
        // the effects row folded and shown again
        expect(click(R"({"name":"rack.A.effects"})").startsWith("Clicked"));
        expect(readScreen().contains("Effects, folded to a line: Effects: Delay, Reverb"));
        expect(click(R"({"name":"rack.A.effects"})").startsWith("Clicked"));

        // pictures: a card has its size
        auto& map = panel->board().map();
        auto* g1 = map.find("card.A.G1");
        const auto picture = call(R"({"name":"screenshot","arguments":{"area":"card.A.G1","zoom":1}})");
        expectEquals(picture["result"]["content"][0]["type"].toString(), juce::String("image"));
        expect(g1 != nullptr && picture["result"]["content"][1]["text"].toString().contains(juce::String(g1->getWidth()) + " x " + juce::String(g1->getHeight())),
               picture["result"]["content"][1]["text"].toString());
        const auto pictureOf = [&](const char* area) { return call(R"({"name":"screenshot","arguments":{"area":")" + juce::String(area) + R"(","zoom":1}})")["result"]["content"][0]["data"].toString(); };
        const auto before = pictureOf("card.A.P1.knob.4");
        expect(firstTextOf(call(R"({"name":"set_values","arguments":{"values":{"pA.p1.p3":"12 dB"}}})")).contains("pA.p1.p3"));
        expect(pictureOf("card.A.P1.knob.4") != before, "a value set from outside is in a picture taken at once");
        expect(click(R"({"name":"lid"})").startsWith("Clicked lid"));
        editor.reset();
    }
};

static McpRackTests mcpRackTests;
