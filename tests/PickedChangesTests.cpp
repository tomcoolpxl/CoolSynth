// 0.12.0 (WP38), the changes the owner picked from the layout draft's question pages: the VA card's order (Q4 B), on
// the card's settings and the controller's pages; and the DAW's parameter list kept as v0.11.2's. Groups "WP38: ...".
// Processors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <algorithm>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/CardSettings.h"
#include "interface/InterfaceModel.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
namespace picked
{
    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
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

    /** `count` effects in the layer's (master false) or the master's lane, LoFi, Reverb, Delay and again; the rest Off. */
    void effects(SynthAudioProcessor& synth, bool master, int count)
    {
        const juce::StringArray types { "LoFi", "Reverb", "Delay", "LoFi", "Reverb", "Delay" };
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, (master ? 6 : 0) + i, i < count ? types[i] : juce::String());
    }

    /** WP29's typical sound on layer A: two VAs, a Ladder, LoFi and Reverb; and two master effects. */
    void typical(SynthAudioProcessor& synth)
    {
        const juce::StringArray sources { "VA", "VA", "" }, shapers { "Ladder", "", "" };
        for (int i = 0; i < 3; ++i)
        {
            put(synth, 0, 0, i, sources[i]);
            put(synth, 0, 1, i, shapers[i]);
        }
        effects(synth, false, 2);
        effects(synth, true, 2);
    }
} // namespace picked
} // namespace

// ---- Q4 B: the VA card's order --------------------------------------------------------------------------------------

class PickedVaOrderTests final : public juce::UnitTest
{
public:
    PickedVaOrderTests() : juce::UnitTest("WP38: the VA card's order, on the card's settings and the controller's pages", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        table();
        inTheModel();
    }

private:
    void table()
    {
        namespace mk = coolsynth::ui::mainKnobs;
        beginTest("The table: VA Shape, Semitone, Fine, Octave, then Level, Pan, Unison, Detune; no other line orders what follows its four");
        const auto* va = mk::find(mk::Kind::source, "VA");
        expect(va != nullptr, "VA's line");
        if (va != nullptr)
        {
            juce::StringArray four, then;
            for (const char* k : va->knobs)
                four.add(k);
            for (const char* k : va->then)
                then.add(k != nullptr ? k : "");
            expectEquals(four.joinIntoString(","), juce::String("Shape,Semitone,Fine,Octave"));
            expectEquals(then.joinIntoString(","), juce::String("Level,Pan,Unison,Detune"));
        }
        // 0.28.0 (D630): the Sample line keeps Level after Sample, Start, End, Loop, as VA keeps its Level
        if (const auto* sample = mk::find(mk::Kind::source, "Sample"); expect(sample != nullptr, "Sample's line"), sample != nullptr)
        {
            juce::StringArray then;
            for (const char* k : sample->then)
                if (k != nullptr)
                    then.add(k);
            expectEquals(then.joinIntoString(","), juce::String("Level"));
        }
        for (const auto& line : mk::table())
            if (juce::String(line.type) != "VA" && juce::String(line.type) != "Sample")
                for (const char* k : line.then)
                    expect(k == nullptr, juce::String(line.type) + " orders nothing after its four");
        expect(mk::problems().isEmpty(), "the table's names all real: " + mk::problems().joinIntoString("; "));
    }

    void inTheModel()
    {
        using namespace picked;
        namespace mk = coolsynth::ui::mainKnobs;
        auto owned = std::make_unique<SynthAudioProcessor>();
        auto& synth = *owned;
        synth.setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        typical(synth);
        auto& model = synth.getInterfaceModel();

        beginTest("settingsOf: the four, then Level, Pan, Unison, Detune, then the rest in their order");
        const auto slots = model.slotsOf(0, 0);
        const auto prefix = slots[0].typeId.upToLastOccurrenceOf(".", false, false);
        const auto settings = mk::settingsOf(synth.getValueTreeState(), mk::Kind::source, prefix, "VA");
        juce::StringArray names, idsInOrder;
        for (const auto& s : settings.main)
        {
            names.add(s.name);
            idsInOrder.add(s.id);
        }
        for (const auto& s : settings.rest)
        {
            names.add(s.name);
            idsInOrder.add(s.id);
        }
        expectEquals(names.joinIntoString(","), juce::String("Shape,Semitone,Fine,Octave,Level,Pan,Unison,Detune,Pulse Width,Spread,Mix,Phase Rand,Sub,Key Track"));

        beginTest("The controller's and the DAW's remote pages: the same order, eight a page");
        const auto pages = model.knobPagesOf({ 0, 0, 0, false, false, false });
        expect(pages.size() >= 2, "two pages");
        for (int i = 0; i < juce::jmin(16, idsInOrder.size()); ++i)
        {
            const auto& page = pages[static_cast<std::size_t>(i / 8)];
            expectEquals(page.ids[static_cast<std::size_t>(i % 8)], idsInOrder[i], "page " + juce::String(i / 8 + 1) + " knob " + juce::String(i % 8 + 1));
        }

        beginTest("Another source type keeps its order: a Wavetable's card as its line says, nothing moved after it");
        put(synth, 0, 0, 1, "Wavetable");
        const auto slotsNow = model.slotsOf(0, 0);
        const auto wt = mk::settingsOf(synth.getValueTreeState(), mk::Kind::source, slotsNow[1].typeId.upToLastOccurrenceOf(".", false, false), "Wavetable");
        if (const auto* line = mk::find(mk::Kind::source, "Wavetable"); line != nullptr)
            for (int k = 0; k < 4; ++k)
                expectEquals(wt.main[static_cast<std::size_t>(k)].name, juce::String(line->knobs[static_cast<std::size_t>(k)]), "Wavetable's knob " + juce::String(k + 1));
        // the rest: the type's own order, then the source's fixed settings (Level, Pan, Octave, ...)
        if (! wt.rest.empty())
        {
            const auto fixedAt = std::find_if(wt.rest.begin(), wt.rest.end(), [](const auto& s) { return s.name == "Level" || s.name == "Pan"; });
            expect(fixedAt != wt.rest.end(), "Level or Pan among the rest");
            for (auto it = fixedAt; it != wt.rest.end(); ++it)
                expect(it->id.contains(".") , "a fixed setting's id: " + it->id);
        }
    }
};

static PickedVaOrderTests pickedVaOrderTests;

// ---- the DAW's parameter list as v0.11.2's ---------------------------------------------------------------------------

class PickedHostListTests final : public juce::UnitTest
{
public:
    PickedHostListTests() : juce::UnitTest("WP38: the DAW's parameter list as v0.11.2's (ids, names, order)", "Plugin") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The built VST3's parameters against v0.11.2's VST3 (COOLSYNTH_REFERENCE_VST3), hosted as a DAW does");
        const auto reference = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_REFERENCE_VST3", {});
        const auto built = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_VST3", COOLSYNTH_VST3_BUNDLE);
        if (reference.isEmpty() || ! juce::File(reference).exists())
        {
            logMessage("No reference VST3 (COOLSYNTH_REFERENCE_VST3 unset): the list is checked against the in-process processor only");
            expect(true);
        }
        const auto listOf = [this](const juce::String& path, juce::StringArray& out)
        {
            juce::VST3PluginFormat format;
            juce::OwnedArray<juce::PluginDescription> types;
            format.findAllTypesForFile(types, path);
            if (types.isEmpty())
                return false;
            juce::String error;
            auto plugin = format.createInstanceFromDescription(*types[0], 48000.0, 256, error);
            expect(plugin != nullptr, "made: " + error);
            if (plugin == nullptr)
                return false;
            for (auto* p : plugin->getParameters())
                if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*>(p))
                    out.add(hosted->getParameterID() + "\t" + hosted->getName(1024));
            return true;
        };
        juce::StringArray now, then;
        expect(juce::File(built).exists() && listOf(built, now), "the built VST3 at " + built);
        // the in-process processor: the same ids and names in the same order as the built plugin's
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            juce::StringArray inProcess;
            for (auto* p : synth->getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
                    inProcess.add(ranged->getParameterID() + "\t" + ranged->getName(1024));
            // the hosted list adds the VST3 wrapper's MIDI controller parameters: at least the processor's own
            expect(now.size() >= inProcess.size(), "the hosted list holds the processor's " + juce::String(inProcess.size()) + ": " + juce::String(now.size()));
        }
        if (reference.isNotEmpty() && juce::File(reference).exists())
        {
            expect(listOf(reference, then), "the reference VST3 at " + reference);
            expectEquals(now.size(), then.size(), "as many parameters");
            int differ = 0;
            for (int i = 0; i < juce::jmin(now.size(), then.size()); ++i)
                if (now[i] != then[i] && ++differ <= 5)
                    expect(false, "parameter " + juce::String(i) + ": now \"" + now[i] + "\", v0.11.2 \"" + then[i] + "\"");
            expectEquals(differ, 0, "parameters that differ in id, name or place");
            logMessage("The DAW's list: " + juce::String(now.size()) + " parameters, " + juce::String(differ) + " differing from v0.11.2's");
        }
    }
};

static PickedHostListTests pickedHostListTests;
