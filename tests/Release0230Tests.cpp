// 0.23.0 (D596, D597): EG int towards pitch on its square law, an older project or saved sound converted on load so it
// plays as before (presets/EgIntConversion.h), a layer on Cutoff untouched, this version's own state not converted
// twice; the step sequencer's accent per step saved and loaded, absent in an older save. Processors on the heap, each
// check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/UiMap.h"
#include "presets/EgIntConversion.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Voice.h"

#if JUCE_MSVC
 #define R230_TEST_APART __declspec(noinline)
#else
 #define R230_TEST_APART
#endif

namespace
{
namespace r230
{
    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    float plainOf(SynthAudioProcessor& synth, const juce::String& id)
    {
        auto* p = synth.getValueTreeState().getParameter(id);
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : -9.0f;
    }

    void setPlain(SynthAudioProcessor& synth, const juce::String& id, float value)
    {
        if (auto* p = synth.getValueTreeState().getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(value));
    }

    /** Basic Saw with layer A on Target Pitch at EG int `a` and layer B on Cutoff at `b`. */
    std::unique_ptr<SynthAudioProcessor> maker(float a, float b)
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed("Basic Saw")));
        setPlain(*synth, "pA.voice.env2Target", 1.0f);
        setPlain(*synth, "pA.voice.env2ToP1", a);
        setPlain(*synth, "pB.voice.env2Target", 0.0f);
        setPlain(*synth, "pB.voice.env2ToP1", b);
        return synth;
    }

    /** Takes out every setting 0.23.0 added (each step's accent), as an older version wrote its state. */
    void withoutNewSettings(juce::XmlElement& parameters)
    {
        juce::Array<juce::XmlElement*> later;
        for (auto* param : parameters.getChildWithTagNameIterator("PARAM"))
            if (param->getStringAttribute("id").contains(".step.accent"))
                later.add(param);
        for (auto* param : later)
            parameters.removeChildElement(param, true);
    }

    /** The project state of `synth`, as the version before 0.23.0 wrote it when `older`. */
    juce::MemoryBlock projectOf(SynthAudioProcessor& synth, bool older)
    {
        juce::MemoryBlock block;
        synth.getStateInformation(block);
        auto xml = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        if (xml == nullptr || ! older)
            return block;
        xml->setAttribute("formatVersion", SynthAudioProcessor::stateFormatVersion() - 1);
        for (auto* parameters : xml->getChildIterator())
            withoutNewSettings(*parameters);
        juce::MemoryBlock out;
        juce::AudioProcessor::copyXmlToBinary(*xml, out);
        return out;
    }
}
}

class Release0230Tests final : public juce::UnitTest
{
public:
    Release0230Tests() : juce::UnitTest("0.23.0: EG int's curve towards pitch, an older sound converted on load; each step's accent", "Plugin") {}

    void runTest() override
    {
        curveValues();
        olderProject();
        ownProject();
        olderSavedSound();
        olderDiodes();
    }

private:
    /** Every EG int an older sound can hold, by the parameter's own steps: its converted amount plays it to the bit. */
    R230_TEST_APART void curveValues()
    {
        beginTest("egIntForCurve: the amount whose curve, through the parameter's round trip, is the old amount; 2001 values");
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto* p = synth->getValueTreeState().getParameter("pA.voice.env2ToP1");
        expect(p != nullptr);
        if (p == nullptr)
            return;
        const auto asPlayed = [p](float v) { return p->convertFrom0to1(p->convertTo0to1(v)); };
        int exact = 0, near = 0;
        double worst = 0.0;
        for (int i = -1000; i <= 1000; ++i)
        {
            const float old = asPlayed(static_cast<float>(i) / 1000.0f);
            const float now = coolsynth::presets::egIntForCurve(old, asPlayed);
            const float played = coolsynth::synth::v3::egIntPitchCurve(asPlayed(now));
            if (played == old)
                ++exact;
            else
                ++near;
            worst = std::max(worst, std::abs(static_cast<double>(played) - static_cast<double>(old)));
        }
        logMessage(juce::String(exact) + " of 2001 to the bit, " + juce::String(near) + " nearest; the largest difference "
                   + juce::String(worst * 4800.0, 6) + " cents");
        expect(worst * 4800.0 < 0.001, "under a thousandth of a cent: " + juce::String(worst * 4800.0, 6));
        expectEquals(coolsynth::presets::egIntForCurve(0.25f, asPlayed), 0.5f, "0.25 is 0.5 on the curve");
        expectEquals(coolsynth::presets::egIntForCurve(-0.25f, asPlayed), -0.5f, "and downwards");
        expectEquals(coolsynth::presets::egIntForCurve(0.0f, asPlayed), 0.0f);
    }

    R230_TEST_APART void olderProject()
    {
        beginTest("a project saved before 0.23.0: layer A on Pitch at 25 % loads at 50 %, the same 12 semitones; layer B on Cutoff keeps 30 %");
        auto made = r230::maker(0.25f, 0.3f);
        const auto project = r230::projectOf(*made, true);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(project.getData(), static_cast<int>(project.getSize()));
        expectEquals(synth->takeStateNotice(), juce::String(), "loaded without a notice");
        expectWithinAbsoluteError(r230::plainOf(*synth, "pA.voice.env2ToP1"), 0.5f, 1.0e-6f, "Pitch: on the curve");
        expectWithinAbsoluteError(r230::plainOf(*synth, "pB.voice.env2ToP1"), 0.3f, 1.0e-6f, "Cutoff: as it was");
        expectEquals(r230::plainOf(*synth, "pA.step.accent3"), 0.0f, "an older save: no step accented");
    }

    R230_TEST_APART void ownProject()
    {
        beginTest("this version's project: EG int and the step accents as saved, nothing converted twice");
        auto made = r230::maker(0.5f, 0.3f);
        r230::setPlain(*made, "pA.step.accent3", 1.0f);
        r230::setPlain(*made, "pB.step.accent16", 1.0f);
        const auto project = r230::projectOf(*made, false);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(project.getData(), static_cast<int>(project.getSize()));
        expectWithinAbsoluteError(r230::plainOf(*synth, "pA.voice.env2ToP1"), 0.5f, 1.0e-6f, "as saved, not 0.707");
        expectEquals(r230::plainOf(*synth, "pA.step.accent3"), 1.0f, "A step 3 accented");
        expectEquals(r230::plainOf(*synth, "pB.step.accent16"), 1.0f, "B step 16 accented");
        expectEquals(r230::plainOf(*synth, "pA.step.accent4"), 0.0f, "A step 4 not");
    }

    R230_TEST_APART void olderSavedSound()
    {
        beginTest("a saved sound of format 24 (0.22.0's) loads, its EG int on Pitch converted; the file stays as it was");
        auto made = r230::maker(-0.25f, 0.3f);
        juce::MemoryBlock block;
        made->getStateInformation(block);
        auto xml = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
        expect(xml != nullptr);
        if (xml == nullptr)
            return;
        auto* parameters = xml->getChildByName(made->getParameterStateTypeName());
        expect(parameters != nullptr, "the parameter state");
        if (parameters == nullptr)
            return;
        r230::withoutNewSettings(*parameters);
        auto patch = coolsynth::presets::createWrappedPatchXml(*parameters, made->getParameterStateTypeName());
        patch->setAttribute("formatVersion", 24);
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getChildFile("coolsynth-0230-older").getChildFile("Older Pitch.cspatch");
        (void) file.getParentDirectory().createDirectory();
        expect(patch->writeTo(file), "written");
        const auto before = file.loadFileAsString();
        auto synth = std::make_unique<SynthAudioProcessor>();
        expect(synth->loadMySound(file), "loaded");
        expectWithinAbsoluteError(r230::plainOf(*synth, "pA.voice.env2ToP1"), -0.5f, 1.0e-6f, "Pitch downwards: on the curve");
        expectWithinAbsoluteError(r230::plainOf(*synth, "pB.voice.env2ToP1"), 0.3f, 1.0e-6f, "Cutoff: as it was");
        expectEquals(file.loadFileAsString(), before, "the file untouched");
        (void) file.getParentDirectory().deleteRecursively();
    }

    R230_TEST_APART void olderDiodes()
    {
        beginTest("a project of 0.22.0's form: a Diode with a leftover fifth value loads on LP; a Ladder keeps its second mode; this version's Diode keeps BP");
        auto made = std::make_unique<SynthAudioProcessor>();
        made->setCurrentProgram(juce::jmax(0, r230::soundNamed("Basic Saw")));
        auto* type1 = dynamic_cast<juce::AudioParameterChoice*>(made->getValueTreeState().getParameter("pA.p1.type"));
        expect(type1 != nullptr);
        if (type1 == nullptr)
            return;
        const int diode = type1->choices.indexOf("Diode"), ladder = type1->choices.indexOf("Ladder");
        expect(diode >= 0 && ladder >= 0, "Diode and Ladder in the list");
        r230::setPlain(*made, "pA.p1.type", static_cast<float>(diode));
        r230::setPlain(*made, "pA.p2.type", static_cast<float>(ladder));
        // as an older version held them: the fifth values left over, written into the state below
        const auto older = r230::projectOf(*made, true);
        auto xml = juce::AudioProcessor::getXmlFromBinary(older.getData(), static_cast<int>(older.getSize()));
        expect(xml != nullptr);
        if (xml == nullptr)
            return;
        for (auto* parameters : xml->getChildIterator())
            for (auto* param : parameters->getChildWithTagNameIterator("PARAM"))
            {
                const auto id = param->getStringAttribute("id");
                if (id == "pA.p1.p5")
                    param->setAttribute("value", 1.0); // a Diode's leftover: HP as 0.23.0 reads it
                else if (id == "pA.p2.p5")
                    param->setAttribute("value", 1.0 / 3.0); // the Ladder's second mode, LP12
            }
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(*xml, block);
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        expectEquals(synth->getValueTreeState().getParameter("pA.p1.p5")->getCurrentValueAsText(), juce::String("LP"), "the Diode on LP");
        expectWithinAbsoluteError(synth->getValueTreeState().getParameter("pA.p2.p5")->getValue(), 1.0f / 3.0f, 1.0e-4f, "the Ladder as saved");

        r230::setPlain(*made, "pA.p1.p5", 0.5f); // BP, the middle stop
        const auto own = r230::projectOf(*made, false);
        auto again = std::make_unique<SynthAudioProcessor>();
        again->setStateInformation(own.getData(), static_cast<int>(own.getSize()));
        expectEquals(again->getValueTreeState().getParameter("pA.p1.p5")->getCurrentValueAsText(), juce::String("BP"), "this version's Diode as saved");
    }
};

static Release0230Tests release0230Tests;

class Release0230SnapshotTests final : public juce::UnitTest
{
public:
    Release0230SnapshotTests() : juce::UnitTest("PanelSnapshot (0.23.0): the EG card's fourth Target, the steps' accents, the Diode's Mode", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    /** The board whole, and the card `cardName` three times the size; panel-0230-*.png beside the test program. */
    void shoot(PanelEditor& panel, const juce::String& name, int look, const juce::String& cardName)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto suffix = look == 0 ? juce::String("-fresh") : juce::String();
        const auto write = [&](const juce::Image& image, const juce::String& file)
        {
            const auto f = folder.getChildFile(file);
            f.deleteFile();
            juce::FileOutputStream out(f);
            juce::PNGImageFormat().writeImageToStream(image, out);
            expect(image.isValid(), file);
        };
        write(board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f), "panel-0230-" + name + suffix + ".png");
        if (auto* c = board.map().find(cardName))
            write(board.createComponentSnapshot(board.getLocalArea(c->getParentComponent(), c->getBounds()).expanded(4), true, 3.0f),
                  "panel-0230-" + name + "-card" + suffix + ".png");
        else
            expect(false, cardName + " found");
    }

    void pictures(int look)
    {
        beginTest(juce::String("panel-0230-eg-target, -steps, -diode-bp") + (look == 0 ? " (Fresh)" : " (Ice)"));
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, r230::soundNamed("Basic Arp")));
        synth->getViewState().macrosOpen = true;
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        coolsynth::panel::focus::forgetForTesting();
        auto& view = synth->getViewState();
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        panel->board().setSkin(look, true);
        if (! view.lidOpen)
            (void) panel->clickForMcp("lid");
        (void) panel->clickForMcp("tab.layerA");
        panel->board().pointAtForTesting(nullptr);

        // the EG card's Target on its last stop (0.31.0: the third, Cutoff + Pitch; 0.23.0's fourth before)
        r230::setPlain(*synth, "pA.voice.env2Target", 2.0f);
        r230::setPlain(*synth, "pA.voice.env2ToP1", 0.5f);
        shoot(*panel, "eg-target", look, "card.A.EG");
        const auto line = [&](const juce::String& name)
        {
            for (const auto& e : panel->board().map().all())
                if (e.name == name)
                    return e.valueText ? e.valueText() : juce::String();
            return juce::String("(not in the map)");
        };
        logMessage("card.A.EG.knob.4: " + line("card.A.EG.knob.4"));
        expect(line("card.A.EG.knob.4").contains("Target = Cutoff + Pitch"), line("card.A.EG.knob.4"));

        // the step sequencer, steps 1, 5 and 9 accented and step 3 sliding
        (void) panel->clickForMcp("source.add", std::nullopt, "Step Seq");
        panel->frameNow();
        for (const int step : { 1, 5, 9 })
            logMessage("modrow.step." + juce::String(step) + ".accent: " + panel->clickForMcp("modrow.step." + juce::String(step) + ".accent"));
        r230::setPlain(*synth, "pA.step.slide3", 1.0f);
        expectEquals(r230::plainOf(*synth, "pA.step.accent5"), 1.0f, "step 5 accented by its foot's name");
        shoot(*panel, "steps", look, "modrow");
        logMessage("modrow.step.5: " + line("modrow.step.5"));

        // the Diode on P1, its Mode on BP
        if (auto* type = dynamic_cast<juce::AudioParameterChoice*>(synth->getValueTreeState().getParameter("pA.p1.type")))
            r230::setPlain(*synth, "pA.p1.type", static_cast<float>(type->choices.indexOf("Diode")));
        r230::setPlain(*synth, "pA.p1.p5", 0.5f);
        r230::setPlain(*synth, "pA.p1.p2", 0.6f);
        shoot(*panel, "diode-bp", look, "card.A.P1");
        for (int k = 1; k <= 4; ++k)
            logMessage("card.A.P1.knob." + juce::String(k) + ": " + line("card.A.P1.knob." + juce::String(k)));

        // Preferences in the app: MIDI clock in, its three choices, its row clear of the others; a click by name
        synth->actAsAppForTesting(true);
        bool mcpOn = false;
        synth->showAudioSettings = [] {};
        synth->chooseMcpServer = [&mcpOn](bool on) { mcpOn = on; };
        synth->mcpServerOn = [&mcpOn] { return mcpOn; };
        synth->mcpServerStatus = [] { return juce::String("Off"); };
        panel->showPreferences();
        panel->frameNow();
        const auto rows = panel->board().prefs().rows();
        juce::StringArray labels;
        const coolsynth::panel::Prefs::Row* clockRow = nullptr;
        for (const auto& row : rows)
        {
            labels.add(row.label + " (" + juce::String(row.column) + ")");
            if (row.label == "MIDI clock in")
                clockRow = &row;
        }
        logMessage("Preferences' rows: " + labels.joinIntoString(", "));
        expect(clockRow != nullptr, "MIDI clock in among the rows");
        if (clockRow != nullptr)
        {
            for (const auto& row : rows)
                if (&row != clockRow && row.column == clockRow->column)
                    expect(! row.area.intersects(clockRow->area), "MIDI clock in clear of " + row.label);
            expect(panel->board().prefs().columnArea(clockRow->column).contains(clockRow->area), "inside its column");
            logMessage("its line: " + clockRow->says);
        }
        const auto said = panel->clickForMcp("prefs.clock.tempo");
        expect(said.startsWith("Clicked") && synth->midiClockIn() == 1, "prefs.clock.tempo: " + said);
        shoot(*panel, "prefs-clock", look, "prefs.clock.transport");
        (void) panel->clickForMcp("prefs.clock.transport"); // back to the default, Tempo + Start/Stop
        synth->actAsAppForTesting(false);
        editor.reset();
    }
};

static Release0230SnapshotTests release0230SnapshotTests;
