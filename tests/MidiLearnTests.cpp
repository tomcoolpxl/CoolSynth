#include <array>
#include <chrono>
#include <map>
#include <thread>
#include <memory>
#include <cmath>
#include <cstdio>
#include <juce_core/juce_core.h>
#include "diagnostics/QuietFailures.h"
#include "diagnostics/Shard.h"
#include "interface/SlotClipboard.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "standalone/SettingsStore.h"
#include "synth/GlobalDelay.h"
#include "synth/v3/UserLibrary.h"
#include "parameters/ParameterIDs.h"
#include "TestSampleLibrary.h"
#include "KnownState.h"

#include <iostream>

using namespace coolsynth::midi;

namespace
{
    /** Puts an effect type into master slot f<slot> and sets the values given, in the type's units. */
    void setMasterSlot(juce::AudioProcessorValueTreeState& state, int slot, int type,
                       std::initializer_list<std::pair<int, float>> units = {})
    {
        const auto prefix = "f" + juce::String(slot);
        if (auto* typeParameter = state.getParameter(prefix + ".type"))
            typeParameter->setValueNotifyingHost(typeParameter->convertTo0to1(static_cast<float>(type)));
        const auto& d = coolsynth::synth::v3::insertDescriptor(type);
        for (const auto& [index, value] : units)
            if (auto* parameter = state.getParameter(prefix + ".p" + juce::String(index + 1)))
                parameter->setValueNotifyingHost(coolsynth::synth::v3::unitsToNormalised(d.params[static_cast<std::size_t>(index)], value));
    }
}

class StdoutLogger : public juce::Logger
{
protected:
    void logMessage(const juce::String& message) override
    {
        std::cout << message.toRawUTF8() << std::endl;
    }
};

class ProcessorSilenceTests final : public juce::UnitTest
{
public:
    ProcessorSilenceTests() : juce::UnitTest("Processor silence and timing", "CoolSynth") {}

    void runTest() override
    {
        beginTest("the_apps_settings_forget_v2s_midi_keys_and_keep_the_audio_device");
        {
            // D212: V2's MIDI input, MIDI learn and controller profiles are gone; what they kept goes with them.
            juce::PropertySet props;
            props.setValue("midiInputIdentifier", "minilab3-id");
            props.setValue("midiLearnMappings", "<MIDI_LEARN_MAPPINGS/>");
            props.setValue("controllerProfileId", "arturia.minilab3.arturia-mode.v1");
            props.setValue("showCcLabels", false);
            props.setValue("velocityCurve", 2);
            auto audioSetup = std::make_unique<juce::XmlElement>("DEVICESETUP");
            audioSetup->setAttribute("deviceType", "ASIO");
            audioSetup->setAttribute("audioOutputDeviceName", "UMC ASIO Driver");
            audioSetup->setAttribute("audioDeviceRate", 44100.0);
            audioSetup->setAttribute("audioDeviceBufferSize", 128);
            props.setValue("audioSetup", audioSetup.get());

            const coolsynth::standalone::StandaloneSettingsStore store(props);
            for (const char* key : { "midiInputIdentifier", "midiLearnMappings", "controllerProfileId", "showCcLabels" })
                expect(! props.containsKey(key), key);
            expectEquals(store.getVelocityCurve(), 2, "the app's own choices stay");
            const auto audio = store.loadPersistedAudioSelection();
            expect(audio.has_value() && audio->outputDeviceName == "UMC ASIO Driver" && audio->bufferSizeSamples == 128);
        }

        // All Sound Off fades the engine's whole output over its kill fade, 10 ms, then every sound has ended (the click
        // fixes' "Kill fades", C7: it was silent at the event, a cut in one sample).
        beginTest("plugin_process_block_treats_all_sound_off_as_engine_silence_after_its_fade");
        {
            SynthAudioProcessor processor;
            processor.prepareToPlay(48000.0, 128);

            juce::AudioBuffer<float> buffer(2, 128);
            juce::MidiBuffer noteOn;
            noteOn.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
            processor.processBlock(buffer, noteOn);

            juce::MidiBuffer allSoundOff;
            allSoundOff.addEvent(juce::MidiMessage::allSoundOff(1), 0);
            const int fade = juce::roundToInt(48000.0 * coolsynth::synth::v3::EngineV3::killFadeSeconds);
            float maxAbs = 0.0f, fading = 0.0f;
            for (int block = 0; block < 8; ++block)
            {
                buffer.clear();
                juce::MidiBuffer midi;
                if (block == 0)
                    midi = allSoundOff;
                processor.processBlock(buffer, midi);
                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                    {
                        const float v = std::abs(buffer.getSample(channel, sample));
                        if (block * 128 + sample >= fade)
                            maxAbs = juce::jmax(maxAbs, v);
                        else
                            fading = juce::jmax(fading, v);
                    }
            }

            expect(fading > 0.0f, "the sound fades out");
            expectWithinAbsoluteError(maxAbs, 0.0f, 1.0e-6f);
        }

        beginTest("processor_reset_silences_allocator_path_and_clears_the_master_effects");
        {
            SynthAudioProcessor processor;
            processor.prepareToPlay(48000.0, 128);

            auto& state = processor.getValueTreeState();
            namespace types = coolsynth::synth::v3::insertType;
            setMasterSlot(state, 1, types::drive, { { 0, 1.0f }, { 1, 1.0f } });
            setMasterSlot(state, 2, types::chorus, { { 1, 1.0f }, { 2, 1.0f } });
            setMasterSlot(state, 3, types::delay, { { 0, 250.0f }, { 1, 0.85f }, { 2, 1.0f } });
            setMasterSlot(state, 4, types::reverb, { { 0, 1.0f }, { 2, 1.0f } });

            juce::AudioBuffer<float> buffer(2, 128);
            juce::MidiBuffer noteOn;
            noteOn.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
            processor.processBlock(buffer, noteOn);
            juce::MidiBuffer emptyMidi;
            buffer.clear();
            processor.processBlock(buffer, emptyMidi);

            processor.reset();

            buffer.clear();
            processor.processBlock(buffer, emptyMidi);

            float maxAbs = 0.0f;
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                    maxAbs = juce::jmax(maxAbs, std::abs(buffer.getSample(channel, sample)));
            }

            expectWithinAbsoluteError(maxAbs, 0.0f, 1.0e-6f);
        }

        beginTest("processor_reports_the_longest_tail_of_its_master_effects");
        {
            SynthAudioProcessor processor;
            auto& state = processor.getValueTreeState();
            namespace types = coolsynth::synth::v3::insertType;

            const auto expectTailNear = [&](double expected, const char* what)
            {
                expectWithinAbsoluteError(processor.getTailLengthSeconds(), expected, 1.0e-4, what);
            };

            expectTailNear(0.0, "no effects");
            setMasterSlot(state, 1, types::delay, { { 0, 250.0f }, { 1, 0.85f }, { 2, 0.0f } });
            expectTailNear(0.0, "a delay mixed out");
            setMasterSlot(state, 1, types::delay, { { 1, 0.0f }, { 2, 1.0f } });
            expectTailNear(0.5, "one echo and the pad");
            setMasterSlot(state, 1, types::delay, { { 1, 0.85f } });
            {
                // Repeats until -60 dB, plus the pad; the time read back as the slot holds it.
                const auto& d = coolsynth::synth::v3::insertDescriptor(types::delay);
                const double delaySeconds = coolsynth::synth::v3::descriptorToUnits(d.params[0], state.getRawParameterValue("f1.p1")->load()) / 1000.0;
                const double feedback = coolsynth::synth::v3::descriptorToUnits(d.params[1], state.getRawParameterValue("f1.p2")->load());
                expectTailNear(delaySeconds * (std::log(0.001) / std::log(feedback)) + 0.25, "repeats");
            }
            setMasterSlot(state, 1, coolsynth::synth::v3::insertType::off);
            setMasterSlot(state, 6, types::reverb, { { 2, 1.0f } });
            expectTailNear(12.0, "a reverb in the last slot");
        }

        beginTest("processor_process_block_routes_note_events_through_the_allocator");
        {
            SynthAudioProcessor processor;
            processor.prepareToPlay(48000.0, 128);

            juce::AudioBuffer<float> buffer(2, 128);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 48);

            processor.processBlock(buffer, midi);

            float firstHalfMax = 0.0f;
            float secondHalfMax = 0.0f;
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                for (int sample = 0; sample < 48; ++sample)
                    firstHalfMax = juce::jmax(firstHalfMax, std::abs(buffer.getSample(channel, sample)));

                for (int sample = 48; sample < buffer.getNumSamples(); ++sample)
                    secondHalfMax = juce::jmax(secondHalfMax, std::abs(buffer.getSample(channel, sample)));
            }

            expectWithinAbsoluteError(firstHalfMax, 0.0f, 1.0e-6f);
            expect(secondHalfMax > 1.0e-4f);
        }

    }
};

static ProcessorSilenceTests processorSilenceTests;

// Editor UX regressions (resizing, keyboard focus, undo, patch identity). Kept in
// their own runTest() frame: MSVC Debug reserves a stack slot for every
// block-scoped local of a function, and processors and editors are large.
class ProcessorUxTests final : public juce::UnitTest
{
public:
    ProcessorUxTests() : juce::UnitTest("ProcessorUx", "CoolSynth") {}

    void runTest() override
    {
        beginTest("processor_undo_and_redo_follow_gestures_and_bulk_edits");
        {
            auto processorHolder = std::make_unique<SynthAudioProcessor>();
            auto& processor = *processorHolder;
            auto& state = processor.getValueTreeState();
            auto* cutoff = state.getParameter("pA.p1.p1");
            auto* resonance = state.getParameter("pA.p1.p2");
            expect(cutoff != nullptr && resonance != nullptr);
            if (cutoff == nullptr || resonance == nullptr)
                return;

            expect(! processor.canUndo());
            expect(! processor.isPatchDirty());
            expectEquals(processor.getPatchName(), juce::String("Init"));

            // A gesture that changes nothing leaves no undo step.
            cutoff->beginChangeGesture();
            cutoff->endChangeGesture();
            expect(! processor.canUndo());

            // One UI gesture is one undo step and marks the patch dirty.
            const float cutoffBefore = cutoff->getValue();
            cutoff->beginChangeGesture();
            cutoff->setValueNotifyingHost(0.25f);
            cutoff->setValueNotifyingHost(0.3f);
            cutoff->endChangeGesture();
            expect(processor.canUndo());
            expect(processor.isPatchDirty());
            // named by its layer, its slot and its setting (WP15 E9): "A · Ladder · Cutoff", the slot by its name since
            // 0.11.0 (WP34 bundle 3)
            expectEquals(processor.getUndoLabel(), juce::String(juce::CharPointer_UTF8("A \xc2\xb7 ")) + state.getParameter("pA.p1.type")->getCurrentValueAsText()
                                                       + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + coolsynth::parameters::v3::settingNameOf(*cutoff));

            expect(processor.undo());
            expectWithinAbsoluteError(cutoff->getValue(), cutoffBefore, 0.0001f);
            expect(! processor.isPatchDirty());
            expect(processor.canRedo());

            expect(processor.redo());
            expectWithinAbsoluteError(cutoff->getValue(), 0.3f, 0.0001f);
            expect(processor.isPatchDirty());

            // A bulk edit (init, preset, load) is one step regardless of how many
            // parameters it touches, and the identity set afterwards is restored
            // together with the values.
            resonance->beginChangeGesture();
            resonance->setValueNotifyingHost(0.9f);
            resonance->endChangeGesture();

            processor.performUndoableEdit("Init patch", [&] { processor.resetAutomatableParametersToDefaults(); });
            processor.setPatchIdentity("Init", false);
            expectWithinAbsoluteError(cutoff->getValue(), cutoff->getDefaultValue(), 0.0001f);
            expectWithinAbsoluteError(resonance->getValue(), resonance->getDefaultValue(), 0.0001f);
            expectEquals(processor.getUndoLabel(), juce::String("Init patch"));
            expect(! processor.isPatchDirty());

            expect(processor.undo());
            expectWithinAbsoluteError(cutoff->getValue(), 0.3f, 0.0001f);
            expectWithinAbsoluteError(resonance->getValue(), 0.9f, 0.0001f);
            expect(processor.isPatchDirty());

            // A new edit after undo discards the redo branch.
            cutoff->beginChangeGesture();
            cutoff->setValueNotifyingHost(0.6f);
            cutoff->endChangeGesture();
            expect(! processor.canRedo());
        }

        beginTest("processor_state_round_trips_patch_identity");
        {
            auto sourceHolder = std::make_unique<SynthAudioProcessor>();
            auto& source = *sourceHolder;
            source.setPatchIdentity("Glass Pad", true);

            juce::MemoryBlock stateData;
            source.getStateInformation(stateData);

            auto targetHolder = std::make_unique<SynthAudioProcessor>();
            auto& target = *targetHolder;
            target.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
            expectEquals(target.getPatchName(), juce::String("Glass Pad"));
            expect(target.isPatchDirty());
            expect(! target.canUndo());
        }

    }
};

static ProcessorUxTests processorUxTests;

namespace
{
    constexpr const char* fromArgument = "--groups-from";
    constexpr const char* resultArgument = "--result-file";
    constexpr const char* groupMark = "TEST GROUP ";
    // 0.25.0: how long a child that has written its result may take to exit before it is ended
    constexpr int exitGraceSeconds = 30;

    /** 0.25.0: the child, as its last step before it returns: its exit code into the file the supervisor named, so a
        child that then hangs in its own exit still gives its result. Nothing is written when no file was named. */
    void writeResultForSupervisor(const juce::String& path, int code)
    {
        if (path.isNotEmpty())
            (void) juce::File(path).replaceWithText(juce::String(code));
    }

    /** 0.22.0 (D597's test work): the program runs its groups in a child of itself. When a group crashes the child (the
        quiet failure's exit code 3, or any code but 0, 1 and 4), the crash counts as that group's failure, is said in
        the log, and a new child goes on from the next group: one crash no longer hides every group after it.
        0.25.0: a child once hung at its own exit after every test had passed (the loader lock, TODO). The child writes
        its exit code to a file as its last step; when that file is there and the child has not exited within
        `exitGraceSeconds`, the child is ended and the code it wrote is taken. A child that hangs before it writes the
        file is waited for as before: its tests have not ended. */
    int superviseGroups()
    {
        const auto self = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        int from = 0, crashes = 0;
        bool failed = false;
        for (int round = 0; round < 1000; ++round)
        {
            const auto resultFile = juce::File::createTempFile(".coolsynth-test-result");
            (void) resultFile.deleteFile();
            juce::ChildProcess child;
            if (! child.start(juce::StringArray { self.getFullPathName(), fromArgument, juce::String(from),
                                                  resultArgument, resultFile.getFullPathName() },
                              juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
            {
                std::fputs("The test program could not start its own run of the groups.\n", stderr);
                return 2;
            }
            // its lines as they come, and the last group it began, on a thread of their own: a read waits until the
            // child writes or ends, so this thread is free to watch for a child that hangs at its exit
            int lastGroup = from - 1;
            juce::String lastName;
            std::thread reader([&child, &lastGroup, &lastName]
            {
                juce::String pending;
                char buffer[4096];
                for (;;)
                {
                    const int got = child.readProcessOutput(buffer, sizeof(buffer));
                    if (got <= 0)
                        break;
                    std::fwrite(buffer, 1, static_cast<std::size_t>(got), stdout);
                    std::fflush(stdout);
                    pending += juce::String::fromUTF8(buffer, got);
                    int end = 0;
                    while ((end = pending.indexOfChar('\n')) >= 0)
                    {
                        const auto line = pending.substring(0, end).trimEnd();
                        pending = pending.substring(end + 1);
                        if (line.startsWith(groupMark))
                        {
                            lastGroup = line.fromFirstOccurrenceOf(groupMark, false, false).getIntValue();
                            lastName = line.fromFirstOccurrenceOf(": ", false, false);
                        }
                    }
                }
            });
            bool endedAfterResult = false;
            int written = 0;
            {
                bool seen = false;
                auto seenAt = std::chrono::steady_clock::now();
                while (! child.waitForProcessToFinish(500))
                {
                    if (! seen && resultFile.getSize() > 0)
                    {
                        seen = true;
                        seenAt = std::chrono::steady_clock::now();
                    }
                    if (seen && std::chrono::steady_clock::now() - seenAt > std::chrono::seconds(exitGraceSeconds))
                    {
                        written = resultFile.loadFileAsString().trim().getIntValue();
                        (void) child.kill();
                        (void) child.waitForProcessToFinish(10000);
                        endedAfterResult = true;
                        break;
                    }
                }
            }
            reader.join();
            (void) resultFile.deleteFile();
            if (endedAfterResult)
            {
                std::fprintf(stdout, "\nThe test program's run had written its result (exit code %d) but did not exit within %d s; it was ended and its result is taken.\n",
                             written, exitGraceSeconds);
                std::fflush(stdout);
            }
            // an ended child's own exit code is the kill's, not its result: the code it wrote stands for it
            const auto code = endedAfterResult ? written : static_cast<int>(child.getExitCode());
            if (code == 0 || code == 1 || code == 4)
            {
                failed = failed || code != 0;
                if (crashes > 0)
                    std::fprintf(stdout, "\n%d group(s) crashed the test program in this run (each counted as a failure, see CRASHED above).\n", crashes);
                std::fflush(stdout);
                return code == 4 ? 4 : (failed ? 1 : 0);
            }
            ++crashes;
            failed = true;
            const int next = juce::jmax(from, lastGroup) + 1;
            std::fprintf(stdout, "\nCRASHED: group %d (%s) ended the test program with exit code %d; counted as a failure, the run goes on from group %d.\n",
                         lastGroup, lastName.toRawUTF8(), code, next);
            std::fflush(stdout);
            from = next;
        }
        return 1;
    }
}

int main(int argc, char* argv[])
{
    // First of all: no dialog on the desktop when a run goes wrong (an assertion, abort, a crash). Each prints where it
    // happened to stderr and ends the program with a failure (diagnostics/QuietFailures.h).
    coolsynth::diag::keepFailuresOffTheScreen();
    if (! coolsynth::diag::failuresAreOffTheScreen())
    {
        std::fputs("The test program will not run: a failure could put a dialog on the screen.\n", stderr);
        return 2;
    }
    // the groups from this one on (the run a crash restarted); without it, this program only watches its children
    int groupsFrom = -1;
    juce::String resultPath; // where the child writes its exit code for the supervisor (0.25.0)
    for (int a = 1; a + 1 < argc; ++a)
    {
        if (juce::String(argv[a]) == fromArgument)
            groupsFrom = juce::jmax(0, juce::String(argv[a + 1]).getIntValue());
        if (juce::String(argv[a]) == resultArgument)
            resultPath = juce::String::fromUTF8(argv[a + 1]);
    }
    if (groupsFrom < 0)
        return superviseGroups();
    // every line out at once: a crash ends the program with nothing left in a buffer
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // and no test writes to this computer's clipboard: Copy and Paste use one kept in this program (WP11)
    coolsynth::ui::clip::keepInProgramForTesting();
    StdoutLogger logger;
    juce::Logger::setCurrentLogger(&logger);

    juce::ScopedJuceInitialiser_GUI initialiser;
    // No test reads the real sampled-instrument library: a small stand-in is written and used instead.
    coolsynth::testing::installTestSampleLibrary();
    // nor the player's My Samples in Documents (0.26.0): a folder of this run's own, the older User folder the stand-in's
    const auto mySamples = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynth tests My Samples");
    (void) mySamples.deleteRecursively();
    coolsynth::synth::v3::UserLibrary::instance().setDefaultFolderForTesting(mySamples);
    juce::UnitTestRunner runner;
    // COOLSYNTH_TEST_ONLY=part of a test's name runs only the tests whose names contain it; COOLSYNTH_TEST_SKIP=part of
    // a name leaves those out (the full suite runs without the bank-wide guard, which has a run of its own: D441).
    // For GitHub's "Sound runs" (WP20) either may hold several parts split by "|", and a part starting with "=" is a
    // whole name ("=Panel" is the group "Panel" alone); COOLSYNTH_TEST_SHARD=k/n then takes every n-th of the chosen
    // groups from the k-th on, so n runs take them all once. With any of the three set, the chosen groups are listed
    // first, none chosen is a failure, and each group's seconds are listed at the end.
    const auto only = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_TEST_ONLY", {});
    const auto skip = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_TEST_SKIP", {});
    const auto groupShard = coolsynth::diag::Shard::parse(juce::SystemStats::getEnvironmentVariable("COOLSYNTH_TEST_SHARD", {}));
    const bool selecting = only.isNotEmpty() || skip.isNotEmpty() || groupShard.set;
    juce::Array<juce::UnitTest*> chosen = juce::UnitTest::getAllTests();
    if (selecting)
    {
        chosen.clear();
        const auto matches = [](const juce::String& name, const juce::String& parts)
        {
            for (const auto& part : juce::StringArray::fromTokens(parts, "|", {}))
                if (part.isNotEmpty() && (part.startsWithChar('=') ? name.equalsIgnoreCase(part.substring(1)) : name.containsIgnoreCase(part)))
                    return true;
            return false;
        };
        const auto& all = juce::UnitTest::getAllTests();
        int candidates = 0;
        for (auto* test : all)
            if ((only.isEmpty() || matches(test->getName(), only)) && (skip.isEmpty() || ! matches(test->getName(), skip)))
                if (groupShard.takes(candidates++))
                    chosen.add(test);
        if (groupsFrom == 0) // a run restarted after a crash lists them no second time
        {
            juce::Logger::writeToLog("Chosen " + juce::String(chosen.size()) + " of " + juce::String(all.size()) + " groups:");
            for (auto* test : chosen)
                juce::Logger::writeToLog("  chosen: " + test->getName());
        }
        if (chosen.isEmpty())
        {
            std::fputs("No test group is chosen (COOLSYNTH_TEST_ONLY, COOLSYNTH_TEST_SKIP, COOLSYNTH_TEST_SHARD): nothing would be tested.\n", stderr);
            coolsynth::testing::removeTestSampleLibrary();
            juce::Logger::setCurrentLogger(nullptr);
            writeResultForSupervisor(resultPath, 4);
            return 4;
        }
    }
    // Each group from the same start, whichever ran before it (TODO 62): before each group a step that opens no part
    // of its own forgets the program-wide panel states a group leaves behind (the focus recorded and whether the last
    // input came by the keys, which made a menu opened later light its first row before any key). One run, as before:
    // a group that checks before its first part ("Panel") counts that check with the part before it.
    // It also marks each group's start for the watching program (its number in the chosen order and its name), and
    // notes the checks counted so far, so a group that checks before its first beginTest is caught (0.22.0).
    struct Started
    {
        juce::String name;
        int results = 0, lastPasses = 0, lastFailures = 0;
    };
    struct KnownStart final : juce::UnitTest
    {
        KnownStart() : juce::UnitTest("(the known start between groups)", "Setup") {}
        void runTest() override
        {
            coolsynth::testing::startFromKnownState();
            if (runner == nullptr || next >= groups.size())
                return;
            Started s;
            s.name = groups[next]->getName();
            s.results = runner->getNumResults();
            if (const auto* last = s.results > 0 ? runner->getResult(s.results - 1) : nullptr)
            {
                s.lastPasses = last->passes;
                s.lastFailures = last->failures;
            }
            started.push_back(s);
            std::fprintf(stdout, "%s%d: %s\n", groupMark, first + next, s.name.toRawUTF8());
            std::fflush(stdout);
            ++next;
        }
        juce::UnitTestRunner* runner = nullptr;
        juce::Array<juce::UnitTest*> groups;
        std::vector<Started> started;
        int first = 0, next = 0;
    } knownStart;
    juce::Array<juce::UnitTest*> run;
    knownStart.runner = &runner;
    knownStart.first = groupsFrom;
    for (int g = groupsFrom; g < chosen.size(); ++g)
        if (auto* group = chosen[g]; group != &knownStart)
        {
            run.add(&knownStart);
            run.add(group);
            knownStart.groups.add(group);
        }
    runner.runTests(run);
    coolsynth::testing::removeTestSampleLibrary();
    // 0.22.0: every group named its test before its first check. A check before it is counted with the test before it
    // (JUCE's runner adds it to its last result), so the result before the group's own grew while the group ran.
    int unnamed = 0;
    for (std::size_t s = 0; s < knownStart.started.size(); ++s)
    {
        const auto& at = knownStart.started[s];
        bool ownResult = false;
        for (int i = at.results; i < runner.getNumResults(); ++i)
            if (const auto* r = runner.getResult(i); r != nullptr && r->unitTestName == at.name)
                ownResult = true;
        const auto* before = at.results > 0 ? runner.getResult(at.results - 1) : nullptr;
        const bool grew = before != nullptr && (before->passes != at.lastPasses || before->failures != at.lastFailures)
                          && (s + 1 >= knownStart.started.size() || knownStart.started[s + 1].results > at.results);
        if (! ownResult || grew)
        {
            ++unnamed;
            std::fprintf(stdout, "FAILED: the group \"%s\" %s\n", at.name.toRawUTF8(),
                         ! ownResult ? "named no test (no beginTest): its checks, if any, count for another group"
                                     : "checked before its first beginTest: those checks counted for the test before it");
        }
    }

    if (selecting)
    {
        // Each group's seconds, its parts added up, so the shards can be cut again from a run's own numbers.
        juce::StringArray order;
        std::map<juce::String, double> seconds;
        for (int i = 0; i < runner.getNumResults(); ++i)
            if (auto* result = runner.getResult(i))
            {
                order.addIfNotAlreadyThere(result->unitTestName);
                seconds[result->unitTestName] += (result->endTime - result->startTime).inSeconds();
            }
        for (const auto& name : order)
            juce::Logger::writeToLog("group seconds: " + juce::String(seconds[name], 1) + "  " + name);
    }

    int failures = unnamed;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        if (auto* result = runner.getResult(i))
            failures += result->failures;
    }

    juce::Logger::setCurrentLogger(nullptr);
    const int result = failures == 0 ? 0 : 1;
    writeResultForSupervisor(resultPath, result);
    return result;
}
