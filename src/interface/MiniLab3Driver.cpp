#include "MiniLab3Driver.h"

#include "diagnostics/FlightRecorder.h"
#include "interface/ControllerInput.h"
#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "midi/MiniLab3Protocol.h"
#include "plugin/SynthAudioProcessor.h"

namespace coolsynth::ui
{
    namespace ml = coolsynth::midi::minilab3;
    namespace cm = coolsynth::midi;

    juce::InterProcessLock& MiniLab3Driver::programLock()
    {
        static juce::InterProcessLock lock("CoolSynth MiniLab 3");
        return lock;
    }

    MiniLab3Driver::MiniLab3Driver(InterfaceModel& m, SynthAudioProcessor& processor, juce::AudioDeviceManager* deviceManager)
        : model(m), synth(processor), devices(deviceManager), inPlugin(deviceManager == nullptr)
    {
        // Told when MIDI devices come and go, instead of listing them every two seconds (D216). Only a flag here: the
        // timer, on the message thread, looks.
        deviceList = juce::MidiDeviceListConnection::make([this] { devicesChanged.store(true, std::memory_order_relaxed); });
        devicePresent = miniLabPresent();
        devicesChanged.store(false, std::memory_order_relaxed);
        // The first CoolSynth in this program takes the MiniLab, if no other program has it (D211).
        if (owner == nullptr && devicePresent && takeDevice())
            tryOpen();
        startTimerHz(30);
    }

    MiniLab3Driver::MiniLab3Driver(InterfaceModel& m, SynthAudioProcessor& processor, ForTesting)
        : model(m), synth(processor), devices(nullptr), inPlugin(true)
    {
        devicesChanged.store(false, std::memory_order_relaxed);
    }

    void MiniLab3Driver::feedForTesting(const juce::MidiMessage& message)
    {
        handleIncomingMidiMessage(nullptr, message);
        std::vector<juce::MidiMessage> pending;
        {
            const juce::ScopedLock lock(queueLock);
            pending.swap(queue);
        }
        for (const auto& m : pending)
            apply(m);
    }

    juce::String MiniLab3Driver::busyWords(bool plugin)
    {
        // Windows gives a MIDI port to one program: in the app the keys' port is taken with the DAW port, so nothing
        // arrives; in a plugin the host still brings the keys (0.9.2: "notes only" was untrue in the app).
        return plugin ? juce::String("MiniLab 3 is in use by another app: keys only.")
                      : juce::String("MiniLab 3 is in use by another app: close it to play the MiniLab here.");
    }

    bool MiniLab3Driver::miniLabPresent()
    {
        for (const auto& info : juce::MidiInput::getAvailableDevices())
            if (ml::isDawPort(info.name))
                return true;
        return false;
    }

    MiniLab3Driver::~MiniLab3Driver()
    {
        stopTimer();
        giveUp();
    }

    void MiniLab3Driver::giveUp()
    {
        // Gone, or switched off in Preferences (D211): the MiniLab goes back to its own program, and in the app its
        // port to the app's MIDI inputs, so it plays as any controller does.
        if (owner != this)
            return;
        const auto identifier = inputIdentifier;
        close(true);
        owner = nullptr;
        setConnected(false);
        if (devices != nullptr && identifier.isNotEmpty())
            devices->setMidiInputDeviceEnabled(identifier, true);
        if (programHoldsLock)
        {
            programLock().exit();
            programHoldsLock = false;
        }
    }

    bool MiniLab3Driver::takeDevice()
    {
        if (! coolsynth::midi::ControllerSetup::instance().miniLabDriverOn())
            return false;
        // Between programs: whoever took it first keeps it until it closes. In this program the lock stays taken
        // while any driver here owns the MiniLab.
        if (! programHoldsLock)
        {
            if (! programLock().enter(0))
                return false;
            programHoldsLock = true;
        }
        owner = this;
        return true;
    }

    void MiniLab3Driver::claim()
    {
        if (owner == this)
            return;
        if (owner != nullptr)
            owner->letGo();
        if (takeDevice())
        {
            ticksSinceProbe = 0;
            tryOpen();
        }
    }

    void MiniLab3Driver::letGo()
    {
        // Another CoolSynth here takes over: the MiniLab stays in its DAW program, the new owner talks to it at once.
        close(false);
        if (owner == this)
            owner = nullptr;
        setConnected(false);
    }

    void MiniLab3Driver::tryOpen()
    {
        if (owner != this || isConnected())
            return;
        close(false);

        juce::MidiDeviceInfo inInfo, outInfo;
        for (const auto& info : juce::MidiInput::getAvailableDevices())
            if (ml::isDawPort(info.name))
                inInfo = info;
        for (const auto& info : juce::MidiOutput::getAvailableDevices())
            if (ml::isDawPort(info.name))
                outInfo = info;
        if (inInfo.identifier.isEmpty() || outInfo.identifier.isEmpty())
            return;

        // In the app the driver owns the port: the player must not also hear it (pads would play notes).
        if (devices != nullptr && devices->isMidiInputDeviceEnabled(inInfo.identifier))
            devices->setMidiInputDeviceEnabled(inInfo.identifier, false);

        input = juce::MidiInput::openDevice(inInfo.identifier, this);
        output = juce::MidiOutput::openDevice(outInfo.identifier);
        if (input == nullptr || output == nullptr)
        {
            // Another program has the port and Windows does not share it (no Windows MIDI Services): the MiniLab plays
            // as a plain controller meanwhile (its ready setup), and the driver tries again every two seconds (D216).
            close(false);
            portBusy = true;
            if (! busyAnnounced)
            {
                busyAnnounced = true;
                coolsynth::midi::ControllerSetup::instance().announce(busyWords(inPlugin));
            }
            return;
        }
        portBusy = false;
        busyAnnounced = false;
        inputIdentifier = inInfo.identifier;
        portLost = false;
        input->addDisconnectionListener(portWatch);
        output->addDisconnectionListener(portWatch);
        input->start();
        send(ml::connect());
        coolsynth::diag::record(coolsynth::diag::Event::miniLab, 0, 0, 0.0f, 0.0f, inPlugin ? "connected in a plugin, DAW program"
                                                                                           : "connected, DAW program");
        lastKnobValue.fill(-1);
        refreshDevice(true);
        ticksSinceConnect = 0;
        setConnected(true);
    }

    void MiniLab3Driver::close(bool sayGoodbye)
    {
        if (input != nullptr)
            input->stop();
        if (output != nullptr && sayGoodbye && ! portLost)
        {
            output->sendMessageNow(ml::clearScreen());
            output->sendMessageNow(ml::disconnect());
            output->sendMessageNow(ml::disconnectOther());
        }
        dropPorts();
    }

    void MiniLab3Driver::dropPorts()
    {
        if (input != nullptr)
            input->removeDisconnectionListener(portWatch);
        if (output != nullptr)
            output->removeDisconnectionListener(portWatch);
        input = nullptr;
        output = nullptr;
        inputIdentifier = {};
    }

    void MiniLab3Driver::setConnected(bool connected)
    {
        if (connected == wasConnected)
            return;
        wasConnected = connected;
        model.setHardwareConnected(connected);
        if (inPlugin)
            pluginDriving.store(connected, std::memory_order_relaxed);
        auto& setup = coolsynth::midi::ControllerSetup::instance();
        setup.setMiniLabDriven(connected);
        // A DAW's own MiniLab script would talk to it too, and the two screens would fight (D211). Live hands an
        // instrument every note on channel 1, so the pads (channel 10) would play notes; a track that takes channel 1
        // only never gets them (D216): said once while this program runs.
        if (connected && inPlugin)
        {
            if (juce::PluginHostType().isAbletonLive() && ! liveChannelHintShown)
            {
                liveChannelHintShown = true;
                setup.announce("In Live, set this track's MIDI input to channel 1 so the MiniLab pads don't play notes.");
            }
            else
                setup.announce("MiniLab 3 connected.");
        }
    }

    void MiniLab3Driver::send(const juce::MidiMessage& message)
    {
        // A message that did not get out: the port is gone (JUCE 9 says so; a sysex message may not).
        if (output != nullptr && ! output->sendMessageNow(message))
            portLost = true;
    }

    void MiniLab3Driver::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
    {
        // MIDI thread: in the app keys and performance go straight to the sound; in a plugin the host brings them.
        // Controls go to the message thread.
        const auto kind = ml::decode(message).kind;
        if (kind == ml::Control::Kind::other)
        {
            if (message.isSysEx())
            {
                // Only its program report matters: the timer connects again when it is back in the DAW program.
                if (ml::programReport(message) != ml::ProgramReport::none)
                {
                    const juce::ScopedLock lock(queueLock);
                    queue.push_back(message);
                }
                return;
            }
            if (message.isNoteOn())
                lastKeyNote.store(message.getNoteNumber(), std::memory_order_relaxed);
            if (inPlugin)
                return;
            if (message.isNoteOn())
            {
                const int velocity = message.getVelocity();
                if (velocity <= 1)
                {
                    // the processor's flight recorder logs every note with its velocity; this one is the fault
                    coolsynth::diag::record(coolsynth::diag::Event::velocityFixed, message.getNoteNumber(), lastGoodVelocity);
                    auto fixed = juce::MidiMessage::noteOn(message.getChannel(), message.getNoteNumber(),
                                                           static_cast<juce::uint8>(lastGoodVelocity));
                    fixed.setTimeStamp(message.getTimeStamp());
                    synth.pushLiveMidi(fixed);
                    return;
                }
                lastGoodVelocity = velocity;
            }
            synth.pushLiveMidi(message);
            return;
        }
        noteHeard(message); // the host's copy of it, if one comes, is not the sound's (WP26 C18)
        const juce::ScopedLock lock(queueLock);
        queue.push_back(message);
    }

    namespace
    {
        std::uint64_t bytesOf(const juce::MidiMessage& message) noexcept
        {
            const auto* data = message.getRawData();
            const int size = message.getRawDataSize();
            std::uint64_t key = 0;
            for (int i = 0; i < 3; ++i)
                key = (key << 8) | (i < size ? data[i] : 0u);
            return key;
        }
    }

    void MiniLab3Driver::noteHeard(const juce::MidiMessage& message) noexcept
    {
        const auto at = static_cast<std::uint64_t>(juce::Time::getMillisecondCounter());
        const auto slot = heardNext.fetch_add(1, std::memory_order_relaxed) % heardCount;
        heard[slot].store((bytesOf(message) << 32) | at, std::memory_order_release);
    }

    bool MiniLab3Driver::heardFromPort(const juce::MidiMessage& message, double withinMilliseconds) noexcept
    {
        const auto key = bytesOf(message);
        const auto now = juce::Time::getMillisecondCounter();
        for (const auto& entry : heard)
        {
            const auto e = entry.load(std::memory_order_acquire);
            if (e == 0 || (e >> 32) != key)
                continue;
            const auto at = static_cast<std::uint32_t>(e & 0xffffffffu);
            if (static_cast<double>(now - at) <= withinMilliseconds) // the counter's wrap included
                return true;
        }
        return false;
    }

    void MiniLab3Driver::apply(const juce::MidiMessage& message)
    {
        if (const auto program = ml::programReport(message); program != ml::ProgramReport::none)
        {
            // Switched to another program and back (Shift + pad 3): the device shows "DAW" and takes no screen until
            // connected again (D409). Everything is sent again, and again after 1 s and 3 s as after a plug-in.
            const bool daw = program == ml::ProgramReport::daw;
            coolsynth::diag::record(coolsynth::diag::Event::miniLab, daw ? 1 : 0, 0, 0.0f, 0.0f,
                                    daw ? "back in the DAW program, connected again" : "left the DAW program");
            if (daw)
            {
                send(ml::connect());
                lastKnobValue.fill(-1);
                refreshDevice(true);
                ticksSinceConnect = 0;
            }
            return;
        }
        const auto control = ml::decode(message);
        using Kind = ml::Control::Kind;
        if (control.kind != Kind::other && control.kind != Kind::shift && control.kind != Kind::tap)
        {
            // The driver holds the port, so the MiniLab's controls reach no MIDI input: a learn, the guided setup
            // and a learned setting hear them here, before the driver plays its own places (K8, TODO 59).
            if (const auto event = cm::toControllerEvent(message))
            {
                auto& setup = cm::ControllerSetup::instance();
                const bool learning = setup.isLearning();
                if (learning || synth.getControllerInput().handleSetting(*event))
                {
                    if (control.kind == Kind::knob)
                        lastKnobValue[static_cast<std::size_t>(control.index)] = control.value; // no jump afterwards
                    if (learning)
                        setup.hearFromDevice(*event);
                    return;
                }
            }
        }
        switch (control.kind)
        {
            case Kind::knob:
            {
                // The knobs turn endlessly, like a scroll wheel, but report a count, 0-127: each change is that many
                // clicks. The count stops at its ends, and turning on past one sends the end again (seen on the
                // device, D200): that is one more click, so a knob never runs out.
                auto& last = lastKnobValue[static_cast<std::size_t>(control.index)];
                int steps = last < 0 ? 0 : control.value - last;
                if (steps == 0 && last >= 0 && (control.value == 127 || control.value == 0))
                    steps = control.value == 127 ? 1 : -1;
                last = control.value;
                if (steps == 0)
                    break;
                // A switch or a list moves a step per few counts, a number per count (D200).
                model.turnKnobFromDevice(control.index + 1, steps, shiftHeld);
                break;
            }
            case Kind::fader:
                // fader 4 runs along the Master's whole travel: 0 dB at four fifths, +12 dB at the top (D228)
                model.moveFaderFromController(control.index, static_cast<float>(control.value) / 127.0f);
                break;
            case Kind::mainTurn:
                model.browseKnob(control.value); // D411: the cards with the lid open, else the list
                break;
            case Kind::mainPress:
                if (control.value != 0)
                    model.pressMain();
                break;
            case Kind::shift:
                shiftHeld = control.value != 0;
                model.setHardwareShift(shiftHeld);
                break;
            case Kind::tap:
                // 0.23.0: the Tap button taps the app's tempo, as TAP on the top bar does (the processor's taps). Timed
                // by the message's own stamp, which the MIDI input gives as the millisecond counter in seconds, not by
                // this timer's tick; a message without one (0) is timed now. In a plugin the host's tempo is the one.
                if (control.value != 0)
                    (void) synth.tapAppTempo(message.getTimeStamp() > 0.0 ? message.getTimeStamp() * 1000.0
                                                                          : juce::Time::getMillisecondCounterHiRes());
                break;
            case Kind::pad:
                break; // the pads do nothing in CoolSynth (D406), as any controller's (D404)
            case Kind::other:
                break;
        }
    }

    void MiniLab3Driver::refreshDevice(bool force)
    {
        if (output == nullptr)
            return;

        const auto screen = model.deviceScreen();
        const auto& popup = model.popup();
        // The screen first, then any new pop-up on top of it: the device shows the pop-up for a moment and
        // falls back to the screen by itself, so a screen sent after a pop-up would cut it short.
        if (force || screen.line1 != sentLine1 || screen.line2 != sentLine2 || screen.position != sentPosition)
        {
            sentLine1 = screen.line1;
            sentLine2 = screen.line2;
            sentPosition = screen.position;
            send(ml::scrollScreen(screen.line1, screen.line2, screen.position));
        }

        if (popup.serial != sentPopupSerial)
        {
            sentPopupSerial = popup.serial;
            if (! force && popup.control != Popup::pageControl) // a page change shows on line 1 already; knob 5 too now (WP26 C6)
                send(ml::popup(popup.fader, popup.name, popup.value, popup.normalised));
        }

        for (int pad = 0; pad < 8; ++pad)
        {
            // The pads do nothing in CoolSynth (D406): their LEDs dark.
            const auto colour = juce::Colours::black;
            auto& sent = sentPadColours[static_cast<std::size_t>(pad)];
            if (force || colour.getARGB() != sent)
            {
                sent = colour.getARGB();
                send(ml::padColour(pad, colour));
            }
        }
    }

    void MiniLab3Driver::timerCallback()
    {
        std::vector<juce::MidiMessage> pending;
        {
            const juce::ScopedLock lock(queueLock);
            pending.swap(queue);
        }
        // The device list is read only when Windows says it changed (D216).
        const bool changed = devicesChanged.exchange(false, std::memory_order_relaxed);
        if (changed)
            devicePresent = miniLabPresent();

        if (! coolsynth::midi::ControllerSetup::instance().miniLabDriverOn())
        {
            const bool justSwitchedOff = ! switchedOff;
            switchedOff = true;
            giveUp(); // switched off in Preferences (D211)
            // In the app the MiniLab is then one of its MIDI inputs, as any controller is (an earlier run of the
            // driver left it switched off there): once, and again when it is plugged back in.
            if (devices != nullptr && (justSwitchedOff || changed))
                for (const auto& info : juce::MidiInput::getAvailableDevices())
                    if (ml::isDawPort(info.name))
                        devices->setMidiInputDeviceEnabled(info.identifier, true);
            return;
        }
        switchedOff = false;
        // Every two seconds, only to wait for another program to let go of the MiniLab or of its port.
        const bool retry = ++ticksSinceProbe >= 60;
        if (retry)
            ticksSinceProbe = 0;

        if (owner != this)
        {
            // Another CoolSynth drives it, or nobody: the first one to look takes it (D211).
            if (owner == nullptr && devicePresent && (changed || retry) && takeDevice())
                tryOpen();
            return;
        }
        for (const auto& message : pending)
            apply(message);
        if (const int note = lastKeyNote.exchange(-1, std::memory_order_relaxed); note >= 0)
            model.keyPlayed(note);

        if (! isConnected())
        {
            if (devicePresent && (changed || (retry && portBusy)))
                tryOpen();
        }
        else
        {
            if ((changed && ! devicePresent) || portLost)
            {
                // Unplugged, or its port went away (JUCE 9 says so at once, before Windows' device list changes):
                // the ports are dropped without talking to the device.
                coolsynth::diag::record(coolsynth::diag::Event::miniLab, 0, 0, 0.0f, 0.0f, portLost ? "port lost" : "unplugged");
                dropPorts();
                if (portLost)
                {
                    portLost = false;
                    devicePresent = miniLabPresent();
                    // Still listed: unplugged before Windows took it off the list, or a port that failed. Opened again
                    // every two seconds, without telling the player another program has it, until the list says gone.
                    portBusy = busyAnnounced = devicePresent;
                }
                setConnected(false);
                return;
            }
            // Just plugged in, the MiniLab is still starting and drops what comes too early: its pads stayed white
            // after a replug in the user's test (D225). Everything again after 1 s and after 3 s.
            const bool again = ticksSinceConnect >= 0 && (++ticksSinceConnect == 30 || ticksSinceConnect == 90);
            if (ticksSinceConnect >= 90)
                ticksSinceConnect = -1;
            refreshDevice(again);
        }
        // The screen greys its own Hold and octave out while the MiniLab is there (D184).
        setConnected(isConnected());
    }
}
