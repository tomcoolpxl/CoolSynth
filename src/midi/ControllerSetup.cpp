#include "ControllerSetup.h"

#include <algorithm>

#include <juce_audio_devices/juce_audio_devices.h>

namespace coolsynth::midi
{
    std::array<std::atomic<std::uint64_t>, 2 * 16 * 2> ControllerSetup::linked {};
    std::atomic<bool> ControllerSetup::learningNow { false };
    std::atomic<int> ControllerSetup::keysChannel { 0 };

    namespace
    {
        /** K13: what a reserved control is, as a learn says when one comes: "CC 1 is the mod wheel". */
        juce::String reservedWords(const ControlId& control)
        {
            juce::String what;
            switch (control.number)
            {
                case 0: case 32: what = "bank select"; break;
                case 1: what = "the mod wheel"; break;
                case 6: case 38: what = "data entry"; break;
                case 64: what = "the sustain pedal"; break;
                case 98: case 99: case 100: case 101: what = "an NRPN or RPN number"; break;
                default: what = "a channel mode message"; break;
            }
            return "CC " + juce::String(control.number) + " is " + what + " and stays with the sound: use another control";
        }
    }

    std::optional<ControllerEvent> toControllerEvent(const juce::MidiMessage& message) noexcept
    {
        ControllerEvent event;
        if (message.isNoteOnOrOff())
        {
            event.control = { ControlId::Kind::note, message.getChannel(), message.getNoteNumber() };
            event.value = message.isNoteOn() ? message.getVelocity() : 0;
            event.note = true;
            return event;
        }
        if (message.isController())
        {
            event.control = { ControlId::Kind::cc, message.getChannel(), message.getControllerNumber() };
            event.value = message.getControllerValue();
            return event;
        }
        return std::nullopt;
    }

    ControllerSetup& ControllerSetup::instance()
    {
        static ControllerSetup setup;
        return setup;
    }

    juce::File ControllerSetup::file() const
    {
        if (testFile != juce::File())
            return testFile;
        // %APPDATA% on Windows; on macOS JUCE's user application data is ~/Library itself, so Application Support.
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
           #if JUCE_MAC
            .getChildFile("Application Support")
           #endif
            .getChildFile("CoolSynth").getChildFile("controller.json");
    }

    void ControllerSetup::start()
    {
        if (started || testing)
            return;
        started = true;
        readFile();
        // Known controllers are looked for when Windows says the MIDI devices changed, not every few seconds (D216);
        // the first look comes a moment later, once the app's MiniLab driver is there (D184).
        deviceList = juce::MidiDeviceListConnection::make([this] { lookAgain.store(true, std::memory_order_relaxed); });
        lookAgain.store(true, std::memory_order_relaxed);
        fileTimer = std::make_unique<juce::TimedCallback>([this] { tick(); });
        fileTimer->startTimer(2000);
    }

    void ControllerSetup::shutDown()
    {
        stopAllLearning();
        fileTimer.reset();
        learnTimer.reset();
        deviceList.reset();
        started = false;
    }

    void ControllerSetup::useForTesting(ControllerMap map)
    {
        testing = true;
        started = false;
        testFile = juce::File();
        driverOn = true;
        keys = 0;
        fileTimer.reset();
        current = std::move(map);
        currentOrigin = current.empty() ? Origin::none : Origin::saved;
        foundProfile = {};
        knowsOpenInputs = false;
        openInputs.clear();
        keysChannel.store(0, std::memory_order_relaxed);
        publish();
    }

    void ControllerSetup::useFileForTesting(const juce::File& f)
    {
        fileTimer.reset();
        testing = false;
        started = true; // start() makes no timers now
        testFile = f;
        readFile();
    }

    void ControllerSetup::setMap(ControllerMap map)
    {
        current = std::move(map);
        currentOrigin = current.empty() ? Origin::none : Origin::saved;
        foundProfile = {};
        save();
        publish();
        if (current.empty() && ! testing)
            lookForKnownController();
    }

    void ControllerSetup::putBack(const Kept& kept)
    {
        current = kept.map;
        currentOrigin = current.empty() ? Origin::none : kept.origin;
        foundProfile = currentOrigin == Origin::found ? kept.foundProfile : juce::String();
        save();
        publish();
        if (current.empty() && ! testing)
            lookForKnownController();
    }

    void ControllerSetup::setMiniLabDriverOn(bool on)
    {
        if (on == driverOn)
            return;
        driverOn = on;
        // A found setup stays found; a saved one stays saved: only the switch is written with it.
        save();
        ++changes;
    }

    void ControllerSetup::setKeyboardKeys(int count)
    {
        if (std::find(keyboardSizes.begin(), keyboardSizes.end(), count) == keyboardSizes.end() || count == keys)
            return;
        keys = count;
        save();
        ++changes;
    }

    void ControllerSetup::save()
    {
        if (testing)
            return;
        const auto f = file();
        const bool saved = currentOrigin == Origin::saved;
        if (! saved && driverOn && keys == 0)
            f.deleteFile(); // nothing of the player's own to keep
        else
        {
            auto value = saved ? current.toVar() : ControllerMap {}.toVar();
            if (auto* object = value.getDynamicObject())
            {
                object->setProperty("miniLabDriver", driverOn);
                if (keys != 0)
                    object->setProperty("keyboardKeys", keys);
            }
            f.getParentDirectory().createDirectory();
            f.replaceWithText(juce::JSON::toString(value));
        }
        fileTime = f.getLastModificationTime();
    }

    void ControllerSetup::readFile()
    {
        const auto f = file();
        fileTime = f.getLastModificationTime();
        if (! f.existsAsFile())
        {
            if (! driverOn || keys != 0)
            {
                driverOn = true;
                keys = 0;
                ++changes;
            }
            if (currentOrigin == Origin::saved)
            {
                current = {};
                currentOrigin = Origin::none;
                publish();
            }
            return;
        }
        const auto value = juce::JSON::parse(f);
        if (auto* object = value.getDynamicObject())
        {
            driverOn = ! object->hasProperty("miniLabDriver") || static_cast<bool>(object->getProperty("miniLabDriver"));
            // A size CoolSynth does not offer (a hand-edited file) is no size.
            const int read = static_cast<int>(object->getProperty("keyboardKeys"));
            keys = std::find(keyboardSizes.begin(), keyboardSizes.end(), read) != keyboardSizes.end() ? read : 0;
        }
        auto map = ControllerMap::fromVar(value);
        // A saved copy of a ready setup from an older CoolSynth (0.3.0 kept only the MiniLab's Arturia program): when it
        // holds nothing today's ready setup has not, the player never changed it, and today's replaces it, with the
        // MiniLab's DAW program too (the user's test pass, D225). A setup the player changed stays as it is.
        if (! map.empty() && map.settings.empty() && map.profileId.isNotEmpty())
            if (const auto* profile = readyProfile(map.profileId); profile != nullptr)
            {
                const bool unchanged = std::all_of(map.places.begin(), map.places.end(), [&](const PlaceLink& link)
                {
                    return std::any_of(profile->map.places.begin(), profile->map.places.end(), [&](const PlaceLink& ready)
                    {
                        return ready.place == link.place && ready.control == link.control && ready.encoding == link.encoding;
                    });
                });
                if (unchanged)
                    map = profile->map;
            }
        if (map.empty() && currentOrigin == Origin::found)
        {
            ++changes; // only the switch or the keyboard's size changed: a found setup stays in use
            return;
        }
        current = std::move(map);
        currentOrigin = current.empty() ? Origin::none : Origin::saved;
        foundProfile = {};
        publish();
    }

    void ControllerSetup::lookForKnownController()
    {
        juce::StringArray all;
        for (const auto& input : juce::MidiInput::getAvailableDevices())
            all.add(input.name);
        lookAmong(all);
    }

    void ControllerSetup::setOpenInputs(const juce::StringArray& names)
    {
        if (knowsOpenInputs && names == openInputs)
            return;
        knowsOpenInputs = true;
        openInputs = names;
        lookAgain.store(true, std::memory_order_relaxed); // a known controller ticked or unticked in Prefs
        ++changes;
    }

    void ControllerSetup::lookAmong(const juce::StringArray& inputNames)
    {
        if (currentOrigin == Origin::saved)
            return;
        // The MiniLab 3 with CoolSynth's own driver needs no profile: the driver does more (D184).
        const bool driven = miniLabDriven.load(std::memory_order_relaxed);
        juce::StringArray names;
        for (const auto& name : inputNames)
            if (! (driven && (name.containsIgnoreCase("minilab3") || name.containsIgnoreCase("minilab 3")))
                // The app knows which inputs it listens to: a controller listed but switched off plays nothing, so
                // it is not "detected and mapped" (K9). A plugin's host decides that, unseen: every port counts.
                && (! knowsOpenInputs || openInputs.contains(name)))
                names.add(name);
        const auto* profile = readyProfileForPorts(names);
        const juce::String id = profile != nullptr ? profile->id : juce::String();
        if (id == foundProfile)
            return;
        foundProfile = id;
        if (profile == nullptr)
        {
            current = {};
            currentOrigin = Origin::none;
        }
        else
        {
            current = profile->map;
            currentOrigin = Origin::found;
            notice = profile->name + " detected and mapped. Change: Prefs > MIDI controller.";
            ++notices;
        }
        publish();
    }

    void ControllerSetup::tick()
    {
        // Another program (the app, or a host) may have saved the setup: read it again.
        if (file().getLastModificationTime() != fileTime)
            readFile();
        // A known controller plugged in or out, or the MiniLab driver taking or leaving the MiniLab, while nothing is set up.
        if (lookAgain.exchange(false, std::memory_order_relaxed) && currentOrigin != Origin::saved)
            lookForKnownController();
    }

    void ControllerSetup::publish()
    {
        std::array<std::uint64_t, 2 * 16 * 2> bits {};
        auto mark = [&bits](const ControlId& c)
        {
            for (int channel = 1; channel <= 16; ++channel)
                if (c.channel == 0 || c.channel == channel)
                {
                    const int word = ((c.kind == ControlId::Kind::note ? 1 : 0) * 16 + (channel - 1)) * 2 + c.number / 64;
                    bits[static_cast<std::size_t>(word)] |= std::uint64_t { 1 } << (c.number % 64);
                }
        };
        for (const auto& link : current.places)
            mark(link.control);
        for (const auto& link : current.settings)
            mark(link.control);
        for (std::size_t i = 0; i < bits.size(); ++i)
            linked[i].store(bits[i], std::memory_order_relaxed);
        ++changes;
    }

    bool ControllerSetup::isLinked(const ControlId& c) noexcept
    {
        if (c.channel < 1 || c.channel > 16 || c.number < 0 || c.number > 127)
            return false;
        const int word = ((c.kind == ControlId::Kind::note ? 1 : 0) * 16 + (c.channel - 1)) * 2 + c.number / 64;
        return (linked[static_cast<std::size_t>(word)].load(std::memory_order_relaxed) >> (c.number % 64)) & 1u;
    }

    bool ControllerSetup::takesFromSound(const juce::MidiMessage& message, bool soundHears) noexcept
    {
        if (message.isNoteOff() || (! message.isNoteOn() && ! message.isController()))
            return false;
        const auto event = toControllerEvent(message);
        if (! event || isReserved(event->control))
            return false;
        const bool taken = learningNow.load(std::memory_order_relaxed) || isLinked(event->control);
        // a note the sound plays: the keys' channel (K14)
        if (! taken && soundHears && message.isNoteOn())
            keysChannel.store(message.getChannel(), std::memory_order_relaxed);
        return taken;
    }

    bool ControllerSetup::wanted(const juce::MidiMessage& message) noexcept
    {
        const auto event = toControllerEvent(message);
        if (! event)
            return false;
        // while learning, a reserved control too: the learn says what it is (K13); the sound keeps it (takesFromSound)
        if (learningNow.load(std::memory_order_relaxed))
            return ! (event->note && event->value == 0);
        return ! isReserved(event->control) && isLinked(event->control);
    }

    int ControllerSetup::keysChannelNow() noexcept
    {
        const int channel = keysChannel.load(std::memory_order_relaxed);
        return channel >= 1 && channel <= 16 ? channel : 1;
    }

    juce::String ControllerSetup::nothingHeardWords() const
    {
        const juce::String prefs(juce::CharPointer_UTF8("Prefs \xe2\x80\xba Audio and MIDI settings"));
        if (! knowsOpenInputs) // a plugin: the host routes its MIDI
            return "Nothing received. In the DAW, arm or select this track and check its MIDI input";
        if (openInputs.isEmpty())
            return "Nothing received: no MIDI input is on. Turn yours on in " + prefs;
        juce::StringArray names;
        for (int i = 0; i < std::min(2, openInputs.size()); ++i)
            names.add(openInputs[i]);
        return "Nothing received from " + names.joinIntoString(" or ") + (openInputs.size() > 2 ? juce::String(" and others") : juce::String())
             + ". Is your controller's input on in " + prefs + "?";
    }

    // ---- Learning ---------------------------------------------------------------------------------------------

    int ControllerSetup::learn(const void* owner, Expect expect, std::function<void(const Heard&)> done,
                               std::function<void(const juce::String&)> progress)
    {
        expecting = expect;
        learningOwner = owner;
        onHeard = std::move(done);
        onProgress = std::move(progress);
        candidate.reset();
        values.clear();
        learnStartMs = juce::Time::getMillisecondCounterHiRes();
        toldWhyNothing = false;
        heardSomething = false;
        reservedSaid.reset();
        learning.store(true, std::memory_order_relaxed);
        learningNow.store(true, std::memory_order_relaxed);
        if (learnTimer == nullptr)
            learnTimer = std::make_unique<juce::TimedCallback>([this] { finishLearning(); });
        learnTimer->startTimer(50);
        return ++currentToken;
    }

    void ControllerSetup::stopLearning(int token)
    {
        // Only the learning still listening: an older one's window closing must not end a newer one (review of D211).
        if (token == currentToken)
            stopAllLearning();
    }

    void ControllerSetup::stopAllLearning()
    {
        learning.store(false, std::memory_order_relaxed);
        learningNow.store(false, std::memory_order_relaxed);
        if (learnTimer != nullptr)
            learnTimer->stopTimer();
        learningOwner = nullptr;
        onHeard = nullptr;
        onProgress = nullptr;
        candidate.reset();
        values.clear();
    }

    void ControllerSetup::hear(const ControllerEvent& event, const void* source)
    {
        // Only the controller of the CoolSynth that asked: a host feeding two CoolSynths would bring each move twice.
        if (! isLearning() || source != learningOwner)
            return;
        heardSomething = true;
        if (isReserved(event.control))
        {
            // the mod wheel, the sustain pedal: never learned, and the learn says why, once while it keeps coming (K13)
            if (reservedSaid != event.control)
            {
                reservedSaid = event.control;
                if (onProgress)
                    onProgress(reservedWords(event.control));
            }
            return;
        }
        reservedSaid.reset();
        if (event.note)
        {
            if (event.value == 0)
                return; // a release says nothing new
            // a key of the keyboard is no button and no knob (K14): the keys' channel's notes are refused
            if (event.control.channel == keysChannelNow())
            {
                if (onProgress)
                    onProgress(expecting == Expect::press ? "That was a key: press a button or pad." : "That was a key: turn a knob.");
                return;
            }
            // A key or a pad: a button, at once.
            auto done = onHeard;
            stopAllLearning();
            if (done)
                done({ event.control, Encoding::absolute, true });
            return;
        }
        if (! candidate.has_value() || *candidate != event.control)
        {
            candidate = event.control;
            values.clear();
        }
        values.push_back(event.value);
        lastHeardMs = juce::Time::getMillisecondCounterHiRes();
        if (onProgress && expecting == Expect::turn)
            onProgress("Heard " + event.control.describe() + ". Now the other way, then let go.");
    }

    void ControllerSetup::hearFromDevice(const ControllerEvent& event)
    {
        // The MiniLab's own driver holds its port, so its controls never pass a CoolSynth's MIDI input: whichever
        // CoolSynth listens hears them (0.9.2; before, a learn and the guided setup heard nothing of it).
        if (isLearning())
            hear(event, learningOwner);
    }

    void ControllerSetup::finishLearning(bool rested)
    {
        if (! isLearning())
            return;
        if (! candidate.has_value() || values.empty())
        {
            // nothing at all after 5 s: the likeliest reason, once (K13)
            if (! heardSomething && ! toldWhyNothing && juce::Time::getMillisecondCounterHiRes() - learnStartMs >= 5000.0)
            {
                toldWhyNothing = true;
                if (onProgress)
                    onProgress(nothingHeardWords());
            }
            return;
        }
        const double quiet = rested ? 1.0e9 : juce::Time::getMillisecondCounterHiRes() - lastHeardMs;
        // A button sends 127 down and 0 up (or one of them); a turn sends values that go somewhere.
        const bool buttonLike = values.size() <= 2
                             && std::all_of(values.begin(), values.end(), [](int v) { return v == 0 || v == 127; });
        Heard heard;
        heard.control = *candidate;
        if (expecting == Expect::press)
        {
            if (quiet < 250.0)
                return;
            if (! buttonLike)
            {
                // A knob or fader touched while a button was wanted: not taken (review of D211).
                candidate.reset();
                values.clear();
                if (onProgress)
                    onProgress("That was a knob or fader: press a button or pad.");
                return;
            }
            heard.button = true;
        }
        else
        {
            if (quiet < 900.0)
                return;
            if (values.size() < 4 && ! buttonLike)
            {
                if (onProgress)
                    onProgress("Heard " + candidate->describe() + ". Turn it a little more, right then left.");
                return;
            }
            heard.button = buttonLike && values.size() <= 2;
            heard.encoding = heard.button ? Encoding::absolute : guessEncoding(values);
            // a turn one way only is not guessed (0.9.6, TODO 62): it waits for the other way
            if (! heard.button && heard.encoding != Encoding::absolute && ! turnedBothWays(values))
            {
                if (onProgress)
                    onProgress("Heard " + candidate->describe() + ". Now the other way, then let go.");
                lastHeardMs = juce::Time::getMillisecondCounterHiRes(); // asked once a rest, not every tick
                return;
            }
        }
        auto done = onHeard;
        stopAllLearning();
        if (done)
            done(heard);
    }
}
