// The app's tempo with Tap and the opening (0.9.5, D474, docs/design/interface-packages/WP19-playing-without-a-keyboard-proposals.md
// Parts 2 and 3; U7's interface part, TODO 25, D235; TODO 63). Each test was run before its piece was built and seen
// failing. Group "Interface"; one UnitTest class each, the processors on the heap (MSVC Debug frames).

#include <memory>

#include "interface/TapTempo.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"

namespace
{
    int presetNamed(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    // the tempo the arp and the synced LFOs and delays follow with no host tempo: the app's own in the app
    float tempoParameter(SynthAudioProcessor& synth) { return synth.internalTempo(); }
}

class TapTempoTests final : public juce::UnitTest
{
public:
    TapTempoTests() : juce::UnitTest("Tempo (0.9.5): Tap, two taps then the last four, a pause starts again", "Interface") {}

    void runTest() override
    {
        beginTest("Two taps set it; then the average of the last four; two seconds' pause starts again; 40 to 240");
        coolsynth::ui::TapTempo tap;
        expect(! tap.tap(0.0).has_value(), "one tap sets nothing");
        expectWithinAbsoluteError(*tap.tap(500.0), 120.0, 0.001, "two taps: 120");
        expectWithinAbsoluteError(*tap.tap(900.0), 60000.0 / 450.0, 0.001, "three: their two intervals' average");
        (void) tap.tap(1300.0);
        expectWithinAbsoluteError(*tap.tap(1700.0), 150.0, 0.001, "five: the last four, 400 ms apart: 150");
        expectEquals(static_cast<int>(tap.count()), 4);
        expect(! tap.tap(3800.0).has_value(), "a pause of 2 s or more: a new run");
        expectWithinAbsoluteError(*tap.tap(3900.0), 240.0, 0.001, "100 ms apart: held at 240");
        expect(! tap.tap(6000.0).has_value());
        expectWithinAbsoluteError(*tap.tap(7900.0), 40.0, 0.001, "1.9 s apart: held at 40");
    }
};

static TapTempoTests tapTempoTests;

class AppTempoTests final : public juce::UnitTest
{
public:
    AppTempoTests() : juce::UnitTest("Tempo (0.9.5): the app's tempo, kept through loads", "Interface") {}

    void runTest() override
    {
        beginTest("The app: loads keep its tempo");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->actAsAppForTesting(true);
        synth->chooseAppTempo(97.0);
        expectWithinAbsoluteError(tempoParameter(*synth), 97.0f, 0.01f, "the app tempo is the tempo");
        synth->loadSound(presetNamed("Quill Tines"));
        expectWithinAbsoluteError(tempoParameter(*synth), 97.0f, 0.01f, "a whole sound's load keeps it (Quill Tines saved 160)");
        synth->loadSound(presetNamed("Mandola Haze"));
        expectWithinAbsoluteError(tempoParameter(*synth), 97.0f, 0.01f, "a sound with its arp on keeps it too (saved 100)");
        expect(! synth->isPatchDirty(), "and the sound is not edited by it");

        beginTest("The app's tempo is held to 40 .. 240");
        synth->chooseAppTempo(500.0);
        expectWithinAbsoluteError(synth->appTempo(), 240.0, 0.001, "held to 240");
        synth->chooseAppTempo(5.0);
        expectWithinAbsoluteError(synth->appTempo(), 40.0, 0.001, "and to 40");
        synth->chooseAppTempo(120.0);
        expectWithinAbsoluteError(tempoParameter(*synth), 120.0f, 0.01f, "the app tempo is the tempo");
    }
};

static AppTempoTests appTempoTests;

class OpeningTests final : public juce::UnitTest
{
public:
    OpeningTests() : juce::UnitTest("Opening (0.9.5): the first start's line, Quill Tines first", "Interface") {}

    void runTest() override
    {
        beginTest("The start sound is Atelier's Quill Tines, RESET SOUND's too; 0.9.0's program numbers stay");
        expectEquals(juce::String(SynthAudioProcessor::startSoundName), juce::String("Quill Tines"));
        const int start = SynthAudioProcessor::startSoundIndex();
        expect(start >= 0);
        if (start >= 0)
        {
            expectEquals(coolsynth::presets::getFactoryPreset(start).category, juce::String("Atelier"));
            expectEquals(coolsynth::presets::getFactoryPreset(start).kind, juce::String("Keys"));
        }
        expectEquals(presetNamed("Reese"), 122, "Reese keeps its program number (K17)");
    }
};

static OpeningTests openingTests;
