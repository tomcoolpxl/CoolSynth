#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

#include "parameters/v3/SlotParameters.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/BankFile.h"
#include "presets/FactoryPresets.h"

namespace
{
    using coolsynth::presets::BankPreset;
    using coolsynth::presets::parseBankFile;

    juce::String entryText(const BankPreset& preset, const juce::String& id)
    {
        for (const auto& entry : preset.entries)
            if (entry.parameterId == id)
                return entry.text;
        return "<missing>";
    }

    float rawValue(SynthAudioProcessor& processor, const juce::String& id)
    {
        return processor.getValueTreeState().getRawParameterValue(id)->load();
    }
}

class V3BankTests final : public juce::UnitTest
{
public:
    V3BankTests() : juce::UnitTest("V3 bank files", "V3") {}

    void runTest() override
    {
        beginTest("parse_maps_slots_envelopes_and_effects_to_parameter_ids");
        {
            const auto parsed = parseBankFile(R"(
# a comment line
[Reese]
room = Main Stage
g1 = VA shape=saw oct=-1 fine=+6 level=0.8   # trailing comment
p1 = Ladder cutoff=800 res=0.2 mode=lp12
env1 = attack=5 decay=200 sustain=1 release=120 loop=off
voice = env2ToP1=0.1 glide=15
play = mode=legato priority=low
arp = on rate=1/16 pattern=up/down
f1 = Drive amount=0.15 mix=0.8
f2 = Reverb size=0.6
master = -6
)", "test.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            expectEquals(static_cast<int>(parsed.presets.size()), 1);
            const auto& preset = parsed.presets.front();
            expect(preset.name == "Reese");
            expect(preset.category == "Main Stage");
            expect(preset.sourceFile == "test.csbank");
            expect(entryText(preset, "pA.g1.type") == "VA");
            expect(entryText(preset, "pA.g1.p1") == "saw");     // shape is the first VA parameter
            expect(entryText(preset, "pA.g1.oct") == "-1");
            expect(entryText(preset, "pA.g1.fine") == "+6");
            expect(entryText(preset, "pA.p1.type") == "Ladder");
            expect(entryText(preset, "pA.p1.p1") == "800");
            expect(entryText(preset, "pA.p1.p5") == "lp12");    // mode is the fifth ladder parameter
            expect(entryText(preset, "pA.env1.attack") == "5");
            expect(entryText(preset, "pA.env1.loop") == "off");
            expect(entryText(preset, "pA.voice.glide") == "15");
            expect(entryText(preset, "pA.play.priority") == "low");
            expect(entryText(preset, "arpEnabled") == "on", "'arp' is the sound's (D380)");
            expect(entryText(preset, "arpPattern") == "up/down");
            expect(entryText(preset, "arpRateDivision") == "1/16");
            expect(entryText(preset, "arpLayers") == "<missing>", "the arp's Layers at their default, A+B (0.31.0)");
            expect(entryText(preset, "f1.type") == "Drive");
            expect(entryText(preset, "f1.p1") == "0.15");      // amount is the drive's first value
            expect(entryText(preset, "f2.type") == "Reverb");
            expect(entryText(preset, "f2.p1") == "0.6");
            expect(entryText(preset, "masterGainDb") == "-6");
            expect(preset.entries.front().parameterId == "pA.g1.type"); // the type comes before its parameters
        }

        beginTest("a_slot_switched_off_in_a_bank_line_parses_loads_and_is_silent");
        {
            // Every slot takes on=off (WP10, D390); a sound that does not name it is on.
            const auto parsed = parseBankFile(R"([Off Slots]
room = Workshop
g1 = VA shape=saw level=0.8 on=off
p1 = Ladder cutoff=800 on=off
i2 = Chorus mix=0.3 on=off
f3 = Reverb size=0.6 on=off
)", "test.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            const auto& preset = parsed.presets.front();
            expectEquals(entryText(preset, "pA.g1.on"), juce::String("off"));
            expectEquals(entryText(preset, "pA.p1.on"), juce::String("off"));
            expectEquals(entryText(preset, "pA.i2.on"), juce::String("off"));
            expectEquals(entryText(preset, "f3.on"), juce::String("off"));
            expectEquals(entryText(preset, "pA.g2.on"), juce::String("<missing>"));

            auto processor = std::make_unique<SynthAudioProcessor>();
            coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), preset);
            auto& state = processor->getValueTreeState();
            for (const auto* id : { "pA.g1.on", "pA.p1.on", "pA.i2.on", "f3.on" })
                expectEquals(state.getParameter(id)->getCurrentValueAsText(), juce::String("Off"), id);
            for (const auto* id : { "pA.g2.on", "pB.p1.on", "f1.on" })
                expectEquals(state.getParameter(id)->getCurrentValueAsText(), juce::String("On"), id);
            expectEquals(state.getParameter("pA.g1.type")->getCurrentValueAsText(), juce::String("VA"), "its settings kept");

            // Its only source off: the sound is silent; on again, it plays.
            processor->setPlayConfigDetails(0, 2, 48000.0, 256);
            processor->prepareToPlay(48000.0, 256);
            juce::AudioBuffer<float> buffer(2, 256);
            const auto peakOver = [&](int blocks, bool key)
            {
                float peak = 0.0f;
                for (int b = 0; b < blocks; ++b)
                {
                    juce::MidiBuffer midi;
                    if (key && b == 0)
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
                    buffer.clear();
                    processor->processBlock(buffer, midi);
                    peak = std::max(peak, buffer.getMagnitude(0, 256));
                }
                return peak;
            };
            expect(peakOver(20, true) < 1.0e-6f, "a source switched off: silent");
            state.getParameter("pA.g1.on")->setValueNotifyingHost(1.0f);
            expect(peakOver(20, false) > 0.01f, "on again: it plays");
        }

        beginTest("effect_routes_by_key_or_number_from_part_wide_sources_only");
        {
            const auto parsed = parseBankFile(R"([Routed]
i1 = Delay time=300 feedback=0.4 mix=0.2
f1 = Reverb size=0.5 mix=0.2
fx = src=macro2 dst=f1.mix amount=0.3
fx = src=glfo1 dst=i1.p2 amount=0.1 via=macro4 curve=unipolar
fx = src=lfo1 dst=f1.mix amount=0.2
fx = src=macro1 dst=f2.mix amount=0.2
b.fx = src=macro1 dst=f1.size amount=0.1
fx = src=macro7 dst=f1.mix amount=0.1 via=macro8
)", "fx.csbank");
            for (const auto& e : parsed.errors)
                logMessage(e);
            expectEquals(parsed.errors.size(), 2, "a voice's LFO, and a slot that is Off");
            juce::StringArray entries;
            for (const auto& e : parsed.presets.front().entries)
                entries.add(e.parameterId + "=" + e.text);
            for (const auto* wanted : { "pA.fx1.src=Macro 2", "pA.fx1.dst=Master Effect 1 Param 3", "pA.fx1.amount=0.3", // 0.31.0: the panel's words
                                        "pA.fx2.src=Layer LFO 1", "pA.fx2.dst=Effect 1 Param 2", "pA.fx2.via=Macro 4", "pA.fx2.curve=unipolar",
                                        "pB.fx1.src=Macro 1", "pB.fx1.dst=Master Effect 1 Param 1",
                                        "pA.fx5.src=Macro 7", "pA.fx5.via=Macro 8" }) // 5 to 8 are part-wide too (D380)
                expect(entries.contains(wanted), juce::String("missing ") + wanted + " in " + entries.joinIntoString(", "));
        }

        beginTest("the_sounds_macro_names_one_to_eight_b_macros_refused_macro_5_to_8_as_sources_and_values");
        {
            // D380: one set of macros for the sound, one to eight names; "b.macros" is an error that says so
            const auto parsed = parseBankFile(R"([Named]
parts = layer
macros = names=Blare,Thickness,Swell,Shimmer
b.macros = names=Air,Grit,Bloom,Drift
mod = src=macro1 dst=p1.cutoff amount=0.2
[Short]
macros = names=One,Two
[Eight]
macros = names=A1,A2,A3,A4,B1,B2,B3,B4 macro5=0.5 macro8=0.25
mod = src=macro5 dst=p1.cutoff amount=0.3 via=macro8
[Nine]
macros = names=1,2,3,4,5,6,7,8,9
)", "names.csbank");
            for (const auto& e : parsed.errors)
                logMessage(e);
            expectEquals(parsed.errors.size(), 2, parsed.errors.joinIntoString("; "));
            expect(parsed.errors[0].contains("names.csbank:4") && parsed.errors[0].contains("one set of macros"), parsed.errors[0]);
            expect(parsed.errors[1].contains("names.csbank:12"), "nine names: " + parsed.errors[1]);
            const auto& named = parsed.presets[0];
            expectEquals(named.macroNames[0], juce::String("Blare"));
            expectEquals(named.macroNames[3], juce::String("Shimmer"));
            expect(named.macroNames[4].isEmpty(), "5 to 8 free");
            const auto& two = parsed.presets[1];
            expectEquals(two.macroNames[1], juce::String("Two"), "two names, the rest free");
            expect(two.macroNames[2].isEmpty());
            const auto& eight = parsed.presets[2];
            expectEquals(eight.macroNames[7], juce::String("B4"));
            expectEquals(entryText(eight, "macro5"), juce::String("0.5"), "a starting value for macro 5");
            expectEquals(entryText(eight, "macro8"), juce::String("0.25"));
            expectEquals(entryText(eight, "pA.mod1.src"), juce::String("Macro 5"), "macro 5 as a source");
            expectEquals(entryText(eight, "pA.mod1.via"), juce::String("Macro 8"), "and as 'scaled by'");
            expect(parsed.presets[3].macroNames[0].isEmpty(), "nine names: none taken");
        }

        beginTest("parse_reports_unknown_settings_with_file_and_line");
        {
            const auto parsed = parseBankFile(R"(room = Nowhere
[Broken]
g1 = Granular position=0.5
g2 = VA wobble=3
p1 = Ladder cutoff
envelope = attack=5
delay = on time=300
)", "broken.csbank");
            for (const auto& e : parsed.errors)
                logMessage(e);
            expectEquals(parsed.errors.size(), 6);
            expect(parsed.errors[0].startsWith("broken.csbank:1:"));
            expect(parsed.errors[1].contains(":3:") && parsed.errors[1].contains("Granular"));
            expect(parsed.errors[2].contains(":4:") && parsed.errors[2].contains("wobble"));
            expect(parsed.errors[3].contains(":5:"));
            expect(parsed.errors[4].contains(":6:") && parsed.errors[4].contains("envelope"));
            expect(parsed.errors[5].contains(":7:") && parsed.errors[5].contains("f1 = delay")); // the fixed effects are slots now
        }

        beginTest("apply_loads_type_defaults_and_reads_values_through_the_parameters");
        {
            const auto parsed = parseBankFile(R"([Layered]
room = Workshop
g2 = VA level=0.5
p1 = Ladder mode=hp12 cutoff=140 res=0.25
play = mode=legato voices=6
arp = on rate=1/8T
master = -7.5
)", "layered.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));

            auto processor = std::make_unique<SynthAudioProcessor>();
            const auto problems = coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), parsed.presets.front());
            expect(problems.isEmpty(), problems.joinIntoString("\n"));

            expectEquals(static_cast<int>(rawValue(*processor, "pA.g2.type")), 1);              // VA
            expectWithinAbsoluteError(rawValue(*processor, "pA.g2.p1"), 2.0f / 3.0f, 1.0e-5f);  // VA's default shape: saw, not the empty slot's 0
            expectWithinAbsoluteError(rawValue(*processor, "pA.g2.level"), 0.5f, 1.0e-6f);
            expectWithinAbsoluteError(rawValue(*processor, "pA.p1.p2"), 0.25f, 1.0e-6f);        // res=0.25: a bare fraction, not a percent
            expectWithinAbsoluteError(rawValue(*processor, "pA.p1.p5"), 1.0f, 1.0e-6f);          // HP12 is the last mode
            expectWithinAbsoluteError(rawValue(*processor, "pA.p1.p1"), std::log(140.0f / 20.0f) / std::log(1000.0f), 1.0e-4f);
            expectEquals(static_cast<int>(rawValue(*processor, "pA.play.mode")), 2);            // Legato
            expectEquals(static_cast<int>(rawValue(*processor, "pA.play.voices")), 6);
            expectEquals(static_cast<int>(rawValue(*processor, "arpEnabled")), 1);                // the sound's arp (D380)
            expectEquals(static_cast<int>(rawValue(*processor, "arpRateDivision")), 7);           // 1/8T (0.29.0's Div order)
            expectWithinAbsoluteError(rawValue(*processor, "masterGainDb"), -7.5f, 1.0e-3f);
            expectEquals(static_cast<int>(rawValue(*processor, "pA.g1.type")), 1);              // untouched: back to its default
        }

        beginTest("apply_reports_values_it_cannot_read");
        {
            const auto parsed = parseBankFile(R"([Wrong]
g1 = VA shape=wobble
p1 = Ladder cutoff=50000
play = mode=sideways
env1 = loop=maybe attack=abc
)", "wrong.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            auto processor = std::make_unique<SynthAudioProcessor>();
            const auto problems = coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), parsed.presets.front());
            for (const auto& p : problems)
                logMessage(p);
            expectEquals(problems.size(), 5);
        }

        beginTest("an_envelopes_times_is_a_setting_like_its_others");
        {
            // Times (D382): parsed into its parameter and read back as written; a sound that does not name it has 1.
            const auto parsed = parseBankFile(R"([Stretched]
env1 = attack=5 times=2
env3 = times=0.5
b.env2 = times=4
genv = attack=4000 times=8
)", "times.csbank");
            expect(parsed.errors.isEmpty(), parsed.errors.joinIntoString("\n"));
            const auto& preset = parsed.presets.front();
            expect(entryText(preset, "pA.env1.times") == "2");
            expect(entryText(preset, "pA.env3.times") == "0.5");
            expect(entryText(preset, "pB.env2.times") == "4");
            expect(entryText(preset, "pA.genv.times") == "8", "the global envelope's Times (D388)");
            auto processor = std::make_unique<SynthAudioProcessor>();
            const auto problems = coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), preset);
            expect(problems.isEmpty(), problems.joinIntoString("\n"));
            expectEquals(rawValue(*processor, "pA.env1.times"), 2.0f);
            expectEquals(rawValue(*processor, "pA.env3.times"), 0.5f);
            expectEquals(rawValue(*processor, "pB.env2.times"), 4.0f);
            expectEquals(rawValue(*processor, "pA.env2.times"), 1.0f, "not named: 1");
            expectEquals(rawValue(*processor, "pA.genv.times"), 8.0f);
            expectEquals(rawValue(*processor, "pB.genv.times"), 1.0f, "not named: 1");
            auto* times = processor->getValueTreeState().getParameter("pA.env1.times");
            // 0.34.0 (D664): "Amp Env" and "Layer Env" ("Amp EG" and "Layer env" before)
            expectEquals(times->getName(32), juce::String("A Amp Env Times"), "its place first in a host (K16)");
            expectEquals(processor->getValueTreeState().getParameter("pA.genv.times")->getName(32), juce::String("A Layer Env Times"));

            // Together, after everything there was before them, so no parameter before them moved: the six of D382,
            // then the global envelopes'; then the slots' switches of WP10 first among what came later. Found by their
            // identifiers, not by a place counted from the end, so later additions at the end leave it alone (0.20.0,
            // D588: 0.19.0's four new parameters broke the count).
            const auto& all = processor->getParameters();
            juce::StringArray ids;
            for (auto* p : all)
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p))
                    ids.add(withId->paramID);
            const int first = ids.indexOf("pA.env1.times");
            expect(first > 0, "the first Times in the list");
            juce::StringArray last;
            for (int i = first; i >= 0 && i < juce::jmin(ids.size(), first + 8); ++i)
                last.add(ids[i]);
            expectEquals(last.joinIntoString(" "), juce::String("pA.env1.times pA.env2.times pA.env3.times pB.env1.times pB.env2.times pB.env3.times pA.genv.times pB.genv.times"));
            expectEquals(ids[first + 8], juce::String("pA.g1.on"), "the slots' switches (WP10) right after them");
            expect(first > ids.indexOf("pB.fx8.amount") && ids.indexOf("pB.fx8.amount") > 0, "after the parameters that were there before");
            logMessage(juce::String(all.size()) + " parameters; the eight Times from place " + juce::String(first));

            const auto& settings = processor->engineSettingsForTesting();
            expectEquals(settings.parts[0].voice.envelopes[0].times, 2.0f, "the engine is given it");
            expectEquals(settings.parts[1].voice.envelopes[1].times, 4.0f);
            expectEquals(settings.parts[0].globalEnvelope.times, 8.0f, "the global envelope's too");
            expectEquals(settings.parts[1].globalEnvelope.times, 1.0f);
        }

        beginTest("an_envelopes_times_reads_as_a_percentage");
        {
            // D388: "100 %" at rest, "200 %" twice as long, "50 %" half, one decimal below 10 %; typed back the same way.
            auto processor = std::make_unique<SynthAudioProcessor>();
            for (const auto* id : { "pA.env1.times", "pB.env3.times", "pA.genv.times", "pB.genv.times" })
            {
                auto* times = dynamic_cast<juce::RangedAudioParameter*>(processor->getValueTreeState().getParameter(id));
                expect(times != nullptr, id);
                if (times == nullptr)
                    continue;
                const auto textOf = [times](float factor) { return times->getText(times->convertTo0to1(factor), 32); };
                expectEquals(textOf(1.0f), juce::String("100 %"), id);
                expectEquals(textOf(2.0f), juce::String("200 %"));
                expectEquals(textOf(0.5f), juce::String("50 %"));
                expectEquals(textOf(16.0f), juce::String("1600 %"));
                expectEquals(textOf(1.0f / 16.0f), juce::String("6.3 %"));
                expectEquals(textOf(0.08f), juce::String("8.0 %"));
                expectEquals(textOf(0.1f), juce::String("10 %"));
                expectEquals(times->getCurrentValueAsText(), juce::String("100 %"), "at rest");

                const auto factorOf = [times](const juce::String& text) { return times->convertFrom0to1(times->getValueForText(text)); };
                expectEquals(factorOf("100 %"), 1.0f, "exactly 1");
                expectEquals(times->getValueForText("100 %"), 0.5f, "the knob's middle");
                expectWithinAbsoluteError(factorOf("200 %"), 2.0f, 1.0e-6f);
                expectWithinAbsoluteError(factorOf("200%"), 2.0f, 1.0e-6f);
                expectWithinAbsoluteError(factorOf("200"), 2.0f, 1.0e-6f, "a bare number is a percentage");
                expectWithinAbsoluteError(factorOf("50 %"), 0.5f, 1.0e-6f);
                expectWithinAbsoluteError(factorOf("6.3 %"), 0.063f, 1.0e-6f);
                expectWithinAbsoluteError(factorOf("5000 %"), 16.0f, 1.0e-6f, "held to the range");
                expectWithinAbsoluteError(factorOf("1 %"), 1.0f / 16.0f, 1.0e-6f);

                // Along the whole travel, every text reads back as itself.
                for (int i = 0; i <= 200; ++i)
                {
                    const float v = static_cast<float>(i) / 200.0f;
                    const auto shown = times->getText(v, 32);
                    expectEquals(times->getText(times->getValueForText(shown), 32), shown);
                }
            }
        }

        beginTest("the_bank_is_the_processors_program_list");
        {
            auto processor = std::make_unique<SynthAudioProcessor>();
            // the factory bank, then one entry for a sound of the player's own (0.9.3, the host's preset field)
            expectEquals(processor->getNumPrograms(), coolsynth::presets::getFactoryPresetCount() + 1);
            int moogBass = -1;
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == "Moog Bass")
                    moogBass = i;
            expect(moogBass >= 0);
            expect(processor->getProgramName(moogBass) == "Studio 1982: Moog Bass");
            processor->setCurrentProgram(moogBass);
            expectEquals(processor->getCurrentProgram(), moogBass);
            expectEquals(static_cast<int>(rawValue(*processor, "pA.play.mode")), 2); // legato
            expect(processor->getPatchName() == "Moog Bass");
        }

        beginTest("audition_editor_builds_and_lays_out");
        {
            auto processor = std::make_unique<SynthAudioProcessor>();
            {
                std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorAndMakeActive());
                expect(editor != nullptr);
                expect(editor->getWidth() >= 560 && editor->getHeight() > 100);
                editor->setSize(900, 700);
                expect(editor->getNumChildComponents() >= 2); // the preset menu, the sliders, and the resize corner
            }
        }

        beginTest("every_factory_preset_sounds_and_stays_bounded");
        {
            for (int index = 0; index < coolsynth::presets::getFactoryPresetCount(); ++index)
            {
                const auto& preset = coolsynth::presets::getFactoryPreset(index);
                auto processor = std::make_unique<SynthAudioProcessor>();
                processor->prepareToPlay(48000.0, 256);
                coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), preset);
                // A sampled instrument loads in the background: wait for it, as someone who picked the preset would.
                expect(processor->loadSampledInstrumentsNow(), preset.name + " asks for an instrument that is not there");

                // An arp that skips steps at random could stay silent for a second; give it four.
                bool randomArp = false;
                for (const auto& e : preset.entries)
                    randomArp = randomArp || (e.parameterId.endsWith("arpChance") && e.text.getFloatValue() < 1.0f); // the sound's or a layer's (D380)
                const int blocks = randomArp ? 750 : 188;

                juce::AudioBuffer<float> buffer(2, 256);
                double sum = 0.0;
                float peak = 0.0f;
                bool finite = true;
                for (int block = 0; block < blocks; ++block) // about one second, or four
                {
                    juce::MidiBuffer midi;
                    if (block == 0)
                        for (int note : { 48, 55, 60 })
                            midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                    buffer.clear();
                    processor->processBlock(buffer, midi);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        for (int s = 0; s < 256; ++s)
                        {
                            const float v = buffer.getSample(ch, s);
                            finite = finite && std::isfinite(v);
                            peak = std::max(peak, std::abs(v));
                            sum += static_cast<double>(v) * static_cast<double>(v);
                        }
                    }
                }
                const float rms = static_cast<float>(std::sqrt(sum / (static_cast<double>(blocks) * 256.0 * 2.0)));
                expect(finite, preset.name + " produced a non-finite sample");
                expect(rms > 1.0e-3f, preset.name + " is silent: rms " + juce::String(rms, 6));
                expect(peak <= 1.0f, preset.name + " peaks at " + juce::String(peak, 3));
            }
        }
    }
};

static V3BankTests v3BankTests;

/**
    Plays random phrases on every non-arp factory preset, switching presets between phrases the
    way someone auditioning does, and after every block checks what must hold: each pressed key
    in poly mode has a voice playing it (unless more keys were down than the preset has voices and
    a newer key took its voice: it then stays silent until it is let go, as on any polyphonic
    synthesizer), the mono, legato and unison stacks play the key with priority, and once every key
    is up and the releases are over, no voice is left running.
*/
class V3PerformanceFuzz final : public juce::UnitTest
{
public:
    V3PerformanceFuzz() : juce::UnitTest("V3 performance fuzz", "V3") {}

    void runTest() override
    {
        beginTest("random_playing_across_presets_always_sounds_the_right_notes");

        auto processor = std::make_unique<SynthAudioProcessor>();
        processor->prepareToPlay(48000.0, 256);
        // read again at each check: since D517 every sound change starts a fresh unit, so a part held from before the
        // change is the old sound's
        const auto part = [&processor]() -> coolsynth::synth::v3::Part& { return processor->getPartForTesting(); };
        juce::Random random(20261113);
        juce::AudioBuffer<float> buffer(2, 256);
        int failures = 0;
        int checkedNotes = 0;

        std::vector<int> candidates;
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
        {
            // An arp plays notes of its own, and with chord memory one key takes several voices, so the newest
            // keys can push an older key's notes out: both have their own tests.
            bool arp = false, chord = false;
            for (const auto& e : coolsynth::presets::getFactoryPreset(i).entries)
            {
                // the sound's arp and chord, the only ones since 0.29.0
                arp = arp || (e.parameterId == "arpEnabled" && e.text == "on");
                chord = chord || (e.parameterId == "chord.on" && e.text == "on"); // 0.31.0: the Chord's own switch
            }
            if (! arp && ! chord)
                candidates.push_back(i);
        }

        auto render = [&](juce::MidiBuffer& midi)
        {
            buffer.clear();
            processor->processBlock(buffer, midi);
        };

        for (int phrase = 0; phrase < 16 && failures < 10; ++phrase)
        {
            const int presetIndex = candidates[static_cast<std::size_t>(random.nextInt(static_cast<int>(candidates.size())))];
            processor->setCurrentProgram(presetIndex);
            // A sampled instrument loads in the background: wait for it, as someone auditioning would. Without the
            // wait the test passed only after an earlier group had loaded the stand-in library (alone, Yamaha
            // Upright's keys were silent).
            processor->loadSampledInstrumentsNow();
            const auto& preset = coolsynth::presets::getFactoryPreset(presetIndex);
            const int mode = static_cast<int>(processor->getValueTreeState().getRawParameterValue("pA.play.mode")->load());
            const int priority = static_cast<int>(processor->getValueTreeState().getRawParameterValue("pA.play.priority")->load());
            const int polyphony = static_cast<int>(processor->getValueTreeState().getRawParameterValue("pA.play.voices")->load());
            // A one-shot amplifier (a drum) runs out on its own while the key is still down.
            const bool oneShot = processor->getValueTreeState().getRawParameterValue("pA.env1.oneShot")->load() >= 0.5f;

            std::vector<std::pair<int, std::uint64_t>> held; // note, order pressed
            std::vector<int> pushedOut;                      // held keys whose voice a newer key took (poly)
            std::uint64_t order = 0;

            for (int step = 0; step < 30 && failures < 10; ++step)
            {
                juce::MidiBuffer midi;
                const bool press = held.empty() || (held.size() < 6 && random.nextFloat() < 0.55f);
                if (press)
                {
                    int note = 0;
                    do { note = 36 + random.nextInt(48); }
                    while (std::any_of(held.begin(), held.end(), [note](const auto& h) { return h.first == note; }));
                    held.emplace_back(note, ++order);
                    midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(40 + random.nextInt(87))), random.nextInt(256));
                    // Every voice the preset allows is held by a key: the oldest of them gives its voice to the new one.
                    if (mode == 0 && static_cast<int>(held.size() - pushedOut.size()) > polyphony)
                        for (const auto& h : held) // in the order pressed
                            if (std::find(pushedOut.begin(), pushedOut.end(), h.first) == pushedOut.end())
                            {
                                pushedOut.push_back(h.first);
                                break;
                            }
                }
                else
                {
                    const auto victim = static_cast<std::size_t>(random.nextInt(static_cast<int>(held.size())));
                    midi.addEvent(juce::MidiMessage::noteOff(1, held[victim].first), random.nextInt(256));
                    pushedOut.erase(std::remove(pushedOut.begin(), pushedOut.end(), held[victim].first), pushedOut.end());
                    held.erase(held.begin() + static_cast<std::ptrdiff_t>(victim));
                }
                render(midi);
                juce::MidiBuffer none;
                for (int b = 0, gap = 1 + random.nextInt(16); b < gap; ++b)
                    render(none); // up to 85 ms between key events

                if (held.empty() || oneShot)
                    continue;

                std::vector<int> soundingKeys;
                for (int v = 0; v < coolsynth::synth::v3::Part::maxVoices; ++v)
                    if (part().voiceForTesting(v).isActive() && part().voiceKeyDownForTesting(v))
                        soundingKeys.push_back(part().voiceForTesting(v).currentNote());

                auto describe = [&]
                {
                    juce::String keys, sounding;
                    for (const auto& h : held) keys << h.first << " ";
                    for (int n : soundingKeys) sounding << n << " ";
                    return preset.name + ", step " + juce::String(step) + ": keys down " + keys + "| voices playing " + sounding;
                };

                if (mode == 0)
                {
                    // Poly: every key that is down and still has its voice must be playing, and no more keys
                    // than the preset has voices.
                    for (const auto& h : held)
                    {
                        if (std::find(pushedOut.begin(), pushedOut.end(), h.first) != pushedOut.end())
                            continue;
                        ++checkedNotes;
                        if (std::find(soundingKeys.begin(), soundingKeys.end(), h.first) == soundingKeys.end())
                        {
                            ++failures;
                            expect(false, "key " + juce::String(h.first) + " is down but silent. " + describe());
                        }
                    }
                    if (static_cast<int>(soundingKeys.size()) > polyphony)
                    {
                        ++failures;
                        expect(false, "more keys sound than the preset has voices. " + describe());
                    }
                }
                else
                {
                    int expected = held.front().first;
                    for (const auto& h : held)
                    {
                        if (priority == 0 && h.second > std::find_if(held.begin(), held.end(), [expected](const auto& x) { return x.first == expected; })->second)
                            expected = h.first;
                        if (priority == 1 && h.first < expected)
                            expected = h.first;
                        if (priority == 2 && h.first > expected)
                            expected = h.first;
                    }
                    ++checkedNotes;
                    const bool playing = ! soundingKeys.empty()
                        && std::all_of(soundingKeys.begin(), soundingKeys.end(), [expected](int n) { return n == expected; });
                    if (! playing)
                    {
                        ++failures;
                        expect(false, "expected the stack to play " + juce::String(expected) + ". " + describe());
                    }
                }
            }

            // Every key up: after the releases nothing may still be running.
            juce::MidiBuffer releaseAll;
            for (const auto& h : held)
                releaseAll.addEvent(juce::MidiMessage::noteOff(1, h.first), 0);
            render(releaseAll);
            // Wait out this preset's own release (or a one-shot's decay), with half a second to spare.
            auto& state = processor->getValueTreeState();
            const float oneShotMs = state.getRawParameterValue("pA.env1.oneShot")->load() >= 0.5f ? state.getRawParameterValue("pA.env1.decay")->load() : 0.0f;
            const float waitMs = std::max(state.getRawParameterValue("pA.env1.release")->load(), oneShotMs) + 500.0f;
            const int waitBlocks = static_cast<int>(std::ceil(waitMs * 0.001f * 48000.0f / 256.0f));
            juce::MidiBuffer none;
            for (int b = 0; b < waitBlocks; ++b)
                render(none);
            if (part().activeVoiceCountForTesting() != 0)
            {
                ++failures;
                expect(false, preset.name + ": " + juce::String(part().activeVoiceCountForTesting()) + " voices still running "
                                  + juce::String(waitMs / 1000.0f, 1) + " s after the last key went up");
            }
        }

        logMessage("checked " + juce::String(checkedNotes) + " key states, " + juce::String(failures) + " failures");
        expect(checkedNotes > 500);
    }
};

static V3PerformanceFuzz v3PerformanceFuzz;

/**
    Opt-in (set COOLSYNTH_CPU_REPORT): renders every factory preset for two seconds with an
    eight-note chord and prints how long that took against real time. Above 100 % the audio
    device misses deadlines and the output drops out.
*/
class V3CpuReport final : public juce::UnitTest
{
public:
    V3CpuReport() : juce::UnitTest("V3 CPU report", "V3") {}

    void runTest() override
    {
        beginTest("cpu_load_per_preset");
        if (juce::SystemStats::getEnvironmentVariable("COOLSYNTH_CPU_REPORT", {}).isEmpty())
        {
            logMessage("skipped: set COOLSYNTH_CPU_REPORT=1 to measure");
            return;
        }

        constexpr double sampleRate = 48000.0;
        constexpr int block = 256;
        const double blockSeconds = block / sampleRate;
        // Each block's share of its time, while `keys` plays: the first chord at the start, the second (if any) half
        // way, which steals the first's voices (D222).
        const auto play = [&](const coolsynth::presets::FactoryPreset& preset, double seconds, const std::vector<int>& first,
                              const std::vector<int>& second)
        {
            auto processor = std::make_unique<SynthAudioProcessor>();
            processor->prepareToPlay(sampleRate, block);
            coolsynth::presets::applyFactoryPreset(processor->getValueTreeState(), preset);
            processor->loadSampledInstrumentsNow();
            juce::AudioBuffer<float> buffer(2, block);
            const int blocks = static_cast<int>(seconds * sampleRate) / block;
            std::vector<double> shares;
            shares.reserve(static_cast<std::size_t>(blocks));
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer midi;
                for (const int note : b == 0 ? first : b == blocks / 2 ? second : std::vector<int> {})
                    midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(127)), 0);
                buffer.clear();
                const auto blockStart = juce::Time::getHighResolutionTicks();
                processor->processBlock(buffer, midi);
                shares.push_back(100.0 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - blockStart) / blockSeconds);
            }
            double average = 0.0;
            for (const double s : shares)
                average += s;
            average /= static_cast<double>(std::max<std::size_t>(1, shares.size()));
            std::sort(shares.begin(), shares.end());
            const double p99 = shares.empty() ? 0.0 : shares[std::min(shares.size() - 1, static_cast<std::size_t>(0.99 * static_cast<double>(shares.size())))];
            return std::array<double, 3> { average, p99, shares.empty() ? 0.0 : shares.back() };
        };
        std::vector<int> sixteen, sixteenMore;
        for (int i = 0; i < 16; ++i)
        {
            sixteen.push_back(36 + 3 * i);
            sixteenMore.push_back(37 + 3 * i);
        }
        std::vector<std::pair<double, juce::String>> heaviest;
        for (int index = 0; index < coolsynth::presets::getFactoryPresetCount(); ++index)
        {
            const auto& preset = coolsynth::presets::getFactoryPreset(index);
            const auto chord = play(preset, 2.0, { 48, 52, 55, 59, 60, 64, 67, 72 }, {});
            // The worst case (D222): sixteen keys at full velocity, then sixteen others, three seconds.
            const auto hard = play(preset, 3.0, sixteen, sixteenMore);
            logMessage(preset.name.paddedRight(' ', 16) + " average " + juce::String(chord[0], 1) + " % of real time, p99 "
                       + juce::String(chord[1], 1) + " %, worst block " + juce::String(chord[2], 1) + " %; 16 keys twice: average "
                       + juce::String(hard[0], 1) + " %, p99 " + juce::String(hard[1], 1) + " %, worst " + juce::String(hard[2], 1) + " %");
            heaviest.emplace_back(hard[1], preset.name + " " + juce::String(hard[1], 1) + " %");
        }
        std::sort(heaviest.begin(), heaviest.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        juce::StringArray top;
        for (std::size_t i = 0; i < std::min<std::size_t>(10, heaviest.size()); ++i)
            top.add(heaviest[i].second);
        logMessage("heaviest at p99 with 16 keys twice: " + top.joinIntoString(", "));
    }
};

static V3CpuReport v3CpuReport;
