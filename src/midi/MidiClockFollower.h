#pragma once

#include <array>
#include <cmath>
#include <cstddef>

/*
    MIDI clock in (0.23.0, TODO 25, D235: Auto, the transport switchable): the tempo and the beat from an incoming MIDI
    clock, 24 pulses a quarter note, with Start, Stop, Continue and Song Position. Pure and real-time safe: no
    allocation, no lock, fed on the audio thread in time order. Times are in samples on any steady count.

    How it reads the tempo, after how others do it (docs/research/tempo.md; the synth-diy list's "MIDI Clock sync
    advice", 2024: smoothed intervals trade lag for steadiness; Bespoke Synth's MidiClockIn averages a short history and
    rounds the tempo; MusE's multi-stage clock filter):
    - The span of the last 96 pulses (four beats) over their count: a steady clock reads exactly, a jittery one's error
      shrinks with the span (1 ms of jitter at 174 BPM is under 0.15 BPM). Fewer pulses at the start, so it follows
      from the first beat on.
    - A tempo change: when each of the last three intervals is more than 10 % off the average, all on the same side, the
      history starts again from them (one late pulse is not a change), so a jump is followed within a beat and a ramp
      with a beat or two of lag.
    - The reading the sound uses moves in steps of 0.1 BPM, and only when the measure is 0.1 or more from it: a clock
      whose pulses jitter reads steadily, within 0.1 BPM, and synced delays and LFOs do not wobble.
    - Lost: no pulse for 500 ms (Korg's modwave falls back after 500 ms in Auto). Whoever reads it keeps the last tempo
      (the MiniLab 3's Auto, D235).
    - The beat: after Start the next pulse is beat 0; after Continue the next pulse is where the clock stopped, or where
      a Song Position put it (6 pulses a sixteenth). Between pulses the position runs on at the measured rate, one pulse
      ahead at most, so a stalled clock never runs away.
*/
namespace coolsynth::midi
{
    class MidiClockFollower final
    {
    public:
        static constexpr int pulsesPerQuarter = 24;
        static constexpr int pulsesAveraged = 96;      // four beats
        static constexpr int pulsesBeforeFollowing = 24; // one beat before the tempo is trusted
        static constexpr int jumpPulses = 3;             // intervals in a row off the average on one side
        static constexpr double jumpShare = 0.10;
        static constexpr double lostAfterSeconds = 0.5;
        static constexpr double minimumBpm = 20.0, maximumBpm = 400.0; // outside: no clock (Circuit follows 30 to 300)
        static constexpr double readingStep = 0.1, readingHold = 0.1;

        void prepare(double samplesPerSecond) noexcept
        {
            if (samplesPerSecond > 0.0 && samplesPerSecond != sampleRate)
            {
                sampleRate = samplesPerSecond;
                reset();
            }
        }

        /** Everything forgotten: no clock, stopped, at beat 0. */
        void reset() noexcept
        {
            count = 0;
            head = 0;
            pulsesSeen = 0;
            interval = 0.0;
            reading = 0.0;
            isFollowing = false;
            isPlaying = false;
            nextPulse = 0;
            lastPulse = -1;
            firstPulse = 0;
            lastPulseTime = 0.0;
        }

        /** A clock pulse (0xF8) at `time`. */
        void clock(double time) noexcept
        {
            // the same pulse by a second route, or out of order: not a pulse of its own
            if (count > 0 && time - newest() <= (interval > 0.0 ? 0.25 * interval : 0.0))
                return;
            push(time);
            ++pulsesSeen;
            measure();
            if (isPlaying)
            {
                if (lastPulse < 0)
                    firstPulse = nextPulse;
                lastPulse = nextPulse++;
                lastPulseTime = time;
            }
        }

        /** Start (0xFA): playing from beat 0 at the next pulse. */
        void start() noexcept
        {
            nextPulse = 0;
            lastPulse = -1;
            isPlaying = true;
        }

        /** Continue (0xFB): playing on from where it stopped, or from a Song Position. */
        void proceed() noexcept
        {
            lastPulse = -1;
            isPlaying = true;
        }

        /** Stop (0xFC): the position kept. */
        void stop() noexcept { isPlaying = false; }

        /** Song Position (0xF2), in sixteenths: where the next Continue plays from. */
        void songPosition(int sixteenths) noexcept
        {
            nextPulse = static_cast<long long>(sixteenths < 0 ? 0 : sixteenths) * 6;
            lastPulse = -1;
        }

        /** At a block's start, after its messages: a clock silent for 500 ms is lost. True on the call that finds it. */
        bool advance(double now) noexcept
        {
            if (count == 0 || now - newest() < lostAfterSeconds * sampleRate)
                return false;
            const bool had = isFollowing;
            const double kept = reading;
            // the tempo history goes; the transport's place stays (a clock that comes back with Continue goes on)
            const bool playingThen = isPlaying;
            const long long next = nextPulse;
            reset();
            isPlaying = playingThen;
            nextPulse = next;
            lostReading = kept;
            return had;
        }

        /** The tempo is the clock's: enough pulses, at a tempo a clock can have. */
        [[nodiscard]] bool following() const noexcept { return isFollowing; }
        /** The steady reading in BPM (0.1 steps), 0 while not following. */
        [[nodiscard]] double bpm() const noexcept { return isFollowing ? reading : 0.0; }
        /** The measure under the reading, unrounded. */
        [[nodiscard]] double measuredBpm() const noexcept { return interval > 0.0 ? 60.0 * sampleRate / (pulsesPerQuarter * interval) : 0.0; }
        /** The reading the clock had when advance found it lost. */
        [[nodiscard]] double lastReading() const noexcept { return lostReading; }
        /** Started and not stopped. */
        [[nodiscard]] bool playing() const noexcept { return isPlaying; }

        /** The position in quarter notes at `time`. */
        [[nodiscard]] double beatsAt(double time) const noexcept
        {
            if (lastPulse < 0 || interval <= 0.0)
                return static_cast<double>(nextPulse) / pulsesPerQuarter;
            double ahead = (time - lastPulseTime) / interval;
            ahead = ahead > 1.0 ? 1.0 : ahead;
            double pulses = static_cast<double>(lastPulse) + ahead;
            const double first = static_cast<double>(firstPulse);
            pulses = pulses < first ? first : pulses; // never before the pulse it started on
            return pulses / pulsesPerQuarter;
        }

    private:
        [[nodiscard]] double newest() const noexcept { return times[(head + history - 1) % history]; }
        [[nodiscard]] double at(int back) const noexcept // 0 the newest
        {
            return times[(head + history - 1 - static_cast<std::size_t>(back)) % history];
        }

        void push(double time) noexcept
        {
            times[head] = time;
            head = (head + 1) % history;
            if (count < static_cast<int>(history))
                ++count;
        }

        void measure() noexcept
        {
            if (count < 2)
                return;
            const int spans = count - 1;
            double average = (at(0) - at(spans)) / spans;
            // a jump: each of the last three intervals more than 10 % off the whole, all on the same side (one late
            // pulse moves two intervals, in opposite directions: not a jump)
            if (spans > jumpPulses)
            {
                const double recent = (at(0) - at(jumpPulses)) / jumpPulses;
                int faster = 0, slower = 0;
                for (int k = 0; k < jumpPulses; ++k)
                {
                    const double one = at(k) - at(k + 1);
                    faster += one < (1.0 - jumpShare) * average ? 1 : 0;
                    slower += one > (1.0 + jumpShare) * average ? 1 : 0;
                }
                if (faster == jumpPulses || slower == jumpPulses)
                {
                    // keep only the pulses at the new tempo
                    std::array<double, jumpPulses + 1> kept {};
                    for (int i = 0; i <= jumpPulses; ++i)
                        kept[static_cast<std::size_t>(i)] = at(jumpPulses - i);
                    count = 0;
                    head = 0;
                    for (const double t : kept)
                        push(t);
                    average = recent;
                }
            }
            interval = average;
            const double measured = measuredBpm();
            if (measured < minimumBpm || measured > maximumBpm)
            {
                isFollowing = false;
                return;
            }
            if (pulsesSeen < pulsesBeforeFollowing)
                return;
            if (! isFollowing || std::abs(measured - reading) >= readingHold)
                reading = std::round(measured / readingStep) * readingStep;
            isFollowing = true;
        }

        static constexpr std::size_t history = pulsesAveraged + 1;
        std::array<double, history> times {};
        std::size_t head = 0;
        int count = 0;
        long long pulsesSeen = 0;
        double sampleRate = 48000.0;
        double interval = 0.0, reading = 0.0, lostReading = 0.0;
        bool isFollowing = false, isPlaying = false;
        long long nextPulse = 0, lastPulse = -1, firstPulse = 0;
        double lastPulseTime = 0.0;
    };
}
