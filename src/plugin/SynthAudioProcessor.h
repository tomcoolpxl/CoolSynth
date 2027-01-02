#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string_view>

#include <juce_audio_processors/juce_audio_processors.h>
#include <clap-juce-extensions/clap-juce-extensions.h>

#include "interface/TapTempo.h"
#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "midi/DuplicateNoteFilter.h"
#include "midi/MidiClockFollower.h"
#include "plugin/ClapHostModulation.h"
#include "plugin/RemoteControlPages.h"
#include "plugin/RetiredSources.h"
#include "plugin/LiveState.h"
#include "plugin/ParameterUndoHistory.h"
#include "plugin/PreviewPhrases.h"
#include "plugin/UserFileLevel.h"
#include "parameters/v3/PartParameters.h"
#include "synth/SynthParameters.h"
#include "synth/v3/EngineV3.h"

namespace coolsynth::ui { class InterfaceModel; class ControllerInput; class MiniLab3Driver; class ModRoutings; }

namespace juce { class AudioDeviceManager; }

class SynthAudioProcessor final : public juce::AudioProcessor,
                                  public clap_juce_extensions::clap_properties,                    // is_clap (D216)
                                  public clap_juce_extensions::clap_juce_audio_processor_capabilities, // remote control pages
                                  private juce::AudioProcessorParameter::Listener,
                                  private juce::ValueTree::Listener,
                                  private juce::MidiKeyboardState::Listener
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    /** A CoolSynth a host or the app made, as against a test or a tool. Under CLAP JUCE reports the wrapper type as
        Undefined, which tests and tools also have: the CLAP wrapper's own flag tells them apart (D216). */
    [[nodiscard]] bool madeByHostOrApp() const noexcept { return wrapperType != wrapperType_Undefined || is_clap; }
    /** In a DAW, as VST3 or CLAP: not the app, not a test. */
    [[nodiscard]] bool inDaw() const noexcept { return wrapperType != wrapperType_Standalone && madeByHostOrApp(); }

    SynthAudioProcessor();
    ~SynthAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    /** A host's bypass: the keys go on into the engine, the output fades out over the engine's kill fade and is silent
        after; back from it, the engine starts from its panic (the click fixes' "Kill fades", C20). */
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool hasEditor() const override { return true; }

    // ---- CLAP remote control pages (D216): a controller's eight knobs follow the panel's page ------------------
    bool supportsRemoteControls() const noexcept override { return true; }
    uint32_t remoteControlsPageCount() noexcept override;
    bool remoteControlsPageFill(uint32_t pageIndex, juce::String& sectionName, uint32_t& pageID, juce::String& pageName,
                                std::array<juce::AudioProcessorParameter*, CLAP_REMOTE_CONTROLS_COUNT>& params) noexcept override;
    /** Message thread, CLAP only: rebuilds the pages when the panel's layer or a slot's type changed, and tells the
        host which page the panel shows. */
    void followRemoteControls();

    // ---- CLAP host modulation (0.30.0, ClapHostModulation.h): the host's notes with their ids, its offsets, and each
    // note's end told back. The wrapper hands these events here instead of turning them into MIDI.
    bool supportsDirectEvent(uint16_t spaceId, uint16_t type) override;
    void handleDirectEvent(const clap_event_header_t* event, int sampleOffset) override;
    bool supportsVoiceInfo() override { return true; }
    bool voiceInfoGet(clap_voice_info* info) override;
    bool supportsOutboundEvents() override { return true; }
    void addOutboundEventsToQueue(const clap_output_events* out, const juce::MidiBuffer& midiBuffer, int sampleOffset) override;
    [[nodiscard]] coolsynth::plugin::ClapHostModulation& hostModulationForTesting() noexcept { return clapHost; }
    /** Message thread (the plugin's timer): each macro's host name follows its layer's sound, "A Bite" (D248); a
        change is told to the host with the other new names. */
    void followMacroNames();

    const juce::String getName() const override { return "CoolSynth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    // The factory bank as host programs, named "Room: Preset", and after them one entry for a sound of the player's own
    // ("My sounds: <name>"), which the host's preset field shows while one plays (0.9.3); choosing it in the host loads nothing.
    int getNumPrograms() override;
    /** The sound a new CoolSynth starts with, the user's choice (D193: Contact; D212: Main Stage's Reese; 0.9.5, D474:
        Atelier's Quill Tines, a keys sound that speaks at once where the computer keys play), and its program number (-1
        if gone). Reset the sound comes back to it. The programs' numbers stay (K17). */
    static constexpr char startSoundName[] = "Quill Tines";
    [[nodiscard]] static int startSoundIndex();
    /** A state that is the built-in default untouched, "Init" (what CoolSynth started on before D193): nobody chose
        it, so the app and a host start on the start sound instead (D198). */
    [[nodiscard]] static bool isUntouchedDefault(const juce::String& name, bool dirty) { return name == "Init" && ! dirty; }
    /** A whole state that is that untouched default (K4): "Init", not edited, and naming neither a layer's sound
        (layerA, which every state since D194 has) nor a saved sound's file. A saved sound the player named "Init" is
        none. */
    [[nodiscard]] static bool isOldDefaultState(const juce::XmlElement& root);
    /** The host's program: the factory sound playing in layer A, or past the factory's, the list's last entry, which
        names the saved (or other own) sound playing (0.9.3: the host's preset field named the last factory sound). */
    int getCurrentProgram() override;
    /** A host's program change: loadProgram, but the program playing already, sent again with nothing changed, is no new
        sound: its notes play on (D714). */
    void setCurrentProgram(int index) override;
    /** The MCP's load_preset, a program change at the app's own input: the factory sound whole. On the message thread it
        is one undo step, as every other load (WP14); elsewhere it loads with no step. */
    void loadProgram(int index);
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    /** The host's save. A ▶ audition ends first, on the message thread (K2); elsewhere the sound in work kept for it
        is written. A refused project's bytes are handed back as they came until the player loads or edits (K1). */
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;
    /** Whether the project's state was refused and is kept as it came (K1). */
    [[nodiscard]] bool keepsRefusedState() const noexcept
    {
        const juce::ScopedLock hold(refusedStateLock);
        return refusedState.getSize() > 0;
    }
    /** The state format this CoolSynth writes, and for tests one a later version would write (K1): a state of an
        older version from 21 on (0.9.0) loads, a setting it does not name at its default. */
    [[nodiscard]] static int stateFormatVersion() noexcept;
    static void setStateFormatVersionForTesting(int version) noexcept;
    /** For tests, which are no host: a state that is the old default gives way to the start sound, as in a host. */
    void swapOldDefaultForTesting(bool swap) noexcept { oldDefaultSwapForTesting = swap; }

    std::unique_ptr<juce::XmlElement> createParameterStateXml();
    /** A parameter state applied whole. `missingAtDefault`: a known setting the state does not name takes its default
        (a state of an older version, made before the setting existed, K1); otherwise such a state is refused. */
    bool applyParameterStateXml(const juce::XmlElement& stateXml, bool missingAtDefault = false);
    void resetAutomatableParametersToDefaults();
    juce::String getParameterStateTypeName() const;

    /** This CoolSynth's controller (D211): plays what the computer's controller setup links on the panel. Message thread. */
    coolsynth::ui::ControllerInput& getControllerInput();
    /** A plugin's window opened (D211): its MiniLab driver takes the MiniLab from any other CoolSynth here. */
    void claimMiniLab();
    /** Stop: every sound ends in the next block, as MIDI's All Sound Off (the keys held, the pedal, the releases, the
        arps, the delay's and reverb's tails), after a 3 ms fade so it does not click. Any thread. */
    void requestPanic() noexcept;

    /** Offline use (tools, tests): waits until the sampled instruments the current patch names are in memory.
        False if one of them is not installed. */
    bool loadSampledInstrumentsNow();
    /** Offline use: why each sampled instrument of the patch that is not in memory is not, in the library's own words
        (not installed, too big for the sample memory, no room next to the others; TODO 43). Empty when all are in. */
    juce::StringArray sampledInstrumentProblems();

    /** The user's own sound a generator slot plays (decision D137): a file's path inside the User folder, or
        empty for the slot's own choice. part 0 or 1, slot 1 to 3. Message thread. */
    void setUserFile(int part, int slot, const juce::String& name);
    [[nodiscard]] juce::String getUserFile(int part, int slot) const;
    /** The levelling gain of the slot's own file, in dB (TODO 27, D415): kept with the file in the state and a saved
        sound, 0 when not known; a new file starts at 0 and is measured in the background when a Sample or Grain slot
        takes it from the panel (WP10 chunk 11, UserFileLevel.h). Message thread. */
    void setUserFileGain(int part, int slot, float decibels);
    [[nodiscard]] float getUserFileGain(int part, int slot) const;
    /** The note the slot's own file sounds (0.26.0), kept with the file in the state and a saved sound: a fractional MIDI
        note; -1 when it was measured and none was found; -2 when it was never measured. Message thread. */
    void setUserFileNote(int part, int slot, double note, bool byName);
    [[nodiscard]] double getUserFileNote(int part, int slot) const;
    [[nodiscard]] bool userFileNoteByName(int part, int slot) const;
    /** True while the slot's file is still being measured: its gain is not known yet (WP15 bundle 7, the panel's words). */
    [[nodiscard]] bool userFileMeasuring(int part, int slot) const;
    /** Offline use (tools, tests): every file still being measured measured here and now, its gain set. */
    void levelUserFilesNow();
    /** A slot whose file plays another way now (its type turned from Sample to Grain or back) is measured again. The
        processor's 100 Hz timer calls it; tests call it as the timer would. Message thread. */
    void followUserFileForms();
    /** The sound's kind (D415, the bank's ten, BankFile's soundKinds()): a factory sound's, or a saved sound's as its
        file says; empty when not known. Saved in the state and in a saved sound. Message thread. */
    [[nodiscard]] const juce::String& soundKind() const noexcept { return currentSoundKind; }
    void setSoundKind(const juce::String& kind) { currentSoundKind = kind; }
    /** Empty when the slot's file is in memory (or it names none), "still loading", or why it could not be read. */
    [[nodiscard]] juce::String getUserFileStatus(int part, int slot) const;
    /** K15 (0.9.6): the full path of the slot's own file or kit when it is not there, else empty (no file named, or
        found). Read from the disk each time, so a file put back is found at once. Message thread. */
    [[nodiscard]] juce::String missingUserFile(int part, int slot) const;
    /** K15: once a second (the 100 Hz timer), the slots' files looked for again; a file gone or put back raises the
        structure epoch, so the card and the glass show it. `now`: at once (tests). Message thread. */
    void followMissingFiles(bool now = false);
    /** Waits until every user file the patch names is read; false when one is missing or unreadable. */
    bool loadUserSoundsNow(int timeoutMilliseconds = 30000);
    /** Offline use: the lowest and highest notes the patch's sampled instruments were recorded at, read in if
        need be. False if the patch plays no sampled instrument or it is not installed. */
    bool sampledInstrumentRange(int& lowestNote, int& highestNote);

    /** True while a sampled instrument the sound plays is still being read in (D154): the keys wait until it
        is all in memory, and Home blinks. Set by the audio thread each block; read from anywhere. */
    [[nodiscard]] bool isLoadingInstrument() const noexcept { return instrumentLoading.load(std::memory_order_relaxed); }

    /** The last second's work (D172), for the screen: each thread's busy share of the second in percent (0 the
        audio thread, then the helpers), and the slowest block against its time. Any thread. */
    struct CpuLoad
    {
        int threads = 1;
        std::array<float, 8> percent {};
        float worstBlock = 0.0f; // 1 = the slowest block took all of its time
    };
    /** For the layer screen (D195): the voices sounding at the last block, and the tempo the arps and synced effects
        follow (the host's while it plays, else the internal one). */
    [[nodiscard]] int voicesPlaying() const noexcept { return voicesNow.load(std::memory_order_relaxed); }
    /** For the MCP's play tool (D225): the loudest output sample and the most voices since the last call, then
        from nothing again. Any thread. */
    [[nodiscard]] float takeLoudest() noexcept { return loudestSinceAsked.exchange(0.0f, std::memory_order_relaxed); }
    [[nodiscard]] int takeMostVoices() noexcept { return mostVoicesSinceAsked.exchange(0, std::memory_order_relaxed); }
    /** For the MCP's play tool with a file (D443): the output from armTake(true) on, stereo, into a ring that
        drainTake empties into `left` and `right` (appended) on the tool's thread. One take at a time; the ring is made by
        the first armTake and kept. While armed, the play tool's loudest and voices are measured with no flight log too. */
    void armTake(bool on);
    int drainTake(std::vector<float>& left, std::vector<float>& right);
    [[nodiscard]] int takeDropped() noexcept { return droppedFromTake.exchange(0, std::memory_order_relaxed); }
    /** What the playing sound may use after the voice cap (D222). */
    [[nodiscard]] int voiceLimit() const noexcept { return voiceLimitNow.load(std::memory_order_relaxed); }
    [[nodiscard]] float tempoBpm() const noexcept { return tempoNow.load(std::memory_order_relaxed); }

    [[nodiscard]] CpuLoad cpuLoad() const noexcept
    {
        CpuLoad load;
        load.threads = std::clamp(threadLoadCount.load(std::memory_order_relaxed), 1, static_cast<int>(load.percent.size()));
        for (int t = 0; t < load.threads; ++t)
            load.percent[static_cast<std::size_t>(t)] = threadLoad[static_cast<std::size_t>(t)].load(std::memory_order_relaxed);
        load.worstBlock = worstBlockShare.load(std::memory_order_relaxed);
        return load;
    }

    /** While one lives, the audio thread goes on with the settings it had: a preset, a saved state, an undo step or
        a type change reaches it whole, never half applied (D157). Scopes may nest and come from any thread. */
    class BulkEdit final
    {
    public:
        explicit BulkEdit(SynthAudioProcessor& p) noexcept : owner(p)
        {
            if (owner.bulkEditDepth.fetch_add(1, std::memory_order_acq_rel) == 0)
                owner.settingsSequence.fetch_add(1, std::memory_order_seq_cst); // odd: under way
        }
        ~BulkEdit()
        {
            if (owner.bulkEditDepth.fetch_sub(1, std::memory_order_acq_rel) == 1)
                owner.settingsSequence.fetch_add(1, std::memory_order_release); // even: whole again
        }
        BulkEdit(const BulkEdit&) = delete;
        BulkEdit& operator=(const BulkEdit&) = delete;

    private:
        SynthAudioProcessor& owner;
    };

    /** Lives round the only sound changes over which a latched arp's line may go on in the new sound (EngineV3::
        carryArpLineSince), when its arp and Hold are on after it: a sound the player picks (PlayersPick) and the layers
        swapped with Arp and Hold locked (swapLayers). Every other one, one on another thread meanwhile too, ends it.
        Message thread. */
    class ArpLineMayCross final
    {
    public:
        explicit ArpLineMayCross(SynthAudioProcessor& p) noexcept
            : owner(p), before(p.pickingThread.exchange(juce::Thread::getCurrentThreadId())) {}
        ~ArpLineMayCross() { owner.pickingThread.store(before); }
        ArpLineMayCross(const ArpLineMayCross&) = delete;
        ArpLineMayCross& operator=(const ArpLineMayCross&) = delete;

    private:
        SynthAudioProcessor& owner;
        juce::Thread::ThreadID before;
    };
    /** Lives round a load the player picked (‹ ›, a row of the sound browser). Preview on, a pick that loaded plays its
        phrase (D716). `sound`: the one picked, by the model's ids. Message thread. */
    class PlayersPick final
    {
    public:
        PlayersPick(SynthAudioProcessor& p, int sound) noexcept : owner(p), picked(sound), loads(p.soundLoads()), line(p) {}
        ~PlayersPick()
        {
            if (owner.previewOnPickChosen && owner.soundLoads() != loads)
                owner.playPhraseAfterPick(picked);
        }
        PlayersPick(const PlayersPick&) = delete;
        PlayersPick& operator=(const PlayersPick&) = delete;

    private:
        SynthAudioProcessor& owner;
        int picked;
        std::uint32_t loads;
        ArpLineMayCross line;
    };
    /** Whether a latched arp line plays on in the sound loaded last: right after a load, one that came over from the
        sound before (or waits for the new one's instrument). A phrase played on a load would take its place, so it asks
        here. Nothing until the audio has taken the sound up, a block or, after quick loads, 10 ms later. */
    [[nodiscard]] std::optional<bool> arpLineGoesOn() const noexcept
    {
        const auto known = arpLineKnown.load(std::memory_order_acquire);
        if ((known >> 1) != (std::uint64_t { 1 } << 32 | soundGeneration.load(std::memory_order_acquire)))
            return {};
        return (known & 1u) != 0;
    }

    // ---- Undo and patch identity (message thread) ----------------------------
    // Every UI gesture becomes one undo step automatically. Bulk edits (preset,
    // init, load) are wrapped in performUndoableEdit() so they become one step too.
    void performUndoableEdit(const juce::String& label, const std::function<void()>& edit);
    /** A MIDI learn or a Remove MIDI mapping as one undo step (0.9.3): `edit` changes the controller's mapping, and an
        undo or a redo of the step puts the whole mapping back as it was. Other steps leave the mapping alone. */
    void performUndoableControllerEdit(const juce::String& label, const std::function<void()>& edit);
    bool canUndo() const noexcept { return undoHistory.canUndo(); }
    bool canRedo() const noexcept { return undoHistory.canRedo(); }
    juce::String getUndoLabel() const { return undoHistory.getUndoLabel(); }
    juce::String getRedoLabel() const { return undoHistory.getRedoLabel(); }
    /** Rises with every undo step made, reopened, undone, redone or cleared (the hint line's Undo button ends on it). */
    [[nodiscard]] std::uint32_t undoRevision() const noexcept { return undoHistory.revision(); }
    /** False with nothing to undo or redo, and while a gesture is held (a knob dragged, WP15 bundle 3): a held drag is
        one step, so an undo waits until the mouse is let go. */
    bool undo();
    bool redo();
    /** True while the panel holds a gesture open (a drag not yet let go). */
    [[nodiscard]] bool gestureHeld() const noexcept { return activeGestureCount > 0; }
    /** True while a gesture is open on this parameter (a drag that holds its amount, WP15): an edit inside it adds no
        gesture of its own. Message thread. */
    [[nodiscard]] bool gestureOpenOn(const juce::AudioProcessorParameter&) const;
    /** A parameter's undo step as the player and the screen reader read it (WP15 E9): its layer, its slot with the
        type it has and its setting, "B · P1 Ladder · Cutoff", "Master · F1 Delay · Time", "A · Env 1 Attack". */
    [[nodiscard]] juce::String stepNameOf(int parameterIndex) const;

    // The name shown for the current patch and whether it has been edited since it
    // was last applied or saved. Any parameter change marks the patch dirty.
    void setPatchIdentity(juce::String name, bool dirty);
    juce::String getPatchName() const;
    bool isPatchDirty() const noexcept { return patchDirty.load(std::memory_order_relaxed); }
    /** What is edited since the sound was loaded or saved (D425, WP10 chunk 6): layer A's settings, layer B's, the rest
        (the macros, the master, the sound's arp and chord, the layers' balance). The faders and the Boost never mark
        it. "(edited)" shows while any part is; a load into one layer clears that layer's part only (D427). */
    enum EditedPart : unsigned { editedA = 1u, editedB = 2u, editedGlobal = 4u };
    [[nodiscard]] unsigned editedParts() const noexcept { return editedMarks.load(std::memory_order_relaxed); }
    /** Revert (D430, D442, WP14): the sound back as it was loaded, from the snapshot kept at each load, each layer as
        loaded, the faders as they are; the edit kept for the list's "Undo: back to … (edited)" first, and one undo step.
        A saved sound's file gone since does not matter. False when the sound is not edited. Message thread. */
    bool revertToLoaded();

    APVTS& getValueTreeState() noexcept { return parameters; }
    const APVTS& getValueTreeState() const noexcept { return parameters; }

    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    /*  The Chord's Learn by clicking the screen's keys: a click puts a key's note into the chord or takes it out again,
        the keys in it held down, and Learn clicked again stores them (storeLearnKeys). A chord played on a keyboard or
        the computer keys is stored by the engine when its last key goes up (ChordMemory), as ever; keys played while
        clicked ones are down join those. However else Learn ends (a built-in chord, Chord off, a sound loaded, an undo,
        the host, the window closed), the clicked keys are let go and nothing is stored. Message thread. */
    /** Learn listens: on, with the Chord on and set to a custom chord. */
    [[nodiscard]] bool chordLearning() const noexcept;
    /** A click on a key while Learn listens; false, and nothing done, when it does not. */
    bool toggleLearnKey(int note, float velocity);
    [[nodiscard]] const std::set<int>& learnKeysDown() const noexcept { return learnKeys.clicked; }
    /** Learn clicked again: the clicked keys' chord stored, one undo step, Learn off and the keys let go; false, and
        nothing done, with no key clicked down. */
    bool storeLearnKeys();
    /** The clicked keys let go, nothing stored. */
    void releaseLearnKeys();
    [[nodiscard]] coolsynth::synth::v3::EngineV3& engineForTesting() noexcept { return synthEngine; }
    [[nodiscard]] const coolsynth::synth::v3::EngineSettings& engineSettingsForTesting() noexcept { return makeEngineSettings(); }
    /** Live, a block finished late lets a sound or a released voice go (D158, D224): a test about the sound itself
        turns that off, so a busy computer cannot change what it hears. */
    void ignoreLoadForTesting(bool ignore) noexcept { loadIgnoredForTesting = ignore; }
    /** Multi-core (D164): Auto, the default, renders sounds that overlap on several cores; off keeps them all on the
        audio thread. Serial anyway while a host renders offline. COOLSYNTH_MULTICORE=0 switches it off. */
    void setMultiCore(bool on) noexcept { multiCoreWanted.store(on, std::memory_order_relaxed); }
    [[nodiscard]] bool multiCore() const noexcept { return multiCoreWanted.load(std::memory_order_relaxed); }
    /** Multi-core as chosen in Options (D174): applied now and remembered, by the standalone app in its own settings
        (rememberMultiCore), else for the plugin on this computer, read again by every CoolSynth plugin it opens. */
    void chooseMultiCore(bool on);
    /** Set by the standalone app: where it keeps the Multi-core choice. Message thread. */
    std::function<void(bool)> rememberMultiCore;
    /** Quality (0.27.0, D624): Standard, the default and the sound of every version before, or High, the voices at twice
        Standard's rate and the Drive effect at 4x. The computer's, as Multi-core, for playing and bouncing alike; no host
        parameter. Applied at once: a prepared engine is prepared again with processing held, and the host told the new
        latency. Message thread. */
    void setHighQuality(bool high);
    [[nodiscard]] bool highQuality() const noexcept { return highQualityWanted.load(std::memory_order_relaxed); }
    /** As chooseMultiCore: applied now and remembered (rememberHighQuality in the app, else per computer; tests and tools
        write nothing). */
    void chooseHighQuality(bool high);
    /** Set by the standalone app: where it keeps the Quality choice. Message thread. */
    std::function<void(bool)> rememberHighQuality;
    /** Set by the standalone app: opens its audio and MIDI settings; the panel's Options offers it when set. */
    std::function<void()> showAudioSettings;
    /** Set by the standalone app: its audio and MIDI devices, which the page's Audio and MIDI shows in place of that
        window (the link's topic audio); unset in a host. Message thread. */
    std::function<juce::AudioDeviceManager*()> audioDevices;
    /** Set by the standalone app: the devices' state written to its settings, as at a change in its own window. */
    std::function<void()> rememberAudioDevices;
    /** Set by the standalone app (U2): why no sound can be heard, "No audio output: no device is open", or empty while a
        device plays; the panel says it on the top bar, the hint line and in Preferences. Message thread. */
    std::function<juce::String()> soundOutputProblem;
    /** Set by the standalone app (U2): the device in use as Preferences names it, "48.0 kHz · 128 samples · Windows Audio ·
        Speakers", or the problem. Message thread. */
    std::function<juce::String()> soundOutputWords;
    /** The app's MCP server (D225): set by the app only, so Prefs shows its switch there and nowhere else. */
    std::function<bool()> mcpServerOn;
    std::function<void(bool)> chooseMcpServer;
    std::function<juce::String()> mcpServerStatus;

    // ---- My Sounds (D180): the player's own saved sounds, message thread ------------------------
    enum class SaveResult { saved, exists, failed };
    /** Saves the sound as it is now under `name` in My Sounds (presets/MySounds.h); `exists` when a sound has that
        name and replace is false. The saved sound is then the one playing. */
    SaveResult saveMySound(const juce::String& name, bool replace);
    /** Loads a saved sound whole, as a host's saved state is (D157); notes ringing keep the sound before (D158). One undo
        step; the steps before it stay (WP14 F3). */
    bool loadMySound(const juce::File& file);
    /** The saved sound playing, or no file when a factory sound plays. */
    [[nodiscard]] juce::File playingMySound() const { return layerSounds[0].mySound; }
    /** Renames a saved sound (WP10 chunk 6): `exists` when another sound has the name and replace is false; with
        replace, that sound goes to the Recycle Bin first (D427, D429). The layers playing it follow the new name. */
    SaveResult renameMySound(const juce::File& file, const juce::String& name, bool replace);
    /** Moves a saved sound's file to the Recycle Bin (D425); false when it could not, the file kept. A layer playing it
        plays on, no longer from a file. */
    bool deleteMySound(const juce::File& file);
    /** A saved sound that fills both layers, or layer B alone: it loads whole, wherever it is picked (D194, D415). */
    [[nodiscard]] bool mySoundLoadsWhole(const juce::File& file);
    /** True when the last load into layer B kept knobs 5 to 8 layer A's, layer B playing its own macros at their
        starting values (D390). */
    [[nodiscard]] bool lastLoadKeptMacros() const noexcept { return keptMacrosOnLoad; }
    /** A layer's macro held at a value of its own (D390), or NaN where the layer follows the knob. Any thread. */
    [[nodiscard]] float heldMacro(int layer, int macro) const noexcept;

    /** What a layer plays since D194: a factory program, a saved sound, or nothing, and its name. The macros' names
        are the sound's (macroNames). */
    struct LayerSound
    {
        int program = -1;
        juce::File mySound;
        juce::String name;
        bool combination = false; // loaded whole as one of a combination's two layers; a copy is not
        juce::String missingFile; // a saved sound's path a project named that is not here: written back on save (TODO 60)
        [[nodiscard]] bool combinedWith(const LayerSound& other) const
        {
            return (program >= 0 && program == other.program) || (mySound != juce::File() && mySound == other.mySound);
        }
    };
    [[nodiscard]] const LayerSound& layerSound(int layer) const noexcept { return layerSounds[layer == 1 ? 1u : 0u]; }
    /** What Revert brings back: each layer's sound as loaded (WP14: its hint names them). */
    [[nodiscard]] const LayerSound& loadedSound(int layer) const noexcept { return loaded.sounds[layer == 1 ? 1u : 0u]; }
    /** A factory sound's room, empty for none. */
    [[nodiscard]] static juce::String roomOf(int program);
    /** The first library instrument a factory sound plays that is not installed ("Steinway Grand"), empty when every
        one is (WP14: the browser greys such a sound and says why). Reads the disk: call it per row shown, not per frame. */
    [[nodiscard]] static juce::String missingInstrumentOf(int program);
    /** The same for a saved sound, from its file's XML (TODO 60): its Sample slots' instruments by the names saved beside
        their fractions. */
    [[nodiscard]] static juce::String missingInstrumentIn(const juce::XmlElement& savedSound);
    /** The library instruments a saved sound's Sample slots play, as (instrument, style), read once from its file; and
        the first of them not installed now, empty for none (the browser checks it each time a row is shown). */
    [[nodiscard]] static std::vector<std::pair<int, int>> instrumentsIn(const juce::XmlElement& savedSound);
    [[nodiscard]] static juce::String firstNotInstalled(const std::vector<std::pair<int, int>>& instruments);
    /** A preset that fills both layers: it loads whole, wherever it is picked (D194). */
    [[nodiscard]] static bool isCombination(int program);
    /** Picks a factory sound for one layer (D194). A combination loads whole. A single sound fills `layer` and leaves
        the other layer, the chain at the end and the master as they are; a combination's other half plays on too
        (D373). The macros (D380): a sound in layer A has knobs 1 to 4, one in layer B brings its four onto 5 to 8;
        a kept layer B that read 1 to 4 moves to 5 to 8 first. Beside a kept layer the sound's arp and chord become
        the layer's own, its Own arp on. One undo step. */
    void loadSoundIntoLayer(int program, int layer);
    /** The same for a saved sound: one that fills both layers loads whole. */
    bool loadMySoundIntoLayer(const juce::File& file, int layer);
    /** Every generator and processor slot of `layer` Off: the layer is left out (D190). No undo step of its own. */
    void emptyLayer(int layer);
    /** The panel's Clear layer: emptyLayer as one undo step (WP14 F4). */
    void clearLayer(int layer);
    /** 0.32.0 (D647): "+ Layer B", the Init sound's layer (every setting at its default, one VA) into `layer`, one undo
        step "Load Init" as a sound loaded into a layer. */
    void addLayer(int layer);
    /** 0.32.0 (D647): a layer's menu's Delete layer, one undo step. Layer B emptied; layer A deleted while layer B plays:
        layer B becomes layer A (as Swap does) and layer B is emptied, so a single layer is always A. Nothing while the
        layer is the only one. */
    void deleteLayer(int layer);
    /** 0.32.0 (D647): the sound list's Init: every setting at its default (layer A one VA, layer B empty), named "Init",
        locks let go, one undo step. No bank holds it, so no host program number moves (K17). */
    void loadInit();
    /** 0.33.0 (D655): the Arp card's state, kept with the sound (its ARP_CARD child of the state, saved and loaded with
        it): "normal", "enhanced" or "folded", and the state a fold left (normal or enhanced, what Open goes back to).
        A sound saved before has none: normal. Not an undo step, not an edit of the sound. */
    [[nodiscard]] juce::String arpCardView() const;
    [[nodiscard]] juce::String arpCardBeforeFold() const;
    void setArpCardView(const juce::String& view, const juce::String& beforeFold);
    /** 0.39.0: a drawn LFO's grid in its large picture, its steps a cycle (`lfo` its ids' start, "pA.lfo1"), kept with
        the sound as the Arp card's state is (its LFO_GRIDS child, saved and loaded with it), never a host parameter; 0
        for none set. Not an undo step, not an edit of the sound. */
    [[nodiscard]] int lfoGrid(const juce::String& lfo) const;
    void setLfoGrid(const juce::String& lfo, int steps);
    /** 0.35.0 (D672): the arp's own notes per step, kept with the sound (its ARP_NOTES child of the state, saved and
        loaded with it; a sound saved before has none), not host parameters. A step follows the order (note -1) or plays
        a held note (0 the lowest; past the notes held it counts round again) shifted by whole octaves (-2 to +2). */
    struct ArpStepNote
    {
        int note = -1;
        int octave = 0;
        bool operator==(const ArpStepNote&) const = default;
    };
    [[nodiscard]] ArpStepNote arpStepNote(int step) const;
    [[nodiscard]] int arpStepNoteCount() const; // the steps with their own note
    /** One undo step ("Arp step N note"); a note of -1 gives the step back to the order. undoable false: the drag's
        preview, no step and no edit mark (the drag's end sets it again as one step). */
    void setArpStepNote(int step, ArpStepNote, bool undoable = true);
    /** The Notes lane's Clear edits: every step back to the order, one undo step. */
    void clearArpStepNotes();
    /** A factory sound loaded whole from the panel (WP14): one undo step, as a host's program change on the message
        thread (setCurrentProgram). */
    void loadSound(int program);
    /** The edited sound, kept when the panel loads another over it (D225, the user's test pass): Home's list offers it
        back first. Does nothing for a sound not edited. Message thread. */
    void keepEditForRecall();
    /** The kept edit back, as it was, as one undo step (WP14 F5); then it is no longer kept. False when none is kept.
        Message thread. */
    bool restoreEditRecall();
    [[nodiscard]] bool hasEditRecall() const noexcept { return editRecall.getSize() > 0; }
    [[nodiscard]] juce::String editRecallName() const { return editRecallSound; }
    /** The sound browser's Cancel (0.41.0): the sound as it is now kept, all that an undo step keeps of it; again, the
        newer replaces it. Message thread. */
    void keepSoundForCancel();
    /** The kept sound back, as one undo step "Cancel: back to <name>"; then it is no longer kept. False, no step, when
        none is kept or the sound is that one still. Message thread. */
    bool putBackKeptSound();
    /** Preferences' Reset (D199): the sound only. The start sound on layer A, layer B empty, the faders at the top,
        the Layers page and knobs 7-8 centred, solo off. The Preferences choices and MIDI learn stay. */
    void resetSound();

    // ---- The browser's preview (WP10 chunk 10; D390, D412, D415), message thread ----------------------------
    /** Before a preview's load: the sound in work kept, once while previews follow one another: its whole state (its
        name, "(edited)" per layer, each layer's sound, Revert's record of loads, the held macros of D390, its kind),
        the kept edit, the undo steps and whether the last load kept layer A's macros. */
    void keepSoundForPreview();
    /** The kept sound back as it was, with its undo steps and kept edit, and no undo step of its own; the phrase
        stopped. False when none was kept. */
    bool endPreview();
    [[nodiscard]] bool previewKeeps() const noexcept { return previewState.getSize() > 0; }
    /** The sound in work (WP14): while a ▶ audition runs, the one kept for it, which the name, the browser's foot and
        the loaded marks go on showing; else what plays. */
    [[nodiscard]] const LayerSound& soundInWork(int layer) const noexcept;
    [[nodiscard]] juce::String nameInWork() const;
    [[nodiscard]] bool dirtyInWork() const noexcept;
    /** Whether a layer of the sound in work reads "(edited)": its own settings, or the sound's (the macros, the master)
        on its first layer that plays. */
    [[nodiscard]] bool layerEditedInWork(int layer) const noexcept;
    /** What Revert brings back, as the top bar names it: "Reese + Glass Bell" (WP14: Revert's hint). */
    [[nodiscard]] juce::String loadedName() const;
    /** The phrase of `kind` (plugin/PreviewPhrases.h) from its start on the sound as it is: at the host's tempo while
        the host plays, 120 otherwise (D415). */
    void playPhrase(const juce::String& kind) { phrases.play(coolsynth::preview::phraseIndexFor(kind)); }
    void stopPhrase() noexcept { phrases.stop(); }
    [[nodiscard]] bool phrasePlaying() const noexcept { return phrases.playing(); }
    /** Preview, the sound browser's switch (D716): a sound the player picks (PlayersPick) plays its kind's phrase once it
        is ready, unless the player plays or its arp would hold the notes. Off by default, this computer's as the theme
        is; switched off, a phrase it started ends. Message thread. */
    [[nodiscard]] bool previewOnPick() const noexcept { return previewOnPickChosen; }
    void choosePreviewOnPick(bool on);
    /** The sound whose phrase Preview plays or waits with, by the model's ids; -1 for none. */
    [[nodiscard]] int previewedPick() const noexcept { return phrases.pickPlaying() ? pickedForPreview : -1; }
    /** Ends a phrase Preview started, not one of ▶. */
    void stopPreviewedPick() noexcept
    {
        if (phrases.pickPlaying())
            phrases.stop();
    }
    /** A sample's preview on the Samples tab (WP10 chunk 11): C3 for a second, then its release, through the slot as
        it sounds in the layer. */
    void playSampleNote() { phrases.playNote(48, 1.0); }

    /** The Layers page's actions (D196), each one undo step: the whole layer, its effects and arp included. */
    void copyLayer(int from, int to);
    /** 0.22.0: how many effect routes the last copy of a layer (Copy, Double, Octave) left out, every row of the layer
        copied onto being held by its own routes to a master effect; 0 when all fitted. */
    [[nodiscard]] int lastCopyRoutesLeftOut() const noexcept { return routesLeftOut; }
    /** The layers' sounds change places: a sound change, as a load is (D719); a latched arp's line goes on over it with
        Arp and Hold locked. */
    void swapLayers();
    /** swapLayers' body, inside an undo step that is already open (deleteLayer's); no sound change of its own. */
    void swapLayersNow();
    /** What a layer plays as a pasted layer names it (WP11, SlotClipboard.h): its factory sound or saved sound, if this
        computer has it, and its name. Inside performUndoableEdit, as copyLayer's own. */
    void setLayerSound(int layer, int program, const juce::File& mySound, const juce::String& name);
    /** After a layer copied onto `to` (Copy to, Double, Octave, a pasted layer): it holds the macros `from` holds, or
        none for -1; then a macro name stays only while a routing of the sound reads its knob, emptyLayer's rule (WP15
        E6). Inside performUndoableEdit; followMacroNames after it tells the host. */
    void layerCopied(int to, int from);

    /** Lock through sound changes (WP11 bundle 3, D447, D448): a locked setting keeps its value when a sound loads, into
        its layer or whole (the list, the browser, the DAW's program, load_preset); a slot's own setting (p1 to p12) only
        while its slot holds the type it was locked on. Kept with the project (the state's "locks"), not with a saved
        sound; Reset and the Init sound let go of every lock, as Serum 2's Init Preset does. Not an undo step, as Serum's
        lock is not. Message thread. */
    [[nodiscard]] bool isLocked(const juce::String& parameterId) const;
    /** The type a slot's setting was locked on ("Ladder"), whatever the slot holds now; empty when it is not locked or
        is not a slot's own setting (WP15 E7). */
    [[nodiscard]] juce::String lockedOnType(const juce::String& parameterId) const;
    void setLocked(const juce::String& parameterId, bool locked);
    [[nodiscard]] juce::StringArray lockedSettings() const;
    void clearLocks();
    /** Grows with every lock set or let go: the panel draws its padlocks again. */
    [[nodiscard]] int lockChanges() const noexcept { return lockRevision; }
    /** Copies `from` onto the other layer and pulls the two apart: 14 cents of detune, half the stereo spread, each
        layer 3 dB down so the pair is as loud as one. */
    void doubleLayer(int from);
    /** Copies `from` onto the other layer `semitones` away (an octave below or above), 6 dB under it. */
    void octaveLayer(int from, int semitones);
    /** Hears one layer alone while it is edited, or both again (-1). Not saved: a working aid. */
    void setSoloLayer(int layer) noexcept { soloLayerValue.store(layer == 0 || layer == 1 ? layer : -1, std::memory_order_relaxed); }
    [[nodiscard]] int soloLayer() const noexcept { return soloLayerValue.load(std::memory_order_relaxed); }
    /** The factory sound playing, or -1 when the state holds one the bank does not have (D193). The host's program
        number (getCurrentProgram) stays a valid one either way. */
    [[nodiscard]] int playingFactoryProgram() const noexcept { return layerSounds[0].program; }
    /** The sound's 8 macro names (D375, D380); empty where a knob has none. */
    [[nodiscard]] const std::array<juce::String, coolsynth::synth::v3::macroCount>& macroNames() const noexcept { return soundMacroNames; }
    /** A macro's menu's Rename… (WP15 E16): macro `macro` (0 to 7) named, trimmed, a comma made a space (the saved list
        is comma-separated); empty gives its plain name back. Kept with the sound as the loaded names are (the state, a
        saved sound, the undo snapshot); one undo step, "Rename Macro 5"; the sound reads (edited). Message thread. */
    void renameMacro(int macro, const juce::String& name);
    /** A macro's menu's Clear (after 0.11.0): one undo step named `label` ("Clear Swirl"): `edit` runs inside it (the panel
        takes the macro's routings and scalings away), then macro `macro` (0 to 7) has its plain name back and its value 0;
        the sound reads (edited). Undo brings back the name, the value, the routings and the scalings. Message thread. */
    void clearMacro(int macro, const juce::String& label, const std::function<void()>& edit);
    /** True when a routing of `layer` (a matrix row or an effect route, as its source or "scaled by") reads macro
        `macro` (0 to 7); never for an empty layer. */
    [[nodiscard]] bool layerReadsMacro(int layer, int macro) const;

    // ---- The eight knobs: pins, macros or free (0.10.3, WP31, D502). Message thread unless said. -----------------
    /** A pin: the setting a knob is, by its id, and for a slot's own setting (p1 to p12) the type its slot held when it
        was pinned ("Ladder"); empty for none. */
    struct Pin
    {
        juce::String parameterId, slotType;
        [[nodiscard]] bool empty() const noexcept { return parameterId.isEmpty(); }
        bool operator==(const Pin&) const = default;
    };
    using Pins = std::array<Pin, coolsynth::synth::v3::macroCount>;
    /** Knob `knob`'s (0 to 7) pin; an empty one for a macro or a free knob. */
    [[nodiscard]] const Pin& pinOf(int knob) const noexcept;
    [[nodiscard]] const Pins& pins() const noexcept { return pinTable; }
    /** The knob (0 to 7) a setting is pinned on, -1 for none: one setting sits on one knob only. */
    [[nodiscard]] int pinnedKnobOf(const juce::String& parameterId) const;
    /** Every setting with a knob can be pinned (Fork 1 A), except the eight themselves, the Matrix's amounts and its
        "Scaled by", and the slots' types and switches. */
    [[nodiscard]] bool canPin(const juce::String& parameterId) const;
    /** "Pin to knob › N": `parameterId` on knob `knob` (0 to 7), as one undo step that replaces whatever was there (a
        macro's routings and name go, a pin moves off its old knob). The sound reads (edited). */
    void pinToKnob(const juce::String& parameterId, int knob);
    /** Unpin: one undo step; a 1 to 4 turns free, a 5 to 8 shows its default again; a rename goes with the pin. */
    void unpinKnob(int knob);
    /** The setting knob `knob` (0 to 7) moves: its pin, else its default (5 to 8 while free), else null. */
    [[nodiscard]] juce::RangedAudioParameter* knobTarget(int knob) const;
    /** A free knob 5 to 8's default (D467, Part 14 A): 5 the sound's layer's Glide (A, or B when only B plays: Fork 3
        A), 6 Brightness, 7 Space, 8 Volume; empty for a knob 1 to 4, one that is not free, or whose setting is pinned on
        another knob (the default steps back). */
    [[nodiscard]] juce::String defaultPinOf(int knob) const;
    /** No name, no routing reads it, no pin (its default may still show on 5 to 8). */
    [[nodiscard]] bool knobIsFree(int knob) const;
    /** The knob's name as the host, the strip and the MiniLab give it: a rename; else a pin's setting's own name
        ("Cutoff"), a default's ("Glide A", "Brightness", "Space", "Volume"), a macro's name; empty for "Macro N". */
    [[nodiscard]] juce::String knobName(int knob) const;
    /** Rises with every change of the pin table. */
    [[nodiscard]] int pinChanges() const noexcept { return pinRevision; }
    /** A swap of two slots (SlotClipboard::swap, inside its undoable edit): pins into either follow their slot. */
    void swapPinnedSlots(const juce::String& prefixA, const juce::String& prefixB);
    /** The knobs' targets worked out again (after a routing, a name, a layer's sound or a pin changed); the host's names
        with them. Called by followMacroNames. */
    void followPins();
    /** Tests: the next audio block's start (the knobs' waiting writes handed on) and the timer's next tick after it (the
        host told of both ways). */
    void mirrorPinsForTesting() { mirrorPins(); tellPinMoves(); }
    /** Tests: the timer's part alone (D534). */
    void tellPinMovesForTesting() { tellPinMoves(); }
    /** Tests: the 100 Hz timer's fallback for a write no block took. */
    void applyLatePinWritesForTesting() { applyLatePinWrites(); }
    /** Once: why the last project or app state was refused (D375: saves from before WP07 do not load), for the hint
        line; empty when none was. Message thread. */
    [[nodiscard]] juce::String takeStateNotice();
    /** The engine pills a saved sound's file carries. */
    [[nodiscard]] static juce::StringArray mySoundPills(const juce::File& file);

    /** The keyboard's velocity curve (D175), for every key that reaches the sound: Soft, a light touch plays loud;
        Normal, as played; Hard, loud takes a firm touch. Power curves, the same at the softest and the hardest. */
    enum VelocityCurve { softCurve = 0, normalCurve = 1, hardCurve = 2 };
    void setVelocityCurve(int curve) noexcept { velocityCurveWanted.store(juce::jlimit(0, 2, curve), std::memory_order_relaxed); }
    [[nodiscard]] int velocityCurve() const noexcept { return velocityCurveWanted.load(std::memory_order_relaxed); }
    /** As chooseMultiCore: applied now and remembered (rememberVelocityCurve in the app, else per computer). */
    void chooseVelocityCurve(int curve);
    std::function<void(int)> rememberVelocityCurve;
    /** The app's MIDI channel: 0 is Omni, every channel; else the one channel, 1 to 16, whose notes, bend, pressure,
        controllers and program changes from the MIDI inputs play. MIDI clock, learned controls and a learn hear every
        channel. Not the plugin's: its host routes the channels, and it never filters. A change lets go what the MIDI
        inputs held. */
    void setMidiChannel(int channel) noexcept { midiChannelWanted.store(juce::jlimit(0, 16, channel), std::memory_order_relaxed); }
    [[nodiscard]] int midiChannel() const noexcept { return midiChannelWanted.load(std::memory_order_relaxed); }
    /** Applied now and remembered in the app's settings. */
    void chooseMidiChannel(int channel);
    std::function<void(int)> rememberMidiChannel;
    /** The screen's Hold as a sustain (D184): a sustain pedal held down while the arp is off. With the arp on the
        screen's Hold is the arp's Hold parameter itself (InterfaceModel::toggleHold, 0.43.0), not this. */
    void setScreenHold(bool on) noexcept { screenHold.store(on, std::memory_order_relaxed); }
    /** A note-on's velocity (0..1) through a curve; never 0, which would end the note. */
    [[nodiscard]] static float shapeVelocity(float velocity, int curve) noexcept;
    /** One MIDI thread only (the standalone app's MiniLab driver): a note, controller, bend or pressure message for
        the sound, lock-free; it plays one block later at its own time (D159). False when the queue is full. */
    bool pushLiveMidi(const juce::MidiMessage& message) noexcept;
    /** The same for the panel's keys, message thread only: a queue of their own beside the MIDI thread's. */
    bool pushPanelMidi(const juce::MidiMessage& message) noexcept;
    /** The same for the MCP server's controller moves, its thread only: as a controller's, on any MIDI channel chosen. */
    bool pushToolMidi(const juce::MidiMessage& message) noexcept;
    /** Tests: what both queues hold, read as the audio thread reads them (the MIDI thread's first). Audio thread. */
    int drainLiveMidiForTesting(const std::function<void(const juce::MidiMessage&)>& take);

    /** The interface's state (docs/interface-v3.md), shared by the panel and the MiniLab driver. Message thread. */
    coolsynth::ui::InterfaceModel& getInterfaceModel();
    /** The routings as rows (D375, WP03), beside the interface's state. Message thread. */
    coolsynth::ui::ModRoutings& getModRoutings();
    /** What the new panel has open and folded (D375); folded rows and compact cards come from this computer's
        options when a host or the app made the CoolSynth. Message thread. */
    coolsynth::ui::ViewState& getViewState() noexcept { return viewState; }
    /** Keeps the folded rows and compact cards on this computer (the plugin's options file). Message thread.
        saveNow false: into the options only, written with the next save (an effect card touched while automation
        runs, WP06 effects row, so the file is not written every frame). */
    void rememberViewState(bool saveNow = true);
    /** How many times rememberViewState was asked, a test's processor's too (which keeps nothing). */
    [[nodiscard]] int viewStateRemembered() const noexcept { return viewStateAsks; }
    /** The window's scale, kept with the project (the keeping paper): the editor opens at it and tells each new size.
        A state without it keeps 1. Message thread. */
    [[nodiscard]] double keptEditorScale() const noexcept { return editorScale; }
    void keepEditorScale(double scale) noexcept { editorScale = juce::jlimit(0.25, 4.0, scale); }
    /** Preferences' WINDOW SIZE (0.10.1, WP22 pick 1 A, D483): the size in per cent new windows open at, this computer's
        as the theme is (75, 100, 125, 150 or 200; 100 at first). Choosing one sets this window's kept scale too; a
        project's own kept scale still wins when it is loaded. Message thread. */
    [[nodiscard]] int windowSize() const noexcept { return windowSizeChosen; }
    void chooseWindowSize(int percent);
    /** Message thread, from the timer: tells the host that the program changed since it was last told, so its preset
        field follows a load from the panel (JUCE's ChangeDetails::withProgramChanged). True when it told. */
    bool tellHostOfProgram();
    /** 0.22.0 (D596): message thread, from the timer: a MIDI program change the app heard at its own input loads that
        sound of the factory bank, as the host's program list numbers it (loadProgram, one undo step). The
        standalone and the app's tests only; a plugin's host maps program changes itself. True when it loaded. */
    bool followProgramChange();
    /** As a program change heard at the app's input, for tests without a keyboard: `program` 0 to 127. */
    void hearProgramChange(int program) noexcept { heardProgram.store(program, std::memory_order_release); }
    /** The panel's theme (its place in panelThemeNames) and its value marks on knobs, Prefs' two rows (D375, WP04): this
        computer's, kept in the same options file when a host or the app made the CoolSynth. Message thread. */
    [[nodiscard]] int panelTheme() const noexcept { return panelThemeChosen; }
    [[nodiscard]] bool panelValueMarks() const noexcept { return panelValueMarksChosen; }
    void choosePanelTheme(int theme);
    /** The themes by their saved number, the names the page and Preferences use (0.42.0: four looks beside Fresh and
        Ice, page-play's palette-looks.js). New ones go at the end: a saved number keeps its look. */
    static constexpr std::array<const char*, 6> panelThemeNames { "fresh", "ice", "graphite", "studio", "ember", "prism" };
    [[nodiscard]] static int panelThemeNumber(const juce::String& name)
    {
        for (size_t i = 0; i < panelThemeNames.size(); ++i)
            if (name == panelThemeNames[i])
                return static_cast<int>(i);
        return -1;
    }
    [[nodiscard]] static int lastPanelTheme() noexcept { return static_cast<int>(panelThemeNames.size()) - 1; }
    /** The look a computer that never chose opens in: Studio (the owner, 1.0.0-rc.1's feedback; Ice before). */
    static constexpr const char* defaultPanelThemeName = "studio";
    [[nodiscard]] static constexpr int defaultPanelTheme() noexcept
    {
        for (size_t i = 0; i < panelThemeNames.size(); ++i)
            if (std::string_view(panelThemeNames[i]) == defaultPanelThemeName)
                return static_cast<int>(i);
        return 0;
    }
    /** The look this computer's options file chose (0.11.0): its saved number, kept as it is (one past the list is
        the default); the default when nothing is saved (a fresh install, or one that never chose). */
    [[nodiscard]] static int panelThemeIn(const juce::PropertySet& options)
    {
        const int n = options.getIntValue("panel.theme", defaultPanelTheme());
        return n >= 0 && n <= lastPanelTheme() ? n : defaultPanelTheme();
    }
    void choosePanelValueMarks(bool on);
    /** The standalone app, not a host or a test (0.9.5: the computer keys, TAP and the opening are the app's); a test
        acts as the app with actAsAppForTesting. */
    [[nodiscard]] bool isApp() const noexcept { return wrapperType == wrapperType_Standalone || appForTesting; }
    void actAsAppForTesting(bool app) noexcept { appForTesting = app; }
    /** The computer keyboard as piano keys (0.9.5, D474): on by default, KEYS on the hint line switches it, this
        computer's as the theme is. Message thread. */
    [[nodiscard]] bool computerKeysOn() const noexcept { return computerKeysChosen; }
    void chooseComputerKeys(bool on);
    /** The app's tempo (0.9.5, D474 A; U7, TODO 25): 40 to 240 BPM, kept on this computer, never with a sound. In the
        app it is the tempo the arp and the synced LFOs and delays follow, whatever sound loads; a host's tempo wins
        while it gives one. A sound's own saved tempo stays in it, unread by the app. Any thread reads it. */
    [[nodiscard]] double appTempo() const noexcept { return appTempoNow.load(std::memory_order_relaxed); }
    /** The app's tempo chosen (TAP, the top bar's value): held to 40 to 240 and kept on this computer. Message thread. */
    void chooseAppTempo(double bpm);
    /** The tempo when no host gives one: the app's in the app, the sound's own in a host or a test. Any thread. */
    [[nodiscard]] float internalTempo() const noexcept;
    /** 0.23.0: a tap of the MiniLab's Tap button at `milliseconds` (any steady clock), as TAP on the top bar: two taps
        set the app's tempo, then the average of the last four, a 2 s pause starts again (interface/TapTempo.h). The app
        only; the tempo it set, none for a first tap or outside the app. Message thread. */
    std::optional<double> tapAppTempo(double milliseconds);

    // ---- MIDI clock in (0.23.0, TODO 25, D235) ------------------------------------------------------------------------
    /** Prefs' MIDI clock in: Off (the app's own tempo), Tempo (Auto: an incoming clock's tempo while it runs, the last
        one kept when it stops) or Tempo and transport (also its Start, Stop, Continue and Song Position, as a DAW's
        transport moves the arps and synced LFOs). This computer's, as the theme is; Tempo and transport at first. A host's
        own tempo always comes first; the clock counts only where none is given (the app, a host without one). */
    enum ClockIn { clockOff = 0, clockTempo = 1, clockTempoAndTransport = 2 };
    [[nodiscard]] int midiClockIn() const noexcept { return clockInMode.load(std::memory_order_relaxed); }
    void chooseMidiClockIn(int mode);
    /** The clock's tempo the sound follows now (0.1 steps), 0 when it follows none. Any thread. */
    [[nodiscard]] double followedClockTempo() const noexcept { return clockTempoNow.load(std::memory_order_relaxed); }
    /** Message thread, from the timer: in the app the tempo follows the clock's while one is followed, so the top bar
        shows it and it stays when the clock stops (the MiniLab 3's Auto, D235). Public for tests. */
    void followClockTempo();

    // ---- A tempo per sound (0.23.0, TODO 25, D235: "the app's, a sound may opt in") -------------------------------
    /** The parameter that marks a sound as bringing its own tempo (its Internal BPM): the builder declares it; without
        it the sound's tempo is never taken, as before 0.23.0. */
    static constexpr char soundOwnTempoId[] = "soundOwnTempo";
    [[nodiscard]] bool canKeepTempoWithSound() const noexcept { return soundOwnTempoValue != nullptr; }
    /** The tempo Own tempo keeps: the app's in the app, the one the sound plays at elsewhere. */
    [[nodiscard]] float tempoToKeep() const noexcept { return isApp() ? static_cast<float>(appTempo()) : tempoBpm(); }
    /** The sound brings its own tempo. Any thread. */
    [[nodiscard]] bool soundBringsTempo() const noexcept
    {
        return soundOwnTempoValue != nullptr && soundOwnTempoValue->load(std::memory_order_relaxed) >= 0.5f;
    }
    /** The Save box's Own tempo: on, the sound's tempo becomes the tempo in use and the sound brings it; off, it brings
        none. One undo step when anything changes. Message thread. */
    void keepTempoWithSound(bool on);
    /** Message thread, from the timer: after a load in the app, a sound that brings its tempo sets the app's tempo to it,
        unless a MIDI clock's tempo is followed (the clock wins) or an audition plays. Public for tests. */
    void followSoundTempo();
    /** The opening (0.9.5, D474; WP19 Part 3 B): the app's first start on this computer shows one line until the first
        note from anywhere. openingDone once a note played (kept on this computer); openingShows while the app waits
        for it. */
    [[nodiscard]] bool openingDone() const noexcept { return openingSeen.load(std::memory_order_relaxed); }
    [[nodiscard]] bool openingShows() const noexcept { return isApp() && ! openingDone(); }
    /** A keyboard's bend and mod wheel as the sound last heard them (0.9.5, TODO 41: the Pitch and Mod strips follow
        them): the bend 0 to 16383 and CC 1 0 to 127, -1 before any; each with a count that rises when one arrives. The
        panel's own strips are not counted. Any thread. */
    struct WheelsHeard
    {
        int bend = -1, mod = -1;
        std::uint32_t bends = 0, mods = 0;
    };
    [[nodiscard]] WheelsHeard wheelsHeard() const noexcept
    {
        return { heardBend.load(std::memory_order_relaxed), heardMod.load(std::memory_order_relaxed),
                 heardBends.load(std::memory_order_relaxed), heardMods.load(std::memory_order_relaxed) };
    }

    /** Rises whenever any parameter's value changes, from any thread. The panel compares it per frame. */
    [[nodiscard]] std::uint32_t parameterEpoch() const noexcept { return parameterChanges.load(std::memory_order_relaxed); }
    /** Rises with each move of a setting, the faders and the Boost too, from any thread: the panel's, a controller's (a
        pinned knob's a block later), the host's automation. Not the values a patch writes (a load's other writes do
        count; a load is an undo step anyway). The notice's Undo button ends on it (0.12.2). */
    [[nodiscard]] std::uint32_t settingMoves() const noexcept { return settingMoveCount.load(std::memory_order_relaxed); }
    /** Rises with each audio block the host or the app's device asks for: the app's proof that its sound is playing
        (D562: Linux's ALSA device says "not playing" after one late buffer and keeps saying it while it plays). */
    [[nodiscard]] std::uint32_t audioBlocksPlayed() const noexcept { return blocksPlayed.load(std::memory_order_relaxed); }
    /** Rises when what is on screen has to be built again: a slot's type changed, a sound loaded, a layer copied or emptied. */
    [[nodiscard]] std::uint32_t structureEpoch() const noexcept { return structureChanges.load(std::memory_order_relaxed); }
    /** Rises when a sound loads into the processor or a layer (D158, D194), the same one again too (D714): a preset, a
        saved sound, a state, Revert, an undo that gives back another sound. */
    [[nodiscard]] std::uint32_t soundLoads() const noexcept { return soundGeneration.load(std::memory_order_relaxed); }
    /** Rises with every sound loaded, into the processor or a layer (not with Revert or an undo, which soundLoads counts
        too): the modulation lane's kept chips go at the next load (WP28, WP29). */
    [[nodiscard]] std::uint32_t loadsMade() const noexcept { return loadsCounted.load(std::memory_order_relaxed); }
    /** Raises the structure epoch: InterfaceModel calls it whenever its revision rises. Any thread. */
    void structureChanged() noexcept { structureChanges.fetch_add(1, std::memory_order_relaxed); }
    /** One step of a parameter from a wheel or a key, as a gesture of its own: it joins the newest undo step when the
        step before it was made this way on the same parameter less than `joinMilliseconds` ago and nothing made,
        undid or redid a step since (InterfaceModel::nudge). Message thread. */
    void setAsJoinedStep(juce::RangedAudioParameter& parameter, float normalised, double joinMilliseconds);
    /** The same for an edit of its own gestures (a turn of several parameters, Volume's: WP15 E8), joined by `key`. */
    void runAsJoinedStep(const void* key, double joinMilliseconds, const std::function<void()>& edit);

    coolsynth::synth::v3::Part& getPartForTesting() noexcept { return synthEngine.partForTesting(); }

    /** What the engine just did, for a window to draw (D375, WP02). Message thread. */
    coolsynth::plugin::LiveState& getLiveState() noexcept { return liveState; }

    uint64_t getDroppedControllerEventCount() const noexcept
        { return droppedControllerEventCount.load(std::memory_order_relaxed); }

    /** Tests: what the audio thread passed on for the panel and the chord parameters, now. */
    void flushMappedControllerEventsSync()
    {
        dispatchPendingControllerEvents();
        applyPendingLearnedChord();
    }

private:
    // Private as in JUCE 9: an editor is made through createEditorAndMakeActive, so getActiveEditor knows it.
    juce::AudioProcessorEditor* createEditor() override;

    /** Controller moves and learned chords reach the message thread through a flag that a 100 Hz timer reads:
        JUCE's AsyncUpdater takes a lock and may allocate when the audio thread triggers it (D159). */
    class PluginMappedActionAsyncBridge final : private juce::Timer
    {
    public:
        explicit PluginMappedActionAsyncBridge(SynthAudioProcessor& o) : owner(o) { startTimerHz(100); }
        ~PluginMappedActionAsyncBridge() override { stopTimer(); }
        /** Audio thread: one store, nothing else. */
        void triggerAsyncUpdate() noexcept { pending.store(true, std::memory_order_release); }
    private:
        void timerCallback() override
        {
            owner.showHeardKeys();
            owner.followLearnKeys();
            owner.releaseRetiredUserSounds();
            // A second after the plugin is made: a host's plugin scan, which makes one and drops it, never wakes the
            // MiniLab (D211).
            if (ticks < 100 && ++ticks == 100)
                owner.startMiniLabDriver();
            owner.followRemoteControls(); // CLAP: the pages follow the panel (D216)
            owner.applyLatePinWrites();   // a pinned knob's write with no audio block to take it (WP31)
            if (owner.pinTeller == nullptr)
                owner.tellPinMoves();     // the app and the tests: what was set quietly, told (D534); a host's plugin: PinTeller
            owner.followMacroNames();     // the macros' host names follow the sounds (D248), the pins' targets too (WP31)
            owner.followUserFileForms();  // a slot's file levelled again when its slot changes between Sample and Grain
            owner.followMissingFiles();   // a file gone or put back: the card and the glass say so (K15)
            owner.tellHostOfProgram();    // the host's preset field follows a load from the panel
            owner.followProgramChange();  // 0.22.0: a program change heard at the app's own MIDI input
            owner.followSoundTempo();     // 0.23.0: a loaded sound that brings its own tempo
            owner.followClockTempo();     // 0.23.0: the app's tempo follows a MIDI clock's
            // A slot's type changed: its generic parameters have new names, which the host is told (D228; the VST3
            // wrapper sends the titles again, the CLAP's asks the host to rescan them).
            if (owner.parameterNamesChanged.exchange(false, std::memory_order_acq_rel))
                owner.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged(true));
            if (! pending.exchange(false, std::memory_order_acq_rel))
                return;
            owner.dispatchPendingControllerEvents();
            owner.applyPendingLearnedChord();
        }
        SynthAudioProcessor& owner;
        std::atomic<bool> pending { false };
        int ticks = 0;
    };

    bool buildSanitizedParameterStateTree(const juce::ValueTree& incomingState,
                                          juce::ValueTree& sanitizedState, bool missingAtDefault = false);
    /** The factory sound `index` whole, with no undo step of its own: the start, Reset, a replay, a state's old
        default, and loadProgram's work. `hostRepeats`: the host sends the program playing already, no new sound unless
        a setting changes. */
    void applyProgram(int index, bool hostRepeats = false);
    /** setCurrentProgram's and loadProgram's work. */
    void changeProgram(int index, bool hostRepeats);
    /** The state as it is, for the processor's own keeping (the Undo row, an audition): no audition ended, no refused
        state handed back. */
    void writeOwnState(juce::MemoryBlock& destData);
    /** Audio thread: a controller's message for the panel, lock-free (D211). */
    void enqueueControllerEvent(const coolsynth::midi::ControllerEvent& event) noexcept;
    /** Message thread, once, in a plugin: the MiniLab driver (D211). The app makes its own, with its devices. */
    void startMiniLabDriver();
    void dispatchPendingControllerEvents();
    /** Message thread: writes a chord the engine learned into the chord parameters and ends learning. */
    void applyPendingLearnedChord();
    /** `packed` (packLearnedChord) into the custom chord the Chord is on, and Learn off, as one undo step. */
    void writeLearnedChord(std::uint32_t packed);
    /** The clicked keys let go once Learn has ended or another sound was loaded. */
    void followLearnKeys();
    /** Whether a key is down, clicked or played. */
    [[nodiscard]] bool learnKeyDown() const noexcept;
    /** The clicked and played keys as a chord (packLearnedChord), by the engine's rule: the lowest and up to five more
        within three octaves above it; 0 with none. */
    [[nodiscard]] std::uint32_t learnKeysPacked() const noexcept;
    std::unique_ptr<juce::XmlElement> createProcessorStateXml() const;
    /** 0.23.0 (TODO: "the save within 10 ms", D554 fault 9): the parameter state as the sound plays it. JUCE's copyState
        writes a value into its tree only after a listener heard it; a pinned knob's move is stored quietly in the block
        (mirrorPins, D534) and its later telling finds the value already there, so the tree kept the value from before
        the move. Here every value is the one the engine reads, and a knob's write still waiting for a block counts as
        made. Any thread that saves. */
    [[nodiscard]] juce::ValueTree parameterStateAsPlayed() const;
    void applyNormalizedParameterValue(juce::RangedAudioParameter& parameter,
                                       float normalizedValue);

    /** Reads every parameter into the engine settings once per block; lock-free. */
    /** Audio thread: the settings for this block, rebuilt from the parameters unless a bulk edit is under way or
        changed them while they were read; then the last whole settings (D157). */
    const coolsynth::synth::v3::EngineSettings& makeEngineSettings() noexcept;
    /** Reads every parameter into `settings`. Any thread. `hostOffsets` (the audio thread's, 0.30.0): with a CLAP
        host's monophonic offsets added (ClapHostModulation::refresh just ran). */
    void fillEngineSettings(coolsynth::synth::v3::EngineSettings& settings, bool hostOffsets = false) const noexcept;
    /** Reads in every sampled-instrument style the patch names and hands each to `visit` with its instrument and style
        numbers (null if it did not load). */
    template <typename Visit>
    void forEachSampledStyle(Visit&& visit);
    static coolsynth::synth::GlobalParameterPointers bindParameterPointers(APVTS& state);

    void parameterValueChanged(int parameterIndex, float newValue) override;
    void parameterGestureChanged(int parameterIndex, bool gestureIsStarting) override;
    coolsynth::plugin::ParameterUndoHistory::Snapshot captureSnapshot(juce::String label) const;
    std::vector<float> captureNormalisedValues() const;

    /** Lives while a sound loads (D194), whole or into `layer`: at its end that sound counts as new, so the one before
        fades out over 10 ms and nothing of it hangs (0.10.4, in place of D158's ringing on). A load is a new sound
        whether or not a setting changed: the same sound again, or a Revert with every changed setting locked, ends the
        notes as another sound does (D714; from D194 on one that changed nothing played on). Declare it after the
        BulkEdit, which hides the counts from the audio until all are set.
        Each load gives its layers' sounds a number of their own, kept with every undo step: a step that gives back a
        layer's sound of another load is a sound change, one within the same load an edit (D719, restoreSnapshot). */
    class NewSoundScope final
    {
    public:
        explicit NewSoundScope(SynthAudioProcessor& p, int layer = -1) 
            : owner(p), loadedLayer(layer), before(p.captureNormalisedValues()), numbersBefore(p.soundNumbers())
        {
            const auto number = owner.soundNumbersGiven.fetch_add(1, std::memory_order_relaxed) + 1u;
            owner.setSoundNumbers({ layer == 1 ? numbersBefore[0] : number, layer == 0 ? numbersBefore[1] : number });
        }
        ~NewSoundScope()
        {
            if (ifChanged && owner.captureNormalisedValues() == before)
            {
                owner.setSoundNumbers(numbersBefore);
                return;
            }
            const auto count = owner.soundGeneration.load(std::memory_order_relaxed) + 1u;
            // no arp line crosses into it or over it (ArpLineMayCross says where one may). Before the count, so
            // whoever sees the sound sees this.
            if (owner.pickingThread.load() != juce::Thread::getCurrentThreadId())
                owner.arpCarrySince.store(count, std::memory_order_relaxed);
            for (int layer = 0; layer < 2; ++layer)
                if (loadedLayer < 0 || layer == loadedLayer)
                    owner.layerGeneration[static_cast<std::size_t>(layer)].store(count, std::memory_order_release);
            owner.soundGeneration.store(count, std::memory_order_release);
        }
        /** Nothing was loaded after all (a file or a state refused): a new sound only if a setting changed all the same. */
        void onlyIfChanged() noexcept { ifChanged = true; }
        NewSoundScope(const NewSoundScope&) = delete;
        NewSoundScope& operator=(const NewSoundScope&) = delete;

    private:
        SynthAudioProcessor& owner;
        int loadedLayer;
        bool ifChanged = false;
        std::vector<float> before;
        std::array<std::uint32_t, 2> numbersBefore;
    };
    /** The number of the load each layer's sound came from (NewSoundScope). */
    [[nodiscard]] std::array<std::uint32_t, 2> soundNumbers() const noexcept
    {
        return { layerSoundNumbers[0].load(std::memory_order_relaxed), layerSoundNumbers[1].load(std::memory_order_relaxed) };
    }
    void setSoundNumbers(const std::array<std::uint32_t, 2>& numbers) noexcept
    {
        layerSoundNumbers[0].store(numbers[0], std::memory_order_relaxed);
        layerSoundNumbers[1].store(numbers[1], std::memory_order_relaxed);
    }
    void restoreSnapshot(const coolsynth::plugin::ParameterUndoHistory::Snapshot& snapshot);


    APVTS parameters;
    // The on-screen keyboard (D159): the audio thread never touches its state, which takes a lock that a mouse click
    // holds. Clicked keys reach the audio through one lock-free queue; keys the audio heard come back through another
    // and a message-thread timer shows them on the keyboard.
    juce::MidiKeyboardState keyboardState;
    struct KeyEvent
    {
        std::uint8_t note = 0;
        std::uint8_t velocity = 0; // 0: key up
    };
    static constexpr int keyQueueSize = 512;
    std::atomic<bool> keyboardDisplayCleared { false }; // panic or reset: the keyboard shows every key up
    juce::AbstractFifo clickedKeys { keyQueueSize };
    std::array<KeyEvent, keyQueueSize> clickedKeyEvents {};
    juce::AbstractFifo heardKeys { keyQueueSize };
    std::array<KeyEvent, keyQueueSize> heardKeyEvents {};
    bool showingHeardKeys = false; // message thread: the keyboard is being told what was heard, not clicked
    // The Chord's Learn by clicked keys (toggleLearnKey), message thread. The engine collects every key pressed and does
    // not forget one clicked off again, so once a key was clicked the chord is made from these, not from its answer.
    struct LearnKeys
    {
        std::set<int> clicked; // held down until Learn is clicked again
        std::set<int> played;  // on a keyboard or the computer keys, since Learn listens
        bool any = false;      // a key was clicked since Learn listens
        std::uint32_t loads = 0; // loadsMade() when last looked at (followLearnKeys)
    };
    LearnKeys learnKeys;
    bool clickingLearnKey = false; // the note on its way is a clicked one, not a played one
    static void pushKey(juce::AbstractFifo& fifo, std::array<KeyEvent, keyQueueSize>& events, KeyEvent event) noexcept;
    void handleNoteOn(juce::MidiKeyboardState*, int midiChannel, int midiNoteNumber, float velocity) override;
    void handleNoteOff(juce::MidiKeyboardState*, int midiChannel, int midiNoteNumber, float velocity) override;
    /** Message thread: shows on the keyboard the keys the audio heard. */
    void showHeardKeys();

    // Keys from the MiniLab's own port, timestamped by the MIDI thread (D159): placed one block late at their exact
    // distance apart, where JUCE's MidiMessageCollector takes a lock and squeezes a late batch into the block's end.
    struct LiveMessage
    {
        std::array<std::uint8_t, 3> bytes {};
        std::uint8_t size = 0;
        double milliseconds = 0.0; // juce::Time::getMillisecondCounterHiRes() when it arrived
    };
    static constexpr int liveQueueSize = 1024;
    // One writer each, the audio thread the reader: the MiniLab's MIDI thread, the panel's keys on the message thread and
    // the MCP server's thread (the click fixes' "App and host", L13: both wrote one queue, which takes one writer).
    struct LiveQueue
    {
        juce::AbstractFifo fifo { liveQueueSize };
        std::array<LiveMessage, liveQueueSize> messages {};
        bool push(const juce::MidiMessage& message) noexcept;
        template <typename Take>
        void readAll(Take&& take)
        {
            const auto ready = fifo.read(fifo.getNumReady());
            ready.forEach([&](int index) { take(messages[static_cast<std::size_t>(index)]); });
        }
    };
    LiveQueue liveMidi, panelMidi, toolMidi;
    coolsynth::synth::GlobalParameterPointers parameterValues;
    juce::StringArray knownParameterIds; // every parameter, for patch and state validation
    std::vector<bool> slotTypeParameter;           // by index: a slot's type, whose change renames its parameters (D228)
    std::vector<bool> structureParameter;          // by index: a routing's source, which changes what shows (D380)
    std::array<coolsynth::parameters::v3::MacroParameter*, coolsynth::synth::v3::macroCount> macroParameters {}; // D248, D375
    std::array<std::atomic<float>*, coolsynth::synth::v3::macroCount> macroValues {}; // the sound's 8, for both parts
    coolsynth::synth::ArpParameterPointers soundArpValues {};             // the sound's arp (D380), the only one (0.29.0)
    std::atomic<float>* arpLayersValue = nullptr;                         // which layers it plays: A, B, A+B (0.31.0)
    coolsynth::parameters::v3::ChordPointers soundChordValues {};         // and its chord
    int chordLearnIndex = -1, chordTypeIndex = -1, chordOnIndex = -1;     // Learn checked against the chord (0.29.0; its switch 0.31.0)
    std::atomic<bool> parameterNamesChanged { false }; // set on any thread, told to the host on the message thread
    std::atomic<std::uint32_t> parameterChanges { 0 };  // the parameter epoch (D375)
    std::atomic<std::uint32_t> settingMoveCount { 0 };  // settingMoves(): each setting's move (0.12.2)
    std::atomic<std::uint32_t> blocksPlayed { 0 };      // audioBlocksPlayed() (D562)
    std::atomic<std::uint32_t> structureChanges { 0 };  // the structure epoch (D375)
    int missingFileTicks = 0;                             // K15: the timer's ticks to the next look for the slots' files
    int missingFilesSeen = 0;                             // K15: a bit per slot (A G1 to B G3) whose file was not there
public:
    /** True when the host is still to be told that parameter names changed (D228); for tests. */
    [[nodiscard]] bool hostToHearOfNewNames() const noexcept { return parameterNamesChanged.load(std::memory_order_acquire); }
    /** The timer's showing of the heard keys at once; for tests. Message thread. */
    void showHeardKeysForTesting() { showHeardKeys(); }
private:
    std::array<coolsynth::parameters::v3::PartParameterPointers, coolsynth::synth::v3::partCount> partParameterValues;
    std::atomic<float>* partModeValue = nullptr;
    std::atomic<float>* velocitySplitValue = nullptr; // D190
    std::atomic<float>* velocityFadeValue = nullptr;
    std::atomic<float>* layerBalanceValue = nullptr; // D196
    std::atomic<float>* layerDetuneValue = nullptr;
    std::atomic<float>* layerSpreadValue = nullptr;
    std::atomic<int> soloLayerValue { -1 };          // D196: the layer heard alone, or -1
    void copyLayerValues(int from, int to);
    /** A layer copy's effect routes (0.12.2): in `target`, the copy of `now`, the routes to a master effect stay as the
        layer copied onto held them, and every other route of the source is copied. Returns how many of the source's
        routes found no free row and were left out (0.22.0). */
    int keepMasterRoutes(int from, int to, const std::vector<float>& now, std::vector<float>& target) const;
    int routesLeftOut = 0; // the last layer copy's (0.22.0)
    coolsynth::parameters::v3::MasterEffectPointers masterEffectValues;

    // A CLAP host's modulation (0.30.0): its notes and offsets, and the same pointers as above to the settings with the
    // host's monophonic offsets added, read instead of those while any offset is set (ClapHostModulation.h).
    coolsynth::plugin::ClapHostModulation clapHost;
    struct HostReads
    {
        std::array<coolsynth::parameters::v3::PartParameterPointers, coolsynth::synth::v3::partCount> parts;
        coolsynth::parameters::v3::MasterEffectPointers masterEffects {};
        coolsynth::synth::ArpParameterPointers arp {};
        coolsynth::parameters::v3::ChordPointers chord {};
        coolsynth::synth::GlobalParameterPointers globals {};
        std::atomic<float>* layerBalance = nullptr;
        std::atomic<float>* layerDetune = nullptr;
        std::atomic<float>* layerSpread = nullptr;
    } hostReads;
    void bindHostModulation();
    std::uint32_t hostNoteTaking = 0; // the host note of the key `take` is given, audio thread

    // The user's own sounds: one name and one UserLibrary handle per generator slot (part A's three, then B's).
    static constexpr int userSoundSlots = coolsynth::synth::v3::partCount * coolsynth::parameters::v3::partGeneratorSlots;
    std::array<juce::String, userSoundSlots> userSoundNames;   // message thread
    std::array<std::atomic<int>, userSoundSlots> userSoundHandles; // read by the audio thread
    std::array<std::atomic<float>, userSoundSlots> userSoundGains {}; // each file's levelling gain in dB, read by the audio thread
    std::array<std::atomic<float>, userSoundSlots> userSoundNotes {}; // each file's note for Tune Auto, -1 for none; audio thread reads
    std::array<juce::String, userSoundSlots> noteAsked;                // message thread: a file asked for its note alone, once
    // 0.35.0 (D672): the arp's own notes per step as the audio thread reads them, from the ARP_NOTES child: 0 the
    // order, else 1 + note * 8 + octave + 2; written on the message thread (refreshArpStepNotes)
    std::array<std::atomic<int>, coolsynth::synth::maxArpSteps> arpStepNoteCodes {};
    void refreshArpStepNotes();
    [[nodiscard]] juce::String arpStepNotesText() const; // the ARP_NOTES child, for the undo steps
    void restoreArpStepNotes(const juce::String& text);
    void setOwnRecordingDefaults(int part, int slot, const juce::String& name); // a new load: Tune Auto, a folder's Files
    void refreshUserSounds();
    // A user file's levelling (WP10 chunk 11, UserFileLevel.h): measured when a slot takes it, and again when its slot
    // turns from Sample to Grain or back; the gain lands only while the slot still plays that file in that form.
    void levelUserFile(int part, int slot, bool gainToo = true);
    void noteLevelledForms();
    [[nodiscard]] int userFileForm(int part, int slot); // 0 none (no file, or another type), 1 Sample, 2 Grain
    [[nodiscard]] juce::String userFilesText() const;   // the USER_FILES child, for the undo steps
    void restoreUserFiles(const juce::String& text);
    std::array<int, userSoundSlots> levelledForm {};    // message thread: each slot's form when last looked at
    std::array<juce::String, userSoundSlots> levelPending, levelPendingKept; // a file still being measured; and when a preview began
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& child, int) override;
    void valueTreeRedirected(juce::ValueTree&) override;
    // Two settings, the block's and the one being read; which is whole: audio thread (D157).
    std::array<coolsynth::synth::v3::EngineSettings, 2> settingsBuffers;
    std::array<std::uint32_t, 2> settingsCarrySince {}; // arpCarrySince as each was read
    int liveSettings = 0;
    bool settingsPrimed = false;
    std::atomic<std::uint32_t> settingsSequence { 0 }; // odd while a bulk edit runs
    std::atomic<int> bulkEditDepth { 0 };
    std::atomic<std::uint32_t> soundGeneration { 0 }; // counts presets and states loaded (D158)
    std::array<std::atomic<std::uint32_t>, 2> layerGeneration {}; // soundGeneration at each layer's newest sound (D714)
    std::array<std::atomic<std::uint32_t>, 2> layerSoundNumbers {}; // soundNumbers
    std::atomic<std::uint32_t> soundNumbersGiven { 0 };
    std::atomic<std::uint32_t> loadsCounted { 0 };    // counts every load (loadsMade)
    std::atomic<std::uint32_t> arpCarrySince { 0 };   // soundGeneration at the last sound no arp line may cross into
    std::atomic<juce::Thread::ThreadID> pickingThread { nullptr }; // ArpLineMayCross
    // arpLineGoesOn's: bit 0 the answer, above it the sound count it is for with a 1 over its 32 bits; 0 for none yet
    std::atomic<std::uint64_t> arpLineKnown { 0 };
    std::atomic<bool> multiCoreWanted { juce::SystemStats::getEnvironmentVariable("COOLSYNTH_MULTICORE", "1") != "0" };
    std::atomic<bool> highQualityWanted { false }; // 0.27.0's Quality, Standard until chosen
    bool enginePrepared = false;                   // between prepareToPlay and releaseResources: Quality prepares again
    std::atomic<int> velocityCurveWanted { normalCurve }; // D175
    std::atomic<int> midiChannelWanted { 0 };    // the app's MIDI channel, 0 Omni
    std::atomic<bool> screenHold { false }; // D184
    bool screenSustainSent = false;         // audio thread
    static constexpr float brightnessRangeNormalised = 0.15f; // knob 7 at its ends: 1.5 octaves of cutoff (D176)
    std::atomic<std::uint32_t> oldestSoundingGeneration { 0 }; // the audio's oldest sound still ringing
    bool loadingSound = false; // message thread: a preset or a state is being applied
    struct RetiredUserSound
    {
        int handle = -1;
        std::uint32_t generation = 0; // the sound that used it
    };
    std::vector<RetiredUserSound> retiredUserSounds; // message thread: kept while that sound still rings
    /** Message thread: lets go of the user's files that only sounds which have ended still used. */
    void releaseRetiredUserSounds();
    coolsynth::synth::v3::EngineV3 synthEngine;
    coolsynth::plugin::LiveState liveState { synthEngine }; // after the engine: it hands its tap to it (D375, WP02)
    bool hostWasPlaying = false; // audio thread: the transport starting reseeds the engine (D222)
    // A bounce's wait for each sound still loading or waiting for room in the sample memory (D222): a minute, as the
    // renderer's (SampleLibrary::loadNow). It was 10 s: a layer still loading then bounced silent (TODO 43); the
    // first instrument of a session takes about 3 s here from a warm disk, most of it the sample memory being taken.
    static constexpr int bounceWaitMilliseconds = 60000;
    bool bounceGaveUp = false; // audio thread: a sound did not come within that wait
    bool loadIgnoredForTesting = false;
    std::atomic<bool> panicRequested { false };
    bool hostBypassed = false;      // audio thread: the last block was a bypassed one
    bool bypassFading = false;      // the bypass's fade still runs
    bool bypassStopWanted = false;  // the engine's kill fade, asked for by the bypass, with the keys kept
    bool inBypassedBlock = false;   // processBlock called from processBlockBypassed
    std::vector<coolsynth::plugin::RemotePage> remotePagesNow; // message thread: the CLAP pages the host has (D216)
    int remotePageShown = -1;
    int remoteModelRevision = -1;
    coolsynth::midi::DuplicateNoteFilter duplicateNotes; // audio thread: one note by two routes plays once (D216)
    std::int64_t samplesSoFar = 0;                       // audio thread: the filter's clock
    int currentProgram = 0;
    juce::File playingMySoundFile;                                  // D180: a saved sound playing, else none
    bool playingFactorySound = true;                                // D193: currentProgram is the sound playing
    std::array<LayerSound, 2> layerSounds {};                       // D194: what each layer plays
    std::map<juce::String, juce::String> locks;                     // WP11: each locked setting, with its slot's type then
    int lockRevision = 0;
    [[nodiscard]] juce::String lockTypeOf(const juce::String& parameterId) const;
    [[nodiscard]] std::map<juce::String, float> lockedValues() const; // the locked settings' values now
    void keepLocked(const std::map<juce::String, float>& before);     // after a load: each back as it was
    /** Loads a whole sound with `applyWhole`, then keeps only its layer A, in `layer` (D194), with its macro names
        `names` placed as loadSoundIntoLayer says (D380). */
    bool loadIntoLayer(int layer, const std::function<bool()>& applyWhole, LayerSound sound,
                       const std::array<juce::String, coolsynth::synth::v3::macroCount>& names);
    [[nodiscard]] bool layerHasSound(int layer) const;
    bool loadMySoundWhole(const juce::File& file); // loadMySound's load, with no undo step of its own
    /** The sound's name from its layers' (one, or both joined), with the edited parts `marks` (D425). */
    void updatePatchName(unsigned marks = 0u);
    void setEditedParts(unsigned marks) noexcept;
    // Revert (D430, D442; WP14): the sound as loaded, a snapshot kept at each load, never a replay of loads. A whole load
    // takes all of it; a load into a layer, or its Clear, that layer and what the load moved beside it (the macros, a kept
    // layer's routings). Copy, Swap, Double and Octave move the layers' parts of it as they move the layers, so each layer
    // reverts to what its name says. Kept in the state (its REVERT child, the values that differ from the state's own)
    // and in the undo steps.
    struct Loaded
    {
        std::vector<float> values;  // every parameter as loaded, normalised, by index; empty: nothing noted
        juce::String userFiles;     // the USER_FILES child as loaded
        juce::String arpNotes;      // 0.35.0: the ARP_NOTES child as loaded
        std::array<LayerSound, 2> sounds {};
        std::array<juce::String, coolsynth::synth::v3::macroCount> macroNames {};
        std::array<juce::String, 2> heldMacros; // heldMacrosText per layer
        Pins pins {};                           // 0.10.3 (WP31)
        juce::String kind;
        juce::File playingFile;
    };
    Loaded loaded;
    void noteLoadedNow();
    /** After a load into `layer` or its Clear: the layer as it is now, and what the load moved beside it (`before`: the
        values before it; null: the layer alone, a paste). */
    void noteLoadedLayer(int layer, const std::vector<float>* before);
    /** Copy (`swap` false) or Swap of the layers: Revert's record moves with them. */
    void moveLoadedLayer(int from, int to, bool swap);
    [[nodiscard]] std::unique_ptr<juce::XmlElement> loadedXml(const std::vector<float>& now) const;
    /** False when `xml` is null; `now`: the values the record's differences are against. */
    bool readLoadedXml(const juce::XmlElement* xml, const std::vector<float>& now);
    /** A 0.9.0 state's record of loads (its "loaded"), replayed once to make the snapshot; false when it cannot be. */
    bool loadedFromSteps(const juce::String& text);
    std::vector<int> otherLayerIndex;          // by index: the same setting in the other layer, -1 for none
    std::vector<std::vector<int>> slotSettingsOf; // by a slot type's index: its slot's own settings (p1 to p12)
    std::vector<std::atomic<float>*> rawValueOf;  // by index: the value the engine reads
    /** Every write-back of many settings goes through here (WP14 F9, WP15 E2): each slot's type first, then the rest in
        the order of the parameters, so no setting is written before the type its range depends on. `wanted` null: all. */
    void writeValues(const std::vector<float>& target, const std::function<bool(std::size_t)>& wanted = {}, bool gestures = false);
    /** A slot's type changed (any writer, any thread): each of its settings whose stored value its new type reads as
        another choice is written as the type reads it, so the engine plays what the knob shows (WP15 E2). */
    void followSlotType(int typeIndex);
    std::map<juce::String, int> indexOfId;     // every parameter's index by its id
    // 0.9.0's record of loads (D430), read from its states only
    struct LoadStep
    {
        int layer = -1;      // -1: the whole sound
        int program = -1;    // a factory sound, or
        juce::File file;     // a saved one
        bool clear = false;  // the layer cleared
        bool fresh = false;  // loaded beside an empty layer: the sound's global settings came too
    };
    [[nodiscard]] static std::vector<LoadStep> readLoadedSteps(const juce::String& text);
    bool replayingLoads = false; // the replay of a 0.9.0 record: its loads make no undo step of their own
    /** A factory sound by its name and room (WP14 F1: Kalimba and Marimba are in two rooms). With no room (a 0.9.0
        state), of the sounds with that name the one whose slots match layer `layer`'s now; -1 for none. */
    [[nodiscard]] int programNamed(const juce::String& name, const juce::String& room, int layer, bool combination) const;
    /** A saved sound's name whose file is not here: "Supersaw (file missing)" (K7). */
    [[nodiscard]] static juce::String withFileMissing(const juce::String& name);
    /** The name as saved, the mark taken off: the file is here again (TODO 60). */
    [[nodiscard]] static juce::String withoutFileMissing(const juce::String& name);
    juce::String playingMissingFile; // TODO 60: the whole saved sound's path a project named that is not here, kept for its save
    /** The names the panel shows: the sound's, each layer's and the macros'; a load that changes only them is a step. */
    [[nodiscard]] juce::String shownNames() const;
    // D390: a layer's macros held at its sound's own starting values while knobs 5 to 8 stay layer A's (NaN: the knob)
    std::array<std::array<std::atomic<float>, coolsynth::synth::v3::macroCount>, 2> heldMacros;
    bool keptMacrosOnLoad = false;
    void clearHeldMacros(int layer) noexcept;
    void copyHeldMacros(int from, int to) noexcept;
    [[nodiscard]] juce::String heldMacrosText(int layer) const;
    void readHeldMacros(int layer, const juce::String& text) noexcept;
    /** After a state is loaded: which sound it holds, by its My Sounds file or its name and room (D193, WP14 F1). */
    void restorePlayingSound(const juce::String& name, const juce::String& room, const juce::String& mySoundPath);
    std::array<juce::String, coolsynth::synth::v3::macroCount> soundMacroNames {}; // the sound's 8 (D375, D380)
    // The pins (0.10.3, WP31): the table on the message thread; each knob's target in its MacroParameter for any thread
    Pins pinTable {};
    int pinRevision = 0;
    juce::String pinTargetsSeen; // what the targets were worked out from last (followPins)
    struct KnobState
    {
        juce::String key;
        std::array<bool, coolsynth::synth::v3::macroCount> free {};
        std::array<juce::String, coolsynth::synth::v3::macroCount> fallback {}; // each knob's default, empty for none
    };
    mutable KnobState knobStateCache;
    [[nodiscard]] const KnobState& knobState() const;
    std::array<int, coolsynth::synth::v3::macroCount> macroIndex { -1, -1, -1, -1, -1, -1, -1, -1 }; // each knob's parameter index
    // the mirror's audio side: what each knob's host lane was last told, NaN for nothing (no target)
    std::array<std::atomic<float>, coolsynth::synth::v3::macroCount> lastPublished;
    std::array<std::atomic<double>, coolsynth::synth::v3::macroCount> pendingSince; // when a write began waiting, ms
    std::array<std::atomic<bool>, coolsynth::synth::v3::macroCount> informTarget;   // a block or the fallback set it quietly: tellPinMoves tells the host
    /** A host's own state load under way (0.29.0 repair, D636): the host reads every lane after it (VST3's
        setComponentState, CLAP's rescan of the values), so tellPinMoves tells no knob's lane meanwhile, and the lanes
        count as told at its end. Told anyway, the value waits in the wrapper and can reach the host after the host's
        next write to that lane, which it then undoes on the host's side. */
    std::atomic<bool> hostLoadingState { false };
    /** The table replaced (an edit, a load, an undo): the targets and the host's names follow. */
    void setPins(const Pins& table);
    /** The pins as attributes pin1 to pin8 ("pA.p1.p1=Ladder"), none for a knob without one. */
    void writePins(juce::XmlElement& element, const Pins& table) const;
    /** The pins an element names, by the load rules: an unknown setting or another slot type drops that pin (a line in
        the flight log), a knob a routing reads keeps its macro, the same setting twice keeps the lower knob. */
    [[nodiscard]] Pins readPins(const juce::XmlElement* element, bool logDropped) const;
    /** The pins an element of this build's own (an undo step, Revert's record) names, as they were: no rule applied. */
    [[nodiscard]] static Pins pinsAsWritten(const juce::XmlElement& element);
    /** A pin whose slot holds another type now goes (a type change, a clear, a paste: inside the edit's one step). */
    void dropStalePins();
    /** The pins into a layer that was emptied or loaded over go. */
    void dropLayerPins(int layer);
    /** Audio thread, at a block's start: each knob's waiting write handed to its setting as a stored value, no listener
        told (D534: JUCE's listener list takes a lock; an audio block takes none, D222). The host hears of it from the
        PinTeller or the timer (tellPinMoves). */
    void mirrorPins() noexcept;
    /** Off the audio thread, every 10 ms (a host's plugin: PinTeller's thread; the app and the tests: the 100 Hz timer):
        a setting a knob's write moved told to the host on its own lane, a setting's own move told on its knob's lane, a
        knob no longer a pin told its own value again; never a write handed on. One thread only calls it. */
    void tellPinMoves();
    /** Message thread (the 100 Hz timer): a write that waited over 50 ms with no block to take it set quietly. */
    void applyLatePinWrites();
    /** Every waiting write let go: a state, a sound or an undo step sets the settings itself. */
    void dropPinWrites() noexcept;
    juce::String currentSoundKind; // the sound's kind (D415), empty when not known
    juce::String stateNotice; // a refused state, told once (takeStateNotice)
    // What the last state built had of the sources that left in 0.21.0 (D590), for its load to say (retiredNoticeFor)
    coolsynth::plugin::RetiredSourcesFound retiredFound;
    /** The notice for the state just applied, by its sound name, into stateNotice; what it found is then forgotten. */
    void sayRetiredSources(const juce::String& soundName);
    /** 1.0: a newer version's project or sound read as far as this version knows, into stateNotice before the rest. */
    void sayNewer(const juce::String& words);
    std::array<coolsynth::midi::ControllerEvent, 256> controllerEventSlots {};
    juce::AbstractFifo controllerEvents { static_cast<int> (controllerEventSlots.size()) };
    std::atomic<uint64_t> droppedControllerEventCount { 0 };
    // Per part: a learned chord packed by the audio thread, applied on the message thread.
    std::array<std::atomic<std::uint32_t>, coolsynth::synth::v3::partCount> pendingLearnedChord {};
    PluginMappedActionAsyncBridge mappedActionBridge;
    /** D534: in a host, tellPinMoves every 10 ms on a thread of its own, neither the audio thread (no lock in a block,
        D222) nor the message thread (JUCE's VST3 wrapper would send the move as an edit of the plugin's own, which a
        host records; WP31 sends it as a value). */
    class PinTeller final : private juce::Thread
    {
    public:
        explicit PinTeller(SynthAudioProcessor& o) : juce::Thread("CoolSynth pins"), owner(o) { startThread(juce::Thread::Priority::low); }
        ~PinTeller() override { stopThread(2000); }
    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                wait(10);
                if (! threadShouldExit())
                    owner.tellPinMoves();
            }
        }
        SynthAudioProcessor& owner;
    };
    std::unique_ptr<PinTeller> pinTeller; // a host's plugin only

    coolsynth::plugin::ParameterUndoHistory undoHistory;
    int activeGestureCount = 0;
    std::vector<int> gesturesOpen;  // each parameter's open gestures, the panel's (gestureOpenOn)
    juce::String heldStepName;      // the step the held gesture makes, kept for its rest after a load in its middle
    /** Before an edit of its own: the open step so far kept; true when a gesture is still held (a drag in its middle). */
    bool closeOpenStep();
    /** After it: a held drag's rest is a step of its own, so none of its moves is lost or joined to the edit. */
    void reopenHeldStep(bool held);
    /** Each slot's own file that has no levelling yet measured (a step gave back a file measured late, WP15). */
    void levelFilesWithoutGain();
    bool suppressGestureSnapshots = false;
    // A run of joined steps (setAsJoinedStep): the step it made last, and whether the next gesture joins it.
    struct JoinedStep
    {
        const void* parameter = nullptr; // the parameter, or runAsJoinedStep's key
        double milliseconds = 0.0;
        std::uint32_t revision = 0;
    };
    JoinedStep lastJoinedStep;
    bool joinNextGesture = false;
    bool lastGestureMadeStep = false;
    std::atomic<bool> applyingPatch { false };
    std::atomic<bool> patchDirty { false };
    std::atomic<unsigned> editedMarks { 0u };          // D425: editedA, editedB, editedGlobal
    std::vector<unsigned char> parameterPart;          // by index: the part a change marks edited, 0 for none (the faders)
    juce::MemoryBlock editRecall;  // D225: the last edited sound the panel replaced
    juce::String editRecallSound;
    std::optional<coolsynth::plugin::ParameterUndoHistory::Snapshot> keptForCancel; // the browser's Cancel (0.41.0)
    juce::MemoryBlock refusedState;  // K1: a project's state refused, handed back as it came until a load or an edit
    // A host may save on another thread while the message thread lets the refused bytes go on a load (TODO 60): every
    // touch of refusedState holds this; only a copy or a free is done under it.
    mutable juce::CriticalSection refusedStateLock;
    void dropRefusedState() noexcept;
    bool restoringOwnState = false;  // K6: endPreview's and the Undo row's own setStateInformation
    bool oldDefaultSwapForTesting = false;
    bool appForTesting = false;      // isApp
    bool computerKeysChosen = true;  // computerKeysOn
    std::atomic<double> appTempoNow { 120.0 }; // appTempo
    std::atomic<bool> openingSeen { false };   // openingDone
    std::atomic<int> heardBend { -1 }, heardMod { -1 };          // wheelsHeard
    std::atomic<std::uint32_t> heardBends { 0 }, heardMods { 0 };
    juce::uint32 appTempoSaved = 0;            // when the options file last took the tempo (not on every drag step)
    coolsynth::ui::TapTempo appTaps;           // 0.23.0: the MiniLab's Tap button (tapAppTempo), message thread
    // 0.23.0: MIDI clock in. The follower is the audio thread's alone; the mode and the tempo followed cross threads.
    coolsynth::midi::MidiClockFollower clockIn;
    std::atomic<int> clockInMode { clockTempoAndTransport };
    std::atomic<double> clockTempoNow { 0.0 };
    // 0.23.0: the tempo per sound: its flag (null without the parameter), and the loads the timer has looked at
    std::atomic<float>* soundOwnTempoValue = nullptr;
    std::uint32_t soundTempoLoadsSeen = 0;
    // The browser's preview (WP10 chunk 10): the phrase player, and the sound in work kept while a preview plays
    coolsynth::preview::PhrasePlayer phrases;
    void playPhraseAfterPick(int sound);
    bool previewOnPickChosen = false; // previewOnPick
    int pickedForPreview = -1;
    /** The player's keys and pedal as the sound hears them, from every source but the phrases: a phrase after a pick
        gives way to them. Audio thread. */
    struct PlayersKeys
    {
        std::array<std::uint16_t, 128> down {}; // a bit per channel
        std::uint16_t pedal = 0;
        bool struck = false; // a key or the pedal went down in this block
        void hear(const juce::MidiMessage& message) noexcept;
        [[nodiscard]] bool playing() const noexcept
        {
            return struck || pedal != 0 || std::any_of(down.begin(), down.end(), [](std::uint16_t channels) { return channels != 0; });
        }
    } playersKeys;
    // What the app's MIDI inputs hold now, let go when the MIDI channel changes. Audio thread only.
    struct InputsHeld
    {
        PlayersKeys keys;
        bool bend = false, pressure = false;
        void hear(const juce::MidiMessage& message) noexcept;
    } inputsHeld;
    int midiChannelInUse = 0; // the last block's
    [[nodiscard]] coolsynth::preview::PickGate pickGate(const coolsynth::synth::v3::EngineSettings& settings, bool loading, bool arpHolds) const noexcept;
    juce::MidiBuffer phraseMidi;                           // the audio thread's; its room made in prepareToPlay
    double phraseTempo = coolsynth::preview::defaultTempo; // the last block's preview tempo, audio thread
    juce::MemoryBlock previewState, previewRecall;
    juce::String previewRecallName;
    coolsynth::plugin::ParameterUndoHistory previewUndo;
    bool previewKeptMacros = false;
    // what the sound in work showed when the audition began (WP14): its layers, its name and its edit marks
    std::array<LayerSound, 2> previewSounds {};
    juce::String previewName;
    unsigned previewMarks = 0u;
    std::array<std::uint32_t, 2> previewNumbers {}; // soundNumbers, for the steps kept with it
    juce::String patchName { "Init" };
    mutable juce::CriticalSection patchIdentityLock;
    static juce::PropertiesFile& pluginOptions(); // the plugin's per-computer choices (D174)

    // The flight recorder's tripwires (diagnostics/FlightRecorder.h): audio thread only.
    void checkBlockTripwires(juce::AudioBuffer<float>& buffer, double startMs) noexcept;
    void startFlightRecorderIfWanted();
    std::array<std::atomic<float>, 8> threadLoad {}; // the last second, percent per thread (D172)
    std::atomic<int> threadLoadCount { 1 };
    std::atomic<float> worstBlockShare { 0.0f };
    std::atomic<int> voicesNow { 0 };       // D195: the layer screen's voice count
    std::atomic<int> voiceLimitNow { 0 };   // D222: and what the cap allows
    std::atomic<float> loudestSinceAsked { 0.0f };  // D225, the MCP's play tool
    std::atomic<int> mostVoicesSinceAsked { 0 };
    /** D443: the play tool's take, a ring of the output the audio thread fills while armed; 2.7 s at 192 kHz, drained
        every millisecond. Made once by armTake on the tool's thread, never resized. */
    struct OutputRing
    {
        static constexpr int frames = 1 << 19;
        juce::AbstractFifo fifo { frames };
        std::vector<float> left = std::vector<float>(static_cast<std::size_t>(frames)), right = std::vector<float>(static_cast<std::size_t>(frames));
    };
    std::unique_ptr<OutputRing> outputRing;
    std::atomic<bool> takeArmed { false };
    std::atomic<int> droppedFromTake { 0 };
    void writeTake(const juce::AudioBuffer<float>& buffer, int n) noexcept;
    std::atomic<float> tempoNow { 120.0f }; // D195: the tempo followed
    double secondBusyMs = 0.0; // audio thread: this second's block time (D172)
    float secondWorstMs = 0.0f;
    int secondSamples = 0;
    float tripwireWorstMs = 0.0f, tripwirePeak = 0.0f;
    int tripwireVoices = 0, tripwireClipped = 0, tripwireSamples = 0;
    float loadTookMs = 0.0f; // the engine's load over at least 64 samples (FL's slivers): audio thread
    int loadSamples = 0;

    std::atomic<bool> instrumentLoading { false };
    int notesHeldBack = 0; // keys pressed while loading, ignored: audio thread
    static constexpr int reservedEndingEvents = 64; // a block's last event slots, kept for releases (D170)
    int eventsDropped = 0;                          // this block's events that found no slot: audio thread

    std::unique_ptr<coolsynth::ui::InterfaceModel> interfaceModel; // last: it refers to the parameters
    std::unique_ptr<coolsynth::ui::ModRoutings> modRoutings;       // D375: refers to the parameters too
    coolsynth::ui::ViewState viewState;                            // D375
    int viewStateAsks = 0;                                         // rememberViewState asked, for the tests
    double editorScale = 1.0;                                      // the window's scale, with the project
    int windowSizeChosen = 100;                                    // Preferences' WINDOW SIZE, this computer's
    int programToldToHost = -1;                                    // the program the host last heard of
    std::atomic<int> heardProgram { -1 };                          // 0.22.0: a program change at the app's input, -1 none
    juce::String ownNameToldToHost;                                // and the own sound's name it last heard of (0.9.3)
    std::atomic<bool> ownSoundForHost { false };                   // the host's program is the list's last entry (0.9.3)
    juce::SpinLock ownNameLock;                                    // the last entry's name, read by the host's threads
    juce::String ownNameForHost;
    int panelThemeChosen = defaultPanelTheme();                    // the options file's choice where one is read
    bool panelValueMarksChosen = true;
    std::unique_ptr<coolsynth::ui::ControllerInput> controllerInput; // after it: it plays on the model (D211)
    std::unique_ptr<coolsynth::ui::MiniLab3Driver> miniLab;          // a plugin's own (D211); last, gone first
    bool miniLabStarted = false;
    // The user files' levelling (WP10 chunk 11), made at its first file; last, so its thread stops first
    std::unique_ptr<coolsynth::samples::Leveller> leveller;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthAudioProcessor)
};
