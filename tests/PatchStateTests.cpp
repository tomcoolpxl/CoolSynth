#include <cmath>
#include <juce_core/juce_core.h>

#include "FullPath.h"
#include "parameters/ParameterIDs.h"
#include "parameters/SparedChoice.h"
#include "plugin/SynthAudioProcessor.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "synth/v3/Inserts.h"

class AudioProcessorXmlHarness final : public juce::AudioProcessor
{
public:
    static void writeXmlToBinary(const juce::XmlElement& xml, juce::MemoryBlock& destData)
    {
        copyXmlToBinary(xml, destData);
    }

    static std::unique_ptr<juce::XmlElement> readXmlFromBinary(const void* data, int sizeInBytes)
    {
        return getXmlFromBinary(data, sizeInBytes);
    }

    const juce::String getName() const override { return "AudioProcessorXmlHarness"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override { return true; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
};

class PatchStateTests final : public juce::UnitTest
{
public:
    PatchStateTests() : juce::UnitTest("PatchState", "CoolSynth") {}

    void runTest() override
    {
        beginTest("parameter_layout_registers_every_expected_id_exactly_once");
        {
            SynthAudioProcessor processor;
            juce::StringArray registeredIds;

            for (auto* parameterBase : processor.getParameters())
            {
                auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameterBase);
                expect(parameter != nullptr);

                if (parameter == nullptr)
                    continue;

                expect(!registeredIds.contains(parameter->paramID));
                registeredIds.add(parameter->paramID);
            }

            // each part: 3 generators x 21, 3 processors x 13, 3 envelopes x 14 (Times since D382), 4 LFOs x 9, 24 matrix
            // slots x 5, global envelope 13 (Times since D388), step 16 + 16 + 4, chaos 1, 7 voice, 9 play, 9 mix, 6 inserts x 13
            // (D194), 8 effect routes x 5 (D179); no chord of its own since 0.29.0; the macros, the sound's arp, the layers'
            // Arp switches and the sound's chord are in allParameterIds;
            // then the layer mode with its velocity split and fade (D190), and the six master effect slots x 13
            // 0.33.0 (D661): each LFO's Smooth, its drawn shape's point count, 17 points' place and level, 16 lines' bend and
            // step: 68 more an LFO
            // 0.35.0: an insert and a master slot 18 (the EQ's 17 settings)
            constexpr int onePart = 3 * 21 + 3 * 13 + 3 * 14 + 4 * (9 + 68) + 24 * 5 + 13 + 36 + 1 + 7 + 9 + 9 + 6 * 18 + 8 * 5;
            constexpr int partParameterCount = 2 * onePart + 6; // mode, velocity split and fade; balance, detune, spread (D196)
            constexpr int masterSlotParameterCount = 6 * 18;
            constexpr int slotSwitchCount = 2 * (3 + 3 + 6) + 6; // every slot's on and off (WP10), last in the list
            constexpr int normalizeCount = 2 * 3;                // each source slot's Normalize (D446), after the switches
            constexpr int bypassCount = 2 * (24 + 8);            // each matrix row's and effect route's Bypass (WP16)
            constexpr int egTargetWheelCount = 2 * 2;            // each layer's EG Target and Wheel on Global LFO 1 (D582)
            constexpr int accentSlideCount = 2 * 3;              // each layer's Accent, Accent Threshold and Slide (D588)
            constexpr int stepAccentCount = 2 * 16;              // each layer's step accents (0.23.0, D596)
            constexpr int ownTempoCount = 1;                     // the sound's own tempo (0.23.0, D597)
            constexpr int ownRecordingsCount = 2 * 3 * 2;        // each source slot's Tune and Files (0.26.0, D621)
            constexpr int followerCount = 2 * 4;                 // each layer's envelope follower (0.27.0, D626)
            constexpr int endCount = 2 * 3;                      // each source slot's End (0.28.0, D630), last
            expectEquals(registeredIds.size(),
                         static_cast<int>(coolsynth::parameters::allParameterIds.size()) + partParameterCount + masterSlotParameterCount
                             + slotSwitchCount + normalizeCount + bypassCount + egTargetWheelCount + accentSlideCount
                             + stepAccentCount + ownTempoCount + ownRecordingsCount + followerCount + endCount);
            // 0.28.0 (D630): A G1 End .. B G3 End, after everything there was before
            {
                const int first = registeredIds.size() - endCount;
                expectEquals(registeredIds[first - 1], juce::String("pB.follow.gain"), "after 0.27.0's last");
                int k = first;
                for (const char* layer : { "pA", "pB" })
                    for (int slot = 1; slot <= 3; ++slot)
                        expectEquals(registeredIds[k++], juce::String(layer) + ".g" + juce::String(slot) + ".end");
                registeredIds.removeRange(first, endCount); // the checks below as they were
            }
            // 0.27.0 (D626): A's Follower Input, Attack, Release, Gain, then B's, after everything there was before
            {
                const int first = registeredIds.size() - followerCount;
                expectEquals(registeredIds[first - 1], juce::String("pB.g3.files"), "after 0.26.0's last");
                int k = first;
                for (const char* layer : { "pA", "pB" })
                    for (const char* what : { "input", "attack", "release", "gain" })
                        expectEquals(registeredIds[k++], juce::String(layer) + ".follow." + what);
                registeredIds.removeRange(first, followerCount); // the checks below as they were
            }
            // 0.26.0 (D621): A G1 Tune, A G1 Files ... B G3 Files, after everything there was before
            {
                const int first = registeredIds.size() - ownRecordingsCount;
                expectEquals(registeredIds[first - 1], juce::String("soundOwnTempo"), "after 0.23.0's last");
                int k = first;
                for (const char* layer : { "pA", "pB" })
                    for (int slot = 1; slot <= 3; ++slot)
                        for (const char* what : { "tune", "files" })
                            expectEquals(registeredIds[k++], juce::String(layer) + ".g" + juce::String(slot) + "." + what);
                registeredIds.removeRange(first, ownRecordingsCount); // the checks below as they were
            }
            // 0.23.0 (D596, D597): A's 16 step accents, then B's, then Own Tempo, after everything there was before
            {
                const int first = registeredIds.size() - stepAccentCount - ownTempoCount;
                expectEquals(registeredIds[first - 1], juce::String("pB.voice.slide"), "after 0.20.0's last");
                for (int i = 0; i < stepAccentCount; ++i)
                    expectEquals(registeredIds[first + i], juce::String(i < 16 ? "pA" : "pB") + ".step.accent" + juce::String(i % 16 + 1));
                expectEquals(registeredIds[registeredIds.size() - 1], juce::String("soundOwnTempo"));
                registeredIds.removeRange(first, stepAccentCount + ownTempoCount); // the checks below as they were
            }
            // 0.20.0 (D588): A's Accent, Accent Threshold and Slide, then B's, after everything there was before
            {
                const int first = registeredIds.size() - accentSlideCount;
                expectEquals(registeredIds[first - 1], juce::String("pB.voice.wheelToGlfo1"), "after 0.19.0's last");
                const juce::StringArray wanted { "pA.voice.accent", "pA.voice.accentThreshold", "pA.voice.slide",
                                                 "pB.voice.accent", "pB.voice.accentThreshold", "pB.voice.slide" };
                for (int i = 0; i < wanted.size(); ++i)
                    expectEquals(registeredIds[first + i], wanted[i]);
                registeredIds.removeRange(first, accentSlideCount); // the checks below as they were
            }
            // 0.19.0 (D582): A's Target and Wheel, then B's, after everything there was before
            {
                const int first = registeredIds.size() - egTargetWheelCount;
                expectEquals(registeredIds[first - 1], juce::String("pB.fx8.bypass"), "after the last Bypass");
                expectEquals(registeredIds[first], juce::String("pA.voice.env2Target"));
                expectEquals(registeredIds[first + 1], juce::String("pA.voice.wheelToGlfo1"));
                expectEquals(registeredIds[first + 2], juce::String("pB.voice.env2Target"));
                expectEquals(registeredIds[first + 3], juce::String("pB.voice.wheelToGlfo1"));
                registeredIds.removeRange(first, egTargetWheelCount); // the checks below as they were
            }
            for (const auto* slotId : { "f1.type", "f1.p1", "f6.type", "f6.p12" })
                expect(registeredIds.contains(slotId), juce::String("missing ") + slotId);
            // The switches come after every parameter there was before, A's slots, B's, then the master's, so none of
            // those moved (WP10); then the six Normalize switches (D446), so none of those moved either.
            juce::StringArray switches;
            for (const auto part : { "pA.", "pB." })
            {
                for (const auto* kind : { "g", "p" })
                    for (int i = 1; i <= 3; ++i)
                        switches.add(juce::String(part) + kind + juce::String(i) + ".on");
                for (int i = 1; i <= 6; ++i)
                    switches.add(juce::String(part) + "i" + juce::String(i) + ".on");
            }
            for (int i = 1; i <= 6; ++i)
                switches.add("f" + juce::String(i) + ".on");
            expectEquals(switches.size(), slotSwitchCount);
            const int firstSwitch = registeredIds.size() - slotSwitchCount - normalizeCount - bypassCount;
            for (int i = 0; i < slotSwitchCount; ++i)
                expectEquals(registeredIds[firstSwitch + i], switches[i]);
            expectEquals(registeredIds[firstSwitch - 1], juce::String("pB.genv.times"), "after the last parameter there was before");
            for (int i = 0; i < normalizeCount; ++i)
                expectEquals(registeredIds[firstSwitch + slotSwitchCount + i],
                             juce::String(i < 3 ? "pA.g" : "pB.g") + juce::String(i % 3 + 1) + ".norm", "Normalize after the switches");
            // then the routings' Bypass switches (WP16), so none of those moved either: A's 24 rows and 8 routes, then B's
            const int firstBypass = registeredIds.size() - bypassCount;
            expectEquals(registeredIds[firstBypass], juce::String("pA.mod1.bypass"), "Bypass last");
            expectEquals(registeredIds[firstBypass + 24], juce::String("pA.fx1.bypass"));
            expectEquals(registeredIds[firstBypass + 32], juce::String("pB.mod1.bypass"));
            expectEquals(registeredIds[registeredIds.size() - 1], juce::String("pB.fx8.bypass"));
            expectEquals(registeredIds.indexOf("pA.mod1.curve") + 1, registeredIds.indexOf("pA.mod2.src"), "a matrix row's own five as before");
            for (const auto& id : switches)
                expectEquals(processor.getValueTreeState().getParameter(id)->getCurrentValueAsText(), juce::String("On"), id + " is on");

            for (const auto* expectedId : coolsynth::parameters::allParameterIds)
                expect(registeredIds.contains(expectedId));
            for (const auto* partId : { "pA.g1.type", "pA.g3.amount", "pA.p1.p8", "pA.env3.oneShot", "pA.env3.times", "pB.env1.times", "pA.genv.times", "pB.genv.times", "pA.lfo2.oneShot", "pA.mod24.curve", "pA.mod1.src", "pA.genv.trigger", "pA.step.slide16", "pA.chaos.rate", "pA.glfo1.division", "pA.voice.wheelToLfo1", "pA.voice.drift", "pA.play.glideLegato" })
                expect(registeredIds.contains(partId), juce::String("missing ") + partId);
        }

        beginTest("init_patch_resets_all_automatable_parameters_to_defaults");
        {
            SynthAudioProcessor processor;
            auto& apvts = processor.getValueTreeState();

            apvts.getParameter("f1.type")->setValueNotifyingHost(1.0f);
            apvts.getParameter("masterGainDb")->setValueNotifyingHost(1.0f);
            apvts.getParameter("pA.g2.fine")->setValueNotifyingHost(0.0f);
            apvts.getParameter("pA.voice.env2ToP1")->setValueNotifyingHost(0.0f);

            processor.resetAutomatableParametersToDefaults();

            expectWithinAbsoluteError(apvts.getParameter("f1.type")->getValue(),
                                      apvts.getParameter("f1.type")->getDefaultValue(),
                                      0.0001f);
            // P1 defaults to the ladder: its cutoff parameter stores 3200 Hz in normalised form.
            expectWithinAbsoluteError(apvts.getRawParameterValue("pA.p1.p1")->load(),
                                      std::log(3200.0f / 20.0f) / std::log(1000.0f),
                                      0.0001f);
            expectWithinAbsoluteError(apvts.getRawParameterValue("pA.voice.env2ToP1")->load(),
                                      0.2f,
                                      0.0001f);
            expectWithinAbsoluteError(apvts.getRawParameterValue("pA.g2.fine")->load(),
                                      0.0f,
                                      0.0001f);
            expectWithinAbsoluteError(apvts.getRawParameterValue("pA.env1.sustain")->load(),
                                      1.0f,
                                      0.0001f);
        }

        beginTest("patch_round_trip_restores_parameter_values_in_fresh_processor");
        {
            SynthAudioProcessor source;
            SynthAudioProcessor target;

            auto& sourceState = source.getValueTreeState();
            sourceState.getParameter("pA.g1.type")->setValueNotifyingHost(0.0f);
            sourceState.getParameter("pA.voice.env2ToP1")->setValueNotifyingHost(0.75f);
            sourceState.getParameter(coolsynth::parameters::ids::arpEnabled)->setValueNotifyingHost(1.0f);
            sourceState.getParameter("f2.p3")->setValueNotifyingHost(0.35f);

            auto stateXml = source.createParameterStateXml();
            auto patchXml = coolsynth::presets::createWrappedPatchXml(*stateXml,
                                                                      source.getParameterStateTypeName());
            auto parsed = coolsynth::presets::parseWrappedPatchXml(*patchXml,
                                                                   target.getParameterStateTypeName());

            expect(parsed.succeeded());
            expect(parsed.parameterStateXml != nullptr);
            expect(target.applyParameterStateXml(*parsed.parameterStateXml));
            expectWithinAbsoluteError(target.getValueTreeState().getParameter("pA.g1.type")->getValue(),
                                      0.0f,
                                      0.0001f);
            expectWithinAbsoluteError(target.getValueTreeState().getRawParameterValue("pA.voice.env2ToP1")->load(),
                                      0.5f, // normalised 0.75 on a -1..1 range
                                      0.0001f);
            expectWithinAbsoluteError(target.getValueTreeState().getParameter(coolsynth::parameters::ids::arpEnabled)->getValue(),
                                      1.0f,
                                      0.0001f);
            expectWithinAbsoluteError(target.getValueTreeState().getRawParameterValue("f2.p3")->load(),
                                      0.35f,
                                      0.0001f);
        }

        beginTest("patch_wrapper_contains_expected_root_and_single_apvts_child");
        {
            SynthAudioProcessor processor;
            auto stateXml = processor.createParameterStateXml();
            auto patchXml = coolsynth::presets::createWrappedPatchXml(*stateXml,
                                                                      processor.getParameterStateTypeName());

            expect(patchXml->hasTagName(coolsynth::presets::patchRootTag));
            expectEquals(patchXml->getNumChildElements(), 1);
            expect(patchXml->getChildElement(0)->hasTagName(processor.getParameterStateTypeName()));
        }

        beginTest("patch_loader_rejects_wrong_root_or_missing_state_child");
        {
            juce::XmlElement wrongRoot("WRONG_ROOT");
            auto parsed1 = coolsynth::presets::parseWrappedPatchXml(wrongRoot, "CoolSynthState");
            expect(!parsed1.succeeded());
            expect(parsed1.error == coolsynth::presets::PatchStateError::invalidRootTag);

            juce::XmlElement goodRoot(coolsynth::presets::patchRootTag);
            goodRoot.setAttribute("formatVersion", coolsynth::presets::patchFormatVersion);
            goodRoot.setAttribute("stateType", "CoolSynthState");
            auto parsed2 = coolsynth::presets::parseWrappedPatchXml(goodRoot, "CoolSynthState");
            expect(!parsed2.succeeded());
            expect(parsed2.error == coolsynth::presets::PatchStateError::missingParameterState);
        }

        beginTest("patch_loader_rejects_legacy_version_and_wrong_state_type");
        {
            SynthAudioProcessor processor;
            auto stateXml = processor.createParameterStateXml();
            expect(stateXml != nullptr);

            if (stateXml != nullptr)
            {
                auto legacyPatchXml = coolsynth::presets::createWrappedPatchXml(*stateXml,
                                                                                processor.getParameterStateTypeName());
                legacyPatchXml->setAttribute("formatVersion", 7); // before the V3 contract; since WP07 only this version loads (D375)
                auto parsedLegacy = coolsynth::presets::parseWrappedPatchXml(*legacyPatchXml,
                                                                             processor.getParameterStateTypeName());
                expect(!parsedLegacy.succeeded());
                expect(parsedLegacy.error == coolsynth::presets::PatchStateError::unsupportedFormatVersion);

                auto wrongStateTypePatchXml = coolsynth::presets::createWrappedPatchXml(*stateXml,
                                                                                        processor.getParameterStateTypeName());
                wrongStateTypePatchXml->setAttribute("stateType", "LegacyCoolSynthState");
                auto parsedWrongStateType = coolsynth::presets::parseWrappedPatchXml(*wrongStateTypePatchXml,
                                                                                     processor.getParameterStateTypeName());
                expect(!parsedWrongStateType.succeeded());
                expect(parsedWrongStateType.error == coolsynth::presets::PatchStateError::unexpectedStateType);
            }
        }

        beginTest("patch_xml_excludes_standalone_and_midi_learn_keys");
        {
            SynthAudioProcessor processor;
            auto stateXml = processor.createParameterStateXml();
            auto patchXml = coolsynth::presets::createWrappedPatchXml(*stateXml,
                                                                      processor.getParameterStateTypeName());
            auto xmlString = patchXml->toString();

            expect(!xmlString.contains("audioSetup"));
            expect(!xmlString.contains("midiInputIdentifier"));
            expect(!xmlString.contains("midiInputName"));
            expect(!xmlString.contains("midiLearnMappings"));
        }

        beginTest("patch_loader_sanitizes_extra_root_properties_and_unknown_children");
        {
            SynthAudioProcessor source;
            SynthAudioProcessor target;

            auto& sourceState = source.getValueTreeState();
            sourceState.getParameter("f1.p3")->setValueNotifyingHost(0.65f);
            // the last real type (1.0: the list's spares after it)
            auto* lastType = sourceState.getParameter("f1.type");
            const float last = lastType->convertTo0to1(static_cast<float>(coolsynth::parameters::offeredChoices(*lastType) - 1));
            lastType->setValueNotifyingHost(last);

            auto stateXml = source.createParameterStateXml();
            expect(stateXml != nullptr);

            stateXml->setAttribute("midiInputIdentifier", "should-not-load");
            auto* standaloneOnlyChild = stateXml->createNewChildElement("STANDALONE_ONLY");
            standaloneOnlyChild->setAttribute("value", "bad");

            expect(target.applyParameterStateXml(*stateXml));

            auto& targetState = target.getValueTreeState();
            expectWithinAbsoluteError(targetState.getRawParameterValue("f1.p3")->load(),
                                      0.65f,
                                      0.0001f);
            expectWithinAbsoluteError(targetState.getParameter("f1.type")->getValue(),
                                      last,
                                      0.0001f);

            auto sanitizedXml = target.createParameterStateXml();
            auto xmlString = sanitizedXml->toString();
            expect(!xmlString.contains("midiInputIdentifier"));
            expect(!xmlString.contains("STANDALONE_ONLY"));
        }

        beginTest("patch_loader_rejects_duplicate_parameter_ids");
        {
            SynthAudioProcessor processor;
            auto stateXml = processor.createParameterStateXml();
            expect(stateXml != nullptr);

            auto* firstChild = stateXml->getChildElement(0);
            expect(firstChild != nullptr);

            if (firstChild != nullptr)
            {
                auto* duplicateChild = new juce::XmlElement(*firstChild);
                duplicateChild->setAttribute("value", 0.99f);
                stateXml->addChildElement(duplicateChild);
            }

            expect(!processor.applyParameterStateXml(*stateXml));
        }

        beginTest("patch_loader_rejects_incomplete_or_partial_overlap_parameter_state");
        {
            SynthAudioProcessor processor;
            auto fullStateXml = processor.createParameterStateXml();
            expect(fullStateXml != nullptr);

            if (fullStateXml != nullptr)
            {
                auto incompleteStateXml = std::make_unique<juce::XmlElement>(*fullStateXml);
                incompleteStateXml->removeChildElement(incompleteStateXml->getChildElement(0), true);
                expect(!processor.applyParameterStateXml(*incompleteStateXml));
            }

            juce::XmlElement partialOverlapState(processor.getParameterStateTypeName());
            auto* child = partialOverlapState.createNewChildElement("PARAM");
            child->setAttribute("id", "pA.p1.p1");
            child->setAttribute("value", 250.0f);

            expect(!processor.applyParameterStateXml(partialOverlapState));
            expectWithinAbsoluteError(processor.getValueTreeState().getRawParameterValue("pA.p1.p1")->load(),
                                      std::log(3200.0f / 20.0f) / std::log(1000.0f), // the ladder default, normalised
                                      0.1f);
        }

        beginTest("patch_file_write_and_read_round_trip_succeeds");
        {
            SynthAudioProcessor source;
            auto& sourceState = source.getValueTreeState();
            sourceState.getParameter(coolsynth::parameters::ids::arpEnabled)->setValueNotifyingHost(1.0f);
            sourceState.getParameter("f1.p3")->setValueNotifyingHost(0.42f);

            auto stateXml = source.createParameterStateXml();
            expect(stateXml != nullptr);

            auto patchXml = coolsynth::presets::createWrappedPatchXml(*stateXml,
                                                                      source.getParameterStateTypeName());
            expect(patchXml != nullptr);

            auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                               .getChildFile("CoolSynthPatchStateTests");
            tempDir.createDirectory();
            auto patchFile = tempDir.getChildFile("round-trip-test" + juce::String(coolsynth::presets::defaultPatchExtension));
            patchFile.deleteFile();

            auto writeResult = coolsynth::presets::writePatchFile(patchFile, *patchXml);
            expect(writeResult.succeeded());
            expect(patchFile.existsAsFile());

            auto readResult = coolsynth::presets::readPatchFile(patchFile,
                                                                source.getParameterStateTypeName());
            expect(readResult.succeeded());
            expect(readResult.parameterStateXml != nullptr);

            if (readResult.parameterStateXml != nullptr)
            {
                SynthAudioProcessor target;
                expect(target.applyParameterStateXml(*readResult.parameterStateXml));
                expectWithinAbsoluteError(target.getValueTreeState().getParameter(coolsynth::parameters::ids::arpEnabled)->getValue(),
                                          1.0f,
                                          0.0001f);
                expectWithinAbsoluteError(target.getValueTreeState().getRawParameterValue("f1.p3")->load(),
                                          0.42f,
                                          0.0001f);
            }

            patchFile.deleteFile();
            tempDir.deleteRecursively();
        }

        beginTest("factory_bank_reads_cleanly_and_every_preset_applies_without_problems");
        {
            const auto& errors = coolsynth::presets::getFactoryBankErrors();
            expect(errors.isEmpty(), errors.joinIntoString("\n"));
            expect(coolsynth::presets::getFactoryPresetCount() >= 14);
            expect(coolsynth::presets::getFactoryPreset(0).category == "Workshop");

            SynthAudioProcessor processor;
            juce::StringArray names;
            for (int index = 0; index < coolsynth::presets::getFactoryPresetCount(); ++index)
            {
                const auto& preset = coolsynth::presets::getFactoryPreset(index);
                expect(preset.category.isNotEmpty(), preset.name + " has no room");
                // A name is unique within its room: a room may hold a model of an instrument another room has recorded.
                const auto fullName = preset.category + ": " + preset.name;
                expect(! names.contains(fullName), "two presets are called " + fullName);
                names.add(fullName);
                const auto problems = coolsynth::presets::applyFactoryPreset(processor.getValueTreeState(), preset);
                expect(problems.isEmpty(), problems.joinIntoString("\n"));
            }
        }

        beginTest("factory_presets_round_trip_through_wrapped_patch_state");
        {
            const auto compareStates = [this](const SynthAudioProcessor& source,
                                              const SynthAudioProcessor& target)
            {
                for (const auto* parameterId : coolsynth::parameters::allParameterIds)
                {
                    const auto* sourceValue = source.getValueTreeState().getRawParameterValue(parameterId);
                    const auto* targetValue = target.getValueTreeState().getRawParameterValue(parameterId);
                    expect(sourceValue != nullptr);
                    expect(targetValue != nullptr);

                    if (sourceValue != nullptr && targetValue != nullptr)
                    {
                        expectWithinAbsoluteError(sourceValue->load(),
                                                  targetValue->load(),
                                                  0.01f);
                    }
                }
            };

            for (int presetIndex = 0; presetIndex < coolsynth::presets::getFactoryPresetCount(); ++presetIndex)
            {
                SynthAudioProcessor source;
                SynthAudioProcessor target;

                coolsynth::presets::applyFactoryPreset(source.getValueTreeState(),
                                                       coolsynth::presets::getFactoryPreset(presetIndex));

                auto stateXml = source.createParameterStateXml();
                expect(stateXml != nullptr);

                if (stateXml == nullptr)
                    continue;

                auto patchXml = coolsynth::presets::createWrappedPatchXml(*stateXml,
                                                                          source.getParameterStateTypeName());
                auto parsed = coolsynth::presets::parseWrappedPatchXml(*patchXml,
                                                                       target.getParameterStateTypeName());
                expect(parsed.succeeded());
                expect(parsed.parameterStateXml != nullptr);

                if (parsed.parameterStateXml == nullptr)
                    continue;

                expect(target.applyParameterStateXml(*parsed.parameterStateXml));
                compareStates(source, target);
            }
        }

        beginTest("processor_state_loader_rejects_unwrapped_or_legacy_wrapped_state");
        {
            SynthAudioProcessor source;
            SynthAudioProcessor target;

            source.getValueTreeState().getParameter("f1.p3")->setValueNotifyingHost(0.61f);
            target.getValueTreeState().getParameter("f1.p3")->setValueNotifyingHost(0.12f);

            auto bareStateXml = source.createParameterStateXml();
            expect(bareStateXml != nullptr);

            if (bareStateXml != nullptr)
            {
                juce::MemoryBlock bareStateData;
                AudioProcessorXmlHarness::writeXmlToBinary(*bareStateXml, bareStateData);
                target.setStateInformation(bareStateData.getData(), static_cast<int> (bareStateData.getSize()));

                expectWithinAbsoluteError(target.getValueTreeState().getRawParameterValue("f1.p3")->load(),
                                          0.12f,
                                          0.0001f);

                juce::MemoryBlock wrappedStateData;
                source.getStateInformation(wrappedStateData);
                auto wrappedStateXml = AudioProcessorXmlHarness::readXmlFromBinary(wrappedStateData.getData(),
                                                                                   static_cast<int> (wrappedStateData.getSize()));
                expect(wrappedStateXml != nullptr);

                if (wrappedStateXml != nullptr)
                {
                    wrappedStateXml->setAttribute("formatVersion", 1);

                    juce::MemoryBlock legacyWrappedStateData;
                    AudioProcessorXmlHarness::writeXmlToBinary(*wrappedStateXml, legacyWrappedStateData);
                    target.setStateInformation(legacyWrappedStateData.getData(),
                                               static_cast<int> (legacyWrappedStateData.getSize()));

                    expectWithinAbsoluteError(target.getValueTreeState().getRawParameterValue("f1.p3")->load(),
                                              0.12f,
                                              0.0001f);
                }
            }
        }
    }
};

static PatchStateTests patchStateTests;

/*
    The saved format since WP10 (D375, D380, D382, D415): a project's or the app's state of version 20 and a saved sound
    of version 19 go round whole, every parameter named, with the sound's 8 macro names, both layers' Own arp, each
    envelope's Times, each slot's switch, the sound's kind and a file's levelling gain; anything older
    (or newer) is refused and changes nothing, with no migration. Since K1 (WP15) a later version also opens these,
    a setting they do not name at its default (LoadingKeepingTests). The migrations of older versions (the fixed master
    effects, the old layer modes, one arp for both layers, the Sample slices, the Noise and SVF choices, the newer
    parameters at their defaults) are gone, and their tests with them. Heap processors: the test runner's stack frame
    is small in Debug.
*/
class SavedFormatTests final : public juce::UnitTest
{
public:
    SavedFormatTests() : juce::UnitTest("Saved format", "Presets") {}

    void runTest() override
    {
        namespace pv3 = coolsynth::parameters::v3;
        auto value = [](SynthAudioProcessor& p, const juce::String& id) { return p.getValueTreeState().getParameter(id)->getValue(); };
        auto set = [](SynthAudioProcessor& p, const juce::String& id, const juce::String& text)
        {
            auto* parameter = p.getValueTreeState().getParameter(id);
            parameter->setValueNotifyingHost(parameter->getValueForText(text));
        };
        // A sound with both layers' switches set apart, a macro turned and two macros named (Supersaw names 1 to 4).
        auto makeSource = [&]
        {
            auto source = std::make_unique<SynthAudioProcessor>();
            for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
                if (coolsynth::presets::getFactoryPreset(i).name == "Supersaw")
                    source->setCurrentProgram(i);
            set(*source, "arpLayers", "A"); // 0.31.0: the arp's Layers, A+B by default (D640)
            set(*source, "macro4", "40 %"); // a macro's value (a free 5 to 8 is its default's setting since WP31)
            set(*source, "pA.play.mode", "Mono");
            set(*source, "pA.env2.times", "200 %"); // Times (D382), as it reads (D388)
            set(*source, "pB.env3.times", "25 %");
            set(*source, "pA.genv.times", "400 %"); // the global envelope's (D388)
            set(*source, "pA.p1.on", "Off");      // a slot switched off (WP10)
            set(*source, "f2.on", "Off");
            set(*source, "pB.g3.norm", "Off"); // a file at its own level (D446)
            source->setSoundKind("Pad");          // its kind, and a file's levelling gain (D415)
            source->setUserFile(1, 2, "Pads/Glass.wav");
            source->setUserFileGain(1, 2, -4.5f);
            return source;
        };
        auto stateOf = [](SynthAudioProcessor& p, int version)
        {
            juce::MemoryBlock block;
            p.getStateInformation(block);
            auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
            if (version > 0)
            {
                root->setAttribute("formatVersion", version);
                root->setAttribute("readableFrom", version); // a newer one not readable by this version (1.0)
            }
            juce::MemoryBlock out;
            juce::AudioProcessor::copyXmlToBinary(*root, out);
            return out;
        };

        beginTest("a_state_of_this_version_goes_round_whole");
        {
            auto source = makeSource();
            const auto block = stateOf(*source, 0);
            auto root = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
            expectEquals(root->getIntAttribute("formatVersion"), 34); // 0.35.0: the four-band EQ
            auto* parameters = root->getChildByName(source->getParameterStateTypeName());
            int named = 0;
            for (auto* child : parameters->getChildWithTagNameIterator("PARAM"))
                named += child->hasAttribute("id") ? 1 : 0;
            expectEquals(named, source->getParameters().size(), "the state names every parameter");

            auto target = std::make_unique<SynthAudioProcessor>();
            target->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
            for (auto* p : source->getParameters())
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(p))
                    expectWithinAbsoluteError(value(*target, withId->paramID), p->getValue(), 1.0e-4f, withId->paramID);
            expect(target->macroNames() == source->macroNames(), "the 8 names");
            expectEquals(target->macroNames()[1], juce::String("Thickness"));
            expect(target->macroNames()[4].isEmpty(), "5 to 8 free");
            expectEquals(target->getValueTreeState().getParameter("arpLayers")->getCurrentValueAsText(), juce::String("A"));
            expectEquals(target->getValueTreeState().getRawParameterValue("pA.env2.times")->load(), 2.0f, "Times kept");
            expectEquals(target->getValueTreeState().getRawParameterValue("pB.env3.times")->load(), 0.25f);
            expectEquals(target->getValueTreeState().getRawParameterValue("pA.env1.times")->load(), 1.0f, "an untouched Times at 1");
            expectEquals(target->getValueTreeState().getRawParameterValue("pA.genv.times")->load(), 4.0f, "the global envelope's Times kept");
            expectEquals(target->getValueTreeState().getParameter("pA.p1.on")->getCurrentValueAsText(), juce::String("Off"), "a slot off kept");
            expectEquals(target->getValueTreeState().getParameter("f2.on")->getCurrentValueAsText(), juce::String("Off"));
            expectEquals(target->getValueTreeState().getParameter("pA.g1.on")->getCurrentValueAsText(), juce::String("On"));
            expectEquals(target->getValueTreeState().getParameter("pB.g3.norm")->getCurrentValueAsText(), juce::String("Off"), "Normalize off kept");
            expectEquals(target->getValueTreeState().getParameter("pA.g1.norm")->getCurrentValueAsText(), juce::String("On"), "on by default");
            expectEquals(target->soundKind(), juce::String("Pad"), "the kind kept");
            expectEquals(target->getUserFile(1, 2), juce::String("Pads/Glass.wav"));
            expectEquals(target->getUserFileGain(1, 2), -4.5f, "the levelling gain kept");
            expectEquals(target->getUserFileGain(0, 1), 0.0f, "none known: 0 dB");
            expect(target->takeStateNotice().isEmpty(), "nothing to say");
        }

        beginTest("a_state_of_version_20_is_refused_and_changes_nothing");
        {
            auto source = makeSource();
            for (const int version : { 20, 9, 35 }) // 0.35.0 writes 34: 35 is newer
            {
                const auto old = stateOf(*source, version);
                auto target = std::make_unique<SynthAudioProcessor>();
                const auto before = target->createParameterStateXml()->toString();
                const auto namesBefore = target->macroNames();
                const auto nameBefore = target->getPatchName();
                target->setStateInformation(old.getData(), static_cast<int>(old.getSize()));
                expect(target->createParameterStateXml()->toString() == before, "version " + juce::String(version) + ": no parameter changed");
                expect(target->macroNames() == namesBefore && target->getPatchName() == nameBefore, "nor the names");
                const auto said = target->takeStateNotice();
                logMessage("version " + juce::String(version) + ": \"" + said + "\"");
                expect(said.contains(version < 21 ? "older" : "newer"), said);
                expect(target->takeStateNotice().isEmpty(), "said once");
            }
        }

        beginTest("a_saved_sound_of_this_version_goes_round_and_one_of_19_is_refused");
        {
            const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("CoolSynthSavedFormat");
            folder.createDirectory();
            auto source = makeSource();
            auto stateXml = source->createParameterStateXml();
            auto patchXml = coolsynth::presets::createWrappedPatchXml(*stateXml, source->getParameterStateTypeName());
            expectEquals(patchXml->getIntAttribute("formatVersion"), 33); // 0.35.0: the four-band EQ
            juce::StringArray names;
            for (const auto& n : source->macroNames())
                names.add(n);
            patchXml->setAttribute("name", "Round");
            patchXml->setAttribute("macros", names.joinIntoString(","));
            patchXml->setAttribute("kind", source->soundKind());
            const auto file = folder.getChildFile("round.cspatch");
            expect(coolsynth::presets::writePatchFile(file, *patchXml).succeeded());

            auto target = std::make_unique<SynthAudioProcessor>();
            expect(target->loadMySound(file), "a sound of this version loads");
            expect(target->macroNames() == source->macroNames(), "its 8 names");
            expectEquals(target->getValueTreeState().getParameter("arpLayers")->getCurrentValueAsText(), juce::String("A"));
            expectEquals(target->getValueTreeState().getParameter("macro4")->getCurrentValueAsText(), juce::String("40 %"));
            expectEquals(target->getValueTreeState().getRawParameterValue("pA.env2.times")->load(), 2.0f, "the saved sound keeps Times");
            expectEquals(target->getValueTreeState().getRawParameterValue("pB.env3.times")->load(), 0.25f);
            expectEquals(target->getValueTreeState().getRawParameterValue("pA.genv.times")->load(), 4.0f);
            expectEquals(target->getValueTreeState().getParameter("pA.p1.on")->getCurrentValueAsText(), juce::String("Off"), "the saved sound keeps a slot off");
            expectEquals(target->getValueTreeState().getParameter("pB.g3.norm")->getCurrentValueAsText(), juce::String("Off"), "and Normalize");
            expectEquals(target->soundKind(), juce::String("Pad"), "and its kind");
            expectEquals(target->getUserFileGain(1, 2), -4.5f, "and the file's levelling gain");

            patchXml->setAttribute("formatVersion", 19);
            const auto old = folder.getChildFile("old.cspatch");
            expect(coolsynth::presets::writePatchFile(old, *patchXml).succeeded());
            const auto parsed = coolsynth::presets::readPatchFile(old, source->getParameterStateTypeName());
            expect(! parsed.succeeded() && parsed.error == coolsynth::presets::PatchStateError::unsupportedFormatVersion);
            logMessage("a saved sound of 19: \"" + parsed.message + "\"");
            expect(parsed.message.contains("older"), parsed.message);
            auto fresh = std::make_unique<SynthAudioProcessor>();
            const auto before = fresh->createParameterStateXml()->toString();
            expect(! fresh->loadMySound(old), "refused");
            expect(! fresh->loadMySoundIntoLayer(old, 1), "into a layer too");
            expect(fresh->createParameterStateXml()->toString() == before, "nothing changed");
            folder.deleteRecursively();
        }
    }
};

static SavedFormatTests savedFormatTests;


// A saved sound's path from a project made on another computer (JUCE 9.0.5 reads "/Users/..." as a full path on
// Windows): only a path that names a place here is opened.
class SavedPathTests final : public juce::UnitTest
{
public:
    SavedPathTests() : juce::UnitTest("Saved paths", "CoolSynth") {}

    void runTest() override
    {
        beginTest("a_path_from_a_mac_or_without_a_drive_is_not_opened_on_windows");
       #if JUCE_WINDOWS
        expect(coolsynth::isFullPathHere(R"(C:\Users\me\a.xml)"));
        expect(coolsynth::isFullPathHere("d:/Sounds/a.xml"));
        expect(coolsynth::isFullPathHere(R"(\\server\share\a.xml)"));
        expect(! coolsynth::isFullPathHere("/Users/me/My Sounds/a.xml"), "a Mac path");
        expect(! coolsynth::isFullPathHere(R"(\Sounds\a.xml)"), "no drive");
        expect(! coolsynth::isFullPathHere("C:a.xml"), "relative to a drive");
       #else
        expect(coolsynth::isFullPathHere("/Users/me/My Sounds/a.xml"));
        expect(! coolsynth::isFullPathHere(R"(C:\Users\me\a.xml)"), "a Windows path");
       #endif
        expect(! coolsynth::isFullPathHere("a.xml"));
        expect(! coolsynth::isFullPathHere(""));
    }
};

static SavedPathTests savedPathTests;


/*
    Opt-in (COOLSYNTH_STATE_BLOB=a file): a state as a host stored it (JUCE's "VC2!" block, e.g. taken out of an FL
    Studio project), given to a new processor as a host does when it opens a project; says whether it was taken.
    The DAW round of 2026-11-20: FL Studio reopened a project with an empty channel where CoolSynth was.
*/
class HostStateBlobTests final : public juce::UnitTest
{
public:
    HostStateBlobTests() : juce::UnitTest("Host state blob", "Presets") {}

    void runTest() override
    {
        const auto path = juce::SystemStats::getEnvironmentVariable("COOLSYNTH_STATE_BLOB", {});
        if (path.isEmpty())
        {
            beginTest("not asked for (COOLSYNTH_STATE_BLOB unset)"); // 0.22.0: a group names a test
            return;
        }
        beginTest("a host's stored state, opened");
        juce::MemoryBlock blob;
        expect(juce::File(path).loadFileAsData(blob), "the file reads");
        auto stored = juce::AudioProcessor::getXmlFromBinary(blob.getData(), static_cast<int>(blob.getSize()));
        expect(stored != nullptr, "the block is JUCE's binary XML");
        if (stored == nullptr)
            return;
        logMessage("stored: " + stored->getTagName() + " formatVersion " + stored->getStringAttribute("formatVersion")
                   + ", sound '" + stored->getStringAttribute("patchName") + "', edited " + stored->getStringAttribute("patchDirty"));
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setPlayConfigDetails(0, 2, 48000.0, 256);
        synth->prepareToPlay(48000.0, 256);
        const bool dirtyBefore = synth->isPatchDirty();
        synth->setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
        logMessage("after opening: sound '" + synth->getPatchName() + "', edited " + juce::String(synth->isPatchDirty() ? "yes" : "no")
                   + " (a new one: " + juce::String(dirtyBefore ? "yes" : "no") + ")");
        expect(synth->isPatchDirty() == (stored->getStringAttribute("patchDirty") == "1"), "the stored state was taken, edited mark and all");
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        float loudest = 0.0f;
        for (int block = 0; block < 40; ++block)
        {
            buffer.clear();
            synth->processBlock(buffer, midi);
            midi.clear();
            loudest = juce::jmax(loudest, buffer.getMagnitude(0, 256));
        }
        logMessage("middle C after opening: loudest " + juce::String(juce::Decibels::gainToDecibels(loudest), 1) + " dBFS");
        expectGreaterThan(loudest, 0.001f, "it plays");
    }
};

static HostStateBlobTests hostStateBlobTests;
