#include "plugin/PreviewPhrases.h"

#include <algorithm>
#include <cmath>

#include "presets/BankFile.h"

/*
    The phrases as docs/design/interface-packages/WP10-proposals.md writes them (picked in D392), note for note. Where
    the page leaves a length to the reader:
    - an eighth is half a beat, a quarter one beat, a half two; a note "held" lasts to the end of its bar or of the
      phrase as the page says;
    - Lead's Bb4 and G4 "tied to each other so they overlap": Bb4 lasts an eighth of a beat into G4 (the overlap that
      shows legato and glide); G4 ends where Eb4 starts;
    - Pluck & Bell's notes "left to ring": each rings to the end of the first bar, or until its own pitch is struck again;
    - Brass & Winds' "short eighths" and the Drums' hits: a quarter of a beat (a sixteenth) each;
    - Strings' top line has no velocity on the page: 100, the page's rule; the held chord under it 70.
*/
namespace coolsynth::preview
{
    namespace
    {
        // MIDI notes, middle C = C4 = 60
        constexpr int G1 = 31, Bb1 = 34, C2 = 36, Eb2 = 39, C3 = 48, Eb3 = 51, E3 = 52, G3 = 55, Bb3 = 58, B3 = 59;
        constexpr int C4 = 60, Eb4 = 63, E4 = 64, G4 = 67, Ab4 = 68, Bb4 = 70, B4 = 71, C5 = 72, Eb5 = 75, G5 = 79;

        std::vector<PhraseNote> bass()
        {
            // C2, C2, C3, C2, Eb2, Eb2, G1, Bb1 on eighths, then C2 held for the second bar
            std::vector<PhraseNote> out;
            const int line[] { C2, C2, C3, C2, Eb2, Eb2, G1, Bb1 };
            for (int i = 0; i < 8; ++i)
                out.push_back({ line[i], 100, 0.5 * i, 0.5 * (i + 1) });
            out.push_back({ C2, 100, 4.0, 8.0 });
            return out;
        }

        std::vector<PhraseNote> lead()
        {
            // C4, Eb4, G4 as eighths, C5 a quarter, Bb4 and G4 eighths tied so they overlap, Eb4 held to the end
            return { { C4, 100, 0.0, 0.5 }, { Eb4, 100, 0.5, 1.0 }, { G4, 100, 1.0, 1.5 }, { C5, 100, 1.5, 2.5 },
                     { Bb4, 100, 2.5, 3.125 }, { G4, 100, 3.0, 3.5 }, { Eb4, 100, 3.5, 8.0 } };
        }

        std::vector<PhraseNote> pad()
        {
            // C minor 7, spread, held for the two bars at 80, let go at the end
            std::vector<PhraseNote> out;
            for (int n : { C3, G3, Bb3, Eb4, G4 })
                out.push_back({ n, 80, 0.0, 8.0 });
            return out;
        }

        std::vector<PhraseNote> keys()
        {
            // C3 E3 G3 B3 a half note at 90; E4 at 60, G4 at 80, B4 at 100 as quarters; C5 at 115 held to the end
            std::vector<PhraseNote> out;
            for (int n : { C3, E3, G3, B3 })
                out.push_back({ n, 90, 0.0, 2.0 });
            out.push_back({ E4, 60, 2.0, 3.0 });
            out.push_back({ G4, 80, 3.0, 4.0 });
            out.push_back({ B4, 100, 4.0, 5.0 });
            out.push_back({ C5, 115, 5.0, 8.0 });
            return out;
        }

        std::vector<PhraseNote> pluck()
        {
            // a broken chord on eighths, each left to ring; then C4 and C5 together for the second bar
            const int line[] { C4, G4, C5, Eb5, G5, Eb5, C5, G4 };
            std::vector<PhraseNote> out;
            for (int i = 0; i < 8; ++i)
            {
                double end = 4.0;
                for (int j = i + 1; j < 8; ++j)
                    if (line[j] == line[i])
                    {
                        end = 0.5 * j;
                        break;
                    }
                out.push_back({ line[i], 100, 0.5 * i, end });
            }
            out.push_back({ C4, 100, 4.0, 8.0 });
            out.push_back({ C5, 100, 4.0, 8.0 });
            return out;
        }

        std::vector<PhraseNote> strings()
        {
            // C3, G3, Eb4 held at 70; above it G4 a bar, then Ab4 and G4 half a bar each
            std::vector<PhraseNote> out;
            for (int n : { C3, G3, Eb4 })
                out.push_back({ n, 70, 0.0, 8.0 });
            out.push_back({ G4, 100, 0.0, 4.0 });
            out.push_back({ Ab4, 100, 4.0, 6.0 });
            out.push_back({ G4, 100, 6.0, 8.0 });
            return out;
        }

        std::vector<PhraseNote> brass()
        {
            // G3 and C4 short eighths at 110, E4 held three quarters, then C4 E4 G4 the second bar at 120
            return { { G3, 110, 0.0, 0.25 }, { C4, 110, 0.5, 0.75 }, { E4, 100, 1.0, 4.0 },
                     { C4, 120, 4.0, 8.0 }, { E4, 120, 4.0, 8.0 }, { G4, 120, 4.0, 8.0 } };
        }

        std::vector<PhraseNote> drums()
        {
            // C3 on 1 and 3 at 110, the "and" of 2 at 70, 4 and its "and" at 90 and 120; the same in the second bar
            std::vector<PhraseNote> out;
            for (double bar : { 0.0, 4.0 })
                for (const auto& [beat, velocity] : { std::pair { 0.0, 110 }, std::pair { 1.5, 70 }, std::pair { 2.0, 110 },
                                                      std::pair { 3.0, 90 }, std::pair { 3.5, 120 } })
                    out.push_back({ C3, velocity, bar + beat, bar + beat + 0.25 });
            return out;
        }

        std::vector<PhraseNote> arp()
        {
            // a chord held for the two bars; the sound's own arp plays it
            std::vector<PhraseNote> out;
            for (int n : { C3, Eb3, G3, Bb3 })
                out.push_back({ n, 100, 0.0, 8.0 });
            return out;
        }

        std::vector<PhraseNote> texture() { return { { C3, 100, 0.0, 8.0 } }; }

        const std::vector<std::vector<PhraseNote>>& all()
        {
            // in soundKinds()'s order
            static const std::vector<std::vector<PhraseNote>> phrases { bass(), lead(), pad(), keys(), pluck(), strings(),
                                                                        brass(), drums(), arp(), texture() };
            return phrases;
        }

        constexpr int keysPhrase = 3;

        double lastEnd(const std::vector<PhraseNote>& notes) noexcept
        {
            double end = 0.0;
            for (const auto& n : notes)
                end = std::max(end, n.end);
            return end;
        }
    }

    const std::vector<PhraseNote>& phrase(int index)
    {
        const auto& phrases = all();
        return phrases[static_cast<std::size_t>(std::clamp(index, 0, static_cast<int>(phrases.size()) - 1))];
    }

    int phraseCount() noexcept { return static_cast<int>(all().size()); }

    int phraseIndexFor(const juce::String& kind)
    {
        const int index = coolsynth::presets::soundKinds().indexOf(kind);
        return index >= 0 && index < phraseCount() ? index : keysPhrase; // no kind: the Keys phrase (D415)
    }

    double previewTempo(bool hostPlaying, double hostBpm) noexcept
    {
        return hostPlaying && hostBpm > 0.0 ? hostBpm : defaultTempo;
    }

    // ---- The player ----------------------------------------------------------------------------------------------

    void PhrasePlayer::play(int index) noexcept
    {
        askedAfterPick = false;
        wanted.store(std::clamp(index, 0, phraseCount() - 1), std::memory_order_relaxed);
        sounding.store(true, std::memory_order_release);
        asked.fetch_add(1, std::memory_order_release);
    }

    void PhrasePlayer::playNote(int note, double seconds) noexcept
    {
        askedAfterPick = false;
        noteNumber.store(std::clamp(note, 0, 127), std::memory_order_relaxed);
        noteSeconds.store(std::max(0.01, seconds), std::memory_order_relaxed);
        wanted.store(noteAsked, std::memory_order_relaxed);
        sounding.store(true, std::memory_order_release);
        asked.fetch_add(1, std::memory_order_release);
    }

    void PhrasePlayer::playAfterPick(int index, std::uint32_t sound, std::uint32_t milliseconds) noexcept
    {
        askedAfterPick = true;
        pickSound.store(sound, std::memory_order_relaxed);
        pickAskedAt.store(milliseconds, std::memory_order_relaxed);
        wanted.store(pickAsked + std::clamp(index, 0, phraseCount() - 1), std::memory_order_relaxed);
        sounding.store(true, std::memory_order_release);
        asked.fetch_add(1, std::memory_order_release);
    }

    void PhrasePlayer::stop() noexcept
    {
        askedAfterPick = false;
        wanted.store(-1, std::memory_order_relaxed);
        sounding.store(false, std::memory_order_release);
        asked.fetch_add(1, std::memory_order_release);
    }

    void PhrasePlayer::reset() noexcept
    {
        current = -1;
        afterPick = waiting = false;
        position = 0.0;
        on.fill(false);
        seen = asked.load(std::memory_order_acquire);
        sounding.store(false, std::memory_order_release);
    }

    bool PhrasePlayer::allOff(juce::MidiBuffer& midi, int sample) noexcept
    {
        bool any = false;
        for (int n = 0; n < 128; ++n)
            if (on[static_cast<std::size_t>(n)])
            {
                midi.addEvent(juce::MidiMessage::noteOff(1, n), sample);
                on[static_cast<std::size_t>(n)] = false;
                any = true;
            }
        return any;
    }

    void PhrasePlayer::over() noexcept
    {
        current = -1;
        afterPick = waiting = false;
        if (asked.load(std::memory_order_acquire) == seen)
            sounding.store(false, std::memory_order_release);
    }

    bool PhrasePlayer::render(juce::MidiBuffer& midi, int numSamples, double sampleRate, double bpm, const PickGate& gate) noexcept
    {
        played = false;
        if (const auto now = asked.load(std::memory_order_acquire); now != seen)
        {
            // a new phrase or silence, the last ask winning: what sounds ends first, at the block's start
            seen = now;
            (void) allOff(midi, 0);
            current = wanted.load(std::memory_order_relaxed);
            position = 0.0;
            afterPick = waiting = current >= pickAsked;
            if (afterPick)
            {
                current -= pickAsked;
                soundOfPick = pickSound.load(std::memory_order_relaxed);
                waited = 0.0;
                // signed: the ask may come just after this block read the clock
                if (static_cast<std::int32_t>(gate.milliseconds - pickAskedAt.load(std::memory_order_relaxed)) > pickLateMilliseconds)
                    over();
            }
            if (current == noteAsked) // one note (a sample's preview): its beats are seconds
                single = { noteNumber.load(std::memory_order_relaxed), 100, 0.0, noteSeconds.load(std::memory_order_relaxed) };
        }
        if (current >= 0 && afterPick)
        {
            const auto newer = static_cast<std::int32_t>(gate.sound - soundOfPick); // the counts wrap
            // the sound before, whose settings a block under way at the ask still has, holds nothing against it
            if (gate.refused || newer > 0 || (newer == 0 && gate.arpHolds) || waited >= pickWaitSeconds)
            {
                const bool released = allOff(midi, 0);
                over();
                return released;
            }
            if (waiting && (newer < 0 || ! gate.taken || gate.loading || (gate.filesLoading && waited < fileWaitSeconds)))
            {
                if (sampleRate > 0.0)
                    waited += static_cast<double>(numSamples) / sampleRate;
                return false;
            }
            waiting = false;
            waited = 0.0;
        }
        if (current == noteAsked)
            bpm = 60.0;
        if (current < 0 || numSamples <= 0 || sampleRate <= 0.0 || bpm <= 0.0)
            return false;
        played = true;

        const auto* list = current == noteAsked ? nullptr : &phrase(current);
        const auto* first = list != nullptr ? list->data() : &single;
        const std::size_t noteCount = list != nullptr ? list->size() : 1u;
        const double beatsPerSample = bpm / 60.0 / sampleRate;
        const double blockEnd = position + static_cast<double>(numSamples) * beatsPerSample;
        const auto sampleOf = [&](double beat)
        {
            return std::clamp(static_cast<int>(std::floor((beat - position) / beatsPerSample)), 0, numSamples - 1);
        };

        // this block's events in time order, a note's end before another's start at the same time (no allocation:
        // a phrase has at most a few dozen notes)
        struct Event
        {
            double beat;
            bool start;
            int note, velocity;
        };
        std::array<Event, 128> events {};
        std::size_t count = 0;
        for (std::size_t k = 0; k < noteCount; ++k)
        {
            const auto& n = first[k];
            if (count + 2 > events.size())
                break;
            if (n.start >= position && n.start < blockEnd)
                events[count++] = { n.start, true, n.note, n.velocity };
            if (n.end >= position && n.end < blockEnd)
                events[count++] = { n.end, false, n.note, 0 };
        }
        std::sort(events.begin(), events.begin() + static_cast<std::ptrdiff_t>(count), [](const Event& a, const Event& b)
        {
            return a.beat != b.beat ? a.beat < b.beat : (! a.start && b.start);
        });
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& e = events[i];
            auto& isOn = on[static_cast<std::size_t>(std::clamp(e.note, 0, 127))];
            if (e.start)
            {
                if (isOn) // the same pitch struck again while it rings: it ends first
                    midi.addEvent(juce::MidiMessage::noteOff(1, e.note), sampleOf(e.beat));
                midi.addEvent(juce::MidiMessage::noteOn(1, e.note, static_cast<juce::uint8>(std::clamp(e.velocity, 1, 127))), sampleOf(e.beat));
                isOn = true;
            }
            else if (isOn)
            {
                midi.addEvent(juce::MidiMessage::noteOff(1, e.note), sampleOf(e.beat));
                isOn = false;
            }
        }
        position = blockEnd;
        if (position >= (list != nullptr ? lastEnd(*list) : single.end))
        {
            // the phrase is over; the sound's tail rings on its own
            (void) allOff(midi, numSamples - 1);
            over();
        }
        return false;
    }
}
