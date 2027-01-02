// The app's audio device on a first start (docs/design/LATENCY.md, "The app opens WASAPI shared"): with no saved choice
// it prefers Windows Audio's low-latency mode, then its exclusive mode, then the shared one, and asks for 128 samples;
// a mode whose device does not open gives way to the next, without a dialog; a saved choice is never overridden.
// And its output channels: the stereo pair chosen on a device with more than two outputs, kept over a restart, given
// up for the first pair where the device has no such pair.
// Played on stand-in device types named as JUCE's own ones, so no real device is opened.

#include <algorithm>
#include <array>
#include <memory>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "StandInAudioDevice.h"
#include "plugin/SynthAudioProcessor.h"
#include "standalone/SettingsStore.h"
#include "standalone/StandaloneAudioSupport.h"

namespace
{
    using coolsynth::tests::StandInDevice;
    using coolsynth::tests::StandInType;

    /** A device manager with the three WASAPI modes and DirectSound as stand-ins, the shared mode open first, as JUCE's
        standalone holder leaves it before CoolSynth chooses. */
    std::unique_ptr<juce::AudioDeviceManager> managerWith(bool lowLatencyOpens, bool exclusiveOpens, bool sharedOpens = true)
    {
        auto manager = std::make_unique<juce::AudioDeviceManager>();
        manager->addAudioDeviceType(std::make_unique<StandInType>("Windows Audio", sharedOpens));
        manager->addAudioDeviceType(std::make_unique<StandInType>("Windows Audio (Exclusive Mode)", exclusiveOpens));
        manager->addAudioDeviceType(std::make_unique<StandInType>("Windows Audio (Low Latency Mode)", lowLatencyOpens));
        manager->addAudioDeviceType(std::make_unique<StandInType>("DirectSound", true));
        (void) manager->initialise(0, 2, nullptr, true);
        return manager;
    }
}

class AudioDeviceChoiceTests final : public juce::UnitTest
{
public:
    AudioDeviceChoiceTests() : juce::UnitTest("Audio device on a first start", "Audio") {}

    void runTest() override
    {
        namespace cs = coolsynth::standalone;
        juce::PropertySet empty;
        const cs::StandaloneSettingsStore firstStart(empty);

        beginTest("a_first_start_takes_the_low_latency_mode_at_128_samples");
        {
            auto manager = managerWith(true, true);
            expectEquals(manager->getCurrentAudioDeviceType(), juce::String("Windows Audio"), "JUCE's own start");
            const auto result = cs::maybeApplyPreferredAudioBackend(*manager, &firstStart);
            expectEquals(result.activeBackendName, juce::String("Windows Audio (Low Latency Mode)"));
            expect(manager->getCurrentAudioDevice() != nullptr);
            expectEquals(manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples(), 128, "128 samples asked for");
        }

        beginTest("a_mode_that_does_not_open_gives_way_to_the_next");
        {
            auto manager = managerWith(false, true);
            const auto result = cs::maybeApplyPreferredAudioBackend(*manager, &firstStart);
            expectEquals(result.activeBackendName, juce::String("Windows Audio (Exclusive Mode)"));
            expectEquals(manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples(), 128);

            auto shared = managerWith(false, false);
            const auto last = cs::maybeApplyPreferredAudioBackend(*shared, &firstStart);
            expectEquals(last.activeBackendName, juce::String("Windows Audio"), "both fail: the shared mode");
            expect(shared->getCurrentAudioDevice() != nullptr, "and it plays");

            auto none = managerWith(false, false, false);
            const auto fallback = cs::maybeApplyPreferredAudioBackend(*none, &firstStart);
            expectEquals(fallback.activeBackendName, juce::String("DirectSound"), "no Windows Audio at all: DirectSound");
        }

        beginTest("a_saved_choice_is_never_overridden");
        {
            juce::PropertySet saved;
            saved.setValue("audioSetup", "<DEVICESETUP deviceType=\"Windows Audio\" audioOutputDeviceName=\"Speakers\" audioDeviceRate=\"44100\" audioDeviceBufferSize=\"441\"/>");
            const cs::StandaloneSettingsStore store(saved);
            auto manager = managerWith(true, true);
            const auto before = manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples();
            const auto result = cs::maybeApplyPreferredAudioBackend(*manager, &store);
            expect(result.persistedAudioSetupFound);
            expectEquals(manager->getCurrentAudioDeviceType(), juce::String("Windows Audio"), "the saved mode kept");
            expectEquals(manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples(), before, "and its size");
        }
    }
};

static AudioDeviceChoiceTests audioDeviceChoiceTests;

namespace
{
    const juce::StringArray phones { "Main L", "Main R", "Phones L", "Phones R", "Talkback" };

    /** A Mac with an interface of `outputs` outputs (none: unplugged), its own speakers and a small mixer of five named
        outputs, started as JUCE's standalone holder starts it, with what the settings kept. */
    std::unique_ptr<juce::AudioDeviceManager> macWith(int outputs, const juce::XmlElement* saved = nullptr)
    {
        std::vector<StandInType::Made> made { { "MacBook Pro Speakers", { "Left", "Right" } }, { "Desk", phones } };
        if (outputs > 0)
            made.push_back({ "XR18", coolsynth::tests::numberedOutputs(outputs) });
        auto manager = std::make_unique<juce::AudioDeviceManager>();
        manager->addAudioDeviceType(std::make_unique<StandInType>("CoreAudio", true, std::move(made)));
        (void) manager->initialise(0, 2, saved, true);
        return manager;
    }

    /** The choice of a device and a pair, as the page's rows make it. */
    juce::String choose(juce::AudioDeviceManager& manager, const juce::String& device, int first)
    {
        auto setup = manager.getAudioDeviceSetup();
        setup.outputDeviceName = device;
        coolsynth::standalone::useOutputPair(setup, first);
        return manager.setAudioDeviceSetup(setup, true);
    }

    juce::String outputsOn(const juce::AudioDeviceManager& manager)
    {
        juce::StringArray on;
        if (auto* device = manager.getCurrentAudioDevice())
            for (int i = 0; i < 64; ++i)
                if (device->getActiveOutputChannels()[i])
                    on.add(juce::String(i + 1));
        return on.joinIntoString(" ");
    }
}

class OutputChannelTests final : public juce::UnitTest
{
public:
    OutputChannelTests() : juce::UnitTest("Audio output channels: a stereo pair of a larger device", "Audio") {}

    void runTest() override
    {
        namespace cs = coolsynth::standalone;
        const juce::ScopedJuceInitialiser_GUI gui;

        beginTest("The pairs offered: none for two outputs, nine for 18, an odd last output in none; names that say more shown");
        {
            StandInDevice two("CoreAudio", true), eighteen("CoreAudio", true, "XR18", coolsynth::tests::numberedOutputs(18)),
                desk("CoreAudio", true, "Desk", phones), windows("Windows Audio", true, "UMC", { "Output channel 1", "Output channel 2", "Output channel 3", "Output channel 4" });
            expect(cs::outputPairs(nullptr).empty() && cs::outputPairs(&two).empty());
            const auto pairs = cs::outputPairs(&eighteen);
            expectEquals(static_cast<int>(pairs.size()), 9);
            expect(pairs.back().first == 16 && pairs.back().name == "17/18" && pairs[7].name == "15/16");
            expectEquals(static_cast<int>(cs::outputPairs(&desk).size()), 2, "Talkback, the fifth, in no pair");
            expectEquals(cs::outputPairs(&desk)[1].name, juce::String(juce::CharPointer_UTF8("3/4 \xc2\xb7 Phones L + Phones R")));
            expectEquals(cs::outputPairs(&windows)[1].name, juce::String("3/4"));
        }

        beginTest("A pair chosen: exactly its two outputs on, and the reading names it; the first pair's reading as ever");
        {
            auto manager = macWith(18);
            expectEquals(outputsOn(*manager), juce::String("1 2"));
            expect(choose(*manager, "XR18", 0).isEmpty());
            expect(! cs::soundOutputWords(*manager).contains("outputs"), cs::soundOutputWords(*manager));
            expect(choose(*manager, "XR18", 14).isEmpty());
            expectEquals(outputsOn(*manager), juce::String("15 16"));
            expectEquals(cs::outputPairInUse(manager->getCurrentAudioDevice()), 14);
            const auto setup = manager->getAudioDeviceSetup();
            expect(! setup.useDefaultOutputChannels && setup.outputChannels.countNumberOfSetBits() == 2 && setup.outputChannels[14] && setup.outputChannels[15]);
            expect(cs::soundOutputWords(*manager).endsWith(juce::CharPointer_UTF8("XR18 \xc2\xb7 outputs 15/16")), cs::soundOutputWords(*manager));
        }

        beginTest("The synth's left and right play on outputs 15 and 16 and nowhere else, its layout stereo");
        {
            auto manager = macWith(18);
            expect(choose(*manager, "XR18", 14).isEmpty());
            auto synth = std::make_unique<SynthAudioProcessor>();
            juce::AudioProcessorPlayer player;
            player.setProcessor(synth.get());
            manager->addAudioCallback(&player);
            auto* device = dynamic_cast<StandInDevice*>(manager->getCurrentAudioDevice());
            expect(device != nullptr);
            expectEquals(synth->getTotalNumOutputChannels(), 2);
            synth->getKeyboardState().noteOn(1, 60, 0.8f);
            std::array<float, 18> peak {};
            for (int block = 0; device != nullptr && block < 20; ++block)
            {
                const auto played = device->playBlock();
                for (int i = 0; i < 18; ++i)
                    peak[static_cast<std::size_t>(i)] = std::max(peak[static_cast<std::size_t>(i)], played.getMagnitude(i, 0, played.getNumSamples()));
            }
            for (int i = 0; i < 18; ++i)
                expect((peak[static_cast<std::size_t>(i)] > 1.0e-3f) == (i == 14 || i == 15), "output " + juce::String(i + 1) + ": " + juce::String(peak[static_cast<std::size_t>(i)]));
            manager->removeAudioCallback(&player);
            player.setProcessor(nullptr);
        }

        beginTest("A restart: the settings file keeps the pair and it opens again");
        const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("coolsynth-output-pair", ".settings");
        std::unique_ptr<juce::XmlElement> saved;
        {
            auto manager = macWith(18);
            expect(choose(*manager, "XR18", 14).isEmpty());
            juce::PropertiesFile settings(file, {});
            const auto state = manager->createStateXml(); // as JUCE's holder saves it (saveAudioDeviceState)
            settings.setValue(cs::audioSetupPropertyKey, state.get());
            expect(settings.save());
        }
        {
            juce::PropertiesFile settings(file, {});
            saved = settings.getXmlValue(cs::audioSetupPropertyKey);
            expect(saved != nullptr);
            auto manager = macWith(18, saved.get());
            expect(! cs::replaceMissingOutputPair(*manager, saved.get()), "nothing to replace");
            expectEquals(manager->getCurrentAudioDevice()->getName(), juce::String("XR18"));
            expectEquals(outputsOn(*manager), juce::String("15 16"));
        }
        (void) file.deleteFile();

        beginTest("A start where the device has fewer outputs: the first pair, and the next start too");
        for (const int outputs : { 2, 8, 15 }) // 15: only one of the two is there
        {
            auto manager = macWith(outputs, saved.get());
            expect(cs::replaceMissingOutputPair(*manager, saved.get()));
            expectEquals(manager->getCurrentAudioDevice()->getName(), juce::String("XR18"));
            expectEquals(outputsOn(*manager), juce::String("1 2"));
            const auto next = manager->createStateXml();
            auto again = macWith(18, next.get());
            expectEquals(outputsOn(*again), juce::String("1 2"));
        }

        // The app running: XR18 on 15/16 and something changes; the manager's message, then the keeper's own change
        const auto settle = [](juce::AudioDeviceManager& manager)
        {
            for (int i = 0; i < 4; ++i)
                manager.dispatchPendingMessages();
        };
        const auto typeOf = [](juce::AudioDeviceManager& manager) { return dynamic_cast<StandInType*>(manager.getCurrentDeviceTypeObject()); };

        beginTest("The app running, the device reopened with fewer outputs: the first pair at once, and sound");
        for (const int outputs : { 2, 8, 15 })
        {
            auto manager = macWith(18);
            const cs::OutputPairKeeper keeper(*manager);
            expect(choose(*manager, "XR18", 14).isEmpty());
            settle(*manager);
            expectEquals(outputsOn(*manager), juce::String("15 16"), "nothing to replace");
            typeOf(*manager)->devices.back().outputs = coolsynth::tests::numberedOutputs(outputs);
            manager->closeAudioDevice();
            manager->restartLastAudioDevice();
            expectEquals(outputsOn(*manager), juce::String(outputs == 15 ? "15" : ""), "before the message");
            settle(*manager);
            expectEquals(manager->getCurrentAudioDevice()->getName(), juce::String("XR18"));
            expectEquals(outputsOn(*manager), juce::String("1 2"), juce::String(outputs) + " outputs");
            expect(cs::noSoundOutputWords(*manager).isEmpty(), cs::noSoundOutputWords(*manager));
            expectEquals(static_cast<int>(cs::outputPairs(manager->getCurrentAudioDevice()).size()), outputs / 2 - (outputs == 2 ? 1 : 0), "the row's pairs");
        }

        beginTest("The app running, the device unplugged: the computer's own output on its first pair; the choice kept for the next start");
        {
            auto manager = macWith(18);
            const cs::OutputPairKeeper keeper(*manager);
            expect(choose(*manager, "XR18", 14).isEmpty());
            settle(*manager);
            typeOf(*manager)->devices.pop_back();
            typeOf(*manager)->tellChanged();
            settle(*manager);
            expect(manager->getCurrentAudioDevice() != nullptr);
            expectEquals(manager->getCurrentAudioDevice()->getName(), juce::String("MacBook Pro Speakers"));
            expectEquals(outputsOn(*manager), juce::String("1 2"));
            expect(cs::noSoundOutputWords(*manager).isEmpty(), cs::noSoundOutputWords(*manager));
            const auto next = manager->createStateXml();
            auto again = macWith(18, next.get());
            expect(! cs::replaceMissingOutputPair(*again, next.get()));
            expectEquals(again->getCurrentAudioDevice()->getName(), juce::String("XR18"));
            expectEquals(outputsOn(*again), juce::String("15 16"));
        }

        beginTest("Outputs chosen that are no pair stay, at a start and while the app runs");
        for (const auto& channels : { std::vector<int> { 0 }, std::vector<int> { 4 }, std::vector<int> { 0, 1, 2, 3 } })
        {
            auto manager = macWith(18);
            const cs::OutputPairKeeper keeper(*manager);
            auto setup = manager->getAudioDeviceSetup();
            setup.outputDeviceName = "XR18";
            setup.useDefaultOutputChannels = false;
            setup.outputChannels.clear();
            for (const int c : channels)
                setup.outputChannels.setBit(c);
            expect(manager->setAudioDeviceSetup(setup, true).isEmpty());
            const auto chosen = outputsOn(*manager);
            settle(*manager);
            expectEquals(outputsOn(*manager), chosen);
            const auto state = manager->createStateXml();
            auto next = macWith(18, state.get());
            expect(! cs::replaceMissingOutputPair(*next, state.get()));
            expectEquals(outputsOn(*next), chosen);
        }

        beginTest("A device that never gives an output is asked once, not for ever");
        {
            auto manager = macWith(18);
            const cs::OutputPairKeeper keeper(*manager);
            expect(choose(*manager, "XR18", 14).isEmpty());
            settle(*manager);
            typeOf(*manager)->devices.back().outputs = coolsynth::tests::numberedOutputs(2);
            typeOf(*manager)->mute = true;
            manager->closeAudioDevice();
            manager->restartLastAudioDevice();
            settle(*manager);
            const int opened = typeOf(*manager)->opens;
            for (int i = 0; i < 20; ++i)
                manager->dispatchPendingMessages();
            expectEquals(typeOf(*manager)->opens, opened, "left alone");
            expect(cs::noSoundOutputWords(*manager).isNotEmpty(), "and the app says that nothing is on");
        }

        beginTest("A start without the device: the computer's own output, its first pair");
        {
            auto manager = macWith(0, saved.get());
            expect(! cs::replaceMissingOutputPair(*manager, saved.get()));
            expect(manager->getCurrentAudioDevice() != nullptr);
            expectEquals(manager->getCurrentAudioDevice()->getName(), juce::String("MacBook Pro Speakers"));
            expectEquals(outputsOn(*manager), juce::String("1 2"));
        }

        beginTest("A saved setup with no output on at all: the first pair");
        {
            auto none = std::make_unique<juce::XmlElement>(*saved);
            none->setAttribute("audioDeviceOutChans", "0");
            auto manager = macWith(18, none.get());
            expect(cs::replaceMissingOutputPair(*manager, none.get()));
            expectEquals(outputsOn(*manager), juce::String("1 2"));
        }
    }
};

static OutputChannelTests outputChannelTests;
