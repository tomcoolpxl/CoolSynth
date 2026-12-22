// The rack (D375, interface package WP06): a layer tab's cards as InterfaceModel::slotsOf has them, the table of main
// knobs, a knob dragged and a choice stepped, a type chosen, a click opening its slot, rings and the knob's box, opened
// and folded cards with the board's heights, frames, names, the cost; and the same through the MCP. Groups "Panel" and
// "MCP server". The processors and editors live on the heap (MSVC Debug frames).

#include <algorithm>
#include <map>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PaintTiming.h"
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

    /** How far apart two screen paths lie on the card's glass (the 96 by 70 box stretched to 68 by 70): the farthest
        either's flattened points are from the other path. */
    float apart(const juce::Path& a, const juce::Path& b)
    {
        const auto toGlass = juce::AffineTransform::scale(68.0f / 96.0f, 1.0f);
        const auto farthest = [&](const juce::Path& x, const juce::Path& y)
        {
            float most = 0.0f;
            juce::Path glass(y);
            glass.applyTransform(toGlass);
            for (juce::PathFlatteningIterator it(x, toGlass, 0.05f); it.next();)
                for (const auto& q : { juce::Point<float>(it.x1, it.y1), juce::Point<float>(it.x2, it.y2) })
                {
                    juce::Point<float> onPath;
                    (void) glass.getNearestPoint(q, onPath);
                    most = std::max(most, q.getDistanceFrom(onPath));
                }
            return most;
        };
        return std::max(farthest(a, b), farthest(b, a));
    }

    /** The median of nine paints, in ms, at 175 %, with the software renderer (as WP05's). */
    template <class Paint>
    double medianOfNine(int w, int h, Paint&& paint) { return coolsynth::tests::paintTiming::medianMs(w, h, paint); }
    using coolsynth::tests::paintTiming::bestMs;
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
                // a crowded effects row (Washed Poly, six of layer A's): each card narrowed, its first knob still there, or
                // folded by the lane (WP39: every normal card has its 14 column, so a full lane folds sooner)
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
                    expect(shownWithin(map.find("card." + owner + "." + slot.code + ".knob.1"), &board) || (card != nullptr && card->getWidth() <= 68), // 0.29.0: folded 68
                           "Washed Poly's " + slot.code + ": its first knob, or folded by the lane");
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
            // the VA's saw is VaGenerator's since 0.9.7 (WP23): from zero, rising, half a tooth on from the drawing's; "Screens
            // (0.9.7): the sources against the engine" holds it to the generator played
            moved("VA's Shape", sc::wave(2.0f, 0.5f), sc::wave(0.0f, 0.5f));
            moved("a pulse's width", sc::wave(3.0f, 0.5f), sc::wave(3.0f, 0.2f));
            // the SVF's high-pass and the Ladder's low-pass are their real responses since 0.9.7 (WP23), no longer the
            // drawing's hand curves: "Screens (0.9.7): the filters' screens against a quiet sweep" holds them to the objects
            moved("the SVF's Cutoff", sc::filter("HP", sc::example::svfCutoff, 0.1f), sc::filter("HP", 0.6f, 0.1f));
            moved("the Ladder's Cutoff", sc::filter("LP24", sc::example::ladderCutoff, 0.05f, 0.0f, true), sc::filter("LP24", 0.5f, 0.05f, 0.0f, true));
            moved("the Ladder's Resonance", sc::filter("LP24", 0.7f, 0.05f, 0.0f, true), sc::filter("LP24", 0.7f, 0.8f, 0.0f, true));
            moved("the Ladder's Bass", sc::filter("LP24", 0.5f, 0.6f, 0.0f, true, 0, 0.5f, 0.0f), sc::filter("LP24", 0.5f, 0.6f, 0.0f, true, 0, 0.5f, 1.0f));
            moved("a mode", sc::filter("LP", 0.5f, 0.1f), sc::filter("BP", 0.5f, 0.1f));
            {
                // D381: the modes the drawing has no picture of, from the real response; the high-pass's peak
                const auto yAt = [](const juce::Path& path, float x)
                {
                    float best = 1.0e9f, y = 0.0f;
                    for (juce::PathFlatteningIterator i(path); i.next();)
                        if (const float d = std::abs(i.x1 - x); d < best)
                            best = d, y = i.y1;
                    return y;
                };
                const float corner = 34.0f + (0.5f - sc::example::svfCutoff) * 33.0f / (sc::example::ladderCutoff - sc::example::svfCutoff);
                const auto bp = sc::filter("BP", 0.5f, 0.1f);
                expectWithinAbsoluteError(yAt(bp, corner), 30.0f, 0.5f, "the band-pass's top at the corner, at the pass band's line");
                expect(yAt(bp, corner - 30.0f) > 36.0f && yAt(bp, corner + 30.0f) > 36.0f, "and lower either side");
                moved("the band-pass's Resonance", sc::filter("BP", 0.5f, 0.1f), sc::filter("BP", 0.5f, 0.8f));
                const auto notch = sc::filter("Notch", 0.5f, 0.1f);
                expectWithinAbsoluteError(yAt(notch, corner), 64.0f, 0.5f, "the notch down to the foot at the corner");
                expectWithinAbsoluteError(yAt(notch, 4.0f), 30.0f, 1.0f, "and at the pass band away from it");
                moved("LP>HP's Morph", sc::filter("LP>HP", 0.5f, 0.1f, 0.0f), sc::filter("LP>HP", 0.5f, 0.1f, 1.0f));
                expectWithinAbsoluteError(yAt(sc::filter("LP>HP", 0.5f, 0.1f, 0.5f), corner), 64.0f, 0.5f, "the SEM's knob at the middle: the notch");
                expect(yAt(sc::filter("LP>HP", 0.5f, 0.1f, 0.0f), 90.0f) > 50.0f && yAt(sc::filter("LP>HP", 0.5f, 0.1f, 0.0f), 4.0f) < 31.0f
                       && yAt(sc::filter("LP>HP", 0.5f, 0.1f, 1.0f), 4.0f) > 50.0f, "a low-pass at 0, a high-pass at 1");
                moved("LP+BP against LP>HP", sc::filter("LP+BP", 0.5f, 0.1f), sc::filter("LP>HP", 0.5f, 0.1f, 0.0f));
                moved("BP+HP against LP>HP", sc::filter("BP+HP", 0.5f, 0.1f), sc::filter("LP>HP", 0.5f, 0.1f, 1.0f));
                moved("the Ladder's band-pass is its own", sc::filter("BP", 0.5f, 0.5f, 0.0f, true), sc::filter("BP", 0.5f, 0.5f));
                // the SVF's real high-pass at Q 6.9 (Resonance 0.6): 16.8 dB over its pass band at the corner, 7.6 high
                expect(yAt(sc::filter("HP", 0.5f, 0.6f), corner) < 30.0f - 7.0f, "the high-pass's peak with resonance: " + juce::String(yAt(sc::filter("HP", 0.5f, 0.6f), corner)));
                moved("the high-pass's Resonance", sc::filter("HP", 0.5f, 0.1f), sc::filter("HP", 0.5f, 0.6f));
            }
            same("the Delay's taps", sc::taps(sc::example::delayFeedback, sc::example::delayTimeMs), sc::drawn::delay);
            moved("the Delay's Time", sc::taps(0.25f, 375.0f), sc::taps(0.25f, 200.0f));
            moved("the Delay's Feedback", sc::taps(0.25f, 375.0f), sc::taps(0.7f, 375.0f));
            same("the Reverb's decay", sc::decay(sc::example::reverbSize), sc::drawn::verb);
            moved("the Reverb's Size", sc::decay(0.75f), sc::decay(0.3f));
            {
                // the Amp's envelope by the chips page's one rule (D397): the page's Env 1 fills its box from 4 to 92, its
                // peak at 8 and its foot at 64; its times, sustain and curves move it
                const sc::Envelope e1 { 0.0f, 0.005f, 0.0f, 0.3f, 0.6f, 0.4f, -0.3f, -0.6f, -0.6f };
                const auto b = sc::envelope(e1, 4.0f, 92.0f, 8.0f, 64.0f).getBounds();
                expect(std::abs(b.getX() - 4.0f) < 0.01f && std::abs(b.getRight() - 92.0f) < 0.01f && std::abs(b.getY() - 8.0f) < 0.01f
                       && std::abs(b.getBottom() - 64.0f) < 0.01f, "the Amp's envelope fills its box: " + b.toString());
                auto e2 = e1;
                e2.sustain = 0.2f;
                moved("the Amp's sustain", sc::envelope(e1, 4.0f, 92.0f, 8.0f, 64.0f), sc::envelope(e2, 4.0f, 92.0f, 8.0f, 64.0f));
                e2 = e1;
                e2.attack = 0.8f;
                moved("the Amp's attack", sc::envelope(e1, 4.0f, 92.0f, 8.0f, 64.0f), sc::envelope(e2, 4.0f, 92.0f, 8.0f, 64.0f));
                e2 = e1;
                e2.decayCurve = 0.6f;
                moved("the Amp's decay curve", sc::envelope(e1, 4.0f, 92.0f, 8.0f, 64.0f), sc::envelope(e2, 4.0f, 92.0f, 8.0f, 64.0f));
            }
            // the drawing's columns, its rows 14 apart from 14 so that 16 voices fit (D381; the drawing has them 18 apart)
            same("the Notes' eight voices", sc::dashes(sc::example::voices), "M14 14 h4 M36 14 h4 M58 14 h4 M80 14 h4 M14 28 h4 M36 28 h4 M58 28 h4 M80 28 h4");
            moved("the Notes' voices", sc::dashes(8), sc::dashes(4));
            expectEquals(sc::mostDashes, 16, "the default sound's 16 voices all drawn");
            expectEquals(sc::dashes(16).getBounds().getBottom(), 56.0f, "the fourth row at 56");
            expectEquals(sc::dashes(20).getBounds().getBottom(), sc::dashes(16).getBounds().getBottom(), "past 16 voices, the first 16");
        }

        beginTest("The other 26 little screens (D381): at the type's starting settings the approved page's picture within a pixel; "
                  "the setting it is about moves it; Sample and Grain show their recording");
        {
            namespace sc = coolsynth::panel::screens;
            namespace mk = coolsynth::panel::mainKnobs;
            auto& state = synth->getValueTreeState();
            // the setting each picture is about, and a place on its knob far from its start
            struct About { int kind; const char* type; const char* setting; float place; };
            const std::array<About, 26> about { {
                { 0, "FM4", "Op 2 Level", 1.0f }, { 0, "Wavetable", "Position", 1.0f }, { 1, "Folder", "Drive", 1.0f }, { 2, "EQ", "Low", 1.0f },
                { 0, "Noise", "Tone", 0.1f }, { 0, "FM2", "Index", 0.0f }, { 0, "String", "Pick Position", 0.9f }, { 0, "Modal", "Decay", 1.0f },
                { 0, "Chip", "Duty", 0.2f }, { 1, "Crusher", "Bits", 0.0f },
                { 1, "Drive", "Drive", 0.0f }, { 1, "Formant", "Size", 1.0f }, { 1, "Comb", "Feedback", 0.1f }, { 2, "Drive", "Amount", 1.0f },
                { 2, "LoFi", "Wow", 1.0f }, { 2, "Phaser", "Depth", 0.0f }, { 2, "Flanger", "Mix", 0.0f }, { 2, "Chorus", "Depth", 1.0f },
                { 2, "Compressor", "Amount", 1.0f }, { 2, "Pump", "Depth", 1.0f }, { 2, "Grain", "Spray", 1.0f }, { 2, "Room", "Size", 1.0f },
                { 2, "Pitch", "Pitch", 0.25f }, { 2, "Stutter", "Grid", 0.0f }, { 0, "Sample", "Start", 0.5f }, { 0, "Grain", "Position", 0.8f },
            } };
            juce::StringArray still, checked;
            for (int kind = 0; kind < 3; ++kind)
            {
                const int section = kind == 0 ? 0 : kind == 1 ? 1 : 3;
                const auto slot = model.slotsOf(section, 0)[1]; // G2, P2, I2
                auto* typeParameter = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slot.typeId));
                for (int t = 1; typeParameter != nullptr && t < typeParameter->choices.size(); ++t)
                {
                    const auto type = typeParameter->choices[t];
                    const auto* page = sc::pagePath(kind, type);
                    if (page == nullptr)
                        continue; // the seven of the etched drawing, tested above
                    model.setSlotType(0, section, 1, t); // its starting settings
                    const auto prefix = slot.typeId.upToLastOccurrenceOf(".", false, false);
                    const auto settings = mk::settingsOf(state, kind == 0 ? mk::Kind::source : kind == 1 ? mk::Kind::filter : mk::Kind::effect, prefix, type);
                    std::vector<mk::Setting> all(settings.main.begin(), settings.main.end());
                    all.insert(all.end(), settings.rest.begin(), settings.rest.end());
                    const auto parameterOf = [&](const juce::String& nameText) -> juce::RangedAudioParameter*
                    {
                        for (const auto& s : all)
                            if (s.name == nameText)
                                return state.getParameter(s.id);
                        return nullptr;
                    };
                    sc::Reading reading;
                    reading.place = [&](const juce::String& n) { auto* p = parameterOf(n); return p != nullptr ? p->getValue() : 0.0f; };
                    reading.units = [&](const juce::String& n)
                    {
                        auto* p = parameterOf(n);
                        if (p == nullptr)
                            return 0.0f;
                        if (auto* g = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(p))
                        {
                            const int i = p->getParameterID().fromLastOccurrenceOf(".p", false, false).getIntValue();
                            return coolsynth::synth::v3::descriptorToUnits(g->currentDescriptor().params[static_cast<std::size_t>(i - 1)], p->getValue());
                        }
                        return p->convertFrom0to1(p->getValue());
                    };
                    reading.text = [&](const juce::String& n) { auto* p = parameterOf(n); return p != nullptr ? p->getCurrentValueAsText() : juce::String(); };
                    const auto picture = sc::pictureOf(kind, type, reading);
                    const float d = apart(picture.line, juce::Drawable::parseSVGPath(page));
                    // the four whose page was no true picture are drawn from their settings instead (D381), and since 0.9.7
                    // (WP23) the transfer curves and the rest WP23 found untrue ("Screens (0.9.7)" holds them to the engine)
                    const bool own = juce::StringArray { "FM4", "Wavetable", "Folder", "EQ", "Crusher", "Drive", "Compressor", "Pump", "Formant", "Comb", "Room", "FM2", "Chip", "Tremolo" }.contains(type); // 0.33.0: the Tremolo's gain from its settings
                    expect(picture.drawn && (own ? ! picture.still : d <= 1.0f), type + " at its start: " + juce::String(d, 2) + " pixels from the page's");
                    checked.add(type + " " + juce::String(d, 2));
                    if (picture.still)
                    {
                        still.add(type);
                        continue;
                    }
                    for (const auto& a : about)
                        if (a.kind == kind && type == a.type && type != "Sample" && type != "Grain")
                        {
                            auto* p = parameterOf(a.setting);
                            expect(p != nullptr, type + " has " + a.setting);
                            if (p == nullptr)
                                continue;
                            p->setValueNotifyingHost(a.place);
                            const float moved = apart(sc::pictureOf(kind, type, reading).line, picture.line);
                            expect(moved > 1.0f, type + "'s " + a.setting + " moves its picture: " + juce::String(moved, 2));
                        }
                }
                model.setSlotType(0, section, 1, 0);
            }
            logMessage("at their starting settings, pixels from the page: " + checked.joinIntoString(", "));
            logMessage("no true picture (D381), the page's still: " + still.joinIntoString(", "));
            expectEquals(still.joinIntoString(", "), juce::String("Sample, Grain"), "the page's still only for Sample and Grain until their recording is there");
            {
                // what each of the four draws: FM4's first cycle (a sine at its start, Op 2 at 20 %, so not a plain one),
                // the frame of the table, the Folder's curve through the middle, the EQ flat at 0 dB
                sc::Reading flat;
                flat.units = [](const juce::String& n) { return n == "Drive" ? 6.0f : n == "Mix" ? 1.0f : 0.0f; };
                const auto eq = sc::pictureOf(2, "EQ", flat).line.getBounds();
                expect(std::abs(eq.getY() - 35.0f) < 0.01f && eq.getHeight() < 0.01f, "the EQ at 0 dB: flat at 35, " + eq.toString());
                const auto fold = sc::pictureOf(1, "Folder", flat).line;
                expect(std::abs(fold.getBounds().getCentreY() - 35.0f) < 0.5f, "the Folder's curve centred on 35 with no Symmetry: " + fold.getBounds().toString());
                flat.units = [](const juce::String& n) { return n == "Low" ? 12.0f : 0.0f; };
                const auto low = sc::pictureOf(2, "EQ", flat).line;
                expect(low.getBounds().getY() < 15.5f && low.getBounds().getBottom() > 34.5f, "Low at +12 dB: 20 above at 20 Hz, down to 0 dB above: " + low.getBounds().toString());
            }

            // Sample and Grain: the recording itself once the engine made it, with its marks
            // as a host does before it shows the window: the processor knows its rate (the engine made the samples then)
            synth->setRateAndBufferSizeDetails(48000.0, 256);
            for (int sample = 0; sample < 5; ++sample)
                expectEquals(static_cast<int>(sc::factoryOutline(sample).size()), 24, "the factory sample's outline");
            for (const auto* type : { "Sample", "Grain" })
            {
                sc::Reading reading;
                float start = 0.0f;
                reading.units = [&](const juce::String& n) { return n == "Start" || n == "Position" ? start : n == "Size" ? 120.0f : 0.0f; };
                reading.text = [](const juce::String&) { return juce::String("On"); };
                const auto shown = sc::pictureOf(0, type, reading, sc::factoryOutline(0));
                expect(! shown.still && apart(shown.line, juce::Drawable::parseSVGPath(sc::pagePath(0, type))) > 1.0f, juce::String(type) + ": the recording, not the page");
                start = 0.5f;
                expect(apart(sc::pictureOf(0, type, reading, sc::factoryOutline(0)).line, shown.line) > 1.0f, juce::String(type) + ": its mark moves");
            }
            synth->setRateAndBufferSizeDetails(0.0, 0);
            synth->setCurrentProgram(presetNumber("Supersaw"));
            panel->frameNow();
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
            // 0.11.0 (WP34): the Amp EG and EG cards (were the Amp and Notes cards)
            look("Amp EG", mk::ampEgSettings(0));
            look("EG", mk::egSettings(0));
            logMessage("settings whose text is a raw number: " + (raw.isEmpty() ? juce::String("none") : raw.joinIntoString("; ")));
            synth->setCurrentProgram(presetNumber("Supersaw"));
            panel->frameNow();
        }

        beginTest("Every knob's name in a card's lettering (D383): a main knob's meets no neighbour; the names too long listed");
        {
            namespace mk = coolsynth::panel::mainKnobs;
            auto& state = synth->getValueTreeState();
            // Rack.cpp's measures, in a card 300 wide (WP36: 84 + 54 x 4; was 292): the main four 54 apart (knobStep; WP36,
            // was 52) with the first's middle at 105, 28
            // right of the little screen's edge (77); the unfolded card's rest in rows of four 51.33 apart (moreStep), the
            // first's middle at 104.67. Each name is centred under its knob. Its room: twice the least of the ways to the
            // name, the screen or the card's edge beside it, each less the drawing's least gap between two words (1.95,
            // a compact bar's name and value).
            constexpr float cardRight = 300.0f, clear = 1.95f;
            const auto widthOf = [](const mk::Setting& s)
            {
                return coolsynth::kit::shapedWidth(Knob::nameFont(), (s.lettered.isNotEmpty() ? s.lettered : s.name));
            };
            juce::StringArray tooLong, meeting, shortened;
            int names = 0;
            const auto look = [&](const juce::String& type, const mk::Settings& settings)
            {
                const auto row = [&](const std::vector<mk::Setting>& knobs, float firstMiddle, float step, float leftEdge, bool main)
                {
                    for (std::size_t i = 0; i < knobs.size(); ++i)
                    {
                        const auto& s = knobs[i];
                        if (s.id.isEmpty())
                            continue;
                        ++names;
                        const auto place = i % 4;
                        const float middle = firstMiddle + step * static_cast<float>(place);
                        const float w = widthOf(s);
                        float left = leftEdge + clear, right = cardRight - clear;
                        if (place > 0 && knobs[i - 1].id.isNotEmpty())
                            left = middle - step + 0.5f * widthOf(knobs[i - 1]) + clear;
                        if (place < 3 && i + 1 < knobs.size() && knobs[i + 1].id.isNotEmpty())
                            right = middle + step - 0.5f * widthOf(knobs[i + 1]) - clear;
                        const float room = 2.0f * juce::jmin(middle - left, right - middle);
                        if (s.lettered.isNotEmpty())
                            shortened.add(type + " " + s.name + " as " + s.lettered);
                        if (w > room)
                        {
                            const auto line = type + ", " + s.name + (main ? " (main)" : " (more)") + ": \"" + (s.lettered.isNotEmpty() ? s.lettered : s.name)
                                              + "\" " + juce::String(w, 1) + " wide, room " + juce::String(room, 1);
                            tooLong.add(line);
                            if (main)
                                meeting.add(line);
                        }
                    }
                };
                row(std::vector<mk::Setting>(settings.main.begin(), settings.main.end()), 105.0f, 54.0f, 77.0f, true);
                row(settings.rest, 104.67f, 51.33f, 9.0f, false);
            };
            const std::array<std::pair<int, mk::Kind>, 3> places { std::pair { 0, mk::Kind::source }, std::pair { 1, mk::Kind::filter }, std::pair { 3, mk::Kind::effect } };
            for (const auto& [section, kind] : places)
            {
                const auto slot = model.slotsOf(section, 0)[1]; // G2, P2, I2
                auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slot.typeId));
                for (int t = 1; type != nullptr && t < type->choices.size(); ++t)
                {
                    if (! coolsynth::parameters::v3::offersType(*type, t))
                        continue; // a source that left (D590), kept as Off
                    model.setSlotType(0, section, 1, t);
                    look(type->choices[t], mk::settingsOf(state, kind, slot.typeId.upToLastOccurrenceOf(".", false, false), type->choices[t]));
                }
                model.setSlotType(0, section, 1, 0);
            }
            // 0.11.0 (WP34): the Amp EG and EG cards (were the Amp and Notes cards)
            look("Amp EG", mk::ampEgSettings(0));
            look("EG", mk::egSettings(0));
            // every short name of the table (D383, D385) on its card, once
            juce::StringArray table;
            for (const auto& s : mk::shortNames())
                table.add(juce::String(juce::CharPointer_UTF8(s.type)) + " " + s.setting + " as " + s.lettered);
            table.sort(false);
            shortened.sort(false);
            // WP37: the layout draft's Oct and Res on every type that has Octave or Resonance, beside the table's
            juce::StringArray panelShorts;
            for (int i = shortened.size(); --i >= 0;)
                if (shortened[i].endsWith(" Octave as Oct") || shortened[i].endsWith(" Resonance as Res"))
                {
                    panelShorts.add(shortened[i]);
                    shortened.remove(i);
                }
            expect(panelShorts.size() >= 10 + 4, "Octave on every source type (10) and Resonance on Noise, Ladder, SVF, Formant: "
                                                     + panelShorts.joinIntoString(", "));
            expectEquals(shortened.joinIntoString(", "), table.joinIntoString(", "), "the user's short names, on their cards");
            expectEquals(table.size(), 4, "D383's three and D385's ten, less the nine of the 808 sources that left (0.21.0, D590)");
            logMessage(juce::String(names) + " knob names; too long for their room (D383, D385): " + (tooLong.isEmpty() ? juce::String("none") : tooLong.joinIntoString("; ")));
            expect(meeting.isEmpty(), "a main knob's name meets its neighbour: " + meeting.joinIntoString("; "));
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
        // 0.32.0 (D647): a card's full view reached as a player reaches it: a folded card opened, then its › until the
        // row cannot widen it any more and the full view opens (a › whose words say "dimmed" has nothing left to show)
        const auto openFull = [&](const juce::String& card)
        {
            if (valueOf(map, card).contains("(folded"))
            {
                (void) panel->clickForMcp(card + ".open");
                panel->frameNow();
            }
            for (int i = 0; i < 8 && rack.unfolded().source() == nullptr; ++i)
            {
                if (valueOf(map, card + ".grow").contains("dimmed"))
                    break;
                (void) panel->clickForMcp(card + ".grow");
                panel->frameNow();
            }
            return rack.unfolded().source() != nullptr;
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
            auto* mode = dynamic_cast<Knob*>(map.find("card.A.P1.knob.4")); // 0.11.0 (WP34 bundle 2): Env is P1's second, Mode one on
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

        beginTest("A Sample or Grain card's screen reads its settings in bounds, with its recording in memory or not");
        {
            // the first reading after a card is set up once read the last reading, still empty, out of its bounds (a
            // Debug assertion box); each step below sets a card up again and reads its screen at once
            const auto choose = [&map](const juce::String& nameText, const juce::String& choice, juce::String& said)
            {
                auto* list = dynamic_cast<coolsynth::panel::Choosable*>(map.find(nameText));
                return list != nullptr && list->choose(choice, said);
            };
            expect(map.find("card.A.G2.type") != nullptr && rack.viewOf(0, 1).code == "G2", "G2 is the sources' second card");
            {
                namespace sc = coolsynth::panel::screens;
                const auto pageOf = [](const char* type) { return juce::Drawable::parseSVGPath(sc::pagePath(0, type)); };
                for (const auto* type : { "Sample", "Grain" })
                {
                    juce::String said;
                    // no recording in memory: the engine has not made its samples (no rate yet)
                    expect(synth->getSampleRate() <= 0.0, "not prepared");
                    expect(choose("card.A.G2.type", type, said), said);
                    panel->frameNow();
                    auto shown = rack.screenOf(0, 1);
                    expect(shown.drawn && shown.still, juce::String(type) + ": the page's still picture without its recording");
                    expect(apart(shown.line, pageOf(type)) <= 1.0f, juce::String(type) + ": the page's path");
                    // the recording there: the factory's first and last samples, each chosen from the list
                    synth->setRateAndBufferSizeDetails(48000.0, 256);
                    auto* list = dynamic_cast<coolsynth::panel::Choosable*>(map.find("card.A.G2.knob.1"));
                    expect(list != nullptr, juce::String(type) + "'s sample is a list");
                    const auto samples = list != nullptr ? list->choices() : juce::StringArray();
                    if (list != nullptr)
                        for (const auto* sample : { "Glass", "Harp" })
                        {
                            expect(choose("card.A.G2.knob.1", sample, said), said);
                            panel->frameNow();
                            shown = rack.screenOf(0, 1);
                            expect(shown.drawn && ! shown.still && apart(shown.line, pageOf(type)) > 1.0f,
                                   juce::String(type) + " " + sample + ": the recording's outline");
                            expect(shown.line.getBounds().getRight() <= 94.5f && shown.line.getBounds().getX() >= 1.5f, "inside the glass");
                        }
                    // (a library's instrument keeps the page's picture, a gap; not chosen here: it would load the library)
                    expect(samples.contains("Glass") && samples.contains("Harp"), "the factory's samples listed: " + samples.joinIntoString(", "));
                    synth->setRateAndBufferSizeDetails(0.0, 0);
                    // set up again while not prepared: back to the page's
                    expect(choose("card.A.G2.type", "Off", said), said);
                    panel->frameNow();
                    expect(choose("card.A.G2.type", type, said), said);
                    panel->frameNow();
                    expect(rack.screenOf(0, 1).still, juce::String(type) + ": the page's again once not prepared");
                    expect(choose("card.A.G2.type", "Off", said), said);
                    panel->frameNow();
                }
                // the pictures from an empty reading and from short outlines stay in bounds
                for (const auto* type : { "Sample", "Grain" })
                    for (const auto& outline : { sc::Outline {}, sc::Outline { 0.5f }, sc::Outline { 1.0f, 2.0f } })
                    {
                        const auto picture = sc::pictureOf(0, type, sc::Reading {}, outline);
                        expect(picture.drawn && picture.still == outline.empty(), juce::String(type) + " from " + juce::String(static_cast<int>(outline.size())) + " peaks");
                    }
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
            // 0.11.0 (WP34): the Amp EG card (card.X.AMPEG) shows Env 1's Attack, Decay, Sustain and Release, the EG card
            // (card.X.EG) Env 2's; neither is a slot. 0.12.2 (D554): a click makes either the card in hand, as the chain's
            // Amp chip does (Home's Amp page; EG Home's Voice page held on EG), in the layer clicked; no slot opens
            namespace pv = coolsynth::parameters::v3;
            const auto envelopeCard = [&](const juce::String& nameText, pv::Part part, int envelope, const juce::String& what)
            {
                // 0.18.1: EG shows the designer's Attack, Decay, EG int (the first filter's Env) and Sustain
                static const char* const ampFields[] { "attack", "decay", "sustain", "release" };
                static const char* const ampNames[] { "Attack", "Decay", "Sustain", "Release" };
                static const char* const egNames[] { "Attack", "Decay", "EG int", "Target" }; // 0.19.0 (D582): his Target fourth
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
                // Drift takes the LFOs' colour, aftertouch the lettering's (D382; the Matrix's sourceColour is the same)
                const int drift = static_cast<int>(coolsynth::synth::v3::ModSource::drift), touch = static_cast<int>(coolsynth::synth::v3::ModSource::aftertouch);
                // 0.29.0 (D633): Drift with the step sequencer, in its lime as a ring on a card (the LFOs went yellow)
                expect(rack.sourceColour(drift) == rack.skin().colours.ringSeq, "Drift in the step sequencer's ring colour");
                expect(rack.sourceColour(touch) == rack.skin().colours.ink, "aftertouch in the lettering's");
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

        beginTest("WP09, WP36: every modulation on the knob, largest first, equal ones in the Matrix's order, 0 % left out; the rest dot and its click; both ways; the small knob the same");
        {
            namespace sv3 = coolsynth::synth::v3;
            using Row = coolsynth::ui::RoutingRow;
            const auto src = [](sv3::ModSource s) { return static_cast<int>(s); };
            // 0.12.0 (WP38, Q4 B): Detune is the card's eighth knob, card.A.G1.knob.8 below (was its third, knob.3)
            const juce::String id = "pA.g1.p4"; // G1 VA's Detune
            for (const auto& r : routings.movers(id))
                routings.remove(r);
            asLoaded(); // 0.32.0 (D647): G1 alone shows 13 again, Detune among them
            auto* detune = dynamic_cast<Knob*>(map.find("card.A.G1.knob.8"));
            expect(detune != nullptr);
            const auto rowOf = [&](sv3::ModSource s)
            {
                for (const auto& r : routings.movers(id))
                    if (r.source == src(s))
                        return r;
                return Row {};
            };
            expect(routings.add(0, src(sv3::ModSource::lfo1), id, 0.3f) >= 0);
            expect(routings.add(0, src(sv3::ModSource::env1), id, 0.3f) >= 0);   // equal to LFO 1: after it, as the Matrix lists it
            expect(routings.add(0, src(sv3::ModSource::velocity), id, -0.5f) >= 0); // the largest by size, sign ignored
            expect(routings.add(0, src(sv3::ModSource::key), id, 0.2f) >= 0);
            expect(routings.add(0, src(sv3::ModSource::aftertouch), id, 0.0f) >= 0); // 0 %: no ring, no count
            panel->frameNow();
            // WP36 (D535): every modulation kept on the knob, largest first (sign ignored), equal ones in the Matrix's
            // order; none counted; aftertouch at 0 % left out
            const auto shown = rack.shownOn(id);
            expectEquals(static_cast<int>(shown.rings.size()), 4, "all four, aftertouch at 0 % left out");
            expectEquals(static_cast<int>(shown.counted.size()), 0, "none counted");
            if (shown.rings.size() == 4)
            {
                expectEquals(shown.rings[0].source, src(sv3::ModSource::velocity), "the largest first");
                expectEquals(shown.rings[1].source, src(sv3::ModSource::lfo1), "of two equal, the Matrix's first");
                expectEquals(shown.rings[2].source, src(sv3::ModSource::env1));
                expectEquals(shown.rings[3].source, src(sv3::ModSource::key));
            }
            const auto ink = rack.skin().colours.light ? juce::Colour(0xff1f2a31) : juce::Colour(0xffeef3f6);
            if (detune != nullptr)
            {
                expectEquals(detune->count, 0, "no count (WP36)");
                expectEquals(static_cast<int>(detune->rings.size()), 4, "Knob::rings holds all four");
                for (std::size_t i = 0; i < detune->rings.size() && i < shown.rings.size(); ++i)
                {
                    expectEquals(detune->rings[i].source, shown.rings[i].source, "in shownOn's order");
                    expect(detune->rings[i].active, "each moves it now");
                }
                // both ways: LFO 1 runs both ways; Velocity one way, down from the set value
                if (detune->rings.size() == 4)
                {
                    const float v = detune->value();
                    expectWithinAbsoluteError(detune->rings[0].from, v, 1.0e-5f, "Velocity one way, from the set value");
                    expectWithinAbsoluteError(detune->rings[0].to, juce::jlimit(0.0f, 1.0f, v - 0.5f), 1.0e-5f, "down by 50 %");
                    expectWithinAbsoluteError(detune->rings[1].from, juce::jlimit(0.0f, 1.0f, v - 0.3f), 1.0e-5f, "LFO 1 both ways");
                    expectWithinAbsoluteError(detune->rings[1].to, juce::jlimit(0.0f, 1.0f, v + 0.3f), 1.0e-5f);
                }
                // the rest dot: several sources, the ink
                expect(detune->restDot().has_value() && *detune->restDot() == ink, "four sources: the rest dot in ink");
                // its rest dot is named ".mod" and its click opens the box; the ring and count names are gone
                auto* dot = map.find("card.A.G1.knob.8.mod");
                expect(dot != nullptr && dot->isVisible(), "Detune's rest dot is named");
                expect(valueOf(map, "card.A.G1.knob.8.mod").startsWith("rest dot, modulated by Velocity") && valueOf(map, "card.A.G1.knob.8.mod").contains("click: the box"),
                       valueOf(map, "card.A.G1.knob.8.mod"));
                expect(map.find("card.A.G1.knob.8.count") == nullptr && map.find("card.A.G1.knob.8.ring.1") == nullptr && map.find("card.A.G1.knob.8.ring.2") == nullptr,
                       "no .count, .ring.1 or .ring.2 (WP36)");
                expect(valueOf(map, "card.A.G1.knob.8").contains("rest dot (4 sources, ink)") && ! valueOf(map, "card.A.G1.knob.8").contains("count +"),
                       valueOf(map, "card.A.G1.knob.8"));
                expect(panel->clickForMcp("card.A.G1.knob.8.mod").startsWith("Clicked"));
                expect(rack.box().isOpen() && rack.box().place().setting.id == id, "the rest dot opens Detune's box");
                expect(panel->clickForMcp("box.close").startsWith("Clicked"));
            }
            // a Unipolar curve makes an LFO's ring one way; a Via that runs both ways makes an envelope's both ways
            routings.setCurve(rowOf(sv3::ModSource::lfo1), static_cast<int>(sv3::ModCurve::unipolar));
            expect(! Rack::runsBothWays(rowOf(sv3::ModSource::lfo1)), "LFO 1 on Unipolar: one way");
            routings.setVia(rowOf(sv3::ModSource::env1), src(sv3::ModSource::lfo2));
            expect(Rack::runsBothWays(rowOf(sv3::ModSource::env1)), "Env 1 via LFO 2: both ways");
            for (const auto* key : { "lfo1", "lfo2", "glfo1", "glfo2", "step", "chaos", "drift", "key", "random", "bend" })
            {
                Row r {};
                r.source = coolsynth::panel::sources::find(key)->id;
                expect(Rack::runsBothWays(r), juce::String(key) + " runs both ways");
            }
            for (const auto* key : { "env1", "env2", "env3", "genv", "velocity", "releaseVelocity", "aftertouch", "wheel", "expression" })
            {
                Row r {};
                r.source = coolsynth::panel::sources::find(key)->id;
                expect(! Rack::runsBothWays(r), juce::String(key) + " runs one way");
            }
            {
                Row r {};
                r.source = src(sv3::ModSource::macro3);
                expect(! Rack::runsBothWays(r), "a macro runs one way");
            }
            // a small knob of 18 (the very narrow card's, which WP39's folded card no longer shows; the knob itself is
            // kept): WP36, the same rule on its one band, every modulation kept, none counted (was its largest ring alone
            // and "+3", D444 view 2)
            {
                auto smallOne = std::make_unique<Knob>(rack.skin(), model, rack.repaints(), 18.0f, false);
                auto& small = *smallOne;
                rack.bindKnob(small, { { id, "Detune" }, "A · G1 VA" });
                expectEquals(static_cast<int>(small.rings.size()), 4, "all four on its one band");
                expectEquals(small.count, 0, "no count");
                expect(small.restDot().has_value() && *small.restDot() == ink, "its rest dot in ink");
            }
            // the rest dot (WP36): one source, its colour; bypassed or at 0 %, none
            if (detune != nullptr)
            {
                for (const auto s : { sv3::ModSource::velocity, sv3::ModSource::env1, sv3::ModSource::key })
                    routings.remove(rowOf(s));
                panel->frameNow();
                expect(detune->restDot().has_value() && *detune->restDot() == rack.sourceColour(src(sv3::ModSource::lfo1)), "one source: the rest dot in its colour");
                expect(valueOf(map, "card.A.G1.knob.8").contains("rest dot (one source, its colour)"), valueOf(map, "card.A.G1.knob.8"));
                routings.setBypass(rowOf(sv3::ModSource::lfo1), true);
                panel->frameNow();
                expect(! detune->restDot().has_value(), "LFO 1 bypassed: no rest dot");
                auto* dot = map.find("card.A.G1.knob.8.mod");
                expect(dot == nullptr || ! dot->isVisible(), "nor its name");
                routings.setBypass(rowOf(sv3::ModSource::lfo1), false);
                routings.setAmount(rowOf(sv3::ModSource::lfo1), 0.0f);
                panel->frameNow();
                expect(! detune->restDot().has_value(), "LFO 1 at 0 % (aftertouch at 0 % too): no rest dot");
            }
            for (const auto& r : routings.movers(id))
                routings.remove(r);
            panel->frameNow();
            if (detune != nullptr)
            {
                expect(detune->rings.empty() && detune->count == 0 && ! detune->restDot().has_value());
                auto* dot = map.find("card.A.G1.knob.8.mod");
                expect(dot == nullptr || ! dot->isVisible(), "no rest dot");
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
            {
                std::vector<coolsynth::kit::DrawnPart> drawn;
                juce::Image image(juce::Image::ARGB, 18, 18, true, juce::SoftwareImageType());
                juce::Graphics g(image);
                coolsynth::kit::listDrawnParts(&drawn);
                small.paint(g);
                coolsynth::kit::listDrawnParts(nullptr);
                int dots = 0;
                for (const auto& d : drawn)
                    dots += d.kind == "live dot" ? 1 : 0;
                expectEquals(dots, 1, "drawn as one live dot");
            }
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
                    expect(n.startsWith("card."), n + ": only the rack's knobs and bars light, never a macro");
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
            // (WP39; was its side tab) and the drop goes onto the opened card's Level; the box is headed "A · Amp EG"
            {
                expect(panel->clickForMcp("card.A.AMPEG.grow").startsWith("Clicked"), "Amp EG opened by its bigger arrow");
                panel->frameNow();
                Knob* level = nullptr;
                for (int n = 1; n <= 17 && level == nullptr; ++n)
                    if (auto* k = dynamic_cast<Knob*>(map.find("card.A.AMPEG.opened.knob." + juce::String(n))); k != nullptr && k->parameter() != nullptr
                                                                                                                && k->parameter()->getParameterID() == "pA.mix.level")
                        level = k;
                expect(level != nullptr, "the Amp's Level knob");
                if (level != nullptr && chip != nullptr)
                {
                    rack.startDrag(env3, *chip);
                    expect(rack.litNames().contains(map.nameOf(*level)), "the Amp's Level lights");
                    const auto said = rack.dropDrag(onBoard(*level));
                    expect(said.startsWith("Modulation added: " + env3Name), said);
                    expect(rack.box().isOpen(), "its box");
                    expectEquals(rack.box().place().where, juce::String(juce::CharPointer_UTF8("A \xc2\xb7 Amp EG")));
                    expectEquals(rack.box().place().setting.name, juce::String("Level"));
                    if (rack.box().isOpen())
                        (void) boxSide(*level, "the Amp's Level");
                    expect(synth->undo());
                    panel->frameNow();
                    if (rack.box().isOpen())
                        expect(panel->clickForMcp("box.close").startsWith("Clicked"));
                }
                if (rack.unfolded().source() != nullptr) // WP39: the opened card's smaller arrow (its bigger is dimmed)
                    expect(panel->clickForMcp("card.A.AMPEG.opened.shrink").startsWith("Clicked"), "Amp EG closed again");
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
            constexpr int startHeight = 994;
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
            // 142 high for one row of knobs (the picture's 88 under the head line), 208 for two
            expectEquals(juce::roundToInt(rack.unfolded().cardHeight()), rows == 1 ? 142 : 208, "its height");
            if (auto* g1 = map.find("card.A.G1"))
                expectEquals(rack.unfolded().getY(), board.getLocalArea(g1, g1->getLocalBounds()).getY(), "on its card's top");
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
            if (auto* g1 = map.find("card.A.G1"))
                expectEquals(g1->getWidth(), 68, "folded: 68 wide (0.29.0, D634; was 58)");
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
            auto* knob = map.find("card.A.P1.knob.5"); // 0.11.0 (WP34 bundle 2): Env is P1's second knob, Drive one on
            expect(dynamic_cast<Knob*>(knob) != nullptr && dynamic_cast<Knob*>(knob)->parameter() == drive, "P1's fifth knob is its Drive");
            repaints.forget();
            drive->setValueNotifyingHost(0.4f);
            frame();
            juce::StringArray repainted;
            for (auto* c : repaints.since())
                repainted.add(c != nullptr ? map.nameOf(*c) + " (" + c->getName() + ", " + c->getBounds().toString() + ")" : juce::String("none"));
            expectEquals(static_cast<int>(repaints.since().size()), 1, "one repaint: " + repainted.joinIntoString("; "));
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
            // 0.11.0 repair: a VA in G2 while G1 is opened (G1 hiding settings, so its bigger arrow opens it), G2 empty
            // again after
            auto* g2Type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.g2.type"));
            if (g2Type != nullptr)
                model.setSlotType(0, 0, 1, juce::jmax(0, g2Type->choices.indexOf("VA")));
            panel->frameNow();
            expect(openFull("card.A.G1"), "G1's full view (0.32.0, D647: its › until the row cannot widen it)");
            check("G1's full view");
            expect(panel->clickForMcp("card.A.P2.knob.1.name").startsWith("Clicked"));
            check("and P2's Cutoff's box");
            expect(panel->clickForMcp("box.close").startsWith("Clicked"));
            // 0.32.0: the full view's × closes it (the card's own › is dimmed while it shows)
            if (rack.unfolded().source() != nullptr)
                expect(panel->clickForMcp("card.A.G1.opened.close").startsWith("Clicked"));
            if (g2Type != nullptr)
                model.setSlotType(0, 0, 1, 0);
            panel->frameNow();
            // WP39: the lanes' strips fold their cards (was: both rows compact, the effects row folded to a line)
            expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            check("the sources and filters folded");
            expect(panel->clickForMcp("rack.M.effects").startsWith("Clicked"));
            check("and the master's effects folded");
            expect(panel->clickForMcp("rack.M.effects").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.filters").startsWith("Clicked"));
            expect(panel->clickForMcp("rack.A.sources").startsWith("Clicked"));
            panel->frameNow();
            // 0.32.0 (D647): the master's Delay and Reverb stay folded, as loaded (each at four knobs is 317, wider than the
            // 296 their lane leaves beside its +); the sources and filters open again
            expect(! rack.laneFolded(0, false) && ! rack.laneFolded(1, false), "the sources and filters unfolded again");
            expect(panel->clickForMcp("tab.layerB").startsWith("Clicked"));
            check("layer B");
            expect(map.find("rack.B.sources") != nullptr && map.find("rack.A.sources") == nullptr, "the rows' names follow the layer");
            expect(map.find("card.B.G1") != nullptr && map.find("card.A.G1") == nullptr, "and the cards'");
            expect(map.find("card.M.F1") != nullptr, "the master's under M on both");
            expect(panel->clickForMcp("tab.layerA").startsWith("Clicked"));
        }

        // WP39: compact went (its bars' D438 cuts and D439 short forms with it); covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)

        beginTest("What a layer tab costs to draw: the software renderer at 175 %");
        {
            panel->frameNow();
            auto* knob = dynamic_cast<Knob*>(map.find("card.A.P2.knob.1"));
            expect(knob != nullptr);
            if (knob != nullptr)
            {
                std::vector<coolsynth::panel::Section*> parts { &board.editor(), &rack.row(0), &rack.row(1), &rack.row(2) };
                // its top on a whole pixel of the board at 175 % (0.33.0: the editor starts at 265, a quarter pixel there)
                const auto editorArea = board.editor().getBounds().withTop(board.editor().getY() - board.editor().getY() % 4);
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
                const double frameMs = bestMs(editorArea.getWidth(), editorArea.getHeight(), tabFrame); // held to a limit: the best of five medians
                const double rowMs = medianOfNine(row.getWidth(), row.getHeight(), rowAnew);
                const double wholeMs = medianOfNine(board.getWidth(), board.getHeight(), whole);
                logMessage("draw, ms (median of 9, software renderer at 175 %; the frame the best of five medians): one knob's repaint " + juce::String(knobMs, 3)
                           + "; a frame of the layer tab's kept still parts with one knob moving " + juce::String(frameMs, 2)
                           + " (budget 5); a row made anew " + juce::String(rowMs, 1) + " (a section made anew, budget 30, printed); "
                           + "the whole open window made anew " + juce::String(wholeMs, 1) + " (budget 150, printed)");
                expect(frameMs < 7.5, "a frame of the layer tab with one knob moving: " + juce::String(frameMs, 2) + " ms, over 7.5 (budget 5)");
            }
        }

        beginTest("Every slot filled, every card with its little screen (D381): nothing paints when nothing changes; a frame's cost");
        {
            auto& tree = synth->getValueTreeState();
            const auto fill = [&](int section, int slot, const juce::String& type)
            {
                auto* choice = dynamic_cast<juce::AudioParameterChoice*>(tree.getParameter(model.slotsOf(section, 0)[static_cast<std::size_t>(slot)].typeId));
                if (choice != nullptr)
                    model.setSlotType(0, section, slot, choice->choices.indexOf(type));
            };
            const juce::StringArray sources { "Noise", "Modal", "Chip" }, shapers { "Crusher", "Comb", "Drive" };
            const juce::StringArray effects { "Drive", "LoFi", "Phaser", "Flanger", "Chorus", "Compressor", "Pump", "Grain", "Room", "Pitch", "Stutter", "Delay" };
            for (int i = 0; i < 3; ++i)
            {
                fill(0, i, sources[i]);
                fill(1, i, shapers[i]);
            }
            for (int i = 0; i < 12; ++i)
                fill(3, i, effects[i]);
            panel->frameNow();
            board.setShowingForTesting(true);
            double clock = 100.0;
            const auto nextFrame = [&] { clock += 1.0 / 60.0; board.frame(clock); };
            nextFrame();
            nextFrame();
            const int before = repaints.asked();
            for (int i = 0; i < 20; ++i)
                nextFrame();
            expectEquals(repaints.asked(), before, "every slot filled: no repaint asked for in twenty quiet frames");
            board.setShowingForTesting(false);
            auto* knob = dynamic_cast<Knob*>(map.find("card.A.P1.knob.1"));
            expect(knob != nullptr, "Crusher's first knob");
            if (knob != nullptr)
            {
                std::vector<coolsynth::panel::Section*> parts { &board.editor(), &rack.row(0), &rack.row(1), &rack.row(2) };
                const auto editorArea = board.editor().getBounds().withTop(board.editor().getY() - board.editor().getY() % 4); // on a whole pixel at 175 %
                const auto knobAt = board.getLocalPoint(knob, juce::Point<int>()) - editorArea.getPosition();
                // a frame: the sections' kept still parts with one knob moving over them (what a frame repaints)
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
                // every card on the tab drawn at once, its knobs, bars and screen (a sound or a type changed)
                const auto everyCard = [&](juce::Graphics& g)
                {
                    for (auto* s : parts)
                    {
                        juce::Graphics::ScopedSaveState keep(g);
                        g.setOrigin(s->getPosition() - editorArea.getPosition());
                        s->paintEntireComponent(g, false);
                    }
                };
                medianOfNine(editorArea.getWidth(), editorArea.getHeight(), tabFrame);
                const double frameMs = bestMs(editorArea.getWidth(), editorArea.getHeight(), tabFrame); // the two held to limits: the best of five medians
                const double allMs = bestMs(editorArea.getWidth(), editorArea.getHeight(), everyCard);
                logMessage("draw, ms (the best of five medians of 9, software renderer at 175 %), every slot filled: a frame of the layer tab's kept still parts "
                           "with one knob moving " + juce::String(frameMs, 2) + " (budget 5); every card's knobs, bars and screen drawn at once "
                           + juce::String(allMs, 2) + " (a section made anew, budget 30)");
                // each section on its own, made anew (0.11.0: where the time goes, printed)
                {
                    juce::StringArray each;
                    const char* names[] { "the editor", "row 1", "row 2", "row 3" };
                    for (std::size_t i = 0; i < parts.size(); ++i)
                    {
                        auto* s = parts[i];
                        const double ms = bestMs(editorArea.getWidth(), editorArea.getHeight(), [&](juce::Graphics& g)
                        {
                            g.setOrigin(s->getPosition() - editorArea.getPosition());
                            s->paintEntireComponent(g, false);
                        });
                        each.add(juce::String(names[i]) + " " + juce::String(ms, 2));
                    }
                    logMessage("every slot filled, each section made anew, ms: " + each.joinIntoString(", "));
                }
                expect(frameMs < 7.5, "every slot filled, a frame: " + juce::String(frameMs, 2) + " ms, over 7.5 (budget 5)");
                expect(allMs < 30.0, "every slot filled, every card at once: " + juce::String(allMs, 2) + " ms, over 30");
            }
            synth->setCurrentProgram(presetNumber("Supersaw"));
            panel->frameNow();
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
        expect(screen.contains("Amp env: Amp EG (Env 1, ") && screen.contains("Envelope: EG (Env 2, "), "the Amp env and Envelope lines");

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
        // 0.11.0 (WP34 bundle 2): Env is P1's second knob, so SVF's Drive is its fifth
        const auto before = pictureOf("card.A.P1.knob.5");
        expect(firstTextOf(call(R"({"name":"set_values","arguments":{"values":{"pA.p1.p3":"12 dB"}}})")).contains("pA.p1.p3"));
        expect(pictureOf("card.A.P1.knob.5") != before, "a value set from outside is in a picture taken at once");

        // WP09 (D443): the drag tool, a source in the air over its target, the names of the copy, the line and a macro's name
        {
            auto drag = [&](const juce::String& args) { return call(R"({"name":"drag","arguments":)" + args + "}"); };
            // WP29 bundle 4: a chip for each source the drag uses, from "+ Add modulator" where the sound does not use it.
            // 0.11.0 (WP34): Env 1 and Env 2 have no chip and are not in the menu (they are the Amp EG and EG cards):
            // the drags use Env 3's chip (was Env 2's), and LFO 1's chip is clicked after the adds (was Env 1's)
            expect(click(R"({"name":"source.env2"})").startsWith("Not clicked: Env 2 is on the EG card (card.A.EG)"), "source.env2 answers where Env 2 went");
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

    static std::vector<PageRow> pageRows()
    {
        const std::vector<const char*> twelveOrder { "F2", "F1", "I5", "F3", "F4", "I3", "I6", "I1", "I2", "I4", "F5", "F6" };
        // 0.32.0 (D647): the master's lane leaves 296 beside its "+" (324 less 6 and 22), and one effect at four knobs is
        // 317 (Delay, Reverb, Room, Pitch, Stutter) or 263 (EQ's three): any two are over, so the master's effects fold
        // from the right; the first card of a lane (or of a half) never folds while it fits at fewer knobs: it drops from
        // four a knob at a time beside the others folded, and folds only if even one knob does not fit (80 + 54 + 21 =
        // 155): Delay (F1) stays open at 2 knobs beside one folded (209 + 6 + 68 = 283), but folds beside two or three
        // folded (155 + 12 + 136 = 303 is over). The layer's: Drive, Phaser and Compressor have two settings (209),
        // Chorus three (263), LoFi and Flanger four or more (317)
        // "eight": 209 + 263 + 209 + 209 and three gaps are 908 in the 812 left beside the "+": Compressor (I4), the
        // last, folds (767)
        // "twelve" (in halves, D641: 582 each, no "+"): the layer's six from the right fold until Drive and five folded
        // are 579; the master's five after Delay fold and Delay drops to the knobs that fit (2: 209 and five folded, 579)
        // Was (0.31.0's rule): the newest of each half kept at two knobs, the rest folded by the lane; then (before the
        // first card's rule) every master card folded
        const std::vector<const char*> twelveSlim { "I2", "I3", "I4", "I5", "I6", "F2", "F3", "F4", "F5", "F6" };
        return {
            { "two", { { "F1", "Delay" }, { "F2", "Reverb" } }, { "F2", "F1" }, {}, { "F2" } },
            { "three", { { "I2", "Chorus" }, { "F1", "Delay" }, { "F2", "Reverb" } }, { "I2", "F2", "F1" }, {}, { "F2" } },
            // Drive and Chorus show all they have (209 + 263 + 6 in the 812); Keep this size (F1 kept in "five-kept") and
            // the order of touching play no part in a load: the two the same
            { "five", { { "I1", "Drive" }, { "I2", "Chorus" }, { "F1", "Delay" }, { "F2", "Reverb" }, { "F3", "EQ" } },
              { "F2", "I2", "F3", "F1", "I1" }, {}, { "F1", "F2", "F3" } },
            { "five-kept", { { "I1", "Drive" }, { "I2", "Chorus" }, { "F1", "Delay" }, { "F2", "Reverb" }, { "F3", "EQ" } },
              { "F2", "I2", "F3", "F1", "I1" }, { "F1" }, { "F1", "F2", "F3" } },
            { "eight", { { "I1", "Drive" }, { "I2", "Chorus" }, { "I3", "Phaser" }, { "I4", "Compressor" }, { "F1", "Delay" }, { "F2", "Reverb" }, { "F3", "EQ" }, { "F4", "Room" } },
              { "F2", "F1", "I2", "F3", "F4", "I3", "I4", "I1" }, {}, { "I4", "F1", "F2", "F3", "F4" } },
            { "twelve", twelve(), twelveOrder, {}, twelveSlim },
            { "twelve-kept", twelve(), twelveOrder, { "F1", "F2", "I5", "F3" }, twelveSlim },
        };
    }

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

    /** Where an effects lane's cards and "+" end, farthest right, in the board. 0.12.0 (WP38, Q7 B): two lanes, the
        layer's (lane 0: I1 to I6 and add.A.effects, to 910) and the master's (lane 1: F1 to F6 and add.master, 946 to
        1260); was one lane of both. */
    static int rowRight(coolsynth::panel::UiMap& map, juce::Component& board, int lane)
    {
        int right = 0;
        juce::StringArray parts { lane == 0 ? "add.A.effects" : "add.master" };
        for (int i = lane * 6; i < lane * 6 + 6; ++i)
            parts.add(nameOf((i < 6 ? "I" : "F") + juce::String(i % 6 + 1)));
        for (const auto& p : parts)
            if (auto* c = map.find(p); c != nullptr && shownWithin(c, &board))
                right = juce::jmax(right, board.getLocalArea(c, c->getLocalBounds()).getRight());
        return right;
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
        beginTest("The rule alone (0.32.0, D647): a load at four and a knob more each, never past a card's places, the last folded; a held row steps down the oldest first, wide before folded; kept last");
        ruleAlone();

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

        beginTest("The page's seven rows: which card the load folds, every card 80 + 54 a knob + 21, every row within the lane");
        pageRowsInThePanel(*synth, *panel);

        beginTest("No lane wider than its room, for 0 to 12 filled slots of every type");
        everyCount(*synth, *panel);

        beginTest("A folded card of every type: no knob, nothing outside its box or on another part");
        everyType(*synth, *panel);

        beginTest("Fold and Open, the click that opens, the › that widens; the names");
        byHand(*synth, *panel);
        // WP39: the folded card's small knobs went (0.9.6, TODO 52: some of them lit by a drag); covered by SideColumnTests (WP39: the three sizes on a source, a filter, a layer effect and a master effect)

        beginTest("What touches a card: a setting changed from outside, not a routing, and neither changes a size; a sound loaded lays every row out afresh");
        touches(*synth, *panel);

        beginTest("An effect's full view: every setting, knobs in rows of at most 12, its width, on its card's top; its × closes it, its names back");
        unfoldedEffect(*synth, *panel);

        beginTest("The frame time of a layer tab with twelve effects, two of them automated in turn");
        frameTimes(*synth, *panel);

        synth->getViewState().touchedCards.clear();
        synth->getViewState().pinnedCards.clear();
        synth->getViewState().cardSizes.clear();
        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        editor.reset();
    }

    void ruleAlone()
    {
        namespace fx = coolsynth::panel::effectsRow;
        using fx::Cell;
        using fx::Fit;
        const auto cellsOf = [](std::initializer_list<int> places)
        {
            std::vector<Cell> cells;
            for (const int p : places)
            {
                Cell c;
                c.card = "c" + juce::String(static_cast<int>(cells.size()));
                c.places = p;
                cells.push_back(c);
            }
            return cells;
        };
        const auto inOrder = [](std::size_t n, bool lastFirst)
        {
            std::vector<int> order;
            for (std::size_t i = 0; i < n; ++i)
                order.push_back(lastFirst ? static_cast<int>(n - 1 - i) : static_cast<int>(i));
            return order;
        };
        // 0.32.0 (D647): fit lays a row out afresh (loadLayout) while none of its cards has a size, else holds the sizes
        // (hold). Was the even share, the largest losing a knob first, then the oldest folded.
        // The load: two cards of 8 in 1104: both at four (2 x 317 + 6 = 640), then a knob more each in turn from the
        // left while there is room: 8 and 8 (2 x 533 + 6 = 1072), each with its side column's 21
        auto cells = cellsOf({ 8, 8 });
        auto fits = fx::fit(cells, inOrder(2, false), 1104.0f);
        expect(fits[0] == Fit { 8, false, true } && fits[1] == Fit { 8, false, true }, "two of 8: " + fx::word(fits[0]) + ", " + fx::word(fits[1]));
        expect(fx::loadLayout(cells, 1104.0f) == fits, "fit lays a row of no sizes out as a load");
        // a card never shows more knobs than its places: 3 and 12 places in 870: 3 (263) and four (317), then the card of
        // 12 grows to 9 (263 + 6 + 566 = 835; a tenth is 889)
        cells = cellsOf({ 3, 12 });
        fits = fx::fit(cells, inOrder(2, false), 870.0f);
        expect(fits[0].knobs == 3 && fits[1].knobs == 9, "3 and 12 places: " + fx::word(fits[0]) + ", " + fx::word(fits[1]));
        expect(fits[0].tab && fits[1].tab, "WP39: the side column on both, the card showing all its settings too");
        // twelve of 4 in 1200: at four, the last fold from the right until c0 at four and eleven folded fit (317 + 11 x 68
        // + 66 = 1131; two at four are 1380). 0.29.0 (D634): folded 68. Was nine folded, three at one knob
        cells = cellsOf({ 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4 });
        fits = fx::fit(cells, inOrder(12, true), 1200.0f);
        int slim = 0;
        for (std::size_t i = 0; i < fits.size(); ++i)
        {
            slim += fits[i].slim ? 1 : 0;
            expect(fits[i].slim == (i >= 1), "twelve: c" + juce::String(static_cast<int>(i)) + " " + fx::word(fits[i]));
            expect(fits[i].slim || fits[i].knobs == 4, "the first at four knobs");
            expect(fits[i].tab == ! fits[i].slim, "twelve: c" + juce::String(static_cast<int>(i)) + " its side column when normal, its 21 not added when folded");
        }
        expectEquals(slim, 11, "eleven folded");
        expect(fx::widthOf(fits) <= 1200.0f, "within: " + juce::String(fx::widthOf(fits)));
        // three of 10 in 870: three at four are 963, so c2 folds (714); then 5 and 5 (822; a sixth is 876)
        cells = cellsOf({ 10, 10, 10 });
        fits = fx::fit(cells, inOrder(3, false), 870.0f);
        expect(fits[0].knobs == 5 && ! fits[0].slim && fits[1].knobs == 5 && ! fits[1].slim && fits[2].slim,
               "three of 10: " + fx::word(fits[0]) + ", " + fx::word(fits[1]) + ", " + fx::word(fits[2]));
        // the growing goes a knob at a time from the left: two of 10 in 700 are 5 and 4 (694; 5 and 5 are 748)
        cells = cellsOf({ 10, 10 });
        fits = fx::fit(cells, inOrder(2, false), 700.0f);
        expect(fits[0].knobs == 5 && fits[1].knobs == 4, "two of 10 in 700: " + fx::word(fits[0]) + ", " + fx::word(fits[1]));
        // The hold: sizes kept; while the row is over, the cards other than the newest (the last in the order) step down,
        // touched longest ago first: a wide card back to four, then a card at four folds.
        // Three of 8 at 8, 4 and 4, c0 touched last: 533 + 2 x 317 + 12 = 1179 in 870; nothing wide but c0, so c1 folds
        // (930), then c2 (681); c0 keeps its 8
        cells = cellsOf({ 8, 8, 8 });
        cells[0].startKnobs = 8;
        cells[1].startKnobs = cells[2].startKnobs = 4;
        fits = fx::hold(cells, { 1, 2, 0 }, 870.0f);
        expect(fits[0].knobs == 8 && ! fits[0].slim && fits[1].slim && fits[2].slim, "hold: " + fx::word(fits[0]) + ", " + fx::word(fits[1]) + ", " + fx::word(fits[2]));
        expect(fx::fit(cells, { 1, 2, 0 }, 870.0f) == fits, "fit holds a row whose cards have sizes");
        // at 8, 8 and 4, c2 touched last: the wide ones step back to four first, the oldest first (c0: 1179, c1: 963),
        // then the oldest folds (714)
        cells[1].startKnobs = 8;
        fits = fx::hold(cells, { 0, 1, 2 }, 870.0f);
        expect(fits[0].slim && fits[1].knobs == 4 && ! fits[1].slim && fits[2].knobs == 4 && ! fits[2].slim,
               "wide back to four first: " + fx::word(fits[0]) + ", " + fx::word(fits[1]) + ", " + fx::word(fits[2]));
        expect(fx::widthOf(fits) <= 870.0f, "within: " + juce::String(fx::widthOf(fits)));
        // a kept card (the hold's last pass) gives way only when the others cannot: c0 kept at 8, so c1 steps back to four
        // and folds (930), c2 is the newest; then c0 back to four (714)
        cells[0].kept = true;
        fits = fx::hold(cells, { 0, 1, 2 }, 870.0f);
        expect(fits[0].knobs == 4 && ! fits[0].slim && fits[1].slim && fits[2].knobs == 4 && ! fits[2].slim,
               "kept last: " + fx::word(fits[0]) + ", " + fx::word(fits[1]) + ", " + fx::word(fits[2]));
        // a card folded by hand stays so, though there is room; the other at its four
        cells = cellsOf({ 6, 6 });
        cells[0].startSlim = true;
        fits = fx::fit(cells, inOrder(2, false), 1104.0f);
        expect(fits[0].slim && ! fits[1].slim && fits[1].knobs == 4 && fits[1].tab, "by hand: folded though there is room; the other at four");
        // nothing else can give way: the newest itself narrows a knob at a time (8 is 533 in 400: 5 is 371)
        cells = cellsOf({ 8 });
        cells[0].startKnobs = 8;
        fits = fx::hold(cells, { 0 }, 400.0f);
        expect(fits[0].knobs == 5 && ! fits[0].slim, "the newest narrows: " + fx::word(fits[0]));
        expect(fx::widthOf(Fit { 3, false }) == 242.0f && fx::widthOf(Fit { 1, true }) == 68.0f, "80 + 54 a knob (WP40), folded 68 (0.29.0; was 58)");
        // 0.11.0 (WP34): the side column adds 14 (WP39: on every card not folded); a folded card's 68 has none (0.29.0)
        expect(fx::widthOf(Fit { 3, false, true }) == 263.0f && fx::widthOf(Fit { 1, true, true }) == 68.0f, "80 + 54 a knob + 21 for the side column (WP40)");
        expectEquals(fx::word(Fit { 1, true, false }), juce::String("folded"), "the rule's word for a folded card (was \"very narrow\")");
        expectEquals(fx::word(Fit { 3, false, true }), juce::String("3 knobs"));
    }

    /** The lane's cards as they show: each card 84 + 54 a knob + 14 for its side column (WP36; WP39: the 14 on every
        normal card, before only on one hiding settings, 0.11.0, WP34) or 68 folded (0.29.0; was 58), inside 40 to 1260, 8 apart and on no
        other. */
    void checkLane(SynthAudioProcessor& synth, PanelEditor& panel, const juce::String& what)
    {
        auto& board = panel.board();
        auto& map = board.map();
        // 0.12.0 (WP38, Q7 B): five or six folded master cards do not fit at 58 in the master's 314: they share what is
        // left after the gaps, the "+" (with five) and any normal card, floored (46 with five, 45 with six). 0.29.0
        // (D634): folded is 68, so five or six share it at 54 or 49
        int masters = 0;
        for (int i = 6; i < 12; ++i)
            if (auto* c = map.find(nameOf("F" + juce::String(i - 5))); c != nullptr && shownWithin(c, &board))
                ++masters;
        const bool halves = masters > 4; // 0.31.0 (D641): Fx and Master fx each half the row from five master effects on
        const auto masterSlimWidth = [&]
        {
            if (halves)
                return 68; // six of 68 fit in a half
            int count = 0, slims = 0, others = 0;
            for (int i = 6; i < 12; ++i)
            {
                const auto code = "F" + juce::String(i - 5);
                auto* c = map.find(nameOf(code));
                if (c == nullptr || ! shownWithin(c, &board))
                    continue;
                ++count;
                if (isFolded(sizeOf(map, code)))
                    ++slims;
                else
                    others += board.getLocalArea(c, c->getLocalBounds()).getWidth();
            }
            // 0.14.0 (WP40): the master's 324, 6 apart, its "+" 22 (176 alone)
            const int room = 324 - (count < 6 ? 6 + (count > 0 ? 22 : 176) : 0) - 6 * juce::jmax(0, count - 1);
            return slims > 0 ? juce::jmin(68, (room - others) / slims) : 68; // 0.29.0: folded 68 (was 58)
        }();
        juce::Array<juce::Rectangle<int>> placed;
        for (int i = 0; i < 12; ++i)
        {
            const auto code = (i < 6 ? "I" : "F") + juce::String(i % 6 + 1);
            auto* c = map.find(nameOf(code));
            if (c == nullptr || ! shownWithin(c, &board))
                continue;
            const auto at = board.getLocalArea(c, c->getLocalBounds());
            const int w = at.getWidth();
            // read_screen's "(normal, 2 knobs, 4 hidden)": the knobs it shows, and whether it hides any (for the words)
            const auto size = sizeOf(map, code);
            const bool hides = valueOf(map, nameOf(code)).upToFirstOccurrenceOf("):", false, false).contains(" hidden");
            const int knobs = knobsOf(map, code);
            if (isFolded(size))
                expectEquals(w, i < 6 ? 68 : masterSlimWidth, what + ": " + code + " " + size);
            else // WP39: the side column's 14 whether it hides settings or not
                expectEquals(w, 80 + 54 * knobs + 21, what + ": " + code + " " + size + (hides ? ", hiding settings," : ", showing all,") + " wide");
            // 0.14.0 (WP40): each in its own lane, the layer's 44 to 892, the master's 934 to 1258; 0.25.0 (D604): 48 to
            // 888 and 930 to 1254
            // 0.31.0: in halves the layer's 48 to 630 and the master's 672 to 1254
            expect(at.getX() >= (i < 6 ? 48 : (halves ? 672 : 930)) && at.getRight() <= (i < 6 ? (halves ? 630 : 888) : 1254), what + ": " + code + " in its lane: " + at.toString());
            for (const auto& other : placed)
                expect(! other.expanded(5, 0).intersects(at), what + ": " + code + " 6 from the next");
            placed.add(at);
        }
        juce::ignoreUnused(synth);
    }

    void pageRowsInThePanel(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& rack = panel.board().rack();
        std::map<juce::String, juce::String> saidOf;
        for (const auto& row : pageRows())
        {
            build(synth, panel, row);
            juce::StringArray said;
            // 0.12.0 (WP38, Q7 B): the layer's lane (0) and the master's (1) each laid out on its own. 0.32.0 (D647): as a
            // load lays them out; in halves (D641) the layer's ends at 630
            const auto laneOf = [](const char* code) { return juce::String(code).startsWith("F") ? 1 : 0; };
            std::vector<coolsynth::panel::CardView> views;
            for (int i = 0; i < 12; ++i)
                views.push_back(rack.viewOf(2, i));
            const bool halves = coolsynth::panel::Rack::effectsInHalves(views);
            const int laneEnd[2] { halves ? 630 : 888, 1254 }; // 0.25.0 (D604; WP40's 892 and 1258)
            for (const auto& [code, type] : row.filled)
            {
                bool slim = false;
                for (const auto* s : row.slim)
                    slim = slim || juce::String(code) == s;
                const auto size = sizeOf(map, code);
                const int lane = laneOf(code);
                const int at = (lane == 0 ? 0 : 6) + juce::String(code).getTrailingIntValue() - 1;
                const int places = coolsynth::panel::Rack::placesOf(views[static_cast<std::size_t>(at)]);
                // 0.32.0 (D647): the lane's first filled card may stand at fewer than four knobs (it drops a knob at a time
                // before it folds); any other card open is at four (or all it has) or more
                bool first = true;
                for (const auto& [other, otherType] : row.filled)
                {
                    juce::ignoreUnused(otherType);
                    if (juce::String(other) == code)
                        break;
                    first = first && laneOf(other) != lane;
                }
                const int least = first ? 1 : juce::jmin(4, places);
                if (slim) // folded by the load ("folded": its size stored as the row was placed)
                    expect(isFolded(size), juce::String(row.name) + ": " + code + " " + type + " " + size);
                else
                    // at its least or more, never past its places; a card still hiding settings took every knob the lane
                    // had room for (no 54 left)
                    expect(knobsOf(map, code) >= least && knobsOf(map, code) <= places
                               && (knobsOf(map, code) == places || rowRight(map, panel.board(), lane) > laneEnd[lane] - 54),
                           juce::String(row.name) + ": " + code + " " + type + " " + size + " of " + juce::String(places) + " places");
                said.add(juce::String(code) + " " + size);
            }
            // the order of touching and Keep this size play no part in a load: five and five-kept, twelve and
            // twelve-kept the same
            const juce::String name(row.name);
            saidOf[name] = said.joinIntoString(", ");
            if (name.endsWith("-kept"))
                expectEquals(saidOf[name], saidOf[name.upToLastOccurrenceOf("-kept", false, false)], name + ": as without the kept card");
            checkLane(synth, panel, row.name);
            const int right = rowRight(map, panel.board(), 0), masterRight = rowRight(map, panel.board(), 1);
            expect(right <= 888, juce::String(row.name) + ": the layer's lane ends at " + juce::String(right));
            expect(masterRight <= 1254, juce::String(row.name) + ": the master's lane ends at " + juce::String(masterRight));
            logMessage(juce::String(row.name) + ": " + said.joinIntoString(", ") + "; the lanes end at " + juce::String(right) + " of 888 and "
                       + juce::String(masterRight) + " of 1254");
        }
    }

    void everyCount(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& model = synth.getInterfaceModel();
        auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(model.slotsOf(3, 0)[0].typeId));
        expect(choice != nullptr);
        if (choice == nullptr)
            return;
        const int types = choice->choices.size() - 1; // Off first
        int widest = 0, widestMaster = 0;
        for (int shift = 0; shift < types; ++shift)
            for (int filled = 0; filled <= 12; ++filled)
            {
                for (int i = 0; i < 12; ++i)
                    model.setSlotType(0, 3, i, i < filled ? 1 + (i + shift) % types : 0);
                synth.getViewState().cardSizes.clear();
                synth.getViewState().pinnedCards.clear();
                panel.frameNow();
                // 0.12.0 (WP38, Q7 B): each lane within its own room: the layer's to 910, the master's to 1260
                const int right = rowRight(panel.board().map(), panel.board(), 0), masterRight = rowRight(panel.board().map(), panel.board(), 1);
                widest = juce::jmax(widest, right);
                widestMaster = juce::jmax(widestMaster, masterRight);
                expect(right <= 888, juce::String(filled) + " filled from type " + juce::String(shift + 1) + ": the layer's lane ends at " + juce::String(right));
                expect(masterRight <= 1254, juce::String(filled) + " filled from type " + juce::String(shift + 1) + ": the master's lane ends at " + juce::String(masterRight));
            }
        logMessage("every count of every type: the layer's lane's farthest right " + juce::String(widest) + " of 888, the master's " + juce::String(widestMaster) + " of 1254");
    }

    void everyType(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& model = synth.getInterfaceModel();
        auto& view = synth.getViewState();
        auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(model.slotsOf(3, 0)[0].typeId));
        if (choice == nullptr)
            return;
        for (int t = 1; t < choice->choices.size(); ++t)
        {
            for (int i = 0; i < 12; ++i)
                model.setSlotType(0, 3, i, i == 6 ? t : 0);
            panel.frameNow();
            view.cardSizes["M.F1"] = 2; // folded by hand
            panel.board().rack().row(2).lookAgain();
            panel.frameNow();
            const auto type = choice->choices[t];
            expectEquals(sizeOf(map, "F1"), juce::String("folded"), type);
            auto* card = map.find("card.M.F1");
            if (card == nullptr)
                continue;
            const auto box = card->getLocalBounds();
            expectEquals(box.getWidth(), 68, type + ": 68 wide (0.29.0, D634; was 58)");
            expectEquals(box.getHeight(), 97, type + ": 97 high, as a normal card (D406, WP40)");
            // 0.29.0 (D634): the name on the head line, cut at the plate's right edge (was upright under the power dot)
            juce::Array<juce::Rectangle<int>> parts;
            // WP39 (D545): no small knobs (they were 18 across, from x 30), none named
            for (int k = 1; k <= 4; ++k)
                expect(map.find("card.M.F1.knob." + juce::String(k)) == nullptr, type + ": no knob " + juce::String(k) + " on a folded card");
            // 0.29.0 (D634): no side column on a folded card; the button under its picture reads "Open ›" and opens it to
            // its normal size (was the strip's "›" at its right edge, and no Fold)
            expect(! shownWithin(map.find("card.M.F1.grow"), card), type + ": no strip on a folded card");
            if (auto* open = map.find("card.M.F1.fold"))
            {
                const auto at = card->getLocalArea(open, open->getLocalBounds());
                expect(shownWithin(open, card) && box.contains(at), type + ": its Open in its card: " + at.toString());
                expect(at.getY() >= 70 && at.getX() >= 4 && at.getRight() <= box.getRight() - 4, type + ": its Open under the picture: " + at.toString());
                parts.add(at);
            }
            else
                expect(false, type + ": card.M.F1.fold");
            expect(map.find("card.M.F1.open") == map.find("card.M.F1.fold") && map.find("card.M.F1.shrink") == map.find("card.M.F1.fold"), type + ": .open and .shrink answer as it");
            expect(valueOf(map, "card.M.F1.fold").contains("button, Open: folded (a click opens the card to its normal size)"), valueOf(map, "card.M.F1.fold"));
            expect(map.find("card.M.F1.pin") == nullptr, type + ": no pin (WP29: Keep this size in the head's menu)");
            if (auto* lamp = map.find("card.M.F1.lamp"))
            {
                const auto at = card->getLocalArea(lamp, lamp->getLocalBounds());
                expect(lamp->isVisible() && box.contains(at), type + ": the power dot in its card");
                expect(at.getBottom() <= 26, type + ": the power dot at the top");
                for (const auto& other : parts)
                    expect(! other.intersects(at), type + ": the power dot on another part");
            }
            else
                expect(false, type + ": its power dot");
        }
        view.cardSizes.clear();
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
        // every name inside its section, with the lane crowded
        build(synth, panel, pageRows()[6]);
        int checked = 0;
        for (const auto& e : map.all())
        {
            if (! e.name.startsWith("card.") || ! shownWithin(e.component, &panel.board()))
                continue;
            const coolsynth::panel::Section* section = nullptr;
            for (auto* at = e.component; at != nullptr && section == nullptr; at = at->getParentComponent())
                section = dynamic_cast<const coolsynth::panel::Section*>(at);
            if (section == nullptr)
                continue;
            const auto area = panel.board().getLocalArea(e.component, e.component->getLocalBounds());
            expect(! area.isEmpty() && section->getBounds().contains(area), e.name + " " + area.toString() + " inside " + section->getBounds().toString());
            ++checked;
        }
        logMessage("twelve filled, four kept: " + juce::String(checked) + " card names checked");
    }

    void touches(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& view = synth.getViewState();
        auto& state = synth.getValueTreeState();
        auto& board = panel.board();
        // ten (0.31.0, as byHand): the setting changed from outside is the layer's Flanger (I4), folded as loaded
        // (0.32.0, D647)
        build(synth, panel, tenRow());
        board.setShowingForTesting(true);
        double now = 200.0;
        const auto frame = [&] { now += 1.0 / 60.0; board.frame(now); };
        frame();
        expect(isFolded(sizeOf(map, "I4")), "Flanger folded as loaded: " + sizeOf(map, "I4"));
        expectEquals(knobsOf(map, "I1"), 2, "Drive at its two: " + sizeOf(map, "I1"));
        // a setting changed from outside (a controller, the host): its card is touched. 0.32.0 (D647): a touch changes no
        // size; only the player's clicks do (was: the card unfolded and the card touched longest ago gave way)
        const auto sizesBefore = view.cardSizes;
        auto* flanger = state.getParameter("pA.i4.p1"); // 0.12.0 (WP38): Flanger's first setting (was Stutter's, f6.p1)
        flanger->setValueNotifyingHost(flanger->getValue() < 0.5f ? 0.8f : 0.2f);
        frame();
        expectEquals(view.touchedCards[0], juce::String("A.I4"), "touched by a setting changed from outside");
        expect(view.cardSizes == sizesBefore, "no size changed by the touch");
        expect(isFolded(sizeOf(map, "I4")), "Flanger still folded: " + sizeOf(map, "I4"));
        expectEquals(knobsOf(map, "I1"), 2, "Drive as it was: " + sizeOf(map, "I1"));
        // a routing moves no setting: an effect route from GLFO 1 on Delay's first setting, played, touches nothing
        {
            namespace pv = coolsynth::parameters::v3;
            const auto setChoice = [&](const juce::String& id, const juce::String& choice)
            {
                auto* c = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(id));
                expect(c != nullptr && c->choices.contains(choice), id + " " + choice);
                if (c != nullptr)
                    c->setValueNotifyingHost(c->convertTo0to1(static_cast<float>(c->choices.indexOf(choice))));
            };
            setChoice(pv::effectRouteParameterId(pv::Part::a, 1, "src"), "Layer LFO 1"); // 0.31.0: the panel's words
            setChoice(pv::effectRouteParameterId(pv::Part::a, 1, "dst"), "Master Effect 1 Param 1");
            state.getParameter(pv::effectRouteParameterId(pv::Part::a, 1, "amount"))->setValueNotifyingHost(1.0f);
            frame();
            const auto before = view.touchedCards;
            synth.prepareToPlay(48000.0, 256);
            juce::AudioBuffer<float> buffer(2, 256);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
            for (int i = 0; i < 200; ++i)
            {
                buffer.clear();
                synth.processBlock(buffer, midi);
                midi.clear();
                if (i % 20 == 0)
                    frame();
            }
            synth.releaseResources();
            frame();
            expect(view.touchedCards == before, "an effect route playing touches nothing: " + view.touchedCards.joinIntoString(" "));
            expect(isFolded(sizeOf(map, "I4")), "Flanger still folded"); // 0.32.0: was "still normal", unfolded by the touch
        }
        // the same card again: the lane is not laid out again (only when the outcome changes)
        auto& repaints = board.repaints();
        repaints.forget();
        flanger->setValueNotifyingHost(flanger->getValue() < 0.5f ? 0.8f : 0.2f);
        frame();
        for (auto* c : repaints.since())
            expect(c != static_cast<juce::Component*>(&board.rack().row(2)), "the lane not made anew for a card already touched last");
        // a sound loaded is no touch: every size dropped and every row laid out afresh (0.32.0, D647). G1 folded by hand
        // and Reverb (F2) given a size before the load: after it G1 is laid out as loaded, not folded; in the master's
        // 296 Reverb, the last, folds and Delay, the first card, stays open at fewer knobs than four (two at four are
        // over; it drops a knob at a time and folds only if one knob does not fit); the row holds that layout (its sizes
        // stored, 100 + Delay's knobs and 2, so the next click holds them)
        view.cardSizes["A.G1"] = 2;
        board.rack().row(0).lookAgain();
        frame();
        expect(valueOf(map, "card.A.G1").contains("(folded"), "G1 folded by hand before the load: " + valueOf(map, "card.A.G1"));
        view.cardSizes["M.F2"] = 104;
        synth.setCurrentProgram(presetNumber("Supersaw")); // Delay and Reverb in F1 and F2
        frame();
        frame();
        expect(! valueOf(map, "card.A.G1").contains("(folded"), "G1 laid out afresh by the load: " + valueOf(map, "card.A.G1"));
        const int delayKnobs = knobsOf(map, "F1");
        expect(delayKnobs >= 1 && delayKnobs < 4 && isFolded(sizeOf(map, "F2")), "Delay " + sizeOf(map, "F1") + ", Reverb " + sizeOf(map, "F2"));
        expect(view.cardSizes.count("M.F1") == 1 && view.cardSizes["M.F1"] == 100 + delayKnobs && view.cardSizes.count("M.F2") == 1 && view.cardSizes["M.F2"] == 2,
               "the load's layout held: Delay " + sizeOf(map, "F1") + ", Reverb " + sizeOf(map, "F2"));
        expect(view.touchedCards.isEmpty(), "the load touched nothing and dropped the touches before it: " + view.touchedCards.joinIntoString(" "));
        board.setShowingForTesting(false);
    }

    void unfoldedEffect(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& map = panel.board().map();
        auto& rack = panel.board().rack();
        auto& board = panel.board();
        // Delay alone in the master's lane. 0.32.0 (D647): a card at four is 317, wider than the 296 the lane leaves beside
        // its "+"; the first card of a lane never folds while it fits at fewer knobs, so as loaded it drops to three (263):
        // six settings, three hidden (it folded as loaded before that rule; Open then gave it the same three)
        const PageRow delayAlone { "Delay alone", { { "F1", "Delay" } }, { "F1" }, {}, {} };
        build(synth, panel, delayAlone);
        auto* card = map.find("card.M.F1");
        expect(card != nullptr && ! isFolded(sizeOf(map, "F1")), "Delay open as loaded: " + sizeOf(map, "F1"));
        if (card == nullptr)
            return;
        if (isFolded(sizeOf(map, "F1"))) // only a folded card is opened by its Open (on a normal card it is Fold)
        {
            expect(panel.clickForMcp("card.M.F1.open").startsWith("Clicked"));
            panel.frameNow();
        }
        const int n = knobsOf(map, "F1");
        expectEquals(n, 3, "Delay opened, narrowed to fit: " + sizeOf(map, "F1"));
        // the bigger arrow (card.M.F1.grow; ".more" and ".arrow" answer as it); not dimmed, as Delay hides some
        auto* more = map.find("card.M.F1.grow");
        expect(more != nullptr && more->isVisible(), "Delay's bigger arrow");
        expect(more == map.find("card.M.F1.more") && more == map.find("card.M.F1.arrow"), "card.M.F1.more and card.M.F1.arrow are card.M.F1.grow");
        expect(valueOf(map, "card.M.F1.grow").contains("the bigger arrow: normal, "), "not dimmed: " + valueOf(map, "card.M.F1.grow"));
        if (more == nullptr || ! more->isVisible())
            return;
        // its places: the knobs it shows and "N hidden" in read_screen's "(normal, 3 knobs, 3 hidden)"
        const auto head = valueOf(map, "card.M.F1").upToFirstOccurrenceOf("):", false, false);
        const int hidden = head.contains(" hidden") ? head.upToFirstOccurrenceOf(" hidden", false, false).fromLastOccurrenceOf(", ", false, false).getIntValue() : 0;
        const int places = n + hidden;
        expectEquals(places, 6, "Delay's six settings: " + head);
        const auto cardArea = board.getLocalArea(card, card->getLocalBounds());
        // 0.32.0 (D647): the › widens where the row has room; the master's lane has none (six knobs are 425), so the card
        // keeps its three and its full view opens
        expect(panel.clickForMcp("card.M.F1.more").startsWith("Clicked"));
        panel.frameNow();
        auto& unfolded = rack.unfolded();
        expect(unfolded.isVisible() && unfolded.source() != nullptr, "its full view open");
        // every setting in it: switches and stepped choices in its head line, knobs below in rows of at most 12, balanced
        // (0.32.0; 0.25.0 had 13, the picture's room taken since); 142 high for a row, 208 for two; at least 80 + 54 a
        // knob + the picture's 66 + 12 wide; from its card's x, moved left to end by 1254; at its card's top or raised
        // to fit the rows
        const int knobs = static_cast<int>(unfolded.knobs().size());
        const auto headWords = unfolded.headWords();
        expectEquals(knobs + headWords.size(), places, "Delay's six: " + juce::String(knobs) + " knobs and its head's " + headWords.joinIntoString(", "));
        const int rows = (knobs + 11) / 12;
        const int across = (knobs + rows - 1) / rows;
        expectEquals(unfolded.rowsNow(), rows, "rows of at most 12");
        expectEquals(unfolded.knobsAcrossNow(), across, "balanced");
        expectEquals(juce::roundToInt(unfolded.cardHeight()), rows == 1 ? 142 : 208, "its height: " + juce::String(rows) + " rows");
        expect(unfolded.getWidth() >= 80 + 54 * across + 66 + 12, "its width: " + juce::String(unfolded.getWidth()) + ", " + juce::String(across) + " across");
        expectEquals(unfolded.getX(), juce::jmax(48, juce::jmin(cardArea.getX(), 1254 - unfolded.getWidth())), "from its card's x, within the lane (48 to 1254)");
        expect(unfolded.getY() <= cardArea.getY(), "at its card's top or raised: " + juce::String(unfolded.getY()) + ", the card's " + juce::String(cardArea.getY()));
        expect(sizeOf(map, "F1") == "all settings", sizeOf(map, "F1")); // WP39: was "opened"
        expect(valueOf(map, "card.M.F1.opened").startsWith("full view, "), valueOf(map, "card.M.F1.opened"));
        expect(valueOf(map, "card.M.F1.opened").contains(juce::String(across) + " across, " + juce::String(rows) + (rows == 1 ? " row" : " rows")),
               valueOf(map, "card.M.F1.opened"));
        // every knob card.M.F1.opened.knob.N, which the card's own name card.M.F1.knob.N leads to while open; the first
        // ring level with the picture's top, under the head line (104.75 + 66, 36.3 + 27)
        for (int k = 1; k <= knobs; ++k)
        {
            auto* knob = dynamic_cast<Knob*>(map.find("card.M.F1.opened.knob." + juce::String(k)));
            expect(knob != nullptr && knob->isVisible(), "card.M.F1.opened.knob." + juce::String(k));
            if (knob == nullptr)
                continue;
            expect(map.find("card.M.F1.knob." + juce::String(k)) == knob, "card.M.F1.knob." + juce::String(k) + " leads to the full view's");
            expect(knob->getParentComponent() == &unfolded, "knob " + juce::String(k) + " the full view's");
            const auto c = unfolded.getLocalPoint(knob, knob->centre());
            const int column = (k - 1) % across, line = (k - 1) / across;
            expectWithinAbsoluteError(c.x, 170.75f + 54.0f * static_cast<float>(column), 0.51f, "knob " + juce::String(k) + " across");
            expectWithinAbsoluteError(c.y, 63.3f + 76.0f * static_cast<float>(line) + (line > 0 ? 8.0f : 0.0f), 0.51f, "knob " + juce::String(k) + " down");
        }
        expect(map.find("card.M.F1.opened.knob." + juce::String(knobs + 1)) == nullptr, "no knob past its knobs");
        for (const auto& words : headWords)
        {
            const auto name = words.upToFirstOccurrenceOf(":", false, false).removeCharacters(" ");
            expect(map.find("card.M.F1.opened.head." + name) != nullptr, "its head's " + words + ": card.M.F1.opened.head." + name);
        }
        // its × (card.M.F1.opened.close) closes it; ".opened.shrink", ".opened.grow" and ".opened.arrow" answer as it
        // (0.25.0's "‹" went)
        for (const char* alias : { "card.M.F1.opened.shrink", "card.M.F1.opened.grow", "card.M.F1.opened.arrow" })
            expect(map.find(alias) != nullptr && map.find(alias) == map.find("card.M.F1.opened.close"), juce::String(alias) + " answers as ×");
        expect(valueOf(map, "card.M.F1.opened.close").contains("closes the full view"), valueOf(map, "card.M.F1.opened.close"));
        expect(panel.clickForMcp("card.M.F1.opened.close").startsWith("Clicked"));
        panel.frameNow();
        expect(unfolded.source() == nullptr, "closed");
        expect(map.find("card.M.F1.opened") == nullptr, "its name gone");
        if (auto* knob = map.find("card.M.F1.knob.1"))
            expect(knob->getParentComponent() == card, "closed: the card's own knob again");
        else
            expect(false, "closed: card.M.F1.knob.1");
    }

    void frameTimes(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& state = synth.getValueTreeState();
        build(synth, panel, tenRow()); // ten effects (0.31.0: twelve lay out in halves; ten keep the layer's lane as it was)
        board.setShowingForTesting(true);
        double now = 300.0;
        std::vector<coolsynth::panel::Section*> parts { &board.editor(), &rack.row(0), &rack.row(1), &rack.row(2) };
        const auto editorArea = board.editor().getBounds().withTop(board.editor().getY() - board.editor().getY() % 4); // on a whole pixel at 175 %
        // what a frame costs: the frame's bookkeeping (touches read, the lane laid out again when its sizes change)
        // and the layer tab painted, the software renderer at 175 %
        const auto paintTab = [&]
        {
            juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(editorArea.getWidth()) * 1.75f),
                              juce::roundToInt(static_cast<float>(editorArea.getHeight()) * 1.75f), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            for (auto* s : parts)
            {
                juce::Graphics::ScopedSaveState keep(g);
                g.setOrigin(s->getPosition() - editorArea.getPosition());
                s->paintEntireComponent(g, false);
            }
        };
        paintTab(); // kept images made at this scale once
        // two effects automated in turn: Flanger's Rate and Drive's Amount, each change a touch. 0.12.0 (WP38, Q7 B): both
        // in the layer's lane (was Delay's Mix, f1.p3, and Drive's). 0.32.0 (D647): Flanger stays folded as loaded (a
        // touch unfolded it before)
        auto* a = state.getParameter("pA.i4.p1");
        auto* b = state.getParameter("pA.i1.p1");
        std::vector<double> frames, paints;
        for (int i = 0; i < 20; ++i)
        {
            auto* p = i % 2 == 0 ? a : b;
            p->setValueNotifyingHost(p->getValue() < 0.5f ? 0.6f : 0.4f);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            now += 1.0 / 60.0;
            board.frame(now);
            const double t1 = juce::Time::getMillisecondCounterHiRes();
            paintTab();
            const double t2 = juce::Time::getMillisecondCounterHiRes();
            frames.push_back(t1 - t0);
            paints.push_back(t2 - t1);
        }
        const auto median = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
        const auto most = [](const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()); };
        logMessage("two effects automated in turn, twelve filled (ms, software renderer at 175 %): the frame's bookkeeping median "
                   + juce::String(median(frames), 3) + ", most " + juce::String(most(frames), 3) + "; the layer tab painted, its effects lane laid out again "
                   + "each time (from the kept picture of each layout after the first two), median " + juce::String(median(paints), 2) + ", most " + juce::String(most(paints), 2));
        // the lane laid out again shows the pixels it shows made anew (WP08): its layout from its kept picture and made
        // anew, pixel for pixel. 0.32.0 (D647): a touch from outside changes no size, so the two settings turned in turn
        // leave one layout (was two, each touch unfolding its card, with three cards kept at one knob to leave one open
        // place; Keep this size went)
        auto& view = synth.getViewState();
        const auto sizesBefore = view.cardSizes;
        {
            auto& effects = rack.row(2);
            const auto picture = [&]
            {
                juce::Image image(juce::Image::ARGB, juce::roundToInt(static_cast<float>(effects.getWidth()) * 1.75f),
                                  juce::roundToInt(static_cast<float>(effects.getHeight()) * 1.75f), true, juce::SoftwareImageType());
                juce::Graphics g(image);
                g.addTransform(juce::AffineTransform::scale(1.75f));
                effects.paint(g);
                return image;
            };
            const auto differing = [](const juce::Image& x, const juce::Image& y)
            {
                if (x.getBounds() != y.getBounds())
                    return -1;
                const juce::Image::BitmapData bx(x, juce::Image::BitmapData::readOnly), by(y, juce::Image::BitmapData::readOnly);
                int n = 0;
                for (int yy = 0; yy < x.getHeight(); ++yy)
                    for (int xx = 0; xx < x.getWidth(); ++xx)
                        n += bx.getPixelColour(xx, yy) != by.getPixelColour(xx, yy) ? 1 : 0;
                return n;
            };
            const auto turn = [&](juce::RangedAudioParameter* p)
            {
                p->setValueNotifyingHost(p->getValue() < 0.5f ? 0.6f : 0.4f);
                now += 1.0 / 60.0;
                board.frame(now);
            };
            turn(a);
            const auto keptA = picture();
            effects.remake();
            const auto anewA = picture();
            turn(b);
            const auto anewB = picture(); // the cache was cleared: made anew
            turn(a);
            const auto keptA2 = picture(); // made anew above, kept since
            turn(b);
            const auto keptB = picture();
            expectEquals(differing(keptA, anewA), 0, "after Flanger's turn: kept and made anew, the pixels that differ");
            expectEquals(differing(keptA2, anewA), 0, "after Flanger's again, from its kept picture");
            expectEquals(differing(keptB, anewB), 0, "after Drive's again, from its kept picture");
            expect(view.cardSizes == sizesBefore, "a touch from outside changes no size (0.32.0, D647; was: the two layouts differ)");
            expect(effects.keptCount() <= 3, "at most three layouts kept: " + juce::String(effects.keptCount()));
        }
        view.pinnedCards.clear();
        view.cardSizes.clear();
        rack.row(2).lookAgain();
        now += 1.0 / 60.0;
        board.frame(now);
        // the same with nothing automated: a quiet frame and the tab from its kept images
        std::vector<double> quiet;
        for (int i = 0; i < 9; ++i)
        {
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            now += 1.0 / 60.0;
            board.frame(now);
            paintTab();
            quiet.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
        }
        logMessage("twelve filled, nothing changing: a frame and the tab painted from its kept images, median " + juce::String(median(quiet), 2) + " ms");
        // the effects lane alone made anew: twelve filled, and the page's two (a section made anew, budget 30, printed)
        auto& row = rack.row(2);
        const auto rowAnew = [&](juce::Graphics& g)
        {
            row.remake();
            row.paint(g);
        };
        const double twelveMs = medianOfNine(row.getWidth(), row.getHeight(), rowAnew);
        build(synth, panel, pageRows()[0]);
        const double twoMs = medianOfNine(row.getWidth(), row.getHeight(), rowAnew);
        logMessage("the effects lane made anew (ms, median of 9, software renderer at 175 %): twelve filled " + juce::String(twelveMs, 1)
                   + ", two filled " + juce::String(twoMs, 1) + " (a section made anew, budget 30, printed)");
        board.setShowingForTesting(false);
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

    /** How many pixels of `area` (in `c`'s own pixels) the board shows near `colour`: a lit lamp's middle is --lamp, a
        name in --text is that ink; a pale name (--dim) has none, its edges blending toward the plate, never into the ink. */
    static int pixelsLike(juce::Component& board, juce::Component& c, juce::Rectangle<int> area, juce::Colour colour)
    {
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto there = board.getLocalArea(&c, area).getIntersection(image.getBounds());
        const auto apart = [](int a, int b) { return a > b ? a - b : b - a; };
        int n = 0;
        for (int y = there.getY(); y < there.getBottom(); ++y)
            for (int x = there.getX(); x < there.getRight(); ++x)
            {
                const auto p = image.getPixelAt(x, y);
                if (apart(p.getRed(), colour.getRed()) + apart(p.getGreen(), colour.getGreen()) + apart(p.getBlue(), colour.getBlue()) <= 40)
                    ++n;
            }
        return n;
    }

    void runTest() override
    {
        beginTest("Which cards have a lamp to click: a filled slot's; not an empty slot, the Amp EG or the EG card");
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
        const auto& colours = rack.skin().colours;
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        if (! view.lidOpen) // 0.25.0 (D604): the Editor view, shown at first
            expect(panel->clickForMcp("lid").startsWith("Clicked"));
        panel->frameNow();
        for (const char* nameText : { "card.A.G1.lamp", "card.A.P2.lamp", "card.M.F1.lamp", "card.M.F2.lamp" })
            expect(map.find(nameText) != nullptr && shownWithin(map.find(nameText), &board), juce::String(nameText) + " shown");
        // 0.11.0 (WP34): the Amp EG and EG cards (no switch) in the place of the Amp and Notes cards
        for (const char* nameText : { "card.A.AMPEG.lamp", "card.A.EG.lamp", "card.A.G2.lamp" })
            expect(map.find(nameText) == nullptr, juce::String(nameText) + ": none (no switch, or an empty slot)");
        expect(map.find("card.A.NOTES") == nullptr, "no Notes card");
        for (const char* nameText : { "card.A.AMPEG", "card.A.EG" })
            if (auto* card = map.find(nameText))
            {
                // D446: no lamp drawn in the head either
                const int lampPixels = pixelsLike(board, *card, card->getLocalBounds().withHeight(26), colours.lampOn);
                expectEquals(lampPixels, 0, juce::String(nameText) + ": no lit lamp in its head");
            }
            else
                expect(false, juce::String(nameText) + " shown");

        // one card's power dot: on, a click off, its look, its words, undone; two clicks two undo steps. WP29: the dot
        // filled in the section's colour when on, hollow (its ring in the off ink) when off; the name in the section's
        // colour (Fresh), pale when off
        const auto lampOf = [&](const juce::String& card) { return map.find(card + ".lamp"); };
        // the card an opened card's name ("card.A.P2.opened", 0.11.0, WP34) belongs to
        const auto cardOf = [](const juce::String& card) { return card.endsWith(".opened") ? card.dropLastCharacters(7) : card; };
        const auto hueOf = [&](const juce::String& card)
        {
            using Kind = coolsynth::panel::mainKnobs::Kind;
            const auto code = cardOf(card).fromLastOccurrenceOf(".", false, false);
            return rack.sectionColour(code.startsWith("G") ? Kind::source : code.startsWith("P") ? Kind::filter : Kind::effect);
        };
        const auto lit = [&](const juce::String& card)
        {
            auto* spot = lampOf(card);
            return spot != nullptr && pixelsLike(board, *spot, spot->getLocalBounds(), hueOf(card)) > 0;
        };
        const auto unlit = [&](const juce::String& card)
        {
            auto* spot = lampOf(card);
            // 0.13.0 (D560): both looks draw the designer's dot, its ring in dotRing and no hue when off
            return spot != nullptr && pixelsLike(board, *spot, spot->getLocalBounds(), hueOf(card)) == 0
                   && pixelsLike(board, *spot, spot->getLocalBounds(), colours.labelTabs ? colours.dotRing : colours.offInk) > 0;
        };
        const auto nameInk = [&](const juce::String& card)
        {
            auto* type = map.find(card + ".type");
            return type == nullptr ? -1 : pixelsLike(board, *type, type->getLocalBounds(), hueOf(card));
        };
        // 0.13.0 (D560): a look with label tabs (both since then) writes the name in the ink
        const auto nameLit = [&](const juce::String& card)
        {
            auto* type = map.find(card + ".type");
            return type == nullptr ? -1 : pixelsLike(board, *type, type->getLocalBounds(), colours.labelTabs ? colours.ink : hueOf(card));
        };
        const auto oneCard = [&](const juce::String& card, const juce::String& id, const juce::String& where, const juce::String& size)
        {
            auto* on = state.getParameter(id);
            auto* spot = lampOf(card);
            expect(on != nullptr && spot != nullptr, size + ": " + card + "'s lamp and " + id);
            if (on == nullptr || spot == nullptr)
                return;
            expect(on->getValue() >= 0.5f, size + ": " + id + " on as the sound loads");
            expect(lit(card), size + ": " + card + "'s lamp lit");
            expect(nameLit(card) > 0 || size == "folded", size + ": its name in its section's colour (with label tabs: the ink)"); // a folded card's name is in the ink
            expectEquals(spot->getHelpText(), where + ": on" + dot + "click: off", size + ": the hint line, on");
            expect(valueOf(map, card + ".lamp").startsWith("lamp, on"), valueOf(map, card + ".lamp"));
            expect(panel->clickForMcp(card + ".lamp").startsWith("Clicked"), size + ": " + card + ".lamp clicked");
            panel->frameNow();
            expect(on->getValue() < 0.5f, size + ": a click switches " + id + " off");
            expect(unlit(card), size + ": the lamp unlit");
            if (size != "folded")
                expectEquals(nameInk(card), 0, size + ": the name pale (the off ink), none of it in its section's colour");
            expectEquals(lampOf(card)->getHelpText(), where + ": off" + dot + "click: on", size + ": the hint line, off");
            expect(valueOf(map, card + ".lamp").startsWith("lamp, off"), valueOf(map, card + ".lamp"));
            expect(valueOf(map, cardOf(card)).contains(", off)"), size + ": the card says it is off: " + valueOf(map, cardOf(card)));
            expect(! lampOf(card)->getHelpText().containsIgnoreCase("bypass"), "never \"bypass\" (WP11)");
            expect(synth->undo(), size + ": one undo step");
            panel->frameNow();
            expect(on->getValue() >= 0.5f, size + ": undone, on again");
            expect(lit(card), size + ": lit again");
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

        beginTest("A normal card's lamp: a source, a filter and a master effect");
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

        // the name of a folded card: 0.29.0 (D634) on the head line after the power dot (8 + 12 + 6 = 26 in), 26 high, cut
        // at the plate's right edge (was upright under the power dot, 9 to 21 across)
        const juce::Rectangle<int> vname { 26, 0, 42, 26 };
        beginTest("A folded effect card's lamp; its name pale (WP39: was very narrow)");
        view.cardSizes["M.F1"] = 2;
        rack.row(2).lookAgain();
        panel->frameNow();
        expect(valueOf(map, "card.M.F1").contains("(folded"), valueOf(map, "card.M.F1"));
        if (auto* card = map.find("card.M.F1"))
        {
            expect(pixelsLike(board, *card, vname, colours.ink) > 0, "folded: the name in the lettering's ink");
            oneCard("card.M.F1", "f1.on", "Master" + dot + "Delay", "folded");
            expect(panel->clickForMcp("card.M.F1.lamp").startsWith("Clicked"));
            panel->frameNow();
            expectEquals(pixelsLike(board, *card, vname, colours.ink), 0, "folded, off: the name pale");
            expect(synth->undo());
            panel->frameNow();
        }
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
        if (auto* card = map.find("card.A.G1"))
        {
            auto* lamp = map.find("card.A.G1.lamp");
            expect(shownWithin(lamp, &board), "folded: its lamp shown");
            if (lamp != nullptr)
            {
                const auto at = card->getLocalArea(lamp, lamp->getLocalBounds());
                expect(at.getBottom() <= 26 && at.getRight() <= 26, "folded: the power dot at the top left: " + at.toString());
            }
            expect(pixelsLike(board, *card, vname, colours.ink) > 0, "folded: the name in the lettering's ink");
            oneCard("card.A.G1", "pA.g1.on", "A" + dot + "VA", "folded");
            expect(panel->clickForMcp("card.A.G1.lamp").startsWith("Clicked"));
            panel->frameNow();
            expectEquals(pixelsLike(board, *card, vname, colours.ink), 0, "folded, off: the name pale");
            expect(synth->undo());
            panel->frameNow();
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
        expect(lit("card.A.G1"), "closed: lit");

        expect(panel->clickForMcp("lid").startsWith("Clicked"));
        editor.reset();
    }
};

static PanelLampTests panelLampTests;
