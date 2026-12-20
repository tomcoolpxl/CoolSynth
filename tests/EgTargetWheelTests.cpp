// 0.19.0 (D582, the owner's "do the sound thing"): the designer's two parts that waited for the engine. The EG card's
// Target (pX.voice.env2Target: Cutoff, Pitch, Pitch 2), what EG int moves, an upright switch of three stops in his
// place, fourth on the card; and the Wheel on Layer LFO 1's settings card (pX.voice.wheelToGlfo1, 0 to 100 %), last,
// as on his card. Their places and words, the clicks, the Matrix's fixed rows, the hints, the MCP server's tools,
// saving and loading with and without them, and pictures panel-0190-*.png beside the test program. The engine's own
// tests (V3VoiceTests, V3PartTests) hear what they do. Processors and editors on the heap, each check in a member
// function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/ModRoutings.h"
#include "mcp/CoolSynthTools.h"
#include "mcp/McpServer.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Modulation.h"
#include "synth/v3/Voice.h"
#include "ui/controls/Knob.h"

#if JUCE_MSVC
 #define EGTW_TEST_APART __declspec(noinline)
#else
 #define EGTW_TEST_APART
#endif

namespace
{
namespace egtw
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;
    using coolsynth::ui::RoutingRow;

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

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Arp")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = true;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->board().pointAtForTesting(nullptr);
            o->panel->frameNow();
        }
        return o;
    }

    bool shownOn(const juce::Component* c, const juce::Component* top)
    {
        for (auto* at = c; at != nullptr && at != top; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    }

    juce::Rectangle<float> areaOf(coolsynth::panel::Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds()).toFloat();
        return {};
    }

    juce::String lineOf(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(not in the map)";
    }

    Knob* knobAt(PanelEditor& panel, const juce::String& name) { return dynamic_cast<Knob*>(panel.board().map().find(name)); }

    juce::AudioParameterChoice* targetOf(SynthAudioProcessor& synth, pv::Part part = pv::Part::a)
    {
        return dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(pv::voiceParameterId(part, "env2Target")));
    }

    juce::RangedAudioParameter* wheelOf(SynthAudioProcessor& synth, pv::Part part = pv::Part::a)
    {
        return synth.getValueTreeState().getParameter(pv::voiceParameterId(part, "wheelToGlfo1"));
    }

    void savePicture(juce::UnitTest& t, PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0190-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    juce::MemoryBlock stateOf(SynthAudioProcessor& synth)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        return block;
    }

    std::unique_ptr<juce::XmlElement> xmlOf(const juce::MemoryBlock& block)
    {
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    juce::MemoryBlock blockOf(const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        return block;
    }

    /** Takes the four new settings out of a parameter state, as 0.18.x saved it; how many went. */
    int withoutNewSettings(juce::XmlElement& parameters)
    {
        static const juce::StringArray ids { "pA.voice.env2Target", "pB.voice.env2Target", "pA.voice.wheelToGlfo1", "pB.voice.wheelToGlfo1" };
        int gone = 0;
        for (bool again = true; again;)
        {
            again = false;
            for (auto* child : parameters.getChildWithTagNameIterator("PARAM"))
                if (ids.contains(child->getStringAttribute("id")))
                {
                    parameters.removeChildElement(child, true);
                    ++gone;
                    again = true;
                    break;
                }
        }
        return gone;
    }

    juce::var request(int id, const juce::String& method, const juce::var& params)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("jsonrpc", "2.0");
        o->setProperty("id", id);
        o->setProperty("method", method);
        o->setProperty("params", params);
        return juce::var(o);
    }

    juce::String firstText(const juce::var& response) { return response["result"]["content"][0]["text"].toString(); }
} // namespace egtw
} // namespace

// ---- The EG card's Target -------------------------------------------------------------------------------------------------

class EgTargetTests final : public juce::UnitTest
{
public:
    EgTargetTests() : juce::UnitTest("0.19.0: the EG card's Target, what EG int moves", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        place();
        clicks();
        matrixAndHints();
    }

private:
    EGTW_TEST_APART void place()
    {
        beginTest("Target fourth on the EG card, an upright switch of Cutoff, Pitch and Pitch 2 in the designer's place; both layers");
        auto o = egtw::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        for (int layer = 0; layer < 2; ++layer)
        {
            (void) panel.clickForMcp(layer == 0 ? "tab.layerA" : "tab.layerB");
            panel.frameNow();
            const auto base = juce::String(layer == 0 ? "card.A.EG" : "card.B.EG");
            auto* target = egtw::knobAt(panel, base + ".knob.4");
            auto* egInt = egtw::knobAt(panel, base + ".knob.3");
            expect(target != nullptr && egInt != nullptr, base + ": knobs 3 and 4");
            if (target == nullptr || egInt == nullptr)
                continue;
            expect(target->parameter() != nullptr
                       && target->parameter()->getParameterID() == egtw::pv::voiceParameterId(layer == 0 ? egtw::pv::Part::a : egtw::pv::Part::b, "env2Target"),
                   base + ".knob.4 is the layer's env2Target");
            expectEquals(target->name, juce::String("Target"));
            expect(target->pill && target->placement.has_value(), "an upright switch");
            expectEquals(target->pillOptions.joinIntoString("|"), juce::String("Cutoff|Pitch|Pitch 2|Cutoff + Pitch 2"),
                         "his three stops and 0.23.0's fourth, top to bottom");
            if (! target->placement.has_value())
                continue;
            const auto& t = target->placement->track;
            expectWithinAbsoluteError(t.getWidth(), 14.0f, 0.01f, "the pill 14 wide");
            expectWithinAbsoluteError(t.getHeight(), 44.0f, 0.01f, "and 44 high, the dial's height, for four stops (0.23.0; three: 38)");
            // his translate: the pill and its words centred 5 right of where the knob's dial would be
            const auto words = target->pillWordsArea();
            const float middle = (t.getX() + words.getRight()) * 0.5f;
            expectWithinAbsoluteError(middle, static_cast<float>(target->getWidth()) * 0.5f + 5.0f, 0.75f, "centred 5 right of the knob's middle");
            expectWithinAbsoluteError(words.getX() - t.getRight(), 4.0f, 0.01f, "the words 4 right of the pill");
            // 0.23.0: the fourth stop drawn short ("Cut+P2", 33 against Cutoff's 30): the switch 3 wider, 1.5 each way about
            // its middle, inside the plate and clear of EG int (below); "Cutoff + Pitch 2" whole (68) ran past the card
            const auto drawnWidth = [](const juce::String& w) { return std::ceil(juce::GlyphArrangement::getStringWidth(coolsynth::controls::Knob::pillFont(), w)); };
            const float before = juce::jmax(drawnWidth("Cutoff"), drawnWidth("Pitch"), drawnWidth("Pitch 2"));
            logMessage("the switch's words: Cut+P2 " + juce::String(drawnWidth("Cut+P2")) + ", the widest before " + juce::String(before));
            expect(drawnWidth(target->shortValues.getValue("Cutoff + Pitch 2", "Cutoff + Pitch 2")) <= before + 3.0f,
                   "the fourth stop's word at most 3 wider than the widest before: " + words.toString());
            // inside the card's plate, clear of EG int's box
            const auto card = egtw::areaOf(board, base);
            const auto inBoard = board.getLocalArea(target, words.getUnion(t).toNearestInt()).toFloat();
            expect(card.reduced(1.0f).withTrimmedRight(14.0f).contains(inBoard), "inside the plate: " + inBoard.toString() + " in " + card.toString());
            const auto egIntDial = board.getLocalArea(egInt, juce::Rectangle<float>(44.0f, 44.0f).withCentre(egInt->centre()).toNearestInt()).toFloat();
            expect(! inBoard.intersects(egIntDial), "clear of EG int's dial");
            expect(target->nameArea().getY() >= t.getBottom(), "its name under the pill, as a knob's");
            const auto line = egtw::lineOf(panel, base + ".knob.4");
            expect(line.contains("switch of Cutoff, Pitch, Pitch 2, Cutoff + Pitch 2") && line.contains("Target = Cutoff"), "read_screen: " + line);
        }
    }

    EGTW_TEST_APART void clicks()
    {
        beginTest("a click steps Target on, a word takes its stop (the MCP's click by name too); Space steps; one undo step each");
        auto o = egtw::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto* target = egtw::targetOf(*o->synth);
        auto* knob = egtw::knobAt(panel, "card.A.EG.knob.4");
        expect(target != nullptr && knob != nullptr);
        if (target == nullptr || knob == nullptr)
            return;
        expectEquals(target->getIndex(), 0, "Cutoff, the default");
        expect(panel.clickForMcp("card.A.EG.knob.4").startsWith("Clicked"));
        expectEquals(target->getIndex(), 1, "a click: Pitch");
        expect(panel.clickForMcp("card.A.EG.knob.4").startsWith("Clicked"));
        expectEquals(target->getIndex(), 2, "again: Pitch 2");
        expect(panel.clickForMcp("card.A.EG.knob.4").startsWith("Clicked"));
        expectEquals(target->getIndex(), 3, "again: Cutoff + Pitch 2 (0.23.0)");
        expect(panel.clickForMcp("card.A.EG.knob.4").startsWith("Clicked"));
        expectEquals(target->getIndex(), 0, "again: back to Cutoff");
        const auto said = panel.clickForMcp("card.A.EG.knob.4", {}, "Pitch 2");
        expect(said.startsWith("Clicked") && target->getIndex() == 2, "by its word: " + said);
        const auto wrong = panel.clickForMcp("card.A.EG.knob.4", {}, "Resonance");
        expectEquals(target->getIndex(), 2, "a word it has not changes nothing: " + wrong);
        expect(o->synth->undo(), "one undo step");
        expectEquals(target->getIndex(), 0, "undone: Cutoff");

        // the mouse: a click on the word "Pitch" takes it; on the pill, the next stop
        panel.frameNow();
        const auto words = knob->pillWordsArea();
        const auto& t = knob->placement->track;
        const auto clickAt = [&](juce::Point<float> at)
        {
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e(source, at, {}, juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, knob, knob, now, at, now, 1, false);
            knob->mouseDown(e);
            knob->mouseUp(e);
        };
        // 0.23.0: four stops, a word every 11 down the 44-high pill
        clickAt({ words.getX() + 4.0f, t.getY() + 11.0f + 5.5f });
        expectEquals(target->getIndex(), 1, "a click on the word Pitch");
        clickAt({ words.getX() + 4.0f, t.getY() + 22.0f + 5.5f });
        expectEquals(target->getIndex(), 2, "on Pitch 2");
        clickAt({ words.getX() + 4.0f, t.getY() + 33.0f + 5.5f });
        expectEquals(target->getIndex(), 3, "on Cutoff + Pitch 2");
        clickAt(t.getCentre());
        expectEquals(target->getIndex(), 0, "on the pill: the next, round to Cutoff");
        expect(knob->keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)), "Space");
        expectEquals(target->getIndex(), 1, "Space steps on");
    }

    EGTW_TEST_APART void matrixAndHints()
    {
        beginTest("the Matrix's fixed Env 2 row names what Target picks; EG int's hint says it; the filter's Env idle off Cutoff only when it should be");
        auto o = egtw::open(1, "Laser Lead"); // a second source to move
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        auto* target = egtw::targetOf(*o->synth);
        if (target == nullptr)
            return;
        const int env2 = static_cast<int>(coolsynth::synth::v3::ModSource::env2);
        const auto envRow = [&]() -> coolsynth::ui::RoutingRow
        {
            for (const auto& r : rack.routings().rows())
                if (r.kind == coolsynth::ui::RoutingRow::Kind::builtIn && r.layer == 0 && r.source == env2)
                    return r;
            return {};
        };
        const auto atCutoff = envRow();
        expect(atCutoff.targetId.startsWith("pA.p1."), "Cutoff: the first filter's setting, as before: " + atCutoff.targetName);
        const auto rowsBefore = rack.routings().rows().size();
        target->setValueNotifyingHost(target->convertTo0to1(1.0f));
        panel.frameNow();
        const auto atPitch = envRow();
        expect(atPitch.targetId.isEmpty() && atPitch.targetName.contains("Pitch"), "Pitch: the layer's pitch: " + atPitch.targetName);
        expectEquals(static_cast<int>(rack.routings().rows().size()), static_cast<int>(rowsBefore), "the same rows, one renamed");
        auto hint = egtw::lineOf(panel, "card.A.EG.knob.3");
        expect(hint.contains("how far Env 2 moves Pitch"), "EG int's line: " + hint);
        target->setValueNotifyingHost(target->convertTo0to1(2.0f));
        panel.frameNow();
        const auto atPitch2 = envRow();
        expect(atPitch2.targetName.contains("G2") || atPitch2.targetName.contains("2"), "Pitch 2: source 2's pitch: " + atPitch2.targetName);
        hint = egtw::lineOf(panel, "card.A.EG.knob.3");
        expect(hint.contains("how far Env 2 moves Source 2 Pitch"), "EG int's line: " + hint);
        const auto said = rack.describe({ { egtw::pv::voiceParameterId(egtw::pv::Part::a, "env2Target"), "Target" }, "A · EG" });
        expect(said.contains("what the envelope moves: the filter's cutoff, the layer's pitch or source 2's pitch"), "Target's hint: " + said);
        // the first filter off: EG int on Pitch 2 still moves source 2, so it is not idle for it
        auto& state = o->synth->getValueTreeState();
        auto* on = state.getParameter("pA.p1.on");
        if (on != nullptr)
        {
            on->setValueNotifyingHost(0.0f);
            panel.frameNow();
            auto* egInt = egtw::knobAt(panel, "card.A.EG.knob.3");
            expect(egInt != nullptr && ! egInt->idleWords().contains("off"), "on Pitch 2 the filter off does not idle it: " + (egInt != nullptr ? egInt->idleWords() : juce::String()));
            target->setValueNotifyingHost(0.0f);
            panel.frameNow();
            egInt = egtw::knobAt(panel, "card.A.EG.knob.3");
            expect(egInt != nullptr && egInt->idle(), "on Cutoff it does, as before");
            on->setValueNotifyingHost(1.0f);
        }
    }
};

static EgTargetTests egTargetTests;

// ---- The Wheel on Layer LFO 1 ---------------------------------------------------------------------------------------------

class LayerLfoWheelTests final : public juce::UnitTest
{
public:
    LayerLfoWheelTests() : juce::UnitTest("0.19.0: the Wheel on Layer LFO 1's settings card", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        card();
        matrixRow();
    }

private:
    EGTW_TEST_APART void card()
    {
        beginTest("Layer LFO 1's card ends in Wheel, 0 to 100 %, inside the card; LFO 1's keeps its own; Layer LFO 2 none");
        auto o = egtw::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        rack.strip().addSource("glfo1");
        panel.frameNow();
        expect(row.source() != nullptr && row.source()->key == "glfo1", "Layer LFO 1's card in view");
        auto* wheel = egtw::knobAt(panel, "modrow.wheelToGlfo1");
        expect(wheel != nullptr && egtw::shownOn(wheel, &board), "modrow.wheelToGlfo1 shown");
        if (wheel == nullptr)
            return;
        expectEquals(wheel->name, juce::String("Wheel"));
        expect(wheel->parameter() != nullptr && wheel->parameter()->getParameterID() == "pA.voice.wheelToGlfo1", "its setting");
        expect(egtw::knobAt(panel, "modrow.oneShot") != nullptr, "after One Shot");
        const auto plate = board.getLocalArea(&row, row.plateArea().toNearestInt()).toFloat();
        const auto box = egtw::areaOf(board, "modrow.wheelToGlfo1");
        expect(plate.contains(box.withSizeKeepingCentre(44.0f, 44.0f)), "inside the card: " + box.toString() + " in " + plate.toString());
        expect(panel.clickForMcp("modrow.wheelToGlfo1", 1.0).startsWith("Clicked"));
        expect(wheel->valueText().contains("100"), "100 %: " + wheel->valueText());
        expect(panel.clickForMcp("modrow.wheelToGlfo1", 0.0).startsWith("Clicked"));
        const auto said = rack.describe({ { "pA.voice.wheelToGlfo1", "Wheel" }, "A · Layer LFO 1" });
        expect(said.contains("how far the mod wheel raises Layer LFO 1's depth"), "its hint: " + said);
        egtw::savePicture(*this, panel, "layer-lfo1", 1);
        rack.strip().addSource("glfo2");
        panel.frameNow();
        expect(egtw::knobAt(panel, "modrow.wheelToGlfo1") == nullptr || ! egtw::shownOn(egtw::knobAt(panel, "modrow.wheelToGlfo1"), &board), "Layer LFO 2: no Wheel");
    }

    EGTW_TEST_APART void matrixRow()
    {
        beginTest("the Matrix lists wheel to Layer LFO 1's depth, at 0 too since 0.22.0; its amount is the setting");
        auto o = egtw::open(1);
        if (o->panel == nullptr)
            return;
        auto& rack = o->panel->board().rack();
        auto* wheel = egtw::wheelOf(*o->synth);
        if (wheel == nullptr)
            return;
        const int wheelSource = static_cast<int>(coolsynth::synth::v3::ModSource::wheel);
        const auto rowOf = [&]() -> std::optional<coolsynth::ui::RoutingRow>
        {
            for (const auto& r : rack.routings().rows())
                if (r.kind == coolsynth::ui::RoutingRow::Kind::builtIn && r.layer == 0 && r.source == wheelSource && r.targetType == "Layer LFO 1")
                    return r;
            return std::nullopt;
        };
        const auto before = rack.routings().rows().size();
        expect(rowOf().has_value() && std::abs(rowOf()->amount) < 1.0e-6f, "listed at 0 too (0.22.0), so it can be found");
        wheel->setValueNotifyingHost(0.5f);
        o->panel->frameNow();
        const auto r = rowOf();
        expect(r.has_value() && std::abs(r->amount - 0.5f) < 1.0e-3f && r->targetName.contains("Layer LFO 1"), "a fixed row at 50 %");
        expectEquals(static_cast<int>(rack.routings().rows().size()), static_cast<int>(before), "the same row, no new one");
        if (r.has_value())
        {
            rack.routings().setAmount(*r, 0.25f); // the Matrix's bar on the row writes the setting
            expectWithinAbsoluteError(wheel->getValue(), 0.25f, 1.0e-3f, "its amount the setting");
            expectWithinAbsoluteError(egtw::wheelOf(*o->synth, egtw::pv::Part::b)->getValue(), 0.0f, 1.0e-6f, "B's untouched");
        }
        wheel->setValueNotifyingHost(0.0f);
        o->panel->frameNow();
        expect(rowOf().has_value(), "still listed at 0");
    }
};

static LayerLfoWheelTests layerLfoWheelTests;

// ---- Saving, loading, the MCP server ---------------------------------------------------------------------------------------

class EgTargetWheelStateTests final : public juce::UnitTest
{
public:
    EgTargetWheelStateTests() : juce::UnitTest("0.19.0: EG Target and Wheel saved, loaded, older sounds at their defaults; the MCP server", "Parameters") {}

    void runTest() override
    {
        roundTrip();
        olderProject();
        factorySounds();
        mcp();
    }

private:
    EGTW_TEST_APART void roundTrip()
    {
        beginTest("a project with Target and Wheel set opens with them; a saved sound keeps them");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, egtw::soundNamed("Laser Lead")));
        auto* target = egtw::targetOf(*source, egtw::pv::Part::b);
        auto* wheel = egtw::wheelOf(*source);
        expect(target != nullptr && wheel != nullptr);
        if (target == nullptr || wheel == nullptr)
            return;
        target->setValueNotifyingHost(target->convertTo0to1(2.0f));
        wheel->setValueNotifyingHost(0.6f);
        const auto saved = egtw::stateOf(*source);
        expectEquals(egtw::xmlOf(saved)->getIntAttribute("formatVersion"), 28, "this version's");
        auto opened = std::make_unique<SynthAudioProcessor>();
        opened->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        expect(opened->takeStateNotice().isEmpty(), "no notice");
        expectEquals(egtw::targetOf(*opened, egtw::pv::Part::b)->getIndex(), 2, "B's Target: Pitch 2");
        expectWithinAbsoluteError(egtw::wheelOf(*opened)->getValue(), 0.6f, 1.0e-5f, "A's Wheel: 60 %");
        expectEquals(egtw::targetOf(*opened)->getIndex(), 0, "A's Target: Cutoff");
        auto patch = coolsynth::presets::createWrappedPatchXml(*source->createParameterStateXml(), source->getParameterStateTypeName());
        expectEquals(patch->getIntAttribute("formatVersion"), 27, "a saved sound: version 27 (0.27.0)");
        const auto parsed = coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName());
        expect(parsed.succeeded() && parsed.parameterStateXml != nullptr, "read back");
        auto reader = std::make_unique<SynthAudioProcessor>();
        if (parsed.parameterStateXml != nullptr)
            expect(reader->applyParameterStateXml(*parsed.parameterStateXml), "applied");
        expectEquals(egtw::targetOf(*reader, egtw::pv::Part::b)->getIndex(), 2, "the sound's Target");
        expectWithinAbsoluteError(egtw::wheelOf(*reader)->getValue(), 0.6f, 1.0e-5f, "the sound's Wheel");
    }

    EGTW_TEST_APART void olderProject()
    {
        beginTest("a 0.18.x project and saved sound without them open with Cutoff and 0 %, no notice; the rest as saved");
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, egtw::soundNamed("Sync Lead")));
        auto xml = egtw::xmlOf(egtw::stateOf(*source));
        auto* parameters = xml != nullptr ? xml->getChildByName(source->getParameterStateTypeName()) : nullptr;
        expect(parameters != nullptr);
        if (parameters == nullptr)
            return;
        expectEquals(egtw::withoutNewSettings(*parameters), 4, "the four new settings taken out");
        xml->setAttribute("formatVersion", 23); // 0.18.4's
        auto opened = std::make_unique<SynthAudioProcessor>();
        egtw::targetOf(*opened)->setValueNotifyingHost(1.0f);
        egtw::wheelOf(*opened, egtw::pv::Part::b)->setValueNotifyingHost(1.0f);
        const auto old = egtw::blockOf(*xml);
        opened->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        expect(opened->takeStateNotice().isEmpty() && ! opened->keepsRefusedState(), "opened, no notice");
        expectEquals(opened->getPatchName(), source->getPatchName());
        expectEquals(egtw::targetOf(*opened)->getIndex(), 0, "Target at Cutoff");
        expectEquals(egtw::wheelOf(*opened, egtw::pv::Part::b)->getValue(), 0.0f, "Wheel at 0");
        expectWithinAbsoluteError(opened->getValueTreeState().getParameter("pA.voice.env2ToP1")->getValue(),
                                  source->getValueTreeState().getParameter("pA.voice.env2ToP1")->getValue(), 1.0e-6f, "EG int as saved");
        // a saved sound of 0.18.x (version 22) without them
        auto stateXml = source->createParameterStateXml();
        egtw::withoutNewSettings(*stateXml);
        auto patch = coolsynth::presets::createWrappedPatchXml(*stateXml, source->getParameterStateTypeName());
        patch->setAttribute("formatVersion", 22);
        const auto parsed = coolsynth::presets::parseWrappedPatchXml(*patch, source->getParameterStateTypeName());
        expect(parsed.succeeded() && parsed.olderVersion, "a 0.18.x sound: read as older");
        auto reader = std::make_unique<SynthAudioProcessor>();
        egtw::targetOf(*reader)->setValueNotifyingHost(1.0f);
        if (parsed.parameterStateXml != nullptr)
            expect(reader->applyParameterStateXml(*parsed.parameterStateXml, true), "applied as an older sound");
        expectEquals(egtw::targetOf(*reader)->getIndex(), 0, "its Target at Cutoff");
        // 0.9.0's own files
        for (const juce::String nameText : { "kalimba-conservatory.xml", "reese-glass-bell-edited.xml" })
            if (const auto file = juce::parseXML(juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0").getChildFile(nameText)))
            {
                auto older = std::make_unique<SynthAudioProcessor>();
                egtw::targetOf(*older)->setValueNotifyingHost(1.0f);
                const auto block = egtw::blockOf(*file);
                older->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
                expect(older->takeStateNotice().isEmpty(), nameText + " opens");
                expectEquals(egtw::targetOf(*older)->getIndex(), 0, nameText + ": Target at Cutoff");
            }
    }

    EGTW_TEST_APART void factorySounds()
    {
        beginTest("the three factory sounds with Env 2 on the cutoff and on source 2's pitch keep their Matrix row; Target Cutoff, Wheel 0");
        for (const juce::String name : { "Laser Lead", "Sync Lead", "Prophet-5 Sync II" })
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            const int index = egtw::soundNamed(name);
            expect(index >= 0, name + " in the bank");
            if (index < 0)
                continue;
            synth->setCurrentProgram(index);
            for (auto part : { egtw::pv::Part::a, egtw::pv::Part::b })
            {
                expectEquals(egtw::targetOf(*synth, part)->getIndex(), 0, name + ": Target at Cutoff");
                expectEquals(egtw::wheelOf(*synth, part)->getValue(), 0.0f, name + ": Wheel at 0");
            }
            coolsynth::ui::ModRoutings routes(*synth);
            bool kept = false;
            for (const auto& r : routes.rows())
                kept = kept || (r.kind == coolsynth::ui::RoutingRow::Kind::matrix && r.source == static_cast<int>(coolsynth::synth::v3::ModSource::env2)
                                && r.targetName.containsIgnoreCase("pitch"));
            expect(kept, name + ": its Env 2 row to source 2's pitch kept");
        }
    }

    EGTW_TEST_APART void mcp()
    {
        beginTest("the MCP server: list_parameters names them, set_values sets them by their words");
        auto synth = std::make_unique<SynthAudioProcessor>();
        coolsynth::mcp::Server server("CoolSynth", "test", coolsynth::mcp::coolSynthTools(*synth, nullptr, nullptr), nullptr);
        const auto listed = egtw::firstText(server.handleMessage(egtw::request(1, "tools/call", juce::JSON::parse(R"({"name":"list_parameters","arguments":{"prefix":"pA.voice."}})"))));
        expect(listed.contains("pA.voice.env2Target |") && listed.contains("Cutoff"), listed);
        expect(listed.contains("pA.voice.wheelToGlfo1 |"), listed);
        const auto set = egtw::firstText(server.handleMessage(egtw::request(2, "tools/call",
            juce::JSON::parse(R"({"name":"set_values","arguments":{"values":{"pB.voice.env2Target":"Pitch 2","pB.voice.wheelToGlfo1":"40 %"}}})"))));
        expect(set.contains("pB.voice.env2Target = Pitch 2"), set);
        expectEquals(egtw::targetOf(*synth, egtw::pv::Part::b)->getIndex(), 2);
        expectWithinAbsoluteError(egtw::wheelOf(*synth, egtw::pv::Part::b)->getValue(), 0.4f, 1.0e-3f);
    }
};

static EgTargetWheelStateTests egTargetWheelStateTests;

// ---- Pictures ---------------------------------------------------------------------------------------------------------------

class EgTargetWheelSnapshotTests final : public juce::UnitTest
{
public:
    EgTargetWheelSnapshotTests() : juce::UnitTest("PanelSnapshot (0.19.0): EG Target and the Layer LFO 1 Wheel", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    EGTW_TEST_APART void pictures(int look)
    {
        beginTest(juce::String("panel-0190-eg, -eg-pitch2, -eg-unfolded, -layer-lfo1-wheel") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto o = egtw::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        egtw::savePicture(*this, panel, "eg", look);
        (void) panel.clickForMcp("card.A.EG.knob.4", {}, "Pitch 2");
        egtw::savePicture(*this, panel, "eg-pitch2", look);
        (void) panel.clickForMcp("card.A.EG.grow");
        egtw::savePicture(*this, panel, "eg-unfolded", look);
        panel.board().rack().closeAll();
        panel.board().rack().strip().addSource("glfo1");
        (void) panel.clickForMcp("modrow.wheelToGlfo1", 0.75);
        egtw::savePicture(*this, panel, "layer-lfo1-wheel", look);
    }
};

static EgTargetWheelSnapshotTests egTargetWheelSnapshotTests;
