// 0.22.0 (D591, D597): the wheel's Layer LFO row listed at 0, Voice LFO 1 and 2, a saved sound's kind outside the
// Save box and a program change at the app's own input. Processors on the heap, each check in a member function of its
// own (MSVC Debug frames).

#include <memory>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/Modulators.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"

namespace
{
namespace r220
{
    namespace pv = coolsynth::parameters::v3;

    int soundNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    /** A processor with a sound loaded. */
    std::unique_ptr<SynthAudioProcessor> open(const juce::String& sound = "Basic Arp")
    {
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        return synth;
    }
}
}

class Release0220Tests final : public juce::UnitTest
{
public:
    Release0220Tests() : juce::UnitTest("0.22.0: the wheel's row, the Voice LFO names, a kind and a program change", "Interface") {}

    void runTest() override
    {
        wheelRow();
        names();
        kindAndProgram();
    }

private:
    void wheelRow()
    {
        beginTest("the wheel's Layer LFO row in the fixed rows at 0 too, so it can be found");
        auto synth = r220::open("Supersaw");
        const auto& rows = synth->getModRoutings().rows();
        int found = 0;
        for (const auto& r : rows)
            if (r.kind == coolsynth::ui::RoutingRow::Kind::builtIn && r.source == static_cast<int>(coolsynth::synth::v3::ModSource::wheel) && r.targetType == "Layer LFO 1")
                ++found;
        expectEquals(found, 2, "one per layer");
    }

    void names()
    {
        beginTest("each note's LFOs are Voice LFO 1 and 2 in the editor; the DAW's names stay; the engine's names still read");
        auto synth = r220::open();
        auto& routings = synth->getModRoutings();
        expectEquals(routings.sourceName(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo1)), juce::String("Voice LFO 1"));
        expectEquals(routings.sourceName(0, static_cast<int>(coolsynth::synth::v3::ModSource::lfo2)), juce::String("Voice LFO 2"));
        for (const auto& s : coolsynth::ui::sources::all())
            if (s.key == "lfo1" || s.key == "lfo2")
                expect(s.name.startsWith("Voice LFO "), s.name);
        // 0.31.0: the host's choices take the editor's words too; the code before it is kept apart
        expect(r220::pv::modSourceNames().contains("Voice LFO 1") && r220::pv::modSourceCodes().contains("LFO 1"), "the host's choice reads Voice LFO 1");
    }

    void kindAndProgram()
    {
        beginTest("a factory sound's kind is not set from the row menu; a program change at the app's input loads that sound");
        auto synth = r220::open();
        auto& model = synth->getInterfaceModel();
        expect(! model.setSoundKind(0, "Bass"), "a factory sound has no file to hold a kind");
        const int supersaw = r220::soundNamed("Supersaw");
        synth->actAsAppForTesting(false);
        synth->hearProgramChange(supersaw);
        expect(! synth->followProgramChange(), "a plugin leaves program changes to its host");
        synth->actAsAppForTesting(true);
        synth->hearProgramChange(supersaw);
        expect(synth->followProgramChange(), "the app loads it");
        expectEquals(synth->getCurrentProgram(), supersaw, "Supersaw playing");
        // the bank holds more than MIDI's 128 programs, so every number names a place: the last, 128, too
        synth->hearProgramChange(127);
        expect(synth->followProgramChange(), "program 128 followed");
        expectEquals(synth->getCurrentProgram(), 127, "the 128th place");
        synth->actAsAppForTesting(false);
    }
};

static Release0220Tests release0220Tests;
