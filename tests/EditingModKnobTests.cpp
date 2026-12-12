// The editing review's bundle 4 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md): modulation on the knob.
// E12, a press takes a ring only on its drawn arc; E13, the knob's menu lists its modulations with Remove and Remove all,
// a ring's double-click removes it; E14, a chip, the modulator row or a macro's name outlines the knobs it moves. With
// them two polish points: a drop near the top goes down instead of being cut, and the box's RESET says it resets the
// value, with REMOVE ALL beside it. Group "Interface". The processors and the editor live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Drag.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define MODKNOB_TEST_APART __declspec(noinline)
#else
 #define MODKNOB_TEST_APART
#endif

namespace
{
    namespace sv3 = coolsynth::synth::v3;
    using coolsynth::controls::Knob;
    using coolsynth::ui::RoutingRow;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    int src(sv3::ModSource s) { return static_cast<int>(s); }

    juce::MouseEvent mouseOn(Knob& k, juce::Point<float> p, juce::Point<float> down, bool dragged, juce::ModifierKeys mods = {}, int clicks = 1)
    {
        auto mouse = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(mouse, p, mods.withFlags(dragged ? juce::ModifierKeys::leftButtonModifier : 0), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &k, &k, now, down,
                                now, clicks, dragged);
    }

    /** A point `radius` from the knob's middle at `degrees` (0 at the top, clockwise), in its own pixels. */
    juce::Point<float> at(const Knob& k, float radius, float degrees)
    {
        const auto c = k.centre();
        const float a = juce::degreesToRadians(degrees);
        return { c.x + radius * std::sin(a), c.y - radius * std::cos(a) };
    }

    /** The degrees of a place on the knob's travel (0 to 1): 0 is 135 degrees left of the top. */
    float degreesOf(float travel) { return -135.0f + 270.0f * travel; }

    /** The editor on Supersaw with the lid open on layer A; null when it is no panel. */
    struct Open
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    Open openOnLayerA()
    {
        Open o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        o.editor.reset(o.synth->createEditorAndMakeActive());
        o.panel = dynamic_cast<PanelEditor*>(o.editor.get());
        if (o.panel != nullptr)
        {
            o.panel->board().setShowingForTesting(true);
            if (! o.panel->describeForMcp(false).contains("the lid open"))
                (void) o.panel->clickForMcp("lid");
            (void) o.panel->clickForMcp("tab.layerA");
            o.panel->frameNow();
        }
        return o;
    }

    void clearMovers(coolsynth::ui::ModRoutings& routings, const juce::String& id)
    {
        for (const auto& r : routings.movers(id))
            if (r.kind != RoutingRow::Kind::builtIn)
                routings.remove(r);
    }

    std::optional<RoutingRow> rowFrom(coolsynth::ui::ModRoutings& routings, const juce::String& id, int source)
    {
        for (const auto& r : routings.movers(id))
            if (r.source == source && r.kind != RoutingRow::Kind::builtIn)
                return r;
        return std::nullopt;
    }

    void setValue(juce::RangedAudioParameter& p, float v)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost(v);
        p.endChangeGesture();
    }
}

class EditingModKnobTests final : public juce::UnitTest
{
public:
    EditingModKnobTests() : juce::UnitTest("Editing (WP15 bundle 4): modulation on the knob, its menu's Remove, what moves what outlined", "Interface") {}

    MODKNOB_TEST_APART void pressOffTheArc()
    {
        beginTest("E12: a press near a modulated knob's rim, off its drawn ring, turns the knob; on the ring it takes the modulation");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& routings = o.synth->getModRoutings();
        auto* k = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob.3"));
        expect(k != nullptr && k->parameter() != nullptr, "G1's third knob");
        if (k == nullptr || k->parameter() == nullptr)
            return;
        const auto id = k->parameter()->getParameterID();
        clearMovers(routings, id);
        setValue(*k->parameter(), 0.2f);
        expect(routings.add(0, src(sv3::ModSource::env2), id, 0.4f) >= 0, "Env 2 at +40 %");
        o.panel->frameNow();
        expectEquals(static_cast<int>(k->rings.size()), 1, "one ring");
        if (k->rings.size() != 1)
            return;
        // the ring runs one way from the value 0.2 to 0.6: from -81 to +27 degrees
        logMessage("the ring from " + juce::String(k->rings[0].from, 3) + " to " + juce::String(k->rings[0].to, 3) + " of the travel");
        const auto off = at(*k, 18.0f, 100.0f); // 18 from the middle, on the side the ring does not cover
        expectEquals(k->ringAt(off), -1, "E12: off the drawn arc no ring takes the press");
        expectEquals(k->ringAt(at(*k, 18.0f, degreesOf(0.4f))), 0, "on the arc the ring takes it");
        expectEquals(k->ringAt(at(*k, 18.0f, degreesOf(0.6f) + 4.0f)), 0, "a few degrees past its end still the ring's");
        expectEquals(k->ringAt(at(*k, 18.0f, degreesOf(0.6f) + 15.0f)), -1, "15 degrees past its end the knob's");
        expect(! k->hintAt(off).contains(juce::String(juce::CharPointer_UTF8("Env 2 \xe2\x86\x92 "))), "the hint there is the knob's, not the ring's: " + k->hintAt(off));
        const float before = k->parameter()->getValue();
        k->mouseDown(mouseOn(*k, off, off, false));
        for (int i = 1; i <= 6; ++i)
            k->mouseDrag(mouseOn(*k, off.translated(0.0f, -3.0f * static_cast<float>(i)), off, true));
        k->mouseUp(mouseOn(*k, off.translated(0.0f, -18.0f), off, true));
        expectWithinAbsoluteError(k->parameter()->getValue(), before + 0.1f, 0.003f, "E12: the drag up turned the knob, 18 up is a tenth");
        const auto row = rowFrom(routings, id, src(sv3::ModSource::env2));
        expect(row.has_value() && std::abs(row->amount - 0.4f) < 1.0e-4f, "the modulation kept its +40 %");
        expect(o.synth->undo(), "one undo step");
        o.panel->frameNow();
        clearMovers(routings, id);
        o.editor.reset();
    }

    MODKNOB_TEST_APART void removeFromTheKnob()
    {
        beginTest("E13: the knob's menu lists its modulations with their amounts, Remove and Remove all, each one undo step with a notice");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& routings = o.synth->getModRoutings();
        auto* k = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob.3"));
        expect(k != nullptr && k->parameter() != nullptr);
        if (k == nullptr || k->parameter() == nullptr)
            return;
        const auto id = k->parameter()->getParameterID();
        clearMovers(routings, id);
        setValue(*k->parameter(), 0.3f);
        expect(routings.add(0, src(sv3::ModSource::env2), id, 0.4f) >= 0 && routings.add(0, src(sv3::ModSource::lfo1), id, 0.25f) >= 0);
        o.panel->frameNow();
        const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x86\x92 "));
        const auto target = routings.targetName(0, id);
        expect(o.panel->clickForMcp("card.A.G1.knob.3.menu").startsWith("Clicked"), "the knob's menu");
        auto& menu = board.menu();
        juce::StringArray texts;
        for (const auto& r : menu.rows())
            texts.add(r.text + (r.right.isNotEmpty() ? " | " + r.right : juce::String()));
        logMessage("the knob menu: " + texts.joinIntoString("; "));
        expect(texts.contains("Remove Env 2 | +40 %"), "E13: Env 2 with its amount and Remove");
        expect(texts.contains("Remove LFO 1 | +25 %"), "E13: LFO 1 too");
        expect(texts.contains("Remove all modulation"), "E13: Remove all modulation");
        const auto screen = o.panel->describeForMcp(true);
        expect(screen.contains("  card.A.G1.knob.3.menu.Remove LFO 1: "), "read_screen names the row");
        expect(o.panel->clickForMcp("card.A.G1.knob.3.menu.Remove LFO 1").startsWith("Clicked"), "picked by name");
        o.panel->frameNow();
        expect(! rowFrom(routings, id, src(sv3::ModSource::lfo1)).has_value(), "LFO 1 removed");
        expect(rowFrom(routings, id, src(sv3::ModSource::env2)).has_value(), "Env 2 kept");
        expect(board.hintLine().says().contains("Modulation removed: LFO 1" + arrow + target), "the notice: " + board.hintLine().says());
        expect(o.synth->getUndoLabel().contains("LFO 1") && o.synth->getUndoLabel().contains(target), "the step named: " + o.synth->getUndoLabel());
        expect(o.synth->undo(), "one undo step");
        o.panel->frameNow();
        expect(rowFrom(routings, id, src(sv3::ModSource::lfo1)).has_value(), "LFO 1 back");

        expect(o.panel->clickForMcp("card.A.G1.knob.3.menu").startsWith("Clicked"));
        expect(o.panel->clickForMcp("card.A.G1.knob.3.menu.Remove all modulation").startsWith("Clicked"), "Remove all by name");
        o.panel->frameNow();
        expect(! rowFrom(routings, id, src(sv3::ModSource::lfo1)).has_value() && ! rowFrom(routings, id, src(sv3::ModSource::env2)).has_value(), "both removed");
        expect(board.hintLine().says().contains("2 modulations removed"), "the notice: " + board.hintLine().says());
        expect(o.synth->undo(), "one undo step for both");
        o.panel->frameNow();
        expect(rowFrom(routings, id, src(sv3::ModSource::lfo1)).has_value() && rowFrom(routings, id, src(sv3::ModSource::env2)).has_value(), "both back");

        beginTest("E13: a ring's double-click removes its modulation, Shift with a double-click sets it to 0 and keeps it");
        o.panel->frameNow();
        int envRing = -1;
        for (int i = 0; i < static_cast<int>(k->rings.size()); ++i)
            if (const auto r = board.rack().ringRow(*k, i); r.has_value() && r->source == src(sv3::ModSource::env2))
                envRing = i;
        expect(envRing >= 0, "Env 2 has a ring");
        if (envRing >= 0)
        {
            const auto ring = k->rings[static_cast<std::size_t>(envRing)];
            const float r = k->look().size * 0.5f - 11.0f + 7.5f + 3.0f * static_cast<float>(envRing);
            const auto p = at(*k, r, degreesOf((ring.from + ring.to) * 0.5f));
            expectEquals(k->ringAt(p), envRing);
            expect(k->hintAt(p).contains("double-click: remove"), "the ring's hint says so: " + k->hintAt(p));
            k->mouseDoubleClick(mouseOn(*k, p, p, false, {}, 2));
            o.panel->frameNow();
            expect(! rowFrom(routings, id, src(sv3::ModSource::env2)).has_value(), "E13: a double-click removed the row");
            expect(board.hintLine().says().contains("Modulation removed: Env 2"), "with the notice: " + board.hintLine().says());
            expect(o.synth->undo());
            o.panel->frameNow();
            const auto again = rowFrom(routings, id, src(sv3::ModSource::env2));
            expect(again.has_value(), "back");
            k->mouseDoubleClick(mouseOn(*k, p, p, false, juce::ModifierKeys::shiftModifier, 2));
            o.panel->frameNow();
            const auto zeroed = rowFrom(routings, id, src(sv3::ModSource::env2));
            expect(zeroed.has_value() && std::abs(zeroed->amount) < 1.0e-6f, "Shift with a double-click: 0, the row kept");
            expect(o.synth->undo());
            o.panel->frameNow();
        }

        beginTest("Polish: the box's RESET says it resets the value and keeps the modulation; REMOVE ALL beside it");
        expect(o.panel->clickForMcp("card.A.G1.knob.3.name").startsWith("Clicked"), "the knob's box");
        o.panel->frameNow();
        auto& box = board.rack().box();
        expect(box.isOpen(), "open");
        auto screenNow = o.panel->describeForMcp(true);
        const auto lineOf = [](const juce::String& text, const juce::String& start)
        { return text.fromFirstOccurrenceOf(start, false, false).upToFirstOccurrenceOf("\n", false, false); };
        expect(lineOf(screenNow, "  box.reset: ").contains("modulation stays"), "box.reset: " + lineOf(screenNow, "  box.reset: "));
        expect(screenNow.contains("  box.removeAll: "), "box.removeAll in read_screen");
        setValue(*k->parameter(), 0.9f);
        o.panel->frameNow();
        expect(o.panel->clickForMcp("box.reset").startsWith("Clicked"));
        expectWithinAbsoluteError(k->parameter()->getValue(), k->parameter()->getDefaultValue(), 1.0e-4f, "the value reset");
        expectEquals(static_cast<int>(box.rows().size()), 2, "both modulations kept");
        expect(o.panel->clickForMcp("box.removeAll").startsWith("Clicked"), "REMOVE ALL");
        o.panel->frameNow();
        expect(! rowFrom(routings, id, src(sv3::ModSource::lfo1)).has_value() && ! rowFrom(routings, id, src(sv3::ModSource::env2)).has_value(), "both removed");
        expect(board.hintLine().says().contains("2 modulations removed"), "the notice: " + board.hintLine().says());
        expect(o.synth->undo(), "one undo step");
        o.panel->frameNow();
        expect(rowFrom(routings, id, src(sv3::ModSource::lfo1)).has_value() && rowFrom(routings, id, src(sv3::ModSource::env2)).has_value(), "both back");
        box.close();

        // the knob menu with its modulations, both looks
        expect(o.panel->clickForMcp("card.A.G1.knob.3.menu").startsWith("Clicked"));
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            o.panel->frameNow();
            if (! menu.showing())
                (void) o.panel->clickForMcp("card.A.G1.knob.3.menu");
            const auto area = menu.plateArea().getUnion(board.getLocalArea(k, k->getLocalBounds()).toFloat()).expanded(16.0f).getSmallestIntegerContainer()
                                  .getIntersection(board.getLocalBounds());
            auto image = board.createComponentSnapshot(area, true, 2.0f);
            const auto file = folder.getChildFile(juce::String("panel-knob-menu-mods") + (t == 1 ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            expect(juce::PNGImageFormat().writeImageToStream(image, out));
        }
        menu.close(0);
        board.setSkin(0, true);
        clearMovers(routings, id);
        o.editor.reset();
    }

    MODKNOB_TEST_APART void dropKeepsItsSwing()
    {
        beginTest("Polish: a drop with less than 25 % room above the value goes down by 25 %, so the swing is never cut; one step, the box open");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& rack = board.rack();
        auto& routings = o.synth->getModRoutings();
        auto* k = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob.3"));
        expect(k != nullptr && k->parameter() != nullptr);
        if (k == nullptr || k->parameter() == nullptr)
            return;
        const auto id = k->parameter()->getParameterID();
        const auto amountAfterDrop = [&](float value, sv3::ModSource source)
        {
            clearMovers(routings, id);
            setValue(*k->parameter(), value);
            o.panel->frameNow();
            const auto said = rack.modulateWith(k, 0, src(source));
            const auto row = rowFrom(routings, id, src(source));
            expect(rack.box().isOpen(), "the box opens: " + said);
            rack.box().close();
            return row.has_value() ? row->amount : -9.0f;
        };
        expectWithinAbsoluteError(amountAfterDrop(0.5f, sv3::ModSource::env2), 0.25f, 1.0e-4f, "room above: +25 %");
        expectWithinAbsoluteError(amountAfterDrop(0.9f, sv3::ModSource::env2), -0.25f, 1.0e-4f, "near the top: -25 %, the swing whole");
        expect(board.hintLine().says().contains("-25 %"), "the notice says the amount: " + board.hintLine().says());
        expect(o.synth->undo(), "one undo step");
        expect(! rowFrom(routings, id, src(sv3::ModSource::env2)).has_value(), "the drop undone at once");
        expectWithinAbsoluteError(amountAfterDrop(0.1f, sv3::ModSource::env2), 0.25f, 1.0e-4f, "near the bottom: +25 %");
        expectWithinAbsoluteError(amountAfterDrop(0.9f, sv3::ModSource::lfo1), 0.25f, 1.0e-4f, "a source that runs both ways: +25 %, as the sign moves nothing");
        clearMovers(routings, id);
        o.editor.reset();
    }

    MODKNOB_TEST_APART void whatMovesWhat()
    {
        beginTest("E14: a chip hovered or with the keys, the modulator row, and a macro's name outline every knob the source moves, in its colour");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto& rack = board.rack();
        auto& routings = o.synth->getModRoutings();
        auto* detune = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob.3"));
        expect(detune != nullptr && detune->parameter() != nullptr);
        if (detune == nullptr || detune->parameter() == nullptr)
            return;
        const auto id = detune->parameter()->getParameterID();
        clearMovers(routings, id);
        // another of G1's knobs Macro 1 can modulate
        const int macro1 = static_cast<int>(sv3::macroSource(0));
        Knob* second = nullptr;
        juce::String secondName;
        for (int i = 1; i <= 8 && second == nullptr; ++i)
            if (auto* other = dynamic_cast<Knob*>(board.map().find("card.A.G1.knob." + juce::String(i))); other != nullptr && other != detune && other->parameter() != nullptr)
            {
                clearMovers(routings, other->parameter()->getParameterID());
                if (routings.reach(0, macro1, other->parameter()->getParameterID()) == coolsynth::ui::ModRoutings::Reach::yes)
                {
                    second = other;
                    secondName = "card.A.G1.knob." + juce::String(i);
                }
            }
        expect(second != nullptr, "a G1 knob Macro 1 can take");
        if (second == nullptr)
            return;
        const auto id2 = second->parameter()->getParameterID();
        expect(routings.add(0, src(sv3::ModSource::lfo1), id, 0.25f) >= 0, "LFO 1 on G1's third knob");
        expect(routings.add(0, macro1, id2, 0.3f) >= 0, "Macro 1 on " + secondName);
        o.panel->frameNow();
        auto* chip = board.map().find("source.lfo1");
        expect(chip != nullptr, "the LFO 1 chip");
        if (chip == nullptr)
            return;
        board.pointAtForTesting(chip);
        o.panel->frameNow();
        logMessage("outlined: " + rack.outlinedNames().joinIntoString(", "));
        expect(rack.outlinedNames().contains("card.A.G1.knob.3"), "E14: the chip hovered outlines the knob it moves");
        expect(! rack.outlinedNames().contains(secondName), "not the macro's");
        expect(rack.dragLayer().outlineParts().size() == static_cast<std::size_t>(rack.outlinedNames().size()), "a part drawn for each");
        expect(rack.dragLayer().outlineColour() == rack.sourceColour(src(sv3::ModSource::lfo1)), "in the source's colour");
        expect(o.panel->describeForMcp(false).contains("OUTLINE: LFO 1"), "read_screen says it");

        // its picture, both looks: the sources row and the strip
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            board.pointAtForTesting(chip);
            o.panel->frameNow();
            const auto area = board.getLocalArea(&rack.row(0), rack.row(0).getLocalBounds()).getUnion(board.getLocalArea(chip, chip->getLocalBounds()));
            auto image = board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, 2.0f);
            const auto file = folder.getChildFile(juce::String("panel-outline-chip") + (t == 1 ? "-ice" : "") + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            expect(juce::PNGImageFormat().writeImageToStream(image, out));
        }
        board.setSkin(0, true);

        board.pointAtForTesting(nullptr);
        o.panel->frameNow();
        expect(rack.outlinedNames().isEmpty(), "the pointer away: nothing outlined");

        auto* macroName = board.map().find("macro.1.name");
        expect(macroName != nullptr);
        if (macroName != nullptr)
        {
            board.pointAtForTesting(macroName);
            o.panel->frameNow();
            expect(rack.outlinedNames().contains(secondName) && ! rack.outlinedNames().contains("card.A.G1.knob.3"),
                   "E14: a macro's name outlines what it moves: " + rack.outlinedNames().joinIntoString(", "));
            board.pointAtForTesting(nullptr);
            o.panel->frameNow();
        }

        // the modulator row with LFO 1 chosen: its words name the targets, hovering it outlines them
        rack.chooseSource("lfo1");
        o.panel->frameNow();
        auto& row = rack.modulatorRow();
        expect(row.getHelpText().contains(routings.targetName(0, id).fromFirstOccurrenceOf(juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")), false, false)),
               "E14: the modulator row names its targets: " + row.getHelpText());
        board.pointAtForTesting(&row);
        o.panel->frameNow();
        expect(rack.outlinedNames().contains("card.A.G1.knob.3"), "hovering the modulator row outlines them");
        board.pointAtForTesting(nullptr);
        o.panel->frameNow();

        // with the keys on a chip (the MCP's keys tool), and the MCP's hover
        (void) o.panel->keysForMcp({}, "source.lfo1");
        o.panel->frameNow();
        expect(rack.outlinedNames().contains("card.A.G1.knob.3"), "the keys on the chip outline its targets");
        coolsynth::panel::focus::moveTo(*o.panel, coolsynth::panel::focus::How::mouse);
        o.panel->frameNow();
        // 0.10.0: with the lid open the macros' names are in the Macros strip, opened by its button
        const bool macrosWereOpen = o.synth->getViewState().macrosOpen;
        if (! macrosWereOpen)
            (void) o.panel->clickForMcp("macros");
        o.panel->frameNow();
        const auto hovered = o.panel->hoverForMcp("macro.1.name");
        expect(hovered.contains(secondName), "the MCP's hover answers with the outline: " + hovered);
        if (! macrosWereOpen)
            (void) o.panel->clickForMcp("macros");
        clearMovers(routings, id);
        clearMovers(routings, id2);
        o.editor.reset();
    }

    void runTest() override
    {
        pressOffTheArc();
        removeFromTheKnob();
        dropKeepsItsSwing();
        whatMovesWhat();
    }
};

static EditingModKnobTests editingModKnobTests;
