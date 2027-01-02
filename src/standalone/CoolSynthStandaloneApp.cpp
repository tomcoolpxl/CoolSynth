#if JucePlugin_Build_Standalone

#include "StandaloneAudioSupport.h"
#include "BuildInfo.h"
#include "mcp/CoolSynthTools.h"
#include "SettingsStore.h"
#include "interface/MiniLab3Driver.h"
#include "midi/ControllerSetup.h"
#include "midi/MidiInputsOnStart.h"
#include "midi/MiniLab3Protocol.h"
#include "parameters/ParameterIDs.h"
#include "plugin/SynthAudioProcessor.h"
#include "synth/v3/AudioWorkers.h"
#include "synth/v3/SampleLibrary.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{

class CoolSynthStandaloneWindow final : public juce::StandaloneFilterWindow,
                                        private juce::Timer
{
public:
    CoolSynthStandaloneWindow(const juce::String& title, juce::Colour bgColour, std::unique_ptr<juce::StandalonePluginHolder> holder)
        : juce::StandaloneFilterWindow(title, bgColour, std::move(holder))
    {
        // No Options in the window's bar (D187): the page's Preferences is CoolSynth's one Options, with Audio and MIDI too.
        for (auto* child : getChildren())
            if (auto* button = dynamic_cast<juce::Button*>(child))
                if (button->getName() == "Options" || button->getButtonText() == "Options")
                    button->setVisible(false);

        // The sample memory is taken as the app starts, in the background (D155).
        coolsynth::synth::v3::SampleLibrary::instance().prepareMemory();

        // A connected MiniLab 3 becomes the panel's hardware twin (docs/interface-v3.md section 5).
        if (auto* host = getPluginHolder())
            if (auto* synth = dynamic_cast<SynthAudioProcessor*>(host->processor.get()))
            {
                // Multi-core as chosen in Options last time; Auto when never chosen (D167). COOLSYNTH_MULTICORE=0 wins.
                if (auto* store = coolsynth::standalone::getStandaloneSettingsStore();
                    store != nullptr && juce::SystemStats::getEnvironmentVariable("COOLSYNTH_MULTICORE", "1") != "0")
                    synth->setMultiCore(store->getMultiCore());
                // The panel's Options (D174) keep the choice where this window's do, and offer the devices.
                synth->rememberMultiCore = [](bool on)
                {
                    if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                        store->setMultiCore(on);
                };
                // Quality (0.27.0) as chosen last time, Standard when never chosen; kept where Multi-core is
                if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                    synth->setHighQuality(store->getHighQuality());
                synth->rememberHighQuality = [](bool high)
                {
                    if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                        store->setHighQuality(high);
                };
                if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                    synth->setVelocityCurve(store->getVelocityCurve()); // D175
                synth->rememberVelocityCurve = [](int curve)
                {
                    if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                        store->setVelocityCurve(curve);
                };
                // The MIDI channel as chosen last time, Omni when never chosen
                if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                    synth->setMidiChannel(store->getMidiChannel());
                synth->rememberMidiChannel = [](int channel)
                {
                    if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                        store->setMidiChannel(channel);
                };
                synth->showAudioSettings = [this]
                {
                    if (auto* h = getPluginHolder())
                        h->showAudioSettingsDialog();
                };
                synth->audioDevices = [this]() -> juce::AudioDeviceManager*
                {
                    auto* h = getPluginHolder();
                    return h != nullptr ? &h->deviceManager : nullptr;
                };
                synth->rememberAudioDevices = [this]
                {
                    if (auto* h = getPluginHolder())
                        h->saveAudioDeviceState();
                };
                // U2: no device found, or one that failed or stopped, said on the panel; the device in use in Preferences
                synth->soundOutputProblem = [this, synth]
                {
                    auto* h = getPluginHolder();
                    return h != nullptr ? coolsynth::standalone::noSoundOutputWords(h->deviceManager, blocksArriving(*synth))
                                        : juce::String();
                };
                synth->soundOutputWords = [this, synth]
                {
                    auto* h = getPluginHolder();
                    return h != nullptr ? coolsynth::standalone::soundOutputWords(h->deviceManager, blocksArriving(*synth))
                                        : juce::String();
                };
                outputPair = std::make_unique<coolsynth::standalone::OutputPairKeeper>(host->deviceManager);
                miniLab = std::make_unique<coolsynth::ui::MiniLab3Driver>(synth->getInterfaceModel(), *synth,
                                                                          &host->deviceManager);
                // Claude's way in while it guides a test (D225): off until switched on in Prefs, remembered.
                synth->mcpServerOn = [this] { return mcp != nullptr && mcp->listening(); };
                synth->chooseMcpServer = [this, synth](bool on)
                {
                    switchMcp(*synth, on);
                    if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
                        store->setMcpServer(on);
                };
                synth->mcpServerStatus = [this] { return mcpStatus; };
                if (auto* store = coolsynth::standalone::getStandaloneSettingsStore(); store != nullptr && store->getMcpServer())
                    switchMcp(*synth, true);
            }
        followMidiInputs();
        (void) fadersMoved(); // the values the app started with, taken as saved
        startTimer(1000);
    }

    ~CoolSynthStandaloneWindow() override
    {
        stopTimer();
        alive->store(false); // a tool's job still queued finds the app gone and does nothing
        mcp = nullptr;
    }

    // The MiniLab cannot be asked where its faders stand (its faders only send their moves; D187): so the app keeps
    // where they were. JUCE saves the whole state when the window closes; this also saves it once a fader has moved,
    // so a crash or a forced close keeps them too, and the next start matches the faders where they stand.
    void timerCallback() override
    {
        auto* holder = getPluginHolder();
        auto* synth = holder != nullptr ? dynamic_cast<SynthAudioProcessor*>(holder->processor.get()) : nullptr;
        if (synth == nullptr)
            return;
        followMidiInputs();
        if (! fadersMoved())
            return;
        holder->savePluginState();
        if (auto* file = dynamic_cast<juce::PropertiesFile*>(holder->settings.get()))
            file->saveIfNeeded();
    }

private:
    /** The four faders and the Boost (0.12.2) moved since they were last saved; the first look takes them as saved. */
    bool fadersMoved()
    {
        auto* holder = getPluginHolder();
        auto* synth = holder != nullptr ? dynamic_cast<SynthAudioProcessor*>(holder->processor.get()) : nullptr;
        if (synth == nullptr)
            return false;
        std::array<float, coolsynth::parameters::ids::savedOnMove.size()> now {};
        std::size_t i = 0;
        for (const char* id : coolsynth::parameters::ids::savedOnMove)
            if (auto* p = synth->getValueTreeState().getParameter(id))
                now[i++] = p->getValue();
        return savedVolumes.moved(now);
    }

    // A keyboard plays without a visit to Preferences (U1): every MIDI input not seen before opens, on a fresh install
    // and when plugged in; one seen before keeps the player's choice (Vital's standalone and Logic open every port;
    // JUCE's own auto-open is not used, it turns back on an input the player switched off). The controller setup
    // learns which inputs are open, so a known controller switched off is not "detected and mapped" (K9).
    void followMidiInputs()
    {
        auto* holder = getPluginHolder();
        if (holder == nullptr)
            return;
        auto& devices = holder->deviceManager;
        const auto available = juce::MidiInput::getAvailableDevices();
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        if (available != seenMidiInputs)
        {
            seenMidiInputs = available;
            if (auto* store = coolsynth::standalone::getStandaloneSettingsStore())
            {
                const bool driverOn = setup.miniLabDriverOn();
                const auto toOpen = coolsynth::midi::inputsToOpen(available, store->getKnownMidiInputs(),
                    [driverOn](const juce::MidiDeviceInfo& d)
                    {
                        return (driverOn && coolsynth::midi::minilab3::isDawPort(d.name)) || coolsynth::midi::isControlSurfacePort(d.name);
                    },
                    store->upgradedWithoutInputList()); // after 0.9.0: the saved device state's inputs only
                for (const auto& id : toOpen.open)
                    devices.setMidiInputDeviceEnabled(id, true);
                store->setKnownMidiInputs(toOpen.known);
                if (! toOpen.open.isEmpty())
                {
                    holder->saveAudioDeviceState(); // kept even if the app does not close cleanly
                    if (auto* file = dynamic_cast<juce::PropertiesFile*>(holder->settings.get()))
                        file->saveIfNeeded();
                }
            }
        }
        juce::StringArray open;
        for (const auto& d : available)
            if (devices.isMidiInputDeviceEnabled(d.identifier))
                open.add(d.name);
        setup.setOpenInputs(open);
    }

    void switchMcp(SynthAudioProcessor& synth, bool on)
    {
        mcp = nullptr;
        mcpStatus = "Off";
        if (! on)
            return;
        // A tool runs on the message thread, as the panel's own edits do, and the server waits for it (10 s at most).
        coolsynth::mcp::Server::Runner runner = [alive = alive](std::function<void()> job)
        {
            if (juce::MessageManager::getInstance()->isThisTheMessageThread())
            {
                job();
                return;
            }
            auto done = std::make_shared<juce::WaitableEvent>();
            juce::MessageManager::callAsync([alive, done, job = std::move(job)]
            {
                if (alive->load())
                    job();
                done->signal();
            });
            done->wait(10000);
        };
        // Controller moves act as a MIDI controller's do, learned controls included, on any MIDI channel chosen: a queue
        // of their own, not the MIDI inputs' (the server's one thread writes it).
        auto sendMidi = [&synth](const juce::MidiMessage& message) { (void) synth.pushToolMidi(message); };
        auto tools = coolsynth::mcp::coolSynthTools(synth, [this]() -> juce::Component* { return getContentComponent(); }, runner, sendMidi);
        mcp = std::make_unique<coolsynth::mcp::Server>("CoolSynth", coolsynth::build::getVersion(), std::move(tools), runner);
        if (mcp->start(coolsynth::mcp::defaultPort))
            mcpStatus = "On: http://127.0.0.1:" + juce::String(coolsynth::mcp::defaultPort) + "/mcp";
        else
        {
            mcp = nullptr;
            mcpStatus = "Port " + juce::String(coolsynth::mcp::defaultPort) + " is in use. Close the other CoolSynth.";
        }
    }

    // D562: the sound plays while its blocks keep coming, whatever the device's own flag says (Linux's ALSA device
    // says "not playing" for good after one late buffer). A block within the last 1.5 s counts.
    bool blocksArriving(const SynthAudioProcessor& synth)
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (const auto count = synth.audioBlocksPlayed(); count != lastBlockCount)
        {
            lastBlockCount = count;
            lastBlockMs = now;
            return true;
        }
        return lastBlockMs != 0 && now - lastBlockMs < 1500;
    }

    std::uint32_t lastBlockCount = 0;
    std::uint32_t lastBlockMs = 0;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    std::unique_ptr<coolsynth::mcp::Server> mcp; // stopped before the holder and the panel go
    juce::String mcpStatus = "Off";
    std::unique_ptr<coolsynth::ui::MiniLab3Driver> miniLab; // destroyed before the holder
    std::unique_ptr<coolsynth::standalone::OutputPairKeeper> outputPair; // and so is this
    coolsynth::standalone::SaveOnMove<coolsynth::parameters::ids::savedOnMove.size()> savedVolumes; // the faders and the Boost as last saved (D187)
    juce::Array<juce::MidiDeviceInfo> seenMidiInputs; // the inputs as last looked at (U1)
};

class CoolSynthStandaloneApp final : public juce::JUCEApplication
{
public:
    CoolSynthStandaloneApp() = default;

    const juce::String getApplicationName() override   { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override         { return true; }

    void initialise(const juce::String&) override
    {
        juce::PropertiesFile::Options options;
        options.applicationName = getApplicationName();
        options.filenameSuffix = ".settings";
        options.folderName = "tomcoolpxl";
        options.osxLibrarySubFolder = "Application Support";
        options.commonToAllUsers = false;
        options.ignoreCaseOfKeyNames = false;
        options.storageFormat = juce::PropertiesFile::storeAsXML;

        appProperties.setStorageParameters (options);
        // a test instance's own settings file (COOLSYNTH_SETTINGS_FILE), the player's left alone
        if (const auto own = coolsynth::standalone::settingsFileFromEnvironment(); own != juce::File())
            ownSettings = std::make_unique<juce::PropertiesFile>(own, options);

        if (auto* userSettings = settingsInUse())
        {
            settingsStore = std::make_unique<coolsynth::standalone::StandaloneSettingsStore>(*userSettings);
            coolsynth::standalone::bindStandaloneSettingsStore(settingsStore.get());
        }

        mainWindow = std::make_unique<CoolSynthStandaloneWindow>(
            getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId),
            createPluginHolder());

        mainWindow->setVisible(true);
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        coolsynth::standalone::bindStandaloneSettingsStore(nullptr);
        settingsStore = nullptr;
        appProperties.saveIfNeeded();
        if (ownSettings != nullptr)
            ownSettings->saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    std::unique_ptr<juce::StandalonePluginHolder> createPluginHolder()
    {
        // read before the holder opens the device from it
        const auto saved = settingsInUse() != nullptr ? settingsInUse()->getXmlValue(coolsynth::standalone::audioSetupPropertyKey) : nullptr;
        auto holder = std::make_unique<juce::StandalonePluginHolder>(
            settingsInUse(),
            false,
            juce::String{},
            nullptr,
            juce::Array<juce::StandalonePluginHolder::PluginInOuts>{},
            false);

        coolsynth::standalone::maybeApplyPreferredAudioBackend(holder->deviceManager,
                                                               settingsStore.get());
        (void) coolsynth::standalone::replaceMissingOutputPair(holder->deviceManager, saved.get());
        return holder;
    }

    /** The settings file: the test's own when COOLSYNTH_SETTINGS_FILE names one, else the player's. */
    juce::PropertiesFile* settingsInUse() { return ownSettings != nullptr ? ownSettings.get() : appProperties.getUserSettings(); }

    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::PropertiesFile> ownSettings; // COOLSYNTH_SETTINGS_FILE's, kept past the window
    std::unique_ptr<coolsynth::standalone::StandaloneSettingsStore> settingsStore;
    std::unique_ptr<CoolSynthStandaloneWindow> mainWindow;
};
}

juce::JUCEApplicationBase* juce_CreateApplication()
{
    return new CoolSynthStandaloneApp();
}

#endif
