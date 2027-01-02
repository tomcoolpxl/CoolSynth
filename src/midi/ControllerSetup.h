#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>

#include "ControllerMap.h"

/*
    The computer's controller setup (D211): one map for the app and every CoolSynth in every host, kept in
    %APPDATA%\CoolSynth\controller.json (macOS: ~/Library/Application Support/CoolSynth), as the velocity curve is the computer's (D175). With none saved, a controller
    plugged in that CoolSynth knows brings its ready profile, and the screen says so once. Learning (the guided
    setup, a right click's Learn) listens to every CoolSynth in this process for the next control moved.
    Message thread, apart from the audio thread's two questions, which read atomics only.
*/
namespace coolsynth::midi
{
    /** A controller's message as the mapping sees it. */
    struct ControllerEvent
    {
        ControlId control;
        int value = 0;     // the controller value; a note's velocity, 0 for its release
        bool note = false; // a note-on or note-off
    };

    /** Notes and controllers only; anything else is not a controller's. */
    [[nodiscard]] std::optional<ControllerEvent> toControllerEvent(const juce::MidiMessage& message) noexcept;

    class ControllerSetup final
    {
    public:
        static ControllerSetup& instance();

        /** Reads the computer's setup and starts watching it and the MIDI inputs; once, from any CoolSynth that plays
            (not tests and tools, which set a map with useForTesting). */
        void start();
        /** The last CoolSynth in this program closed: its timers go now, while JUCE still runs (a timer kept to the
            program's end outlived JUCE's timer thread; the review of D211). The setup itself stays; start() again
            starts it afresh. */
        void shutDown();

        [[nodiscard]] const ControllerMap& map() const noexcept { return current; }
        enum class Origin { none, saved, found };
        /** Nothing set up; the player's own setup; a ready profile found plugged in and not saved. */
        [[nodiscard]] Origin origin() const noexcept { return currentOrigin; }
        /** Grows with every change of the map, here or in another program: the panel draws again. */
        [[nodiscard]] int revision() const noexcept { return changes; }

        /** The player's setup: saved for the whole computer and used at once everywhere. An empty map removes it, and
            a known controller's ready profile comes back if one is plugged in. */
        void setMap(ControllerMap map);
        /** The setup as it stands, to put back whole (K14, 0.9.6: the guided setup's Cancel): the map, whether it is the
            player's own or a ready profile found plugged in, and that profile. */
        struct Kept
        {
            ControllerMap map;
            Origin origin = Origin::none;
            juce::String foundProfile;
        };
        [[nodiscard]] Kept keep() const { return { current, currentOrigin, foundProfile }; }
        /** Puts back what keep() gave, as it was: a found profile stays found (a later update of it still reaches it),
            the player's own is saved again. */
        void putBack(const Kept& kept);
        /** No file and no looking at inputs: the map as given. */
        void useForTesting(ControllerMap map);
        /** Tests: this file in place of the computer's, read now and written on every change, as in a CoolSynth that
            plays; no timers and no looking at inputs. useForTesting ends it. */
        void useFileForTesting(const juce::File& file);

        /** A line for the screen, once: "Akai MPK mini mk3 found: its ready setup is in use (Preferences)". */
        [[nodiscard]] int noticeSerial() const noexcept { return notices; }
        [[nodiscard]] const juce::String& noticeText() const noexcept { return notice; }
        /** A line for the screen, once, from anything about the controllers (the MiniLab's driver). */
        void announce(const juce::String& text)
        {
            notice = text;
            ++notices;
        }

        /** The MiniLab 3 has CoolSynth's own driver (D184): its ready profile is not offered for it then (D211). */
        void setMiniLabDriven(bool driven) noexcept
        {
            if (miniLabDriven.exchange(driven, std::memory_order_relaxed) != driven)
                lookAgain.store(true, std::memory_order_relaxed); // its ready setup applies, or no longer does
        }
        /** The MiniLab driver may take the MiniLab (D211): off, the MiniLab is a controller like any other. Kept with
            the setup, for this computer. */
        [[nodiscard]] bool miniLabDriverOn() const noexcept { return driverOn; }
        void setMiniLabDriverOn(bool on);
        /** The player's keyboard, for the line over the screen's keys (D203, D218): 25, 37, 49, 61 or 88 keys, or 0 for
            no line. MIDI never says how many keys a keyboard has, so the player says, in Preferences; the MiniLab 3
            needs none (25). Kept with the setup, for this computer. */
        [[nodiscard]] int keyboardKeys() const noexcept { return keys; }
        void setKeyboardKeys(int count);
        static constexpr std::array<int, 6> keyboardSizes { 0, 25, 37, 49, 61, 88 };

        // ---- Learning -------------------------------------------------------------------------------------------
        struct Heard
        {
            ControlId control;
            Encoding encoding = Encoding::absolute;
            bool button = false;
        };
        enum class Expect { turn, press };
        /** Listens for the next control moved on the controller of one CoolSynth (`owner`, its ControllerInput): a turn
            is judged once the control rests (it is asked to go right, then left), a press at once. `progress` says what
            was heard so far. Returns this learning's token: a later learn() takes over, and only its own token stops
            it. A host feeding two CoolSynths the same keyboard brings each move twice; only the owner's count. */
        int learn(const void* owner, Expect expect, std::function<void(const Heard&)> done,
                  std::function<void(const juce::String&)> progress = {});
        /** Stops that learning, if it is still the one listening. */
        void stopLearning(int token);
        void stopAllLearning();
        [[nodiscard]] bool isLearning() const noexcept { return learning.load(std::memory_order_relaxed); }
        /** True while the learning with this token listens: false once it heard, was stopped or was taken over. */
        [[nodiscard]] bool learningWith(int token) const noexcept { return isLearning() && token == currentToken; }
        /** True while a learn listens for another CoolSynth than `owner` (its ControllerInput): that window's controls
            are silent meanwhile, and it says so (WP26 C13). */
        [[nodiscard]] bool learningElsewhere(const void* owner) const noexcept { return isLearning() && learningOwner != owner; }
        /** Every CoolSynth passes on what its controller sent while learning goes on, with itself as the source. */
        void hear(const ControllerEvent& event, const void* source);
        /** The MiniLab 3's driver passes on its controls while learning goes on (K8): one device, one driver in this
            program, so whichever CoolSynth listens hears it. */
        void hearFromDevice(const ControllerEvent& event);

        // ---- Which MIDI inputs are open (K9) -------------------------------------------------------------------
        /** The app says which of its MIDI inputs are open, by name, each time that changes: a known controller is
            announced only when its port is open, and the panel's badges show only while one is. A plugin never says:
            the host routes its MIDI. */
        void setOpenInputs(const juce::StringArray& names);
        /** True in a plugin; in the app, while any MIDI input is open. */
        [[nodiscard]] bool anyInputOpen() const noexcept { return ! knowsOpenInputs || ! openInputs.isEmpty(); }
        /** Tests: looks for a known controller among these inputs, as a device change does. */
        void lookAmongForTesting(const juce::StringArray& inputNames) { lookAmong(inputNames); }
        /** Tests: no word of open inputs, as in a plugin. */
        void forgetOpenInputsForTesting() { knowsOpenInputs = false; openInputs.clear(); }
        /** Tests: judges what was heard now, as if the control had rested. */
        void finishLearningNow() { finishLearning(true); }
        /** Tests (K13): the learning listening now started this long ago, in milliseconds. */
        void learnStartedAgoForTesting(double milliseconds) { learnStartMs = juce::Time::getMillisecondCounterHiRes() - milliseconds; }

        // ---- Audio thread ---------------------------------------------------------------------------------------
        /** A message the sound must not have: a linked control's, or any control's while learning (D211). A note's
            release always goes to the sound, so no note is ever left hanging. soundHears: false for a message on a
            channel the app does not play, whose notes are no keys (K14's channel stays as it was). */
        [[nodiscard]] static bool takesFromSound(const juce::MidiMessage& message, bool soundHears = true) noexcept;
        /** A message for the controller input: a linked control's, or any control's while learning. */
        [[nodiscard]] static bool wanted(const juce::MidiMessage& message) noexcept;

        [[nodiscard]] juce::File file() const;

    private:
        ControllerSetup() = default;
        void tick();
        void publish();
        void readFile();
        void save();
        void lookForKnownController();
        void lookAmong(const juce::StringArray& inputNames);
        void finishLearning(bool rested = false);
        bool knowsOpenInputs = false;
        juce::StringArray openInputs;

        ControllerMap current;
        Origin currentOrigin = Origin::none;
        int changes = 0;
        bool started = false;
        bool testing = false;
        juce::Time fileTime;
        juce::String foundProfile;
        int notices = 0;
        juce::String notice;
        std::atomic<bool> miniLabDriven { false };
        bool driverOn = true;
        int keys = 0;

        std::unique_ptr<juce::TimedCallback> fileTimer; // only while a CoolSynth runs (shutDown)
        juce::MidiDeviceListConnection deviceList;      // the MIDI devices changed: look for a known controller (D216)
        std::atomic<bool> lookAgain { true };
        juce::File testFile;                            // useFileForTesting

        std::atomic<bool> learning { false };
        int currentToken = 0;
        const void* learningOwner = nullptr;
        Expect expecting = Expect::turn;
        std::function<void(const Heard&)> onHeard;
        std::function<void(const juce::String&)> onProgress;
        std::optional<ControlId> candidate;
        std::vector<int> values;
        double lastHeardMs = 0.0;
        double learnStartMs = 0.0;   // K13: when the learning listening now began
        bool toldWhyNothing = false; // K13: said once a learning why nothing came
        std::optional<ControlId> reservedSaid; // K13: the reserved control last named, said once while it keeps coming
        std::unique_ptr<juce::TimedCallback> learnTimer;

        // Linked controls for the audio thread: [kind][channel 0-15] as 128 bits each (D211).
        static std::array<std::atomic<std::uint64_t>, 2 * 16 * 2> linked;
        static std::atomic<bool> learningNow;
        static std::atomic<int> keysChannel; // K14: the channel the last note that played the sound came on, 0 none yet
        [[nodiscard]] static bool isLinked(const ControlId& control) noexcept;
        /** K14: the keys' channel, the last one a note played the sound on; channel 1, the commonest, before any. */
        [[nodiscard]] static int keysChannelNow() noexcept;
        /** K13: why a learn has heard nothing yet, the likeliest reason first. */
        [[nodiscard]] juce::String nothingHeardWords() const;
        bool heardSomething = false; // K13: anything at all came while this learning listened
    };
}
